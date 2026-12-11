// =====================================================================
// Rotolight LED v0.8 — controladora de TESTE no ESP32-S3 com tela touch 4,0"
//
// Interface na tela (capacitiva): botão LIGAR/DESLIGAR BARRA e 11 modos em
// cartões, 4 por página (3 páginas). Toque no cartão → seleciona e liga.
// Rolagem: deslizar sobre os cartões (cima/esquerda = próxima) ou tocar em
// "<" / ">" na barra de status. Uma faixa fina sob o cartão ativo repete a
// fita LED a LED (mesmo leds[], sempre em sincronia).
//   p.1  VERMELHO (flash triplo) · AZUL|VERMELHO (metades) · BRANCO fixo ·
//        VARREDURA (ponto vermelho vai e volta com rastro)
//   p.2  GIROFLEX · BLOCOS AZ/VM (xadrez) · ESTROBO (branco duplo) · SETA (âmbar)
//   p.3  CRUZADO (centro→pontas) · VARREDURA DUPLA (AZ×VM) · RESPIRACAO (azul)
// Voz (ESP-SR, offline, inglês): "Hi ESP" acende a luz de escuta azul (barra
// inferior da tela + LED RGB IO42); "Turn lights on" liga em AZUL|VERMELHO,
// "Turn lights off" desliga. Upload exige srmodels.bin (firmware/voz_esp_sr).
// A fita é a BTF-Lighting WS2812B (5 V, 144 LED/m, 1 m, IP65 - comprada). No teste, alimentada pelo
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
//     esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=cdc,PSRAM=opi,FlashMode=qio,FlashSize=16M,PartitionScheme=esp_sr_16
//     (esp_sr_16 = app 3 MB + modelos de voz do ESP-SR; gravados junto no upload)
//     compile: arduino-cli compile --fqbn <FQBN> firmware/rotolight_s3
//     upload : arduino-cli upload -p /dev/ttyACM0 --fqbn <FQBN> firmware/rotolight_s3
//
// MÓDULO CONFIRMADO: LCDwiki ES3C40P (4,0" IPS, ST7796S 320x480 SPI,
// touch FT6336U @0x38, codec ES8311 @0x18). Pinos da Tabela 2.1 do manual;
// I2C confirmado com firmware/detecta_i2c. Livres no conector P3/P4:
// IO2, IO3, IO14, IO21 (fita em IO14). Testado na bancada em 01/12/2026.
// =====================================================================
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include <FastLED.h>
#include "brasao_pcdf.h"       // brasao oficial da PCDF embutido (PNG 60x80)

// ---- Comando de voz (ESP-SR da Espressif, offline, em inglês) ----------
// "Hi ESP" (palavra de ativação) -> "Turn on Rotolight" liga em AZUL|VERMELHO;
// "Turn off Rotolight" desliga. Requer a partição esp_sr_16 (ver FQBN abaixo).
#define COM_VOZ 1
#if COM_VOZ
  #include <Wire.h>
  #include "ESP_I2S.h"
  #include "ESP_SR.h"
#endif

// ---- Fita -----------------------------------------------------------
#define PINO_DADOS   14           // IO14 = pino do CONECTOR superior (IO2/IO3/IO14/IO21), fio AMARELO.
                                  // Esse conector NAO tem GND: puxar um GND a parte do conector I2C
                                  // (2o pino) para o trilho (-) comum com fonte e fita. ATENCAO: nesse
                                  // conector o fio PRETO e o IO3, NAO e terra.
                                  // (Alternativa p/ build final: conector UART com RXD=IO44 + GND + 5V.)
                                  // GND vem do mesmo conector (massa comum). (Alt.: IO14 no header P3/P4.)
