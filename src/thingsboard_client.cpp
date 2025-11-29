#include "../include/thingsboard_client.h"
#include "../include/espnow_manager.h"

#include "../include/config.h"


// Đối tượng external từ espnow_manager.cpp
extern ESPNowManager* espnowManager;

// Khởi tạo instance tĩnh
ThingsBoardClient* ThingsBoardClient::instance = nullptr;

// Định nghĩa các biến static constexpr
const char ThingsBoardClient::LED_STATE_ATTR[] = "ledState";
const char ThingsBoardClient::PUMP_STATE_ATTR[] = "pumpState";
const char ThingsBoardClient::RELAY_STATE_ATTR[] = "relayState";
const char ThingsBoardClient::SLAVE1_PUMP_STATE_ATTR[] = "slavePumpState";
const char ThingsBoardClient::SLAVE2_RELAY_STATE_ATTR[] = "slave2RelayState";
const char ThingsBoardClient::SLAVE2_LED_STATE_ATTR[]   = "ledState2";

// Định nghĩa mảng static constexpr
const std::array<const char*, 6> ThingsBoardClient::SHARED_ATTRIBUTES_LIST = {
    LED_STATE_ATTR,
    PUMP_STATE_ATTR,
    RELAY_STATE_ATTR,
    SLAVE1_PUMP_STATE_ATTR,
    SLAVE2_RELAY_STATE_ATTR,
    SLAVE2_LED_STATE_ATTR   // *** THÊM MỚI
};

ThingsBoardClient::ThingsBoardClient(const char* server, const char* token, uint16_t port, system_state_t* systemState, SemaphoreHandle_t dataMutex)
  : server(server),
    token(token),
    port(port),
    connected(false),
    lastTelemetryTime(0),
    systemState(systemState),
    dataMutex(dataMutex)
     {
  

  // Lưu lại đối tượng hiện tại để callback có thể truy cập
  instance = this;

  // Khởi tạo MQTT client
  mqttClient = new Arduino_MQTT_Client(wifiClient);
  
  // Khởi tạo ThingsBoard client
  tb = new ThingsBoard(*mqttClient, MAX_MESSAGE_SIZE, MAX_MESSAGE_SIZE);
}


ThingsBoardClient::~ThingsBoardClient() {
  disconnect();
  delete tb;
  delete mqttClient;
 
  instance = nullptr;
}



// Gửi attribute thông thường (client attribute)
bool ThingsBoardClient::sendAttributeData(const char* attributeName, bool value) {
    if (!connected) {
        return false;
    }
    
    Serial.print("Sending attribute: ");
    Serial.print(attributeName);
    Serial.print(" = ");
    Serial.println(value ? "true" : "false");
    
    return tb->sendAttributeData(attributeName, value);
}

bool ThingsBoardClient::sendAttributeData(const char* attributeName, float value) {
    if (!connected) {
        return false;
    }
    
    Serial.print("Sending attribute: ");
    Serial.print(attributeName);
    Serial.print(" = ");
    Serial.println(value);
    
    return tb->sendAttributeData(attributeName, value);
}

bool ThingsBoardClient::sendAttributeData(const char* attributeName, int value) {
    if (!connected) {
        return false;
    }
    
    Serial.print("Sending attribute: ");
    Serial.print(attributeName);
    Serial.print(" = ");
    Serial.println(value);
    
    return tb->sendAttributeData(attributeName, value);
}

// Gửi "shared" attribute (nhưng thực tế là client attribute)
bool ThingsBoardClient::sendSharedAttributeData(const char* attributeName, bool value) {
    if (!connected || !tb) {
        return false;
    }
    
    Serial.print("Sending client attribute: ");
    Serial.print(attributeName);
    Serial.print(" = ");
    Serial.println(value ? "true" : "false");
    
    // Tạo JSON cho attribute
    StaticJsonDocument<64> jsonDoc;
    jsonDoc[attributeName] = value;
    
    // Chuyển JSON thành chuỗi
    char payload[64];
    serializeJson(jsonDoc, payload);
    
    // Gửi đến MQTT topic của CLIENT attributes
    return mqttClient->publish("v1/devices/me/attributes", (const uint8_t*)payload, strlen(payload));
}

