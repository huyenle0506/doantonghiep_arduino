#include <Arduino.h> // Required for ESP32 Arduino framework
#include <mbedtls/aes.h> // For AES encryption/decryption
#include <mbedtls/md5.h> // For MD5 hashing
#include <mbedtls/base64.h> // For Base64 decoding

// --- Configuration matching your C# code ---
const char* PASSWORD = "quy";
// IV is from 1 to 16
const unsigned char IV[16] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};

// Function to print a byte array in hexadecimal format
void printBytes(const char* label, const unsigned char* data, size_t len) {
    Serial.print(label);
    for (size_t i = 0; i < len; i++) {
        if (data[i] < 0x10) Serial.print("0"); // Add leading zero for single-digit hex
        Serial.print(data[i], HEX);
        Serial.print(" ");
    }
    Serial.println();
}

/**
 * @brief Decrypts AES data using CBC mode and PKCS7 padding.
 *
 * This function takes encrypted data, a key, and an IV, then decrypts it
 * using AES-128 in CBC mode and removes PKCS7 padding.
 *
 * @param encrypted_data Pointer to the encrypted data.
 * @param encrypted_len Length of the encrypted data in bytes. Must be a multiple of 16.
 * @param key Pointer to the 16-byte AES key.
 * @param iv Pointer to the 16-byte Initialization Vector.
 * @param decrypted_data_buffer Buffer to store the decrypted (and unpadded) data.
 * Must be large enough to hold the original plaintext.
 * @param decrypted_len_out Pointer to store the actual length of the decrypted plaintext.
 * @return true if decryption and unpadding are successful, false otherwise.
 */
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

void setup() {
    Serial.begin(115200); // Initialize serial communication
    while (!Serial) { delay(100); } // Wait for serial port to connect

    Serial.println("\n--- ESP32 AES Decryption Example ---");

    // 1. Calculate AES Key from password ("quy") using MD5 hash of Unicode (UTF-16-LE) bytes
    unsigned char aes_key[16]; // MD5 hash is always 16 bytes (128 bits)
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

    // --- ENCRYPTED DATA FROM USER INPUT (Base64 encoded) ---
    const char* base64_encrypted_str = "c41U5NUnNYioKrty37znuNXNMBfYCKS2d9OkJKTMKKp48cXsAetPMtunWYdDLQHO+gyWEKhyEGml1DQtN+77AiSFtFAAnZtVuSIPqwzCB58=";
    size_t base64_encrypted_len = strlen(base64_encrypted_str);

    // Calculate buffer size needed for decoded data.
    // The decoded length will be approximately 3/4 of the Base64 length.
    // A safe size for the buffer is to assume it could be equal to the Base64 input string length.
    unsigned char decoded_encrypted_data[base64_encrypted_len]; // Allocate sufficient buffer
    size_t actual_decoded_len = 0;

    // Perform Base64 decoding
    int ret = mbedtls_base64_decode(decoded_encrypted_data, sizeof(decoded_encrypted_data), &actual_decoded_len,
                                     (const unsigned char*)base64_encrypted_str, base64_encrypted_len);

    if (ret != 0) {
        Serial.printf("Error during Base64 decoding: -0x%04X\n", -ret);
        Serial.printf("Base64 string length: %d\n", base64_encrypted_len);
        return; // Stop if decoding fails
    }

    Serial.print("Decoded Encrypted Data Length: ");
    Serial.println(actual_decoded_len); // This should be 66 bytes for your input
    printBytes("Decoded Encrypted Data (Hex): ", decoded_encrypted_data, actual_decoded_len);

    // Buffer to store decrypted data. Max size is actual_decoded_len (which must be a multiple of 16 for decryption).
    unsigned char decrypted_buffer[actual_decoded_len];
    size_t decrypted_len = 0;

    Serial.println("\n--- Starting Decryption ---");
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

        // --- Option 2: Print as Hexadecimal bytes (always useful for debugging) ---
        Serial.println("\nDecrypted Plaintext (Hexadecimal representation): ");
        printBytes("Bytes: ", decrypted_buffer, decrypted_len);

        // --- Option 3: Print as UTF-16LE characters (likely what you need to remove squares) ---
        // This assumes the decrypted_len is even and the data is UTF-16LE.
        // It skips the null bytes and directly prints the character.
        Serial.println("\nDecrypted Plaintext (UTF-16LE character interpretation): ");
        if (decrypted_len % 2 == 0) { // UTF-16 characters are 2 bytes
            for (size_t i = 0; i < decrypted_len; i += 2) {
                // Assuming little-endian: byte 0 is low byte, byte 1 is high byte
                // For ASCII characters in UTF-16LE, the high byte (i+1) will be 0x00.
                // We'll print the low byte as a char.
                if (decrypted_buffer[i+1] == 0x00 && decrypted_buffer[i] >= 0x20 && decrypted_buffer[i] <= 0x7E) {
                    Serial.print((char)decrypted_buffer[i]); // Print common ASCII chars
                } else {
                    // For non-ASCII or multi-byte UTF-16 characters, you'd need a full
                    // UTF-16 to UTF-8 conversion function or print as hex.
                    // For now, print a placeholder or the raw byte.
                    Serial.print("?"); // Placeholder for complex UTF-16 or non-printable chars
                }
            }
            Serial.println();
        } else {
            Serial.println("Decrypted length is not even, cannot interpret as UTF-16LE.");
        }

    } else {
        Serial.println("Decryption failed!");
    }
    Serial.println("---------------------------");
}

void loop() {
    // Nothing to do in loop for this example, decryption happens once in setup
    delay(10000); // Delay to prevent constant re-execution if setup finishes quickly
}
