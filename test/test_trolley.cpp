// Host tests for the lamp logic: g++ -std=c++17, no framework.
#include <cstdio>
#include <cstring>
#include <vector>

#include "../firmware/trolley_light/trolley.h"

using namespace trolley;

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("  FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); failures++; } } while (0)

static const uint16_t NIGHT = 100, DAY = 900, FULL_BATT = 4000;
static const uint32_t HOUR = 3600UL * 1000;

static std::vector<uint8_t> frame(std::vector<std::vector<uint8_t>> targets) {
  std::vector<uint8_t> payload;
  if (!targets.empty()) {
    payload.push_back(uint8_t(targets.size()));
    payload.push_back(1);
    for (auto& t : targets) payload.insert(payload.end(), t.begin(), t.end());
  }
  std::vector<uint8_t> f = {0xF4, 0xF3, 0xF2, 0xF1, uint8_t(payload.size()), 0};
  f.insert(f.end(), payload.begin(), payload.end());
  f.insert(f.end(), {0xF8, 0xF7, 0xF6, 0xF5});
  return f;
}

static bool feed_all(RadarParser& p, const std::vector<uint8_t>& bytes) {
  bool done = false;
  for (uint8_t b : bytes) done = p.feed(b) || done;
  return done;
}

static Report one(uint8_t dist, bool toward, uint8_t kmh) {
  Report r;
  r.count = 1;
  r.targets[0] = {0, dist, toward, kmh, 40};
  return r;
}

static void parser_reads_two_targets() {
  RadarParser p;
  // angle 0x80 = straight behind; second target 10 degrees left, moving away
  CHECK(feed_all(p, frame({{0x80, 60, 1, 55, 30}, {0x76, 20, 0, 10, 12}})));
  const Report& r = p.report();
  CHECK(r.count == 2);
  CHECK(r.targets[0].distance_m == 60 && r.targets[0].toward && r.targets[0].speed_kmh == 55);
  CHECK(r.targets[1].angle_deg == -10 && !r.targets[1].toward);
}

static void parser_skips_noise_and_bad_footer() {
  RadarParser p;
  std::vector<uint8_t> bytes = {0x00, 0xF4, 0x12, 0xF4, 0xF4};
  auto good = frame({{0x80, 30, 1, 40, 20}});
  auto bad = good;
  bad.back() = 0x00;
  bytes.insert(bytes.end(), bad.begin(), bad.end());
  CHECK(!feed_all(p, bytes));
  CHECK(feed_all(p, good));
  CHECK(p.report().targets[0].distance_m == 30);
}

static void parser_empty_frame_clears_targets() {
  RadarParser p;
  feed_all(p, frame({{0x80, 30, 1, 40, 20}}));
  CHECK(feed_all(p, frame({})));
  CHECK(p.report().count == 0);
}

static void off_in_daylight_even_with_a_car() {
  Lamp lamp;
  Report r = one(40, true, 60);
  CHECK(lamp.update(1000, DAY, FULL_BATT, &r) == Mode::Off);
}

static void glows_after_dusk() {
  Lamp lamp;
  CHECK(lamp.update(1000, NIGHT, FULL_BATT, nullptr) == Mode::Dim);
  CHECK(lamp.duty(1000) == Config().dim_duty);
}

static void dusk_hysteresis_holds_between_thresholds() {
  Lamp lamp;
  lamp.update(1000, NIGHT, FULL_BATT, nullptr);
  CHECK(lamp.update(2000, 400, FULL_BATT, nullptr) == Mode::Dim);  // between 300 and 450
  CHECK(lamp.update(3000, 500, FULL_BATT, nullptr) == Mode::Off);
}

static void fast_car_closing_sets_off_strobe() {
  Lamp lamp;
  Report car = one(70, true, 60);  // car at 80 km/h behind a trolley doing 20
  CHECK(lamp.update(1000, NIGHT, FULL_BATT, &car) == Mode::Strobe);
}

static void car_beyond_80m_triggers_on_time_to_impact() {
  Config c;
  Report far_fast = one(95, true, 90);  // 95 m at 25 m/s = 3.8 s
  Report far_slow = one(95, true, 30);  // 11.4 s, leave it
  CHECK(is_threat(far_fast.targets[0], c));
  CHECK(!is_threat(far_slow.targets[0], c));
}

static void ignores_receding_and_walking_speed() {
  Lamp lamp;
  Report away = one(30, false, 60);
  Report walker = one(10, true, 5);
  CHECK(lamp.update(1000, NIGHT, FULL_BATT, &away) == Mode::Dim);
  CHECK(lamp.update(1100, NIGHT, FULL_BATT, &walker) == Mode::Dim);
}

static void strobe_holds_three_seconds_then_drops() {
  Lamp lamp;
  Report car = one(50, true, 50);
  lamp.update(1000, NIGHT, FULL_BATT, &car);
  CHECK(lamp.update(3900, NIGHT, FULL_BATT, nullptr) == Mode::Strobe);
  CHECK(lamp.update(4100, NIGHT, FULL_BATT, nullptr) == Mode::Dim);
}

static void strobe_pattern_is_three_flashes_per_second() {
  Lamp lamp;
  Report car = one(50, true,50);
  lamp.update(5000, NIGHT, FULL_BATT, &car);
  int flashes = 0;
  bool prev = false;
  for (uint32_t t = 5000; t < 6000; t += 5) {
    bool on = lamp.duty(t) == 255;
    if (on && !prev) flashes++;
    prev = on;
  }
  CHECK(flashes == 3);
}

static void weak_battery_keeps_strobe_drops_glow() {
  Lamp lamp;
  const uint16_t weak = 3300;
  CHECK(lamp.update(1000, NIGHT, weak, nullptr) == Mode::Off);
  Report car = one(40, true, 50);
  CHECK(lamp.update(1100, NIGHT, weak, &car) == Mode::Strobe);
}

static void flat_battery_turns_everything_off() {
  Lamp lamp;
  Report car = one(40, true, 50);
  CHECK(lamp.update(1000, NIGHT, 3100, &car) == Mode::Off);
}

static void counts_a_night_lit_for_more_than_four_hours() {
  Lamp lamp;
  uint32_t t = 1000;
  lamp.update(t, NIGHT, FULL_BATT, nullptr);
  Report car = one(40, true, 50);
  for (int minute = 1; minute <= 11 * 60; minute++) {
    t += 60000;
    lamp.update(t, NIGHT, FULL_BATT, minute % 120 == 0 ? &car : nullptr);
  }
  lamp.update(t + 1000, DAY, FULL_BATT, nullptr);
  CHECK(lamp.nights_lit == 1);
  CHECK(lamp.last_night_ok);
  CHECK(lamp.strobes_last_night == 5);  // a car every 2 hours across 11 hours
}

static void short_night_is_not_counted() {
  Lamp lamp;
  lamp.update(1000, NIGHT, FULL_BATT, nullptr);
  lamp.update(1000 + 2 * HOUR, NIGHT, FULL_BATT, nullptr);
  lamp.update(1000 + 2 * HOUR + 1000, DAY, FULL_BATT, nullptr);
  CHECK(lamp.nights_lit == 0);
  CHECK(!lamp.last_night_ok);
}

static void beacon_round_trip_and_crc() {
  Beacon b{0x00C0FFEE, 3720, true, false, 41, 17};
  uint8_t buf[kBeaconLen];
  encode(b, buf);
  Beacon out{};
  CHECK(decode(buf, &out));
  CHECK(out.trolley_id == b.trolley_id && out.batt_mv == 3720 && out.nights_lit == 41);
  CHECK(out.last_night_ok && !out.low_batt && out.strobes_last_night == 17);
  buf[3] ^= 0x01;
  CHECK(!decode(buf, &out));
}

// Writes the vectors the Python gate tool checks against.
static void write_vectors(const char* path) {
  const Beacon cases[] = {
      {1001, 3900, true, false, 12, 3},
      {1002, 3320, true, true, 30, 0},
      {1003, 4100, false, false, 2, 0},
      {4294967295u, 5100, true, false, 65535, 255},
  };
  FILE* f = std::fopen(path, "w");
  std::fprintf(f, "[\n");
  for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
    uint8_t buf[kBeaconLen];
    encode(cases[i], buf);
    std::fprintf(f, "  {\"hex\": \"");
    for (uint8_t x : buf) std::fprintf(f, "%02x", x);
    const Beacon& c = cases[i];
    std::fprintf(f, "\", \"trolley_id\": %u, \"batt_mv\": %u, \"last_night_ok\": %s, \"low_batt\": %s, \"nights_lit\": %u, \"strobes_last_night\": %u}%s\n",
                 c.trolley_id, unsigned(c.batt_mv / 20 * 20), c.last_night_ok ? "true" : "false",
                 c.low_batt ? "true" : "false", c.nights_lit, c.strobes_last_night,
                 i + 1 < sizeof(cases) / sizeof(cases[0]) ? "," : "");
  }
  std::fprintf(f, "]\n");
  std::fclose(f);
}

