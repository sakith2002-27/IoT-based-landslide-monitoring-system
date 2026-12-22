/*
 ===========================================================
 LANDSLIDE MONITORING - MASTER NODE (Board B)
 ESP32 + LoRa02 + WiFi + MQTT (TLS, HiveMQ Cloud)
 ===========================================================
*/

#include <SPI.h>
#include <LoRa.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include "config.h"  // Copy config.example.h to config.h

#define LORA_SS    5
#define LORA_RST   12
#define LORA_DIO0  13
#define LORA_SCK   18
#define LORA_MISO  19
#define LORA_MOSI  23

const char* ssid     = WIFI_SSID;
const char* password = WIFI_PASSWORD;

const char* mqtt_server = MQTT_SERVER;
const int   mqtt_port   = 8883;
const char* mqtt_user   = MQTT_USER;
const char* mqtt_pass   = MQTT_PASSWORD;

const char* TOPIC_TELEMETRY  = "landslide/slave01/telemetry";
const char* TOPIC_COMMAND    = "landslide/slave01/command";
const char* TOPIC_LOCATION   = "landslide/slave01/location";
const char* TOPIC_GPS_STATUS = "landslide/slave01/gps_status";
const char* TOPIC_SYS_STATUS = "landslide/slave01/status";
const char* TOPIC_ALARM      = "landslide/slave01/alarm";
const char* TOPIC_SOIL       = "landslide/slave01/soilmoisture";
const char* TOPIC_STRAIN     = "landslide/slave01/strain";

WiFiClientSecure espClient;
PubSubClient client(espClient);

// Synchronized Command Burst State Variables
String pendingCommandStr = "";
bool hasPendingCommand = false;
unsigned long lastBurstTime = 0;
int burstCount = 0;

void triggerCommandBurst(const String &cmdStr) {
  pendingCommandStr = "CMD:" + cmdStr;
  hasPendingCommand = true;
  burstCount = 0; // Starts firing immediately upon next wake/packet reception window
  Serial.println("[LoRa TX Burst] Queued command: " + pendingCommandStr);
}

void processCommandBurstNonBlocking() {
  if (hasPendingCommand && burstCount > 0) {
    if (millis() - lastBurstTime >= 100) {
      lastBurstTime = millis();
      LoRa.beginPacket();
      LoRa.print(pendingCommandStr);
      LoRa.endPacket();
      burstCount--;
      Serial.printf("[LoRa TX Burst] Packet sent. Remaining bursts in window: %d\n", burstCount);
      
      if (burstCount == 0) {
        LoRa.receive();
        hasPendingCommand = false;
        Serial.println("[LoRa TX Burst] Command window burst completed.");
      }
    }
  }
}

void callback(char* topic, byte* payload, unsigned int length) {
  String cmd;
  for (unsigned int i = 0; i < length; i++) cmd += (char)payload[i];
  cmd.trim();
  Serial.printf("\n[MQTT RX] Topic: %s | Payload: %s\n", topic, cmd.c_str());

  triggerCommandBurst(cmd);
}

void connectWifi() {
  Serial.print("[WIFI] Connecting to SSID: ");
  Serial.println(ssid);
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\n[WIFI] Connected! IP Address: " + WiFi.localIP().toString());
}

void reconnectMQTT() {
  while (!client.connected()) {
    if (WiFi.status() != WL_CONNECTED) connectWifi();
    Serial.print("[MQTT] Connecting to broker... ");
    if (client.connect("MasterNode01", mqtt_user, mqtt_pass)) {
      Serial.println("Success!");
      client.subscribe(TOPIC_COMMAND);
      Serial.println("[MQTT] Subscribed to topic: " + String(TOPIC_COMMAND));
    } else {
      Serial.printf("Failed, rc=%d. Trying again in 5 seconds...\n", client.state());
      delay(5000);
    }
  }
}

void handleTelemetryPacket(const String &received) {
  int pIdx = received.indexOf("P:");
  int rIdx = received.indexOf(",R:");
  if (pIdx == -1 || rIdx == -1) return;

  float pitch = received.substring(pIdx + 2, rIdx).toFloat();
  float roll  = received.substring(rIdx + 3).toFloat();

  char payload[100];
  snprintf(payload, sizeof(payload), "{\"pitch\":%.2f,\"roll\":%.2f}", pitch, roll);
  client.publish(TOPIC_TELEMETRY, payload);
  Serial.printf("[MQTT TX] Published Telemetry -> %s\n", payload);
}

void handleSoilPacket(const String &received) {
  int commaIdx = received.indexOf(",LEVEL:");
  if (commaIdx == -1) return;

  float moisture = received.substring(3, commaIdx).toFloat();
  String dangerLevel = received.substring(commaIdx + 7);
  dangerLevel.trim();

  char payload[120];
  snprintf(payload, sizeof(payload), "{\"soil_moisture\":%.2f,\"danger_level\":\"%s\"}", moisture, dangerLevel.c_str());
  client.publish(TOPIC_SOIL, payload);
  Serial.printf("[MQTT TX] Published Soil -> %s\n", payload);
}

