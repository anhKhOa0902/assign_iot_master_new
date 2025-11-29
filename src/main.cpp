#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_task_wdt.h>
#include <Arduino_MQTT_Client.h>
#include <ThingsBoard.h>
#include "../include/displayOLED.h"
#include "../include/config.h"
#include "../include/espnow_manager.h"
#include "../include/thingsboard_client.h"

#if USE_WIFI_WEBSERVER
#include "../include/wifi_webserver.h"
#endif

// Biến toàn cục
system_state_t systemState = {0};
SemaphoreHandle_t dataMutex;
ThingsBoardClient* tb;
ESPNowManager* espnowManager;

// Task gửi dữ liệu lên ThingsBoard
void taskSendToThingsBoard(void *pvParameters) {
    (void)pvParameters;
    
    // Thêm task vào watchdog
    esp_task_wdt_add(NULL);
    Serial.println("[Task] ThingsBoard task started");

    int wifiChannel = 6;

    // ===== SỬ DỤNG WIFI WEBSERVER =====
    Serial.println("\n========================================");
    Serial.println("  Using WiFi WebServer Configuration");
    Serial.println("========================================\n");
    
    // Kiểm tra xem đã có thông tin WiFi lưu chưa
    String savedSSID, savedPass;
    if (wifi_get_credentials(savedSSID, savedPass)) {
        Serial.println("📱 Found saved WiFi credentials:");
        Serial.printf("   SSID: %s\n", savedSSID.c_str());
        Serial.println("   Attempting to connect...\n");
    } else {
        Serial.println("⚠️  No saved WiFi credentials");
        Serial.println("📡 Starting Config Portal...");
        Serial.println("   Connect to AP: " WIFI_CONFIG_AP_SSID);
        Serial.println("   Open: http://192.168.4.1\n");
    }
    
    // Reset watchdog trước khi kết nối WiFi
    esp_task_wdt_reset();
    
    if (!wifi_web(WIFI_CONFIG_AP_SSID, WIFI_CONFIG_AP_PASS, WIFI_CONNECT_TIMEOUT)) {
        Serial.println("❌ ERROR: WiFi WebServer failed!");
        vTaskDelete(NULL);
        return;
    }
    
    // Lấy channel từ WiFi WebServer
    wifiChannel = wifi_get_channel();
    Serial.printf("\n✅ WiFi connected successfully\n");
    Serial.printf("   Channel: %d\n\n", wifiChannel);
    
    // Reset watchdog sau khi kết nối WiFi
    esp_task_wdt_reset();
    
    // ===== KHỞI TẠO ESP-NOW (CHỈ MỘT LẦN!) =====
    Serial.println("🔧 Initializing ESP-NOW...");
    Serial.printf("   Master WiFi Channel: %d\n", wifiChannel);

    if (!espnowManager) {
        Serial.println("❌ ERROR: espnowManager is NULL!");
        vTaskDelete(NULL);
        return;
    }
    
    // CHỈ KHỞI TẠO MỘT LẦN DUY NHẤT
    if (!espnowManager->init(wifiChannel)) {
        Serial.println("❌ ESP-NOW init failed!");
        vTaskDelete(NULL);
        return;
    }
    
    Serial.println("✅ ESP-NOW initialized");
    esp_task_wdt_reset();
    
    // Thêm peers
    Serial.printf("   Adding Slave 1: %02X:%02X:%02X:%02X:%02X:%02X\n", 
                  SLAVE1_MAC[0], SLAVE1_MAC[1], SLAVE1_MAC[2],
                  SLAVE1_MAC[3], SLAVE1_MAC[4], SLAVE1_MAC[5]);
    espnowManager->addPeer(SLAVE1_MAC, wifiChannel);
    
    Serial.printf("   Adding Slave 2: %02X:%02X:%02X:%02X:%02X:%02X\n", 
                  SLAVE2_MAC[0], SLAVE2_MAC[1], SLAVE2_MAC[2],
                  SLAVE2_MAC[3], SLAVE2_MAC[4], SLAVE2_MAC[5]);
    espnowManager->addPeer(SLAVE2_MAC, wifiChannel);
    
    Serial.println("✅ All peers added\n");
    esp_task_wdt_reset();

    // Vòng lặp chính
    uint32_t loopCount = 0;
    while (true) {
        esp_task_wdt_reset();  // Reset watchdog mỗi vòng lặp
        
        loopCount++;
        if (loopCount % 10 == 0) {  // Log mỗi 10 vòng lặp
            Serial.printf("[%lu] Loop alive - WiFi: %s, TB: %s\n", 
                         loopCount,
                         WiFi.status() == WL_CONNECTED ? "✓" : "✗",
                         tb->isConnected() ? "✓" : "✗");
        }
        
        // Kiểm tra kết nối WiFi
        if (WiFi.status() != WL_CONNECTED) {
            Serial.println("⚠️  WiFi disconnected, reconnecting...");
            WiFi.reconnect();
            vTaskDelay(2000 / portTICK_PERIOD_MS);
            continue;
        }

        // Kiểm tra kết nối ThingsBoard
        if (!tb->isConnected()) {
            Serial.println("🔌 Connecting to ThingsBoard...");
            if (!tb->connect()) {
                Serial.println("⚠️  Failed to connect to ThingsBoard, retry in 5s");
                vTaskDelay(5000 / portTICK_PERIOD_MS);
                continue;
            }
            Serial.println("✅ Connected to ThingsBoard");
            Serial.println("✅ Subscribed for shared attributes\n");
        }

        // Gửi telemetry và xử lý vòng lặp
        tb->sendTelemetry();
        tb->loop();
        vTaskDelay(TELEMETRY_INTERVAL / portTICK_PERIOD_MS);
    }
}

