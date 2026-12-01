// =====================================================================
// grava_voz — teste do microfone da ES3C40P e coleta de amostras de voz
//
// Liga o codec ES8311 (I2C 0x18, SDA16/SCL15) no modo ADC do microfone e lê
// o áudio por I2S a 16 kHz, 16 bits, mono. Comandos pela serial USB:
//   'S'  -> começa a transmitir PCM bruto (int16 little-endian, 16 kHz)
//   'X'  -> para a transmissão
//   'L'  -> imprime 10 leituras de nível (RMS/pico) em texto, p/ diagnóstico
// A coleta no PC é feita por um script Python (pyserial, com DTR ligado).
//
// Pinos (Tabela 2.1 do manual ES3C40P):
//   I2S_MCK=IO4  I2S_SCK=IO5  I2S_LRC=IO7  dados do mic = IO6 ("I2S_DO" no manual,
//   nomeado pelo lado do codec; IO8 é ESP -> codec, p/ o alto-falante)
// FQBN: esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=cdc,PSRAM=opi,FlashMode=qio,FlashSize=16M
// =====================================================================
#include <Wire.h>
#include "ESP_I2S.h"

#define PIN_SDA   16
#define PIN_SCL   15
#define I2S_MCK    4
#define I2S_BCK    5
#define I2S_WS     7
#define I2S_DIN    6     // saída de dados do ES8311 (o manual chama de I2S_DO, visto do codec)
#define ES8311    0x18
#define TAXA   16000

I2SClass i2s;

bool esW(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(ES8311); Wire.write(reg); Wire.write(val);
  return Wire.endTransmission() == 0;
}
int esR(uint8_t reg) {
  Wire.beginTransmission(ES8311); Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return -1;
  if (Wire.requestFrom(ES8311, 1) != 1) return -1;
  return Wire.read();
}

// Sequência baseada no driver es8311 da Espressif (esp_codec_dev), modo
// escravo, MCLK = 256 x fs = 4,096 MHz, I2S 16 bits, microfone analógico.
bool iniciaES8311() {
  bool ok = true;
  ok &= esW(0x00, 0x1F); delay(20);          // reset
  ok &= esW(0x00, 0x00);
  ok &= esW(0x00, 0x80);                     // liga, modo escravo
  ok &= esW(0x01, 0x3F);                     // clocks ligados, MCLK do pino
  // coeficientes p/ 4,096 MHz / 16 kHz
  ok &= esW(0x02, 0x00);                     // pre_div=1, mult x1
  ok &= esW(0x05, 0x00);                     // adc_div=1, dac_div=1
  ok &= esW(0x03, 0x10);                     // fs single speed, adc_osr=0x10
  ok &= esW(0x04, 0x10);                     // dac_osr=0x10
  ok &= esW(0x07, 0x00); ok &= esW(0x08, 0xFF);   // LRCK div = 256
  ok &= esW(0x06, 0x03);                     // BCLK div (ignorado em escravo)
  // formato serial: I2S padrão, 16 bits (entrada DAC e saída ADC)
  ok &= esW(0x09, 0x0C); ok &= esW(0x0A, 0x0C);
  // analógico + ADC
  ok &= esW(0x0B, 0x00); ok &= esW(0x0C, 0x00);
  ok &= esW(0x10, 0x1F); ok &= esW(0x11, 0x7F);
  ok &= esW(0x0D, 0x01);                     // liga o analógico
  ok &= esW(0x0E, 0x02);                     // liga PGA e modulador do ADC
  ok &= esW(0x12, 0x00); ok &= esW(0x13, 0x10);
  ok &= esW(0x1C, 0x6A);                     // ADC: bypass EQ, corta DC
  ok &= esW(0x37, 0x08);
  ok &= esW(0x14, 0x1A);                     // mic analógico, PGA ligado
  ok &= esW(0x16, 0x04);                     // ganho digital do mic (+24 dB)
  ok &= esW(0x17, 0xE7);                     // volume do ADC: +20 dB (0xBF = 0 dB, passos de 0,5 dB)
  return ok;
}

bool transmitindo = false;
int16_t buf[512];

void nivel() {
  for (int n = 0; n < 10; n++) {
    size_t lidos = i2s.readBytes((char*)buf, sizeof(buf)) / 2;
    double sL = 0, sR = 0; int pL = 0, pR = 0;
    for (size_t i = 0; i + 1 < lidos; i += 2) {
      sL += (double)buf[i] * buf[i];     pL = max(pL, abs((int)buf[i]));
      sR += (double)buf[i+1] * buf[i+1]; pR = max(pR, abs((int)buf[i+1])); }
    size_t m = lidos / 2;
    Serial.printf("nivel: L rms=%.0f pico=%d | R rms=%.0f pico=%d\n", m ? sqrt(sL/m) : 0.0, pL, m ? sqrt(sR/m) : 0.0, pR);
    delay(150);
  }
}

void setup() {
  Serial.begin(921600);
  delay(1500);
  Wire.begin(PIN_SDA, PIN_SCL, 100000);
  int id1 = esR(0xFD), id2 = esR(0xFE);
  i2s.setPins(I2S_BCK, I2S_WS, -1, I2S_DIN, I2S_MCK);
  bool i2sOk = i2s.begin(I2S_MODE_STD, TAXA, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO);
  delay(10);                                 // MCLK já rodando antes de configurar o codec
  bool esOk = iniciaES8311();
  Serial.printf("\nES8311 id=%02X%02X  config=%s  I2S=%s\n", id1, id2, esOk ? "OK" : "FALHOU", i2sOk ? "OK" : "FALHOU");
  Serial.println("Comandos: S=transmitir PCM, X=parar, L=nivel");
}

void loop() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == 'S') transmitindo = true;
    else if (c == 'X') transmitindo = false;
    else if (c == 'L' && !transmitindo) nivel();
    else if (c == 'I' && !transmitindo) {
      Serial.printf("ES8311 id=%02X%02X\n", esR(0xFD), esR(0xFE));
      const uint8_t regs[] = {0x00,0x01,0x02,0x03,0x04,0x05,0x06,0x07,0x08,0x09,0x0A,0x0B,0x0C,0x0D,0x0E,0x10,0x11,0x12,0x13,0x14,0x15,0x16,0x17,0x1C,0x37,0x44,0x45};
      for (uint8_t r : regs) Serial.printf("R%02X=%02X ", r, esR(r));
      Serial.println();
    }
    else if (c == 'R' && !transmitindo) {
      i2s.readBytes((char*)buf, sizeof(buf));
      for (int i = 0; i < 32; i += 2) Serial.printf("[%d,%d] ", buf[i], buf[i+1]);
      Serial.println();
    }
    else if (c == 'G' && !transmitindo) { iniciaES8311(); Serial.println("reinit"); }
  }
  size_t n = i2s.readBytes((char*)buf, sizeof(buf));
  if (transmitindo && n) Serial.write((uint8_t*)buf, n);
}