#define ORDEM_CORES  GRB
const uint16_t N_LEDS   = 144;    // barra inteira de 1 m (144 LEDs/m). Fonte: rail +5V da ATX via Wago
const uint16_t LIMITE_mA = 9000;  // teto no rail +5V da ATX. Medido na bancada: 72 LEDs = 2,52 A (modo n/i).
                                  // Medido: BRANCO, 144 LEDs, ATX via Wago, fita ao ar livre: ~4,2 A caindo
                                  // p/ 3,99 A ao aquecer; fita a 38 °C, 42 °C na ponta (mais quente). Tempo ligado n/i.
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
enum Modo : uint8_t {
  VERMELHO = 0, METADE, BRANCO, VARREDURA,          // página 1
  GIROFLEX, BLOCOS, ESTROBO, SETA,                  // página 2
  CRUZADO, VARREDURA_DUPLA, RESPIRACAO,             // página 3
  N_MODOS
};
const int POR_PAG = 4;
const int N_PAG   = (N_MODOS + POR_PAG - 1) / POR_PAG;
bool     ligado = false;          // começa apagado
Modo     modo   = METADE;         // modo selecionado (padrão: AZUL|VERMELHO, também usado pelo comando de voz)
int      pagina = 0;              // página de cartões visível
uint32_t t0     = 0;
int32_t  faixaChave = -1;         // assinatura da última faixa desenhada (-1 = redesenhar)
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

// ---- Botões na tela [x, y, w, h] (áreas de toque) --------------------
struct Botao { int x, y, w, h; const char* txt; };
Botao bPower   = { 40, 404, 240, 48, "" };
// 4 vagas de cartão por página: 58 px de altura, passo 66 (vão de 8 px p/ a faixa)
Botao bSlot[POR_PAG] = { {12,138,296,58,""}, {12,204,296,58,""}, {12,270,296,58,""}, {12,336,296,58,""} };
Botao bPagAnt  = { 200, 82, 54, 48, "" };   // "<" na barra de status
Botao bPagProx = { 254, 82, 54, 48, "" };   // ">" na barra de status
const int AREA_Y0 = 138, AREA_Y1 = 398;     // região onde o deslize troca de página
bool dentro(const Botao& b, int x, int y);  // protótipo explícito: evita que o Arduino o gere antes da struct
const char* mTit[N_MODOS] = {
  "VERMELHO", "AZUL | VERMELHO", "BRANCO", "VARREDURA",
  "GIROFLEX", "BLOCOS AZ/VM", "ESTROBO", "SETA",
  "CRUZADO", "VARREDURA DUPLA", "RESPIRACAO" };
const char* mSub[N_MODOS] = {
  "pisca - flash triplo", "metades alternando", "aceso fixo", "ponto vermelho vai e volta",
  "facho vermelho girando", "xadrez azul/vermelho alternando", "flash branco duplo", "ambar correndo p/ a direita",
  "do centro para as pontas", "azul e vermelho se cruzando", "azul acende e apaga suave" };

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

