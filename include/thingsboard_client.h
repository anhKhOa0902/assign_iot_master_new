#ifndef THINGSBOARD_CLIENT_H
#define THINGSBOARD_CLIENT_H

#include <Arduino.h>
#include <WiFi.h>
#include <Arduino_MQTT_Client.h>
#include <ThingsBoard.h>
#include "config.h"
#include "data_types.h"
#include <array>

// Số lượng shared attributes tối đa
constexpr uint8_t MAX_ATTRIBUTES = 10U;
// Danh sách shared attributes cần theo dõi
constexpr std::array<const char*, MAX_ATTRIBUTES> SHARED_ATTRIBUTES = {
      "ledState",
      "relayState", 
      "pumpState",
      "updateInterval",
      "firmwareVersion",
      "temperature_threshold",
      "humidity_threshold",
      "soil_moisture_threshold",
      "light_threshold",
      "auto_mode"
  };
  // Timeout cho attribute request (microseconds)
  constexpr uint64_t REQUEST_TIMEOUT_MICROSECONDS = 10000U * 1000U;

  class ThingsBoardClient {
  private:

    // Thông tin kết nối
    const char* server;
    const char* token;
    uint16_t port;

    // Clients
    WiFiClient wifiClient;
    Arduino_MQTT_Client* mqttClient;
    ThingsBoard* tb;

    // Biến trạng thái
    bool connected;
    unsigned long lastTelemetryTime;
    bool lastSlavePumpState;
    bool lastSlave2RelayState;

    // Dữ liệu hệ thống
    system_state_t* systemState;
    SemaphoreHandle_t dataMutex;

    // Cài đặt callbacks
    void setupRPCCallbacks();
    void setupSharedAttributeCallbacks();

    bool sendClientAttributes();
    bool sendSlave1Attributes();
    bool sendSlave2Attributes();

  public:

    // Định nghĩa tên các shared attributes - chỉ khai báo
    static const char LED_STATE_ATTR[];
    static const char PUMP_STATE_ATTR[];
    static const char RELAY_STATE_ATTR[];
    static const char SLAVE1_PUMP_STATE_ATTR[];
    static const char SLAVE2_RELAY_STATE_ATTR[];
    static const char SLAVE2_LED_STATE_ATTR[];
    bool sendSharedAttributeData(const char* attributeName, bool value);
    bool sendSharedAttributeData(const char* attributeName, float value);
    bool sendSharedAttributeData(const char* attributeName, int value);

    bool sendAttributeData(const char* attributeName, bool value);
    bool sendAttributeData(const char* attributeName, float value);
    bool sendAttributeData(const char* attributeName, int value);

      // Phương thức cập nhật attributes từ Slave
    bool updateSlaveAttribute(uint8_t slaveId, const char* attributeName, bool value);
    bool updateSlaveAttribute(uint8_t slaveId, const char* attributeName, float value);
    bool updateSlaveAttribute(uint8_t slaveId, const char* attributeName, int value);
    // Danh sách shared attributes để đăng ký - chỉ khai báo
    static const std::array<const char*, 6> SHARED_ATTRIBUTES_LIST;

    ThingsBoardClient(const char* server, const char* token, uint16_t port, system_state_t* systemState, SemaphoreHandle_t dataMutex);
    ~ThingsBoardClient();

    // Kết nối đến ThingsBoard
    bool connect();

    // Kiểm tra kết nối
    bool isConnected();

    // Ngắt kết nối
    void disconnect();

    // Gửi dữ liệu telemetry
    bool sendTelemetry();

    // Xử lý RPC
    void processRPC();

    // Xử lý shared attributes
    void processSharedAttributes(const Shared_Attribute_Data &data);

    // Tác vụ chính
    void loop();

    // Callbacks cho các RPC
    static RPC_Response setLedState(const RPC_Data &data);
    static RPC_Response setRelayState(const RPC_Data &data);
    static RPC_Response setPumpState(const RPC_Data &data);
    static RPC_Response setSlavePumpState(const RPC_Data &data);
    static RPC_Response setSlave2RelayState(const RPC_Data &data);
  static RPC_Response setSlave2LedState(const RPC_Data &data);


    // Con trỏ tĩnh để callbacks có thể truy cập các phương thức của đối tượng
    static ThingsBoardClient* instance;
  };
#endif // THINGSBOARD_CLIENT_H