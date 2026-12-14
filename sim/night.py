"""Will one kit stay lit through a crushing season?

Day-by-day energy balance for 1 Nov to 30 Apr at Kopargaon (19.88 N).
Every number in ASSUMPTIONS is a planning figure; replace with bench
measurements once the kit is built.
"""
import math
import random
from datetime import date, timedelta
from pathlib import Path

ASSUMPTIONS = {
    "led_full_w": 1.2,          # LED bar at 100 % duty
    "dim_duty": 40 / 255,
    "radar_w": 0.5,             # LD2451 at 5 V, about 100 mA (to be measured)
    "mcu_w": 0.15,              # ESP32-C3 awake with BLE adverts
    "boost_eff": 0.85,
    "battery_wh": 2 * 2.6 * 3.6,  # two 18650 cells in parallel
    "usable_frac": 0.8,
    "panel_w": 6.0,
    "peak_sun_h": 5.5,          # dry season, Ahmednagar district
    "system_eff": 0.6,          # linear charger, cane dust on the panel
    "cloudy_prob": 0.08,
    "cloudy_factor": 0.3,
    "cars_per_hour": 8,         # closing vehicles on a state highway at night
    "strobe_s_per_car": 6,
    "dim_cutoff_frac": 0.25,    # firmware drops the glow at 3.4 V, roughly 25 % left
}
LAT = 19.88


def night_hours(d: date) -> float:
    decl = 23.44 * math.sin(math.radians(360 / 365 * (d.timetuple().tm_yday - 81)))
    x = -math.tan(math.radians(LAT)) * math.tan(math.radians(decl))
    day = 2 * math.degrees(math.acos(max(-1, min(1, x)))) / 15
    return 24 - day


def strobe_avg_duty(dim):
    return 0.18 + 0.82 * dim  # three 60 ms flashes per second over the glow


def season(a=ASSUMPTIONS, seed=7):
    rng = random.Random(seed)
    cap = a["battery_wh"] * a["usable_frac"]
    soc = cap
    rows = []
    d = date(2026, 11, 1)
    while d <= date(2027, 4, 30):
        nh = night_hours(d)
        strobe_h = a["cars_per_hour"] * nh * a["strobe_s_per_car"] / 3600
        glow_ok = True
        load_wh = 0.0
        # walk the night in 10-minute steps so the glow can drop when the cell runs low
        for _ in range(int(nh * 6)):
            frac_strobe = strobe_h / nh
            led = a["led_full_w"] * (frac_strobe * strobe_avg_duty(a["dim_duty"]) +
                                     (1 - frac_strobe) * (a["dim_duty"] if glow_ok else 0))
            step = (led / a["boost_eff"] + a["radar_w"] / a["boost_eff"] + a["mcu_w"]) / 6
            soc = max(0.0, soc - step)
            load_wh += step
            if soc < a["dim_cutoff_frac"] * cap:
                glow_ok = False
        sun = a["peak_sun_h"] * (a["cloudy_factor"] if rng.random() < a["cloudy_prob"] else 1)
        harvest = a["panel_w"] * sun * a["system_eff"]
        min_soc = soc
        soc = min(cap, soc + harvest)
        rows.append({"date": d, "night_h": nh, "load_wh": load_wh, "harvest_wh": harvest,
                     "min_soc_frac": min_soc / cap, "glow_all_night": glow_ok})
        d += timedelta(days=1)
    return rows


# The first sizing (two cells, 6 W panel) runs out: the radar alone eats about
# 7 Wh a night. The kit we propose uses four cells and a 10 W panel.
FIRST_SIZING = ASSUMPTIONS
PROPOSED = {**ASSUMPTIONS, "battery_wh": 4 * 2.6 * 3.6, "panel_w": 10.0}


def summary(name, rows):
    worst = min(rows, key=lambda r: r["min_soc_frac"])
    dark_nights = sum(1 for r in rows if not r["glow_all_night"])
    avg_load = sum(r["load_wh"] for r in rows) / len(rows)
    print(f"{name}: {len(rows)} nights, average load {avg_load:.1f} Wh, "
          f"lowest charge at dawn {worst['min_soc_frac']:.0%} ({worst['date']}), "
          f"nights the glow dropped: {dark_nights}")


def main():
    first = season(FIRST_SIZING)
    rows = season(PROPOSED)
    summary("first sizing, 2 cells + 6 W", first)
    summary("proposed, 4 cells + 10 W", rows)

    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    out = Path(__file__).resolve().parent.parent / "demo"
    out.mkdir(exist_ok=True)
    fig, ax = plt.subplots(figsize=(9, 3.6), dpi=120)
    ax.plot([r["date"] for r in first], [r["min_soc_frac"] * 100 for r in first], color="#999", lw=1, label="2 cells + 6 W panel")
    ax.plot([r["date"] for r in rows], [r["min_soc_frac"] * 100 for r in rows], color="#c2410c", label="4 cells + 10 W panel")
    ax.legend(frameon=False, fontsize=8, loc="lower right")
    ax.axhline(ASSUMPTIONS["dim_cutoff_frac"] * 100, color="#666", ls="--", lw=1)
    ax.text(rows[2]["date"], ASSUMPTIONS["dim_cutoff_frac"] * 100 + 2, "glow drops below this; strobe stays", fontsize=8, color="#444")
    ax.set_ylim(0, 105)
    ax.set_ylabel("charge left at dawn (%)")
    ax.set_title("One kit, one crushing season (Nov to Apr, Kopargaon)", fontsize=11)
    ax.spines[["top", "right"]].set_visible(False)
    fig.tight_layout()
    fig.savefig(out / "season_charge.png")
    print(f"wrote {out / 'season_charge.png'}")


if __name__ == "__main__":
    main()
