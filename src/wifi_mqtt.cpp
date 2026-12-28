#include "wifi_mqtt.h"
#include <WiFi.h>
#include <esp_wifi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include "mqtt_client.h"
#include "bms.h"
#include "inverter.h"
#include "credential.h"

// ============================================
// Global Status Variables
// ============================================
bool wifiConnected = false;
bool mqttConnected = false;
bool apModeActive = false;

// ============================================
// Internal Private Variables
// ============================================
static Preferences wifiPrefs;
static WebServer server(80);
static esp_mqtt_client_handle_t mqttClient = nullptr;
static char _ssid[32] = "";
static char _pass[64] = "";
static bool mqttConnectedInternal = false;

// Forward declarations
static bool loadCredentials();
static void saveCredentials(const char* s, const char* p);
static void startConfigPortal();
static bool mqttClientStart();
static void mqttClientStop();
static void publishTelemetry();

// ============================================
// Event Handler for IDF MQTT Client
// ============================================
static void eventHandler(void* handler_args, esp_event_base_t base, int32_t event_id, void* event_data) {
  switch (event_id) {
    case MQTT_EVENT_CONNECTED:
      mqttConnectedInternal = true;
      mqttConnected = true;
      Serial.println("[MQTT] Connected to broker successfully!");
      break;
    case MQTT_EVENT_DISCONNECTED:
      mqttConnectedInternal = false;
      mqttConnected = false;
      Serial.println("[MQTT] Disconnected from broker.");
      break;
    default:
      break;
  }
}

// ============================================
// WiFi & MQTT Background Task
// ============================================
static void wifiMqttTask(void *pvParameters) {
  Serial.println("[WiFiMqttTask] Started running on Core 0.");
  while (true) {
    unsigned long now = millis();

    if (apModeActive) {
      server.handleClient();
    } else {
      // 1. Maintain WiFi Connection
      static unsigned long lastWiFiCheck = 0;
      if (now - lastWiFiCheck >= 5000) {
        lastWiFiCheck = now;
        if (WiFi.status() == WL_CONNECTED) {
          if (!wifiConnected) {
            wifiConnected = true;
            Serial.print("[WiFi] Connected! IP: ");
            Serial.println(WiFi.localIP().toString());
            
            // Sync NTP Time (Indonesian local time GMT+7)
            configTime(7 * 3600, 0, "pool.ntp.org", "time.nist.gov");
          }
        } else {
          if (wifiConnected) {
            wifiConnected = false;
            mqttClientStop();
            Serial.println("[WiFi] Connection lost. Attempting reconnect...");
            WiFi.begin(_ssid, _pass);
          }
        }
      }

      // 2. Maintain MQTT Connection
      if (wifiConnected) {
        static unsigned long lastMqttCheck = 0;
        if (!mqttConnected && (now - lastMqttCheck >= 10000)) {
          lastMqttCheck = now;
          Serial.println("[MQTT] Connecting to broker...");
          mqttClientStart();
        }
      }

      // 3. Periodic Publish Telemetry (every 15 seconds)
      if (mqttConnected) {
        static unsigned long lastPublish = 0;
        if (now - lastPublish >= 15000) {
          lastPublish = now;
          publishTelemetry();
        }
      }
    }

    // Delay 20ms to yield to other tasks on Core 0
    vTaskDelay(pdMS_TO_TICKS(20));
  }
}

// ============================================
// Initialization
// ============================================
void initWiFiMQTT() {
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.persistent(false);
  WiFi.setSleep(false); // Disable WiFi modem sleep (Arduino layer)
  esp_wifi_set_ps(WIFI_PS_NONE); // Disable WiFi power save mode (ESP-IDF layer)

  // Check NVS Wifi Preferences
  if (loadCredentials()) {
    apModeActive = false;
    WiFi.begin(_ssid, _pass);
    Serial.printf("[WiFi] Loaded credentials from NVS. Connecting to %s...\n", _ssid);
  } else {
    Serial.println("[WiFi] No credentials found in NVS. Starting AP Mode...");
    startConfigPortal();
  }

  // Create WiFi & MQTT task pinned to Core 0 (Priority 1)
  xTaskCreatePinnedToCore(
    wifiMqttTask,
    "WiFiMqttTask",
    4096,
    NULL,
    1,
    NULL,
    0
  );
}

