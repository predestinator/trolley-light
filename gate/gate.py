"""Weighbridge check for Trolley-light kits.

Reads Bluetooth scan results (one JSON object per line, as written by any BLE
scanner app or by `scan_log.py`) and the factory's list of registered
trolleys, then prints who may unload and who needs their lamp seen to.

    python3 gate.py registry.csv scans.jsonl
"""
import csv
import json
import sys
from dataclasses import dataclass

COMPANY_ID = b"\xff\xff"
VERSION = 1
BEACON_LEN = 11
LOW_BATT_MV = 3400
STALE_S = 15 * 60  # a scan older than this does not count as "at the gate"


@dataclass
class Beacon:
    trolley_id: int
    batt_mv: int
    last_night_ok: bool
    low_batt: bool
    nights_lit: int
    strobes_last_night: int


def crc8(data: bytes) -> int:
    crc = 0
    for b in data:
        crc ^= b
        for _ in range(8):
            crc = ((crc << 1) ^ 0x07) & 0xFF if crc & 0x80 else (crc << 1) & 0xFF
    return crc


def decode(raw: bytes) -> Beacon | None:
    """Decode the 11-byte payload. Returns None for anything that isn't ours."""
    if len(raw) != BEACON_LEN or raw[0] != VERSION or crc8(raw[:-1]) != raw[-1]:
        return None
    return Beacon(
        trolley_id=int.from_bytes(raw[1:5], "little"),
        batt_mv=raw[5] * 20,
        last_night_ok=bool(raw[6] & 1),
        low_batt=bool(raw[6] & 2),
        nights_lit=int.from_bytes(raw[7:9], "little"),
        strobes_last_night=raw[9],
    )


def from_manufacturer_data(hex_str: str) -> Beacon | None:
    raw = bytes.fromhex(hex_str)
    if not raw.startswith(COMPANY_ID):
        return None
    return decode(raw[2:])


def verdict(b: Beacon | None) -> str:
    if b is None:
        return "NO LAMP SEEN"
    if not b.last_night_ok:
        return "NOT LIT LAST NIGHT"
    if b.low_batt or b.batt_mv < LOW_BATT_MV:
        return "OK, BATTERY LOW"
    return "OK"


def latest_beacons(scan_lines, now: float) -> dict[int, Beacon]:
    seen: dict[int, tuple[float, Beacon]] = {}
    for line in scan_lines:
        line = line.strip()
        if not line:
            continue
        scan = json.loads(line)
        if now - scan["t"] > STALE_S:
            continue
        b = from_manufacturer_data(scan["mfg"])
        if b and (b.trolley_id not in seen or scan["t"] > seen[b.trolley_id][0]):
            seen[b.trolley_id] = (scan["t"], b)
    return {tid: b for tid, (_, b) in seen.items()}


def gate_report(registry_rows, scan_lines, now: float) -> list[dict]:
    beacons = latest_beacons(scan_lines, now)
    report = []
    for row in registry_rows:
        b = beacons.get(int(row["trolley_id"]))
        report.append({
            "trolley_id": int(row["trolley_id"]),
            "vehicle": row["vehicle"],
            "transporter": row["transporter"],
            "verdict": verdict(b),
            "nights_lit": b.nights_lit if b else None,
            "batt_v": round(b.batt_mv / 1000, 2) if b else None,
        })
    order = {"NO LAMP SEEN": 0, "NOT LIT LAST NIGHT": 1, "OK, BATTERY LOW": 2, "OK": 3}
    return sorted(report, key=lambda r: order[r["verdict"]])


def main(argv):
    import time
    registry_path, scans_path = argv[1], argv[2]
    now = float(argv[3]) if len(argv) > 3 else time.time()
    with open(registry_path, newline="") as f:
        rows = list(csv.DictReader(f))
    with open(scans_path) as f:
        report = gate_report(rows, f, now)
    print(f"{'Trolley':>8}  {'Vehicle':<14} {'Transporter':<18} {'Verdict':<20} {'Nights':>6} {'Batt':>5}")
    for r in report:
        nights = "" if r["nights_lit"] is None else r["nights_lit"]
        batt = "" if r["batt_v"] is None else r["batt_v"]
        print(f"{r['trolley_id']:>8}  {r['vehicle']:<14} {r['transporter']:<18} {r['verdict']:<20} {nights:>6} {batt:>5}")


if __name__ == "__main__":
    main(sys.argv)