bool ThingsBoardClient::sendSharedAttributeData(const char* attributeName, float value) {
    if (!connected || !tb) {
        return false;
    }
    
    Serial.print("Sending client attribute: ");
    Serial.print(attributeName);
    Serial.print(" = ");
    Serial.println(value);
    
    // Tạo JSON cho attribute
    StaticJsonDocument<64> jsonDoc;
    jsonDoc[attributeName] = value;
    
    // Chuyển JSON thành chuỗi
    char payload[64];
    serializeJson(jsonDoc, payload);
    
    // Gửi đến MQTT topic của CLIENT attributes
    return mqttClient->publish("v1/devices/me/attributes", (const uint8_t*)payload, strlen(payload));
}

bool ThingsBoardClient::sendSharedAttributeData(const char* attributeName, int value) {
    if (!connected || !tb) {
        return false;
    }
    
    Serial.print("Sending client attribute: ");
    Serial.print(attributeName);
    Serial.print(" = ");
    Serial.println(value);
    
    // Tạo JSON cho attribute
    StaticJsonDocument<64> jsonDoc;
    jsonDoc[attributeName] = value;
    
    // Chuyển JSON thành chuỗi
    char payload[64];
    serializeJson(jsonDoc, payload);
    
    // Gửi đến MQTT topic của CLIENT attributes
    return mqttClient->publish("v1/devices/me/attributes", (const uint8_t*)payload, strlen(payload));
}

// Cập nhật attribute từ Slave
bool ThingsBoardClient::updateSlaveAttribute(uint8_t slaveId, const char* attributeName, bool value) {
    if (!connected || !tb) {
        Serial.println("Cannot update slave attribute: not connected or client not initialized");
        return false;
    }
    
    Serial.print("Updating attribute from Slave ");
    Serial.print(slaveId);
    Serial.print(": ");
    Serial.print(attributeName);
    Serial.print(" = ");
    Serial.println(value ? "true" : "false");
    
    if (slaveId == 1) {
        if (strcmp(attributeName, "pumpState") == 0) {
            if (xSemaphoreTake(dataMutex, portMAX_DELAY) == pdTRUE) {
                // Cập nhật state trong bộ nhớ
                systemState->slavePumpState = value;
                xSemaphoreGive(dataMutex);
                
                // Gửi client attribute lên ThingsBoard
                return sendSharedAttributeData("slavePumpState", value);
            } else {
                Serial.println("Failed to take mutex in updateSlaveAttribute");
                return false;
            }
        }
    } else if (slaveId == 2) {
        if (strcmp(attributeName, "relayState") == 0) {
            if (xSemaphoreTake(dataMutex, portMAX_DELAY) == pdTRUE) {
                // Cập nhật state trong bộ nhớ
                systemState->slave2RelayState = value;
                xSemaphoreGive(dataMutex);
                
                // Gửi client attribute lên ThingsBoard
                return sendSharedAttributeData("slave2RelayState", value);
            } else {
                Serial.println("Failed to take mutex in updateSlaveAttribute");
                return false;
            }
        }
    } else if (strcmp(attributeName, "ledState2") == 0) {
            if (xSemaphoreTake(dataMutex, portMAX_DELAY) == pdTRUE) {
                systemState->slave2LedState = value;
                xSemaphoreGive(dataMutex);
            }
            return sendSharedAttributeData("ledState2", value);
    }
    
    Serial.println("Unknown slave ID or attribute name");
    return false;
}

