#include "wifi_manager.h"

WiFiManager::WiFiManager(const char* ssid, const char* password)
  : ssid(ssid), 
    password(password), 
    connectionAttempts(0), 
    connected(false),
    currentChannel(0) ,
    primaryDNS(8, 8, 8, 8),      // Google DNS
    secondaryDNS(1, 1, 1, 1) {   // Cloudflare DNS
}

void WiFiManager::setCustomDNS(const IPAddress& primary, const IPAddress& secondary) {
  primaryDNS = primary;
  secondaryDNS = secondary;
  Serial.println("Custom DNS servers set");
}

bool WiFiManager::connect() {
  Serial.print("Connecting to WiFi network: ");
  Serial.println(ssid);
  
  // Thiết lập chế độ WiFi là AP + STA để duy trì ESP-NOW và kết nối internet
  WiFi.mode(WIFI_AP_STA);
  // Lấy địa chỉ IP động từ DHCP
  IPAddress localIP;
  IPAddress gateway;
  IPAddress subnet(255, 255, 255, 0);
  if (!WiFi.config(INADDR_NONE, INADDR_NONE, INADDR_NONE, primaryDNS, secondaryDNS)) {
    Serial.println("DNS Configuration failed");
  }
  WiFi.begin(ssid, password);
  
  // Đợi kết nối với timeout
  uint8_t attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 20) {
    delay(500);
    Serial.print(".");
    attempts++;
  }
  
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nConnected to WiFi successfully");
    Serial.print("IP address: ");
    Serial.println(WiFi.localIP());
    // Kiểm tra DNS bằng cách phân giải tên miền
    IPAddress resolvedIP;
    Serial.print("Testing DNS with app.coreiot.io: ");
    if (WiFi.hostByName("app.coreiot.io", resolvedIP)) {
      Serial.print("Resolved to IP: ");
      Serial.println(resolvedIP.toString());
    } else {
      Serial.println("DNS resolution failed!");
    }
    // Lưu kênh hiện tại
    currentChannel = WiFi.channel();
    Serial.print("Operating on WiFi channel: ");
    Serial.println(currentChannel);
    
    connected = true;
    connectionAttempts = 0;
    return true;
  } else {
    Serial.println("\nFailed to connect to WiFi");
    connected = false;
    return false;
  }
}

bool WiFiManager::isConnected() {
  return WiFi.status() == WL_CONNECTED;
}

bool WiFiManager::reconnect() {
  connectionAttempts++;
  
  if (connectionAttempts > 10) {
    Serial.println("Too many reconnection attempts, rebooting...");
    delay(1000);
    ESP.restart();
    return false;
  }
  
  Serial.println("Reconnecting to WiFi...");
  WiFi.disconnect();
  delay(500);
  return connect();
}

uint8_t WiFiManager::getCurrentChannel() const {
  return currentChannel;
}

void WiFiManager::loop() {
  if (WiFi.status() != WL_CONNECTED && connected) {
    connected = false;
    Serial.println("WiFi connection lost");
    reconnect();
  } else if (WiFi.status() == WL_CONNECTED && !connected) {
    connected = true;
    currentChannel = WiFi.channel();
    connectionAttempts = 0;
    Serial.println("WiFi reconnected");
    Serial.print("Current channel: ");
    Serial.println(currentChannel);
  }
  
  // Kiểm tra nếu kênh đã thay đổi
  if (connected && WiFi.channel() != currentChannel) {
    currentChannel = WiFi.channel();
    Serial.print("WiFi channel changed to: ");
    Serial.println(currentChannel);
  }
}

bool WiFiManager::getStatus() const {
  return connected;
}

String WiFiManager::getMACAddress() const {
  return WiFi.macAddress();
}