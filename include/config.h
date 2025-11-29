#ifndef CONFIG_H
#define CONFIG_H
// Enable debug cho ThingsBoard
#define CONFIG_THINGSBOARD_ENABLE_DEBUG true
#include <Arduino.h>
// Thêm vào config.h
#define RESET_WIFI_PIN 0  // Nút BOOT trên ESP32 (GPIO 0)
#define RESET_WIFI_HOLD_TIME 5000  // Giữ 5 giây để reset
// Định nghĩa chân GPIO
#define LED_PIN 48
#define RELAY_PIN 6  // Relay cũ (nếu còn sử dụng)
#define RELAY_MODULE_CH1 8  // Kênh 1 cho máy bơm, kết nối với GPIO 8
#define RELAY_MODULE_CH2 9  // Kênh 2 (dự phòng)

// ===== WIFI WEBSERVER CONFIG =====
#define USE_WIFI_WEBSERVER true  // Bật/tắt WiFi WebServer
#define WIFI_CONFIG_AP_SSID "ESP32_SmartFarm"
#define WIFI_CONFIG_AP_PASS ""  // Để trống = mạng mở
#define WIFI_CONNECT_TIMEOUT 20000  // 10 giây

// Thông tin WiFi (backup - nếu không dùng webserver)
//extern const char* WIFI_SSID;
//extern const char* WIFI_PASSWORD;

// Thông tin ThingsBoard
extern const char* THINGSBOARD_SERVER;
extern const char* TOKEN;
constexpr uint16_t THINGSBOARD_PORT = 1883U;

// Kích thước buffer MQTT
constexpr uint16_t MAX_MESSAGE_SIZE = 256U;

// Tốc độ baud của Serial
constexpr uint32_t SERIAL_BAUD = 115200U;

// Thời gian gửi telemetry
constexpr uint16_t TELEMETRY_INTERVAL = 8000U;

// Địa chỉ MAC của các Slave
extern const uint8_t SLAVE1_MAC[6];
extern const uint8_t SLAVE2_MAC[6];

// Kích thước của task RTOS
constexpr uint32_t THINGSBOARD_TASK_STACK_SIZE = 8192U;
constexpr uint32_t RPC_TASK_STACK_SIZE = 4096U;

#endif // CONFIG_H