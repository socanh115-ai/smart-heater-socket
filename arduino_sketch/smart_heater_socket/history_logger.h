#pragma once
#include <Arduino.h>
#include <vector>
#include "config.h"

struct HistoryPoint {
    uint32_t timestamp; // Unix epoch (nếu có NTP) hoặc giây uptime
    bool hasNtp;
    int16_t tempX10;    // Nhiệt độ * 10 (VD: 235 = 23.5°C), -999 nếu không hợp lệ
    uint8_t hum;        // Độ ẩm (0-100%)
    uint8_t relayOn;    // 1 nếu máy sưởi đang bật trong khoảng này, 0 nếu tắt
};

class HistoryLogger {
public:
    void begin();
    void loop(bool sensorValid, float temp, float hum, bool relayOn);

    // Lấy danh sách các điểm theo thứ tự thời gian từ cũ -> mới
    std::vector<HistoryPoint> getPoints() const;

    // Thống kê thời gian chạy & điện năng tiêu thụ trong buffer 24h
    uint32_t getTotalOnSeconds24h() const;
    float getEstimatedKwh24h() const;

private:
    HistoryPoint _buffer[HISTORY_MAX_POINTS]{};
    uint16_t _head = 0;   // Vị trí ghi tiếp theo
    uint16_t _count = 0;  // Số điểm hiện có (tối đa 288)

    unsigned long _lastSampleMs = 0;
    unsigned long _lastTickMs = 0;
    uint32_t _onMsInCurrentInterval = 0;
    bool _relayWasOnInInterval = false;

    void recordPoint(bool sensorValid, float temp, float hum, bool relayOn);
};
