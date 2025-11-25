#include <HardwareSerial.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <WiFiClientSecure.h>

#include <String>
#include <vector>
#include <Preferences.h>

#include <Arduino.h> // Required for ESP32 Arduino framework
#include <mbedtls/aes.h> // For AES encryption/decryption
#include <mbedtls/md5.h> // For MD5 hashing
#include <mbedtls/base64.h> // For Base64 decoding

 
const char* ssid = "ACTVN-TA1";
const char* password = "12345679";


const char* mqtt_server = "87dada129c32492096e1ac4964dc5540.s1.eu.hivemq.cloud";
int mqtt_port = 8883;
char* mqtt_username = "nguyenquy";
char* mqtt_password = "abcd123456789A";WiFiClientSecure espClient;
PubSubClient client(espClient);
Preferences preferences; 
unsigned long lastMsg = 0;
int value = 0;

#define msg_buffer_size (500)
char msg[msg_buffer_size];
String uid = "none"; 
String flah_license = "none";


unsigned char aes_key[16];
const unsigned char IV[16] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
const char* base64_encrypted_str;

#define RXD2 16
#define TXD2 17
static const char *root_ca PROGMEM = R"EOF(
-----BEGIN CERTIFICATE-----
MIIFazCCA1OgAwIBAgIRAIIQz7DSQONZRGPgu2OCiwAwDQYJKoZIhvcNAQELBQAw
TzELMAkGA1UEBhMCVVMxKTAnBgNVBAoTIEludGVybmV0IFNlY3VyaXR5IFJlc2Vh
cmNoIEdyb3VwMRUwEwYDVQQDEwxJU1JHIFJvb3QgWDEwHhcNMTUwNjA0MTEwNDM4
WhcNMzUwNjA0MTEwNDM4WjBPMQswCQYDVQQGEwJVUzEpMCcGA1UEChMgSW50ZXJu
ZXQgU2VjdXJpdHkgUmVzZWFyY2ggR3JvdXAxFTATBgNVBAMTDElTUkcgUm9vdCBY
MTCCAiIwDQYJKoZIhvcNAQEBBQADggIPADCCAgoCggIBAK3oJHP0FDfzm54rVygc
h77ct984kIxuPOZXoHj3dcKi/vVqbvYATyjb3miGbESTtrFj/RQSa78f0uoxmyF+
0TM8ukj13Xnfs7j/EvEhmkvBioZxaUpmZmyPfjxwv60pIgbz5MDmgK7iS4+3mX6U
A5/TR5d8mUgjU+g4rk8Kb4Mu0UlXjIB0ttov0DiNewNwIRt18jA8+o+u3dpjq+sW
T8KOEUt+zwvo/7V3LvSye0rgTBIlDHCNAymg4VMk7BPZ7hm/ELNKjD+Jo2FR3qyH
B5T0Y3HsLuJvW5iB4YlcNHlsdu87kGJ55tukmi8mxdAQ4Q7e2RCOFvu396j3x+UC
B5iPNgiV5+I3lg02dZ77DnKxHZu8A/lJBdiB3QW0KtZB6awBdpUKD9jf1b0SHzUv
KBds0pjBqAlkd25HN7rOrFleaJ1/ctaJxQZBKT5ZPt0m9STJEadao0xAH0ahmbWn
OlFuhjuefXKnEgV4We0+UXgVCwOPjdAvBbI+e0ocS3MFEvzG6uBQE3xDk3SzynTn
jh8BCNAw1FtxNrQHusEwMFxIt4I7mKZ9YIqioymCzLq9gwQbooMDQaHWBfEbwrbw
qHyGO0aoSCqI3Haadr8faqU9GY/rOPNk3sgrDQoo//fb4hVC1CLQJ13hef4Y53CI
rU7m2Ys6xt0nUW7/vGT1M0NPAgMBAAGjQjBAMA4GA1UdDwEB/wQEAwIBBjAPBgNV
HRMBAf8EBTADAQH/MB0GA1UdDgQWBBR5tFnme7bl5AFzgAiIyBpY9umbbjANBgkq
hkiG9w0BAQsFAAOCAgEAVR9YqbyyqFDQDLHYGmkgJykIrGF1XIpu+ILlaS/V9lZL
ubhzEFnTIZd+50xx+7LSYK05qAvqFyFWhfFQDlnrzuBZ6brJFe+GnY+EgPbk6ZGQ
3BebYhtF8GaV0nxvwuo77x/Py9auJ/GpsMiu/X1+mvoiBOv/2X/qkSsisRcOj/KK
NFtY2PwByVS5uCbMiogziUwthDyC3+6WVwW6LLv3xLfHTjuCvjHIInNzktHCgKQ5
ORAzI4JMPJ+GslWYHb4phowim57iaztXOoJwTdwJx4nLCgdNbOhdjsnvzqvHu7Ur
TkXWStAmzOVyyghqpZXjFaH3pO3JLF+l+/+sKAIuvtd7u+Nxe5AW0wdeRlN8NwdC
jNPElpzVmbUq4JUagEiuTDkHzsxHpFKVK7q4+63SM1N95R1NbdWhscdCb+ZAJzVc
oyi3B43njTOQ5yOf+1CceWxG1bQVs5ZufpsMljq4Ui0/1lvh+wjChP4kqKOJ2qxq
4RgqsahDYVvTH9w7jXbyLeiNdd8XM2w9U/t7y0Ff/9yi0GE44Za4rF2LN9d11TPA
mRGunUHBcnWEvgJBQl9nJEiU0Zsnvgc/ubhPgXRR4Xq37Z0j4r7g1SgEEzwxA57d
emyPxgcYxn/eR44/KJ4EBs+lVDR3veyJm+kXQ99b21/+jh5Xos1AnX5iItreGCc=
-----END CERTIFICATE-----
)EOF";
void setup_wifi(){
  delay(10);
  Serial.println("wifi Connecting!");
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED){
  delay(500);
  Serial.print(".");
  }
  Serial.println("Wifi Connected.");
}

