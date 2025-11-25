#include "HX711.h"

#define DT 12
#define SCK 13

HX711 scale;

// Giá trị scale factor lấy từ lần trước (dùng tuyệt đối)
float scaleFactor = -712.791992;  // Lấy giá trị tuyệt đối (bỏ dấu âm)

void setup() {
  Serial.begin(115200);
  scale.begin(DT, SCK);

  scale.set_scale(scaleFactor);

  Serial.println("Tare cân trống...");
  scale.tare();

  Serial.println("Bắt đầu đo trọng lượng...");
}

void loop() {
  float weight = scale.get_units(10);
  
  if(weight < 0.3) weight = 0;  // Bỏ qua trọng lượng nhỏ

  Serial.print("Trọng lượng đo được: ");
  Serial.print(weight, 2);
  Serial.println(" g");

  delay(1000);
}
