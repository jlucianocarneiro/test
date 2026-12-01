# 10 — Hand-off para a sessão LOCAL (gravar/testar na placa S3)

Esta máquina (Zorin) tem a placa no USB; a sessão da nuvem não alcança o USB.
Então o trabalho de **compilar, gravar e testar** é feito por uma sessão
**local** do Claude Code rodando aqui.

## Placa confirmada (esptool, 01/12/2026)
- **ESP32-S3R8** — ESP32-S3 (QFN56) rev v0.2, Dual Core + LP, 240 MHz
- PSRAM **8 MB octal (OPI)** · Flash **16 MB (QIO)** · 3,3 V
- USB **nativo Serial/JTAG** (`303a:1001`) · Porta **`/dev/ttyACM0`** · MAC `1c:29:04:52:3f:28`
- **FQBN:** `esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=cdc,PSRAM=opi,FlashMode=qio,FlashSize=16M`

## Ainda falta (não sai pelo USB)
Driver do **display** (ST7796 / ILI9488 / ...), controlador de **touch**
(GT911 / FT5x06) e a **pinagem**. Descobrir rodando `firmware/detecta_i2c`.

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
- Alimentação da fita e do ESP32: **XL6019 ajustado a 5,0 V** (medir antes de ligar a fita).
- Dado da fita: **GPIO do `PINO_DADOS`** ──[330 Ω]── DIN (level-shifter 3,3→5 V opcional).
- `1000 µF` entre 5 V e GND na entrada da fita. GND comum entre tudo.
- Ver esquema: `cad/esquema_controladora.svg` (versão DevKit; na S3 os 3 botões
  viram cartões na tela — as ligações de energia/fita são as mesmas).
