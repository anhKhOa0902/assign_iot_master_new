#include "../include/config.h"


// Thông tin WiFi
//const char* WIFI_SSID = "KATANA";
//const char* WIFI_PASSWORD = "akpt6789";

// Thông tin ThingsBoard
const char* THINGSBOARD_SERVER = "app.coreiot.io";
const char* TOKEN = "omEC5ilPHDGsFu5Hec6F";

// Địa chỉ MAC của các Slave
const uint8_t SLAVE1_MAC[6] = {0xCC, 0xBA, 0x97, 0x0D, 0xD4, 0xC8}; // Slave 1 (cảm biến)
const uint8_t SLAVE2_MAC[6] = {0xEC, 0xDA, 0x3B, 0x51, 0x18, 0xD0}; // Slave 2 (điều khiển relay)