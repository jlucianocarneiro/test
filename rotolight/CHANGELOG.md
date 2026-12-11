# Rotolight LED — Registro de versões (CHANGELOG)

Histórico das atualizações do projeto. Cada versão da **barra** recebe uma tag Git `vMAJOR.MINOR` e uma pasta própria no Drive (`Rotolight_LED_v_NN`).

Formato (mantido daqui pra frente): `Adicionado · Alterado · Corrigido · Removido`, do mais novo para o mais antigo.

---

## [Não lançado] — controladora de teste ESP32-S3 com tela touch 4,0"

**Controladora S3** (`firmware/rotolight_s3`, ver `docs/10_handoff_sessao_local_s3.md`):
- **Validado (11/12):** **barra inteira de 144 LEDs** aprovada na bancada. Alimentação pelo rail **+5 V de fonte ATX (250 W)** via **conectores Wago** com injeção nas 2 pontas; dado em **IO14** ──[~300 Ω]── DIN, **GND comum** pelo metal do USB, cap 1000 µF/16 V. Branco (pior caso) ≈ **4,2 A caindo para 3,99 A** ao aquecer, 5 V lido na fonte; fita a **38 °C no meio e 42 °C na ponta** (ao ar livre). Buck do carro: **~6 A**. Pendente: tensão nos pads do fim da fita (medir na instalação). Brilho uniforme até a ponta (confirmado pelo usuário). Teste concluído e barra guardada. Esquemas `cad/esquema_controladora_bancada_5v.svg` e `cad/montagem_wago_barra.svg`; resultados em `docs/09_controladora_v08.md`.
- **Alterado:** **Varredura** — cursor 3× maior (cabeça + rastro) e 4× mais rápido no total: `VR_PASSO` 7,5 ms/LED, `VR_CABECA` 3, `VR_RASTRO` 20 (~1,1 s por travessia nos 144 LEDs). Passo das varreduras passou a ser em décimos de ms.
- **Alterado:** **Varredura dupla** — cursores 2× maiores e 4× mais rápidos no total: `VD_PASSO` 7,5 ms/LED, `VD_CABECA` 2, `VD_RASTRO` 13.
- **Alterado:** **Giroflex** — de facho de borda suave para cursor de **cabeça sólida + rastro** que corre num só sentido; o próximo nasce à esquerda quando o anterior sai pela direita: `GF_PASSO` 6 ms/LED, `GF_CABECA` 8, `GF_RASTRO` 40 (~0,86 s por travessia).
- **Alterado:** `N_LEDS` **30 → 144** (barra inteira) e `LIMITE_mA` **1800 → 9000** (teto do rail da ATX), após validar meia barra (72 LEDs = 2,52 A).
- **Alterado:** `PINO_DADOS` definido em **IO14** (conector superior IO2/IO3/IO14/IO21; fio preto desse conector = IO3, não é terra). Reverteu o IO44 (UART) por o cabo físico estar no conector superior.
- **Adicionado:** placa identificada como **LCDwiki ES3C40P** (ESP32-S3R8, ST7796S 320×480 SPI, touch FT6336U, codec ES8311). Pinagem da Tabela 2.1 do manual; I²C confirmado com `firmware/detecta_i2c` (FT6336U @0x38 e ES8311 @0x18 em SDA16/SCL15).
- **Alterado:** `CONFIG_TELA` — DC=IO46, reset do painel = CHIP_PU (`pin_rst=-1`), backlight IO45 ativo alto, touch `Touch_FT5x06` @0x38 (INT 17, RST 18).
- **Alterado:** fita (`PINO_DADOS`) de **IO1 → IO14**. IO1 é o `Audio_EN` da placa; IO14 é livre no conector P3/P4.
- **Corrigido:** build quebrava com `'Botao' does not name a type` (protótipo gerado pelo Arduino antes da struct) — protótipo explícito de `dentro()`.
- **Adicionado:** **faixa animada** de 4 px sob o cartão ativo, espelhando a fita LED a LED.
- **Adicionado:** **11 modos** em 3 páginas de 4 cartões, com rolagem por deslize ou setas `<` `>`: Vermelho, Azul|Vermelho, Branco, **Varredura** (ponto vermelho vai e volta com rastro, estilo "Supermáquina"), **Giroflex**, **Blocos AZ/VM**, **Estrobo**, **Seta** (âmbar), **Cruzado**, **Varredura dupla**, **Respiração**.
- **Alterado:** padrões centralizados em `calculaLeds()`; toque decidido ao soltar o dedo (distingue toque de deslize).
- **Adicionado:** **comando de voz offline (ESP-SR, inglês)**: "**Hi ESP**" → "**Turn lights on**" liga sempre em AZUL|VERMELHO; "**Turn lights off**" desliga (também "Lights on/off", "Turn on/off Rotolight"). Microfone ES8311 (dados no **IO6**; o manual chama de I2S_DO, visto do codec), I²S estéreo, formato `"MN"`, ADC +28 dB. Partição `esp_sr_16` + `srmodels.bin` montado à mão (ver `firmware/voz_esp_sr/LEIAME.md`).
- **Adicionado:** **luz de escuta estilo Alexa** após "Hi ESP": barra azul animada na borda inferior da tela + LED RGB da placa (IO42) pulsando em azul, até o comando ou ~6 s.
- **Alterado:** modo padrão ao ligar a placa = **AZUL|VERMELHO**.
- **Adicionado:** `firmware/grava_voz` (teste do microfone/coleta) e `coleta_voz.py`.
- **Descartado (registrado):** detector próprio em português ("OK, ESP. Ligar Rotolight.", `firmware/voz_kws`): disparava com qualquer fala e ficou lento na placa; substituído pelo ESP-SR.
- **Adicionado:** alimentação de teste com **2× XL6019 em OR** (Schottky 1N5822/SR340/SS34, cada buck a ~5,4 V) — `cad/esquema_controladora_2buck.svg`, doc 09. Não serve para a barra inteira (144 LEDs ≈ 8,6 A).
- **Alterado:** fita registrada como **BTF-Lighting WS2812B** 144 LED/m, 1 m, IP65 (pedido de 30/11/2026, chega ~15/12); medir a largura real (modelo usa `w_fita = 12 mm`).
- **Teste de bancada (01/12/2026):** tela, cores, touch, faixa animada e fita (30 LEDs no IO14) confirmados com 3 modos; 11 modos com páginas e comando de voz ESP-SR confirmados na bancada.

