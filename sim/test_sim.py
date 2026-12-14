import approach
import night


def test_proposed_kit_keeps_the_glow_all_season():
    rows = night.season(night.PROPOSED)
    assert all(r["glow_all_night"] for r in rows)
    assert min(r["min_soc_frac"] for r in rows) > 0.3


def test_first_sizing_runs_flat_which_is_why_we_changed_it():
    rows = night.season(night.FIRST_SIZING)
    assert any(r["min_soc_frac"] == 0 for r in rows)


def test_december_nights_are_longest():
    from datetime import date
    assert night.night_hours(date(2026, 12, 21)) > night.night_hours(date(2027, 3, 21)) > 11.5


def test_strobe_gives_enough_room_up_to_100_kmh():
    for v in range(40, 101, 10):
        assert approach.strobe_warning_m(v) >= approach.needed_m(v), v


def test_unlit_trolley_is_seen_too_late_from_70_kmh():
    assert approach.needed_m(70) > approach.LOW_BEAM_SPOT_M
