#ifndef DATA_TYPES_H
#define DATA_TYPES_H

#include <Arduino.h>
#include <functional>

typedef std::function<void(uint8_t, const char*, bool)>  BoolAttributeUpdateCallback;
typedef std::function<void(uint8_t, const char*, float)> FloatAttributeUpdateCallback;
typedef std::function<void(uint8_t, const char*, int)>   IntAttributeUpdateCallback;

// ==== Slave 1: sensor data ====
typedef struct sensor_data_t {
  float   temperature;
  float   humidity;
  int     soilMoisture;
  int     lightLevel;
  bool    pumpState;
  uint8_t deviceId;
} sensor_data_t;

// ==== Lệnh gửi đi ====
typedef enum : uint8_t {
  CMD_RELAY = 0,
  CMD_LED   = 1
} CommandType_t;

typedef struct control_command_t {
  uint8_t commandType;  // CMD_RELAY hoặc CMD_LED
  bool    state;        // true = ON, false = OFF
} control_command_t;

// (có thể giữ pump_command_t nguyên, không sao)
typedef struct pump_command_t {
  bool pumpState;
} pump_command_t;




// ==== Trạng thái nhận từ Slave 2 ====
typedef struct status_message_t {
  bool    relayState;
  bool    ledState;
  uint8_t deviceId;
} status_message_t;

// ==== Trạng thái hệ thống master ====
typedef struct system_state_t {
  // Thiết bị local
  bool ledState;
  bool relayState;
  bool pumpState;

  // Thiết bị remote
  bool slavePumpState;
  bool slave2RelayState;
  bool slave2LedState;

  // Sensor từ Slave 1
  float temperature;
  float humidity;
  int   soilMoisture;
  int   lightLevel;
} system_state_t;

#endif // DATA_TYPES_H
