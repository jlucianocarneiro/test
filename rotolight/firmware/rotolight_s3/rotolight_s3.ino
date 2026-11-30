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
#include "brasao_pcdf.h"       // brasao oficial da PCDF embutido (PNG 60x80)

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

// ---- Paleta PCDF (padrão dos apps: azul-marinho + dourado) -----------
// Validada pela banca (CEO Design + Visualis): contraste AA, cartões, etc.
const uint16_t C_PRIM = lgfx::color565( 27, 58, 92);   // azul-marinho
const uint16_t C_ACC  = lgfx::color565(201,168, 76);   // dourado
const uint16_t C_ACCD = lgfx::color565(184,148, 47);
const uint16_t C_BG   = lgfx::color565(240,242,245);
const uint16_t C_CARD = 0xFFFF;
const uint16_t C_TINT = lgfx::color565(255,253,244);   // cartão ativo
const uint16_t C_SUB  = lgfx::color565( 82, 96,106);   // texto secundário (AA)
const uint16_t C_SUCC = lgfx::color565( 39,174, 96);
const uint16_t C_BORD = lgfx::color565(223,230,233);
const uint16_t C_GREY = lgfx::color565(150,160,170);
const uint16_t C_OFFT = lgfx::color565( 70, 80, 88);
const uint16_t C_VM   = lgfx::color565(231, 76, 60);
const uint16_t C_AZ   = lgfx::color565( 41, 98,180);
const uint16_t C_BR   = lgfx::color565(236,240,241);
const uint16_t C_GCHIP= lgfx::color565(170,175,180);

// ---- Botões na tela [x, y, w, h] (áreas de toque; layout aprovado) ---
struct Botao { int x, y, w, h; const char* txt; };
Botao bPower   = { 40, 404, 240, 48, "" };
Botao bModo[3] = { {12,138,296,80,""}, {12,226,296,80,""}, {12,314,296,80,""} };
const char* mTit[3] = { "VERMELHO", "AZUL | VERMELHO", "BRANCO" };
const char* mSub[3] = { "pisca - flash triplo", "metades alternando", "aceso fixo" };

void desenhaUI() {
  tela.fillScreen(C_BG);
  // CABEÇALHO
  tela.fillRect(0, 0, 320, 66, C_PRIM);
  // brasão oficial da PCDF, sobre um chip branco (padrão dos apps)
  tela.fillRoundRect(14, 9, 40, 48, 6, 0xFFFF);
  // PNG 60x80 escalado ~0,55 → ~33x44, centralizado no chip
  tela.drawPng(brasao_pcdf_png, brasao_pcdf_png_len, 17, 11, 0, 0, 0, 0, 0.55f, 0.55f);
  tela.setTextColor(0xFFFF); tela.setTextDatum(middle_left);
  tela.setTextSize(2); tela.drawString("ROTOLIGHT", 62, 24);
  tela.setTextSize(1); tela.setTextColor(lgfx::color565(205,214,228));
  tela.drawString("Controle da barra de sinalizacao", 62, 48);
  // BARRA DE STATUS
  tela.fillRoundRect(12, 78, 296, 48, 8, C_CARD);
  tela.drawRoundRect(12, 78, 296, 48, 8, C_BORD);
  tela.fillRoundRect(12, 78, 8, 48, 4, ligado ? C_SUCC : C_GREY);
  tela.setTextDatum(middle_left); tela.setTextSize(2);
  tela.setTextColor(ligado ? C_PRIM : C_OFFT);
  tela.drawString(ligado ? "LIGADA" : "DESLIGADA", 34, 94);
  tela.setTextSize(1); tela.setTextColor(C_SUB);
  if (ligado) tela.drawString((String("Modo: ") + mTit[modo]).c_str(), 34, 113);
  else        tela.drawString("Toque num modo para ligar", 34, 113);
  // CARTÕES DE MODO
  for (int i = 0; i < 3; i++) {
    const Botao& b = bModo[i]; bool at = ligado && modo == (Modo)i;
    tela.fillRoundRect(b.x, b.y, b.w, b.h, 12, at ? C_TINT : C_CARD);
    tela.drawRoundRect(b.x, b.y, b.w, b.h, 12, at ? C_ACC : C_BORD);
    if (at) tela.drawRoundRect(b.x+1, b.y+1, b.w-2, b.h-2, 11, C_ACC);
    int cx = b.x + 32, cy = b.y + 40;
    if (i == 1) { tela.fillArc(cx, cy, 0, 18, 90, 270, C_AZ); tela.fillArc(cx, cy, 0, 18, 270, 450, C_VM); }
    else        tela.fillCircle(cx, cy, 18, i == 0 ? C_VM : C_BR);
    tela.drawCircle(cx, cy, 18, C_GCHIP);
    tela.setTextDatum(middle_left); tela.setTextColor(C_PRIM); tela.setTextSize(2);
    tela.drawString(mTit[i], b.x + 64, b.y + 30);
    tela.setTextSize(1); tela.setTextColor(C_SUB);
    tela.drawString(mSub[i], b.x + 64, b.y + 54);
    if (at) { tela.fillCircle(b.x + b.w - 24, cy, 11, C_ACC);
              tela.setTextColor(C_PRIM); tela.setTextDatum(middle_center); tela.setTextSize(1);
              tela.drawString("OK", b.x + b.w - 24, cy); }
  }
  // BOTÃO DE AÇÃO (dourado)
  tela.fillRoundRect(bPower.x, bPower.y, bPower.w, bPower.h, 24, C_ACC);
  tela.drawRoundRect(bPower.x, bPower.y, bPower.w, bPower.h, 24, C_ACCD);
  tela.setTextColor(C_PRIM); tela.setTextDatum(middle_center); tela.setTextSize(2);
  tela.drawString(ligado ? "DESLIGAR BARRA" : "LIGAR BARRA", bPower.x + bPower.w/2, bPower.y + bPower.h/2);
  // RODAPÉ
  tela.setTextSize(1); tela.setTextColor(C_SUB);
  tela.drawString("Ferramenta interna - PCDF - 8a DP", 160, 468);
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
