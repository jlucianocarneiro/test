# 10 — Hand-off para a sessão LOCAL (gravar/testar na placa S3)

Esta máquina (Zorin) tem a placa no USB; a sessão da nuvem não alcança o USB.
Então o trabalho de **compilar, gravar e testar** é feito por uma sessão
**local** do Claude Code rodando aqui.

## Placa confirmada (esptool, 01/12/2026)
- **ESP32-S3R8** — ESP32-S3 (QFN56) rev v0.2, Dual Core + LP, 240 MHz
- PSRAM **8 MB octal (OPI)** · Flash **16 MB (QIO)** · 3,3 V
- USB **nativo Serial/JTAG** (`303a:1001`) · Porta **`/dev/ttyACM0`** · MAC `1c:29:04:52:3f:28`
- **FQBN:** `esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=cdc,PSRAM=opi,FlashMode=qio,FlashSize=16M`

## Resultado da sessão local (01/12/2026)

**Módulo identificado: LCDwiki ES3C40P** (4,0" IPS, ST7796S 320×480 SPI 4 fios,
touch FT6336U, codec de áudio ES8311). Manual: lcdwiki.com/res/ES3C40P/.
O `detecta_i2c` achou `SDA=16 SCL=15 : 0x18 (ES8311) 0x38 (FT6336U)` — confere
com a Tabela 2.1 do manual, de onde saiu o restante da pinagem:

| Função | GPIO | Observação |
|---|---|---|
| TFT_CS / RS(DC) / SCK / MOSI / MISO | 10 / 46 / 12 / 11 / 13 | SPI2 |
| TFT_RST | CHIP_PU | reset do próprio ESP32 → `pin_rst = -1` |
| TFT_BL | 45 | nível alto acende |
| TP_SDA / TP_SCL / TP_INT / TP_RST | 16 / 15 / 17 / 18 | FT6336U @0x38 → `Touch_FT5x06` |
| Audio_EN · I2S MCK/SCK/DO/LRC/DI | 1 · 4/5/6/7/8 | **IO1 não serve p/ a fita** |
| SD (SDIO) CLK/CMD/D0..D3 | 38/40/39/41/48/47 | |
| LED RGB · BAT_ADC · BOOT | 42 · 9 · 0 | |
| **Livres (conector P3/P4)** | **2, 3, 14, 21** | IO3 é strapping |
| **Conector superior** (IO2/IO3/IO14/IO21) | **dados = IO14** (fio amarelo) | é o conector que o usuário tem. **Sem GND/5V** neste conector. Fio preto = IO3 (NÃO é terra). |
| **Conector UART** (RXD/TXD/GND/5V) | RXD=44 · TXD=43 | alternativa p/ build final (tem GND+5V); não usado no teste. |

> **Atualização (11/12) — vale sobre tudo acima:**
> - **`PINO_DADOS = 14`** (fio amarelo do conector superior). O 44 foi revertido: o cabo físico está no conector superior, que não tem GND.
> - **GND comum:** garra no metal do conector USB do ESP → Wago GND (a corrente de dados precisa dessa referência).
> - **Alimentação:** rail **+5 V da ATX (250 W)** distribuído por **conectores Wago**, injeção nas 2 pontas da fita. Resistor ~300 Ω no dado; cap 1000 µF/16 V na entrada. Ver `cad/montagem_wago_barra.svg`.
> - **`N_LEDS = 72`** (teste de meia barra; barra inteira = 144). `LIMITE_mA = 5000`.
> - **AÇÃO NECESSÁRIA:** a placa ainda roda binário antigo (30 LEDs). **`git pull` + recompilar + regravar** para valer a mudança.

Configuração da tela usada: `Panel_ST7796`, `invert = true`, `rgb_order = false`,
40 MHz, rotação 0 — **cores e touch conferidos na bancada**, sem ajuste extra.

Estado do firmware `rotolight_s3`:
- 11 modos em 3 páginas, faixa animada e comando de voz: **testados na bancada**.

