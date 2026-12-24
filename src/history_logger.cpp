#include "history_logger.h"
#include <time.h>

void HistoryLogger::begin() {
    _head = 0;
    _count = 0;
    _lastSampleMs = millis();
    _lastTickMs = millis();
    _onMsInCurrentInterval = 0;
    _relayWasOnInInterval = false;
}

void HistoryLogger::loop(bool sensorValid, float temp, float hum, bool relayOn) {
    unsigned long now = millis();
    unsigned long dt = now - _lastTickMs;
    _lastTickMs = now;

    if (relayOn) {
        _onMsInCurrentInterval += dt;
        _relayWasOnInInterval = true;
    }

    // Ghi mẫu đầu tiên ngay khi có dữ liệu cảm biến hợp lệ, sau đó mỗi 5 phút ghi 1 lần
    bool firstSample = (_count == 0 && sensorValid);
    if (firstSample || (now - _lastSampleMs >= HISTORY_INTERVAL_MS)) {
        _lastSampleMs = now;
        recordPoint(sensorValid, temp, hum, _relayWasOnInInterval || relayOn);
        _onMsInCurrentInterval = 0;
        _relayWasOnInInterval = relayOn;
    }
}

void HistoryLogger::recordPoint(bool sensorValid, float temp, float hum, bool relayOn) {
    HistoryPoint pt{};
    time_t nowEpoch = time(nullptr);
    if (nowEpoch > 1700000000) {
        pt.timestamp = static_cast<uint32_t>(nowEpoch);
        pt.hasNtp = true;
    } else {
        pt.timestamp = millis() / 1000UL;
        pt.hasNtp = false;
    }

    pt.tempX10 = sensorValid ? static_cast<int16_t>(roundf(temp * 10.0f)) : -999;
    pt.hum = sensorValid ? static_cast<uint8_t>(constrain(roundf(hum), 0, 100)) : 0;
    pt.relayOn = relayOn ? 1 : 0;

    _buffer[_head] = pt;
    _head = (_head + 1) % HISTORY_MAX_POINTS;
    if (_count < HISTORY_MAX_POINTS) {
        _count++;
    }
}

std::vector<HistoryPoint> HistoryLogger::getPoints() const {
    std::vector<HistoryPoint> out;
    out.reserve(_count);
    uint16_t start = (_count < HISTORY_MAX_POINTS) ? 0 : _head;
    for (uint16_t i = 0; i < _count; i++) {
        uint16_t idx = (start + i) % HISTORY_MAX_POINTS;
        out.push_back(_buffer[idx]);
    }
    return out;
}

uint32_t HistoryLogger::getTotalOnSeconds24h() const {
    uint32_t totalSec = 0;
    uint16_t start = (_count < HISTORY_MAX_POINTS) ? 0 : _head;
    for (uint16_t i = 0; i < _count; i++) {
        uint16_t idx = (start + i) % HISTORY_MAX_POINTS;
        if (_buffer[idx].relayOn) {
            totalSec += (HISTORY_INTERVAL_MS / 1000UL);
        }
    }
    totalSec += (_onMsInCurrentInterval / 1000UL);
    return totalSec;
}

float HistoryLogger::getEstimatedKwh24h() const {
    float hours = getTotalOnSeconds24h() / 3600.0f;
    return hours * (HEATER_POWER_WATTS / 1000.0f);
}
