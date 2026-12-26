# Ổ Cắm Thông Minh Điều Khiển Máy Sưởi Dầu 2000W (ESP32 + Relay 30A + Xiaomi BLE)

Dự án ổ cắm thông minh điều khiển máy sưởi dầu 2000W (~9.1A @ 220VAC) bằng **ESP32**, **Relay 30A Songle SLA-05VDC-SL-C**, **1 nút bấm vật lý**, **điện thoại (Web UI `http://suoi.local` + biểu đồ 24h offline)** và **cảm biến nhiệt độ/độ ẩm Xiaomi LYWSD03MMC (Gen 2 vuông)**.

---

## 1. Tính Năng Chính
- **Nút bấm vật lý đơn giản**: Nhấn 1 cái = Bật, nhấn cái nữa = Tắt.
- **Giữ nhiệt độ ổn định**: Chọn chế độ **Giữ nhiệt ổn định** (Target ± `0.5°C` / `1.0°C`) hoặc **Khoảng Bật/Tắt** ngay trên điện thoại.
- **Biểu đồ 24h (tự động ghi đè)**: Lưu 288 điểm (5 phút/lần) trong RAM, đồng bộ giờ Việt Nam `GMT+7`, vẽ bằng Canvas thuần 100% offline kèm vùng tô màu thời điểm máy sưởi bật.
- **Hẹn giờ tắt tự động**: Chọn nhanh `30p / 1h / 2h / 4h` hoặc nhập số phút tùy chỉnh.
- **Thống kê 24h**: Hiển thị tổng thời gian máy sưởi đã bật và ước tính số điện tiêu thụ (`kWh`).
- **Cập nhật OTA qua WiFi**: Nạp file `.bin` mới tại `http://suoi.local/update` không cần tháo hộp.
- **An toàn điện 2000W**:
  - Luôn **TẮT** khi vừa cấp điện lại sau mất điện.
  - Trễ tối thiểu **60 giây** giữa 2 lần tự động đóng/ngắt relay.
  - Tự ngắt an toàn nếu mất tín hiệu BLE cảm biến Xiaomi quá **10 phút**.

---

## 2. An Toàn Điện & Sơ Đồ Đấu Nối
- **Dây AC 220V**: Bắt buộc dùng dây đồng tiết diện tối thiểu **1.5mm²** (khuyên dùng **2.5mm²**), siết chặt vào `COM` và `NO` của relay, mắc nối tiếp **cầu chì 10A–15A** ở dây nóng (L).
- **Nguồn 5V**: Dùng module hạ áp **HLK-5M05 (5V - 5W / 1A)** trở lên.

| Thiết bị | Chân | Nối tới | Ghi chú |
| :--- | :--- | :--- | :--- |
| **Nguồn AC-DC 5V** | `+5V` / `GND` | `VIN` & `GND` (ESP32) + `DC+` & `DC-` (Relay) | Cấp nguồn song song |
| **Relay 30A 5V** | `IN` | `GPIO 26` (ESP32) | Gạt jumper trên mạch relay sang **LOW** |
| **Relay 30A 5V** | `COM` / `NO` | Nối tiếp dây Nóng (L) ra ổ cắm | Dây Nguội (N) nối thẳng ra ổ cắm |
| **Nút bấm vật lý** | 2 chân nút | `GPIO 27` và `GND` | Nhấn 1 cái Bật, nhấn cái nữa Tắt |
| **LED trạng thái** | Có sẵn | `GPIO 2` (Onboard LED) | Sáng = Đang sưởi; Nháy chậm = Auto chờ; Nháy nhanh = Mất cảm biến |

---

## 3. Chuẩn Bị Cảm Biến Xiaomi LYWSD03MMC (~30 Giây)
1. Bật Bluetooth trên điện thoại Android hoặc laptop có **Chrome / Edge**.
2. Mở trang **Telink Mi Flasher**: `https://pvvx.github.io/ATC_MiThermometer/TelinkMiFlasher.html`
3. Bấm **Connect** → chọn `LYWSD03MMC` → **Do Activation** → **Custom Firmware** → **Start Flashing**.

---

## 4. Nạp Code Lên ESP32

### Cách 1: Dùng Arduino IDE (File `.ino`)
1. Mở file **`arduino_sketch/smart_heater_socket/smart_heater_socket.ino`** bằng Arduino IDE.
2. Cài thêm 3 thư viện trong **Library Manager**:
   - `NimBLE-Arduino` (bởi h2zero, hỗ trợ cả bản **1.4.x** và **2.x**)
   - `ArduinoJson` (bởi Benoit Blanchon, bản 7.x)
   - `WiFiManager` (bởi tzapu, bản 2.0.x)
3. Trong menu **Tools**:
   - **Board**: `ESP32 Dev Module`
   - **Partition Scheme**: **`Minimal SPIFFS (1.9MB APP with OTA/190KB SPIFFS)`** *(Bắt buộc chọn phân vùng này để đủ bộ nhớ cho WiFi + BLE)*
4. Bấm **Upload** để nạp vào ESP32.

### Cách 2: Dùng PlatformIO
```bash
pio run -t upload
```

---

## 5. Sử Dụng
1. Cấp nguồn ESP32, dùng điện thoại bắt WiFi **`SmartHeater-Setup`** để nhập WiFi nhà bạn.
2. Truy cập **`http://suoi.local`** trên trình duyệt điện thoại, chọn cảm biến Xiaomi ở mục dưới cùng và cài đặt nhiệt độ mong muốn.
