# Rotolight LED — Registro de versões (CHANGELOG)

Histórico das atualizações do projeto. Cada versão da **barra** recebe uma tag Git `vMAJOR.MINOR` e uma pasta própria no Drive (`Rotolight_LED_v_NN`).

Formato (mantido daqui pra frente): `Adicionado · Alterado · Corrigido · Removido`, do mais novo para o mais antigo.

---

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