bool ThingsBoardClient::updateSlaveAttribute(uint8_t slaveId, const char* attributeName, float value) {
    if (!connected || !tb) {
        Serial.println("Cannot update slave attribute: not connected or client not initialized");
        return false;
    }
    
    Serial.print("Updating telemetry from Slave ");
    Serial.print(slaveId);
    Serial.print(": ");
    Serial.print(attributeName);
    Serial.print(" = ");
    Serial.println(value);
    
    // Cập nhật dữ liệu telemetry
    if (slaveId == 1) {
        if (strcmp(attributeName, "temperature") == 0) {
            if (xSemaphoreTake(dataMutex, portMAX_DELAY) == pdTRUE) {
                systemState->temperature = value;
                xSemaphoreGive(dataMutex);
                return tb->sendTelemetryData(attributeName, value);
            }
        } else if (strcmp(attributeName, "humidity") == 0) {
            if (xSemaphoreTake(dataMutex, portMAX_DELAY) == pdTRUE) {
                systemState->humidity = value;
                xSemaphoreGive(dataMutex);
                return tb->sendTelemetryData(attributeName, value);
            }
        }
    } else if (slaveId == 2) {
        // Hiện tại Slave 2 không gửi dữ liệu float, nhưng chuẩn bị cho tương lai
        return tb->sendTelemetryData(attributeName, value);
    }
    
    Serial.println("Failed to take mutex or unknown attribute");
    return false;
}

bool ThingsBoardClient::updateSlaveAttribute(uint8_t slaveId, const char* attributeName, int value) {
    if (!connected || !tb) {
        Serial.println("Cannot update slave attribute: not connected or client not initialized");
        return false;
    }
    
    Serial.print("Updating telemetry from Slave ");
    Serial.print(slaveId);
    Serial.print(": ");
    Serial.print(attributeName);
    Serial.print(" = ");
    Serial.println(value);
    
    // Cập nhật dữ liệu telemetry
    if (slaveId == 1) {
        if (strcmp(attributeName, "soilMoisture") == 0) {
            if (xSemaphoreTake(dataMutex, portMAX_DELAY) == pdTRUE) {
                systemState->soilMoisture = value;
                xSemaphoreGive(dataMutex);
                return tb->sendTelemetryData(attributeName, value);
            }
        } else if (strcmp(attributeName, "lightLevel") == 0) {
            if (xSemaphoreTake(dataMutex, portMAX_DELAY) == pdTRUE) {
                systemState->lightLevel = value;
                xSemaphoreGive(dataMutex);
                return tb->sendTelemetryData(attributeName, value);
            }
        }
    } else if (slaveId == 2) {
        // Hiện tại Slave 2 không gửi dữ liệu int, nhưng chuẩn bị cho tương lai
        return tb->sendTelemetryData(attributeName, value);
    }
    
    Serial.println("Failed to take mutex or unknown attribute");
    return false;
}