// ============================================
// NVS Loading / Saving
// ============================================
static bool loadCredentials() {
  wifiPrefs.begin("wifi", true);
  size_t ssidLen = wifiPrefs.getString("ssid", _ssid, sizeof(_ssid));
  size_t passLen = wifiPrefs.getString("pass", _pass, sizeof(_pass));
  wifiPrefs.end();

  if (ssidLen == 0 || strlen(_ssid) == 0) {
    return false;
  }
  return true;
}

static void saveCredentials(const char* s, const char* p) {
  wifiPrefs.begin("wifi", false);
  wifiPrefs.putString("ssid", s);
  wifiPrefs.putString("pass", p);
  wifiPrefs.end();
}

void resetWiFiCredentials() {
  Serial.println("[WiFi] Erasing credentials and restarting to Config Portal...");
  wifiPrefs.begin("wifi", false);
  wifiPrefs.clear();
  wifiPrefs.end();
  
  mqttClientStop();
  WiFi.disconnect(true, true);
  delay(1000);
  ESP.restart();
}

// ============================================
// WebServer Setup Config Portal
// ============================================
static void startConfigPortal() {
  apModeActive = true;
  WiFi.mode(WIFI_AP);
  
  uint64_t mac = ESP.getEfuseMac();
  char apName[40];
  snprintf(apName, sizeof(apName), "ELBI BESS WiFi Setup - %04X", (uint16_t)(mac & 0xFFFF));
  
  WiFi.softAP(apName);
  Serial.print("[WiFi AP] SSID: ");
  Serial.println(apName);
  Serial.print("[WiFi AP] IP Address: ");
  Serial.println(WiFi.softAPIP().toString());

  // WebServer Route handlers
  server.on("/", HTTP_GET, []() {
    server.send(200, "text/html", R"rawliteral(
    <!DOCTYPE html>
    <html lang="en">
    <head>
      <meta charset="UTF-8">
      <meta name="viewport" content="width=device-width, initial-scale=1.0">
      <title>ELBI BMS WiFi Setup</title>
      <style>
        body {
          margin: 0;
          font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, Helvetica, Arial, sans-serif;
          background: #f2f2f2;
          display: flex;
          justify-content: center;
          align-items: center;
          height: 100vh;
        }
        .card {
          background: #ffffff;
          padding: 0;
          width: 100%;
          max-width: 320px;
          border-radius: 8px;
          box-shadow: 0 2px 8px rgba(0, 0, 0, 0.2);
          overflow: hidden;
        }
        .card-header {
          background-color: #019A44;
          padding-top: 20px;
          padding-bottom: 20px;
          text-align: center;
          color: white;
          font-weight: bold;
          font-size: 20px;
        }
        h2 {
          margin-top: 0;
          text-align: center;
          font-size: 20px;
          color: #333;
        }
        label {
          font-size: 14px;
          font-weight: bold;
          color: #555;
        }
        input {
          width: 100%;
          padding: 10px;
          margin: 6px 0 16px 0;
          box-sizing: border-box;
          border: 1px solid #ccc;
          border-radius: 4px;
          font-family: inherit;
        }
        button {
          width: 100%;
          padding: 10px;
          background: #019A44;
          color: #ffffff;
          border: none;
          border-radius: 4px;
          font-size: 16px;
          font-family: inherit;
          cursor: pointer;
        }
        button:hover {
          opacity: 0.9;
        }
      </style>
    </head>
    <body>
      <div class="card">
        <div class="card-header">
          ELBI BESS SETUP
        </div>
        <div style="padding:20px;">
          <h2>WiFi Config Portal</h2>
          <form action="/save">
            <label for="ssid">WiFi SSID</label>
            <input id="ssid" name="s" required>
            <label for="password">Password</label>
            <input id="password" name="p" type="password" required>
            <button type="submit">Save Settings</button>
          </form>
        </div>
      </div>
    </body>
    </html>
    )rawliteral");
  });

  server.on("/save", HTTP_GET, []() {
    String ssidVal = server.arg("s");
    String passVal = server.arg("p");
    
    saveCredentials(ssidVal.c_str(), passVal.c_str());
    
    server.send(200, "text/html", R"rawliteral(
    <!DOCTYPE html>
    <html lang="en">
    <head>
      <meta charset="UTF-8">
      <meta name="viewport" content="width=device-width, initial-scale=1.0">
      <title>ELBI BMS WiFi Setup</title>
      <style>
        body {
          margin: 0;
          font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, Helvetica, Arial, sans-serif;
          background: #f2f2f2;
          display: flex;
          justify-content: center;
          align-items: center;
          height: 100vh;
        }
        .card {
          background: #ffffff;
          padding: 0;
          width: 100%;
          max-width: 320px;
          border-radius: 8px;
          box-shadow: 0 2px 8px rgba(0, 0, 0, 0.2);
          overflow: hidden;
        }
        .card-header {
          background-color: #019A44;
          padding-top: 20px;
          padding-bottom: 20px;
          text-align: center;
          color: white;
          font-weight: bold;
          font-size: 20px;
        }
      </style>
    </head>
    <body>
      <div class="card">
        <div class="card-header">ELBI BESS SETUP</div>
        <div style="padding:20px; text-align: center;">
          <h3 style="color: #019A44;">Settings Saved!</h3>
          <p>The device is now restarting to connect to the configured network.</p>
        </div>
      </div>
    </body>
    </html>
    )rawliteral");

    delay(2000);
    ESP.restart();
  });

  server.begin();
}

