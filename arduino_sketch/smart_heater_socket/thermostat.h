#pragma once
#include <Arduino.h>
#include <Preferences.h>
#include "ble_sensor.h"

enum HeaterMode : uint8_t {
    MODE_AUTO = 0,
    MODE_MANUAL_ON = 1,
    MODE_MANUAL_OFF = 2
};

enum AutoSubMode : uint8_t {
    AUTO_TARGET = 0, // Giữ nhiệt độ ổn định: Target ± Hysteresis
    AUTO_RANGE = 1   // Khoảng nhiệt độ: Bật < tempOn, Tắt >= tempOff
};

class ThermostatController {
public:
    void begin(BleSensorManager* sensorMgr);
    void loop();

    // Điều khiển chế độ
    void setMode(HeaterMode mode, bool save = true);
    HeaterMode getMode() const { return _mode; }
    String getModeString() const;

    // Kiểu tự động (Giữ ổn định vs Khoảng nhiệt độ)
    void setAutoSubMode(AutoSubMode subMode);
    AutoSubMode getAutoSubMode() const { return _autoSubMode; }

    bool setTargetSettings(float targetTemp, float hysteresis);
    float getTargetTemp() const { return _targetTemp; }
    float getHysteresis() const { return _hysteresis; }

    bool setThresholds(float tempOn, float tempOff);
    float getTempOn() const { return _tempOn; }
    float getTempOff() const { return _tempOff; }

    // Nhiệt độ bật/tắt hiệu dụng đang áp dụng cho chế độ AUTO
    float getEffectiveTempOn() const;
    float getEffectiveTempOff() const;

    // Hẹn giờ tắt tự động (Countdown)
    void setTimerMinutes(uint16_t minutes);
    void cancelTimer();
    bool isTimerActive() const { return _timerActive; }
    uint32_t getRemainingTimerSec() const;

    void setSensorMac(const String& mac);
    String getSensorMac() const;

    // Trạng thái hiện tại
    bool isRelayOn() const { return _relayOn; }
    bool isSensorTimeout() const { return _sensorTimeout; }
    String getStatusReason() const { return _statusReason; }
    unsigned long getRemainingCooldownSec() const;

private:
    BleSensorManager* _sensorMgr = nullptr;
    Preferences _prefs;

    HeaterMode _mode = MODE_MANUAL_OFF;
    AutoSubMode _autoSubMode = AUTO_TARGET;

    float _targetTemp = 23.0f;
    float _hysteresis = 0.5f;
    float _tempOn = 20.0f;
    float _tempOff = 23.0f;

    bool _relayOn = false;
    bool _sensorTimeout = false;
    String _statusReason = "An toàn: Tắt khi mới cấp điện";
    unsigned long _lastRelaySwitchMs = 0;
    bool _hasSwitchedOnce = false;

    // Hẹn giờ tắt
    bool _timerActive = false;
    unsigned long _timerEndMs = 0;

    // Xử lý nút bấm đơn giản (nhấn cái bật, nhấn cái tắt)
    bool _lastBtnReading = HIGH;
    bool _stableBtnState = HIGH;
    unsigned long _lastDebounceMs = 0;

    // LED trạng thái
    unsigned long _lastLedMs = 0;
    bool _ledState = false;

    void applyRelay(bool on, const String& reason, bool bypassCooldown = false);
    void handleButton();
    void handleTimer();
    void updateLed();
    void saveSettings();
    void loadSettings();
};
