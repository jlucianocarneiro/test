# 9 — Controladora v0.8 (ESP32 + XL6019, de estoque)

Adaptada para usar **só o que já há no estoque de eletrônica** (catálogo de 27/11/2026). Substitui a controladora da v0.6 (Arduino Nano + OPMSC12).

## Fita adquirida (confirma o dimensionamento)
- **BTF-Lighting WS2812B** RGB, 5050 SMD, endereçável — **DC 5 V**, **144 pixels/m**, **1 m (144 LEDs)**, **IP65** (silicone).
- Pedido Amazon nº 701-7768883-4973054 (30/11/2026), chegada prevista **15/12/2026**, R$ 133,87.
- Bate 100% com o projeto (144 LED/m, 5 V, WS2812B). **Medir a largura real ao chegar** (modelo usa `w_fita = 12 mm`); se divergir, ajustar a câmara da barra.
- Observação de corrente: 144 LEDs no branco cheio ≈ **8,6 A @ 5 V** → o XL6019 só alimenta o teste (~30 LEDs). Barra inteira exige o buck dedicado 5–10 A.

## Peças usadas (todas em estoque)

| Peça | Papel | Estoque |
|---|---|---|
| **ESP32 DevKit** | roda a fita WS2812B (FastLED/RMT) e lê os 3 botões | 1 |
| **Módulo buck-boost XL6019** | 12 V (carro) → 5 V para a fita e o ESP32 | 2 |
| **Capacitor 1000 µF** | na entrada da fita (pico dos LEDs) | 3 (16/25 V) |
| **Resistor da linha de dados** | 330 Ω em série no DIN (serve 220 Ω do kit) | kit 220/1k/10k |
| **Botões** | 3 presets (ou os metálicos de 12 mm da tampa) | push ×6, táctil ×2 |
| **Bornes/conector** | saída do cabo da barra (JST/KRE) | JST RCY ×4, KRE ×2 |

## Ligações

- **GPIO18** ──[330 Ω]── **DIN** da fita (fio de dados do JST de 3 pinos).
- Botões **GPIO25 / GPIO26 / GPIO27** → GND (pull-up interno). VM · AZ|VM · BR.
- **XL6019**: ajustar a saída para **5,0 V** (medir antes de ligar a fita). 5 V → fita e → pino **5V/VIN** do ESP32. **GND comum** entre tudo.
- **1000 µF** entre 5 V e GND na entrada da fita.
- **Atenção 3,3 V → 5 V:** o ESP32 manda dados em 3,3 V; a WS2812B espera ~5 V. Para garantir, use um **level-shifter 3,3→5 V** (ex. 74AHCT125) OU ajuste o XL6019 para **~4,5 V** (aí 3,3 V já passa do limiar). Em trecho curto costuma funcionar direto.

## Comprimento da fita no teste (limite do XL6019)

O XL6019 é **buck-boost** (chip de 5 A de **pico**). Em 12→5 V, o seguro contínuo é **~2 A com dissipador** (não os 5 A do anúncio). Descontando ~0,15 A do ESP32, sobram **~1,8 A** para os LEDs.

No pior caso (modo **BRANCO**, ~60 mA/LED), 1,8 A ÷ 0,06 ≈ **30 LEDs**. Por isso, **no protótipo de teste usa-se só ~30 LEDs (~21 cm de fita)** — todos os modos acendem no brilho cheio. No firmware: `N_LEDS = 30` e `LIMITE_mA = 1800` (teto de segurança do FastLED).

- Os modos de **pisca** (vermelho / azul) puxam bem menos (um canal ≈ 20 mA/LED), então aguentariam mais LEDs; quem limita é o branco cheio.
- **Confira a temperatura do XL6019 sob carga.** Se ficar frio, dá para subir `N_LEDS`.
- Para a **barra inteira de 1 m (144 LEDs)** no carro, aí sim é preciso um **buck 12→5 V dedicado de 5–10 A** (único item a comprar — ver abaixo).