void ThingsBoardClient::processSharedAttributes(const Shared_Attribute_Data &data) {
    Serial.println("Processing shared attributes...");
    for (auto it = data.begin(); it != data.end(); ++it) {
        Serial.print("Received attribute: ");
        Serial.print(it->key().c_str());
        Serial.print(" = ");
        Serial.println(it->value().as<String>());
        const char* attrName = it->key().c_str();
        
        if (strcmp(attrName, LED_STATE_ATTR) == 0) {
            bool newState = it->value().as<bool>();
            xSemaphoreTake(dataMutex, portMAX_DELAY);
            systemState->ledState = newState;
            digitalWrite(LED_PIN, systemState->ledState ? HIGH : LOW);
            xSemaphoreGive(dataMutex);
            
            Serial.print("LED state set to: ");
            Serial.println(newState);
        } 
        else if (strcmp(attrName, RELAY_STATE_ATTR) == 0) {
            bool newState = it->value().as<bool>();
            xSemaphoreTake(dataMutex, portMAX_DELAY);
            systemState->relayState = newState;
            digitalWrite(RELAY_PIN, systemState->relayState ? HIGH : LOW);
            xSemaphoreGive(dataMutex);
            
            Serial.print("Relay state set to: ");
            Serial.println(newState);
        }
        else if (strcmp(attrName, PUMP_STATE_ATTR) == 0) {
            bool newState = it->value().as<bool>();
            xSemaphoreTake(dataMutex, portMAX_DELAY);
            systemState->pumpState = newState;
            digitalWrite(RELAY_MODULE_CH1, systemState->pumpState ? HIGH : LOW);
            xSemaphoreGive(dataMutex);
            
            Serial.print("Pump state set to: ");
            Serial.println(newState);
        } 
        else if (strcmp(attrName, SLAVE1_PUMP_STATE_ATTR) == 0) {
            bool newState = it->value().as<bool>();
            xSemaphoreTake(dataMutex, portMAX_DELAY);
            systemState->slavePumpState = newState;
            xSemaphoreGive(dataMutex);
            
            // Gửi lệnh điều khiển máy bơm đến Slave 1
            if (espnowManager && espnowManager->isInitialized()) {
                espnowManager->sendPumpCommand(newState);
            }
            
            Serial.print("Slave pump state set to: ");
            Serial.println(newState);
        }
        else if (strcmp(attrName, SLAVE2_RELAY_STATE_ATTR) == 0) {
            bool newState = it->value().as<bool>();
            xSemaphoreTake(dataMutex, portMAX_DELAY);
            systemState->slave2RelayState = newState;
            xSemaphoreGive(dataMutex);
            
            // Gửi lệnh điều khiển relay đến Slave 2
            if (espnowManager && espnowManager->isInitialized()) {
                espnowManager->sendRelayCommand(newState);
            }
            
            Serial.print("Slave2 relay state set to: ");
            Serial.println(newState);
        }
        else if (strcmp(attrName, SLAVE2_LED_STATE_ATTR) == 0) {
            bool newState = it->value().as<bool>();
            xSemaphoreTake(dataMutex, portMAX_DELAY);
            systemState->slave2LedState = newState;
            xSemaphoreGive(dataMutex);

            // Gửi lệnh điều khiển LED đến Slave 2 qua ESP-NOW
            if (espnowManager && espnowManager->isInitialized()) {
                espnowManager->sendLedCommand(newState);
            }

           
        }
        
    }
}

void ThingsBoardClient::setupSharedAttributeCallbacks() {
    if (!tb || !tb->connected()) {
        Serial.println("Cannot setup shared attribute callbacks: not connected");
        return;
    }
    Serial.println("Setting up shared attribute callbacks...");
    const Shared_Attribute_Callback attributes_callback(
        [this](const Shared_Attribute_Data &data) { this->processSharedAttributes(data); },
        SHARED_ATTRIBUTES_LIST.cbegin(),
        SHARED_ATTRIBUTES_LIST.cend()
    );
    if (!tb->Shared_Attributes_Subscribe(attributes_callback)) {
        Serial.println("Failed to subscribe for shared attribute updates");
    } else {
        Serial.println("Successfully subscribed for shared attributes");
    }
    const Attribute_Request_Callback attribute_shared_request_callback(
        [this](const Shared_Attribute_Data &data) { this->processSharedAttributes(data); },
        SHARED_ATTRIBUTES_LIST.cbegin(),
        SHARED_ATTRIBUTES_LIST.cend()
    );
    if (!tb->Shared_Attributes_Request(attribute_shared_request_callback)) {
        Serial.println("Failed to request for shared attributes");
    } else {
        Serial.println("Successfully requested shared attributes");
    }
}
bool ThingsBoardClient::connect() {
    if (tb->connected()) {
        return true;
    }
    
    
    Serial.print("Connecting to ThingsBoard (");
    Serial.print(server);
    Serial.print(") with token ");
    Serial.println(token);
    
    if (!tb->connect(server, token, port)) {
        Serial.println("Failed to connect to ThingsBoard");
        connected = false;
        return false;
    }
    
    Serial.println("Connected to ThingsBoard");
    
    // Thiết lập RPC callbacks
    setupRPCCallbacks();
    
    // Thiết lập shared attribute callbacks
    setupSharedAttributeCallbacks();
    
    // Gửi thông tin MAC address
    // tb->sendAttributeData("macAddress", WiFi.macAddress().c_str());
    
    connected = true;
    return true;
}



