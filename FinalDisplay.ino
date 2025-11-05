// ==== E-Paper Display Includes ====
#include <GxEPD2_BW.h>
#include <Adafruit_GFX.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include <Fonts/FreeSans9pt7b.h>
// ==== WiFi, WebSocket, HTTP, JSON ====
#include <WiFi.h>
#include <WebSocketsClient.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include "driver/rtc_io.h"

// ==== WiFi Credentials ====
const char* ssid = "Bharath";
const char* password = "12345678";

// ==== WebSocket Server ====
// const char* ws_host = "10.47.1.107";
// const uint16_t ws_port = 3008;
// const char* ws_path = "/";
const char* ws_host = "zeptrack.in";
const uint16_t ws_port = 443; // standard for WSS
const char* ws_path = "/secondapp";


// ==== WebSocket Object ====
WebSocketsClient webSocket;
String clientID;
String Responded = "Responded";

// ==== Pins ====
#define buttonPin 8
#define buzzerPin 9
#define WAKEUP_PIN_1 21
#define WAKEUP_PIN_2 19
#define PWR 7
#define BUSY 48
#define RES 47
#define DC 46
#define CS 45
RTC_DATA_ATTR int bootCount = 0;
bool messageReceived = false;
bool hasResponded = false;
bool isStatusFalse = false;

// ==== Auto Sleep Timer ====
unsigned long lastActivityTime = 0;
const unsigned long SLEEP_TIMEOUT = 1 * 25 * 1000UL;

GxEPD2_BW<GxEPD2_420_GYE042A87, GxEPD2_420_GYE042A87::HEIGHT> display(GxEPD2_420_GYE042A87(CS, DC, RES, BUSY));

String projectName = "Default Project";
String userName = "User123";
String messageText = "Waiting for message...";
bool showWarning = false;

void epdPower(int state) {
  pinMode(PWR, OUTPUT);
  digitalWrite(PWR, state);
}

void drawDisplay() {
  display.setRotation(0);
  display.setTextColor(GxEPD_BLACK);
  display.setFullWindow();
  display.firstPage();
  do {
    display.fillScreen(GxEPD_WHITE);
    display.fillRect(10, 10, 105, 30, GxEPD_BLACK);
    display.setCursor(14, 26);
    display.setFont(&FreeSans9pt7b);
    display.setTextColor(GxEPD_WHITE);
    display.print("ZEPTRACK");

    display.setTextColor(GxEPD_BLACK);
    display.fillRect(10, 50, 385, 80, GxEPD_WHITE);
    display.drawRect(10, 50, 385, 80, GxEPD_BLACK);
    display.setFont(&FreeSansBold12pt7b);
    display.setCursor(20, 80); display.print("Project:");
    display.setCursor(20, 110); display.print("Name:");
    display.setFont(&FreeSans9pt7b);
    display.setCursor(160, 80); display.print(projectName);
    display.setCursor(160, 110); display.print(userName);

    display.fillRect(10, 140, 100, 30, GxEPD_BLACK);
    display.setTextColor(GxEPD_WHITE);
    display.setCursor(20, 162); display.print("MESSAGE");

    display.fillRect(270, 140, 200, 30, GxEPD_BLACK);
    display.setCursor(280, 162);
    if (hasResponded) {
      display.print("RESPONDED");
    } else {
      display.print("RESPOND");
      display.fillTriangle(390, 155, 380, 150, 380, 160, GxEPD_WHITE);
    }

    display.setTextColor(GxEPD_BLACK);
    display.fillRect(10, 175, 385, 120, GxEPD_WHITE);
    display.drawRect(10, 175, 385, 120, GxEPD_BLACK);
    display.setCursor(20, 200);
    display.setFont(&FreeSans9pt7b);
    if (messageText.length() > 25) {
      display.println(messageText.substring(0, 25));
      display.setCursor(20, 220);
      display.println(messageText.substring(25));
    } else {
      display.println(messageText);
    }

    if (showWarning) {
      int triX = 360;
      int triY = 180;
      display.drawTriangle(triX, triY, triX - 10, triY + 15, triX + 10, triY + 15, GxEPD_BLACK);
      display.setCursor(triX - 3, triY + 13);
      display.print("!");
    }
  } while (display.nextPage());
}