void reconnect(){
  while(!client.connected()){
    Serial.print("Attempting MQTT connection...");
    String clientID = "ESPClient";
    //clientID += String(random(0xffff), HEX);
    if (client.connect(clientID.c_str(), mqtt_username, mqtt_password)){
      Serial.println("mqtt connected");
      // client.publish("dht", "Hello World!");
      // client.subscribe("uid_tasks");
      client.subscribe("0671FF39-30395641-57095944_signals");
      client.subscribe("0671FF39-30395641-57095944_aes");
      // client.subscribe("uid");
    }
    else{
      Serial.print("Failed. ");
      Serial.println("Try again in 5 seconds.");
      Serial.println(client.state());
      delay(5000);
    }
  }
}

void publishMessage(const char* topic, String payload, boolean retained) {
  if(client.publish(topic, payload.c_str(), retained))
    Serial.println("MQTT Published [" + String(topic) + "]: " + payload);
  else
    Serial.println("MQTT Publish Failed");
}
void saveToFlash(const char* key, const String& value) {
  preferences.begin("my-app", false);  // "my-app" là namespace, có thể đặt tùy ý
  preferences.putString(key, value);
  preferences.end();
}
String readFromFlash(const char* key) {
  preferences.begin("my-app", true);  // true = chỉ đọc
  String value = preferences.getString(key, ""); // giá trị mặc định là ""
  preferences.end();
  return value;
}

