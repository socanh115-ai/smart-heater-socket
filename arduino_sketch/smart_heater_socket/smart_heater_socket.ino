#include <Arduino.h>
#include <WiFi.h>
#include <ESPmDNS.h>
#include <WiFiManager.h>
#include <esp_wifi.h>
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
    WiFi.setAutoReconnect(false); // Tránh lỗi "sta is connecting, return error" khi WiFiManager thử lại
    // BẮT BUỘC giữ modem sleep (WIFI_PS_MIN_MODEM) khi chạy chung WiFi + BLE trên ESP32,
    // nếu tắt (WiFi.setSleep(false)) sẽ bị crash abort() khi gọi NimBLEDevice::init()!
    WiFi.setSleep(WIFI_PS_MIN_MODEM);
    #if defined(ESP_ARDUINO_VERSION) && (ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(2, 0, 4))
    WiFi.setMinSecurity(WIFI_AUTH_WPA_PSK); // Hỗ trợ cả router WPA/WPA2 mixed (TKIP/AES)
    #endif
    WiFi.setTxPower(WIFI_POWER_15dBm);     // Giảm nhẹ từ 19.5dBm để tránh sụt áp RF trên board ESP32 mới

    // Mở đủ kênh 1-13 (chuẩn Việt Nam) phòng trường hợp router dùng kênh 12 hoặc 13
    wifi_country_t vnCountry = {};
    strcpy(vnCountry.cc, "VN");
    vnCountry.schan = 1;
    vnCountry.nchan = 13;
    vnCountry.max_tx_power = 60; // 15dBm (đơn vị 0.25dBm)
    vnCountry.policy = WIFI_COUNTRY_POLICY_MANUAL;
    esp_wifi_set_country(&vnCountry);

    Serial.printf("[WiFi] MAC ESP32: %s\n", WiFi.macAddress().c_str());

    // Quét nhanh 1 lần để kiểm tra cường độ sóng (RSSI), kênh và chuẩn bảo mật của router
    int nNets = WiFi.scanNetworks(false, false);
    Serial.printf("[WiFi] Tim thay %d mang 2.4GHz:\n", nNets);
    for (int i = 0; i < nNets; i++) {
        wifi_auth_mode_t auth = WiFi.encryptionType(i);
        const char* authStr = "KHAC";
        if (auth == WIFI_AUTH_OPEN) authStr = "OPEN";
        else if (auth == WIFI_AUTH_WEP) authStr = "WEP";
        else if (auth == WIFI_AUTH_WPA_PSK) authStr = "WPA";
        else if (auth == WIFI_AUTH_WPA2_PSK) authStr = "WPA2";
        else if (auth == WIFI_AUTH_WPA_WPA2_PSK) authStr = "WPA/WPA2";
        else if (auth == WIFI_AUTH_WPA2_ENTERPRISE) authStr = "ENTERPRISE(khong ho tro)";
        else if (auth == WIFI_AUTH_WPA3_PSK) authStr = "WPA3(de loi)";
        else if (auth == WIFI_AUTH_WPA2_WPA3_PSK) authStr = "WPA2/WPA3";
        Serial.printf("  - %-24s | RSSI: %4d dBm | Kenh: %2d | %s\n",
                      WiFi.SSID(i).c_str(), (int)WiFi.RSSI(i), (int)WiFi.channel(i), authStr);
    }
    WiFi.scanDelete();

    WiFi.onEvent([](WiFiEvent_t event, WiFiEventInfo_t info) {
        if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
            uint8_t r = info.wifi_sta_disconnected.reason;
            Serial.printf("[WiFi] Mat ket noi, ma loi (WIFI_REASON): %u", r);
            if (r == 2 || r == 202) Serial.print(" (AUTH_EXPIRE / AUTH_FAIL - sai mat khau, PMF/WPA2, hoac AP tu choi)");
            else if (r == 15) Serial.print(" (4WAY_HANDSHAKE_TIMEOUT - sai mat khau hoac WPA3)");
            else if (r == 201) Serial.print(" (NO_AP_FOUND - khong thay song / mat beacon)");
            else if (r == 203) Serial.print(" (ASSOC_FAIL - bi router tu choi)");
            else if (r == 204) Serial.print(" (HANDSHAKE_TIMEOUT)");
            else if (r == 205) Serial.print(" (CONNECTION_FAIL)");
            Serial.println();
        }
    });

    WiFiManager wm;
    wm.setCleanConnect(true);        // Ngắt sạch trước mỗi lần kết nối lại
    wm.setConnectTimeout(15);        // Mỗi lần thử tối đa 15 giây (thay vì treo 60s)
    wm.setConnectRetries(1);         // Tránh xung đột retry trong WiFiManager
    wm.setBreakAfterConfig(true);    // Thoát AP ngay sau khi lưu WiFi để thử STA sạch
    wm.setConfigPortalTimeout(180);  // Timeout portal 3 phút

    bool connected = wm.autoConnect(AP_SETUP_SSID);

    // Fallback: tắt hẳn SoftAP + tắt PMF + mở chuẩn WPA/WPA2 rồi kết nối lại ở chế độ thuần STA
    if (!connected) {
        String savedSsid = wm.getWiFiSSID(true);
        String savedPass = wm.getWiFiPass(true);
        if (!savedSsid.isEmpty()) {
            Serial.printf("[WiFi] Thu lai thuan STA (PMF=off, WPA/WPA2): %s | passLen=%u | MAC=%s\n",
                          savedSsid.c_str(), (unsigned)savedPass.length(), WiFi.macAddress().c_str());
            WiFi.softAPdisconnect(true);
            WiFi.mode(WIFI_STA);
            WiFi.setSleep(WIFI_PS_MIN_MODEM);
            WiFi.disconnect(false, false);
            delay(400);

            wifi_config_t staConf = {};
            strncpy(reinterpret_cast<char*>(staConf.sta.ssid), savedSsid.c_str(), sizeof(staConf.sta.ssid) - 1);
            strncpy(reinterpret_cast<char*>(staConf.sta.password), savedPass.c_str(), sizeof(staConf.sta.password) - 1);
            staConf.sta.threshold.authmode = savedPass.isEmpty() ? WIFI_AUTH_OPEN : WIFI_AUTH_WPA_PSK;
            staConf.sta.pmf_cfg.capable = false;
            staConf.sta.pmf_cfg.required = false;
            esp_wifi_set_config(WIFI_IF_STA, &staConf);
            esp_wifi_connect();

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
        WiFi.setAutoReconnect(true);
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
