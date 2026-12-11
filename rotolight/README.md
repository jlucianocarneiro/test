# Rotolight LED — barra estroboscópica para parabrisa (viatura descaracterizada)

Projeto modular de barra de luz de emergência com **144 LEDs em fita** (vermelho, azul, branco), presa ao **parafuso do quebra-sol** por braços ajustáveis, **removível sem ferramentas** e com **todas as peças imprimíveis na Bambu Lab A1** (256 × 256 × 256 mm).

Desenho **orgânico**: a frente de cada meia-barra acompanha a curvatura do para-brisa (raio medido no carro, parâmetro `R_vidro`), as arestas e pontas são arredondadas e as peças de fixação têm transições suaves.

Status: **v0.8 em andamento (barra para aprovação).** Barra única ao longo do topo do para-brisa, com a fita **BTF-Lighting WS2812B** (5 V, 144 LED/m, IP65, 1 m; recebida e testada na bancada) numa **câmara fechada encostada no vidro**: aba curta em cima, aba longa embaixo (acompanham a inclinação do para-brisa, `ang_vidro`), barra chata de alumínio 3/4" × 1/8" atrás e duas tampas de ponta. Corte de 23,25 × 52,3 mm (vidro a 30°). Veja `docs/07_barra_v08.md`. A **controladora** (caixa mínima com 3 botões) está parada até a aprovação da barra; o **suporte** vem depois. O limite da mesa da impressora foi deixado de lado nesta etapa. **Os docs 01–05 ainda descrevem a v0.6.**

**Controladora com tela — VALIDADA NA BANCADA (11/12/2026):** uma controladora em **ESP32-S3 com tela touch de 4,0"** (placa LCDwiki **ES3C40P**) foi testada e aprovada com a **barra inteira de 144 LEDs** (1 m). Alimentação do teste: rail **+5 V de uma fonte ATX (250 W)** distribuído por **conectores Wago** com injeção nas duas pontas da fita (os XL6019 ficam como plano alternativo para a versão no carro, que parte do 12 V). Dado em **IO14** ──[~300 Ω]── DIN, **GND comum** pelo metal do USB; cap 1000 µF/16 V na entrada. **Medições:** 144 LEDs no branco (pior caso) ≈ **4,2 A caindo para 3,99 A** ao aquecer, 5 V lido na fonte; fita a **38 °C no meio e 42 °C na ponta** (ao ar livre, seguro, sem dissipador). Para o carro: buck 12→5 V de **~6 A**. Pendente: tensão nos pads do fim da fita (medir na instalação; ≥4,7 V = ok). Brilho uniforme até a ponta (confirmado pelo usuário). Barra guardada após o teste. Interface escura PCDF (brasão), **modos em 3 páginas** (vermelho, azul|vermelho, branco, varredura, giroflex etc.; varredura, varredura dupla e giroflex ajustados na barra de 144 LEDs), faixa animada sob o modo ativo e **comando de voz offline** ("Hi ESP" → "Turn lights on/off", com luz de escuta azul estilo Alexa). Firmware `firmware/rotolight_s3` (`PINO_DADOS=14`, `N_LEDS=144`, `LIMITE_mA=9000`); detalhes em `docs/09_controladora_v08.md` e `docs/10_handoff_sessao_local_s3.md`; modelos de voz em `firmware/voz_esp_sr/LEIAME.md`.

![Controladora](cad/controladora.png)

## Visão geral

```
 [quebra-sol E]                                               [quebra-sol D]
   doca ─ engate ─ braço telescópico ─ adaptador ═[ MEIA-BARRA E ]  (retrovisor)  [ MEIA-BARRA D ]═ adaptador ─ braço ─ engate ─ doca
                                           72 LEDs em fita          72 LEDs em fita
                                                 └── GX16-10 ─┐  ┌─ GX16-10 ──┘
                                                   cabos de 10 vias pelo forro/coluna A
                                                       [ CAIXA DE CONTROLE ] ── acendedor
                                                          (sob o painel)
```

| Módulo | Peças impressas | Função |
|---|---|---|
| **Meia-barra** (×2, espelhadas) | carcaça + junta TPU | 3 fileiras de fita de LED (VM, BR, AZ) atrás de janela de policarbonato; a tampa traseira de alumínio é também o dissipador |
| **Braço** (×2, iguais) | adaptador, braço corrediça, braço fixo, engate, 3 manoplas | Telescópico (passos de 10 mm) + 2 articulações verticais + junta rosácea tipo Hirth (inclinação em passos de 15°, LEDs na horizontal em 0°) |
| **Extensor** (opcional, empilhável) | extensor | Entra entre o braço fixo e a corrediça e alonga o braço em até 80 mm |
| **Doca** (×2, iguais) | doca + pino magnético | Fica no carro, presa pelos **dois** parafusos do suporte do quebra-sol; a barra encaixa e trava com um pino |
| **Controle** (×1, fica no carro) | caixa_controle + tampa_controle | Módulos prontos: Arduino Nano no adaptador de bornes, placa de 12 canais OPMSC12, buck 5 V, diodo ideal LTC4359, TVS 5KP16A, pulsador |

Os módulos se ligam entre si só por parafusos, pinos e encaixes: qualquer um pode ser trocado ou reimpresso sozinho, e a maior peça (a carcaça, 251 mm) cabe na mesa da A1.

