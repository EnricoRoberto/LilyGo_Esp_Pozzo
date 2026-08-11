#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#define SCREEN_WIDTH  128
#define SCREEN_HEIGHT 64
#define OLED_RESET    -1
#define OLED_SDA      18
#define OLED_SCL      17
#define I2C_ADDRESS   0x3C

#define SENSOR_RX     38
#define SENSOR_BAUD   9600

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);
HardwareSerial sensorSerial(2);

enum SensorState {
  STATE_INIT,
  STATE_OK,
  STATE_TIMEOUT,
  STATE_CHECKSUM_ERR
};

SensorState sensorState = STATE_INIT;
uint16_t lastDistance    = 0;
uint32_t readCount       = 0;
uint32_t errorCount      = 0;
uint32_t lastReadTime    = 0;
uint16_t lastDisplayedDistance = 0xFFFF;  // ← aggiungi qui

uint16_t readDYPA02() {
  // svuota buffer
  while (sensorSerial.available()) sensorSerial.read();

  digitalWrite(41, LOW);  // ← QUI, GPIO41 a massa prima di iniziare la lettura

  unsigned long t = millis();
  uint8_t buf[4];
  uint8_t idx = 0;

  while (millis() - t < 5000) {
    if (sensorSerial.available()) {
      uint8_t b = sensorSerial.read();
      Serial.print("BYTE: 0x");
      if (b < 0x10) Serial.print("0");
      Serial.println(b, HEX);

      if (idx == 0 && b != 0xFF) continue; // aspetta start
      buf[idx++] = b;

      if (idx == 4) {
        uint16_t dist = (buf[1] << 8) | buf[2];
        uint8_t checksum = (0xFF + buf[1] + buf[2]) & 0xFF;
        Serial.print("PACCHETTO dist=");
        Serial.print(dist);
        Serial.print(" chk_ok=");
        Serial.println(checksum == buf[3] ? "SI" : "NO");

        if (dist >= 20 && dist <= 4500) {
          sensorState = STATE_OK;
          return dist;
        }
        idx = 0; // reset e riprova
      }
    }
  }
  sensorState = STATE_TIMEOUT;
  errorCount++;
  digitalWrite(41, HIGH);
  return 0;
}

void printDebug() {
  Serial.print("[stato] ");
  switch (sensorState) {
    case STATE_INIT:         Serial.print("INIT");         break;
    case STATE_OK:           Serial.print("OK");           break;
    case STATE_TIMEOUT:      Serial.print("TIMEOUT");      break;
    case STATE_CHECKSUM_ERR: Serial.print("CHECKSUM_ERR"); break;
  }
  Serial.println();

  Serial.print("[distanza_mm] ");
  Serial.println(lastDistance);

  Serial.print("[distanza_cm] ");
  Serial.println(lastDistance / 10.0, 1);

  Serial.print("[reads_ok] ");
  Serial.println(readCount);

  Serial.print("[errors] ");
  Serial.println(errorCount);

  Serial.print("[uptime_ms] ");
  Serial.println(millis());

  Serial.println("---");
}

void updateDisplay() {
  display.clearDisplay();

  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);
  display.print("DYP-A02 ");
  switch (sensorState) {
    case STATE_INIT:         display.print("[INIT]"); break;
    case STATE_OK:           display.print("[ OK ]"); break;
    case STATE_TIMEOUT:      display.print("[TOUT]"); break;
    case STATE_CHECKSUM_ERR: display.print("[ERR ]"); break;
  }

  display.drawFastHLine(0, 10, SCREEN_WIDTH, SSD1306_WHITE);

  display.setCursor(0, 14);
  if (sensorState == STATE_OK) {
    display.setTextSize(3);

      display.print(lastDistance / 10);
      display.setTextSize(1);
      display.setCursor(display.getCursorX(), 30);
      display.print(" cm");


/*
    if (lastDistance >= 1000) {
      display.print(lastDistance / 10);
      display.setTextSize(1);
      display.setCursor(display.getCursorX(), 30);
      display.print(" cm");
    } else {
      display.print(lastDistance);
      display.setTextSize(1);
      display.setCursor(display.getCursorX(), 30);
      display.print(" mm");
    }
*/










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

  if (lastReadTime > 0) {
    uint32_t age = (millis() - lastReadTime) / 1000;
    display.setCursor(90, 54);
    display.print(age);
    display.print("s");
  }

  display.display();
}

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

  Serial.println("[INFO] Setup completato. UART2 RX=GPIO38");
}

void loop() {
  uint16_t dist = readDYPA02();

  if (sensorState == STATE_OK) {
    lastDistance = dist;
    lastReadTime = millis();
    readCount++;
  }

  printDebug();

  // aggiorna display solo se il valore è cambiato
  if (lastDistance != lastDisplayedDistance) {
    lastDisplayedDistance = lastDistance;
    updateDisplay();
  }
  delay(100);
}
