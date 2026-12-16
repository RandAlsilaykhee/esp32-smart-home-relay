# ESP32 Smart Home Relay Controller

A small Wi-Fi controller for two relay channels. The ESP32 serves a web page that works on any phone or laptop. You don't need an app or a cloud account.

- **Relay 1** is a plain on/off switch.
- **Relay 2** can be switched by hand or set to turn on and off at fixed times each day. A manual command overrides the schedule until you press "Enable Auto Schedule" again.

I built this with Kerolos Armanios for the Electrical Systems Design Lab (EECE 4101) at Tennessee State University, Fall 2025.

![Breadboard build](docs/images/breadboard.png)

## How it works

The ESP32 starts its own Wi-Fi network (`ESP32_SmartHome`). You connect to that network and open `http://192.168.4.1`. From the page you can:

- toggle each relay and see its current state
- set the ON and OFF times for Relay 2 (saved in flash, so they survive a reboot)
- set the clock
- see a log of the last 10 events

The page checks the board's status every 5 seconds, so it stays up to date when the schedule fires.

**About the clock:** the design report planned to sync time over NTP through a home router. The final build runs as a standalone access point instead, so it has no internet access. You set the time once from the page, and the board counts minutes from there. To run it on a home network with NTP, switch `WiFi.softAP()` to `WiFi.begin()` and use `configTime()` in place of the software clock.

## Hardware

| Part | Notes |
|---|---|
| ESP32 DevKit V1 (ESP32-WROOM-32) | |
| 2-channel 5 V relay module, optocoupled | active-LOW inputs |
| 5 V USB supply | powers the ESP32; the relay module takes 5 V from the VIN pin |
| 2 LEDs + 2 x 220 Ω resistors | stand-in loads for the demo |
| Breadboard, jumper wires | |

Total parts cost was about $29.

| ESP32 pin | Connects to |
|---|---|
| GPIO 26 | relay module IN1 (Relay 1) |
| GPIO 27 | relay module IN2 (Relay 2) |
| VIN (5 V) | relay module DC+ |
| GND | relay module DC− |

![Wiring diagram](docs/images/schematic.png)

**Safety:** the relays are rated for 10 A at 250 VAC, but the demo only switched low-voltage LEDs. Don't connect mains loads on a breadboard. That needs an enclosure, a fuse, and proper wiring done to your local electrical code.

## Code

There are two versions that do the same thing:

```
firmware/SmartHome/SmartHome.ino   Arduino C++ (the version used in the lab)
firmware-micropython/main.py       MicroPython port
```

### Arduino

1. Install the ESP32 board package in the Arduino IDE.
2. Open `firmware/SmartHome/SmartHome.ino`.
3. Select **ESP32 Dev Module** and upload.
4. Open the Serial Monitor at 115200 baud to see the IP address.

### MicroPython

1. Flash MicroPython onto the ESP32 (see micropython.org/download/ESP32_GENERIC).
2. Copy `main.py` to the board, for example with `mpremote cp firmware-micropython/main.py :main.py`.
3. Reset the board. It starts on its own and prints the IP address to the REPL.

Change the access point password in either file before using it anywhere real.

## Design notes

The report compared four controller options (ESP32, Raspberry Pi, Arduino Uno with a Wi-Fi shield, and ESP8266) and three relay types, using weighted decision matrices. It also covers the subsystem breakdown and the Relay 2 mode logic. There's a summary in [docs/design.md](docs/design.md).

![Control flowchart](docs/images/flowchart.png)

## Possible next steps

- NTP time sync when the board is on a home network
- schedules that cross midnight (for example, on at 22:00 and off at 06:00)
- a physical push button to override the relays locally
- turning Relay 2 on if the board boots during its scheduled ON window