## [v0.8] — barra encostada no vidro + controladora ESP32  (atual)

**Barra** (aprovada pela banca técnica — ver `docs/07_barra_v08.md`):
- **Alterado:** perfil novo, encostado na inclinação do para-brisa; a fita fica numa **câmara fechada** (luz só sai pelo vidro). Seção ≈ 23,25 × 52,3 mm. Alumínio chata **3/4"×1/8"** como espinha/parede de trás.
- **Adicionado:** divisão em **5 trechos** por trilho para caber na Bambu Lab A1; emenda **rabo de andorinha** no trilho de baixo (trava) e **junta de topo colada** no de cima.
- **Adicionado:** **4 clipes em C** sobre as emendas (abraçam a barra, costas vazadas, colados).
- **Adicionado:** **tampa de ponta vazada** — o cabo sai pela extremidade (PG7); removido o PG7 lateral e o gabarito.
- **Processo:** aprovação por **auditoria independente** (skill `diretor-projetos-producao`), 3 rodadas até o veredito LIBERAR.

**Controladora** (ver `docs/09_controladora_v08.md`):
- **Alterado:** migrada para **ESP32 DevKit** + **buck-boost XL6019** (peças de estoque), no lugar de Arduino Nano + buck de 10 A.
- **Adicionado:** protótipo de teste limitado a **~30 LEDs** (o que o XL6019 alimenta no brilho cheio); firmware `N_LEDS=30`, `LIMITE_mA=1800`.
- **Adicionado:** esquema de ligações da bancada (`cad/esquema_controladora.svg`) e simulação dos modos.

## [v0.7] — barra única com fita RGB WS2812B
- **Alterado:** de 3 fitas para **uma fita RGB endereçável** (SEZO WS2812B, 5 V, IP65); barra única ao longo do topo do para-brisa.
- **Adicionado:** trilhos impressos que seguram a fita; controladora com 3 botões (pisca VM / metade AZ|VM / branco). Ver `docs/06_barra_v07.md`.

## [v0.6] — fita de LED + módulos prontos
- **Alterado:** barra passou a usar **fita de LED** (3 fileiras) e caixa com **módulos prontos** (Shopee/AliExpress).
- **Removido:** LEDs 3535, reguladores, lentes TIR, PCB de alumínio, MOSFETs. Ver `docs/05_lista_compras_eletronica.md`.

## [v0.5] — placa de LEDs de potência (origem)
- Primeira linha do projeto (LEDs de potência com lente). Base de `docs/01`–`04`.

---

## Como registrar atualizações (convenção)

1. **Branch de trabalho:** `claude/new-session-gsu56j` (ou a que estiver em uso). `main` fica estável.
2. **Commits:** mensagem curta no imperativo, prefixada pela área: `barra:`, `controladora:`, `firmware:`, `doc:`, `estoque:`. Ex.: `barra: divide trilhos em 5 trechos`.
3. **Versão nova da barra:** quando mudar o perfil/arquitetura, suba o `MINOR` (v0.8 → v0.9), atualize este CHANGELOG no topo, crie a **tag** e a **pasta no Drive**.
4. **Tag:** `git tag -a v0.9 -m "resumo"` e `git push origin v0.9`. Para ver o histórico: `git tag` e `git log --oneline`.
5. **Drive:** cada versão numa pasta `Rotolight_LED_v_NN` (binários — STL/PNG — vão por aqui/GitHub; SVG e .md sobem como texto).