## Estrutura

```
rotolight/
├── README.md                      ← este arquivo
├── docs/
│   ├── 01_pesquisa_componentes.md ← pesquisa, decisões, legislação, térmica, links
│   ├── 02_bom.md                  ← lista de materiais com faixas de custo
│   ├── 03_esquema_eletrico.md     ← esquema, mapa de canais, layout dos LEDs
│   ├── 04_instrucoes_montagem.md  ← impressão, montagem, instalação, testes
│   ├── 05_lista_compras_eletronica.md ← eletrônicos com links da Shopee/AliExpress
│   ├── 06_barra_v07.md · 07_barra_v08.md ← barra única com fita WS2812B
│   ├── 08_handoff_prompt.md · 09_controladora_v08.md ← controladora ESP32 + XL6019
│   └── 10_handoff_sessao_local_s3.md ← placa S3 (ES3C40P): pinos, gravação, teste
├── cad/
│   ├── rotolight.scad             ← modelo paramétrico (todas as peças)
│   ├── exportar.sh                ← gera STL + 3MF e confere se cabe na A1
│   ├── exportados/*.3mf           ← peças prontas para o Bambu Studio
│   └── *.png                      ← vistas renderizadas
└── firmware/
    ├── rotolight/rotolight.ino     ← ESP32 DevKit + 3 botões (antes: Arduino Nano)
    ├── rotolight_s3/rotolight_s3.ino ← ESP32-S3 ES3C40P com tela touch: 11 modos + voz
    ├── voz_esp_sr/                 ← empacotador do srmodels.bin (ESP-SR) + passo a passo
    ├── grava_voz/                  ← teste do microfone ES8311 + coleta_voz.py
    ├── voz_kws/                    ← experimento descartado (detector próprio em PT)
    └── detecta_i2c/detecta_i2c.ino ← varredura I²C (acha touch/codec e SDA/SCL)
```

## Gerar as peças

```bash
cd rotolight/cad
./exportar.sh            # requer openscad; a conferência usa python3 + trimesh
```

Parâmetros que dependem do carro (topo do `.scad`): `R_vidro`, `d_parafuso_quebra_sol`, `parafusos_doca`, `L_lingueta`, `L_fixo`, `L_corr`, `angulo_vidro`. Ver doc 04, seção 4.0.

## Números principais

| Item | Valor |
|---|---|
| LEDs | 144 em fita 12 V 2835 de 5 mm (48 VM + 48 AZ + 48 BR), trechos de 100 mm |
| Canais | 12 (4 zonas × 3 cores), ~1 W cada |
| Consumo | pico de ~0,35 A a 12 V (até ~0,6 A a 14,8 V) |
| Proteção | fusível 3 A, diodo ideal LTC4359, TVS 5KP16A, buck 5 V, redução térmica por NTC |
| Caixa de controle | 219 × 115 × 34 mm, separada, sob o painel |
| Meia-barra | 238 × 38 × 19 mm (C × A × P), sem contar o ressalto da junta; frente curva com flecha de ~2,4 mm (R = 3000 mm) |
| Peso | alumínio ≈ 160 g (calculado); **o peso das peças impressas sai do fatiador**: pesar o conjunto na Fase 3 (meta < 500 g) |

## Pendências e riscos conhecidos

1. **Legislação:** a Res. CONTRAN 970/2022 fala em vermelho e azul; o uso de **branco** precisa de validação institucional (doc 01, seção 1.0).
2. **Brilho da fita (v0.6):** ~1 W por canal, sem óptica. O **teste ao sol é eliminatório** (doc 04, seção 4.10). Se faltar brilho, trocar por fita de ≥ 14,4 W/m do mesmo tamanho.
3. **Térmica e resina:** a fita IP65 pode amarelar no calor do para-brisa. O firmware reduz o brilho pelo NTC; medir no teste ao sol.
4. **PETG a 80 °C:** está no limite. Versão final em ASA, se a A1 imprimir sem empenar.
5. **Módulos sem furação conhecida:** os anúncios não informam os furos. A caixa usa bolsos + VHB + abraçadeira; **medir as placas** e corrigir `modulos` no `.scad` antes de imprimir a caixa.
6. **Anúncios não verificados:** os links da Shopee e do AliExpress não puderam ser abertos deste ambiente (doc 05). Conferir variante, preço e ficha antes de comprar, principalmente a variante "PNP input / NPN output" da OPMSC12.
7. **Medidas do veículo** (parafusos do quebra-sol, airbag de cortina, caminho do cabo, lugar da caixa) ainda não conferidas num carro real.
8. Firmware testado **só em simulação no PC**; falta gravar e testar no Nano com a OPMSC12 (PWM de 250 Hz nos níveis 12,5 % e 31 %).
9. **Peso acima da meta:** a auditoria estimou ~570–700 g (barra + braços, sem cabo), contra a meta de 500 g. Decisão do usuário: aceitar por enquanto. A caixa, que saiu da barra, alivia o braço.
10. **Resistência da fixação:** braço reforçado na v0.6 (seções de pé, língua 16 × 11, abas de 10 mm). **Decisão:** imprimir em PETG e testar (vibração, buraco, queda); a peça que falhar troca de material (alumínio ou PETG-CF).