// Ícone de cada modo dentro do chip circular (raio 18)
void iconeModo(int i, int cx, int cy) {
  const uint16_t AMB = lgfx::color565(255, 140, 0);
  switch (i) {
    case VERMELHO: tela.fillCircle(cx, cy, 18, C_VM); break;
    case METADE:   tela.fillArc(cx, cy, 0, 18, 90, 270, C_AZ); tela.fillArc(cx, cy, 0, 18, 270, 450, C_VM); break;
    case BRANCO:   tela.fillCircle(cx, cy, 18, C_BR); break;
    case VARREDURA: {
      tela.fillCircle(cx, cy, 18, C_BG1);
      const uint8_t niv[4] = { 50, 95, 160, 255 };
      for (int k = 0; k < 4; k++) tela.fillCircle(cx - 11 + k * 7, cy, 2 + k / 2, lgfx::color565(niv[k], 0, 0));
      break; }
    case GIROFLEX:
      tela.fillCircle(cx, cy, 18, lgfx::color565(110, 20, 20));
      tela.fillArc(cx, cy, 0, 18, 300, 345, lgfx::color565(255, 120, 110));
      tela.fillCircle(cx, cy, 4, C_VM); break;
    case BLOCOS:
      tela.fillCircle(cx, cy, 18, C_BG1);
      for (int r = 0; r < 2; r++) for (int c = 0; c < 2; c++)
        tela.fillRect(cx - 10 + c * 10, cy - 10 + r * 10, 9, 9, ((r + c) & 1) ? C_VM : C_AZ);
      break;
    case ESTROBO:
      tela.fillCircle(cx, cy, 18, C_BG1);
      tela.fillTriangle(cx + 3, cy - 13, cx - 7, cy + 2, cx + 1, cy + 2, C_BR);   // raio
      tela.fillTriangle(cx - 1, cy - 2, cx + 7, cy - 2, cx - 3, cy + 13, C_BR);
      break;
    case SETA:
      tela.fillCircle(cx, cy, 18, AMB);
      tela.fillRect(cx - 10, cy - 3, 11, 6, C_BG1);
      tela.fillTriangle(cx + 1, cy - 9, cx + 1, cy + 9, cx + 11, cy, C_BG1);
      break;
    case CRUZADO:
      tela.fillCircle(cx, cy, 18, C_BG1);
      tela.fillTriangle(cx - 3, cy - 7, cx - 3, cy + 7, cx - 13, cy, C_AZ);
      tela.fillTriangle(cx + 3, cy - 7, cx + 3, cy + 7, cx + 13, cy, C_VM);
      break;
    case VARREDURA_DUPLA:
      tela.fillCircle(cx, cy, 18, C_BG1);
      tela.fillCircle(cx - 7, cy - 4, 4, C_AZ); tela.fillCircle(cx - 13, cy - 4, 2, lgfx::color565(20, 50, 110));
      tela.fillCircle(cx + 7, cy + 4, 4, C_VM); tela.fillCircle(cx + 13, cy + 4, 2, lgfx::color565(110, 30, 25));
      break;
    case RESPIRACAO:
      tela.fillCircle(cx, cy, 18, lgfx::color565(12, 30, 70));
      tela.fillCircle(cx, cy, 12, lgfx::color565(30, 70, 150));
      tela.fillCircle(cx, cy, 6, C_AZ);
      break;
  }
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
  // indicador de página  < 1/3 >   (toque nas setas ou deslize os cartões)
  tela.drawFastVLine(200, 90, 32, C_BORD);
  tela.setTextDatum(middle_center); tela.setTextSize(2);
  tela.setTextColor(pagina > 0 ? C_ACC : C_GREY);          tela.drawString("<", 216, 106);
  tela.setTextColor(pagina < N_PAG - 1 ? C_ACC : C_GREY);  tela.drawString(">", 292, 106);
  tela.setTextColor(C_TXT); tela.setTextSize(1);
  tela.drawString((String(pagina + 1) + "/" + String(N_PAG)).c_str(), 254, 106);
  // CARTÕES DE MODO (os 4 da página atual)
  for (int k = 0; k < POR_PAG; k++) {
    int i = pagina * POR_PAG + k;
    if (i >= N_MODOS) break;
    const Botao& b = bSlot[k]; bool at = ligado && modo == (Modo)i;
    tela.fillRoundRect(b.x, b.y, b.w, b.h, 14, at ? C_CARDT : C_CARD);
    if (at) {                              // brilho dourado no ativo
      tela.drawRoundRect(b.x-1, b.y-1, b.w+2, b.h+2, 15, C_ACCD);
      tela.drawRoundRect(b.x,   b.y,   b.w,   b.h,   14, C_ACC);
      tela.drawRoundRect(b.x+1, b.y+1, b.w-2, b.h-2, 13, C_ACC);
    } else {
      tela.drawRoundRect(b.x, b.y, b.w, b.h, 14, C_BORD);
    }
    int cx = b.x + 34, cy = b.y + b.h / 2;
    tela.fillCircle(cx, cy, 21, at ? C_CARDT : C_CARD);   // halo do chip
    iconeModo(i, cx, cy);
    tela.drawCircle(cx, cy, 18, C_GCHIP);
    tela.setTextDatum(middle_left); tela.setTextColor(C_TXT); tela.setTextSize(2);
    tela.drawString(mTit[i], b.x + 66, cy - 10);
    tela.setTextSize(1); tela.setTextColor(C_SUB);
    tela.drawString(mSub[i], b.x + 66, cy + 13);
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
#if COM_VOZ
  tela.drawString("Ferramenta interna - PCDF - 8a DP  |  voz: \"Hi ESP\"", 160, 468);
#else
  tela.drawString("Ferramenta interna - PCDF - 8a DP", 160, 468);
#endif
  faixaChave = -1;                         // UI redesenhada: a faixa volta a ser pintada
}

bool dentro(const Botao& b, int x, int y) {
  return x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h;
}

// ---- Touch: toque = seleciona; deslize = troca de página ---------------
// A decisão é tomada ao SOLTAR o dedo, comparando início e fim do gesto.
const int DESLIZE_MIN = 45;       // px para contar como deslize
bool tocadoAnt = false;
int32_t tqX0, tqY0, tqX1, tqY1;
void mudaPagina(int nova) {
  nova = constrain(nova, 0, N_PAG - 1);
  if (nova != pagina) { pagina = nova; desenhaUI(); }
}
void trataToque() {
  int32_t x, y;
  bool tocando = tela.getTouch(&x, &y);
  if (tocando) {
    if (!tocadoAnt) { tqX0 = x; tqY0 = y; }
    tqX1 = x; tqY1 = y;
  } else if (tocadoAnt) {                      // acabou de soltar
    int32_t dx = tqX1 - tqX0, dy = tqY1 - tqY0;
    bool noCartoes = tqY0 >= AREA_Y0 && tqY0 < AREA_Y1;
    if (noCartoes && abs(dy) >= DESLIZE_MIN && abs(dy) >= abs(dx)) {
      mudaPagina(pagina + (dy < 0 ? 1 : -1));  // p/ cima = próxima
    } else if (noCartoes && abs(dx) >= DESLIZE_MIN) {
      mudaPagina(pagina + (dx < 0 ? 1 : -1));  // p/ esquerda = próxima
    } else if (abs(dx) < DESLIZE_MIN && abs(dy) < DESLIZE_MIN) {   // toque simples
      bool mudou = false;
      if (dentro(bPower, tqX0, tqY0))        { ligado = !ligado; t0 = millis(); mudou = true; }
      else if (dentro(bPagAnt, tqX0, tqY0))  mudaPagina(pagina - 1);
      else if (dentro(bPagProx, tqX0, tqY0)) mudaPagina(pagina + 1);
      else for (int k = 0; k < POR_PAG; k++) {
        int i = pagina * POR_PAG + k;
        if (i < N_MODOS && dentro(bSlot[k], tqX0, tqY0)) { modo = (Modo)i; ligado = true; t0 = millis(); mudou = true; }
      }
      if (mudou) desenhaUI();
    }
  }
  tocadoAnt = tocando;
}

// ---- Padrões da fita ---------------------------------------------------
// Cada modo preenche leds[] em função de t (ms desde a seleção). A faixa da
// tela lê o mesmo leds[], então tela e fita ficam sempre em sincronia.
bool flashTriplo(uint32_t t) { return (t < 300) && ((t % 100) < 50); }
void pintaTudo(CRGB c) { fill_solid(leds, N_LEDS, c); }
void pintaMetades(CRGB e, CRGB d) {
  uint16_t meio = N_LEDS / 2;
  fill_solid(leds, meio, e); fill_solid(leds + meio, N_LEDS - meio, d);
}
const CRGB AZ = CRGB(0, 0, 255), VM = CRGB(255, 0, 0), AMBAR = CRGB(255, 110, 0);

// Varredura: brilho pelo tempo desde a última passagem do ponto (onda
// triangular) — rastro independente da taxa de quadros.
// Cursor = cabeça acesa (cabeca LEDs) + rastro que apaga (rastro LEDs); passo = décimos de ms por LED.
// Base original: 30 ms/LED, cabeça 1, rastro ~7. Varredura: 3x maior e 2x mais rápida;
// varredura dupla: 2x maior e 2x mais rápida.
const uint16_t VR_PASSO = 75,  VR_CABECA = 3, VR_RASTRO = 20;   // VARREDURA: 7,5 ms/LED (144 LEDs: ~1,1 s por travessia)
const uint16_t VD_PASSO = 75,  VD_CABECA = 2, VD_RASTRO = 13;   // VARREDURA_DUPLA: 7,5 ms/LED
// GIROFLEX: cabeça sólida + rastro; antes era um facho de borda suave (~52 LEDs, 0,9 s por volta).
const uint16_t GF_PASSO = 6,   GF_CABECA = 8, GF_RASTRO = 40;   // 144 LEDs: ~0,86 s por travessia
uint8_t brilhoVarredura(uint16_t i, uint16_t n, uint32_t t, uint16_t passo, uint16_t cabeca, uint16_t rastro) {
  if (n < 2) return 255;
  uint32_t P  = 2UL * (n - 1) * passo;             // período ida+volta
  int32_t  tt = (int32_t)(((uint64_t)t * 10) % P);  // t em ms -> décimos de ms
  int32_t  ida = (int32_t)i * passo, volta = (int32_t)(2 * (n - 1) - i) * passo;
  int32_t  cand[4] = { ida, volta, ida - (int32_t)P, volta - (int32_t)P };
  int32_t  ult = INT32_MIN;
  for (int k = 0; k < 4; k++) if (cand[k] <= tt && cand[k] > ult) ult = cand[k];
  int32_t idade = tt - ult;
  int32_t cab = (int32_t)cabeca * passo, ras = (int32_t)rastro * passo;
  if (idade < cab) return 255;                      // cabeça do cursor: brilho cheio
  idade -= cab;
  if (idade >= ras) return 0;
  float v = 1.0f - (float)idade / ras;
  return (uint8_t)(255 * v * v);                    // queda quadrática: cauda suave
}

void calculaLeds(Modo m, uint32_t t) {
  const uint16_t n = N_LEDS, meio = N_LEDS / 2;
  CRGB esq = AZUL_NA_ESQUERDA ? AZ : VM, dir = AZUL_NA_ESQUERDA ? VM : AZ;
  switch (m) {
    case VERMELHO:
      pintaTudo(flashTriplo(t % 600) ? VM : CRGB::Black); break;
    case METADE: {
      uint32_t c = t % 1000; bool primeira = c < 500; bool on = flashTriplo(c % 500);
      pintaMetades(on && primeira ? esq : CRGB::Black, on && !primeira ? dir : CRGB::Black); break; }
    case BRANCO:
      pintaTudo(CRGB::White); break;
    case VARREDURA:
      for (uint16_t i = 0; i < n; i++) leds[i] = CRGB(brilhoVarredura(i, n, t, VR_PASSO, VR_CABECA, VR_RASTRO), 0, 0);
      break;
    case GIROFLEX: {                 // cursor que só anda p/ a direita; o próximo nasce na
                                     // esquerda quando a cabeça do anterior sai pela direita
      float cab = (float)(n * (t % ((uint32_t)n * GF_PASSO))) / ((float)n * GF_PASSO); // posição da cabeça
      for (uint16_t i = 0; i < n; i++) {
        float d = cab - i; if (d < 0) d += n;            // distância atrás da cabeça (com volta)
        float v = d < GF_CABECA ? 1.0f
                : (d < GF_CABECA + GF_RASTRO ? 1.0f - (d - GF_CABECA) / GF_RASTRO : 0.0f);
        leds[i] = CRGB((uint8_t)(255 * v * v), 0, 0);
      }
      break; }
    case BLOCOS: {                   // 6 blocos em xadrez, invertendo a cada 220 ms
      uint32_t c = t % 440; bool inv = c >= 220; bool aceso = (c % 220) < 180;
      for (uint16_t i = 0; i < n; i++) {
        bool par = ((i * 6 / n) & 1) == 0;
        leds[i] = !aceso ? CRGB::Black : ((par ^ inv) ? AZ : VM);
      }
      break; }
    case ESTROBO: {                  // dois flashes brancos curtos a cada 0,8 s
      uint32_t c = t % 800;
      pintaTudo((c < 40 || (c >= 110 && c < 150)) ? CRGB::White : CRGB::Black); break; }
    case SETA: {                     // âmbar enchendo da esquerda p/ direita
      uint32_t c = t % 900;
      uint16_t k = c < 600 ? (uint16_t)((c * (n + 1)) / 600) : (c < 750 ? n : 0);
      for (uint16_t i = 0; i < n; i++) leds[i] = i < k ? AMBAR : CRGB::Black;
      break; }
    case CRUZADO: {                  // do centro p/ as pontas: azul à esq., vermelho à dir.
      uint32_t c = t % 800;
      uint16_t r = c < 500 ? (uint16_t)((c * (meio + 1)) / 500) : (c < 650 ? meio : 0);
      for (uint16_t i = 0; i < n; i++) {
        bool lado_esq = i < meio;
        uint16_t dist = lado_esq ? (meio - 1 - i) : (i - meio);
        leds[i] = dist < r ? (lado_esq ? esq : dir) : CRGB::Black;
      }
      break; }
    case VARREDURA_DUPLA:            // vermelho vai, azul vem (espelhado)
      for (uint16_t i = 0; i < n; i++)
        leds[i] = CRGB(brilhoVarredura(i, n, t, VD_PASSO, VD_CABECA, VD_RASTRO), 0,
                       brilhoVarredura(n - 1 - i, n, t, VD_PASSO, VD_CABECA, VD_RASTRO));
      break;
    case RESPIRACAO: {               // azul subindo e descendo em 3 s
      float v = (1.0f - cosf((t % 3000) / 3000.0f * 6.2832f)) * 0.5f;
      pintaTudo(CRGB(0, 0, (uint8_t)(255 * v * v))); break; }
    default: pintaTudo(CRGB::Black); break;
  }
}

void desenhaFita() {
  if (!ligado) pintaTudo(CRGB::Black);
  else         calculaLeds(modo, millis() - t0);
  FastLED.setBrightness(255);
  FastLED.show();
}

// ---- Faixa animada: filete fino logo abaixo do cartão ativo -----------
// Repete leds[] em 30 segmentos; só redesenha quando algo muda (≤ ~50 q/s).
const int FX_H = 4, FX_MARG = 18;              // altura e recuo lateral (px)
const uint8_t TRI_R = 32, TRI_G = 50, TRI_B = 74;   // cor do trilho (LED apagado)

void desenhaFaixa() {
  if (!ligado) return;                         // UI desligada: desenhaUI já limpou
  int k = (int)modo - pagina * POR_PAG;
  if (k < 0 || k >= POR_PAG) return;           // modo ativo não está nesta página
  static uint32_t ultQuadro = 0;
  if (faixaChave != -1 && millis() - ultQuadro < 20) return;
  int32_t ass = modo;                          // assinatura simples do conteúdo
  for (uint16_t i = 0; i < N_LEDS; i++) ass = ass * 31 + leds[i].r * 7 + leds[i].g * 3 + leds[i].b;
  if (ass == faixaChave) return;
  faixaChave = ass; ultQuadro = millis();
  const Botao& b = bSlot[k];
  int x = b.x + FX_MARG, y = b.y + b.h + 2, w = b.w - 2 * FX_MARG;
  for (uint16_t i = 0; i < N_LEDS; i++) {
    int x0 = x + (w * i) / N_LEDS, x1 = x + (w * (i + 1)) / N_LEDS;
    const CRGB& c = leds[i];                   // LED somado ao trilho (satura em 255)
    tela.fillRect(x0, y, x1 - x0, FX_H,
      lgfx::color565(min(255, TRI_R + c.r), min(255, TRI_G + c.g), min(255, TRI_B + c.b)));
  }
}

// ---- Comando de voz: "Hi ESP" + "Turn on Rotolight" -> AZUL|VERMELHO ----
#if COM_VOZ
// Microfone: ES8311 (I2C 0x18 em SDA16/SCL15) -> I2S, dados no IO6.
// O codec é configurado ANTES de tela.init(): depois disso o barramento
// I2C fica com o touch (LovyanGFX), e o codec não precisa mais dele.
I2SClass i2sVoz;
enum { CMD_LIGAR, CMD_DESLIGAR };
static const sr_cmd_t comandosVoz[] = {
  { CMD_LIGAR,    "Turn lights on" },
  { CMD_LIGAR,    "Turn on the lights" },
  { CMD_LIGAR,    "Lights on" },
  { CMD_DESLIGAR, "Turn lights off" },
  { CMD_DESLIGAR, "Turn off the lights" },
  { CMD_DESLIGAR, "Lights off" },
  { CMD_LIGAR,    "Turn on Rotolight" },
  { CMD_LIGAR,    "Rotolight on" },
  { CMD_DESLIGAR, "Turn off Rotolight" },
  { CMD_DESLIGAR, "Rotolight off" },
};
// O callback roda na tarefa do ESP-SR: só marca o evento; a UI trata no loop().
volatile int8_t vozEvento = -1;          // -1 nada, 0 ligar, 1 desligar, 2 ativou, 3 tempo esgotado
uint32_t avisoVozAte = 0;
bool     escutando = false;          // após "Hi ESP", aguardando o comando (luz azul)
uint32_t escutaDesde = 0;
CRGB     ledPlaca[1];                // LED RGB da própria placa (IO42, endereçável)
const int BARRA_Y = 475, BARRA_H = 5;   // barra azul na borda inferior da tela

// Barra estilo "Alexa": azul de fundo + brilho ciano saindo do centro p/ as pontas.
void desenhaBarraEscuta(uint32_t t) {
  float fase = (t % 1200) / 1200.0f;                      // 1 ciclo a cada 1,2 s
  tela.startWrite();
  for (int x = 0; x < 320; x++) {
    float d = fabsf(x - 160) / 160.0f;                    // 0 no centro, 1 nas pontas
    float onda = 1.0f - fminf(1.0f, fabsf(d - fase) * 4.0f);   // faixa clara que se espalha
    uint8_t r = 0 + (uint8_t)(60 * onda), g = 70 + (uint8_t)(150 * onda), b = 200 + (uint8_t)(55 * onda);
    tela.writeFastVLine(x, BARRA_Y, BARRA_H, lgfx::color565(r, g, b));
  }
  tela.endWrite();
  float pulso = 0.5f + 0.5f * sinf(t / 1200.0f * 6.2832f);
  ledPlaca[0] = CRGB(0, (uint8_t)(20 + 40 * pulso), (uint8_t)(80 + 175 * pulso));
}
void apagaBarraEscuta() {
  tela.fillRect(0, BARRA_Y, 320, BARRA_H, C_BG1);
  ledPlaca[0] = CRGB::Black;
}

void aoOuvir(sr_event_t ev, int cmd, int frase) {
  switch (ev) {
    case SR_EVENT_WAKEWORD:  vozEvento = 2; ESP_SR.setMode(SR_MODE_COMMAND); break;   // "MN" = 1 mic: não há evento de canal
    case SR_EVENT_TIMEOUT:   vozEvento = 3; ESP_SR.setMode(SR_MODE_WAKEWORD); break;
    case SR_EVENT_COMMAND:   vozEvento = (cmd == CMD_LIGAR) ? 0 : 1; ESP_SR.setMode(SR_MODE_WAKEWORD); break;
    default: break;
  }
  Serial.printf("[voz] evento=%d comando=%d frase=%d\n", (int)ev, cmd, frase);
}

static void esW(uint8_t r, uint8_t v) { Wire.beginTransmission(0x18); Wire.write(r); Wire.write(v); Wire.endTransmission(); }
void iniciaMicrofone() {
  i2sVoz.setTimeout(1000);
  i2sVoz.setPins(5, 7, -1, 6, 4);                       // BCK, WS, DOUT, DIN(=IO6), MCLK
  i2sVoz.begin(I2S_MODE_STD, 16000, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO);   // estéreo: testado no grava_voz (L=R)
  delay(10);
  Wire.begin(16, 15, 100000);
  const uint8_t seq[][2] = {                            // mesma sequência do grava_voz
    {0x00,0x1F},{0x00,0x00},{0x00,0x80},{0x01,0x3F},{0x02,0x00},{0x05,0x00},{0x03,0x10},
    {0x04,0x10},{0x07,0x00},{0x08,0xFF},{0x06,0x03},{0x09,0x0C},{0x0A,0x0C},{0x0B,0x00},
    {0x0C,0x00},{0x10,0x1F},{0x11,0x7F},{0x0D,0x01},{0x0E,0x02},{0x12,0x00},{0x13,0x10},
    {0x1C,0x6A},{0x37,0x08},{0x14,0x1A},{0x16,0x04},{0x17,0xF7} };   // 0x17: ADC +28 dB
  for (auto& r : seq) { esW(r[0], r[1]); if (r[0] == 0x00 && r[1] == 0x1F) delay(20); }
  Wire.end();
}

void iniciaVoz() {
  ESP_SR.onEvent(aoOuvir);
  bool ok = ESP_SR.begin(i2sVoz, comandosVoz, sizeof(comandosVoz) / sizeof(sr_cmd_t),
                         SR_CHANNELS_STEREO, SR_MODE_WAKEWORD, "MN");   // mic no canal esquerdo; direito ignorado
  Serial.printf("[voz] ESP-SR %s\n", ok ? "pronto: diga \"Hi ESP\"" : "FALHOU");
}

// estado: 0 = ouvindo "Hi ESP", 1 = aguardando comando, 2 = ligou, 3 = desligou
void rodapeVoz(int estado) {
  tela.fillRect(0, 458, 320, 22, C_BG1);
  tela.setTextSize(1); tela.setTextDatum(middle_center);
  switch (estado) {
    case 1: tela.setTextColor(C_ACCL); tela.drawString("VOZ: diga \"Turn lights on\"", 160, 468); break;
    case 2: tela.setTextColor(C_ACC);  tela.drawString("COMANDO DE VOZ: LIGAR ROTOLIGHT", 160, 468); break;
    case 3: tela.setTextColor(C_ACC);  tela.drawString("COMANDO DE VOZ: DESLIGAR ROTOLIGHT", 160, 468); break;
    default: tela.setTextColor(C_GREY); tela.drawString("Ferramenta interna - PCDF - 8a DP  |  voz: \"Hi ESP\"", 160, 468); break;
  }
}
#endif

// ---- Principal ------------------------------------------------------
void setup() {
  Serial.begin(115200);
  FastLED.addLeds<WS2812B, PINO_DADOS, ORDEM_CORES>(leds, N_LEDS);
#if COM_VOZ
  FastLED.addLeds<WS2812B, 42, GRB>(ledPlaca, 1);   // LED RGB da placa (IO42): luz de escuta
#endif
  FastLED.setMaxPowerInVoltsAndMilliamps(5, LIMITE_mA);
  pintaTudo(CRGB::Black); FastLED.show();
#if COM_VOZ
  iniciaMicrofone();                       // antes da tela: usa o I2C do touch
#endif
  tela.init(); tela.setRotation(0); tela.setBrightness(200);
  desenhaUI();
#if COM_VOZ
  iniciaVoz();
#endif
}

void loop() {
  trataToque();
#if COM_VOZ
  int8_t ev = vozEvento;
  if (ev >= 0) {
    vozEvento = -1;
    if (ev == 0) {                         // ligar: sempre em AZUL|VERMELHO
      modo = METADE; ligado = true; t0 = millis(); pagina = (int)METADE / POR_PAG;
      desenhaUI(); rodapeVoz(2); avisoVozAte = millis() + 3000;
    } else if (ev == 1) {
      ligado = false; desenhaUI(); rodapeVoz(3); avisoVozAte = millis() + 3000;
    } else if (ev == 2) { rodapeVoz(1); avisoVozAte = millis() + 6000; escutando = true; escutaDesde = millis(); }
    else                { rodapeVoz(0); avisoVozAte = 0; }
    if (ev != 2 && escutando) { escutando = false; apagaBarraEscuta(); }
  }
  if (escutando) {
    static uint32_t ultBarra = 0;
    if (millis() - ultBarra >= 33) { ultBarra = millis(); desenhaBarraEscuta(millis() - escutaDesde); }
    if (millis() - escutaDesde > 7000) { escutando = false; apagaBarraEscuta(); }   // segurança
  }
  if (avisoVozAte && millis() > avisoVozAte) { avisoVozAte = 0; rodapeVoz(0); }
#endif
  desenhaFita();
  desenhaFaixa();
}
