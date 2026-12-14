"""How much warning does a driver get?

Compares the distance at which a driver behind a cane trolley first gets a
clear signal (strobe vs. an unlit, cane-covered trolley caught in low beam)
with the distance needed to slow down to trolley speed.
"""
from pathlib import Path

TROLLEY_KMH = 20
RADAR_RANGE_M = 80      # conservative; Hi-Link lists longer range for vehicles
TTC_TRIGGER_S = 6.0
REACTION_S = 1.5
DECEL = 0.6 * 9.81      # firm braking on a rural road
LOW_BEAM_SPOT_M = 35    # assumption: a dark, cane-covered trolley shows up around here


def needed_m(car_kmh):
    closing = (car_kmh - TROLLEY_KMH) / 3.6
    return closing * REACTION_S + closing ** 2 / (2 * DECEL)


def strobe_warning_m(car_kmh):
    closing = (car_kmh - TROLLEY_KMH) / 3.6
    if closing <= 15 / 3.6:  # firmware ignores slow closers
        return 0.0
    # strobe fires inside 80 m or at 6 s to impact, whichever is further, but the
    # radar has to see the car first
    return min(RADAR_RANGE_M, max(80, closing * TTC_TRIGGER_S))


def table():
    rows = []
    for v in range(40, 121, 10):
        rows.append((v, needed_m(v), strobe_warning_m(v), LOW_BEAM_SPOT_M))
    return rows


def plot(rows, out):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    v = [r[0] for r in rows]
    fig, ax = plt.subplots(figsize=(8, 4), dpi=120)
    ax.plot(v, [r[1] for r in rows], color="#111", label="distance needed to slow to trolley speed")
    ax.plot(v, [r[2] for r in rows], color="#c2410c", label="Trolley-light strobe starts")
    ax.plot(v, [r[3] for r in rows], color="#888", ls="--", label="unlit trolley seen in low beam (est.)")
    ax.set_xlabel("speed of the vehicle behind (km/h), trolley at 20 km/h")
    ax.set_ylabel("metres")
    ax.legend(frameon=False, fontsize=8)
    ax.spines[["top", "right"]].set_visible(False)
    fig.tight_layout()
    fig.savefig(out / "warning_distance.png")


def animate(out, car_kmh=80, seconds=12, fps=20):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    from matplotlib.animation import FFMpegWriter

    closing = (car_kmh - TROLLEY_KMH) / 3.6
    fig, ax = plt.subplots(figsize=(9.6, 3.2), dpi=100)
    fig.patch.set_facecolor("#0b0d12")
    writer = FFMpegWriter(fps=fps)
    gap0 = 160.0
    braking_at = None
    with writer.saving(fig, str(out / "approach_demo.mp4"), dpi=100):
        for i in range(seconds * fps):
            t = i / fps
            if braking_at is None:
                gap = gap0 - closing * t
                v_rel = closing
            else:
                tb = t - braking_at - REACTION_S
                g_b = gap_at_brake - closing * min(t - braking_at, REACTION_S)
                if tb > 0:
                    v_rel = max(0.0, closing - DECEL * tb)
                    gap = g_b - (closing * tb - 0.5 * DECEL * tb ** 2 if v_rel > 0 else closing ** 2 / (2 * DECEL))
                else:
                    v_rel = closing
                    gap = g_b
            if braking_at is None and gap <= strobe_warning_m(car_kmh):
                braking_at, gap_at_brake = t, gap
            strobing = braking_at is not None and v_rel > 0
            flash = strobing and (int(t * 1000) % 1000) % 150 < 60 and (int(t * 1000) % 1000) < 360
            ax.clear()
            ax.set_facecolor("#0b0d12")
            ax.set_xlim(-10, 175)
            ax.set_ylim(-6, 6)
            ax.axis("off")
            ax.plot([-10, 175], [0, 0], color="#333", lw=1, ls=(0, (6, 6)))
            ax.add_patch(plt.Rectangle((0, -2.2), 9, 3.2, color="#6b4f1d"))  # trolley with cane
            ax.add_patch(plt.Rectangle((-0.6, -1.5), 0.6, 1.6, color="#ff5a1f" if flash else ("#7a2a0a" if t > 0 else "#222")))
            ax.add_patch(plt.Rectangle((9 + gap, -2.0), 4.4, 2.0, color="#cfd6e4"))  # car
            ax.text(-8, 4.4, f"car {car_kmh} km/h behind a trolley at {TROLLEY_KMH} km/h", color="#ddd", fontsize=10)
            ttc = gap / v_rel if v_rel > 0 else float("inf")
            status = "strobe ON" if strobing else ("glow" if braking_at is None else "car matched speed")
            ax.text(-8, -4.8, f"gap {max(gap, 0):5.1f} m   time to impact {ttc:4.1f} s   lamp: {status}", color="#ff9a6a" if strobing else "#aaa", fontsize=10)
            writer.grab_frame(facecolor=fig.get_facecolor())
    plt.close(fig)
    return gap


def main():
    out = Path(__file__).resolve().parent.parent / "demo"
    out.mkdir(exist_ok=True)
    rows = table()
    print("car km/h  needed m  strobe m  low-beam m")
    for v, need, strobe, beam in rows:
        print(f"{v:8d}  {need:8.1f}  {strobe:8.1f}  {beam:10.1f}")
    plot(rows, out)
    final_gap = animate(out)
    print(f"animation: car stops closing with {final_gap:.1f} m to spare")


if __name__ == "__main__":
    main()
