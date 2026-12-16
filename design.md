# Design notes

A short summary of the design process from the lab report.

## Requirements

- turn two loads on and off from a phone, with no app to install
- a daily schedule for one channel that can be changed from the page, without reflashing
- manual commands override the schedule
- keep low-voltage control separate from the switched side
- parts cost around $20 to $30

## Controller choice

Weighted scores, out of 10:

| Criteria | Weight | ESP32 | Raspberry Pi | Arduino Uno | ESP8266 |
|---|---|---|---|---|---|
| Cost | 0.30 | 9 | 5 | 8 | 8 |
| Performance | 0.25 | 9 | 10 | 6 | 8 |
| Power | 0.25 | 8 | 5 | 8 | 7 |
| Ease of programming | 0.20 | 8 | 8 | 9 | 8 |
| **Total** | | **8.75** | 6.85 | 7.70 | 7.95 |

The ESP32 won because it has built-in Wi-Fi, which the Uno lacks without a shield. It also costs and draws much less than a Raspberry Pi. The ESP8266 was close, but the ESP32 has more GPIO and RAM, which leaves room to add features later.

## Relay choice

| Criteria | Weight | Optocoupled relay | Basic relay | Solid-state relay |
|---|---|---|---|---|
| Cost | 0.25 | 9 | 9 | 6 |
| Integration time | 0.20 | 8 | 9 | 7 |
| Safety / reliability | 0.30 | 9 | 6 | 9 |
| Efficiency | 0.25 | 8 | 7 | 9 |
| **Total** | | **8.55** | 7.60 | 7.85 |

The optocoupler keeps the ESP32 electrically separate from the load side. Solid-state relays are quiet, but they cost more and can leak a little current even when off.

## Relay 2 modes

| Mode | What happens |
|---|---|
| Scheduled | turns ON at the ON time and OFF at the OFF time |
| Manual | stays wherever the user last set it, and ignores the schedule |

Pressing TOGGLE switches to manual mode. "Enable Auto Schedule" switches back. The mode is saved in flash.

The schedule acts only at the exact ON and OFF minutes. It doesn't check whether the current time falls inside the window, so after a reboot partway through the window, Relay 2 stays off until the next ON time.

## Cost

| Part | Cost (USD) |
|---|---|
| ESP32 | 7.00 |
| 2-channel relay module | 4.00 |
| 5 V power supply | 5.00 |
| Breadboard | 7.00 |
| Resistors (2) | 2.00 |
| Jumper wires | 1.00 |
| Misc. (terminals, screws) | 3.00 |
| **Total** | **29.00** |

Commercial smart switches cost about $40 to $80 each, and many of them need a cloud account.