bool ThingsBoardClient::isConnected() {
    return tb->connected();
}

void ThingsBoardClient::disconnect() {
    if (connected) {
        tb->disconnect();
        connected = false;
        Serial.println("Disconnected from ThingsBoard");
    }
}

bool ThingsBoardClient::sendTelemetry() {
    if (!connected || !tb) {
        return false;
    }
    
    unsigned long currentTime = millis();
    if (currentTime - lastTelemetryTime < TELEMETRY_INTERVAL) {
        return true;  // Chưa đến lúc gửi
    }
    
    lastTelemetryTime = currentTime;
    Serial.println("Sending data to ThingsBoard...");
    
    bool success = true;
    
    if (xSemaphoreTake(dataMutex, pdMS_TO_TICKS(1000)) == pdTRUE) {
        // Master telemetry
        tb->sendTelemetryData("masterLedState", systemState->ledState);
        tb->sendTelemetryData("masterRelayState", systemState->relayState);
        
        // Slave 1 telemetry
        tb->sendTelemetryData("temperature", systemState->temperature);
        tb->sendTelemetryData("humidity", systemState->humidity);
        tb->sendTelemetryData("soilMoisture", systemState->soilMoisture);
        tb->sendTelemetryData("lightLevel", systemState->lightLevel);
        tb->sendTelemetryData("slave1PumpState", systemState->slavePumpState);
        
        // Slave 2 telemetry
        tb->sendTelemetryData("slave2RelayState", systemState->slave2RelayState);
        tb->sendTelemetryData("ledState2",        systemState->slave2LedState);
        
        xSemaphoreGive(dataMutex);
        
        Serial.println("✅ Telemetry sent");
        return true;
    } else {
        Serial.println("❌ Failed to acquire mutex for telemetry");
        return false;
    }
}

bool ThingsBoardClient::sendClientAttributes() {
    if (!tb || !connected) return false;
    
    bool success = true;
    success &= sendSharedAttributeData("ledState", systemState->ledState);
    success &= sendSharedAttributeData("relayState", systemState->relayState);
    success &= sendSharedAttributeData("pumpState", systemState->pumpState);
    
    return success;
}

bool ThingsBoardClient::sendSlave1Attributes() {
    if (!tb || !connected) return false;
    
    return sendSharedAttributeData("slavePumpState", systemState->slavePumpState);
}

bool ThingsBoardClient::sendSlave2Attributes() {
    if (!tb || !connected) return false;

    bool success = true;
    success &= sendSharedAttributeData("slave2RelayState", systemState->slave2RelayState);
    success &= sendSharedAttributeData("ledState2",        systemState->slave2LedState);

    return success;
}


void ThingsBoardClient::processRPC() {
    if (connected) {
        tb->loop();
    }
}

void ThingsBoardClient::loop() {
    // Kiểm tra kết nối
    if (!connected) {
        connect();
        return;
    }
    
    // Xử lý RPC
    processRPC();
   
    // Gửi dữ liệu telemetry
    sendTelemetry();
    
}

void ThingsBoardClient::setupRPCCallbacks() {
    // Mảng các callback
    const std::array<RPC_Callback, 6> callbacks = {{
        { "setLedState",         setLedState },
        { "setRelayState",       setRelayState },
        { "setPumpState",        setPumpState },
        { "setSlavePumpState",   setSlavePumpState },
        { "setSlave2RelayState", setSlave2RelayState },
        { "setSlave2LedState",   setSlave2LedState }  // **MỚI**
    }};
    
    // Đăng ký RPC callbacks
    if (!tb->RPC_Subscribe(callbacks.cbegin(), callbacks.cend())) {
        Serial.println("Failed to subscribe for RPC");
    } else {
        Serial.println("Subscribed for RPC successfully");
    }
}

