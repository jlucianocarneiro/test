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
//
// PLACA CONFIRMADA (esptool, 01/12/2026): ESP32-S3R8
//   - ESP32-S3 (QFN56) rev v0.2, Dual Core + LP, 240 MHz
//   - PSRAM 8 MB embutida OCTAL (OPI)   -> IDE: "OPI PSRAM"
//   - Flash 16 MB, modo QIO, 3,3 V      -> IDE: "16MB (128Mb)"
//   - USB nativo Serial/JTAG (303a:1001) -> IDE: USB Mode "Hardware CDC and JTAG",
//                                           "USB CDC On Boot: Enabled"
//   - Porta: /dev/ttyACM0   ·   MAC 1c:29:04:52:3f:28
//
//   arduino-cli (FQBN):
//     esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=cdc,PSRAM=opi,FlashMode=qio,FlashSize=16M
//     compile: arduino-cli compile --fqbn <FQBN> firmware/rotolight_s3
//     upload : arduino-cli upload -p /dev/ttyACM0 --fqbn <FQBN> firmware/rotolight_s3
//
// >>> FALTA CONFIRMAR: display + touch (bloco CONFIG_TELA abaixo) <<<
// O USB não revela o driver do display (ST7796 / ILI9488 / ...) nem o touch
// (GT911 / FT5x06) nem a PINAGEM — isso é específico da placa. Informe o
// modelo/foto, OU rode o sketch de varredura I2C para achar o endereço do
// touch (GT911=0x5D/0x14, FT5x06/FT6236=0x38) e ir travando a configuração.
// =====================================================================
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include <FastLED.h>
#include "brasao_pcdf.h"       // brasao oficial da PCDF embutido (PNG 60x80)

// ---- Fita -----------------------------------------------------------
#define PINO_DADOS   14           // IO14: livre no conector de expansão (P3/P4) da ES3C40P. NÃO usar IO1 (Audio_EN)
#define ORDEM_CORES  GRB
const uint16_t N_LEDS   = 30;     // TESTE (limite do XL6019). Barra inteira = 144 com buck dedicado
const uint16_t LIMITE_mA = 1800;  // teto de corrente compatível com o XL6019
CRGB leds[N_LEDS];

