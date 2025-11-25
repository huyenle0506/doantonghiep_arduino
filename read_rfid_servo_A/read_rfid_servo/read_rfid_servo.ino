#include <WiFi.h>
#include <WebSocketsClient.h>
#include <ArduinoJson.h>
#include <SPI.h>
#include <MFRC522.h>
#include <ESP32Servo.h>

#define SS_PIN 5
#define RST_PIN 4
#define SERVO_PIN 26  // chỉ dùng 1 servo

MFRC522 mfrc522(SS_PIN, RST_PIN);
WebSocketsClient webSocket;
Servo servo1;

const char* ssid = "Redmi10";
const char* password = "huyenmia";

MFRC522::MIFARE_Key defaultKey;
bool checkSuccessSent = false;

// ----------------- RFID Helpers -----------------
bool authSector(byte sector) {
  byte trailerBlock = sector * 4 + 3;
  MFRC522::StatusCode status = (MFRC522::StatusCode)
      mfrc522.PCD_Authenticate(MFRC522::PICC_CMD_MF_AUTH_KEY_A, trailerBlock, &defaultKey, &(mfrc522.uid));
  return status == MFRC522::STATUS_OK;
}

void resetCrypto() {
  mfrc522.PICC_HaltA();
  mfrc522.PCD_StopCrypto1();
}

String uidToString() {
  char uidBuf[32] = {0};
  for (byte i = 0; i < mfrc522.uid.size; i++) {
    char tmp[3];
    sprintf(tmp, "%02X", mfrc522.uid.uidByte[i]);
    strcat(uidBuf, tmp);
  }
  return String(uidBuf);
}

// ----------------- Servo Helpers -----------------
void servoSetNeutral() {
  servo1.write(0);
}

void servoMoveNonBlocking(int angle, int duration_ms) {
    servo1.write(angle);
    unsigned long start = millis();
    while (millis() - start < duration_ms) {
        webSocket.loop();
        delay(1);
    }
    servo1.write(0);
}

// ----------------- Read Card Data -----------------
void readCardData(DynamicJsonDocument &doc) {
  String uid = uidToString();
  if (!authSector(1)) {
    doc["status"] = "empty";
    return;
  }

  byte buffer[18];
  String user_id = "", flight_id = "";
  float weight = 0.0;
  byte size = sizeof(buffer);

  if (mfrc522.MIFARE_Read(4, buffer, &size) == MFRC522::STATUS_OK) {
    buffer[15] = 0;
    user_id = String((char*)buffer);
  }
  if (mfrc522.MIFARE_Read(5, buffer, &size) == MFRC522::STATUS_OK) {
    buffer[15] = 0;
    flight_id = String((char*)buffer);
  }
  if (mfrc522.MIFARE_Read(6, buffer, &size) == MFRC522::STATUS_OK) {
    int wInt = (buffer[0] << 8) | buffer[1];
    weight = float(wInt) / 100.0;
  }

  resetCrypto();

  doc["port"] = "A_HCM";  // ✅ Port của trạm hiện tại
  doc["uid"] = uid;
  doc["weight"] = weight;

  if (user_id.length() > 0 || flight_id.length() > 0) {
    doc["status"] = "exists";
    doc["user_id"] = user_id;
    doc["flight_id"] = flight_id;
  } else {
    doc["status"] = "empty";
  }
}

// ----------------- WebSocket Event -----------------
void onWebSocketEvent(WStype_t type, uint8_t* payload, size_t length) {
  if (type == WStype_TEXT) {
    DynamicJsonDocument doc(1024);
    deserializeJson(doc, payload);

    if (doc["status"] == "exists") {
      JsonObject data = doc["data"];
      String port_to = data["flight"]["port_to"].as<String>();
      String local_port = "A_HCM";  // port của trạm hiện tại
      String port_current = data["port_current"].as<String>();


      Serial.print("📦 Server port_to: "); Serial.println(port_to);
      Serial.print("🏠 Local port: "); Serial.println(local_port);

      // ✅ Chỉ gạt servo khi port_to == A_HCM
      if (port_to == local_port && local_port == port_current) {
        Serial.println("🟢 Trùng port → Servo gạt 90°");
        Serial.println(local_port);
        DynamicJsonDocument sendDoc(256);
        sendDoc["action"] = "check_success";
        sendDoc["user_id"] = data["user_id"];
        sendDoc["flight_id"] = data["flight_id"];
        sendDoc["uid"] = data["uid"];

        String msg;
        serializeJson(sendDoc, msg);
        webSocket.sendTXT(msg);

        Serial.println("📤 Sent check_success to server:");
        Serial.println(msg);
        servoMoveNonBlocking(90,2000);
      } else {
        Serial.println("⚠️ Port khác → Servo không gạt");
      }
    }
  }
}

// ----------------- Setup -----------------
void setup() {
  Serial.begin(115200);
  SPI.begin();
  mfrc522.PCD_Init();
  for (byte i = 0; i < 6; i++) defaultKey.keyByte[i] = 0xFF;

  servo1.attach(SERVO_PIN);
  servoSetNeutral();

  Serial.println("🔌 Connecting to WiFi...");
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\n✅ WiFi connected!");

  webSocket.begin("10.203.170.49", 3000, "/");
  webSocket.onEvent(onWebSocketEvent);
  webSocket.setReconnectInterval(5000);
}

// ----------------- Loop -----------------
void loop() {
  webSocket.loop();

  if (mfrc522.PICC_IsNewCardPresent() && mfrc522.PICC_ReadCardSerial()) {
    checkSuccessSent = false;

    String uid = uidToString();
    Serial.print("\n🎫 Card detected UID: ");
    Serial.println(uid);

    DynamicJsonDocument doc(512);
    doc["action"] = "readData";
    readCardData(doc);

    String msg;
    serializeJson(doc, msg);
    webSocket.sendTXT(msg);

    Serial.println("📤 Sent card data to server:");
    Serial.println(msg);
  }
}
