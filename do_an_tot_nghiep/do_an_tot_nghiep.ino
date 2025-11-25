#include <Wire.h>
#include <Adafruit_PN532.h>

// Địa chỉ I2C đúng với module của bạn (dò bằng I2C Scanner), ví dụ: 0x28
#define PN532_I2C_ADDRESS 0x28

Adafruit_PN532 nfc(Wire);

void setup() {
    Serial.begin(115200);
    Serial.println("Initializing PN532 via I2C...");

    Wire.begin(21, 22);  // SDA = 21, SCL = 22
    nfc.begin();

    uint32_t version = nfc.getFirmwareVersion();
    if (!version) {
        Serial.println("Không tìm thấy PN532!");
        while (1);
    }

    Serial.print("Found PN532 with firmware version: ");
    Serial.print((version >> 24) & 0xFF, HEX);
    Serial.print('.');
    Serial.println((version >> 16) & 0xFF, HEX);

    nfc.SAMConfig();
    Serial.println("PN532 ready!");
}

void loop() {
    Serial.println("Đang chờ thẻ NFC...");

    uint8_t uid[7];
    uint8_t uidLength;

    if (nfc.readPassiveTargetID(PN532_MIFARE_ISO14443A, uid, &uidLength)) {
        Serial.print("Tìm thấy thẻ với UID: ");
        for (uint8_t i = 0; i < uidLength; i++) {
            Serial.print(uid[i], HEX); Serial.print(" ");
        }
        Serial.println();
        delay(2000);
    }

    delay(1000);
}
