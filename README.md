# IGNIS – Rocket Engine Code

Firmware and tools for the test stand of the **IGNIS** liquid rocket engine (team Scintilla): ~200 N thrust, CH4 fuel and GOX oxidizer. The project is being developed as a high-school research project (SOČ).

> **Status: work in progress (MVP).** The code has not been tested on a real engine yet. Do not use it to control real equipment without independent hardware safety devices.

## Safety

- The software is an addition to, **not a replacement for**, hardware safety. A real E-stop must cut the valve supply mechanically, independent of the software.
- All outputs (valves, igniter) must be off after power-up and reset (pull-down resistors on the MOSFET gates).
- Always run a cold test of the valve sequence (water or N2) without ignition before any hot-fire test.

## Architecture

```
  PC (Dashboard, Python)
        │  USB / serial
  ┌─────▼─────┐   UART (heartbeat, commands)   ┌───────────────┐
  │  Control  │◄──────────────────────────────►│    Onboard    │
  │  ESP32 #2 │                                │   ESP32 #1    │
  │  buttons  │                                │ sensors       │
  │  status   │                                │ valves        │
  └───────────┘                                │ igniter       │
                                               │ state machine │
                                               └───────────────┘
```

- **Control** reads the buttons (START, STOP), sends commands and a heartbeat, and shows the system state.
- **Onboard** reads the sensors (4–20 mA pressure transmitters, thrust via HX711), drives the valves and the igniter, and owns the state machine and safety logic (abort, watchdog).
- **Dashboard** displays telemetry on a PC.

## Repository structure

| Folder | Contents |
|---|---|
| `Onboard/` | PlatformIO project for the ESP32 on the engine (`src/main.cpp`, `test/`, `diagram.json` for Wokwi) |
| `Control/` | PlatformIO project for the control panel ESP32 |
| `Dashboard/` | Python telemetry display app (`programDisplay.py`, `telemetryRead.py`) |
| `wokwi.toml` | Wokwi simulation configuration |

## Hardware

- 2 × ESP32 DevKit v1 (Onboard and Control)
- 4–20 mA pressure transmitters (0–25 bar), ≈150 Ω shunt resistor to the ADC input
- Load cell + HX711 (thrust measurement)
- Valves driven through MOSFET modules, igniter, hardware E-stop
- Power: 12 V car battery through buck converters, fuses

Pin table, cable list and protocol specification: see `docs/` *(to be added: pin/protocol spreadsheet and KiCad schematic)*.

## Build and upload (PlatformIO)

```bash
cd Onboard            # or Control
pio run               # build
pio run -t upload     # upload to the ESP32
pio device monitor    # serial monitor
```

If the `pio` command is not recognized, open the terminal from the VS Code PlatformIO extension (*PlatformIO Core CLI*) or add `.platformio\penv\Scripts` to your PATH.

## Tests and code quality

```bash
cd Onboard
pio test -e native     # unit tests (Unity), coverage via gcov
pio check              # static analysis (cppcheck)
```

- Compiler flags in the `native` environment: `-Wall -Wextra -Wpedantic -Wshadow -Werror`.
- Static analysis: cppcheck (`pio check`), target of 0 medium/high findings.
- Coding guidelines: aiming at the JPL Power of Ten rules (partial compliance, deviations will be documented), no `String`, no blocking `delay()` in the logic, non-blocking timing with `millis()`.

*Test status: no tests are written yet (`Onboard/test/mainTests.cpp` is empty).*

## Dashboard (telemetry on PC)

```bash
cd Dashboard
pip install pyserial customtkinter pillow
python programDisplay.py
```

Set the serial port in `telemetryRead.py` (default `COM3`, 115200 baud).

## Control ↔ Onboard communication

Current: a single-character heartbeat `O`, with a 500 ms watchdog on the Onboard side.
Planned (MVP): frame format `SOF | LEN | TYPE | SEQ | PAYLOAD | CRC16`, commands ARM, START, ABORT, responses ACK/NACK, 100 ms heartbeat, 20 Hz telemetry.

## State machine (target)

`IDLE → ARMED → IGNITION → BURN → SHUTDOWN → IDLE`, with `ABORT` reachable from any state (latched, reset only by an operator command).
Abort causes: ABORT command, heartbeat loss, overpressure, sensor fault, E-stop.

## Simulation (Wokwi)

The `Onboard` project contains `diagram.json`. Wokwi (VS Code extension) uses `wokwi.toml`; the paths to `firmware.bin` and `firmware.elf` must match the folder you run the simulation from.

## Roadmap (MVP)

- [ ] Fix core issues: output `pinMode`, pressure unit conversion, heartbeat watchdog, state machine
- [ ] Protocol with CRC, ARM, ACK and NACK
- [ ] Protection of data shared between tasks
- [ ] Telemetry logging (SD card or LittleFS)
- [ ] Unit tests with Unity (parser, state machine, thresholds)
- [ ] Wokwi simulation with scenarios (nominal run, abort, communication loss, sensor fault)
- [ ] Cold test, then hot-fire

## Author

Adam Vojtuš (Scintilla).
