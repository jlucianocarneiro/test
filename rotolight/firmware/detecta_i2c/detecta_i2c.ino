// =====================================================================
// detecta_i2c — varredura para identificar o controlador de TOUCH da placa
// ESP32-S3 (4,0" 320x480 capacitiva). Grave este sketch, abra o Monitor
// Serial a 115200 e veja em quais pinos SDA/SCL apareceu um chip I2C.
//
// Endereços conhecidos:
//   GT911   -> 0x5D  (ou 0x14)
//   FT5x06 / FT6236 / FT6336 -> 0x38
//   CST816 / CST820         -> 0x15
//   TSC2007                 -> 0x48..0x4B
//
// Compilar/gravar (placa já confirmada = ESP32-S3R8, /dev/ttyACM0):
//   FQBN: esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=cdc,PSRAM=opi,FlashMode=qio,FlashSize=16M
//   arduino-cli compile --fqbn <FQBN> firmware/detecta_i2c
//   arduino-cli upload -p /dev/ttyACM0 --fqbn <FQBN> firmware/detecta_i2c
// =====================================================================
#include <Wire.h>

// Pares (SDA, SCL) candidatos nas placas S3 touch mais comuns.
// (evita 19/20, que é o USB nativo desta placa)
struct Par { int sda, scl; };
const Par PARES[] = {
  { 8,  9}, { 9,  8},
  {17, 18}, {18, 17},
  {38, 39}, {39, 38},
  { 4,  5}, { 5,  4},
  {10, 11}, {11, 10},
  {15, 16}, {16, 15},
  { 1,  2}, { 2,  1},
  {41, 42}, {42, 41},
  {21, 47}, {47, 21},
  { 6,  7}, { 7,  6},
  {40, 41}, {45, 48},
};
const int N = sizeof(PARES)/sizeof(PARES[0]);

void varre(int sda, int scl) {
  Wire.end();
  if (!Wire.begin(sda, scl, 100000)) return;
  delay(20);
  int achou = 0;
  for (uint8_t a = 0x08; a <= 0x77; a++) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) {
      if (achou == 0) Serial.printf(">> SDA=%d SCL=%d :", sda, scl);
      const char* nome = "?";
      if (a==0x5D||a==0x14) nome="GT911";
      else if (a==0x38)     nome="FT5x06/FT6236";
      else if (a==0x15)     nome="CST816/820";
      else if (a>=0x48&&a<=0x4B) nome="TSC2007";
      Serial.printf("  0x%02X (%s)", a, nome);
      achou++;
    }
  }
  if (achou) Serial.println();
}

void setup() {
  Serial.begin(115200);
  delay(1500);
  Serial.println("\n=== Varredura I2C — identificar o touch ===");
}

void loop() {
  Serial.println("\n--- passada ---");
  for (int i = 0; i < N; i++) varre(PARES[i].sda, PARES[i].scl);
  Serial.println("--- fim (repete em 5 s). Anote SDA/SCL e o endereco achado. ---");
  delay(5000);
}
