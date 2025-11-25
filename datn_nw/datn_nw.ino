#include <WiFi.h>
#include <WebSocketsClient.h>
#include <ArduinoJson.h>
#include <SPI.h>
#include <MFRC522.h>
#include "HX711.h"

#define SS_PIN 5
#define RST_PIN 4
#define LOADCELL_DOUT_PIN 25
#define LOADCELL_SCK_PIN 26

MFRC522 mfrc522(SS_PIN, RST_PIN);
WebSocketsClient webSocket;
HX711 scale;

const char* ssid = "Redmi10";
const char* password = "huyenmia";

float calibration_factor = -7050.0;

MFRC522::MIFARE_Key defaultKey;
DynamicJsonDocument pendingData(256);
bool hasPendingData = false;
bool cardPresent = false;

// ----------------- Load Cell -----------------
void setupLoadCell() {
  scale.begin(LOADCELL_DOUT_PIN, LOADCELL_SCK_PIN);
  scale.set_scale(calibration_factor);
  scale.tare();
  Serial.println("HX711 initialized and tared.");
}

float getWeight() {
  if (!scale.is_ready()) {
    Serial.println("⚠️ HX711 not ready!");
    return 0.0;
  }
  float w = scale.get_units(10);
  Serial.print("Raw HX711 reading: "); Serial.println(w);
  if (abs(w) < 0.05) w = 0.0;
  return w;
}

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
    char tmp[3]; sprintf(tmp,"%02X",mfrc522.uid.uidByte[i]); strcat(uidBuf,tmp);
  }
  return String(uidBuf);
}

// ----------------- Card Operations -----------------
bool writeCardData(DynamicJsonDocument &doc, float weight=0.0) {
  byte buffer[16];
  if(!authSector(1)) return false;

  String user_id = doc["user_id"] | "";
  if(user_id.length()>15) user_id = user_id.substring(0,15);
  memset(buffer,0,16); user_id.toCharArray((char*)buffer,16);
  if(mfrc522.MIFARE_Write(4, buffer,16)!=MFRC522::STATUS_OK){ resetCrypto(); return false; }

  String flight_id = doc["flight_id"] | "";
  if(flight_id.length()>15) flight_id = flight_id.substring(0,15);
  memset(buffer,0,16); flight_id.toCharArray((char*)buffer,16);
  if(mfrc522.MIFARE_Write(5, buffer,16)!=MFRC522::STATUS_OK){ resetCrypto(); return false; }

  int wInt = int(weight*100);
  buffer[0] = (wInt>>8)&0xFF; buffer[1] = wInt&0xFF;
  for(int i=2;i<16;i++) buffer[i]=0;
  if(mfrc522.MIFARE_Write(6, buffer,16)!=MFRC522::STATUS_OK){ resetCrypto(); return false; }

  resetCrypto(); delay(50);
  return true;
}

void readCardData(DynamicJsonDocument &doc) {
  String uid = uidToString();
  if(!authSector(1)){ doc["status"]="empty"; return; }

  byte buffer[18]; String user_id="", flight_id=""; float weight=0.0;

  byte size = sizeof(buffer);
  if(mfrc522.MIFARE_Read(4, buffer,&size)==MFRC522::STATUS_OK){ buffer[15]=0; user_id=String((char*)buffer);}
  size = sizeof(buffer);
  if(mfrc522.MIFARE_Read(5, buffer,&size)==MFRC522::STATUS_OK){ buffer[15]=0; flight_id=String((char*)buffer);}
  size = sizeof(buffer);
  if(mfrc522.MIFARE_Read(6, buffer,&size)==MFRC522::STATUS_OK){
    int wInt = (buffer[0]<<8)|buffer[1]; weight=float(wInt)/100.0;
  }

  resetCrypto();

  doc["port"]="A_HN"; doc["uid"]=uid; doc["weight"]=weight;
  if(user_id.length()>0 || flight_id.length()>0){ doc["status"]="exists"; doc["user_id"]=user_id; doc["flight_id"]=flight_id;}
  else doc["status"]="empty";
}

// ----------------- WebSocket Event -----------------
void onWebSocketEvent(WStype_t type,uint8_t* payload,size_t length){
  if(type==WStype_CONNECTED){
    Serial.println("Connected to server!");
  }

  if(type==WStype_TEXT){
    DynamicJsonDocument doc(512); deserializeJson(doc,payload);
    Serial.println("Received from server:"); Serial.println((char*)payload);
    if(doc.containsKey("port") && String(doc["port"].as<const char*>())=="A_HN"){
      if(doc.containsKey("user_id") && doc.containsKey("flight_id")){
        pendingData.clear();
        pendingData["user_id"]=doc["user_id"];
        pendingData["flight_id"]=doc["flight_id"];
        pendingData["weight"]=doc["weight"]|0.0;
        hasPendingData=true;
        Serial.println("Pending data saved, waiting for card...");
      }
    }
  }
}

// ----------------- Setup -----------------
void setup(){
  Serial.begin(115200); SPI.begin(); mfrc522.PCD_Init(); setupLoadCell();
  for(byte i=0;i<6;i++) defaultKey.keyByte[i]=0xFF;
  WiFi.begin(ssid,password);
  while(WiFi.status()!=WL_CONNECTED){ delay(500); Serial.print("."); }
  Serial.println("\nWiFi connected!");
  webSocket.begin("10.203.170.49",3000,"/");
  webSocket.onEvent(onWebSocketEvent);
  webSocket.setReconnectInterval(5000);
}

// ----------------- Loop -----------------
void loop() {
  webSocket.loop();

  // Kiểm tra có thẻ mới không
  if (mfrc522.PICC_IsNewCardPresent() && mfrc522.PICC_ReadCardSerial()) {
    String uid = uidToString();
    Serial.print("Card detected UID: "); Serial.println(uid);

    // Lấy trọng lượng hiện tại
    float weightNow = getWeight();
    Serial.print("Weight read: "); Serial.println(weightNow);

    DynamicJsonDocument doc(512);
    doc["uid"] = uid;
    doc["port"] = "A_HN";
    doc["weight"] = weightNow;

    // Nếu có dữ liệu pending từ server thì ghi vào thẻ
    if (hasPendingData) {
      pendingData["uid"] = uid;
      if (writeCardData(pendingData, weightNow)) {
        doc["status"] = "done";
        doc["user_id"] = pendingData["user_id"];
        doc["flight_id"] = pendingData["flight_id"];
        hasPendingData = false;
      } else {
        doc["status"] = "failed";
      }
    } else {
      // Nếu không có pending data, chỉ đọc thẻ (nếu có dữ liệu cũ)
      readCardData(doc);
      // Ghi lại weight thực từ cân
      doc["weight"] = weightNow;
    }

    // Gửi dữ liệu lên server
    String msg;
    serializeJson(doc, msg);
    webSocket.sendTXT(msg);

    Serial.println("Sent card + weight:");
    Serial.println(msg);
  }
}