void callback(char* topic, byte* payload, unsigned int length){
  String incomingMessage = "";
  for (int i=0; i<length; i++) {
    incomingMessage += (char) payload[i]; //char* 
  }
  
  if (!strcmp(topic, "0671FF39-30395641-57095944_aes")){
    base64_encrypted_str = &incomingMessage[0];
    Serial.println("aes: " + incomingMessage);

    mbedtls_md5_context md5_ctx;

    const unsigned char password_utf16_le[] = {0x71, 0x00, 0x75, 0x00, 0x79, 0x00};
    const size_t password_utf16_len = sizeof(password_utf16_le);

    mbedtls_md5_init(&md5_ctx);
    mbedtls_md5_starts(&md5_ctx);
    mbedtls_md5_update(&md5_ctx, password_utf16_le, password_utf16_len);
    mbedtls_md5_finish(&md5_ctx, aes_key);
    mbedtls_md5_free(&md5_ctx); // Free context after use

    printBytes("Calculated AES Key (MD5 of 'quy' UTF-16-LE): ", aes_key, sizeof(aes_key));
    printBytes("IV: ", IV, sizeof(IV));

    size_t base64_encrypted_len = strlen(base64_encrypted_str);

    unsigned char decoded_encrypted_data[base64_encrypted_len];
    size_t actual_decoded_len = 0;

    int ret = mbedtls_base64_decode(decoded_encrypted_data, sizeof(decoded_encrypted_data), &actual_decoded_len,
                                    (unsigned char*)base64_encrypted_str, base64_encrypted_len);
    
    if(ret != 0){
      Serial.println("Decoding fails");
      return;
    }

    printBytes("Decoded Encrypted Data (Hex): ", decoded_encrypted_data, actual_decoded_len);

    unsigned char decrypted_buffer[actual_decoded_len];
    size_t decrypted_len = 0;

    // starting decryption
    if (decrypt_aes_cbc_pkcs7(decoded_encrypted_data, actual_decoded_len, aes_key, IV, decrypted_buffer, &decrypted_len)) {
      Serial.println("Decryption successful!");
      Serial.print("Decrypted Plaintext Length: ");
      Serial.println(decrypted_len); // This should be 70 if original was UTF-16LE

      // --- Option 1: Print as raw ASCII/UTF-8 bytes (might show squares for non-printable chars) ---
      Serial.println("\nDecrypted Plaintext (ASCII/UTF-8 interpretation): ");
      for (size_t i = 0; i < decrypted_len; i++) {
          Serial.print((char)decrypted_buffer[i]);
      }
      Serial.println();

      Serial.println("\nDecrypted Plaintext (Hexadecimal representation): ");
      printBytes("Bytes: ", decrypted_buffer, decrypted_len);

      Serial.println("\nDecrypted Plaintext (UTF-16LE character interpretation): ");
      if (decrypted_len % 2 == 0) { // UTF-16 characters are 2 bytes
        String str;
        for (size_t i = 0; i < decrypted_len; i += 2) {
          // Assuming little-endian: byte 0 is low byte, byte 1 is high byte
          // For ASCII characters in UTF-16LE, the high byte (i+1) will be 0x00.
          // We'll print the low byte as a char.
          if (decrypted_buffer[i+1] == 0x00 && decrypted_buffer[i] >= 0x20 && decrypted_buffer[i] <= 0x7E) {
              Serial2.print((char)decrypted_buffer[i]); // Print common ASCII chars
              str += (char)decrypted_buffer[i];
          } else {
              // For non-ASCII or multi-byte UTF-16 characters, you'd need a full
              // UTF-16 to UTF-8 conversion function or print as hex.
              // For now, print a placeholder or the raw byte.
              Serial.print("?"); // Placeholder for complex UTF-16 or non-printable chars
          }
        }
        saveToFlash("license", str);
        Serial.println("da luu vao flash" + str);
        Serial.println("doc tu flash" + readFromFlash("license"));
      }
      else {
        Serial.println("Decrypted length is not even, cannot interpret a");
      }
    } 
    else {
      Serial.println("Decryption failed!");
    }
  }

  if (!strcmp(topic, "0671FF39-30395641-57095944_signals")) {
    if (incomingMessage == "start") {
      Serial.println("Start DHT");
      Serial2.println("a");
      
    }
    else if (incomingMessage == "stop") {
      Serial.println("STOP DHT");
      Serial2.println("b"); 
    }
    // else if (incomingMessage == "login"){
    //   Serial2.println("login")
    // }
  }
  if (!strcmp(topic, "jhsh")) {
    if (incomingMessage == "begin") {
      Serial.println("BEGIN HCSR04");
     Serial2.println("begin"); 
    }
    else if (incomingMessage == "finish") {
      Serial.println("Finish HCSR04");
      Serial2.println("finish"); 
    }
  }

  if (!strcmp(topic, "0671FF39-30395641-57095944_signals")){
    if (incomingMessage == "login"){
      String license = readFromFlash("license");
      publishMessage("ESP1_aesESP",code(license), true);
      // Serial2.println("login");
      // Serial.println("sent login signal");
    }
  }

}

