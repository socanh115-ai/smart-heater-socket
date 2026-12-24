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
    WiFiManager wm;
    wm.setConfigPortalTimeout(180);
    if (!wm.autoConnect(AP_SETUP_SSID)) {
        Serial.println("Chua ket noi duoc WiFi, chay che do offline (BLE + Nut bam)...");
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
