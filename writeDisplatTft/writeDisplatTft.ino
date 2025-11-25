#include <WiFi.h>
#include <WebSocketsClient.h>
#include <ArduinoJson.h>
#include <TFT_eSPI.h>

TFT_eSPI tft = TFT_eSPI();
WebSocketsClient webSocket;

const char* ssid = "Redmi10";
const char* password = "huyenmia";

#define MAX_MSG 3

String messages[MAX_MSG];
int msgCount = 0;

// ===== HIỂN THỊ DANH SÁCH MESSAGES =====
void drawMessages() {
  tft.fillScreen(TFT_BLACK);
  tft.setTextColor(TFT_GREEN, TFT_BLACK);

  int blockHeight = tft.height() / MAX_MSG; // mỗi message chiếm khối
  int margin = 2;

  tft.setTextSize(1); // chữ nhỏ, vừa khối

  for (int i = 0; i < msgCount; i++) {
    int y = blockHeight * i + margin;
    tft.setCursor(5, y); // margin trái 5 px
    tft.println(messages[i]);
  }
}

// ===== THÊM MESSAGE MỚI =====
void addMessage(String msg) {
  if (msgCount < MAX_MSG) {
    messages[msgCount++] = msg;
  } else {
    for (int i = 0; i < MAX_MSG - 1; i++) {
      messages[i] = messages[i + 1];
    }
    messages[MAX_MSG - 1] = msg;
  }
  drawMessages();
}

// ===== CALLBACK SOCKET =====
void onWebSocketEvent(WStype_t type, uint8_t *payload, size_t length) {
  if (type == WStype_TEXT) {
    DynamicJsonDocument doc(1024);
    DeserializationError error = deserializeJson(doc, payload);
    if (error) {
      Serial.println("Invalid JSON");
      return;
    }

    if (doc["status"] == "flight_success") {
      String msg = doc["data"]["message"].as<String>();
      addMessage(msg);
      Serial.println("Flight success: " + msg);
    }
  }
}

void setup() {
  Serial.begin(115200);

  // ===== TFT =====
  tft.init();
  tft.setRotation(0); // xoay ngang
  tft.fillScreen(TFT_BLACK);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setTextSize(1); // chữ nhỏ
  tft.setCursor(10, 10);
  tft.println("Waiting socket...");

  // ===== WIFI =====
  WiFi.begin(ssid, password);
  Serial.print("Connecting WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(300);
    Serial.print(".");
  }
  Serial.println("\nWiFi connected!");

  // ===== SOCKET =====
  webSocket.begin("10.203.170.49", 3000, "/");
  webSocket.onEvent(onWebSocketEvent);
}

void loop() {
  webSocket.loop();
}
