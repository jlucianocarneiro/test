# Modelos de voz do ESP-SR (comando "Hi ESP" → "Turn lights on/off")

O core `esp32:esp32` 4.0.0 traz as bibliotecas do ESP-SR **2.6.2**, mas não traz
o pacote de modelos `srmodels.bin` que o upload com `PartitionScheme=esp_sr_16`
grava em `0xC10000`. Sem ele o upload falha; com ele incompleto o firmware trava
em `multinet7_quantized.c` (`model_create`) e a placa reinicia em loop.

## Gerar o srmodels.bin (uma vez)
1. Baixar o componente oficial (mesma versão das libs do core):
   `https://components-file.espressif.com/components/espressif/esp-sr/2.6.2/espressif__esp-sr-v2.6.2.zip`
2. Empacotar **os 4 modelos** que o `sdkconfig` do core usa
   (`CONFIG_SR_WN_WN9_HIESP`, `CONFIG_SR_MN_EN_MULTINET7_QUANT`, `CONFIG_SR_VADN_VADNET1_MEDIUM`
   e a pasta `fst`, obrigatória para MultiNet6/7):
   ```bash
   M=<zip extraído>/model
   python3 empacota_srmodels.py srmodels.bin \
     $M/wakenet_model/wn9_hiesp $M/multinet_model/mn7_en \
     $M/multinet_model/fst $M/vadnet_model/vadnet1_medium      # ~3,34 MB
   ```
3. Compilar e copiar o `srmodels.bin` para a pasta de build do sketch antes do upload
   (o hook do core procura em `{build.path}/srmodels.bin`):
   ```bash
   F="esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=cdc,PSRAM=opi,FlashMode=qio,FlashSize=16M,PartitionScheme=esp_sr_16"
   arduino-cli compile --fqbn "$F" firmware/rotolight_s3 --build-path /tmp/rl_build
   cp srmodels.bin /tmp/rl_build/
   arduino-cli upload  --fqbn "$F" -p /dev/ttyACM0 --build-path /tmp/rl_build firmware/rotolight_s3
   ```
`empacota_srmodels.py` reimplementa o formato do `pack_model.py` da Espressif
(cabeçalho: nº de modelos; por modelo nome[32] + nº de arquivos; por arquivo
nome[32] + início + tamanho; depois os dados).