// ---- CONFIG_TELA: LCDwiki ES3C40P (4,0" IPS) -------------------------
// Pinagem da Tabela 2.1 do manual ES3C40P; touch confirmado pelo detecta_i2c
// (FT6336U em 0x38 no SDA=16/SCL=15; ES8311 em 0x18 no mesmo barramento).
class LGFX : public lgfx::LGFX_Device {
  lgfx::Panel_ST7796  _panel;     // ST7796S, 320x480, SPI 4 fios
  lgfx::Bus_SPI       _bus;
  lgfx::Light_PWM     _light;
  lgfx::Touch_FT5x06  _touch;     // FT6336U (família FT5x06), endereço 0x38
public:
  LGFX(void) {
    { auto c = _bus.config();
      c.spi_host = SPI2_HOST; c.spi_mode = 0; c.freq_write = 40000000;
      c.pin_sclk = 12; c.pin_mosi = 11; c.pin_miso = 13; c.pin_dc = 46;  // TFT_SCK/MOSI/MISO/RS
      _bus.config(c); _panel.setBus(&_bus); }
    { auto c = _panel.config();
      c.pin_cs = 10; c.pin_rst = -1; c.pin_busy = -1;                    // TFT_RST = CHIP_PU (reset do ESP)
      c.panel_width = 320; c.panel_height = 480; c.offset_rotation = 0;
      c.readable = false; c.invert = true; c.rgb_order = false;
      _panel.config(c); }
    { auto c = _light.config();
      c.pin_bl = 45; c.invert = false; c.freq = 44100; c.pwm_channel = 7; // TFT_BL: nível alto acende
      _light.config(c); _panel.setLight(&_light); }
    { auto c = _touch.config();
      c.x_min = 0; c.x_max = 319; c.y_min = 0; c.y_max = 479;
      c.pin_int = 17; c.pin_sda = 16; c.pin_scl = 15; c.pin_rst = 18;    // TP_INT/SDA/SCL/RST
      c.i2c_port = 0; c.i2c_addr = 0x38; c.freq = 400000;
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
int16_t  faixaChave = -1;         // última fase da faixa animada (-1 = redesenhar)
const bool AZUL_NA_ESQUERDA = true;

// ---- Paleta PCDF — TEMA ESCURO (padrão Registro Viatura, mais estiloso) ----
// Azul-marinho profundo + dourado. Contraste AA sobre fundo escuro.
const uint16_t C_BG0  = lgfx::color565( 13, 24, 38);   // fundo (topo)
const uint16_t C_BG1  = lgfx::color565(  9, 16, 27);   // fundo (base)
const uint16_t C_H0   = lgfx::color565( 31, 66,104);   // cabeçalho (topo)
const uint16_t C_H1   = lgfx::color565( 10, 26, 46);   // cabeçalho (base) / texto sobre dourado
const uint16_t C_ACC  = lgfx::color565(201,168, 76);   // dourado
const uint16_t C_ACCL = lgfx::color565(227,198,120);   // dourado claro (brilho)
const uint16_t C_ACCD = lgfx::color565(176,140, 44);   // dourado escuro
const uint16_t C_CARD = lgfx::color565( 22, 38, 57);   // cartão
const uint16_t C_CARDT= lgfx::color565( 30, 50, 74);   // cartão ativo
const uint16_t C_BORD = lgfx::color565( 42, 64, 92);   // borda
const uint16_t C_TXT  = lgfx::color565(234,241,248);   // texto
const uint16_t C_SUB  = lgfx::color565(158,178,200);   // texto secundário (AA)
const uint16_t C_SUCC = lgfx::color565( 46,204,113);
const uint16_t C_GREY = lgfx::color565( 96,112,130);
const uint16_t C_VM   = lgfx::color565(235, 85, 70);
const uint16_t C_AZ   = lgfx::color565( 56,124,214);
const uint16_t C_BR   = lgfx::color565(236,240,241);
const uint16_t C_GCHIP= lgfx::color565(120,134,150);

// preenche um retângulo com gradiente vertical (c1 no topo → c2 na base)
void vgrad(int x, int y, int w, int h, uint16_t c1, uint16_t c2) {
  int r1=(c1>>11)&0x1F, g1=(c1>>5)&0x3F, b1=c1&0x1F;
  int r2=(c2>>11)&0x1F, g2=(c2>>5)&0x3F, b2=c2&0x1F;
  for (int i=0;i<h;i++){
    float t = h>1 ? (float)i/(h-1) : 0;
    int r=r1+(int)((r2-r1)*t+0.5f), g=g1+(int)((g2-g1)*t+0.5f), b=b1+(int)((b2-b1)*t+0.5f);
    tela.drawFastHLine(x, y+i, w, (uint16_t)((r<<11)|(g<<5)|b));
  }
}

// ---- Botões na tela [x, y, w, h] (áreas de toque; layout aprovado) ---
struct Botao { int x, y, w, h; const char* txt; };
Botao bPower   = { 40, 404, 240, 48, "" };
Botao bModo[3] = { {12,138,296,80,""}, {12,226,296,80,""}, {12,314,296,80,""} };
bool dentro(const Botao& b, int x, int y);  // protótipo explícito: evita que o Arduino o gere antes da struct
const char* mTit[3] = { "VERMELHO", "AZUL | VERMELHO", "BRANCO" };
const char* mSub[3] = { "pisca - flash triplo", "metades alternando", "aceso fixo" };

// Silhueta de viatura (marca-d'água) com a barra Rotolight acesa no teto.
// ox = esquerda do carro, oy = linha do chão. Cores bem sutis sobre o cabeçalho.
void viatura(int ox, int oy) {
  const uint16_t CAR = lgfx::color565( 24, 44, 68);   // carroceria (sutil)
  const uint16_t WIN = lgfx::color565( 16, 32, 52);   // vidros (mais escuro)
  const uint16_t RIM = lgfx::color565( 40, 62, 90);   // aro
  // rodas
  tela.fillCircle(ox+20, oy, 7, C_BG1); tela.drawCircle(ox+20, oy, 7, RIM);
  tela.fillCircle(ox+92, oy, 7, C_BG1); tela.drawCircle(ox+92, oy, 7, RIM);
  // carroceria (parte baixa)
  tela.fillRoundRect(ox+2, oy-17, 108, 14, 5, CAR);
  // cabine (trapézio)
  tela.fillTriangle(ox+28,oy-17, ox+40,oy-31, ox+86,oy-17, CAR);
  tela.fillTriangle(ox+40,oy-31, ox+74,oy-31, ox+86,oy-17, CAR);
  // vidros
  tela.fillTriangle(ox+34,oy-18, ox+43,oy-29, ox+55,oy-18, WIN);
  tela.fillTriangle(ox+59,oy-18, ox+71,oy-29, ox+80,oy-18, WIN);
  // barra Rotolight no teto (acesa: azul | vermelho)
  tela.fillRoundRect(ox+47, oy-35, 11, 4, 1, C_AZ);
  tela.fillRoundRect(ox+58, oy-35, 11, 4, 1, C_VM);
}

void desenhaUI() {
  // FUNDO (gradiente escuro)
  vgrad(0, 0, 320, 480, C_BG0, C_BG1);
  // CABEÇALHO (gradiente azul-marinho + filete dourado)
  vgrad(0, 0, 320, 66, C_H0, C_H1);
  viatura(192, 56);                       // marca-d'água no cabeçalho (direita)
  tela.drawFastHLine(0, 66, 320, C_ACC);
  tela.drawFastHLine(0, 67, 320, C_ACCD);
  // brasão oficial da PCDF, sobre um chip branco (padrão dos apps)
  tela.fillRoundRect(14, 9, 40, 48, 6, 0xFFFF);
  tela.drawPng(brasao_pcdf_png, brasao_pcdf_png_len, 17, 11, 0, 0, 0, 0, 0.55f, 0.55f);
  tela.setTextColor(0xFFFF); tela.setTextDatum(middle_left);
  tela.setTextSize(2); tela.drawString("ROTOLIGHT", 62, 24);
  tela.setTextSize(1); tela.setTextColor(C_ACCL);
  tela.drawString("Controle da barra de sinalizacao", 62, 48);
  // BARRA DE STATUS
  tela.fillRoundRect(12, 82, 296, 48, 10, C_CARD);
  tela.drawRoundRect(12, 82, 296, 48, 10, C_BORD);
  tela.fillRoundRect(12, 82, 8, 48, 4, ligado ? C_SUCC : C_GREY);
  tela.setTextDatum(middle_left); tela.setTextSize(2);
  tela.setTextColor(ligado ? C_TXT : C_SUB);
  tela.drawString(ligado ? "LIGADA" : "DESLIGADA", 34, 98);
  tela.setTextSize(1); tela.setTextColor(C_SUB);
  if (ligado) tela.drawString((String("Modo: ") + mTit[modo]).c_str(), 34, 117);
  else        tela.drawString("Toque num modo para ligar", 34, 117);
  // CARTÕES DE MODO
  for (int i = 0; i < 3; i++) {
    const Botao& b = bModo[i]; bool at = ligado && modo == (Modo)i;
    tela.fillRoundRect(b.x, b.y, b.w, b.h, 14, at ? C_CARDT : C_CARD);
    if (at) {                              // brilho dourado no ativo
      tela.drawRoundRect(b.x-1, b.y-1, b.w+2, b.h+2, 15, C_ACCD);
      tela.drawRoundRect(b.x,   b.y,   b.w,   b.h,   14, C_ACC);
      tela.drawRoundRect(b.x+1, b.y+1, b.w-2, b.h-2, 13, C_ACC);
    } else {
      tela.drawRoundRect(b.x, b.y, b.w, b.h, 14, C_BORD);
    }
    int cx = b.x + 34, cy = b.y + 40;
    tela.fillCircle(cx, cy, 21, at ? C_CARDT : C_CARD);   // halo do chip
    if (i == 1) { tela.fillArc(cx, cy, 0, 18, 90, 270, C_AZ); tela.fillArc(cx, cy, 0, 18, 270, 450, C_VM); }
    else        tela.fillCircle(cx, cy, 18, i == 0 ? C_VM : C_BR);
    tela.drawCircle(cx, cy, 18, C_GCHIP);
    tela.setTextDatum(middle_left); tela.setTextColor(C_TXT); tela.setTextSize(2);
    tela.drawString(mTit[i], b.x + 66, b.y + 30);
    tela.setTextSize(1); tela.setTextColor(C_SUB);
    tela.drawString(mSub[i], b.x + 66, b.y + 54);
    if (at) { tela.fillCircle(b.x + b.w - 26, cy, 11, C_ACC);
              tela.setTextColor(C_H1); tela.setTextDatum(middle_center); tela.setTextSize(1);
              tela.drawString("OK", b.x + b.w - 26, cy); }
  }
  // BOTÃO DE AÇÃO (pílula dourada)
  tela.fillRoundRect(bPower.x, bPower.y, bPower.w, bPower.h, 24, C_ACC);
  tela.drawRoundRect(bPower.x,   bPower.y,   bPower.w,   bPower.h,   24, C_ACCL);
  tela.drawRoundRect(bPower.x+1, bPower.y+1, bPower.w-2, bPower.h-2, 23, C_ACCD);
  tela.setTextColor(C_H1); tela.setTextDatum(middle_center); tela.setTextSize(2);
  tela.drawString(ligado ? "DESLIGAR BARRA" : "LIGAR BARRA", bPower.x + bPower.w/2, bPower.y + bPower.h/2);
  // RODAPÉ
  tela.setTextSize(1); tela.setTextColor(C_GREY); tela.setTextDatum(middle_center);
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
    if (mudou) { desenhaUI(); faixaChave = -1; }   // UI redesenhada: a faixa volta a ser pintada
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
// Fase do padrão no instante t (ms desde a seleção do modo):
//   bit0 = metade ESQUERDA acesa, bit1 = metade DIREITA acesa.
// Fonte única para a fita E para a faixa animada da tela (ficam em sincronia).
uint8_t fasePadrao(Modo m, uint32_t t) {
  switch (m) {
    case VERMELHO: return flashTriplo(t % 600) ? 3 : 0;
    case METADE: {
      uint32_t c = t % 1000; bool primeira = c < 500; bool on = flashTriplo(c % 500);
      return on ? (primeira ? 1 : 2) : 0;
    }
    case BRANCO: return 3;
  }
  return 0;
}

void desenhaFita(uint8_t fase) {
  if (!ligado) { pintaTudo(CRGB::Black); FastLED.show(); return; }
  FastLED.setBrightness(255);
  CRGB e, d;                                   // cor de cada metade quando acesa
  switch (modo) {
    case VERMELHO: e = d = CRGB(255,0,0); break;
    case METADE:   e = AZUL_NA_ESQUERDA ? CRGB(0,0,255) : CRGB(255,0,0);
                   d = AZUL_NA_ESQUERDA ? CRGB(255,0,0) : CRGB(0,0,255); break;
    default:       e = d = CRGB(255,255,255); break;
  }
  pintaMetades((fase & 1) ? e : CRGB::Black, (fase & 2) ? d : CRGB::Black);
  FastLED.show();
}

// ---- Faixa animada: filete fino logo abaixo do cartão ativo -----------
// Fica no vão de 8 px entre os cartões e repete a fase da fita.
const int FX_H = 4, FX_MARG = 18;              // altura e recuo lateral (px)
const uint16_t C_TRILHO = lgfx::color565(32, 50, 74);   // fase apagada (trilho)

void desenhaFaixa(uint8_t fase) {
  if (!ligado) return;                         // UI desligada: desenhaUI já limpou
  int16_t chave = modo * 4 + fase;
  if (chave == faixaChave) return;             // só redesenha quando a fase muda
  faixaChave = chave;
  const Botao& b = bModo[modo];
  int x = b.x + FX_MARG, y = b.y + b.h + 2, w = b.w - 2 * FX_MARG, meio = w / 2;
  uint16_t ce, cd;
  switch (modo) {
    case VERMELHO: ce = cd = C_VM; break;
    case METADE:   ce = AZUL_NA_ESQUERDA ? C_AZ : C_VM; cd = AZUL_NA_ESQUERDA ? C_VM : C_AZ; break;
    default:       ce = cd = C_BR; break;
  }
  tela.fillRoundRect(x,        y, meio,     FX_H, 2, (fase & 1) ? ce : C_TRILHO);
  tela.fillRoundRect(x + meio, y, w - meio, FX_H, 2, (fase & 2) ? cd : C_TRILHO);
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
  uint8_t fase = fasePadrao(modo, millis() - t0);
  desenhaFita(fase);
  desenhaFaixa(fase);
}
