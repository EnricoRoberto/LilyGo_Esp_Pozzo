# LilyGo_Esp_Pozzo

Firmware per il monitoraggio del livello del pozzo con una scheda **LilyGO
T3-S3** (ESP32-S3 + LoRa SX1262 on-board) e un sensore ultrasonico
**DYP-A02**, programmati con Arduino IDE.

## Hardware

- **LilyGO T3-S3 v1.3** — ESP32-S3FH4R, LoRa SX1262 on-board, display OLED
  SSD1306 128x64 (I2C) già montato
- **Sensore DYP-A02** — ultrasonico impermeabile, UART 9600 baud, range
  20–600 cm, usato per misurare la distanza (livello del pozzo).
  Funziona in **modalità controllata**: da solo non misura, serve un pin di
  trigger. Sul T3-S3 è il **GPIO41**; il dato torna sul RX (GPIO38).

## Stato attuale

Cartella `sketch_con_Misuratore_di_distanzaEbleFunzionante/` — sketch che:

- legge la distanza dal DYP-A02 via UART2 (pin RX 38)
- mostra stato sensore, distanza, contatori OK/ERR e batteria sul display OLED
- trasmette la misura via **BLE advertising in formato BTHome v2** (non
  cifrato) — non usa ancora il modulo LoRa

> ⚠️ **Questo file potrebbe non essere il firmware realmente caricato sulla
> scheda.** Nel sorgente l'advertising BLE parte ad ogni giro di `loop()`
> (~5-8 volte al secondo), mentre sul dispositivo si osserva un invio circa
> ogni minuto. Il `.ino` corretto va recuperato prima di modificare
> qualsiasi cosa. Nota: dalla scheda si può estrarre solo il binario
> (`esptool read_flash`), mai il sorgente C++.

## Architettura prevista

Al pozzo **non arriva il WiFi**: è il vincolo che determina tutto il resto.

```
  POZZO (no WiFi)                          CASA (WiFi)
  ┌──────────────────┐                  ┌──────────────────┐
  │ T3-S3 + DYP-A02  │ ──── LoRa ────►  │ T3-S3 "gateway"  │ ──► Flask
  │ deep sleep       │                  │ sempre alimentato│ ◄──
  │ a batteria       │ ◄─── config ──── │ WiFi + LoRa      │
  └──────────────────┘                  └──────────────────┘
```

Il nodo nel pozzo non vede mai il WiFi: il gateway di casa fa da ponte verso
il Flask del pozzo (repo separato `ProgettoFlask`).

**È LoRa raw punto-punto, non LoRaWAN.** Due alternative valutate e scartate:

- **Shelly LoRa Add-on** — non è LoRaWAN ma LoRa punto-punto proprietario
  (protocollo SheLR). I parametri PHY sono documentati (EU868, 865 MHz,
  BW 125 kHz, SF7, CR 4:5) ma il **sync word non è documentato né
  configurabile**, e non risulta che nessuno l'abbia ricavato: interoperare
  richiederebbe di indovinarlo sperimentalmente tra `0x12` e `0x34`.
- **LoRaWAN vero** — richiederebbe gateway, network server e stack completo,
  sproporzionato per un singolo sensore.

Con due schede proprie si controllano entrambi i lati e il problema del sync
word sparisce.

## Piano di lavoro

1. **Recuperare il software reale dalla scheda** — prerequisito di tutto
2. Correggere i bug noti dello sketch (sotto)
3. Deep sleep con risveglio temporizzato (default ipotizzato: 30 minuti)
4. LoRa: nodo al pozzo + gateway di casa
5. Configurazione remota via downlink LoRa (flag "resta sveglio" +
   intervallo di risveglio, impostabili dalla pagina Flask)
6. BLE limitato alla sola modalità sveglia, per diagnostica sul posto

## Vincoli di progetto

Decisioni prese in fase di design, da non perdere per strada:

- **Finestra RX.** Il nodo è raggiungibile solo per ~2,5 s subito dopo la
  propria trasmissione. Il gateway deve quindi tenere la configurazione già
  in cache e rispondere **prima** di fare il POST a Flask. Il costo
  energetico della finestra è trascurabile (SX1262 in RX ~5 mA).
