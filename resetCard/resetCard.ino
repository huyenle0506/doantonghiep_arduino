#include <SPI.h>
#include <MFRC522.h>

#define SS_PIN 5
#define RST_PIN 4

MFRC522 mfrc522(SS_PIN, RST_PIN);

// Mã khóa mặc định
MFRC522::MIFARE_Key defaultKey;

void setup() {
  Serial.begin(115200);
  SPI.begin();
  mfrc522.PCD_Init();
  Serial.println("Đặt thẻ lên đầu đọc để reset dữ liệu...");

  // Khởi tạo khóa mặc định FF FF FF FF FF FF
  for(byte i=0; i<6; i++) defaultKey.keyByte[i] = 0xFF;
}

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

void loop() {
  // Kiểm tra thẻ mới
  if (!mfrc522.PICC_IsNewCardPresent() || !mfrc522.PICC_ReadCardSerial()) {
    delay(500);
    return;
  }

  String uid = "";
  for(byte i=0; i<mfrc522.uid.size; i++){
    char tmp[3]; sprintf(tmp,"%02X",mfrc522.uid.uidByte[i]);
    uid += tmp;
  }
  Serial.print("Thẻ UID: "); Serial.println(uid);

  if(!authSector(1)){
    Serial.println("Xác thực thẻ thất bại!");
    resetCrypto();
    return;
  }

  byte emptyBuffer[16] = {0};

  // Xóa user_id
  if(mfrc522.MIFARE_Write(4, emptyBuffer, 16) == MFRC522::STATUS_OK)
    Serial.println("Xóa user_id thành công");
  else Serial.println("Xóa user_id thất bại");

  // Xóa flight_id
  if(mfrc522.MIFARE_Write(5, emptyBuffer, 16) == MFRC522::STATUS_OK)
    Serial.println("Xóa flight_id thành công");
  else Serial.println("Xóa flight_id thất bại");

  // Xóa weight
  if(mfrc522.MIFARE_Write(6, emptyBuffer, 16) == MFRC522::STATUS_OK)
    Serial.println("Xóa weight thành công");
  else Serial.println("Xóa weight thất bại");

  resetCrypto();
  Serial.println("Đã reset xong thẻ!\n");
}
