#include <WiFi.h>
#include <PubSubClient.h>
#include <HX711.h>
#include <ArduinoJson.h>
#include <Preferences.h>

// HX711 pins
const int HX711_DT = 21;
const int HX711_CLK = 19;

// WiFi, MQTT broker and topic settings live in secrets.h (not committed).
// Copy secrets.example.h to secrets.h and fill in your own values.
#include "secrets.h"

const char* ssid = WIFI_SSID;
const char* password = WIFI_PASSWORD;

const char* mqtt_server = MQTT_SERVER;
const int mqtt_port = MQTT_PORT;
const char* mqtt_user = MQTT_USER;  // Leave empty if no auth
const char* mqtt_pass = MQTT_PASS;  // Leave empty if no auth
const char* client_id = MQTT_CLIENT_ID;

// MQTT topics for publishing scale readings and receiving settings
const char* scale_topic = MQTT_SCALE_TOPIC;
const char* scale_setting_topic = MQTT_SETTING_TOPIC;

// Timing
unsigned long lastReading = 0;
const unsigned long readingInterval = 1000;  // Read every 1 second

// Objects
WiFiClient espClient;
PubSubClient client(espClient);
HX711 scale;
Preferences prefs;

// Scale calibration (defaults; overridden by values saved in flash, if any)
long zero = 132665;
float calFactor = -30.27;
int samples = 10;
long rawReading;
bool haveReading = false;  // true once at least one raw reading has been taken

// Load saved calibration from flash, keeping defaults for anything not yet saved
void loadCalibration() {
  prefs.begin("scale", true);  // read-only
  zero = prefs.getLong("zero", zero);
  calFactor = prefs.getFloat("calFactor", calFactor);
  prefs.end();
  Serial.print("Calibration loaded: zero=");
  Serial.print(zero);
  Serial.print(", calFactor=");
  Serial.println(calFactor);
}

// Save current calibration to flash so it survives reboots
void saveCalibration() {
  prefs.begin("scale", false);
  prefs.putLong("zero", zero);
  prefs.putFloat("calFactor", calFactor);
  prefs.end();
  Serial.println("Calibration saved to flash");
}

void setup() {
  Serial.begin(115200);
  Serial.println("Starting ESP32 Scale Monitor...");
  
  // Initialize HX711
  scale.begin(HX711_DT, HX711_CLK);
  Serial.println("HX711 initialized");

  // Restore calibration saved by previous zero/calWeight commands
  loadCalibration();

  // Wait for scale to stabilize
  Serial.println("Waiting for scale to stabilize...");
  delay(2000);
  
  // Connect to WiFi
  setupWiFi();
  
  // Setup MQTT
  client.setServer(mqtt_server, mqtt_port);
  client.setCallback(mqttCallback);
  
  Serial.println("Setup complete!");


}

void loop() {
  // Maintain WiFi connection
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi disconnected, reconnecting...");
    setupWiFi();
  }
  
  // Maintain MQTT connection
  if (!client.connected()) {
    reconnectMQTT();
  }
  client.loop();
  
  // Read scale at specified interval
  if (millis() - lastReading >= readingInterval) {
    readAndPublishScale();
    lastReading = millis();
  }
}

void setupWiFi() {
  delay(10);
  Serial.println();
  Serial.print("Connecting to ");
  Serial.println(ssid);
  
  WiFi.begin(ssid, password);
  
  int attempt = 0;
  while (WiFi.status() != WL_CONNECTED && attempt < 20) {
    delay(1000);
    Serial.print(".");
    attempt++;
  }
  
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("");
    Serial.println("WiFi connected!");
    Serial.print("IP address: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("");
    Serial.println("WiFi connection failed!");
  }
}

void reconnectMQTT() {
  while (!client.connected()) {
    Serial.print("Attempting MQTT connection...");
    
    // Attempt to connect
    bool connected;
    if (strlen(mqtt_user) > 0) {
      connected = client.connect(client_id, mqtt_user, mqtt_pass);
    } else {
      connected = client.connect(client_id);
    }
    
    if (connected) {
      Serial.println("connected");
      // Subscribe to any topics you need here
      client.subscribe(scale_setting_topic);
      Serial.print("Subscribing to ");
      Serial.println(scale_setting_topic);
    } else {
      Serial.print("failed, rc=");
      Serial.print(client.state());
      Serial.println(" try again in 5 seconds");
      delay(5000);
    }
  }
}