// Các hàm callback xử lý RPC
RPC_Response ThingsBoardClient::setLedState(const RPC_Data &data) {
    Serial.println("Received LED control command from ThingsBoard");
    bool newState = data;
    
    if (instance && instance->systemState) {
        if (xSemaphoreTake(instance->dataMutex, portMAX_DELAY) == pdTRUE) {
            instance->systemState->ledState = newState;
            xSemaphoreGive(instance->dataMutex);
            
            // Thay đổi trạng thái LED
            digitalWrite(LED_PIN, newState);
            
            Serial.print("LED state changed to: ");
            Serial.println(newState ? "ON" : "OFF");
        }
    }
    
    return RPC_Response("setLedSwitchValue", newState);
}

RPC_Response ThingsBoardClient::setRelayState(const RPC_Data &data) {
    Serial.println("Received Relay control command from ThingsBoard");
    bool newState = data;
    
    if (instance && instance->systemState) {
        if (xSemaphoreTake(instance->dataMutex, portMAX_DELAY) == pdTRUE) {
            instance->systemState->relayState = newState;
            xSemaphoreGive(instance->dataMutex);
            
            // Thay đổi trạng thái Relay
            digitalWrite(RELAY_PIN, newState);
            
            Serial.print("Relay state changed to: ");
            Serial.println(newState ? "ON" : "OFF");
        }
    }
    
    return RPC_Response("setRelaySwitchValue", newState);
}

RPC_Response ThingsBoardClient::setPumpState(const RPC_Data &data) {
    Serial.println("Received Pump control command from ThingsBoard");
    bool newState = data;
    
    if (instance && instance->systemState) {
        if (xSemaphoreTake(instance->dataMutex, portMAX_DELAY) == pdTRUE) {
            instance->systemState->pumpState = newState;
            xSemaphoreGive(instance->dataMutex);
            
            // Thay đổi trạng thái bơm
            digitalWrite(RELAY_MODULE_CH1, newState);
            
            Serial.print("Pump state changed to: ");
            Serial.println(newState ? "ON" : "OFF");
        }
    }
    
    return RPC_Response("setPumpState", newState);
}

RPC_Response ThingsBoardClient::setSlavePumpState(const RPC_Data &data) {
  Serial.println("\n========================================");
  Serial.println("🎯 RPC: Received Slave Pump Command");
  Serial.println("========================================");
  
  bool newState = data;
  Serial.printf("Requested state: %s\n", newState ? "ON" : "OFF");
  
  if (instance && instance->systemState && espnowManager) {
    Serial.println("✅ All objects are valid");
    
    // Kiểm tra ESP-NOW đã init chưa
    if (espnowManager->isInitialized()) {
      Serial.println("✅ ESP-NOW is initialized");
      
      // Gửi lệnh đến Slave 1
      Serial.println("📡 Calling sendPumpCommand()...");
      if (espnowManager->sendPumpCommand(newState)) {
        Serial.println("✅ sendPumpCommand() returned true");
        
        // Cập nhật trạng thái
        if (xSemaphoreTake(instance->dataMutex, portMAX_DELAY) == pdTRUE) {
          instance->systemState->slavePumpState = newState;
          xSemaphoreGive(instance->dataMutex);
          Serial.println("✅ State updated in system");
        }
      } else {
        Serial.println("❌ sendPumpCommand() returned false");
      }
    } else {
      Serial.println("❌ ESP-NOW is NOT initialized!");
    }
  } else {
    Serial.println("❌ ERROR: Null pointer detected!");
    if (!instance) Serial.println("  - instance is NULL");
    if (!instance->systemState) Serial.println("  - systemState is NULL");
    if (!espnowManager) Serial.println("  - espnowManager is NULL");
  }
  
  Serial.println("========================================\n");
  return RPC_Response("setSlavePumpState", newState);
}