// ============================================
// IDF Background MQTT Client Functions
// ============================================
static bool mqttClientStart() {
  if (mqttClient != nullptr) {
    return true;
  }

  esp_mqtt_client_config_t config = {};
  config.host = SERVER_URL;
  config.port = SERVER_PORT;
  config.transport = MQTT_TRANSPORT_OVER_TCP;
  config.client_id = SERVER_CLIENT_ID;
  config.username = SERVER_AUTH_USER;
  config.password = SERVER_AUTH_PASS;

  mqttClient = esp_mqtt_client_init(&config);
  if (mqttClient == nullptr) {
    return false;
  }

  esp_mqtt_client_register_event(mqttClient, MQTT_EVENT_ANY, eventHandler, nullptr);

  if (esp_mqtt_client_start(mqttClient) == ESP_OK) {
    return true;
  }
  return false;
}

static void mqttClientStop() {
  if (mqttClient == nullptr) return;
  esp_mqtt_client_stop(mqttClient);
  esp_mqtt_client_destroy(mqttClient);
  mqttClient = nullptr;
  mqttConnected = false;
  mqttConnectedInternal = false;
}

// ============================================
// Construct JSON and Publish Telemetry
// ============================================
static void publishTelemetry() {
  DynamicJsonDocument doc(2048);

  doc["device_id"] = "ELBI_B10_002";
  doc["status"] = (bmsOnline || deyeTelemetry.online) ? 0xFF : 0x00;

  // Retrieve NTP Time
  char timeBuf[40] = "";
  struct tm timeinfo;
  if (getLocalTime(&timeinfo)) {
    strftime(timeBuf, sizeof(timeBuf), "%Y-%m-%d %H:%M:%S UTC+07:00", &timeinfo);
  } else {
    snprintf(timeBuf, sizeof(timeBuf), "2026-08-31 00:00:00 UTC+07:00");
  }

  // 1. --- Inverter Data Array ---
  JsonArray invArray = doc.createNestedArray("inverter");
  JsonObject invObj = invArray.createNestedObject();
  invObj["inverter_id"] = "B10_INV001";
  
  // error_code is a string array (e.g. empty array)
  JsonArray errCode = invObj.createNestedArray("error_code");

  // Battery metrics
  JsonObject battery = invObj.createNestedObject("battery");
  battery["power"] = (float)deyeTelemetry.batteryPower;
  battery["energy_charge"] = deyeTelemetry.batteryDayCharge;
  battery["energy_discharge"] = deyeTelemetry.batteryDayDischarge;
  battery["voltage"] = deyeTelemetry.batteryVoltage;
  battery["timestamp"] = timeBuf;

  // Generator metrics
  JsonObject gen = invObj.createNestedObject("generator");
  gen["power"] = 0.0;
  gen["energy"] = 0.0;
  gen["voltage"] = 0.0;
  gen["timestamp"] = timeBuf;

  // Grid metrics
  JsonObject grid = invObj.createNestedObject("grid");
  grid["power"] = (float)deyeTelemetry.gridPower;
  JsonArray gridPowerEach = grid.createNestedArray("power_each");
  gridPowerEach.add((float)deyeTelemetry.gridPower); gridPowerEach.add(0.0); gridPowerEach.add(0.0);
  grid["energy"] = 0.0; // send 0.0 or day energy
  grid["energy_total"] = deyeTelemetry.totalActiveEnergy;
  JsonArray gridVolt = grid.createNestedArray("voltage");
  gridVolt.add(deyeTelemetry.acGridVoltage); gridVolt.add(0.0); gridVolt.add(0.0);
  JsonArray gridCurr = grid.createNestedArray("current");
  gridCurr.add(deyeTelemetry.gridL1Current); gridCurr.add(0.0); gridCurr.add(0.0);
  grid["freq"] = deyeTelemetry.acGridFreq;
  grid["timestamp"] = timeBuf;

  // Load metrics
  JsonObject load = invObj.createNestedObject("load");
  load["power"] = (float)deyeTelemetry.loadPower;
  JsonArray loadPowerEach = load.createNestedArray("power_each");
  loadPowerEach.add((float)deyeTelemetry.loadPower); loadPowerEach.add(0.0); loadPowerEach.add(0.0);
  load["energy"] = deyeTelemetry.dayActiveEnergy;
  load["energy_total"] = deyeTelemetry.totalActiveEnergy;
  JsonArray loadVolt = load.createNestedArray("voltage");
  loadVolt.add(deyeTelemetry.loadL1Voltage); loadVolt.add(0.0); loadVolt.add(0.0);
  JsonArray loadCurr = load.createNestedArray("current");
  loadCurr.add(deyeTelemetry.loadL1Current); loadCurr.add(0.0); loadCurr.add(0.0);
  load["freq"] = deyeTelemetry.acGridFreq;
  load["timestamp"] = timeBuf;

  // Solar PV metrics
  JsonObject solar = invObj.createNestedObject("solar");
  float totalPvPower = deyeTelemetry.pv1Voltage * deyeTelemetry.pv1Current + deyeTelemetry.pv2Voltage * deyeTelemetry.pv2Current;
  solar["power"] = totalPvPower;
  JsonArray solPowerEach = solar.createNestedArray("power_each");
  solPowerEach.add(deyeTelemetry.pv1Voltage * deyeTelemetry.pv1Current);
  solPowerEach.add(deyeTelemetry.pv2Voltage * deyeTelemetry.pv2Current);
  solPowerEach.add(0.0); solPowerEach.add(0.0); solPowerEach.add(0.0); solPowerEach.add(0.0);
  solar["energy"] = 0.0;
  solar["energy_total"] = deyeTelemetry.dayActiveEnergy;
  JsonArray solVolt = solar.createNestedArray("voltage");
  solVolt.add(deyeTelemetry.pv1Voltage); solVolt.add(deyeTelemetry.pv2Voltage);
  solVolt.add(0.0); solVolt.add(0.0); solVolt.add(0.0); solVolt.add(0.0);
  JsonArray solCurr = solar.createNestedArray("current");
  solCurr.add(deyeTelemetry.pv1Current); solCurr.add(deyeTelemetry.pv2Current);
  solCurr.add(0.0); solCurr.add(0.0); solCurr.add(0.0); solCurr.add(0.0);
  solar["timestamp"] = timeBuf;

  // 2. --- BMS Data Array ---
  JsonArray bmsArray = doc.createNestedArray("bms");
  JsonObject bmsObj = bmsArray.createNestedObject();
  bmsObj["battery_id"] = "B10_BATT001";
  bmsObj["soc"] = batSOC;
  bmsObj["soh"] = batSOH;
  bmsObj["vpack"] = batVPack;
  bmsObj["ipack"] = batCurrent;

  JsonArray cellVolts = bmsObj.createNestedArray("cell_voltage");
  for (int i = 0; i < 16; i++) {
    cellVolts.add(batVCell[i]);
  }

  JsonArray temps = bmsObj.createNestedArray("temp");
  for (int i = 0; i < 4; i++) {
    temps.add(batTemp[i]);
  }
  bmsObj["error_code"] = 0;

  // 3. --- Container Data ---
  JsonObject container = doc.createNestedObject("container");
  container["hvac_id"] = "1";
  container["hvac_temp"] = 28.0;

  String jsonString;
  serializeJson(doc, jsonString);

  // Publish to broker
  if (mqttClient != nullptr && mqttConnectedInternal) {
    int msg_id = esp_mqtt_client_publish(mqttClient, SERVER_PUB_TOPIC, jsonString.c_str(), 0, 1, false);
    if (msg_id != -1) {
      Serial.println("[MQTT] Telemetry published to topic: " SERVER_PUB_TOPIC);
    } else {
      Serial.println("[MQTT] esp_mqtt_client_publish failed!");
    }
  }
}
