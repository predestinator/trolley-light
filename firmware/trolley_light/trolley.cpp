#include "trolley.h"

namespace trolley {

static const uint8_t kHeader[4] = {0xF4, 0xF3, 0xF2, 0xF1};
static const uint8_t kFooter[4] = {0xF8, 0xF7, 0xF6, 0xF5};

bool RadarParser::feed(uint8_t b) {
  switch (state_) {
    case HEADER:
      if (b == kHeader[matched_]) {
        if (++matched_ == 4) { state_ = LEN_LO; matched_ = 0; }
      } else {
        matched_ = (b == kHeader[0]) ? 1 : 0;
      }
      return false;
    case LEN_LO:
      len_ = b;
      state_ = LEN_HI;
      return false;
    case LEN_HI:
      len_ |= uint16_t(b) << 8;
      pos_ = 0;
      if (len_ > sizeof(buf_) || (len_ != 0 && (len_ < 2 || (len_ - 2) % 5 != 0))) {
        reset();
      } else {
        state_ = len_ ? PAYLOAD : FOOTER;
      }
      return false;
    case PAYLOAD:
      buf_[pos_++] = b;
      if (pos_ == len_) state_ = FOOTER;
      return false;
    case FOOTER:
      if (b != kFooter[matched_]) { reset(); return false; }
      if (++matched_ < 4) return false;
      decode();
      reset();
      return true;
  }
  return false;
}

void RadarParser::decode() {
  report_ = Report();
  if (len_ == 0) return;
  uint8_t n = (len_ - 2) / 5;
  if (buf_[0] < n) n = buf_[0];
  report_.count = n;
  report_.alarm = buf_[1] != 0;
  for (uint8_t i = 0; i < n; i++) {
    const uint8_t* p = buf_ + 2 + i * 5;
    report_.targets[i] = {int8_t(int(p[0]) - 0x80), p[1], p[2] == 1, p[3], p[4]};
  }
}

bool is_threat(const Target& t, const Config& c) {
  if (!t.toward || t.speed_kmh < c.min_closing_kmh) return false;
  if (t.distance_m <= c.max_trigger_m) return true;
  float ttc = t.distance_m / (t.speed_kmh / 3.6f);
  return ttc <= c.max_ttc_s;
}

Mode Lamp::update(uint32_t now_ms, uint16_t ldr, uint16_t batt_mv, const Report* report) {
  uint32_t dt = last_ms_ ? now_ms - last_ms_ : 0;
  last_ms_ = now_ms;

  if (dark_ && mode_ != Mode::Off) lit_ms_ += dt;

  if (!dark_ && ldr < cfg_.ldr_dark) {
    dark_ = true;
    lit_ms_ = 0;
    strobes_ = 0;
  } else if (dark_ && ldr > cfg_.ldr_light) {
    dark_ = false;
    end_night();
  }

  if (report) {
    for (uint8_t i = 0; i < report->count; i++) {
      if (is_threat(report->targets[i], cfg_)) {
        if (mode_ != Mode::Strobe && strobes_ < 255) strobes_++;
        last_threat_ms_ = now_ms;
        had_threat_ = true;
        break;
      }
    }
  }
  bool threat = had_threat_ && now_ms - last_threat_ms_ < cfg_.hold_ms;

  if (!dark_ || batt_mv < cfg_.batt_off_mv) {
    mode_ = Mode::Off;
  } else if (threat) {
    mode_ = Mode::Strobe;  // strobe survives a weak battery; it is the part that saves lives
  } else if (batt_mv >= cfg_.batt_dim_cutoff_mv) {
    mode_ = Mode::Dim;
  } else {
    mode_ = Mode::Off;
  }
  return mode_;
}

void Lamp::end_night() {
  last_night_ok = lit_ms_ >= cfg_.lit_night_ms;
  if (last_night_ok) nights_lit++;
  strobes_last_night = strobes_;
}

uint8_t Lamp::duty(uint32_t now_ms) const {
  switch (mode_) {
    case Mode::Off: return 0;
    case Mode::Dim: return cfg_.dim_duty;
    case Mode::Strobe: {
      // three 60 ms flashes, then a pause; 1 s cycle
      uint32_t t = now_ms % 1000;
      bool on = t < 60 || (t >= 150 && t < 210) || (t >= 300 && t < 360);
      return on ? 255 : cfg_.dim_duty;
    }
  }
  return 0;
}

uint8_t crc8(const uint8_t* data, size_t len) {
  uint8_t crc = 0;
  for (size_t i = 0; i < len; i++) {
    crc ^= data[i];
    for (int k = 0; k < 8; k++) crc = (crc & 0x80) ? uint8_t((crc << 1) ^ 0x07) : uint8_t(crc << 1);
  }
  return crc;
}

void encode(const Beacon& b, uint8_t out[kBeaconLen]) {
  out[0] = kBeaconVersion;
  for (int i = 0; i < 4; i++) out[1 + i] = uint8_t(b.trolley_id >> (8 * i));
  uint32_t batt = b.batt_mv / 20;
  out[5] = batt > 255 ? 255 : uint8_t(batt);
  out[6] = (b.last_night_ok ? 1 : 0) | (b.low_batt ? 2 : 0);
  out[7] = uint8_t(b.nights_lit);
  out[8] = uint8_t(b.nights_lit >> 8);
  out[9] = b.strobes_last_night;
  out[10] = crc8(out, kBeaconLen - 1);
}

bool decode(const uint8_t in[kBeaconLen], Beacon* b) {
  if (in[0] != kBeaconVersion || crc8(in, kBeaconLen - 1) != in[10]) return false;
  b->trolley_id = uint32_t(in[1]) | uint32_t(in[2]) << 8 | uint32_t(in[3]) << 16 | uint32_t(in[4]) << 24;
  b->batt_mv = uint16_t(in[5]) * 20;
  b->last_night_ok = in[6] & 1;
  b->low_batt = in[6] & 2;
  b->nights_lit = uint16_t(in[7] | in[8] << 8);
  b->strobes_last_night = in[9];
  return true;
}

}  // namespace trolley