bool sendBuzzerClearRequest() {
  HTTPClient http;
  http.begin("https://zeptrack.in/secondapp/api/buzzer");
  http.addHeader("Content-Type", "application/json");
  StaticJsonDocument<100> doc;
  doc["clientname"] = "ClientID3";
  String requestBody;
  serializeJson(doc, requestBody);

  Serial.println("[INFO] Sending HTTP POST to clear buzzer...");
  Serial.println("[POST Body] " + requestBody);

  int httpCode = http.POST(requestBody);
  Serial.print("[HTTP Response Code] ");
  Serial.println(httpCode);

  http.end();
  return (httpCode == 200);
}

void fetchInitialData() {
  HTTPClient http;
  http.begin("https://zeptrack.in/secondapp/api/clients/esp32");
  http.addHeader("Content-Type", "application/json");

  StaticJsonDocument<200> doc;
  doc["clientId"] = "ClientID3";
  String requestBody;
  serializeJson(doc, requestBody);

  Serial.println("[INFO] Sending HTTP POST to fetch initial data...");
  int httpCode = http.POST(requestBody);
  Serial.print("[HTTP Response Code] ");
  Serial.println(httpCode);

  if (httpCode == 200) {
    String response = http.getString();
    Serial.println("[HTTP Response Body] " + response);

    StaticJsonDocument<512> resDoc;
    DeserializationError error = deserializeJson(resDoc, response);

    if (!error) {
      if (resDoc.containsKey("project")) projectName = resDoc["project"].as<String>();
      if (resDoc.containsKey("name")) userName = resDoc["name"].as<String>();
      if (resDoc.containsKey("message")) messageText = resDoc["message"].as<String>();
      if (resDoc.containsKey("warning")) showWarning = resDoc["warning"];

      if (resDoc.containsKey("status")) {
        String status = resDoc["status"].as<String>();
        if (status == "false") {
          Serial.println("[STATUS] false → Buzzer ON, waiting for button press");
          // tone(buzzerPin, 3000);
          playRisingToneSweep(buzzerPin); 
          messageReceived = true;

          unsigned long startTime = millis();

          while (true) {
            if (digitalRead(buttonPin) == LOW && messageReceived) {
              Serial.println("[BUTTON] Pressed → Send clear request");

              if (sendBuzzerClearRequest()) {
                Serial.println("[CLEAR] Success → Buzzer OFF, enter sleep");
                hasResponded = true;
                messageReceived = false;
                noTone(buzzerPin);
                epdPower(HIGH);
                drawDisplay();
                display.hibernate();
                uint64_t wakeup_pins = (1ULL << WAKEUP_PIN_1) | (1ULL << WAKEUP_PIN_2);
                esp_sleep_enable_ext1_wakeup(wakeup_pins, ESP_EXT1_WAKEUP_ANY_HIGH); 
                esp_deep_sleep_start();
              } else {
                Serial.println("[CLEAR] Failed → Retry later");
                uint64_t wakeup_pins = (1ULL << WAKEUP_PIN_1) | (1ULL << WAKEUP_PIN_2);
                esp_sleep_enable_ext1_wakeup(wakeup_pins, ESP_EXT1_WAKEUP_ANY_HIGH); 
                esp_deep_sleep_start();
              }
            }

            if (millis() - startTime > 60000) {
              Serial.println("[TIMEOUT] No press → Sleep");
              noTone(buzzerPin);
              messageReceived = false;
              epdPower(HIGH);
              drawDisplay();
              display.hibernate();
              uint64_t wakeup_pins = (1ULL << WAKEUP_PIN_1) | (1ULL << WAKEUP_PIN_2);
              esp_sleep_enable_ext1_wakeup(wakeup_pins, ESP_EXT1_WAKEUP_ANY_HIGH); 
              esp_deep_sleep_start();
            }

            delay(100);
          }
        } else {
          Serial.println("[STATUS] true → Buzzer OFF");
          noTone(buzzerPin);
          epdPower(HIGH);
          drawDisplay();
          display.hibernate();
        }
      }
    } else {
      Serial.println("[ERROR] JSON parse failed");
    }
  } else {
    Serial.print("[HTTP ERROR] ");
    Serial.println(http.errorToString(httpCode));
  }
  http.end();
}

