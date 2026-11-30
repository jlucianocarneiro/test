// =====================================================================
// Rotolight LED v0.8 — controladora de TESTE no ESP32-S3 com tela touch 4,0"
//
// Interface na tela (capacitiva): um botão LIGA/DESLIGA e três botões de
// modo. Toca no modo → seleciona e liga; toca em LIGA/DESLIGA → apaga/acende.
//   VM     → pisca VERMELHO (flash triplo)
//   AZ|VM  → pisca metade AZUL / metade VERMELHO (as metades alternam)
//   BR     → acende BRANCO fixo
// A fita é a SEZO WS2812B (5 V, 144 LED/m). No teste, alimentada pelo
// buck-boost XL6019 → só ~30 LEDs no brilho cheio (ver doc 09).
//
// Bibliotecas (Arduino IDE → Gerenciar bibliotecas):
//   - LovyanGFX  (tela + touch capacitivo, configurável)
//   - FastLED    (fita WS2812B)
// Placa: "ESP32S3 Dev Module". PSRAM conforme o módulo.
//
// >>> CONFIRMAR PARA A SUA PLACA <<<  (bloco CONFIG_TELA abaixo)
// Módulos 4,0" 320×480 capacitivos variam o driver (ST7796 / ILI9488) e o
// touch (GT911 / FT5x06) e a PINAGEM. Os valores abaixo são o palpite mais
// comum (ST7796 SPI + GT911 I2C). Ajuste driver e pinos ao seu módulo, ou
// me passe o modelo/link que eu travo a configuração.
// =====================================================================
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include <FastLED.h>

// ---- Fita -----------------------------------------------------------
#define PINO_DADOS   1            // GPIO livre p/ o DIN da fita — AJUSTAR ao pino exposto da sua placa
#define ORDEM_CORES  GRB
const uint16_t N_LEDS   = 30;     // TESTE (limite do XL6019). Barra inteira = 144 com buck dedicado
const uint16_t LIMITE_mA = 1800;  // teto de corrente compatível com o XL6019
CRGB leds[N_LEDS];

// ---- CONFIG_TELA: display + touch (AJUSTAR AO MÓDULO) ----------------
class LGFX : public lgfx::LGFX_Device {
  lgfx::Panel_ST7796  _panel;     // troque p/ Panel_ILI9488 se for o caso
  lgfx::Bus_SPI       _bus;
  lgfx::Light_PWM     _light;
  lgfx::Touch_GT911   _touch;     // troque p/ Touch_FT5x06 se for o caso
public:
  LGFX(void) {
    { auto c = _bus.config();
      c.spi_host = SPI2_HOST; c.spi_mode = 0; c.freq_write = 40000000;
      c.pin_sclk = 12; c.pin_mosi = 11; c.pin_miso = 13; c.pin_dc = 3;  // AJUSTAR
      _bus.config(c); _panel.setBus(&_bus); }
    { auto c = _panel.config();
      c.pin_cs = 10; c.pin_rst = 5; c.pin_busy = -1;                     // AJUSTAR
      c.panel_width = 320; c.panel_height = 480; c.offset_rotation = 0;
      c.readable = false; c.invert = true; c.rgb_order = false;
      _panel.config(c); }
    { auto c = _light.config();
      c.pin_bl = 45; c.freq = 44100; c.pwm_channel = 7;                  // AJUSTAR (backlight)
      _light.config(c); _panel.setLight(&_light); }
    { auto c = _touch.config();
      c.x_min = 0; c.x_max = 319; c.y_min = 0; c.y_max = 479;
      c.pin_int = 7; c.pin_sda = 8; c.pin_scl = 9; c.pin_rst = 6;        // AJUSTAR (I2C do touch)
      c.i2c_port = 0; c.i2c_addr = 0x5D; c.freq = 400000;
      _touch.config(c); _panel.setTouch(&_touch); }
    setPanel(&_panel);
  }
};
LGFX tela;
const int LARG = 320, ALT = 480;  // tela em pé (rotation 0)

// ---- Estado ---------------------------------------------------------
enum Modo : uint8_t { VERMELHO = 0, METADE = 1, BRANCO = 2 };
bool     ligado = false;          // começa apagado
Modo     modo   = VERMELHO;       // modo selecionado
uint32_t t0     = 0;
const bool AZUL_NA_ESQUERDA = true;

// ---- Botões na tela [x, y, w, h] ------------------------------------
struct Botao { int x, y, w, h; const char* txt; };
Botao bPower = {  16,  16, 288,  84, "" };
Botao bModo[3] = {
  {  16, 116, 288, 108, "VM  (pisca vermelho)" },
  {  16, 232, 288, 108, "AZ | VM  (metades)" },
  {  16, 348, 288, 108, "BR  (branco fixo)" },
};
uint16_t corModo[3] = { 0xF800 /*vermelho*/, 0x001F /*azul*/, 0xFFFF /*branco*/ };

