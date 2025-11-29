#include "wifi_webserver.h"
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <DNSServer.h>
#include <esp_task_wdt.h>  // Add this for watchdog

// Biến toàn cục nội bộ
static Preferences prefs;
static WebServer* server = nullptr;
static DNSServer* dnsServer = nullptr;
static String current_ap_ssid;
static String current_ap_pass;
static uint8_t saved_wifi_channel = 1;
static volatile bool credentials_saved = false;

// Cấu hình tối ưu
#define CONFIG_PORTAL_TIMEOUT 600000    // 10 phút (tăng lên)
#define WIFI_CONNECT_ATTEMPTS 3
#define WIFI_CONNECT_RETRY_DELAY 3000   // 3 giây
#define DNS_PORT 53
#define AP_CHANNEL 1                     // Đổi sang channel 1 (phổ biến nhất)

// ========== HTML COMPACT (giảm kích thước) ==========
static const char HTML_FORM[] PROGMEM = R"HTML(
<!DOCTYPE html><html lang="vi"><head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Smart Farm WiFi</title>
<style>
*{margin:0;padding:0;box-sizing:border-box}
body{font-family:-apple-system,sans-serif;background:#10b981;color:#fff;min-height:100vh;padding:16px}
.container{max-width:500px;margin:0 auto}
.card{background:#fff;color:#333;border-radius:16px;padding:24px;margin-bottom:16px;box-shadow:0 4px 20px rgba(0,0,0,.2)}
h1{font-size:1.8rem;margin-bottom:8px;text-align:center}
.subtitle{text-align:center;opacity:.7;margin-bottom:20px;font-size:.9rem}
.btn{width:100%;padding:14px;border:none;border-radius:10px;font-weight:600;cursor:pointer;font-size:1rem;transition:.2s}
.btn-primary{background:#10b981;color:#fff}
.btn-primary:hover{background:#059669}
.btn-secondary{background:#f1f5f9;color:#333}
.btn-secondary:hover{background:#e2e8f0}
.btn:disabled{opacity:.5;cursor:not-allowed}
.form-group{margin-bottom:16px}
label{display:block;margin-bottom:8px;font-weight:600}
input,select{width:100%;padding:12px;border:2px solid #e5e7eb;border-radius:10px;font-size:1rem}
input:focus,select:focus{outline:none;border-color:#10b981}
.network{padding:12px;margin:8px 0;border:2px solid #e5e7eb;border-radius:10px;cursor:pointer;transition:.2s}
.network:hover{background:#f9fafb;border-color:#10b981}
.alert{padding:12px;border-radius:10px;margin-bottom:16px;display:none}
.alert.show{display:block}
.alert-success{background:#d1fae5;color:#065f46}
.alert-warning{background:#fef3c7;color:#92400e}
.spinner{border:2px solid #f3f3f3;border-top:2px solid #10b981;border-radius:50%;width:20px;height:20px;animation:spin .8s linear infinite;display:inline-block;margin-right:8px}
@keyframes spin{to{transform:rotate(360deg)}}
.empty{text-align:center;padding:40px;color:#9ca3af}
</style>
</head><body>
<div class="container">
  <div class="card">
    <h1>🌾 Smart Farm</h1>
    <p class="subtitle">Cấu hình WiFi cho ESP32</p>
    <div id="alert" class="alert"></div>
    
    <button class="btn btn-primary" id="btnScan" onclick="scan()">
      <span id="scanText">🔍 Quét mạng WiFi</span>
    </button>
    
    <div id="networks" style="margin-top:16px"></div>
    
    <form id="wifiForm" onsubmit="save(event)" style="margin-top:20px">
      <div class="form-group">
        <label>📶 Tên WiFi (SSID)</label>
        <input type="text" id="ssid" required placeholder="Nhập tên WiFi">
      </div>
      <div class="form-group">
        <label>🔒 Mật khẩu</label>
        <input type="password" id="pass" placeholder="Để trống nếu mạng mở">
      </div>
      <button type="submit" class="btn btn-primary" id="btnSave">
        💾 Lưu và Kết nối
      </button>
    </form>
  </div>
  
  <div class="card">
    <h3 style="margin-bottom:12px">ℹ️ Hướng dẫn</h3>
    <ol style="padding-left:20px;line-height:1.8">
      <li>Nhấn "Quét mạng WiFi"</li>
      <li>Chọn mạng hoặc nhập thủ công</li>
      <li>Nhập mật khẩu (nếu có)</li>
      <li>Nhấn "Lưu và Kết nối"</li>
      <li>Đợi ESP32 khởi động lại</li>
    </ol>
  </div>
</div>

<script>
let scanning = false;

function showAlert(type, msg) {
  const alert = document.getElementById('alert');
  alert.className = 'alert alert-' + type + ' show';
  alert.textContent = msg;
  setTimeout(() => alert.classList.remove('show'), 5000);
}

function wifiIcon(rssi) {
  return rssi >= -50 ? '📶' : rssi >= -70 ? '📶' : '📶';
}

async function scan() {
  if (scanning) return;
  scanning = true;
  
  const btn = document.getElementById('btnScan');
  const text = document.getElementById('scanText');
  btn.disabled = true;
  text.innerHTML = '<span class="spinner"></span>Đang quét...';
  
  try {
    const res = await fetch('/scan');
    const data = await res.json();
    
    const list = document.getElementById('networks');
    if (!data || data.length === 0) {
      list.innerHTML = '<div class="empty">Không tìm thấy mạng nào</div>';
    } else {
      // Remove duplicates
      const unique = {};
      data.forEach(net => {
        if (!unique[net.ssid] || net.rssi > unique[net.ssid].rssi) {
          unique[net.ssid] = net;
        }
      });
      
      const networks = Object.values(unique).sort((a,b) => b.rssi - a.rssi);
      list.innerHTML = networks.map(net => 
        '<div class="network" onclick="selectNet(\'' + net.ssid + '\')">' +
        wifiIcon(net.rssi) + ' <strong>' + net.ssid + '</strong> ' +
        (net.open ? '🔓' : '🔒') + ' (' + net.rssi + ' dBm)</div>'
      ).join('');
      
      showAlert('success', 'Tìm thấy ' + networks.length + ' mạng');
    }
  } catch (e) {
    showAlert('warning', 'Quét thất bại. Thử lại!');
    document.getElementById('networks').innerHTML = '<div class="empty">Lỗi quét mạng</div>';
  } finally {
    btn.disabled = false;
    text.textContent = '🔄 Quét lại';
    scanning = false;
  }
}

function selectNet(ssid) {
  document.getElementById('ssid').value = ssid;
  document.getElementById('pass').focus();
  showAlert('success', 'Đã chọn: ' + ssid);
}

async function save(e) {
  e.preventDefault();
  
  const ssid = document.getElementById('ssid').value.trim();
  const pass = document.getElementById('pass').value;
  
  if (!ssid) {
    showAlert('warning', 'Vui lòng nhập SSID');
    return;
  }
  
  const btn = document.getElementById('btnSave');
  btn.disabled = true;
  btn.innerHTML = '<span class="spinner"></span>Đang lưu...';
  
  try {
    const fd = new FormData();
    fd.append('s', ssid);
    fd.append('p', pass);
    
    const res = await fetch('/save', { method: 'POST', body: fd });
    
    if (res.ok) {
      showAlert('success', '✅ Đã lưu! ESP32 đang khởi động lại...');
      document.getElementById('wifiForm').innerHTML = 
        '<div style="text-align:center;padding:20px">' +
        '<div class="spinner" style="width:40px;height:40px;margin:20px auto"></div>' +
        '<p style="margin-top:20px">Đang khởi động lại...</p>' +
        '<p style="margin-top:10px;color:#666">Vui lòng đợi 15 giây</p>' +
        '</div>';
    } else {
      showAlert('warning', 'Lỗi lưu. Thử lại!');
      btn.disabled = false;
      btn.textContent = '💾 Lưu và Kết nối';
    }
  } catch (e) {
    showAlert('warning', 'Lỗi kết nối. Thử lại!');
    btn.disabled = false;
    btn.textContent = '💾 Lưu và Kết nối';
  }
}

// Auto scan on load
window.onload = () => {
  setTimeout(scan, 500);
};
</script>
</body></html>
)HTML";

// ========== Helper Functions ==========

static bool hasStoredCredentials(String &ssid, String &pass) {
  prefs.begin("wifi", true);
  ssid = prefs.getString("ssid", "");
  pass = prefs.getString("pass", "");
  prefs.end();
  return ssid.length() > 0;
}

static bool connectWiFi(const String &ssid, const String &pass, uint32_t timeout_ms) {
  Serial.printf("\n📌 Attempting WiFi connection...\n");
  Serial.printf("   SSID: %s\n", ssid.c_str());
  Serial.printf("   Pass: %s\n", pass.length() > 0 ? "***" : "(empty)");
  
  WiFi.disconnect(true);
  delay(200);
  
  // CRITICAL: WIFI_AP_STA for ESP-NOW
  WiFi.mode(WIFI_AP_STA);
  WiFi.setAutoReconnect(true);
  WiFi.persistent(false);
  
  // DNS only (no static IP to avoid conflicts)
  IPAddress dns1(8, 8, 8, 8);
  IPAddress dns2(8, 8, 4, 4);
  WiFi.config(INADDR_NONE, INADDR_NONE, INADDR_NONE, dns1, dns2);
  
  for (int attempt = 1; attempt <= WIFI_CONNECT_ATTEMPTS; attempt++) {
    Serial.printf("\n   Attempt %d/%d... ", attempt, WIFI_CONNECT_ATTEMPTS);
    
    if (pass.length() > 0) {
      WiFi.begin(ssid.c_str(), pass.c_str());
    } else {
      WiFi.begin(ssid.c_str());
    }
    
    uint32_t start = millis();
    while (WiFi.status() != WL_CONNECTED && (millis() - start) < timeout_ms) {
      esp_task_wdt_reset();  // Reset watchdog while waiting
      delay(250);
      Serial.print(".");
    }
    
    if (WiFi.status() == WL_CONNECTED) {
      saved_wifi_channel = WiFi.channel();
      Serial.println(" ✅ SUCCESS!");
      Serial.printf("\n   ✅ WiFi Connected!\n");
      Serial.printf("   IP: %s\n", WiFi.localIP().toString().c_str());
      Serial.printf("   Gateway: %s\n", WiFi.gatewayIP().toString().c_str());
      Serial.printf("   Channel: %d\n", saved_wifi_channel);
      Serial.printf("   RSSI: %d dBm\n\n", WiFi.RSSI());
      return true;
    }
    
    Serial.println(" ❌ FAILED");
    
    if (attempt < WIFI_CONNECT_ATTEMPTS) {
      Serial.printf("   Retrying in %d seconds...\n", WIFI_CONNECT_RETRY_DELAY/1000);
      WiFi.disconnect();
      delay(WIFI_CONNECT_RETRY_DELAY);
    }
  }
  
  Serial.println("\n❌ All connection attempts failed\n");
  return false;
}

// ========== Web Handlers ==========

static void handleRoot() {
  server->send_P(200, "text/html; charset=utf-8", HTML_FORM);
}

static void handleScan() {
  Serial.println("🔡 Scanning WiFi networks...");
  
  // Scan with: async=false, show_hidden=true, passive=false, max_ms=300
  int n = WiFi.scanNetworks(false, true, false, 300);
  
  String json = "[";
  for (int i = 0; i < n; i++) {
    if (i > 0) json += ",";
    
    String ssid = WiFi.SSID(i);
    ssid.replace("\"", "\\\"");  // Escape quotes
    
    json += "{\"ssid\":\"" + ssid + "\"";
    json += ",\"rssi\":" + String(WiFi.RSSI(i));
    json += ",\"open\":" + String(WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? "true" : "false");
    json += "}";
  }
  json += "]";
  
  Serial.printf("   Found %d networks\n", n);
  server->send(200, "application/json", json);
  WiFi.scanDelete();
}

static void handleSave() {
  if (!server->hasArg("s")) {
    server->send(400, "text/plain", "Missing SSID");
    return;
  }
  
  String ssid = server->arg("s");
  String pass = server->hasArg("p") ? server->arg("p") : "";
  
  Serial.println("\n💾 Saving WiFi credentials:");
  Serial.printf("   SSID: %s\n", ssid.c_str());
  Serial.printf("   Pass: %s\n", pass.length() > 0 ? "***" : "(empty)");
  
  prefs.begin("wifi", false);
  prefs.putString("ssid", ssid);
  prefs.putString("pass", pass);
  prefs.end();
  
  credentials_saved = true;
  
  server->send(200, "text/plain", "OK");
  
  Serial.println("✅ Credentials saved!");
  Serial.println("🔄 Restarting in 2 seconds...\n");
  
  delay(2000);
  ESP.restart();
}

static void startConfigPortal() {
  Serial.println("\n╔════════════════════════════════════╗");
  Serial.println("║   CONFIG PORTAL STARTING           ║");
  Serial.println("╚════════════════════════════════════╝\n");
  
  // Stop WiFi completely
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  delay(500);
  
  // Start AP with optimized settings
  WiFi.mode(WIFI_AP);
  
  // Configure AP with explicit IP
  IPAddress local_ip(192, 168, 4, 1);
  IPAddress gateway(192, 168, 4, 1);
  IPAddress subnet(255, 255, 255, 0);
  
  WiFi.softAPConfig(local_ip, gateway, subnet);
  
  // Start AP
  bool apStarted = WiFi.softAP(
    current_ap_ssid.c_str(), 
    current_ap_pass.c_str(), 
    AP_CHANNEL,      // Channel 1
    0,               // SSID not hidden
    4                // Max 4 connections
  );
  
  if (!apStarted) {
    Serial.println("❌ FAILED to start AP!");
    Serial.println("🔄 Restarting ESP32...\n");
    delay(1000);
    ESP.restart();
    return;
  }
  
  delay(500);
  
  IPAddress ip = WiFi.softAPIP();
  
  Serial.println("✅ Access Point Started!");
  Serial.println("━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━");
  Serial.printf("   📡 SSID: %s\n", current_ap_ssid.c_str());
  Serial.printf("   🔒 Pass: %s\n", current_ap_pass.length() > 0 ? current_ap_pass.c_str() : "(OPEN - No Password)");
  Serial.printf("   🌐 IP: %s\n", ip.toString().c_str());
  Serial.printf("   📻 Channel: %d\n", AP_CHANNEL);
  Serial.println("   🔗 URL: http://192.168.4.1");
  Serial.println("━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━");
  Serial.println("\n📱 INSTRUCTIONS:");
  Serial.println("   1. Connect phone/laptop to WiFi:");
  Serial.printf("      → %s\n", current_ap_ssid.c_str());
  Serial.println("   2. Browser should auto-open");
  Serial.println("   3. Or manually go to: http://192.168.4.1");
  Serial.printf("   4. Timeout: %d minutes\n\n", CONFIG_PORTAL_TIMEOUT/60000);
  
  // DNS Server for captive portal
  if (!dnsServer) {
    dnsServer = new DNSServer();
  }
  dnsServer->setErrorReplyCode(DNSReplyCode::NoError);
  dnsServer->start(DNS_PORT, "*", ip);
  
  // Web Server
  if (!server) {
    server = new WebServer(80);
  }
  
  server->on("/", HTTP_GET, handleRoot);
  server->on("/scan", HTTP_GET, handleScan);
  server->on("/save", HTTP_POST, handleSave);
  
  // Captive portal - redirect everything
  server->onNotFound([]() {
    server->sendHeader("Location", "http://192.168.4.1", true);
    server->send(302, "text/plain", "");
  });
  
  server->begin();
  Serial.println("✅ Web server started\n");
  
  // Portal loop
  uint32_t startTime = millis();
  uint32_t lastStatus = 0;
  uint32_t lastClientCheck = 0;
  uint8_t lastClientCount = 0;
  
  while (!credentials_saved) {
    // CRITICAL: Reset watchdog to prevent timeout
    esp_task_wdt_reset();
    
    dnsServer->processNextRequest();
    server->handleClient();
    
    uint32_t elapsed = millis() - startTime;
    
    // Check for connected clients every 2 seconds
    if (millis() - lastClientCheck > 2000) {
      uint8_t clientCount = WiFi.softAPgetStationNum();
      if (clientCount != lastClientCount) {
        if (clientCount > 0) {
          Serial.printf("📱 Client connected! Total: %d\n", clientCount);
        } else {
          Serial.println("📱 Client disconnected\n");
        }
        lastClientCount = clientCount;
      }
      lastClientCheck = millis();
    }
    
    // Status update every 30 seconds
    if (millis() - lastStatus > 30000) {
      uint32_t remaining = (CONFIG_PORTAL_TIMEOUT - elapsed) / 1000;
      Serial.printf("⏱️  Portal active | %lu sec remaining | Clients: %d\n", 
                    remaining, WiFi.softAPgetStationNum());
      lastStatus = millis();
    }
    
    // Timeout check
    if (elapsed > CONFIG_PORTAL_TIMEOUT) {
      Serial.println("\n⏱️  CONFIG PORTAL TIMEOUT!");
      Serial.println("   No configuration received");
      Serial.println("   Restarting ESP32...\n");
      delay(1000);
      ESP.restart();
    }
    
    delay(10);
  }
}

// ========== Public API ==========

bool wifi_web(const char* ap_ssid, const char* ap_pass, uint32_t timeout_ms) {
  current_ap_ssid = String(ap_ssid);
  current_ap_pass = String(ap_pass);
  credentials_saved = false;
  
  String ssid, pass;
  bool hasCreds = hasStoredCredentials(ssid, pass);
  
  if (hasCreds) {
    Serial.println("🔐 Found saved WiFi credentials\n");
    
    if (connectWiFi(ssid, pass, timeout_ms)) {
      return true;
    } else {
      Serial.println("❌ Failed to connect with saved credentials");
      Serial.println("   Starting config portal...\n");
      startConfigPortal();
      return false;
    }
  } else {
    Serial.println("⚠️  No saved WiFi credentials");
    Serial.println("   Starting config portal...\n");
    startConfigPortal();
    return false;
  }
}

void wifi_clear_credentials() {
  prefs.begin("wifi", false);
  prefs.clear();
  prefs.end();
  Serial.println("🗑️  WiFi credentials cleared");
}

bool wifi_is_connected() {
  return WiFi.status() == WL_CONNECTED;
}

bool wifi_get_credentials(String &ssid, String &pass) {
  return hasStoredCredentials(ssid, pass);
}

uint8_t wifi_get_channel() {
  return saved_wifi_channel;
}