bool pkcs7_pad(
    const unsigned char* input_data,
    size_t input_len,
    unsigned char* padded_buffer,
    size_t* padded_len_out,
    size_t block_size) {

    if (!input_data || !padded_buffer || !padded_len_out || block_size == 0) {
        Serial.println("Error: Null pointer or invalid block_size for pkcs7_pad.");
        return false;
    }

    size_t padding_length = block_size - (input_len % block_size);
    if (padding_length == 0) { // If input_len is already a multiple of block_size, add a full block of padding
        padding_length = block_size;
    }

    *padded_len_out = input_len + padding_length;

    // Copy original data
    memcpy(padded_buffer, input_data, input_len);

    // Apply padding bytes
    for (size_t i = 0; i < padding_length; i++) {
        padded_buffer[input_len + i] = (unsigned char)padding_length;
    }
    return true;
}

void printBytes(const char* label, const unsigned char* data, size_t len) {
    Serial.print(label);
    for (size_t i = 0; i < len; i++) {
        if (data[i] < 0x10) Serial.print("0"); // Add leading zero for single-digit hex
        Serial.print(data[i], HEX);
        Serial.print(" "); 
    }
    Serial.println();
}


bool decrypt_aes_cbc_pkcs7(
    const unsigned char* encrypted_data,
    size_t encrypted_len,
    const unsigned char* key,
    const unsigned char* iv,
    unsigned char* decrypted_data_buffer,
    size_t* decrypted_len_out) {

    mbedtls_aes_context aes_ctx;
    unsigned char current_iv[16]; // Copy of IV to be modified during CBC operation

    // --- IMPORTANT VALIDATION ---
    // The length of encrypted data MUST be a multiple of the AES block size (16 bytes).
    if (encrypted_len == 0 || encrypted_len % 16 != 0) {
        Serial.printf("Error: Encrypted data length (%d bytes) must be a non-zero multiple of 16 bytes.\n", encrypted_len);
        return false;
    }
    // --- END IMPORTANT VALIDATION ---

    if (!key || !iv || !decrypted_data_buffer || !decrypted_len_out) {
        Serial.println("Error: Null pointer provided for decryption function arguments.");
        return false;
    }

    // Initialize AES context
    mbedtls_aes_init(&aes_ctx);

    // Set decryption key (128 bits for a 16-byte key)
    int ret = mbedtls_aes_setkey_dec(&aes_ctx, key, 128);
    if (ret != 0) {
        Serial.printf("Error setting AES decryption key: -0x%04X\n", -ret);
        mbedtls_aes_free(&aes_ctx);
        return false;
    }

    // Copy the initial IV for CBC mode
    memcpy(current_iv, iv, 16);

    // Perform AES decryption in CBC mode
    ret = mbedtls_aes_crypt_cbc(&aes_ctx, MBEDTLS_AES_DECRYPT, encrypted_len, current_iv, encrypted_data, decrypted_data_buffer);
    if (ret != 0) {
        Serial.printf("Error during AES CBC decryption: -0x%04X\n", -ret);
        mbedtls_aes_free(&aes_ctx);
        return false;
    }

    // PKCS7 Unpadding
    // The last byte of the decrypted data indicates the padding length.
    unsigned char padding_length = decrypted_data_buffer[encrypted_len - 1];

    // Basic validation for padding length (must be between 1 and 16)
    // Also, padding_length cannot be greater than the encrypted_len itself.
    if (padding_length == 0 || padding_length > 16 || padding_length > encrypted_len) {
        Serial.println("Error: Invalid PKCS7 padding length detected or padding too large for data.");
        mbedtls_aes_free(&aes_ctx);
        return false;
    }

    // Verify padding bytes (optional, but good practice)
    for (size_t i = 0; i < padding_length; i++) {
        if (decrypted_data_buffer[encrypted_len - 1 - i] != padding_length) {
            Serial.println("Error: PKCS7 padding bytes mismatch.");
            mbedtls_aes_free(&aes_ctx);
            return false;
        }
    }

    // Calculate actual plaintext length
    *decrypted_len_out = encrypted_len - padding_length;

    // Free AES context
    mbedtls_aes_free(&aes_ctx);

    return true;
}