## Alimentação do teste: fonte de bancada a 5 V (método preferido)

Temos uma **fonte de bancada** com saídas fixas **3,3 / 5 / 12 V** e uma **ajustável** (com limite de corrente). Para o teste, ela alimenta a fita **direto em 5 V** — **sem XL6019 e sem diodos** (esses só convertem 12→5 V, necessários na versão do carro). Esquema: `cad/esquema_controladora_bancada_5v.svg`.

- **ESP32-S3:** energia e gravação pelo **USB** (deixar no USB).
- **Fita:** 5 V **da fonte**. 1º teste na **saída ajustável em 5,0 V** com **limite de corrente** (~1–2 A) para subir em rampa; para a fita inteira, a **saída fixa de 5 V** (se entregar ~9–10 A).
- **Massa comum:** V− da fonte ↔ GND do ESP32 ↔ GND da fita. A fonte alimenta **só a fita**.
- ⚠️ Com o ESP32 no USB, **não** ligar o +5 V da fonte no **5V/VIN** (duas fontes). Compartilham só o GND.
- **GPIO44** (RXD do conector UART) ──[220/330 Ω]── **DIN** · **1000 µF** entre 5 V e GND na entrada da fita.
- **Quantos LEDs:** branco cheio ≈ 60 mA/LED → 3 A ≈ 45 LEDs · 5 A ≈ 80 · ~9–10 A = 144 (fita inteira). Depende da corrente da saída usada; subir `N_LEDS` em degraus e checar temperatura. `FastLED.setMaxPowerInVoltsAndMilliamps` mantém o teto.
- **Montagem em mini protoboard** (`cad/montagem_protoboard_teste.svg`): trilhos +5 V/GND recebem a fonte; capacitor 1000 µF entre os trilhos; resistor 220/330 Ω da coluna do DADOS (do ESP32) para a coluna do DIN (da fita); GND do ESP32 e da fita nos trilhos (massa comum). ESP32 no USB.

## Alimentação alternativa (sem bancada): 2× XL6019 em OR (diodos na saída)

Para acender mais LEDs no teste sem comprar o buck dedicado, usam-se **dois XL6019 em paralelo** com um **diodo Schottky na saída de cada um** (ligação "OR"). Os diodos impedem o **retorno** de corrente de um buck para o outro; a divisão de corrente ainda é desigual, mas soma com segurança. Esquema: `cad/esquema_controladora_2buck.svg`.

- **Diodos:** Schottky de **≥ 3 A**, Vf baixo — **1N5822**, **SR340** ou **SS34**.
- **Ajuste:** com o diodo caindo ~0,4 V, regule **cada buck isolado para ≈ 5,4 V**; depois junte no trilho e **meça ~5,0 V sob carga** (a WS2812B aceita 4,5–5,5 V).
- **Procedimento seguro:** suba o nº de LEDs aos poucos no **branco cheio** e **cheque a temperatura** dos dois bucks e dos diodos. Pare quando esquentarem.
- **GND comum** entre fonte, os dois bucks, o ESP32-S3 e a fita. Dado da fita no **GPIO44** ──[330 Ω]── DIN; `1000 µF` na entrada da fita.
- **Expectativa:** com 2× ~2 A em OR, dá para testar bem mais que 30 LEDs (confirmar por temperatura). **Não serve** para a barra inteira (144 LEDs ≈ 8,6 A) — aí é o buck dedicado 5–10 A.

## Lista de compras — só o que falta

**Para o teste: nada.** ESP32, XL6019, capacitor, resistor, botões e conector já estão no estoque.

**Opcional (recomendado) para o teste:**
- **2 diodos Schottky ≥ 3 A** (1N5822 / SR340 / SS34) — para ligar os **dois XL6019 em OR** e acender mais LEDs no teste (ver seção acima). ~R$ 2–5 cada.
- **Level-shifter 3,3→5 V** (74AHCT125 ou módulo) — para o dado da WS2812B sair certinho em 5 V. ~R$ 5–15. (Dá para testar sem, ajustando o XL6019 para ~4,5 V.)
- Resistor **330 Ω** exato (o kit tem 220 Ω, que serve).

