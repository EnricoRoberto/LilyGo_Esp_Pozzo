# LilyGo_Esp_Pozzo

Firmware per il monitoraggio del livello del pozzo con una scheda **LilyGO
T3-S3** (ESP32-S3 + LoRa SX1262 on-board) e un sensore ultrasonico
**DYP-A02**, programmati con Arduino IDE.

## Hardware

- **LilyGO T3-S3 v1.3** — ESP32-S3FH4R, LoRa SX1262 on-board, display OLED
  SSD1306 128x64 (I2C) già montato
- **Sensore DYP-A02** — ultrasonico impermeabile, UART 9600 baud, range
  20–600 cm, usato per misurare la distanza (livello del pozzo)

## Stato attuale

Cartella `sketch_con_Misuratore_di_distanzaEbleFunzionante/` — sketch
funzionante che:

- legge la distanza dal DYP-A02 via UART2 (pin RX 38)
- mostra stato sensore, distanza, contatori OK/ERR e batteria sul display
  OLED
- trasmette la misura via **BLE advertising in formato BTHome v2** (non
  cifrato), leggibile da Home Assistant o altri scanner BTHome — non usa
  ancora il modulo LoRa

## Prossimi passi (non ancora fatti)

- Invio dati via LoRa/LoRaWAN al posto di (o in aggiunta a) BLE
- Deep sleep tra una misura e l'altra per il risparmio energetico a batteria
- Persistenza/instradamento dei dati verso il progetto Flask del pozzo
  (`ProgettoFlask`, repo separato)

## Sviluppo

Progetto Arduino IDE puro (non PlatformIO). Ogni sketch vive in una cartella
con lo stesso nome del file `.ino`, come richiesto da Arduino IDE.

Vedi `CLAUDE.md` per le convenzioni da seguire quando si lavora con Claude
Code su questo repo.