void handleStrainPacket(const String &received) {
  int slipIdx = received.indexOf(",SLIP:");
  if (slipIdx == -1) return;

  String values = received.substring(3, slipIdx);
  String slipDepth = received.substring(slipIdx + 6);
  slipDepth.trim();

  int c1 = values.indexOf(',');
  int c2 = values.indexOf(',', c1 + 1);
  if (c1 == -1 || c2 == -1) return;

  long d1 = values.substring(0, c1).toInt();
  long d2 = values.substring(c1 + 1, c2).toInt();
  long d3 = values.substring(c2 + 1).toInt();

  char payload[150];
  snprintf(payload, sizeof(payload), "{\"delta_05m\":%ld,\"delta_15m\":%ld,\"delta_25m\":%ld,\"slip_depth\":\"%s\"}", d1, d2, d3, slipDepth.c_str());
  client.publish(TOPIC_STRAIN, payload);
  Serial.printf("[MQTT TX] Published Strain -> %s\n", payload);
}

void handleGpsSearchingPacket(const String &received) {
  int satsIdx = received.indexOf("SATS:");
  int sats = (satsIdx != -1) ? received.substring(satsIdx + 5).toInt() : 0;
  char payload[80];
  snprintf(payload, sizeof(payload), "{\"status\":\"searching\",\"sats\":%d}", sats);
  client.publish(TOPIC_GPS_STATUS, payload);
  Serial.printf("[MQTT TX] Published GPS Status -> %s\n", payload);
}

void handleGpsFixPacket(const String &received) {
  int latIdx = received.indexOf("LAT:");
  int lngIdx = received.indexOf(",LNG:");
  if (latIdx == -1 || lngIdx == -1) return;

  float lat = received.substring(latIdx + 4, lngIdx).toFloat();
  float lon = received.substring(lngIdx + 5).toFloat();

  char payload[100];
  snprintf(payload, sizeof(payload), "{\"lat\":%.6f,\"lon\":%.6f}", lat, lon);
  client.publish(TOPIC_LOCATION, payload);
  client.publish(TOPIC_GPS_STATUS, "{\"status\":\"fixed\"}");
  Serial.printf("[MQTT TX] Published Location -> %s\n", payload);
}

void handleStatusPacket(const String &received) {
  String statusVal = received.substring(7);
  statusVal.trim();

  // Normalize mapping keys for Ignition SCADA dictionary sync
  if (statusVal == "LORA_DUTY_CYCLE_ACTIVE") {
    statusVal = "LORA_DUTY_CYCLE";
  }

  char payload[80];
  snprintf(payload, sizeof(payload), "{\"status\":\"%s\"}", statusVal.c_str());
  client.publish(TOPIC_SYS_STATUS, payload);
  Serial.printf("[MQTT TX] Published System Status -> %s\n", payload);
}

void handleAlarmPacket(const String &received) {
  String alarmVal = received.substring(6);
  alarmVal.trim();
  char payload[80];
  snprintf(payload, sizeof(payload), "{\"alarm\":\"%s\"}", alarmVal.c_str());
  client.publish(TOPIC_ALARM, payload);
  Serial.printf("[MQTT TX] Published Alarm -> %s\n", payload);
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("\n\n===================================");
  Serial.println("   LANDSLIDE MASTER NODE BOOTING   ");
  Serial.println("===================================");
  
  connectWifi();
  espClient.setInsecure();
  client.setServer(mqtt_server, mqtt_port);
  client.setCallback(callback);

  Serial.println("[INIT] Initializing LoRa...");
  SPI.begin(LORA_SCK, LORA_MISO, LORA_MOSI, LORA_SS);
  LoRa.setPins(LORA_SS, LORA_RST, LORA_DIO0);
  if (!LoRa.begin(433E6)) {
    Serial.println("[ERROR] LoRa init failed. Check wiring.");
    while (1);
  }
  Serial.println("[INIT] LoRa Initialized successfully.");
  LoRa.receive();
  Serial.println("[INIT] Master Node Ready. Listening for Slave...\n");
}

void loop() {
  if (!client.connected()) reconnectMQTT();
  client.loop();

  processCommandBurstNonBlocking();

  int packetSize = LoRa.parsePacket();
  if (packetSize) {
    String received = "";
    while (LoRa.available()) received += (char)LoRa.read();
    
    int rssi = LoRa.packetRssi();
    Serial.printf("\n[LoRa RX] Packet: '%s' | Size: %d bytes | RSSI: %d dBm\n", received.c_str(), packetSize, rssi);

    if (received.startsWith("P:")) handleTelemetryPacket(received);
    else if (received.startsWith("SM:")) handleSoilPacket(received);
    else if (received.startsWith("SG:")) handleStrainPacket(received);
    else if (received.startsWith("GPS:SEARCHING")) handleGpsSearchingPacket(received);
    else if (received.startsWith("GPS:LAT:")) handleGpsFixPacket(received);
    else if (received.startsWith("STATUS:")) handleStatusPacket(received);
    else if (received.startsWith("ALARM:")) handleAlarmPacket(received);
    else Serial.println("[LoRa RX] Unknown packet type dropped.");

    if (hasPendingCommand && burstCount == 0) {
      burstCount = 10;
      lastBurstTime = millis();
      Serial.println("[LoRa TX] Slave wake window detected! Initiating synchronized burst stream.");
    }
  }
}