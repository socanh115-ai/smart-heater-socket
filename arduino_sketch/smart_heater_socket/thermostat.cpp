#include "thermostat.h"
#include "config.h"

void ThermostatController::begin(BleSensorManager* sensorMgr) {
    _sensorMgr = sensorMgr;

    // Thiết lập trạng thái TẮT trước khi chuyển sang OUTPUT để tránh nháy relay lúc boot
    digitalWrite(RELAY_PIN, RELAY_ACTIVE_LOW ? HIGH : LOW);
    pinMode(RELAY_PIN, OUTPUT);

    pinMode(BUTTON_PIN, INPUT_PULLUP);
    pinMode(LED_PIN, OUTPUT);
    digitalWrite(LED_PIN, LOW);

    loadSettings();

    // An toàn tuyệt đối: Luôn TẮT máy sưởi 2000W khi vừa có điện lại sau cúp điện
    _mode = MODE_MANUAL_OFF;
    applyRelay(false, "An toàn: Tắt khi mới cấp điện", true);
}

void ThermostatController::loadSettings() {
    _prefs.begin("heater", true);
    uint8_t sub = _prefs.getUChar("autoSub", AUTO_TARGET);
    _autoSubMode = (sub == AUTO_RANGE) ? AUTO_RANGE : AUTO_TARGET;

    _targetTemp = _prefs.getFloat("targetTemp", DEFAULT_TARGET_TEMP);
    _hysteresis = _prefs.getFloat("hysteresis", DEFAULT_HYSTERESIS);
    _tempOn = _prefs.getFloat("tempOn", DEFAULT_TEMP_ON);
    _tempOff = _prefs.getFloat("tempOff", DEFAULT_TEMP_OFF);
    String savedMac = _prefs.getString("mac", "");
    _prefs.end();

    if (_targetTemp < MIN_TEMP_SETTING || _targetTemp > MAX_TEMP_SETTING) _targetTemp = DEFAULT_TARGET_TEMP;
    if (_hysteresis < 0.3f || _hysteresis > 5.0f) _hysteresis = DEFAULT_HYSTERESIS;
    if (_tempOn < MIN_TEMP_SETTING || _tempOn > MAX_TEMP_SETTING) _tempOn = DEFAULT_TEMP_ON;
    if (_tempOff < MIN_TEMP_SETTING || _tempOff > MAX_TEMP_SETTING) _tempOff = DEFAULT_TEMP_OFF;
    if (_tempOff <= _tempOn + 0.3f) {
        _tempOn = DEFAULT_TEMP_ON;
        _tempOff = DEFAULT_TEMP_OFF;
    }

    if (_sensorMgr && !savedMac.isEmpty()) {
        _sensorMgr->setTargetMac(savedMac);
    }
}

void ThermostatController::saveSettings() {
    _prefs.begin("heater", false);
    _prefs.putUChar("autoSub", static_cast<uint8_t>(_autoSubMode));
    _prefs.putFloat("targetTemp", _targetTemp);
    _prefs.putFloat("hysteresis", _hysteresis);
    _prefs.putFloat("tempOn", _tempOn);
    _prefs.putFloat("tempOff", _tempOff);
    if (_sensorMgr) {
        _prefs.putString("mac", _sensorMgr->getTargetMac());
    }
    _prefs.end();
}

void ThermostatController::setMode(HeaterMode mode, bool save) {
    _mode = mode;
    if (save) saveSettings();

    if (_mode == MODE_MANUAL_ON) {
        _sensorTimeout = false;
        applyRelay(true, "Bật thủ công", true);
    } else if (_mode == MODE_MANUAL_OFF) {
        _sensorTimeout = false;
        cancelTimer();
        applyRelay(false, "Tắt thủ công", true);
    } else {
        _statusReason = (_autoSubMode == AUTO_TARGET)
            ? "Tự động: Giữ nhiệt ổn định"
            : "Tự động: Theo khoảng nhiệt";
    }
}

String ThermostatController::getModeString() const {
    switch (_mode) {
        case MODE_AUTO: return "AUTO";
        case MODE_MANUAL_ON: return "MANUAL_ON";
        case MODE_MANUAL_OFF: return "MANUAL_OFF";
        default: return "MANUAL_OFF";
    }
}

void ThermostatController::setAutoSubMode(AutoSubMode subMode) {
    _autoSubMode = subMode;
    saveSettings();
}

bool ThermostatController::setTargetSettings(float targetTemp, float hysteresis) {
    if (targetTemp < MIN_TEMP_SETTING || targetTemp > MAX_TEMP_SETTING) return false;
    if (hysteresis < 0.3f || hysteresis > 5.0f) return false;
    _targetTemp = targetTemp;
    _hysteresis = hysteresis;
    saveSettings();
    return true;
}

bool ThermostatController::setThresholds(float tempOn, float tempOff) {
    if (tempOn < MIN_TEMP_SETTING || tempOff > MAX_TEMP_SETTING) return false;
    if (tempOff - tempOn < 0.5f) return false;
    _tempOn = tempOn;
    _tempOff = tempOff;
    saveSettings();
    return true;
}

float ThermostatController::getEffectiveTempOn() const {
    if (_autoSubMode == AUTO_TARGET) {
        return _targetTemp - _hysteresis;
    }
    return _tempOn;
}

