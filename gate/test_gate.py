import json
from pathlib import Path

import gate

HERE = Path(__file__).parent
NOW = 1_765_700_000.0


def scan(trolley_hex, t=NOW - 60):
    return json.dumps({"addr": "aa:bb", "rssi": -70, "t": t, "mfg": "ffff" + trolley_hex})


def test_decodes_vectors_written_by_the_firmware_tests():
    # vectors.json is produced by build/test_trolley from the C++ encoder
    vectors = json.loads((HERE / "vectors.json").read_text())
    for v in vectors:
        b = gate.decode(bytes.fromhex(v["hex"]))
        assert b is not None, v["hex"]
        assert b.trolley_id == v["trolley_id"]
        assert b.batt_mv == v["batt_mv"]
        assert b.last_night_ok == v["last_night_ok"]
        assert b.low_batt == v["low_batt"]
        assert b.nights_lit == v["nights_lit"]
        assert b.strobes_last_night == v["strobes_last_night"]


def test_rejects_flipped_bit():
    raw = bytearray.fromhex("01e9030000c3010c0003da")
    raw[5] ^= 0x10
    assert gate.decode(bytes(raw)) is None


def test_ignores_other_companies_adverts():
    assert gate.from_manufacturer_data("4c00" + "01e9030000c3010c0003da") is None


REGISTRY = [
    {"trolley_id": "1001", "vehicle": "MH17 AB 1001", "transporter": "Shinde"},
    {"trolley_id": "1002", "vehicle": "MH17 AB 1002", "transporter": "Kale"},
    {"trolley_id": "1003", "vehicle": "MH17 AB 1003", "transporter": "Jadhav"},
    {"trolley_id": "1004", "vehicle": "MH17 AB 1004", "transporter": "Pawar"},
]


def test_gate_report_puts_problems_first():
    scans = [
        scan("01e9030000c3010c0003da"),  # 1001 fine
        scan("01ea030000a6031e000041"),  # 1002 low battery
        scan("01eb030000cd0002000049"),  # 1003 was dark last night
    ]
    verdicts = {r["trolley_id"]: r["verdict"] for r in gate.gate_report(REGISTRY, scans, NOW)}
    assert verdicts == {
        1001: "OK",
        1002: "OK, BATTERY LOW",
        1003: "NOT LIT LAST NIGHT",
        1004: "NO LAMP SEEN",
    }
    order = [r["trolley_id"] for r in gate.gate_report(REGISTRY, scans, NOW)]
    assert order[0] == 1004


def test_old_scans_do_not_count():
    an_hour_ago = NOW - 3600
    report = gate.gate_report(REGISTRY[:1], [scan("01e9030000c3010c0003da", an_hour_ago)], NOW)
    assert report[0]["verdict"] == "NO LAMP SEEN"
