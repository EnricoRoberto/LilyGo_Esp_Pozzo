#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <BLEDevice.h>
#include <BLEAdvertising.h>

#define SCREEN_WIDTH  128
#define SCREEN_HEIGHT 64
#define OLED_RESET    -1
#define OLED_SDA      18
#define OLED_SCL      17
#define I2C_ADDRESS   0x3C

#define SENSOR_RX     38
#define SENSOR_BAUD   9600
#define BAT_ADC_PIN   1

// Debug su seriale: 0 = silenzioso, 1 = riepilogo per ciclo,
// 2 = riepilogo + dump dei byte grezzi ricevuti dal sensore
#define DEBUG_SERIAL  1

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);
HardwareSerial sensorSerial(2);

enum SensorState { STATE_INIT, STATE_OK, STATE_TIMEOUT, STATE_CHECKSUM_ERR };
SensorState sensorState      = STATE_INIT;
uint16_t lastDistance        = 0;
uint32_t readCount           = 0;
uint32_t errorCount          = 0;
uint32_t lastReadTime        = 0;
uint16_t lastDisplayedDistance = 0xFFFF;
SensorState lastDisplayedState = STATE_INIT;

// ── BTHome ──────────────────────────────────────────────────────────────────
// Formato BTHome v2 (non encrypted)
// UUID servizio: 0xFCD2
// Payload: [device info byte] [obj_id] [value bytes] ...
//
// Object IDs usati:
//   0x01 → battery (uint8, %)
//   0x50 → distance (uint16 LE, mm)

void advertiseBTHome(uint16_t distance_mm, uint8_t battery_pct) {
  uint8_t payload[] = {
    0x40,
    0x01, battery_pct,
    0x50, (uint8_t)(distance_mm & 0xFF), (uint8_t)((distance_mm >> 8) & 0xFF)
  };

  // UUID field
  uint8_t uuidRaw[] = { 0x03, 0x03, 0xD2, 0xFC };
  String uuidField((char*)uuidRaw, sizeof(uuidRaw));

  // Service Data field
  uint8_t svcHdr[] = { (uint8_t)(3 + sizeof(payload)), 0x16, 0xD2, 0xFC };
  String svcData((char*)svcHdr, sizeof(svcHdr));
  svcData += String((char*)payload, sizeof(payload));

  BLEAdvertisementData advData;
  advData.addData(uuidField);
  advData.addData(svcData);

  BLEAdvertisementData scanResp;
  scanResp.setName("DYP-A02");

  BLEAdvertising* adv = BLEDevice::getAdvertising();
  adv->stop();
  adv->setAdvertisementData(advData);
  adv->setScanResponseData(scanResp);
  //adv->setAdvertisementType(ADV_NON_CONNECTABLE_UNDIRECTED);
  adv->addServiceUUID("181A");
  adv->start();
}

// ── Batteria ─────────────────────────────────────────────────────────────────
uint8_t readBatteryPercent() {
  analogReadResolution(12);
  int raw = analogRead(BAT_ADC_PIN);
  float volt = (raw / 4095.0f) * 3.3f * 2.0f; // partitore x2
  // LiPo: 4.2V = 100%, 3.0V = 0%
  float pct = (volt - 3.0f) / (4.2f - 3.0f) * 100.0f;
  if (pct > 100.0f) pct = 100.0f;
  if (pct < 0.0f)   pct = 0.0f;
  return (uint8_t)pct;
}

// ── Sensore ──────────────────────────────────────────────────────────────────
uint16_t readDYPA02() {
  while (sensorSerial.available()) sensorSerial.read();
  digitalWrite(41, LOW);

  unsigned long t = millis();
  uint8_t buf[4];
  uint8_t idx = 0;

  while (millis() - t < 10000) {
    if (sensorSerial.available()) {
      uint8_t b = sensorSerial.read();
#if DEBUG_SERIAL >= 2
      Serial.print("BYTE: 0x");
      if (b < 0x10) Serial.print("0");
      Serial.println(b, HEX);
#endif
      if (idx == 0 && b != 0xFF) continue;
      buf[idx++] = b;
      if (idx == 4) {
        uint16_t dist = (buf[1] << 8) | buf[2];
        uint8_t checksum = (0xFF + buf[1] + buf[2]) & 0xFF;
#if DEBUG_SERIAL >= 2
        Serial.print("PACCHETTO dist=");
        Serial.print(dist);
        Serial.print(" chk_ok=");
        Serial.println(checksum == buf[3] ? "SI" : "NO");
#endif
        if (checksum == buf[3] && dist >= 20 && dist <= 4500) {
          sensorState = STATE_OK;
          return dist;
        }
        idx = 0;
      }
    }
  }
  sensorState = STATE_TIMEOUT;
  errorCount++;
  digitalWrite(41, HIGH);
  return 0;
}