void caixaBotao(const Botao& b, uint16_t cor, uint16_t corTxt, bool realce, const char* txt) {
  tela.fillRoundRect(b.x, b.y, b.w, b.h, 14, cor);
  tela.drawRoundRect(b.x, b.y, b.w, b.h, 14, realce ? 0xFFE0 : 0x8410); // borda amarela se ativo
  if (realce) tela.drawRoundRect(b.x+1, b.y+1, b.w-2, b.h-2, 13, 0xFFE0);
  tela.setTextColor(corTxt);
  tela.setTextDatum(middle_center);
  tela.setTextSize(2);
  tela.drawString(txt, b.x + b.w/2, b.y + b.h/2);
}

void desenhaUI() {
  tela.fillScreen(0x0000);
  // título
  tela.setTextColor(0xC618); tela.setTextDatum(top_center); tela.setTextSize(2);
  tela.drawString("ROTOLIGHT", LARG/2, 2);
  // botão liga/desliga
  caixaBotao(bPower, ligado ? 0x0560 : 0x3186, 0xFFFF, false,
             ligado ? "LIGADO  (toque p/ apagar)" : "DESLIGADO (toque p/ ligar)");
  // botões de modo
  for (int i = 0; i < 3; i++) {
    bool ativo = ligado && (modo == (Modo)i);
    uint16_t cor = ativo ? corModo[i] : 0x2104;              // apaga/escurece se inativo
    uint16_t txt = (ativo && i == BRANCO) ? 0x0000 : 0xFFFF; // texto preto no branco aceso
    caixaBotao(bModo[i], cor, txt, ativo, bModo[i].txt);
  }
}

bool dentro(const Botao& b, int x, int y) {
  return x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h;
}

// ---- Touch (com filtro: só na transição solto→tocado) ---------------
bool tocadoAnt = false;
void trataToque() {
  int32_t x, y;
  bool tocando = tela.getTouch(&x, &y);
  if (tocando && !tocadoAnt) {                 // borda de toque
    bool mudou = false;
    if (dentro(bPower, x, y)) { ligado = !ligado; mudou = true; }
    else for (int i = 0; i < 3; i++)
      if (dentro(bModo[i], x, y)) { modo = (Modo)i; ligado = true; t0 = millis(); mudou = true; }
    if (mudou) desenhaUI();
  }
  tocadoAnt = tocando;
}

// ---- Padrões da fita (iguais aos do firmware do Nano/DevKit) ---------
bool flashTriplo(uint32_t t) { return (t < 300) && ((t % 100) < 50); }
void pintaTudo(CRGB c) { fill_solid(leds, N_LEDS, c); }
void pintaMetades(CRGB e, CRGB d) {
  uint16_t meio = N_LEDS / 2;
  fill_solid(leds, meio, e); fill_solid(leds + meio, N_LEDS - meio, d);
}
void desenhaFita(uint32_t agora) {
  if (!ligado) { pintaTudo(CRGB::Black); FastLED.show(); return; }
  uint32_t t = agora - t0;
  FastLED.setBrightness(255);
  switch (modo) {
    case VERMELHO:
      pintaTudo(flashTriplo(t % 600) ? CRGB(255,0,0) : CRGB::Black);
      break;
    case METADE: {
      uint32_t c = t % 1000; bool primeira = c < 500; bool on = flashTriplo(c % 500);
      CRGB az = CRGB(0,0,255), vm = CRGB(255,0,0), ap = CRGB::Black;
      CRGB c1 = AZUL_NA_ESQUERDA ? az : vm, c2 = AZUL_NA_ESQUERDA ? vm : az;
      pintaMetades(primeira ? (on?c1:ap) : ap, primeira ? ap : (on?c2:ap));
      break;
    }
    case BRANCO:
      pintaTudo(CRGB(255,255,255));
      break;
  }
  FastLED.show();
}

// ---- Principal ------------------------------------------------------
void setup() {
  FastLED.addLeds<WS2812B, PINO_DADOS, ORDEM_CORES>(leds, N_LEDS);
  FastLED.setMaxPowerInVoltsAndMilliamps(5, LIMITE_mA);
  pintaTudo(CRGB::Black); FastLED.show();
  tela.init(); tela.setRotation(0); tela.setBrightness(200);
  desenhaUI();
}

void loop() {
  trataToque();
  desenhaFita(millis());
}
