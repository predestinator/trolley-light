// Lamp logic for Trolley-light. Plain C++17, no Arduino headers, so the
// same code runs on the ESP32 and in the host tests.
#pragma once
#include <cstddef>
#include <cstdint>

namespace trolley {

// One target from an HLK-LD2451 report frame.
struct Target {
  int8_t angle_deg;
  uint8_t distance_m;
  bool toward;  // true when the vehicle is closing on us
  uint8_t speed_kmh;  // closing speed, measured from the moving trolley
  uint8_t snr;
};

struct Report {
  uint8_t count = 0;
  bool alarm = false;
  Target targets[8] = {};
};

// Byte-at-a-time parser for LD2451 report frames:
//   F4 F3 F2 F1 | len (2, LE) | count alarm {angle dist dir speed snr}* | F8 F7 F6 F5
// Layout taken from the ESPHome LD2451 component (WizBangCrash/esphome-ld2451),
// which follows the Hi-Link serial protocol PDF. Check against a real module.
class RadarParser {
 public:
  // Returns true when a complete report has been parsed into report().
  bool feed(uint8_t b);
  const Report& report() const { return report_; }

 private:
  enum State { HEADER, LEN_LO, LEN_HI, PAYLOAD, FOOTER };
  State state_ = HEADER;
  uint8_t matched_ = 0;
  uint16_t len_ = 0;
  uint16_t pos_ = 0;
  uint8_t buf_[2 + 8 * 5] = {};
  Report report_;
  void reset() { state_ = HEADER; matched_ = 0; }
  void decode();
};

struct Config {
  uint16_t ldr_dark = 300;   // ADC counts; below this it is night
  uint16_t ldr_light = 450;  // above this it is day again (hysteresis)
  uint8_t max_trigger_m = 80;
  uint8_t min_closing_kmh = 15;  // ignores cycles and people walking past
  float max_ttc_s = 6.0f;        // strobe when impact is this close in time
  uint32_t hold_ms = 3000;       // keep strobing after the target is gone
  uint16_t batt_dim_cutoff_mv = 3400;  // below this, drop the steady glow
  uint16_t batt_off_mv = 3150;         // below this, everything off
  uint32_t lit_night_ms = 4UL * 3600 * 1000;
  uint8_t dim_duty = 40;  // of 255
};

enum class Mode { Off, Dim, Strobe };

// True if this target should set off the strobe.
bool is_threat(const Target& t, const Config& c);

class Lamp {
 public:
  explicit Lamp(const Config& c = Config()) : cfg_(c) {}

  // Call every loop. report may be null when no new frame arrived.
  Mode update(uint32_t now_ms, uint16_t ldr, uint16_t batt_mv, const Report* report);

  // PWM duty (0..255) for the LED driver at this moment.
  uint8_t duty(uint32_t now_ms) const;

  Mode mode() const { return mode_; }
  bool dark() const { return dark_; }

  // Night bookkeeping, published in the beacon.
  uint16_t nights_lit = 0;
  bool last_night_ok = false;
  uint8_t strobes_last_night = 0;

 private:
  Config cfg_;
  Mode mode_ = Mode::Off;
  bool dark_ = false;
  uint32_t last_threat_ms_ = 0;
  bool had_threat_ = false;
  uint32_t last_ms_ = 0;
  uint32_t lit_ms_ = 0;
  uint8_t strobes_ = 0;
  void end_night();
};

// Bluetooth advert payload read by the weighbridge phone.
struct Beacon {
  uint32_t trolley_id;
  uint16_t batt_mv;
  bool last_night_ok;
  bool low_batt;
  uint16_t nights_lit;
  uint8_t strobes_last_night;
};

constexpr size_t kBeaconLen = 11;
constexpr uint8_t kBeaconVersion = 1;

void encode(const Beacon& b, uint8_t out[kBeaconLen]);
bool decode(const uint8_t in[kBeaconLen], Beacon* b);
uint8_t crc8(const uint8_t* data, size_t len);

}  // namespace trolley