## Comando de voz (ESP-SR, offline, inglês) — funcionando
"Hi ESP" → luz azul (barra inferior da tela + LED IO42) → "Turn lights on" liga em
AZUL|VERMELHO / "Turn lights off" desliga. FQBN com `PartitionScheme=esp_sr_16`
e `srmodels.bin` gerado à mão — passo a passo em `firmware/voz_esp_sr/LEIAME.md`.
Microfone: ES8311 configurado por I²C **antes** de `tela.init()` (o barramento
fica com o touch depois); dados do mic no **IO6**, I²S estéreo, formato `"MN"`.

## Notas do ambiente (máquina Zorin)
- `arduino-cli` 1.6.0 em `~/.local/bin`; core `esp32:esp32` 4.0.0; libs
  FastLED 3.10.10 e LovyanGFX 1.3.1. Usuário já está no grupo `dialout`.
- **Serial do S3 (USB nativo):** `cat`/`arduino-cli monitor` sem DTR não mostram
  nada. Ler com pyserial ligando DTR (`s.dtr = True`).
- O FQBN acima usa a partição padrão (**app de 1,3 MB**); o firmware ocupa ~36 %.
  Se crescer, acrescentar `PartitionScheme=...` com app maior (há 16 MB de flash).
- GitHub: `gh` autenticado (keyring) como jlucianocarneiro; push por HTTPS.

## Passos para abrir a sessão local
```bash
# 1) clonar (ou atualizar) o repositório, na branch de trabalho
git clone -b claude/new-session-gsu56j https://github.com/jlucianocarneiro/test.git
cd test/rotolight          # (ou: cd test && git pull, se já existir)

# 2) iniciar o Claude Code local nesta pasta
claude
```

## Prompt para colar na sessão local
> Estou na máquina Zorin com um ESP32-S3R8 no `/dev/ttyACM0` (placa 4,0" touch,
> 320x480). Repositório já clonado; branch `claude/new-session-gsu56j`.
> Objetivo: gravar e testar o firmware da controladora Rotolight (`firmware/rotolight_s3`).
>
> 1. Instale o que faltar: `arduino-cli`, core `esp32:esp32`, libs `FastLED` e `LovyanGFX`.
> 2. Primeiro grave `firmware/detecta_i2c` (FQBN acima) e abra o monitor serial
>    a 115200 — anote SDA/SCL e o endereço do touch (GT911=0x5D/0x14, FT5x06=0x38).
> 3. Com isso, ajuste o bloco `CONFIG_TELA` de `firmware/rotolight_s3/rotolight_s3.ino`
>    (driver do painel, touch, pinos SPI do display e `PINO_DADOS` da fita).
> 4. Compile e grave `firmware/rotolight_s3`. Verifique: tela desenha a UI (tema
>    escuro + brasão), o touch responde nos cartões, e a fita WS2812B (~30 LEDs,
>    alimentada pelo XL6019 a 5 V) pisca conforme o modo.
> 5. Regras: NÃO invente saída de ferramenta; use o resultado real do esptool/
>    arduino-cli/monitor. Teste de bancada = só ~30 LEDs (limite do XL6019).
> 6. Ao final, faça commit das correções de `CONFIG_TELA`/pinos e push na mesma branch.

## Observações de hardware (teste de bancada)
- Alimentação da fita e do ESP32: **XL6019 ajustado a 5,0 V** (medir antes de ligar a fita). Para mais LEDs no teste: **2× XL6019 em OR** com Schottky ≥ 3 A, cada um a ~5,4 V (ver `docs/09_controladora_v08.md` e `cad/esquema_controladora_2buck.svg`).
- Dado da fita: **GPIO do `PINO_DADOS`** ──[330 Ω]── DIN (level-shifter 3,3→5 V opcional).
- `1000 µF` entre 5 V e GND na entrada da fita. GND comum entre tudo.
- Ver esquema: `cad/esquema_controladora.svg` (versão DevKit; na S3 os 3 botões
  viram cartões na tela — as ligações de energia/fita são as mesmas).
