#include <WiFi.h>
#include <WebSocketsClient.h>
#include <ArduinoJson.h>
#include <SPI.h>
#include <MFRC522.h>

#define SS_PIN 5
#define RST_PIN 4
MFRC522 mfrc522(SS_PIN, RST_PIN);

const char* ssid = "Trong Thien";
const char* password = "244466666";

WebSocketsClient webSocket;

// ----------------- Helpers -----------------
MFRC522::MIFARE_Key defaultKey;

void resetCrypto() {
  mfrc522.PICC_HaltA();
  mfrc522.PCD_StopCrypto1();
}

bool reselectCard() {
  if (!mfrc522.PICC_IsNewCardPresent()) return false;
  if (!mfrc522.PICC_ReadCardSerial()) return false;
  return true;
}

bool authSector(byte sector) {
  resetCrypto();
  delay(5);

  byte trailerBlock = sector * 4 + 3;
  MFRC522::StatusCode status = mfrc522.PCD_Authenticate(
    MFRC522::PICC_CMD_MF_AUTH_KEY_A,
    trailerBlock, &defaultKey, &(mfrc522.uid)
  );

  if (status != MFRC522::STATUS_OK) {
    Serial.print("Auth failed at sector ");
    Serial.print(sector);
    Serial.print(": ");
    Serial.println(mfrc522.GetStatusCodeName(status));
    return false;
  }
  return true;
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

// ----------------- Card ops -----------------
bool isCardEmpty() {
  if (!reselectCard()) return false;
  if (!authSector(1)) return false;

  byte buffer[18];
  byte size;

  for (byte block = 4; block <= 5; block++) {
    size = sizeof(buffer);
    if (mfrc522.MIFARE_Read(block, buffer, &size) != MFRC522::STATUS_OK) {
      Serial.print("Read failed at block "); Serial.println(block);
      resetCrypto();
      return false;
    }
    for (int i = 0; i < 16; i++) {
      if (buffer[i] != 0x00) {
        resetCrypto();
        return false;
      }
    }
  }

  resetCrypto();
  return true;
}

void readCardData(DynamicJsonDocument &doc) {
  if (!reselectCard()) return;
  if (!authSector(1)) return;

  byte buffer[18];
  byte size = sizeof(buffer);

  if (mfrc522.MIFARE_Read(4, buffer, &size) == MFRC522::STATUS_OK) {
    buffer[15] = 0;
    doc["user_id"] = String((char*)buffer);
    Serial.print("Read user_id: "); Serial.println((char*)buffer);
  }

  size = sizeof(buffer);
  if (mfrc522.MIFARE_Read(5, buffer, &size) == MFRC522::STATUS_OK) {
    buffer[15] = 0;
    doc["flight_id"] = String((char*)buffer);
    Serial.print("Read flight_id: "); Serial.println((char*)buffer);
  }

  resetCrypto();
}

bool writeCardData(DynamicJsonDocument &doc, bool force = false) {
  if (!reselectCard()) return false;
  if (!authSector(1)) return false;

  if (!force && !isCardEmpty()) {
    Serial.println("Card already has data — will not overwrite.");
    resetCrypto();
    return false;
  }

  byte buffer[16] = {0};
  String user_id = doc["user_id"] | "";
  user_id.toCharArray((char*)buffer, 16);
  if (mfrc522.MIFARE_Write(4, buffer, 16) != MFRC522::STATUS_OK) {
    Serial.println("Write user_id failed");
    resetCrypto();
    return false;
  }
  Serial.print("Write user_id OK: "); Serial.println(user_id);

  memset(buffer, 0, 16);
  String flight_id = doc["flight_id"] | "";
  flight_id.toCharArray((char*)buffer, 16);
  if (mfrc522.MIFARE_Write(5, buffer, 16) != MFRC522::STATUS_OK) {
    Serial.println("Write flight_id failed");
    resetCrypto();
    return false;
  }
  Serial.print("Write flight_id OK: "); Serial.println(flight_id);

  resetCrypto();
  return true;
}

bool resetCard() {
  if (!reselectCard()) return false;
  if (!authSector(1)) return false;

  byte buffer[16] = {0};
  if (mfrc522.MIFARE_Write(4, buffer, 16) != MFRC522::STATUS_OK) {
    Serial.println("Reset user_id failed");
    resetCrypto();
    return false;
  }
  if (mfrc522.MIFARE_Write(5, buffer, 16) != MFRC522::STATUS_OK) {
    Serial.println("Reset flight_id failed");
    resetCrypto();
    return false;
  }

  Serial.println("Card reset done");
  resetCrypto();
  return true;
}

// ----------------- WebSocket -----------------
void onWebSocketEvent(WStype_t type, uint8_t* payload, size_t length) {
  if (type == WStype_CONNECTED) {
    Serial.println("Connected to Node.js server!");
  }

  if (type == WStype_TEXT) {
    DynamicJsonDocument doc(512);
    deserializeJson(doc, payload);

    Serial.println("==> Received from server:");
    Serial.println((char*)payload);

    if (doc["action"] == "reset") {
      if (resetCard()) {
        webSocket.sendTXT("{\"status\":\"reset_done\"}");
      } else {
        Serial.println("Reset failed (no card?)");
      }
    } else if (doc["action"] == "new" && doc.containsKey("user_id") && doc.containsKey("flight_id")) {
      if (writeCardData(doc, true)) {
        webSocket.sendTXT("{\"status\":\"done\"}");
      } else {
        webSocket.sendTXT("{\"status\":\"failed\"}");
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

  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi connected!");

  webSocket.begin("192.168.100.13", 3000, "/");
  webSocket.onEvent(onWebSocketEvent);
  webSocket.setReconnectInterval(5000);
}

// ----------------- Loop -----------------
void loop() {
  webSocket.loop();

  if (mfrc522.PICC_IsNewCardPresent() && mfrc522.PICC_ReadCardSerial()) {
    String uid = uidToString();
    Serial.print("Card detected UID: "); Serial.println(uid);

    DynamicJsonDocument doc(256);
    doc["uid"] = uid;

    if (isCardEmpty()) {
      Serial.println("Card empty → request data from server");
      String msg; serializeJson(doc, msg);
      webSocket.sendTXT(msg);
    } else {
      Serial.println("Card has data → push to server");
      readCardData(doc);
      String msg; serializeJson(doc, msg);
      webSocket.sendTXT(msg);
    }
  }
}
