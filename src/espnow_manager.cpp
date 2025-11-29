#include "../include/espnow_manager.h"
#include "../include/displayOLED.h"

// Khởi tạo biến tĩnh
ESPNowManager* ESPNowManager::instance = nullptr;

ESPNowManager::ESPNowManager(system_state_t* systemState, SemaphoreHandle_t dataMutex)
  : wifiChannel(5),
    initialized(false),
    systemState(systemState),
    dataMutex(dataMutex)
   
    
     {
  // Lưu lại đối tượng hiện tại để có thể gọi từ callback tĩnh
  instance = this;

  
   
}
  
 // Khởi tạo ESP-NOW Manager
bool ESPNowManager::init(uint8_t channel) {
  wifiChannel = channel;
  Serial.println(wifiChannel);
  // Khởi tạo ESP-NOW
  if (esp_now_init() != ESP_OK) {
    Serial.println("Error initializing ESP-NOW ");

    return false;
  }
  
  // Đăng ký callback
  esp_now_register_recv_cb(staticOnDataRecvCallback);
  esp_now_register_send_cb(staticOnDataSentCallback);
  
  Serial.println("ESP-NOW initialized successfully");
  initialized = true;
  return true;
}

bool ESPNowManager::addPeer(const uint8_t* peerMacAddress, uint8_t channel, bool encrypt) {
  // Tạo cấu hình peer
  esp_now_peer_info_t peerInfo;
  memset(&peerInfo, 0, sizeof(esp_now_peer_info_t));
  memcpy(peerInfo.peer_addr, peerMacAddress, 6);
  peerInfo.channel = channel;
  peerInfo.encrypt = encrypt;
  
  // Thêm peer vào danh sách
  esp_err_t result = esp_now_add_peer(&peerInfo);
  if (result != ESP_OK) {
    // In địa chỉ MAC của peer để debug
    char macStr[18];
    snprintf(macStr, sizeof(macStr), "%02x:%02x:%02x:%02x:%02x:%02x",
             peerMacAddress[0], peerMacAddress[1], peerMacAddress[2], 
             peerMacAddress[3], peerMacAddress[4], peerMacAddress[5]);
    
    Serial.print("Failed to add peer: ");
    Serial.println(macStr);
    
    // Thử xóa peer trước nếu đã tồn tại
    esp_now_del_peer(peerMacAddress);
    
    // Thử thêm lại
    result = esp_now_add_peer(&peerInfo);
    if (result != ESP_OK) {
      Serial.println("Second attempt to add peer failed. Check MAC address.");
      return false;
    }
    Serial.println("Peer added on second attempt.");
  } else {
    Serial.println("Peer added successfully.");
  }
  
  return true;
}

bool ESPNowManager::isSlave1(const uint8_t* mac) {
  return memcmp(mac, SLAVE1_MAC, 6) == 0;
}

bool ESPNowManager::isSlave2(const uint8_t* mac) {
  return memcmp(mac, SLAVE2_MAC, 6) == 0;
}

