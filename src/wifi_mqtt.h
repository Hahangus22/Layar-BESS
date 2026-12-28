#ifndef WIFI_MQTT_H
#define WIFI_MQTT_H

#include <Arduino.h>

// ============================================
// WiFi and MQTT Status Flags
// ============================================
extern bool wifiConnected;
extern bool mqttConnected;
extern bool apModeActive;

// ============================================
// Control Functions
// ============================================
void initWiFiMQTT();
void resetWiFiCredentials();

#endif // WIFI_MQTT_H