RPC_Response ThingsBoardClient::setSlave2RelayState(const RPC_Data &data) {
    Serial.println("\n========================================");
    Serial.println("🎯 RPC: Received Slave 2 Relay Command");
    Serial.println("========================================");
    
    bool newState = data;
    Serial.printf("Requested state: %s\n", newState ? "ON" : "OFF");
    
    // ✅ Kiểm tra tất cả điều kiện
    if (!instance) {
        Serial.println("❌ ERROR: instance is NULL");
        return RPC_Response("setSlave2RelayState", false);
    }
    
    if (!instance->systemState) {
        Serial.println("❌ ERROR: systemState is NULL");
        return RPC_Response("setSlave2RelayState", false);
    }
    
    if (!espnowManager) {
        Serial.println("❌ ERROR: espnowManager is NULL");
        return RPC_Response("setSlave2RelayState", false);
    }
    
    if (!espnowManager->isInitialized()) {
        Serial.println("❌ ERROR: ESP-NOW not initialized");
        return RPC_Response("setSlave2RelayState", false);
    }
    
    Serial.println("✅ All pre-checks passed");
    
    // In thông tin peer
    esp_now_peer_info_t peerInfo;
    if (esp_now_get_peer(SLAVE2_MAC, &peerInfo) == ESP_OK) {
        Serial.printf("✅ Slave 2 peer exists on channel: %d\n", peerInfo.channel);
        Serial.printf("   MAC: %02X:%02X:%02X:%02X:%02X:%02X\n",
                     SLAVE2_MAC[0], SLAVE2_MAC[1], SLAVE2_MAC[2],
                     SLAVE2_MAC[3], SLAVE2_MAC[4], SLAVE2_MAC[5]);
    } else {
        Serial.println("⚠️ WARNING: Slave 2 peer not found!");
    }
    
    // Gửi lệnh
    Serial.println("📡 Sending relay command...");
    bool success = espnowManager->sendRelayCommand(newState);
    
    if (success) {
        Serial.println("✅ Command sent successfully");
        
        if (xSemaphoreTake(instance->dataMutex, portMAX_DELAY) == pdTRUE) {
            instance->systemState->slave2RelayState = newState;
            xSemaphoreGive(instance->dataMutex);
            Serial.println("✅ State updated in system");
        }
    } else {
        Serial.println("❌ Command failed to send");
    }
    
    Serial.println("========================================\n");
    return RPC_Response("setSlave2RelayState", newState);
}
RPC_Response ThingsBoardClient::setSlave2LedState(const RPC_Data &data) {
   
    Serial.println("🔵 RPC: setSlave2LedState");
    Serial.println("========================================");
    
    if (!instance || !instance->systemState) {
        Serial.println("❌ Error: Instance or systemState is NULL!");
        return RPC_Response("error", "System not initialized");
    }
    
    // Lấy giá trị từ RPC request
    bool ledState = data["params"];
    Serial.printf("📝 Requested LED state: %s\n", ledState ? "ON" : "OFF");
    
    // Gửi lệnh qua ESP-NOW đến Slave 2
    extern ESPNowManager* espnowManager;
    
    if (espnowManager && espnowManager->isInitialized()) {
        Serial.println("📡 Sending LED command to Slave 2 via ESP-NOW...");
        
        if (espnowManager->sendLedCommand(ledState)) {
            Serial.println("✅ LED command sent successfully");
            Serial.println("⏳ Waiting for confirmation from Slave 2...");
            
            // Cập nhật trạng thái local
            if (xSemaphoreTake(instance->dataMutex, pdMS_TO_TICKS(1000)) == pdTRUE) {
                instance->systemState->slave2LedState = ledState;
                instance->sendSharedAttributeData("ledState2", ledState);

                xSemaphoreGive(instance->dataMutex);
            }
            
            Serial.println("========================================\n");
            return RPC_Response("success", ledState);
        } else {
            Serial.println("❌ Failed to send LED command");
            Serial.println("========================================\n");
            return RPC_Response("error", "Failed to send command to Slave 2");
        }
    } else {
        Serial.println("❌ ESP-NOW Manager not initialized!");
        Serial.println("========================================\n");
        return RPC_Response("error", "ESP-NOW not ready");
    }
}