bool ESPNowManager::sendPumpCommand(bool state) {
  pump_command_t cmd;
  cmd.pumpState = state;
  
  // ✅ LOG CHI TIẾT TRƯỚC KHI GỬI
  Serial.println("\n========== SENDING PUMP COMMAND ==========");
  Serial.printf("Target MAC: %02X:%02X:%02X:%02X:%02X:%02X\n",
                SLAVE1_MAC[0], SLAVE1_MAC[1], SLAVE1_MAC[2],
                SLAVE1_MAC[3], SLAVE1_MAC[4], SLAVE1_MAC[5]);
  Serial.printf("Command: %s\n", state ? "ON" : "OFF");
  Serial.printf("Data size: %d bytes\n", sizeof(pump_command_t));
  Serial.printf("Current WiFi channel: %d\n", WiFi.channel());
  
  // Kiểm tra peer đã được thêm chưa
  esp_now_peer_info_t peerInfo;
  if (esp_now_get_peer(SLAVE1_MAC, &peerInfo) == ESP_OK) {
    Serial.printf("✅ Peer exists on channel: %d\n", peerInfo.channel);
  } else {
    Serial.println("❌ WARNING: Peer not found!");
  }
  
  esp_err_t result = esp_now_send(SLAVE1_MAC, (uint8_t*)&cmd, sizeof(pump_command_t));
  
  if (result == ESP_OK) {
    Serial.println("✅ esp_now_send() returned ESP_OK");
    
    if (xSemaphoreTake(dataMutex, portMAX_DELAY) == pdTRUE) {
      systemState->slavePumpState = state;
      xSemaphoreGive(dataMutex);
    }
    
    Serial.println("==========================================\n");
    return true;
  } else {
    Serial.printf("❌ esp_now_send() FAILED with error: %d\n", result);
    Serial.println("Error codes:");
    Serial.println("  ESP_ERR_ESPNOW_NOT_INIT = 0x306A");
    Serial.println("  ESP_ERR_ESPNOW_ARG = 0x306B");
    Serial.println("  ESP_ERR_ESPNOW_INTERNAL = 0x306C");
    Serial.println("  ESP_ERR_ESPNOW_NO_MEM = 0x306D");
    Serial.println("  ESP_ERR_ESPNOW_NOT_FOUND = 0x306E");
    Serial.println("  ESP_ERR_ESPNOW_IF = 0x306F");
    Serial.println("==========================================\n");
    return false;
  }
}

bool ESPNowManager::sendRelayCommand(bool state) {
  control_command_t cmd;
  cmd.commandType = CMD_RELAY;
  cmd.state       = state;

  esp_err_t result = esp_now_send(SLAVE2_MAC, (uint8_t*)&cmd, sizeof(control_command_t));

  if (result == ESP_OK) {
    Serial.print("Relay command sent successfully: ");
    Serial.println(state ? "ON" : "OFF");

    if (xSemaphoreTake(dataMutex, portMAX_DELAY) == pdTRUE) {
      systemState->slave2RelayState = state;
      xSemaphoreGive(dataMutex);
    }
    return true;
  } else {
    Serial.print("Error sending relay command: ");
    Serial.println(result);
    return false;
  }
}

bool ESPNowManager::sendLedCommand(bool state) {
  control_command_t cmd;
  cmd.commandType = CMD_LED;
  cmd.state       = state;

  esp_err_t result = esp_now_send(SLAVE2_MAC, (uint8_t*)&cmd, sizeof(control_command_t));

  if (result == ESP_OK) {
    Serial.print("LED command sent successfully: ");
    Serial.println(state ? "ON" : "OFF");

    if (xSemaphoreTake(dataMutex, portMAX_DELAY) == pdTRUE) {
      systemState->slave2LedState = state;
      xSemaphoreGive(dataMutex);
    }
    return true;
  } else {
    Serial.print("Error sending LED command: ");
    Serial.println(result);
    return false;
  }
}
bool ESPNowManager::updateChannel(uint8_t newChannel) {
  if (wifiChannel != newChannel) {
    wifiChannel = newChannel;
    Serial.print("Updating ESP-NOW channel to: ");
    Serial.println(newChannel);
    
    // Cập nhật kênh của các peer hiện có
    esp_now_peer_info_t peerInfo;
    
    // Cập nhật Slave 1
    if (esp_now_get_peer(SLAVE1_MAC, &peerInfo) == ESP_OK) {
      esp_now_del_peer(SLAVE1_MAC);
      peerInfo.channel = newChannel;
      esp_now_add_peer(&peerInfo);
    }
    
    // Cập nhật Slave 2
    if (esp_now_get_peer(SLAVE2_MAC, &peerInfo) == ESP_OK) {
      esp_now_del_peer(SLAVE2_MAC);
      peerInfo.channel = newChannel;
      esp_now_add_peer(&peerInfo);
    }
    
    return true;
  }
  
  return false;
}