// Task xử lý RPC
void taskHandleRPC(void *pvParameters) {
    (void)pvParameters;
    esp_task_wdt_add(NULL);
    Serial.println("[Task] RPC task started");
    
    while (true) {
        esp_task_wdt_reset();
        if (tb->isConnected()) {
            tb->processRPC();
        }
        vTaskDelay(10 / portTICK_PERIOD_MS);
    }
}

// Task kiểm tra nút reset WiFi
void taskCheckResetButton(void *pvParameters) {
    (void)pvParameters;
    esp_task_wdt_add(NULL);
    Serial.println("[Task] Reset button monitor started");
    
    uint32_t pressStart = 0;
    bool wasPressed = false;
    
    while (true) {
        esp_task_wdt_reset();
        
        if (digitalRead(RESET_WIFI_PIN) == LOW) {
            if (!wasPressed) {
                // Mới bắt đầu nhấn
                pressStart = millis();
                wasPressed = true;
                Serial.println("\n⚠️  Reset button pressed!");
                Serial.println("Hold for 5 seconds to clear WiFi...");
            } else {
                // Đang giữ
                uint32_t holdTime = millis() - pressStart;
                
                // Hiển thị progress mỗi giây
                if (holdTime % 1000 < 100) {
                    Serial.printf("   Holding... %lu / %lu seconds\n", 
                                 holdTime / 1000, RESET_WIFI_HOLD_TIME / 1000);
                }
                
                if (holdTime > RESET_WIFI_HOLD_TIME) {
                    Serial.println("\n🗑️  CLEARING WiFi CREDENTIALS...");
                    
                    #if USE_WIFI_WEBSERVER
                    wifi_clear_credentials();
                    #else
                    Preferences prefs;
                    prefs.begin("wifi", false);
                    prefs.clear();
                    prefs.end();
                    #endif
                    
                    Serial.println("✅ WiFi credentials cleared!");
                    Serial.println("🔄 Restarting ESP32 in 2 seconds...\n");
                    delay(2000);
                    ESP.restart();
                }
            }
        } else {
            if (wasPressed) {
                Serial.println("   Button released (not long enough)\n");
                wasPressed = false;
            }
        }
        
        vTaskDelay(100 / portTICK_PERIOD_MS);
    }
}

