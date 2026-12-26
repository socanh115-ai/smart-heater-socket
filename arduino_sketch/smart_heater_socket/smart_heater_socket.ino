#include <Arduino.h>
#include <WiFi.h>
#include <ESPmDNS.h>
#include <WiFiManager.h>
#include <time.h>

#include "config.h"
#include "ble_sensor.h"
#include "thermostat.h"
#include "history_logger.h"
#include "web_ui.h"

#ifdef ENABLE_BLYNK
#include <BlynkSimpleEsp32.h>
#endif

BleSensorManager bleSensor;
ThermostatController thermostat;
HistoryLogger historyLogger;
HeaterWebServer webServer;

#ifdef ENABLE_BLYNK
unsigned long lastBlynkSyncMs = 0;

BLYNK_WRITE(V2) {
    int val = param.asInt();
    thermostat.setMode(val ? MODE_MANUAL_ON : MODE_MANUAL_OFF, false);
}

BLYNK_WRITE(V3) {
    int m = param.asInt();
    if (m == 0) thermostat.setMode(MODE_AUTO, false);
    else if (m == 1) thermostat.setMode(MODE_MANUAL_ON, false);
    else thermostat.setMode(MODE_MANUAL_OFF, false);
}

BLYNK_WRITE(V4) {
    thermostat.setThresholds(param.asFloat(), thermostat.getTempOff());
}

BLYNK_WRITE(V5) {
    thermostat.setThresholds(thermostat.getTempOn(), param.asFloat());
}
#endif

void setup() {
    Serial.begin(115200);
    Serial.println("\n=== Khoi dong O Cam May Suoi 2000W ===");

    // 1. Khởi tạo bộ điều khiển nhiệt & relay (An toàn: luôn TẮT khi vừa cấp điện)
    thermostat.begin(&bleSensor);
    historyLogger.begin();

    // 2. Kết nối WiFi qua WiFiManager (tự phát AP "SmartHeater-Setup" nếu chưa có WiFi)
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);
    WiFi.onEvent([](WiFiEvent_t event, WiFiEventInfo_t info) {
        if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
            uint8_t r = info.wifi_sta_disconnected.reason;
            Serial.printf("[WiFi] Mat ket noi, ma loi (WIFI_REASON): %u", r);
            if (r == 2 || r == 202) Serial.print(" (AUTH_EXPIRE / AUTH_FAIL - sai mat khau hoac chuan bao mat)");
            else if (r == 15) Serial.print(" (4WAY_HANDSHAKE_TIMEOUT - sai mat khau hoac WPA3)");
            else if (r == 201) Serial.print(" (NO_AP_FOUND - khong thay mang 2.4GHz)");
            else if (r == 203) Serial.print(" (ASSOC_FAIL - bi router tu choi)");
            else if (r == 204) Serial.print(" (HANDSHAKE_TIMEOUT)");
            else if (r == 205) Serial.print(" (CONNECTION_FAIL)");
            Serial.println();
        }
    });

    WiFiManager wm;
    wm.setCleanConnect(true);        // Ngắt sạch trước mỗi lần kết nối lại
    wm.setConnectTimeout(15);        // Mỗi lần thử tối đa 15 giây (thay vì treo 60s)
    wm.setConnectRetries(2);         // Thử lại 2 lần
    wm.setBreakAfterConfig(true);    // Thoát AP ngay sau khi lưu WiFi để thử STA sạch
    wm.setConfigPortalTimeout(180);  // Timeout portal 3 phút

    bool connected = wm.autoConnect(AP_SETUP_SSID);

    // Fallback: tắt hẳn SoftAP rồi kết nối lại ở chế độ thuần STA (tránh xung đột kênh AP/STA trên ESP32)
    if (!connected) {
        String savedSsid = wm.getWiFiSSID(true);
        String savedPass = wm.getWiFiPass(true);
        if (!savedSsid.isEmpty()) {
            Serial.printf("[WiFi] Thu ket noi lai o che do thuan STA toi: %s (MAC: %s)...\n",
                          savedSsid.c_str(), WiFi.macAddress().c_str());
            WiFi.softAPdisconnect(true);
            WiFi.mode(WIFI_STA);
            WiFi.disconnect(false, false);
            delay(300);
            WiFi.begin(savedSsid.c_str(), savedPass.c_str());
            unsigned long t0 = millis();
            while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000UL) {
                delay(250);
            }
            connected = (WiFi.status() == WL_CONNECTED);
        }
    }

    if (!connected) {
        Serial.printf("Chua ket noi duoc WiFi (status=%d), chay che do offline (BLE + Nut bam)...\n", (int)WiFi.status());
    } else {
        Serial.print("Da ket noi WiFi! IP: ");
        Serial.println(WiFi.localIP());

        // Đồng bộ giờ Việt Nam (GMT+7) cho biểu đồ 24h
        configTzTime(NTP_TZ_VN, "pool.ntp.org", "time.google.com");

        if (MDNS.begin(MDNS_HOSTNAME)) {
            Serial.printf("Web UI san sang tai: http://%s.local\n", MDNS_HOSTNAME);
        }
    }

    // 3. Khởi tạo BLE quét cảm biến Xiaomi LYWSD03MMC
    bleSensor.begin(thermostat.getSensorMac());

    // 4. Khởi tạo Web Server nội bộ
    webServer.begin(&bleSensor, &thermostat, &historyLogger);

#ifdef ENABLE_BLYNK
    if (WiFi.status() == WL_CONNECTED) {
        Blynk.config(BLYNK_AUTH_TOKEN);
    }
#endif
}

void loop() {
    bleSensor.loop();
    thermostat.loop();

    bool valid = bleSensor.hasValidReading(SENSOR_TIMEOUT_MS);
    historyLogger.loop(
        valid,
        bleSensor.getTemperature(),
        bleSensor.getHumidity(),
        thermostat.isRelayOn()
    );

    webServer.loop();

#ifdef ENABLE_BLYNK
    if (WiFi.status() == WL_CONNECTED) {
        Blynk.run();
        if (millis() - lastBlynkSyncMs >= 5000UL) {
            lastBlynkSyncMs = millis();
            if (valid) {
                Blynk.virtualWrite(V0, bleSensor.getTemperature());
                Blynk.virtualWrite(V1, bleSensor.getHumidity());
            }
            Blynk.virtualWrite(V2, thermostat.isRelayOn() ? 1 : 0);
            Blynk.virtualWrite(V3, static_cast<int>(thermostat.getMode()));
        }
    }
#endif
}