float ThermostatController::getEffectiveTempOff() const {
    if (_autoSubMode == AUTO_TARGET) {
        return _targetTemp + _hysteresis;
    }
    return _tempOff;
}

void ThermostatController::setTimerMinutes(uint16_t minutes) {
    if (minutes == 0) {
        cancelTimer();
        return;
    }
    _timerActive = true;
    _timerEndMs = millis() + (static_cast<unsigned long>(minutes) * 60000UL);
}

void ThermostatController::cancelTimer() {
    _timerActive = false;
    _timerEndMs = 0;
}

uint32_t ThermostatController::getRemainingTimerSec() const {
    if (!_timerActive) return 0;
    long diff = static_cast<long>(_timerEndMs - millis());
    if (diff <= 0) return 0;
    return static_cast<uint32_t>((diff + 999) / 1000);
}

void ThermostatController::setSensorMac(const String& mac) {
    if (_sensorMgr) {
        _sensorMgr->setTargetMac(mac);
        saveSettings();
    }
}

String ThermostatController::getSensorMac() const {
    return _sensorMgr ? _sensorMgr->getTargetMac() : "";
}

unsigned long ThermostatController::getRemainingCooldownSec() const {
    if (!_hasSwitchedOnce) return 0;
    unsigned long elapsed = millis() - _lastRelaySwitchMs;
    if (elapsed >= MIN_SWITCH_INTERVAL_MS) return 0;
    return (MIN_SWITCH_INTERVAL_MS - elapsed + 999) / 1000;
}

void ThermostatController::applyRelay(bool on, const String& reason, bool bypassCooldown) {
    if (_relayOn == on) {
        _statusReason = reason;
        return;
    }

    unsigned long now = millis();
    if (!bypassCooldown && _hasSwitchedOnce && (now - _lastRelaySwitchMs < MIN_SWITCH_INTERVAL_MS)) {
        _statusReason = reason + " (chờ trễ bảo vệ relay)";
        return;
    }

    _relayOn = on;
    _hasSwitchedOnce = true;
    _lastRelaySwitchMs = now;
    _statusReason = reason;

    uint8_t level = RELAY_ACTIVE_LOW ? (on ? LOW : HIGH) : (on ? HIGH : LOW);
    digitalWrite(RELAY_PIN, level);
}

void ThermostatController::handleButton() {
    bool reading = digitalRead(BUTTON_PIN);
    unsigned long now = millis();

    if (reading != _lastBtnReading) {
        _lastDebounceMs = now;
    }
    _lastBtnReading = reading;

    if ((now - _lastDebounceMs) > BUTTON_DEBOUNCE_MS) {
        if (reading != _stableBtnState) {
            _stableBtnState = reading;

            // Nhấn xuống: đảo trạng thái đơn giản (Bật <-> Tắt)
            if (_stableBtnState == LOW) {
                if (_relayOn) {
                    setMode(MODE_MANUAL_OFF, false);
                } else {
                    setMode(MODE_MANUAL_ON, false);
                }
            }
        }
    }
}

void ThermostatController::handleTimer() {
    if (!_timerActive) return;
    if (static_cast<long>(_timerEndMs - millis()) <= 0) {
        _timerActive = false;
        _mode = MODE_MANUAL_OFF;
        _sensorTimeout = false;
        applyRelay(false, "Đã hết giờ hẹn -> Tự động TẮT", true);
    }
}

void ThermostatController::updateLed() {
    unsigned long now = millis();

    if (_sensorTimeout && _mode == MODE_AUTO) {
        if (now - _lastLedMs >= 250UL) {
            _lastLedMs = now;
            _ledState = !_ledState;
            digitalWrite(LED_PIN, _ledState ? HIGH : LOW);
        }
        return;
    }

    if (_relayOn) {
        digitalWrite(LED_PIN, HIGH);
    } else if (_mode == MODE_AUTO) {
        unsigned long interval = _ledState ? 120UL : 2000UL;
        if (now - _lastLedMs >= interval) {
            _lastLedMs = now;
            _ledState = !_ledState;
            digitalWrite(LED_PIN, _ledState ? HIGH : LOW);
        }
    } else {
        digitalWrite(LED_PIN, LOW);
    }
}

void ThermostatController::loop() {
    handleButton();
    handleTimer();

    if (_mode == MODE_AUTO && _sensorMgr) {
        if (!_sensorMgr->hasValidReading(SENSOR_TIMEOUT_MS)) {
            _sensorTimeout = true;
            applyRelay(false, "An toàn: Mất tín hiệu cảm biến Xiaomi", true);
        } else {
            _sensorTimeout = false;
            float temp = _sensorMgr->getTemperature();
            float onThreshold = getEffectiveTempOn();
            float offThreshold = getEffectiveTempOff();

            if (temp < onThreshold) {
                applyRelay(true, "Tự động BẬT (nhiệt độ thấp)", false);
            } else if (temp >= offThreshold) {
                applyRelay(false, "Tự động TẮT (đủ nhiệt)", false);
            } else {
                _statusReason = _relayOn
                    ? "Đang sưởi (giữ nhiệt ổn định)"
                    : "Đang chờ (nhiệt độ ổn định)";
            }
        }
    } else {
        _sensorTimeout = false;
    }

    updateLed();
}