**Para a barra inteira de 1 m (depois do teste):**
- **Conversor buck 12 V → 5 V, 5 A a 10 A** (ex.: módulo LM2596 10 A, ou um buck de 5 A com dissipador). É o que substitui o XL6019 quando forem os 144 LEDs.

## Firmware

`firmware/rotolight/rotolight.ino` já está adaptado para **ESP32** (pinos acima, `N_LEDS = 30`, `LIMITE_mA = 1800`). Os 3 modos (pisca vermelho; pisca metade azul/metade vermelho; branco fixo) e o comportamento dos botões continuam iguais. Compilar na Arduino IDE com a placa **"ESP32 Dev Module"** e a biblioteca **FastLED**.

---

## ✅ Validação de bancada CONCLUÍDA (11/12) — vale sobre as seções acima

A controladora e a barra inteira foram testadas e aprovadas na bancada. A configuração abaixo é a **final do teste** e supera o planejamento anterior (XL6019, GPIO44, N_LEDS=30).

**Montagem validada:**
- **Dados:** `PINO_DADOS = 14` (IO14, fio amarelo do conector superior IO2/IO3/IO14/IO21) ──[~300 Ω]── DIN. *(O fio preto desse conector é IO3, não é terra.)*
- **GND comum:** garra no metal do conector USB do ESP → Wago GND (referência do sinal de dados).
- **Alimentação:** rail **+5 V da fonte ATX 250 W** distribuído por **conectores Wago** (5 V e GND), com **injeção nas 2 pontas** da fita. Capacitor **1000 µF / 16 V** na entrada.
- **ESP32-S3:** energizado e gravado pela **USB**.
- Esquemas: `cad/esquema_controladora_bancada_5v.svg` e `cad/montagem_wago_barra.svg`.

**Medições (branco = pior caso; a corrente cai um pouco ao aquecer):**
| Teste | Tensão | Corrente | Temp. | Obs. |
|---|---|---|---|---|
| 72 LEDs (modo n/i) | — | 2,52 A | — | modo não informado |
| **144 LEDs, branco** | **5 V (lido na fonte)** | **~4,2 → 3,99 A** (≈20 W) | **~38 °C (meio) · 42 °C (ponta)** | brilho uniforme até a ponta (confirmado pelo usuário); corrente cai ao aquecer |

- A fonte segurou bem os 5 V no pior caso (leitura na fonte); o firmware não limitou o branco (modelo do FastLED ~6 A, abaixo do teto de 9 A).
- **Temperatura 38–42 °C** no pior caso (branco fixo, ao ar livre) — seguro, **sem dissipador**.
- **Ponta mais quente que o meio (42 vs 38 °C):** provável calor na ligação de energia dessa ponta — **conferir aperto do Wago e bitola** do fio dessa ponta.
- **Implicação para o carro:** um buck 12→5 V de **~6 A** atende com folga (antes previsto 5–10 A). Dentro da barra de PETG com sol no para-brisa, considerar limitar o BRANCO contínuo.

**Firmware (`firmware/rotolight_s3/`):** `PINO_DADOS = 14`, `N_LEDS = 144`, `LIMITE_mA = 9000`.
FQBN: `esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=cdc,PSRAM=opi,FlashMode=qio,FlashSize=16M,PartitionScheme=esp_sr_16`.
Modos em 3 páginas (inclui varredura/giroflex) + comando de voz offline + UI tema escuro PCDF (brasão) — todos testados.

Teste concluído e aprovado pelo usuário em 11/12; barra guardada.

**Pendências:** tensão nos pads do fim da fita com BRANCO ligado, não medida na bancada — medir na instalação do carro (≥4,7 V = fiação ok); conferir aperto/bitola da ponta mais quente; medir o carro para fechar `L_barra`; conferir largura real da fita (modelo usa 12 mm); imprimir a barra.
