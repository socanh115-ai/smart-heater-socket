#pragma once
#include <Arduino.h>

// ============================================================================
// CẤU HÌNH CHÂN PHẦN CỨNG (GPIO)
// ============================================================================
// Dùng GPIO 26 cho Relay (không bị xung mức cao khi ESP32 boot)
#define RELAY_PIN           26
// Module relay 30A trên ảnh có jumper chọn HIGH / LOW.
// Khuyên dùng gạt jumper sang LOW (Active-LOW: xuất LOW để bật, HIGH để tắt).
// Nếu bạn gạt jumper sang HIGH, đổi RELAY_ACTIVE_LOW thành false.
#define RELAY_ACTIVE_LOW    true

// Nút bấm vật lý nối giữa GPIO 27 và GND (nhấn 1 cái Bật, nhấn cái nữa Tắt)
#define BUTTON_PIN          27

// Đèn LED báo trạng thái tích hợp trên board ESP32 (thường là GPIO 2)
#define LED_PIN             2

// ============================================================================
// THÔNG SỐ BẢO VỆ & ĐIỀU KHIỂN MÁY SƯỞI DẦU 2000W
// ============================================================================
#define HEATER_POWER_WATTS  2000.0f // Công suất tải dùng để ước tính kWh

// Chế độ giữ nhiệt độ ổn định (Target +/- Hysteresis)
#define DEFAULT_TARGET_TEMP 23.0f
#define DEFAULT_HYSTERESIS  0.5f    // ±0.5 °C

// Chế độ khoảng nhiệt độ (Range: Bật < tempOn, Tắt >= tempOff)
#define DEFAULT_TEMP_ON     20.0f
#define DEFAULT_TEMP_OFF    23.0f

#define MIN_TEMP_SETTING    5.0f
#define MAX_TEMP_SETTING    40.0f

// Thời gian tối thiểu giữa 2 lần tự động đóng/ngắt relay (ms) -> chống đánh lửa
#define MIN_SWITCH_INTERVAL_MS  60000UL  // 60 giây

// Thời gian tối đa mất tín hiệu cảm biến Xiaomi (ms) -> tự ngắt an toàn ở chế độ AUTO
#define SENSOR_TIMEOUT_MS       600000UL // 10 phút

// ============================================================================
// LỊCH SỬ BIỂU ĐỒ 24H (RAM RING BUFFER) & NTP
// ============================================================================
#define HISTORY_INTERVAL_MS     300000UL // 5 phút lấy mẫu 1 lần
#define HISTORY_MAX_POINTS      288      // 288 * 5 phút = 24 giờ (tự động ghi đè)
#define NTP_TZ_VN               "ICT-7"  // Múi giờ Việt Nam (GMT+7)

// ============================================================================
// CẤU HÌNH NÚT BẤM & MẠNG
// ============================================================================
#define BUTTON_DEBOUNCE_MS      50UL
#define MDNS_HOSTNAME           "suoi"   // Truy cập http://suoi.local
#define AP_SETUP_SSID           "SmartHeater-Setup"

// ============================================================================
// TÙY CHỌN BLYNK IOT (BỎ COMMENT ĐỂ BẬT ĐIỀU KHIỂN QUA 4G TỪ XA)
// ============================================================================
// #define ENABLE_BLYNK
#define BLYNK_TEMPLATE_ID       "TMPLxxxxxx"
#define BLYNK_TEMPLATE_NAME     "SmartHeater"
#define BLYNK_AUTH_TOKEN        "YourBlynkAuthToken"
