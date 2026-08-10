# Istruzioni per Claude Code

Progetto firmware Arduino/ESP32 per il monitoraggio del pozzo (LilyGO T3-S3 +
DYP-A02). Vedi `README.md` per hardware e stato attuale.
Rispondi in italiano. Vai al punto: scrivi codice, non discussioni.

## Regole

- **Un sketch, una cartella.** Arduino IDE richiede che il file `.ino` stia
  in una cartella con lo stesso nome. Non spostare/rinominare l'uno senza
  l'altro.
- **Niente credenziali nel codice.** SSID WiFi, chiavi LoRaWAN (AppEUI/DevEUI/
  AppKey), token: mai hardcoded nei file versionati. Se servono, usare un
  file locale non tracciato (es. `secrets.h` in `.gitignore`) o commenti
  placeholder da compilare a mano.
- **Deep sleep e consumo**: qualsiasi modifica al loop principale deve tenere
  conto del risparmio energetico (vedi skill `esp32-lilygo-lora` per i
  pattern: spegnere WiFi/BLE non usati, mettere in sleep SX1262, disattivare
  il sensore tra una lettura e l'altra).
- **Prima di modifiche che rischiano di rompere una funzionalità già
  testata e funzionante (es. la lettura del sensore o il display): avvisare
  e attendere conferma.**
- Non introdurre PlatformIO o altri toolchain senza chiedere: si lavora con
  Arduino IDE.

## Struttura

- `sketch_con_Misuratore_di_distanzaEbleFunzionante/` — sketch attuale
  (lettura DYP-A02 + display OLED + BLE BTHome)
- `README.md` — panoramica hardware e stato del progetto
- `.gitignore` — esclude build artifact (`.bin`, `.hex`, `.elf`,
  `build/`, `.pio/`)

## Multi-macchina

Il progetto è sincronizzato via GitHub (`EnricoRoberto/LilyGo_Esp_Pozzo`).
Cronologia conversazioni e memoria di Claude Code restano locali al PC e non
viaggiano col repo: questo file e il README sono il contesto che arriva
sull'altra macchina.
