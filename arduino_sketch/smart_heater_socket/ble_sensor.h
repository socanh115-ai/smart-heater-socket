#pragma once
#include <Arduino.h>
#include <vector>

struct BleSensorInfo {
    String mac;         // Format: "a4:c1:38:xx:xx:xx" (lowercase)
    String name;
    float temperature;
    float humidity;
    int battery;        // % (0-100), -1 nếu không có
    int rssi;
    unsigned long lastSeenMs;
    bool valid;
};

class BleSensorManager {
public:
    void begin(const String& targetMac);
    void loop();

    void setTargetMac(const String& mac);
    String getTargetMac() const { return _targetMac; }

    // Trả về dữ liệu của cảm biến đang được chọn (hoặc cảm biến đầu tiên nếu chưa chọn)
    bool hasValidReading(unsigned long maxAgeMs) const;
    float getTemperature() const { return _current.temperature; }
    float getHumidity() const { return _current.humidity; }
    int getBattery() const { return _current.battery; }
    int getRssi() const { return _current.rssi; }
    unsigned long getLastSeenMs() const { return _current.lastSeenMs; }
    unsigned long getAgeMs() const;

    // Danh sách tất cả cảm biến Xiaomi quét được gần đây (để chọn trên Web UI)
    std::vector<BleSensorInfo> getDiscoveredSensors() const;

    // Callback nội bộ khi có gói quảng bá BLE
    void handleAdvertisedDevice(const String& mac, const String& name, int rssi, const uint8_t* payload, size_t len);

private:
    String _targetMac;
    BleSensorInfo _current{};
    std::vector<BleSensorInfo> _discovered;
    unsigned long _lastScanStartMs = 0;
    bool _scanning = false;

    void startScan();
    static String normalizeMac(const String& mac);
};