// ── Debug seriale ────────────────────────────────────────────────────────────
void printDebug(uint8_t bat_pct) {
#if DEBUG_SERIAL >= 1
  Serial.print("[stato] ");
  switch (sensorState) {
    case STATE_INIT:         Serial.println("INIT");         break;
    case STATE_OK:           Serial.println("OK");           break;
    case STATE_TIMEOUT:      Serial.println("TIMEOUT");      break;
    case STATE_CHECKSUM_ERR: Serial.println("CHECKSUM_ERR"); break;
  }

  Serial.print("[distanza_mm] ");
  Serial.println(lastDistance);

  Serial.print("[distanza_cm] ");
  Serial.println(lastDistance / 10.0, 1);

  Serial.print("[reads_ok] ");
  Serial.println(readCount);

  Serial.print("[errors] ");
  Serial.println(errorCount);

  Serial.print("[batteria_pct] ");
  Serial.println(bat_pct);

  Serial.print("[uptime_ms] ");
  Serial.println(millis());

  Serial.println("---");
#else
  (void)bat_pct;
#endif
}

// ── Display ──────────────────────────────────────────────────────────────────
void updateDisplay(uint8_t bat_pct) {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);
  display.print("DYP-A02 ");
  switch (sensorState) {
    case STATE_OK:      display.print("[ OK ]"); break;
    case STATE_TIMEOUT: display.print("[TOUT]"); break;
    default:            display.print("[INIT]"); break;
  }

  // eta dell'ultima lettura valida, in alto a destra
  if (lastReadTime > 0) {
    uint32_t age = (millis() - lastReadTime) / 1000;
    display.setCursor(98, 0);
    display.print(age);
    display.print("s");
  }

  display.drawFastHLine(0, 10, SCREEN_WIDTH, SSD1306_WHITE);

  display.setCursor(0, 14);
  if (sensorState == STATE_OK) {
    display.setTextSize(3);
    display.print(lastDistance / 10);
    display.setTextSize(1);
    display.setCursor(display.getCursorX(), 30);
    display.print(" cm");
  } else {
    display.setTextSize(2);
    display.print("---");
  }

  display.setTextSize(1);
  display.setCursor(0, 54);
  display.print("OK:");
  display.print(readCount);
  display.print(" ERR:");
  display.print(errorCount);
  display.print(" BAT:");
  display.print(bat_pct);
  display.print("%");

  display.display();
}

// ── Setup / Loop ─────────────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  delay(2000);

  Wire.begin(OLED_SDA, OLED_SCL);
  if (!display.begin(SSD1306_SWITCHCAPVCC, I2C_ADDRESS)) {
    Serial.println("[ERROR] SSD1306 init failed!");
    while (true);
  }

  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);
  display.println("Inizializzazione...");
  display.display();

  pinMode(41, OUTPUT);
  sensorSerial.begin(SENSOR_BAUD, SERIAL_8N1, SENSOR_RX, -1);
  delay(100);

BLEDevice::init("DYP-A02");
BLEServer* pServer = BLEDevice::createServer();
// servizio dummy per renderlo connettibile
BLEService* pService = pServer->createService("181A"); // Environmental Sensing
pService->start();

  Serial.println("[INFO] Setup completato.");
}

void loop() {
  uint16_t dist = readDYPA02();

  if (sensorState == STATE_OK) {
    lastDistance = dist;
    lastReadTime = millis();
    readCount++;
  }

  uint8_t bat = readBatteryPercent();

  // Aggiorna BLE advertising ad ogni ciclo (payload cambia)
  advertiseBTHome(lastDistance, bat);

  printDebug(bat);

  // Aggiorna display se la distanza o lo stato del sensore sono cambiati
  if (lastDistance != lastDisplayedDistance || sensorState != lastDisplayedState) {
    lastDisplayedDistance = lastDistance;
    lastDisplayedState    = sensorState;
    updateDisplay(bat);
  }

  delay(100);
}
