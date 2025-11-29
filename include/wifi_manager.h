#ifndef WIFI_MANAGER_H
#define WIFI_MANAGER_H

#include <Arduino.h>
#include <WiFi.h>
#include "config.h"

class WiFiManager {
private:
  const char* ssid;
  const char* password;
  uint8_t connectionAttempts;
  bool connected;
  uint8_t currentChannel;
  IPAddress primaryDNS;    // Thêm biến cho DNS chính
  IPAddress secondaryDNS;  // Thêm biến cho DNS phụ

public:
  void setCustomDNS(const IPAddress& primary, const IPAddress& secondary);
  WiFiManager(const char* ssid, const char* password);

  
  // Kết nối WiFi
  bool connect();
  
  // Kiểm tra kết nối
  bool isConnected();
  
  // Thử kết nối lại
  bool reconnect();
  
  // Lấy kênh WiFi hiện tại
  uint8_t getCurrentChannel() const;
  
  // Xử lý WiFi trong vòng lặp chính
  void loop();
  
  // Trạng thái của kết nối WiFi
  bool getStatus() const;
  
  // Lấy địa chỉ MAC của thiết bị
  String getMACAddress() const;
};

#endif // WIFI_MANAGER_H