void setup() {
    // Khởi tạo Serial NGAY LẬP TỨC
    Serial.begin(SERIAL_BAUD);
    delay(2000);  // Đợi Serial Monitor mở
    
    // Cấu hình WiFi mode trước
    WiFi.mode(WIFI_AP_STA);
    
    Serial.print("🔑 MASTER MAC Address: ");
    Serial.println(WiFi.macAddress());
    
    // Cấu hình nút reset
    pinMode(RESET_WIFI_PIN, INPUT_PULLUP);
    
    // In thông tin boot
    Serial.println("\n\n\n");
    Serial.println("═══════════════════════════════════════");
    Serial.println("       ESP32 SMART FARM SYSTEM        ");
    Serial.println("═══════════════════════════════════════");
    Serial.printf("Firmware Version: 1.0.1\n");
    Serial.printf("Chip Model: %s\n", ESP.getChipModel());
    Serial.printf("CPU Frequency: %d MHz\n", ESP.getCpuFreqMHz());
    Serial.printf("Free Heap: %lu KB\n", ESP.getFreeHeap() / 1024);
    Serial.printf("Reset Reason: %d\n", esp_reset_reason());
    Serial.println("═══════════════════════════════════════\n");

    // Cấu hình Watchdog Timer (30 giây)
    Serial.println("⏱️  Configuring Watchdog Timer (30s)...");
    esp_task_wdt_init(30, true);
    Serial.println("✅ Watchdog configured\n");

    // Cấu hình GPIO
    Serial.println("🔧 Configuring GPIO pins...");
    pinMode(LED_PIN, OUTPUT);
    pinMode(RELAY_PIN, OUTPUT);
    pinMode(RELAY_MODULE_CH1, OUTPUT);
    pinMode(RELAY_MODULE_CH2, OUTPUT);

    // Đặt trạng thái ban đầu
    digitalWrite(LED_PIN, LOW);
    digitalWrite(RELAY_PIN, LOW);
    digitalWrite(RELAY_MODULE_CH1, HIGH); // Relay thường đóng, HIGH = OFF
    digitalWrite(RELAY_MODULE_CH2, HIGH);
    Serial.println("✅ GPIO configured\n");

    // Khởi tạo OLED
    Serial.println("📺 Initializing OLED display...");
    initOLED();
    Serial.println("✅ OLED initialized\n");

    // Khởi tạo mutex
    Serial.println("🔒 Creating data mutex...");
    dataMutex = xSemaphoreCreateMutex();
    if (dataMutex == NULL) {
        Serial.println("❌ FATAL: Failed to create mutex!");
        Serial.println("System will halt.");
        while(1) delay(1000);
    }
    Serial.println("✅ Mutex created\n");

    // Khởi tạo objects
    Serial.println("🔧 Initializing system objects...");
    tb = new ThingsBoardClient(THINGSBOARD_SERVER, TOKEN, THINGSBOARD_PORT, &systemState, dataMutex);
    if (!tb) {
        Serial.println("❌ FATAL: Failed to create ThingsBoardClient!");
        while(1) delay(1000);
    }
    
    espnowManager = new ESPNowManager(&systemState, dataMutex);
    if (!espnowManager) {
        Serial.println("❌ FATAL: Failed to create ESPNowManager!");
        while(1) delay(1000);
    }
    Serial.println("✅ Objects initialized\n");

    // Tạo các task
    Serial.println("🚀 Creating RTOS tasks...");
    BaseType_t result1 = xTaskCreate(
        taskSendToThingsBoard, 
        "sendThingsBoard", 
        THINGSBOARD_TASK_STACK_SIZE, 
        NULL, 
        1, 
        NULL
    );
    
    BaseType_t result2 = xTaskCreate(
        taskHandleRPC, 
        "handleRPC", 
        RPC_TASK_STACK_SIZE, 
        NULL, 
        2, 
        NULL
    );
    
    BaseType_t result3 = xTaskCreate(
        taskCheckResetButton,
        "resetButton",
        2048,
        NULL,
        1,
        NULL
    );
    
    if (result1 != pdPASS || result2 != pdPASS || result3 != pdPASS) {
        Serial.println("❌ FATAL: Failed to create tasks!");
        Serial.printf("   ThingsBoard task: %s\n", result1 == pdPASS ? "OK" : "FAILED");
        Serial.printf("   RPC task: %s\n", result2 == pdPASS ? "OK" : "FAILED");
        Serial.printf("   Reset button task: %s\n", result3 == pdPASS ? "OK" : "FAILED");
        while(1) delay(1000);
    }
    
    Serial.println("✅ Tasks created successfully\n");
    Serial.println("═══════════════════════════════════════");
    Serial.println("     System Started Successfully       ");
    Serial.println("═══════════════════════════════════════\n");

    // Xóa task setup
    vTaskDelete(NULL);
}

void loop() {
    // Không cần code trong loop vì sử dụng FreeRTOS
}