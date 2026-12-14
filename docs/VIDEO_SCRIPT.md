# Demo video script (under 2 minutes)

Recorded on a laptop; no hardware footage yet. If the bench kit is built before 20 Dec, swap shot 4 for real footage.

1. (0:00 to 0:15) Title card: "Trolley-light. Making sugarcane trolleys visible at night." Voice: "Every winter the sugar factories around Kopargaon run all night. Hundreds of tractor-trolleys carry cane on state highways after dark, most with no working tail lamp, and the cane hanging off the back hides the reflectors."
2. (0:15 to 0:35) Show `demo/warning_distance.png`. Voice: "A car at 80 behind a trolley at 20 needs about 49 metres to slow down. An unlit, cane-covered trolley shows up in low beam at roughly 35. That gap is the crash."
3. (0:35 to 0:55) Play `demo/approach_demo.mp4`. Voice: "The kit has its own solar panel and battery and a small vehicle radar. It glows after dusk, and when something closes in fast from behind it starts flashing at 80 metres or six seconds to impact."
4. (0:55 to 1:15) Terminal: `make test` running, 16 firmware tests and the gate tests passing; then `arduino-cli compile` succeeding for the ESP32-C3. Voice: "The lamp logic is plain C++ that runs on the board and in these tests."
5. (1:15 to 1:35) Terminal: `python3 gate/gate.py gate/sample/registry.csv gate/sample/scans.jsonl`. Voice: "At the weighbridge, a phone hears each kit's Bluetooth beacon. Trolleys with no lamp, or a lamp that was dark last night, show up at the top. The factory can make a working lamp a condition of unloading."
6. (1:35 to 1:55) Show `demo/season_charge.png`. Voice: "Our first sizing ran out of power on most nights; the radar alone uses about 7 watt-hours. With four cells and a 10 watt panel the simulation keeps the glow on every night from November to April."
7. (1:55 to 2:00) End card: theme, name, contact.
