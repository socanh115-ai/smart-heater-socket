#include "ble_sensor.h"
#include <NimBLEDevice.h>

static BleSensorManager* g_bleMgr = nullptr;
static const NimBLEUUID ENV_SERVICE_UUID((uint16_t)0x181A);

// Tự động tương thích cả NimBLE-Arduino 2.x (NIMBLE_CPP_SCAN_H_) và 1.4.x
#if defined(NIMBLE_CPP_SCAN_H_)
#define NIMBLE_V2 1
#else
#define NIMBLE_V2 0
#endif

#if NIMBLE_V2
class XiaomiScanCallbacks : public NimBLEScanCallbacks {
    void onResult(const NimBLEAdvertisedDevice* advertisedDevice) override {
        if (!g_bleMgr) return;
        if (!advertisedDevice->haveServiceData()) return;

        std::string serviceData = advertisedDevice->getServiceData(ENV_SERVICE_UUID);
        if (serviceData.empty()) return;

        String mac = String(advertisedDevice->getAddress().toString().c_str());
        String name = advertisedDevice->haveName() ? String(advertisedDevice->getName().c_str()) : "Xiaomi-BLE";
        int rssi = advertisedDevice->getRSSI();

        g_bleMgr->handleAdvertisedDevice(
            mac,
            name,
            rssi,
            reinterpret_cast<const uint8_t*>(serviceData.data()),
            serviceData.length()
        );
    }

    void onScanEnd(const NimBLEScanResults& results, int reason) override {
        (void)results;
        (void)reason;
    }
};
#else
class XiaomiAdvertisedCallbacks : public NimBLEAdvertisedDeviceCallbacks {
    void onResult(NimBLEAdvertisedDevice* advertisedDevice) override {
        if (!g_bleMgr) return;
        if (!advertisedDevice->haveServiceData()) return;

        std::string serviceData = advertisedDevice->getServiceData(ENV_SERVICE_UUID);
        if (serviceData.empty()) return;

        String mac = String(advertisedDevice->getAddress().toString().c_str());
        String name = advertisedDevice->haveName() ? String(advertisedDevice->getName().c_str()) : "Xiaomi-BLE";
        int rssi = advertisedDevice->getRSSI();

        g_bleMgr->handleAdvertisedDevice(
            mac,
            name,
            rssi,
            reinterpret_cast<const uint8_t*>(serviceData.data()),
            serviceData.length()
        );
    }
};

static void onBleScanComplete(NimBLEScanResults results) {
    // NimBLE tự giải phóng khi clearResults() được gọi ở vòng lặp hoặc lần quét tiếp theo
    (void)results;
}
#endif

String BleSensorManager::normalizeMac(const String& mac) {
    String out = mac;
    out.trim();
    out.toLowerCase();
    return out;
}

void BleSensorManager::begin(const String& targetMac) {
    g_bleMgr = this;
    _targetMac = normalizeMac(targetMac);
    _current.valid = false;
    _current.battery = -1;

    NimBLEDevice::init("");
    NimBLEScan* scan = NimBLEDevice::getScan();
#if NIMBLE_V2
    scan->setScanCallbacks(new XiaomiScanCallbacks(), true);
#else
    scan->setAdvertisedDeviceCallbacks(new XiaomiAdvertisedCallbacks(), true);
#endif
    scan->setActiveScan(false); // Passive scan tiết kiệm tài nguyên, không ảnh hưởng WiFi
    scan->setInterval(100);
    scan->setWindow(45);
    scan->setMaxResults(0); // Không lưu cache nội bộ của NimBLE để tránh tốn RAM

    startScan();
}

void BleSensorManager::startScan() {
    NimBLEScan* scan = NimBLEDevice::getScan();
    if (!scan->isScanning()) {
        scan->clearResults();
#if NIMBLE_V2
        scan->start(5000, false, true); // Quét 5000ms (5 giây) non-blocking trên NimBLE 2.x
#else
        scan->start(5, onBleScanComplete, false); // Quét 5 giây non-blocking trên NimBLE 1.4.x
#endif
        _lastScanStartMs = millis();
        _scanning = true;
    }
}

void BleSensorManager::loop() {
    NimBLEScan* scan = NimBLEDevice::getScan();
    if (!scan->isScanning()) {
        _scanning = false;
        // Quét lại mỗi 8 giây (5s quét + 3s nghỉ cho WiFi ổn định)
        if (millis() - _lastScanStartMs >= 8000UL) {
            startScan();
        }
    }
}

void BleSensorManager::setTargetMac(const String& mac) {
    _targetMac = normalizeMac(mac);
    _current.valid = false;

    // Nếu đã có trong danh sách quét được thì cập nhật ngay
    for (const auto& item : _discovered) {
        if (item.mac == _targetMac) {
            _current = item;
            break;
        }
    }
}

void BleSensorManager::handleAdvertisedDevice(const String& macRaw, const String& name, int rssi, const uint8_t* payload, size_t len) {
    float temp = 0.0f;
    float hum = 0.0f;
    int batt = -1;
    bool parsed = false;

    // 1. Định dạng PVVX (15 bytes): Temp little-endian 0.01°C, Hum little-endian 0.01%, Batt byte 12
    if (len == 15) {
        int16_t tempRaw = (int16_t)(payload[6] | (payload[7] << 8));
        uint16_t humRaw = (uint16_t)(payload[8] | (payload[9] << 8));
        temp = tempRaw / 100.0f;
        hum = humRaw / 100.0f;
        batt = payload[12];
        parsed = true;
    }
    // 2. Định dạng ATC1441 (13 bytes): Temp big-endian 0.1°C, Hum 1 byte %, Batt byte 9
    else if (len == 13) {
        int16_t tempRaw = (int16_t)((payload[6] << 8) | payload[7]);
        temp = tempRaw / 10.0f;
        hum = (float)payload[8];
        batt = payload[9];
        parsed = true;
    }

    if (!parsed) return;
    if (temp < -40.0f || temp > 85.0f || hum < 0.0f || hum > 100.0f) return;

    String mac = normalizeMac(macRaw);
    unsigned long now = millis();

    BleSensorInfo info;
    info.mac = mac;
    info.name = name;
    info.temperature = temp;
    info.humidity = hum;
    info.battery = batt;
    info.rssi = rssi;
    info.lastSeenMs = now;
    info.valid = true;

    // Cập nhật danh sách discovered
    bool found = false;
    for (auto& item : _discovered) {
        if (item.mac == mac) {
            item = info;
            found = true;
            break;
        }
    }
    if (!found && _discovered.size() < 16) {
        _discovered.push_back(info);
    }

    // Nếu khớp MAC mục tiêu, hoặc chưa cấu hình MAC nào thì tự nhận cảm biến hợp lệ đầu tiên
    if (_targetMac.isEmpty() || _targetMac == mac) {
        if (_targetMac.isEmpty()) {
            _targetMac = mac;
        }
        _current = info;
    }
}

bool BleSensorManager::hasValidReading(unsigned long maxAgeMs) const {
    if (!_current.valid) return false;
    return (millis() - _current.lastSeenMs) <= maxAgeMs;
}

unsigned long BleSensorManager::getAgeMs() const {
    if (!_current.valid) return 0;
    return millis() - _current.lastSeenMs;
}

std::vector<BleSensorInfo> BleSensorManager::getDiscoveredSensors() const {
    return _discovered;
}
