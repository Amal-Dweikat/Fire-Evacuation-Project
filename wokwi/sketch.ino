
#include <WiFi.h>
#include <PubSubClient.h>
#include <Wire.h>
#include <Adafruit_MCP23X17.h>
#include <DHT.h>
#include <ArduinoJson.h>

// WiFi settings
const char* wifiName = "Wokwi-GUEST";
const char* wifiPassword = "";

// MQTT settings
const char* mqttServer = "broker.emqx.io";
const int mqttPort = 1883;

const char* telemetryTopic =
  "fire-evacuation/smart-evacuation-system/telemetry";

const char* commandTopic =
  "fire-evacuation/smart-evacuation-system/commands/exits";

// MQTT objects
WiFiClient espClient;
PubSubClient mqttClient(espClient);

// MCP23017
Adafruit_MCP23X17 mcp;

// Buzzer
const int buzzerPin = 14;

// DHT22 sensors
DHT dht0(4, DHT22);
DHT dht1(13, DHT22);
DHT dht2(16, DHT22);
DHT dht3(17, DHT22);
DHT dht4(18, DHT22);
DHT dht5(19, DHT22);
DHT dht6(23, DHT22);
DHT dht7(25, DHT22);
DHT dht8(26, DHT22);
DHT dht9(27, DHT22);

DHT* dhtSensors[10] = {
  &dht0, &dht1, &dht2, &dht3, &dht4,
  &dht5, &dht6, &dht7, &dht8, &dht9
};

// MQ2 sensors connected to MCP23017
const int mqPins[10] = {
  0, 1, 2, 3, 4, 5, 6, 8, 9, 10
};

// PIR sensors for four rooms
const int pirPins[4] = {33, 32, 34, 35};

// Corridor LEDs connected to MCP23017
const int ledPins[6] = {
  7, 11, 12, 13, 14, 15
};
bool corridorLedRequested[6] = {false};
bool corridorLedBlink[6] = {false};

bool blinkState = false;
unsigned long lastBlinkTime = 0;
const unsigned long BLINK_INTERVAL = 500;

// Building locations
const char* locations[10] = {
  "Room_A", "Room_B", "Room_C", "Room_D",
  "Corridor_1", "Corridor_2", "Corridor_3",
  "Corridor_4", "Corridor_5", "Corridor_6"
};

// Fire detection
int highTempCount[10] = {0};
bool fireDetected[10] = {false};

const float TEMP_THRESHOLD = 50.0;
const int REQUIRED_HIGH_READINGS = 2;

// Connect to WiFi
void connectWiFi() {
  if (WiFi.status() == WL_CONNECTED) return;

  Serial.print("Connecting to WiFi...");

  WiFi.begin(wifiName, wifiPassword, 6);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("\nWiFi connected!");
  Serial.println(WiFi.localIP());
}

// Update buzzer according to fire status
void updateBuzzer() {
  bool anyFire = false;

  for (int i = 0; i < 10; i++) {
    if (fireDetected[i]) {
      anyFire = true;
      break;
    }
  }

  if (anyFire) {
    tone(buzzerPin, 2000);
  } else {
    noTone(buzzerPin);
  }
}

// Handle MQTT commands
void mqttCallback(char* topic, byte* payload, unsigned int length) {

  Serial.println("\nMQTT command received!");

  StaticJsonDocument<512> doc;

  DeserializationError error = deserializeJson(
    doc, payload, length
  );

  if (error) {
    Serial.print("JSON error: ");
    Serial.println(error.c_str());
    return;
  }

  JsonObject leds = doc["corridorLeds"].as<JsonObject>();

  if (leds.isNull()) {
    Serial.println("No corridorLeds object found!");
    return;
  }

  const char* corridorNames[6] = {
    "Corridor_1", "Corridor_2", "Corridor_3",
    "Corridor_4", "Corridor_5", "Corridor_6"
  };

    for (int i = 0; i < 6; i++) {

    corridorLedRequested[i] = false;
    corridorLedBlink[i] = false;

    if (leds.containsKey(corridorNames[i])) {
      corridorLedRequested[i] = leds[corridorNames[i]];
    }
  }

  JsonArray blinkList = doc["blink"].as<JsonArray>();

  if (!blinkList.isNull()) {

    for (JsonVariant item : blinkList) {

      const char* blinkCorridor = item.as<const char*>();

      for (int i = 0; i < 6; i++) {

        if (strcmp(blinkCorridor, corridorNames[i]) == 0) {
          corridorLedBlink[i] = true;
        }
      }
    }
  }

  if (doc.containsKey("recommendedExit")) {
    Serial.print("Recommended Exit: ");
    Serial.println(
      doc["recommendedExit"].as<const char*>()
    );
  }

  if (doc.containsKey("route")) {
    Serial.print("Route: ");

    for (JsonVariant location : doc["route"].as<JsonArray>()) {
      Serial.print(location.as<const char*>());
      Serial.print(" -> ");
    }

    Serial.println("END");
  }

  Serial.println("LED commands applied successfully!");
}