void onWebSocketEvent(WStype_t type, uint8_t* payload, size_t length) {
  switch (type) {
    case WStype_CONNECTED:
      Serial.println("[WEBSOCKET] Connected");
      webSocket.sendTXT("ClientID3:" + clientID);
      break;
    case WStype_TEXT: {
      Serial.println("[WEBSOCKET] Text received");
      StaticJsonDocument<256> doc;
      DeserializationError error = deserializeJson(doc, payload);
      if (!error) {
        if (doc.containsKey("project")) projectName = doc["project"].as<String>();
        if (doc.containsKey("name")) userName = doc["name"].as<String>();
        if (doc.containsKey("message")) messageText = doc["message"].as<String>();
        if (doc.containsKey("warning")) showWarning = doc["warning"];
        messageReceived = true;
        hasResponded = false;
        tone(buzzerPin, 3000);
        epdPower(HIGH);
        drawDisplay();
        display.hibernate();
        lastActivityTime = millis();
      }
      break;
    }
    case WStype_DISCONNECTED:
      Serial.println("[WEBSOCKET] Disconnected");
      break;
  }
}

void printWakeupReason() {
  esp_sleep_wakeup_cause_t reason = esp_sleep_get_wakeup_cause();
  switch (reason) {
    case ESP_SLEEP_WAKEUP_EXT0:
      Serial.println("[WAKEUP] Cause: ext0 (GPIO21 HIGH)");
      break;
    default:
      Serial.printf("[WAKEUP] Other: %d\n", reason);
      break;
  }
}
void playRisingToneSweep(int pin, int startFreq = 500, int endFreq = 4000, int step = 50, int delayTime = 5) {
  for (int freq = startFreq; freq <= endFreq; freq += step) {
    tone(pin, freq);
    delay(delayTime);
  }
  // noTone(pin);
// }


void setup() {
  Serial.begin(115200);
  delay(1000);

  pinMode(buttonPin, INPUT_PULLUP);
  pinMode(buzzerPin, OUTPUT);
  pinMode(WAKEUP_PIN_1, INPUT_PULLUP);
  pinMode(WAKEUP_PIN_2, INPUT_PULLUP);
  esp_sleep_wakeup_cause_t wakeup_reason = esp_sleep_get_wakeup_cause();
  Serial.print("[WAKEUP] Cause: ");
  Serial.println((int)wakeup_reason);

  ++bootCount;
  Serial.println("[BOOT] Count: " + String(bootCount));

  printWakeupReason();

  // Setup WiFi
  Serial.println("[WIFI] Connecting...");
  WiFi.begin(ssid, password);
  unsigned long startAttemptTime = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - startAttemptTime < 10000) {
    delay(500);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\n[WIFI] Connected!");
  } else {
    Serial.println("\n[WIFI] Connection Failed!");
  }

  clientID = WiFi.macAddress();
  clientID.replace(":", "");

  epdPower(HIGH);
  display.init();

  fetchInitialData();
  drawDisplay();
  display.hibernate();

  Serial.println("[WEBSOCKET] Starting");
  webSocket.beginSSL(ws_host, ws_port, ws_path);
  webSocket.onEvent(onWebSocketEvent);
  webSocket.setReconnectInterval(5000);

  lastActivityTime = millis();

    uint64_t wakeup_pins = (1ULL << WAKEUP_PIN_1) | (1ULL << WAKEUP_PIN_2);
  esp_sleep_enable_ext1_wakeup(wakeup_pins, ESP_EXT1_WAKEUP_ANY_HIGH);   // NEW: wake on GPIO21 HIGH
}

void loop() {
  webSocket.loop();

  if (digitalRead(buttonPin) == LOW && messageReceived) {
    Serial.println("[BUTTON] Pressed: send WebSocket");
    webSocket.sendTXT("ClientID3:" + Responded);
    hasResponded = true;
    messageReceived = false;
    noTone(buzzerPin);
    epdPower(HIGH);
    drawDisplay();
    display.hibernate();
    uint64_t wakeup_pins = (1ULL << WAKEUP_PIN_1) | (1ULL << WAKEUP_PIN_2);
    esp_sleep_enable_ext1_wakeup(wakeup_pins, ESP_EXT1_WAKEUP_ANY_HIGH); 
    Serial.println("[SLEEP] Deep sleep after response");
    esp_deep_sleep_start();
  }

  if (millis() - lastActivityTime > SLEEP_TIMEOUT) {
    Serial.println("[SLEEP] Timeout → Deep sleep");
      uint64_t wakeup_pins = (1ULL << WAKEUP_PIN_1) | (1ULL << WAKEUP_PIN_2);
  esp_sleep_enable_ext1_wakeup(wakeup_pins, ESP_EXT1_WAKEUP_ANY_HIGH); 
    esp_deep_sleep_start();
  }
}