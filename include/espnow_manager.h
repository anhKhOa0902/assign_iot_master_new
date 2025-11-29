#ifndef ESPNOW_MANAGER_H
#define ESPNOW_MANAGER_H

#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include "data_types.h"
#include "config.h"
#include <map>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/semphr.h>
#include <freertos/queue.h>



class ESPNowManager {
private:
  uint8_t wifiChannel = 0;
  bool initialized;
  
    // Callback functions cho sensor data
    typedef void (*BoolAttributeCallback)(uint8_t slaveId, const char* attributeName, bool value);
    typedef void (*FloatAttributeCallback)(uint8_t slaveId, const char* attributeName, float value);
    typedef void (*IntAttributeCallback)(uint8_t slaveId, const char* attributeName, int value);
    
    BoolAttributeCallback boolCallback;
    FloatAttributeCallback floatCallback;
    IntAttributeCallback intCallback;
    
    // Static instance để dùng trong static callbacks
    static ESPNowManager* instance;
  system_state_t* systemState;
  SemaphoreHandle_t dataMutex;
  
  // Thêm callbacks
    BoolAttributeUpdateCallback boolAttrCallback;
    FloatAttributeUpdateCallback floatAttrCallback;
    IntAttributeUpdateCallback intAttrCallback;

  // Callback trong class
  static void staticOnDataRecvCallback(const uint8_t *mac, const uint8_t *incomingData, int len);
  static void staticOnDataSentCallback(const uint8_t *mac_addr, esp_now_send_status_t status);
  ;
  
  // Không tĩnh - được gọi bởi callback tĩnh
  void handleDataReceived(const uint8_t *mac, const uint8_t *incomingData, int len);
  void handleDataSent(const uint8_t *mac_addr, esp_now_send_status_t status);

public:
  ESPNowManager(system_state_t* systemState, SemaphoreHandle_t dataMutex);
  
  // Khởi tạo ESP-NOW
  bool init(uint8_t channel);
  
  bool addPeer(const uint8_t* peerMacAddress, uint8_t channel, bool encrypt = false);
 
  // Kiểm tra xem có phải địa chỉ MAC của slave 1 hay không
  bool isSlave1(const uint8_t* mac);
  
  // Kiểm tra xem có phải địa chỉ MAC của slave 2 hay không
  bool isSlave2(const uint8_t* mac);
  // Thêm các phương thức đặt callback
    void setBoolAttributeCallback(BoolAttributeUpdateCallback callback) {
        boolAttrCallback = callback;
    }
    
    void setFloatAttributeCallback(FloatAttributeUpdateCallback callback) {
        floatAttrCallback = callback;
    }
    
    void setIntAttributeCallback(IntAttributeUpdateCallback callback) {
        intAttrCallback = callback;
    }
  
  // Gửi lệnh điều khiển máy bơm đến Slave 1
  bool sendPumpCommand(bool state);
  
  // Gửi lệnh điều khiển relay đến Slave 2
  bool sendRelayCommand(bool state);
  bool sendLedCommand(bool state);
  // Cập nhật kênh nếu kênh WiFi thay đổi
  bool updateChannel(uint8_t newChannel);
  bool isInitialized () { return initialized; }

    // Cấu trúc sensor data với version info và OTA status
    typedef struct extended_sensor_data {
        // Dữ liệu sensor cơ bản
        float temperature;
        float humidity;
        int soilMoisture;
        int lightLevel;
        bool pumpState;
        uint8_t deviceId;
        
        
        
        
        
    } __attribute__((packed)) extended_sensor_data_t;

    // Cấu trúc pump command với acknowledge
    typedef struct extended_pump_command {
        bool pumpState;               // Trạng thái pump
        uint32_t command_id;          // ID command để track response
        uint32_t timestamp;           // Timestamp command
        uint8_t retry_count;          // Số lần retry
        bool require_ack;             // Yêu cầu ACK response
               // Checksum
    } __attribute__((packed)) extended_pump_command_t;

    // Cấu trúc ACK response
    typedef struct command_ack {
        uint32_t command_id;          // ID command được ACK
        bool success;                 // Thành công hay không
        uint8_t error_code;           // Mã lỗi nếu thất bại
        uint32_t timestamp;           // Timestamp response
        
    } __attribute__((packed)) command_ack_t;

   

    // Constants
    #define MAX_PEERS 10              // Số lượng peers tối đa
  
    #define PACKET_RETRY_MAX 3        // Số lần retry tối đa
    #define PACKET_TIMEOUT 5000       // Timeout cho packet (5 seconds)
};

#endif // ESPNOW_MANAGER_H