void updateCorridorLeds() {

  unsigned long currentTime = millis();

  if (currentTime - lastBlinkTime >= BLINK_INTERVAL) {
    lastBlinkTime = currentTime;
    blinkState = !blinkState;
  }

  for (int i = 0; i < 6; i++) {

    if (!corridorLedRequested[i]) {
      mcp.digitalWrite(ledPins[i], LOW);
    }

    else if (corridorLedBlink[i]) {
      mcp.digitalWrite(
        ledPins[i],
        blinkState ? HIGH : LOW
      );
    }

    else {
      mcp.digitalWrite(ledPins[i], HIGH);
    }
  }
}

// Connect to MQTT broker
void connectMQTT() {

  while (!mqttClient.connected()) {

    Serial.print("Connecting to EMQX...");

    if (mqttClient.connect("Amal_FireEvacuation_ESP32")) {

      Serial.println("MQTT connected!");

      mqttClient.subscribe(commandTopic);

      Serial.println("Subscribed to exit commands!");

    } else {

      Serial.print("Failed. State: ");
      Serial.println(mqttClient.state());

      delay(2000);
    }
  }
}

// Read sensors and publish one message per location
void publishLocationData(int i) {

  // Read MQ2
  int smokeValue = mcp.digitalRead(mqPins[i]);

  bool smokeDetected = (smokeValue == LOW);

  // Read DHT22
  float temperature = dhtSensors[i]->readTemperature();
  float humidity = dhtSensors[i]->readHumidity();

  // Detect high temperature
  if (!isnan(temperature)) {

    if (temperature >= TEMP_THRESHOLD) {
      highTempCount[i]++;
    } else {
      highTempCount[i] = 0;
    }
  }

  // Detect fire
  fireDetected[i] =
    smokeDetected ||
    (highTempCount[i] >= REQUIRED_HIGH_READINGS);

  updateBuzzer();

  // Read PIR for rooms only
  StaticJsonDocument<256> doc;

  doc["deviceId"] = "ESP32_01";
  doc["locationId"] = locations[i];
  doc["smokeDetected"] = smokeDetected;

  if (isnan(temperature)) {
    doc["temperatureC"] = nullptr;
  } else {
    doc["temperatureC"] = temperature;
  }

  if (isnan(humidity)) {
    doc["humidity"] = nullptr;
  } else {
    doc["humidity"] = humidity;
  }

  if (i < 4) {
    doc["presenceDetected"] =
      (digitalRead(pirPins[i]) == HIGH);
  } else {
    doc["presenceDetected"] = nullptr;
  }

  doc["uptimeMs"] = millis();

  char payload[256];

  serializeJson(doc, payload);

  Serial.println();
  Serial.print("Publishing: ");
  Serial.println(locations[i]);

  if (mqttClient.publish(telemetryTopic, payload)) {

    Serial.println("Message published successfully!");
    Serial.println(payload);

  } else {

    Serial.println("Message publishing failed!");
  }

  if (fireDetected[i]) {
    Serial.print("FIRE DETECTED IN: ");
    Serial.println(locations[i]);
  }
}

void setup() {

  Serial.begin(115200);

  pinMode(buzzerPin, OUTPUT);
  noTone(buzzerPin);

  // Initialize I2C and MCP23017
  Wire.begin(21, 22);

  if (!mcp.begin_I2C(0x20)) {

    Serial.println("ERROR: MCP23017 not found!");

    while (true) {
      delay(100);
    }
  }

  // Initialize MQ2 sensors
  for (int i = 0; i < 10; i++) {
    mcp.pinMode(mqPins[i], INPUT_PULLUP);
  }

  // Initialize corridor LEDs
  for (int i = 0; i < 6; i++) {

    mcp.pinMode(ledPins[i], OUTPUT);
    mcp.digitalWrite(ledPins[i], LOW);
  }

  // Initialize DHT22 sensors
  for (int i = 0; i < 10; i++) {
    dhtSensors[i]->begin();
  }

  // Initialize PIR sensors
  for (int i = 0; i < 4; i++) {
    pinMode(pirPins[i], INPUT);
  }

  Serial.println("All sensors initialized successfully!");

  // Connect to WiFi
  connectWiFi();

  // Configure MQTT
  mqttClient.setServer(mqttServer, mqttPort);
  mqttClient.setBufferSize(512);
  mqttClient.setCallback(mqttCallback);

  // Connect to MQTT
  connectMQTT();
}

void loop() {

  if (WiFi.status() != WL_CONNECTED) {
    connectWiFi();
  }

  if (!mqttClient.connected()) {
    connectMQTT();
  }

  mqttClient.loop();

  // Publish data for all ten locations
  for (int i = 0; i < 10; i++) {

    publishLocationData(i);

        mqttClient.loop();
    updateCorridorLeds();

    delay(100);
  }

  Serial.println("\n========== NEXT READING CYCLE ==========\n");

    unsigned long waitStart = millis();

  while (millis() - waitStart < 3000) {
    mqttClient.loop();
    updateCorridorLeds();
    delay(10);
  }
}
