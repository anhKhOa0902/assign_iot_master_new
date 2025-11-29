#ifndef WIFI_WEBSERVER_H
#define WIFI_WEBSERVER_H

#include <Arduino.h>

// Cấu hình mặc định
#define DEFAULT_AP_SSID "ESP32_Config"
#define DEFAULT_AP_PASS ""  // Để trống = open network
#define DEFAULT_WIFI_TIMEOUT 20000  // 20 giây

/**
 * Hàm chính - Khởi động WiFi Manager
 */
bool wifi_web(const char* ap_ssid = DEFAULT_AP_SSID, 
              const char* ap_pass = DEFAULT_AP_PASS,
              uint32_t timeout_ms = DEFAULT_WIFI_TIMEOUT);

/**
 * Xóa thông tin WiFi đã lưu
 */
void wifi_clear_credentials();

/**
 * Kiểm tra trạng thái kết nối WiFi
 */
bool wifi_is_connected();

/**
 * Lấy thông tin WiFi đã lưu
 */
bool wifi_get_credentials(String &ssid, String &pass);

/**
 * Lấy WiFi channel hiện tại (dùng cho ESP-NOW)
 */
uint8_t wifi_get_channel();

#endif // WIFI_WEBSERVER_H