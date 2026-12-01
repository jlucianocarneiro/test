// =====================================================================
// Rotolight LED v0.8 — controladora (ESP32 DevKit)
//
// Placa escolhida: ESP32 DevKit (já em estoque). Roda a fita RGB
// endereçável BTF-Lighting WS2812B (5 V, 144 LED/m, 1 m, IP65), uma só fileira.
//
// PROTÓTIPO DE TESTE (só com o que há em estoque): a fita é alimentada pelo
// módulo buck-boost XL6019 (também em estoque), não por um buck de 10 A. O
// XL6019 em 12→5 V entrega com segurança ~2 A contínuos (o "5 A" do chip é
// pico de chaveamento; precisa de dissipador). Reservando ~0,15 A para o
// ESP32, sobram ~1,8 A para os LEDs → no pior caso (BRANCO cheio, ~60 mA/LED)
// isso dá ~30 LEDs. Por isso, no teste, usa-se só ~30 LEDs (~21 cm de fita).
// Confira a temperatura do XL6019 sob carga; se ficar frio, dá para subir
// N_LEDS. Para a barra inteira de 1 m (144 LEDs) será preciso um buck
// 12→5 V dedicado de 5–10 A.
// Três botões pré-programados (metálicos, 12 mm, na tampa da caixa):
//   GPIO25  VM     → pisca VERMELHO (barra inteira, flash triplo)
//   GPIO26  AZ|VM  → pisca metade AZUL / metade VERMELHO (as metades alternam)
//   GPIO27  BR     → acende BRANCO fixo
// Tocar no botão do modo ativo apaga a barra; tocar em outro troca de modo.
// Ao ligar, a barra começa APAGADA (não acende sozinha ao dar a partida).
//
// Biblioteca: FastLED (Arduino IDE → placa "ESP32 Dev Module"; usa o RMT).
// Ligações: GPIO18 ──[330 Ω]── DIN da fita (fio de dados do JST de 3 pinos).
// 5 V e GND da fita direto no conversor, com 1000 µF na entrada da fita.
// Botões entre o pino e o GND (pull-up interno). GND comum ESP32 ↔ fita.
// ATENÇÃO 3,3 V: o ESP32 manda dados em 3,3 V e a WS2812B espera ~5 V.
// Para garantir, use um level-shifter 3,3→5 V na linha de dados (ex.:
// 74AHCT125) OU alimente a fita com ~4,3–4,5 V (aí 3,3 V > 0,7·Vdd). Em
// trechos curtos costuma funcionar direto, mas o level-shifter é o certo.
// Se o vermelho aparecer verde, troque ORDEM_CORES para RGB.
// =====================================================================
#include <FastLED.h>

// ---- Configuração ----------------------------------------------------
#define PINO_DADOS   18           // ESP32 GPIO18 → [330 Ω] → DIN da fita
#define ORDEM_CORES  GRB          // WS2812B: GRB
const uint16_t N_LEDS = 30;       // TESTE: ~30 LEDs (~21 cm) — o que o XL6019 alimenta no brilho cheio. Barra inteira = 144 (precisa de buck dedicado)
const uint8_t  PINO_BOTAO[3] = {25, 26, 27};   // VM, AZ|VM, BR (GPIO)
const uint16_t LIMITE_mA = 1800;  // teto de corrente da fita a 5 V, compatível com o XL6019 (~2 A com dissipador, menos o ESP32)
const uint8_t  BRILHO_FLASH = 255;
const uint8_t  BRILHO_BRANCO = 255;   // o limite de corrente já reduz o branco cheio (~43 W) para ~20 W
const bool     AZUL_NA_ESQUERDA = true; // metade azul do lado do motorista? (lado de quem olha de dentro)

CRGB leds[N_LEDS];

enum Modo : uint8_t { APAGADO = 0, VERMELHO = 1, METADE = 2, BRANCO = 3 };
Modo modo = APAGADO;
uint32_t t0 = 0;                  // início do ciclo do modo atual

// ---- Padrões ---------------------------------------------------------
// Flash triplo: 3 × (50 ms aceso + 50 ms apagado), depois pausa.
// Devolve true se, no instante t (ms desde o início do bloco), o flash está aceso.
bool flashTriplo(uint32_t t) {
  if (t >= 300) return false;
  return (t % 100) < 50;
}

void pintaTudo(CRGB c) { fill_solid(leds, N_LEDS, c); }

void pintaMetades(CRGB esq, CRGB dir) {
  uint16_t meio = N_LEDS / 2;
  fill_solid(leds, meio, esq);
  fill_solid(leds + meio, N_LEDS - meio, dir);
}

void desenha(uint32_t agora) {
  uint32_t t = agora - t0;
  switch (modo) {
    case APAGADO:
      pintaTudo(CRGB::Black);
      break;
    case VERMELHO: {               // ciclo de 600 ms: flash triplo + pausa
      bool on = flashTriplo(t % 600);
      FastLED.setBrightness(BRILHO_FLASH);
      pintaTudo(on ? CRGB(255, 0, 0) : CRGB::Black);
      break;
    }
    case METADE: {                 // ciclo de 1000 ms: metade azul pisca, depois a vermelha
      uint32_t c = t % 1000;
      bool primeira = c < 500;
      bool on = flashTriplo(c % 500);
      CRGB az = CRGB(0, 0, 255), vm = CRGB(255, 0, 0), ap = CRGB::Black;
      CRGB esq, dir;
      CRGB cor1 = AZUL_NA_ESQUERDA ? az : vm;   // cor da metade esquerda
      CRGB cor2 = AZUL_NA_ESQUERDA ? vm : az;   // cor da metade direita
      if (primeira) { esq = on ? cor1 : ap; dir = ap; }
      else          { esq = ap; dir = on ? cor2 : ap; }
      FastLED.setBrightness(BRILHO_FLASH);
      pintaMetades(esq, dir);
      break;
    }
    case BRANCO:
      FastLED.setBrightness(BRILHO_BRANCO);
      pintaTudo(CRGB(255, 255, 255));
      break;
  }
  FastLED.show();
}

// ---- Botões (com filtro de 30 ms) -------------------------------------
uint8_t estadoAnt[3] = {HIGH, HIGH, HIGH};
uint32_t tMudou[3] = {0, 0, 0};

void trataBotoes(uint32_t agora) {
  for (uint8_t i = 0; i < 3; i++) {
    uint8_t e = digitalRead(PINO_BOTAO[i]);
    if (e != estadoAnt[i] && agora - tMudou[i] > 30) {
      tMudou[i] = agora;
      estadoAnt[i] = e;
      if (e == LOW) {                         // apertou
        Modo pedido = (Modo)(i + 1);
        modo = (modo == pedido) ? APAGADO : pedido;
        t0 = agora;
      }
    }
  }
}

// ---- Principal -------------------------------------------------------
void setup() {
  for (uint8_t i = 0; i < 3; i++) pinMode(PINO_BOTAO[i], INPUT_PULLUP);
  FastLED.addLeds<WS2812B, PINO_DADOS, ORDEM_CORES>(leds, N_LEDS);
  FastLED.setMaxPowerInVoltsAndMilliamps(5, LIMITE_mA);
  pintaTudo(CRGB::Black);
  FastLED.show();
}

void loop() {
  uint32_t agora = millis();
  trataBotoes(agora);
  desenha(agora);
}