void mqttCallback(char* topic, byte* payload, unsigned int length) {
  // Handle incoming MQTT messages here if needed
  Serial.print("Message arrived [");
  Serial.print(topic);
  Serial.print("] ");
  
  // Convert payload to char array
  char message[length + 1];
  memcpy(message, payload, length);
  message[length] = '\0';
  
  Serial.print("Received message: ");
  Serial.println(message);
  
  // Handle the message
  handleMqttMessage(message, length);
}

void readAndPublishScale() {
  float weight;
  if (scale.is_ready()) {
    // Get raw reading from HX711
    rawReading = scale.read_average(samples);
    haveReading = true;

    // Print raw reading for debugging
    Serial.print("Raw reading: ");
    Serial.println(rawReading);
    
    weight = (rawReading-zero)/calFactor;

    // Build JSON payload with weight, device IP and WiFi signal strength
    DynamicJsonDocument doc(256);
    doc["weight"] = serialized(String(weight, 2));
    doc["ip"] = WiFi.localIP().toString();
    doc["rssi"] = WiFi.RSSI();  // dBm

    String payload;
    serializeJson(doc, payload);
    
    if (client.publish(scale_topic, payload.c_str())) {
      Serial.print("Published to MQTT: ");
      Serial.println(payload);
    } else {
      Serial.println("Failed to publish to MQTT");
    }
    
  } else {
    Serial.println("HX711 not ready");
  }
}

void handleMqttMessage(char* payload, unsigned int length) {
  // Create a JSON document
  DynamicJsonDocument doc(1024);
  
  // Parse the JSON payload
  DeserializationError error = deserializeJson(doc, payload, length);
  
  // Check if parsing was successful
  if (error) {
    Serial.print("JSON parsing failed: ");
    Serial.println(error.c_str());
    return;
  }
  
  // Check if "averagingSamples" key exists
  if (doc.containsKey("averagingSamples")) {
    // Get the value and check if it's a positive integer
    JsonVariant value = doc["averagingSamples"];
    
    // Check if the value is an integer and is positive
    if (value.is<int>() && value.as<int>() > 0) {
      samples = value.as<int>();
      Serial.print("Updated samples to: ");
      Serial.println(samples);
    } else {
      Serial.println("averagingSamples is not a positive integer, ignoring");
    }
  }

  // Check if "zero" key exists
  if (doc.containsKey("zero")) {
    JsonVariant value = doc["zero"];
    
    // Check if the value is a boolean
    if (value.is<bool>()) {
      if (!value.as<bool>()) {
        Serial.println("zero is false, nothing to do");
      } else if (!haveReading) {
        Serial.println("No scale reading yet, cannot zero");
      } else {
        zero = rawReading;
        Serial.print("Updated zero to: ");
        Serial.println(zero);
        saveCalibration();
      }
    } else {
      Serial.println("zero is not a boolean, ignoring");
    }
  }

  if (doc.containsKey("calWeight")) {
    JsonVariant value = doc["calWeight"];
    
    // Check if the value is an integer and is positive
    if (value.is<int>() && value.as<int>() > 0) {
      
      int calWeight = value.as<int>();
      long netReading = rawReading - zero;
      if (!haveReading) {
        Serial.println("No scale reading yet, cannot calibrate");
      } else if (netReading == 0) {
        // A zero factor would make every weight divide by zero
        Serial.println("Net reading is 0 (no weight on scale?), ignoring calWeight");
      } else {
        calFactor = netReading / float(calWeight);
        Serial.print(calWeight);
        Serial.print(" g recorded with net reading of ");
        Serial.println(netReading);
        Serial.print("New calibration factor: ");
        Serial.println(calFactor, 4);
        saveCalibration();
      }
    } else {
      Serial.println("calWeight is not a positive integer, ignoring");
    }
  }
}
