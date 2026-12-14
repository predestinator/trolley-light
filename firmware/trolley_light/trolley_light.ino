// Trolley-light firmware for an ESP32-C3 SuperMini.
//
// Wiring (see docs/wiring.md):
//   HLK-LD2451 radar TX -> GPIO4, RX <- GPIO5, 5 V from the boost board
//   LDR + 10k divider    -> GPIO0
//   Battery via 100k/100k divider -> GPIO1
//   LED bar MOSFET gate  -> GPIO6
//   Radar power MOSFET   -> GPIO7 (radar only runs after dusk)
//
// Board: esp32:esp32:esp32c3. Library: NimBLE-Arduino 2.x.

#include <NimBLEDevice.h>
#include <Preferences.h>

#include "trolley.h"

static const int PIN_RADAR_RX = 4;
static const int PIN_RADAR_TX = 5;
static const int PIN_LDR = 0;
static const int PIN_BATT = 1;
static const int PIN_LED = 6;
static const int PIN_RADAR_PWR = 7;

// Printed on the kit's sticker and registered at the factory gate.
static const uint32_t TROLLEY_ID = 1001;

static trolley::RadarParser parser;
static trolley::Lamp lamp;
static Preferences prefs;
static NimBLEAdvertising* adv;
static uint16_t saved_nights = 0;

static uint16_t battery_mv() {
  return analogReadMilliVolts(PIN_BATT) * 2;  // 1:2 divider
}

static void advertise(uint16_t batt_mv) {
  trolley::Beacon b{TROLLEY_ID, batt_mv, lamp.last_night_ok, batt_mv < 3400,
                    lamp.nights_lit, lamp.strobes_last_night};
  uint8_t mfg[2 + trolley::kBeaconLen] = {0xFF, 0xFF};  // 0xFFFF: test company ID
  trolley::encode(b, mfg + 2);

  NimBLEAdvertisementData data;
  data.setName("TL");
  data.setManufacturerData(mfg, sizeof(mfg));
  adv->setAdvertisementData(data);
}

void setup() {
  Serial.begin(115200);
  Serial1.begin(115200, SERIAL_8N1, PIN_RADAR_RX, PIN_RADAR_TX);
  analogReadResolution(10);  // the LDR thresholds in trolley.h are 10-bit counts
  ledcAttach(PIN_LED, 2000, 8);
  pinMode(PIN_RADAR_PWR, OUTPUT);

  prefs.begin("trolley", false);
  lamp.nights_lit = saved_nights = prefs.getUShort("nights", 0);

  NimBLEDevice::init("TL");
  adv = NimBLEDevice::getAdvertising();
  advertise(battery_mv());
  adv->start();
}

void loop() {
  static uint32_t last_adv = 0;
  bool got_frame = false;
  while (Serial1.available()) got_frame = parser.feed(Serial1.read()) || got_frame;

  uint32_t now = millis();
  uint16_t batt = battery_mv();
  lamp.update(now, analogRead(PIN_LDR), batt, got_frame ? &parser.report() : nullptr);
  ledcWrite(PIN_LED, lamp.duty(now));
  digitalWrite(PIN_RADAR_PWR, lamp.dark() ? HIGH : LOW);

  if (lamp.nights_lit != saved_nights) {
    prefs.putUShort("nights", lamp.nights_lit);
    saved_nights = lamp.nights_lit;
  }
  if (now - last_adv > 10000) {
    advertise(batt);
    last_adv = now;
  }
  delay(5);
}
