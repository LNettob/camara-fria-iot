# Câmara fria IoT

Firmware e ferramentas do meu TCC em Engenharia Elétrica (FEELT/UFU): monitoramento de câmara frigorífica com ESP32, detecção de abertura de porta e previsão de falha do compressor.

Hardware: ESP32 DevKit, 2 sensores SHT40 ligados por um multiplexador TCA9548A (os dois têm o mesmo endereço I²C) e um LDR para saber se a porta está aberta.

O firmware lê os sensores a cada 30 s, filtra com média móvel exponencial, calcula a velocidade de aquecimento e a RUL (tempo até passar do limite do produto) e separa abertura de porta de falha de compressor. Os dados vão por MQTT (broker e ThingSpeak), para uma planilha no Google Sheets e os alertas chegam pelo Telegram. Tem também uma página local com status e atualização por OTA.

## Pastas

```
include/       config.h (pinos, perfil do produto, limites e tempos) e secrets.example.h
src/           firmware (PlatformIO, framework Arduino)
docs/          apps_script.gs, script da planilha do Google Sheets
tools/         scripts Python para gravar e analisar os ensaios
*.bat          atalhos no Windows para gravar e analisar um ensaio
```

## Como compilar

1. Instale o VS Code com a extensão PlatformIO.
2. Copie `include/secrets.example.h` para `include/secrets.h` e preencha (Wi-Fi não entra aqui, é configurado pelo portal na primeira vez).
3. No `platformio.ini`, ajuste a porta COM do ambiente `usb` e a senha `SENHA_OTA` do ambiente `ota`.
4. Escolha o produto em `PERFIL_PRODUTO` no `config.h`.

```
pio run -e usb -t upload        # primeira gravação, pelo cabo
pio device monitor              # serial em 115200
pio run -e ota -t upload        # depois, pelo Wi-Fi
pio run -e energia -t upload    # versão reduzida com deep sleep, só para medir consumo
```

Sem rede salva o ESP32 abre o AP `CamaraFria-Setup`. Segurar o botão BOOT por 3 s apaga o Wi-Fi salvo.

## Ligações

| Componente | ESP32 |
|---|---|
| TCA9548A SDA / SCL | GPIO21 / GPIO22 (pull-up de 4,7 kΩ) |
| TCA9548A A0, A1, A2 | GND (endereço 0x70) |
| SHT40 S1 / S2 | canais 0 e 1 do TCA9548A |
| LDR | 3V3 → LDR → GPIO34 → 10 kΩ → GND |
| Alimentação | 5 V no VIN ou USB |

## Ensaios

`iniciar_gravacao.bat` grava a telemetria MQTT num CSV (`tools/logger_mqtt.py`, ajuste o tópico antes). `analisar_ensaio.bat` roda a matriz de decisão (precisa de um `anotacoes.csv` com os eventos reais) e a comparação entre previsto e medido. As dependências estão em `tools/requirements.txt`.

## Observações

O broker usado nos testes é público e sem TLS, serve só para o protótipo. As requisições HTTPS usam `setInsecure()`. Para uso real o certo é broker com usuário/senha e TLS e validar o certificado.