// Static callback sẽ chuyển dữ liệu đến phương thức không tĩnh
void ESPNowManager::staticOnDataRecvCallback(const uint8_t *mac, const uint8_t *incomingData, int len) {
  if (instance) {
    instance->handleDataReceived(mac, incomingData, len);
  }
}

void ESPNowManager::staticOnDataSentCallback(const uint8_t *mac_addr, esp_now_send_status_t status) {
  if (instance) {
    instance->handleDataSent(mac_addr, status);
  }
}

void ESPNowManager::handleDataReceived(const uint8_t *mac, const uint8_t *incomingData, int len) {
    // Kiểm tra dữ liệu từ Slave 1
    if (isSlave1(mac)) {
      

    // Kiểm tra sensor data response
        if (len == sizeof(sensor_data_t)) {
            sensor_data_t* sensorData = (sensor_data_t*)incomingData;
            
            bool oldPumpState;
            xSemaphoreTake(dataMutex, portMAX_DELAY);
            // Lưu trạng thái cũ
            oldPumpState = systemState->slavePumpState;
            systemState->temperature = sensorData->temperature;
            systemState->humidity = sensorData->humidity;
            systemState->soilMoisture = sensorData->soilMoisture;
            systemState->lightLevel = sensorData->lightLevel;
            systemState->slavePumpState = sensorData->pumpState;
            xSemaphoreGive(dataMutex);
            
            Serial.println("Received sensor data from Slave 1:");
            Serial.print("Temperature: "); Serial.print(sensorData->temperature); Serial.println("°C");
            Serial.print("Humidity: "); Serial.print(sensorData->humidity); Serial.println("%");
            Serial.print("Soil Moisture: "); Serial.println(sensorData->soilMoisture);
            Serial.print("Light Level: "); Serial.println(sensorData->lightLevel);
            Serial.print("Pump State: "); Serial.println(sensorData->pumpState ? "ON" : "OFF");
            displaySensorData(sensorData->temperature, sensorData->humidity, sensorData->soilMoisture);

            // Gọi callback nếu có thay đổi trạng thái máy bơm
            if (oldPumpState != sensorData->pumpState && boolAttrCallback) {
                boolAttrCallback(1, "pumpState", sensorData->pumpState);
            }

        }
    }
    // Kiểm tra dữ liệu từ Slave 2
    else if (isSlave2(mac)) {
    if (len == sizeof(status_message_t)) {
        status_message_t* statusMsg = (status_message_t*)incomingData;

        bool oldRelayState;
        bool oldLedState;
        xSemaphoreTake(dataMutex, portMAX_DELAY);
        oldRelayState = systemState->slave2RelayState;
        oldLedState   = systemState->slave2LedState;

        systemState->slave2RelayState = statusMsg->relayState;
        systemState->slave2LedState   = statusMsg->ledState;
        xSemaphoreGive(dataMutex);

        Serial.println("Received update from Slave 2:");
        Serial.print("  Relay state = ");
        Serial.println(statusMsg->relayState ? "ON" : "OFF");
        Serial.print("  LED state   = ");
        Serial.println(statusMsg->ledState ? "ON" : "OFF");

        // Gọi callback nếu có thay đổi trạng thái relay
        if (oldRelayState != statusMsg->relayState && boolAttrCallback) {
            boolAttrCallback(2, "relayState", statusMsg->relayState);
        }

        if (oldLedState != statusMsg->ledState && boolAttrCallback) {
            boolAttrCallback(2, "ledState2", statusMsg->ledState);
        }

      }
    

    } else {
        Serial.println("Received data from unknown device");
    }
}

void ESPNowManager::handleDataSent(const uint8_t *mac_addr, esp_now_send_status_t status) {
  Serial.print("Last Packet Send Status: ");
  Serial.println(status == ESP_NOW_SEND_SUCCESS ? "Delivery Success" : "Delivery Fail");
}