bool encrypt_aes_cbc_pkcs7(
    const unsigned char* plaintext_data,
    size_t plaintext_len,
    const unsigned char* key,
    const unsigned char* iv,
    unsigned char* encrypted_data_buffer,
    size_t* encrypted_len_out) {

    mbedtls_aes_context aes_ctx;
    unsigned char current_iv[16]; // Copy of IV to be modified during CBC operation

    if (!plaintext_data || !key || !iv || !encrypted_data_buffer || !encrypted_len_out) {
        Serial.println("Error: Null pointer provided for encryption function arguments.");
        return false;
    }

    // 1. Determine padded length and allocate temporary buffer for padded plaintext
    size_t padded_plaintext_len;
    size_t padding_needed = 16 - (plaintext_len % 16);
    if (padding_needed == 16) { // If plaintext is already a multiple of 16, add a full block of padding
        padded_plaintext_len = plaintext_len + 16;
    } else {
        padded_plaintext_len = plaintext_len + padding_needed;
    }

    unsigned char padded_plaintext_buffer[padded_plaintext_len];

    // Apply PKCS7 padding
    if (!pkcs7_pad(plaintext_data, plaintext_len, padded_plaintext_buffer, &padded_plaintext_len, 16)) {
        Serial.println("Error: PKCS7 padding failed during encryption.");
        return false;
    }

    Serial.print("Padded plaintext length: ");
    Serial.println(padded_plaintext_len);
    printBytes("Padded plaintext bytes: ", padded_plaintext_buffer, padded_plaintext_len);

    // Initialize AES context
    mbedtls_aes_init(&aes_ctx);

    // Set encryption key (128 bits for a 16-byte key)
    int ret = mbedtls_aes_setkey_enc(&aes_ctx, key, 128);
    if (ret != 0) {
        Serial.printf("Error setting AES encryption key: -0x%04X\n", -ret);
        mbedtls_aes_free(&aes_ctx);
        return false;
    }

    // Copy the initial IV for CBC mode
    memcpy(current_iv, iv, 16);

    // Perform AES encryption in CBC mode
    // The output buffer size must be exactly padded_plaintext_len (a multiple of 16)
    ret = mbedtls_aes_crypt_cbc(&aes_ctx, MBEDTLS_AES_ENCRYPT, padded_plaintext_len, current_iv,
                                padded_plaintext_buffer, encrypted_data_buffer);
    if (ret != 0) {
        Serial.printf("Error during AES CBC encryption: -0x%04X\n", -ret);
        mbedtls_aes_free(&aes_ctx);
        return false;
    }

    // The length of the encrypted data is the same as the padded plaintext length
    *encrypted_len_out = padded_plaintext_len;

    // Free AES context
    mbedtls_aes_free(&aes_ctx);

    return true;
}