int main(int argc, char** argv) {
  struct { const char* name; void (*fn)(); } tests[] = {
      {"parser_reads_two_targets", parser_reads_two_targets},
      {"parser_skips_noise_and_bad_footer", parser_skips_noise_and_bad_footer},
      {"parser_empty_frame_clears_targets", parser_empty_frame_clears_targets},
      {"off_in_daylight_even_with_a_car", off_in_daylight_even_with_a_car},
      {"glows_after_dusk", glows_after_dusk},
      {"dusk_hysteresis_holds_between_thresholds", dusk_hysteresis_holds_between_thresholds},
      {"fast_car_closing_sets_off_strobe", fast_car_closing_sets_off_strobe},
      {"car_beyond_80m_triggers_on_time_to_impact", car_beyond_80m_triggers_on_time_to_impact},
      {"ignores_receding_and_walking_speed", ignores_receding_and_walking_speed},
      {"strobe_holds_three_seconds_then_drops", strobe_holds_three_seconds_then_drops},
      {"strobe_pattern_is_three_flashes_per_second", strobe_pattern_is_three_flashes_per_second},
      {"weak_battery_keeps_strobe_drops_glow", weak_battery_keeps_strobe_drops_glow},
      {"flat_battery_turns_everything_off", flat_battery_turns_everything_off},
      {"counts_a_night_lit_for_more_than_four_hours", counts_a_night_lit_for_more_than_four_hours},
      {"short_night_is_not_counted", short_night_is_not_counted},
      {"beacon_round_trip_and_crc", beacon_round_trip_and_crc},
  };
  for (auto& t : tests) {
    int before = failures;
    t.fn();
    std::printf("%s %s\n", failures == before ? "ok  " : "FAIL", t.name);
  }
  if (argc > 1) write_vectors(argv[1]);
  std::printf("%d failure(s)\n", failures);
  return failures ? 1 : 0;
}