- **Cadenza dei controlli calcolata, non fissa.** `n = 3600 / sleep_seconds`
  (con 30 min dà 2), così la cadenza oraria resta valida anche cambiando
  l'intervallo da remoto.
- **Validazione obbligatoria lato nodo** (clamp 60 s – 6 h). Un valore
  assurdo ricevuto da remoto renderebbe il nodo fisicamente irraggiungibile
  dentro il pozzo.
- **Persistenza a due livelli.** `RTC_DATA_ATTR` sopravvive al deep sleep ma
  non allo spegnimento: mirror su NVS, scritto solo quando il valore cambia
  davvero (la flash ha cicli di scrittura finiti).
- **Fail-safe sempre verso "dormi"**, mai "resta sveglio", più un salvagente
  `AWAKE_MAX_MS` (~30 min) che forza il ritorno al sonno.
- **Portata.** Partire da SF7; salire a SF9/SF10 solo se RSSI/SNR misurati
  sul gateway risultano al limite.

## Bug noti

Da riverificare sul sorgente corretto una volta recuperato.

1. **Display fermo in caso di errore.** Il redraw avviene solo se cambia la
   distanza; in timeout `lastDistance` resta invariata, quindi lo schermo
   continua a mostrare `[ OK ]` e i vecchi contatori anche a sensore staccato.
2. **Riga in basso in overflow.** Massimo 21 caratteri a font size 1;
   `readCount` cresce di ~6/s e dopo ~20 minuti spinge `BAT:` fuori schermo.
3. **Errori di checksum non contati.** `errorCount++` sta solo nel ramo
   timeout; `STATE_CHECKSUM_ERR` è dichiarato ma mai usato.
4. **Object ID BTHome probabilmente sbagliato.** Usa `0x50` per la distanza,
   ma in BTHome v2 `0x50` è *timestamp*: la distanza in mm è `0x40`.
5. **Sospetto memory leak BLE.** `addServiceUUID("181A")` richiamato ad ogni
   advertising invece che una volta sola in `setup()`.
6. **Blocco da 10 secondi.** Se il sensore si scollega, ogni giro di loop si
   pianta per 10 s con display e BLE fermi.
7. **Trigger GPIO41 senza impulso.** GPIO41 è il pin di trigger del DYP-A02
   (il sensore in modalità controllata non misura da solo). Il codice però
   non genera mai un fronte: mette LOW ad ogni lettura e riporta HIGH solo
   nel ramo di timeout, quindi dopo la prima lettura riuscita resta LOW per
   sempre. Col trigger inchiodato basso il modulo passa in misura continua —
   da qui i ~6 campioni/s. Funziona, ma è esattamente il contrario di quel
   che serve a batteria: va sostituito con un impulso (HIGH a riposo → LOW
   per la durata prevista dal datasheet → HIGH), una misura per risveglio.

8. **`while(true)` se l'OLED non inizializza.** Un I2C che non risponde
   blocca il nodo fino al reset manuale: inaccettabile dentro il pozzo, deve
   proseguire senza display.
9. **`lastReadTime` scritta e mai letta.** Resto di un watchdog mai
   implementato.

**Batteria.** A carica completa (LED di bordo blu) il display mostra al
massimo **83%**: ~4,0 V calcolati contro 4,2 V reali. Causa probabile:
impedenza del partitore (~50 kΩ) troppo alta per il sample-and-hold dell'ADC,
sommata al fondo scala nominale 3,3 V non calibrato. Rimedio:
`analogReadMilliVolts()` con media di 16 campioni, e curva di scarica LiPo al
posto della mappatura lineare 3,0–4,2 V.

## Sviluppo

Progetto Arduino IDE puro (non PlatformIO). Ogni sketch vive in una cartella
con lo stesso nome del file `.ino`, come richiesto da Arduino IDE.

Vedi `CLAUDE.md` per le convenzioni da seguire quando si lavora con Claude
Code su questo repo.