void setup(){
  delay(500);
  Serial.begin(9600); 
  delay(500);
  Serial2.begin(9600, SERIAL_8N1, RXD2, TXD2);
  Serial.println("Ready");
  setup_wifi();
 
  espClient.setCACert(root_ca);
  espClient.setInsecure();
  client.setServer(mqtt_server, mqtt_port);
  client.setCallback(callback);
  Serial.println(readFromFlash("license"));
}
String code(String license){
  int sLength = license.length();
  unsigned char plaintext_to_encrypt[2*sLength];
  Serial.println("trong code" + license);
  
  int textIndex = 0;

  for (int i=0; i< sLength; i++){
    plaintext_to_encrypt[textIndex] = (unsigned char) license[i];
    textIndex++;

    plaintext_to_encrypt[textIndex] = 0x00;
    textIndex++;
  }

  mbedtls_md5_context md5_ctx;

  const unsigned char password_utf16_le[] = {0x71, 0x00, 0x75, 0x00, 0x79, 0x00};
  const size_t password_utf16_len = sizeof(password_utf16_le);

  mbedtls_md5_init(&md5_ctx);
  mbedtls_md5_starts(&md5_ctx);
  mbedtls_md5_update(&md5_ctx, password_utf16_le, password_utf16_len);
  mbedtls_md5_finish(&md5_ctx, aes_key);
  mbedtls_md5_free(&md5_ctx); // Free context after use

  printBytes("Calculated AES Key (MD5 of 'quy' UTF-16-LE): ", aes_key, sizeof(aes_key));
  printBytes("IV: ", IV, sizeof(IV));

  size_t plaintext_to_encrypt_len = sizeof (plaintext_to_encrypt);
  unsigned char encrypted_output_buffer [plaintext_to_encrypt_len + 16];
  size_t encrypted_output_len = 0;

  Serial.print("Original plaintext length: ");
  Serial.println(plaintext_to_encrypt_len);
  printBytes("Original plaintext (Hex): ", plaintext_to_encrypt, plaintext_to_encrypt_len);

  if (encrypt_aes_cbc_pkcs7(plaintext_to_encrypt, plaintext_to_encrypt_len, 
                            aes_key, IV, encrypted_output_buffer, &encrypted_output_len)){
    Serial.println("Encryption successfully!");
    Serial.print("Encrypted ciphertext length: ");
    Serial.println(encrypted_output_len);
    printBytes("Encrypted ciphertext (Hex): ", encrypted_output_buffer, encrypted_output_len);
    
    
    size_t base64_encoded_buf_len = (encrypted_output_len / 3 + 1) * 4 + 1; // Approx. 4/3 * original + null terminator
    unsigned char base64_encrypted_str[base64_encoded_buf_len];
    size_t actual_base64_len = 0;
    
    int ret = mbedtls_base64_encode(base64_encrypted_str, base64_encoded_buf_len, &actual_base64_len, 
                                    encrypted_output_buffer, encrypted_output_len);
    
    if(ret == 0){
      base64_encrypted_str[actual_base64_len] = '\0';
      String tmp;
      for(int i = 0; i < actual_base64_len; i++){
        tmp += (char) base64_encrypted_str[i];
      }
      return tmp;
      // Serial.print("Encrypted base64 String: ");
      // Serial.println((char*) base64_encrypted_str);
      // publishMessage("ESP1_aesESP", (char*) base64_encrypted_str, true);
    }
    else{
      Serial.printf("Error during base64 encoding: -0x%04X\n", -ret);
    }
  }
  return "0";
}
void loop() {
  if (!client.connected()){
    reconnect();
  }
  client.loop();

  if (Serial2.available()){
    String receivedMsg = Serial2.readStringUntil('\n');
     //publishMessage("ESP1_licenseKey: ", receivedMsg, true);
    
    // if (receivedMsg.startsWith("ESP32 license_key: ")){ //
    //   receivedMsg = receivedMsg.substring(18);
    //   Serial.println(receivedMsg);
  delay(200);
  
  //Serial.println("STM32 replied: " + receivedMsg); 
    // }
  }
}
