# Wiring

```
 6 V / 10 W panel ──> CN3791 solar charger (MPPT-ish, 4.2 V) ──> 4 x 18650 in parallel (with BMS)
                                                       │
                                                       ├──> ESP32-C3 SuperMini 5V/3V3 via its regulator
                                                       └──> MT3608 boost to 5 V ──┬──> LD2451 radar (through AO3400 on GPIO7)
                                                                                   └──> LED bar (AO3400 low side on GPIO6, PWM 2 kHz)

 LDR ── 10k ── GND, middle -> GPIO0         battery + ── 100k ── GPIO1 ── 100k ── GND
 LD2451 TX -> GPIO4, LD2451 RX <- GPIO5 (115200 8N1)
```

Mount the box on the rear frame above the cane line, radar facing back, LED bar facing back,
panel on top tilted about 20 degrees south. The LDR looks up, away from the LED bar, so the lamp
does not see its own glow and think it is day.
