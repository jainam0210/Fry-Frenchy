# Fry Frenchy

### ESP32 DC Motor Speed Controller with PID Auto-Tuning and MQTT Dashboards

**Team name: Fry Frenchy (Team 37).** A team project developed for the **Embedded Systems Workshop (EC3.202), IIIT Hyderabad**.

**Team members:** Shivansh Santoki, Jainam Modi, Meet Parekh and Ayush Kanani, with guidance from the Embedded Systems Workshop faculty and teaching assistants and mentor **Prof. Harikumar Kandath**.

## Overview and motivation

Fry Frenchy is a physical DC motor feedback-control prototype. An ESP32 measures shaft speed using an optical encoder and adjusts an H-bridge motor driver's PWM input to track a requested RPM. Local LCD feedback and two React dashboards make the controller observable and remotely operable.

Open-loop motor speed changes with load and supply conditions. This project explores motor characterization, feedback correction, automatic gain tuning and remote monitoring to reduce manual adjustment. Its smart fan dashboard demonstrates an application of speed control using user-entered climate conditions and an estimated electricity-cost constraint.

The implementation descriptions below follow the checked-in [firmware](Code/ESP32%20Code/code.ino) and dashboards. The [report](Report/ESWReport_Fry_Frenchy.pdf) and [presentation](Presentation/37_FryFrenchy.pdf) provide physical design and historical results; differences and unverified claims are noted explicitly.

## Existing features and evidence

| Capability | Evidence and scope |
| --- | --- |
| Physical motor, coupled encoder and LCD prototype | Existing photographs and hardware descriptions in the PDFs |
| Forward/reverse RPM commands and zero-speed stop | Main firmware; motor direction follows the setpoint sign |
| Calibrated feedforward plus PID feedback | Separate 120-point forward/reverse lookup tables in firmware |
| Relay auto-tuning | Five rounds of ten valid cycles, averaged Tyreus–Luyben-style gains; forward-only tuning at 100 RPM |
| Remote commands and live telemetry | MQTT firmware and React dashboards |
| Local user interface | 115200-baud serial commands; 16×2 LCD shows mode, setpoint, measured RPM and PWM |
| Smart fan manual, auto and budget modes | Browser implementation; climate values are entered through controls/presets, not measured by hardware sensors |
| Load disturbance rejection | Report and presentation describe hardware experiments; numerical results were not independently reproduced |

## Physical prototype and demonstrations

<img src="Demos/Image1.jpeg" alt="Motor coupled to rotary encoder beside the enclosed LCD controller and laboratory supply" width="640">

[Prototype photograph](Demos/Image1.jpeg) shows the shaft coupling, motor, external encoder, enclosure and powered LCD in its Wi-Fi boot state. It establishes physical assembly, not successful closed-loop tracking by itself. Additional original images: [Image2](Demos/Image2.jpeg), [Image3](Demos/Image3.jpeg).

- [Existing video link](Demos/README.md): the report describes this as a hardware overview, PID operation, dashboard and load-disturbance demonstration. The external recording was not downloaded or reviewed; availability and exact contents are unverified.
- [Presentation PDF](Presentation/37_FryFrenchy.pdf): prototype photographs, circuit diagram, block diagram, calibration charts, tuning/dashboard material and a variable-load robustness section.
- [Technical report PDF](Report/ESWReport_Fry_Frenchy.pdf): design rationale, circuit connections, control discussion and reported experimental results. Its performance numbers are historical team claims, not fresh measurements.

No local demonstration videos are present. Temperature/humidity sensing, occupancy awareness, position control and advanced learning/home-automation extensions discussed in the report are proposals, not verified implemented hardware features.

## Hardware architecture

```mermaid
flowchart LR
    UI[React dashboard] <-->|MQTT over secure WebSocket| Broker[EMQX broker]
    Broker <-->|MQTT over TLS / Wi-Fi| ESP[ESP32 controller]
    Serial[Serial commands] --> ESP
    ESP -->|PWM and direction GPIO| Driver[L298N driver]
    Driver --> Motor[12 V DC motor]
    Motor -->|Shaft coupling| Encoder[Optical encoder]
    Encoder -->|A/B interrupts| ESP
    ESP -->|I2C| LCD[16 x 2 LCD]
    Supply[12 V supply] --> Driver
    Supply --> Buck[5 V buck converter]
    Buck --> ESP
    Buck --> LCD
    Buck --> Encoder
```

The power path is documented in the report/presentation; the precise ESP32 board revision and as-built electrical protection are not established by source code.

| Component | Responsibility / documented specification |
| --- | --- |
| ESP32 development board | Arduino C++ control loop, encoder interrupts, Wi-Fi and MQTT; exact board variant unspecified |
| Johnson DC geared motor | Actuator, rated 12 V / 300 RPM in the PDFs |
| Optical rotary encoder | Shaft-speed/direction feedback; firmware assumes 600 pulses/revolution and ×4 quadrature decoding (2400 counts/revolution) |
| L298N H-bridge module | Motor power switching, PWM enable and direction inputs, identified by both PDFs |
| 16×2 LCD with I2C backpack | Local status; firmware identifies JHD162A + PCF8574, default address `0x27` |
| 12 V supply and buck converter | Motor supply and regulated 5 V distribution to board VIN, LCD and encoder according to the report; common ground |
| PCB, resistors, wiring, coupling and enclosure | Electrical and mechanical integration described in project material |

### Verified software pin assignments

| Signal | ESP32 GPIO | Source |
| --- | --- | --- |
| Encoder A / B | 32 / 26 | Both sketches |
| Motor PWM / ENA | 12 | Both sketches; ENA designation in report |
| Motor IN1 / IN2 | 18 / 16 | Both sketches |
| LCD SDA / SCL | 21 / 22 | Main sketch constants and default `Wire.begin()` behavior assumed by its comments |
| STBY | 33 | Calibration sketch only; absent from main sketch |

These are existing assignments, not a new wiring prescription. The calibration sketch's STBY signal does not match the documented L298N interface; its physical connection is unverified. The report specifies 5 V encoder/LCD power but does not establish signal-level conversion to ESP32 GPIO. Do not infer GPIO voltage compatibility from supply voltage. Supply current sizing and as-built protection have not been verified.

## Firmware, workflow and control logic

The main firmware is one Arduino sketch, organized into encoder acquisition, lookup-table interpolation, motor drive helpers, PID, relay tuning, LCD updates and MQTT callbacks. It uses a cooperative `millis()` loop rather than separately scheduled RTOS tasks.

1. Boot initializes the display, GPIO and encoder interrupts, then waits for Wi-Fi and network time before configuring TLS/MQTT.
2. Encoder A/B `CHANGE` interrupts decode quadrature transitions. The loop atomically snapshots and clears the shared count, converts it to signed RPM and applies exponential smoothing (`alpha = 0.4`).
3. A serial or MQTT numeric command selects signed target RPM. `0` stops the drive; `9999` starts auto-tuning. Firmware states are `IDLE`, `RUNNING` and `AUTOTUNING`.
4. For normal operation, a direction-specific RPM-to-PWM table supplies feedforward. After tuning, PID adds error correction, bounded integration with saturation handling, a filtered derivative on measurement and reduced gains at low speeds. Output is clamped to 0–255; GPIO selects direction.
5. Auto-tuning oscillates PWM about feedforward at 100 RPM, discards initial crossings, estimates oscillation amplitude/period and averages gains across five rounds. Completion stops the motor and returns to idle. Gains are held in RAM and reset at reboot.
6. LCD and MQTT report current state. A regular setpoint interrupts tuning; use only one dashboard/controller at a time because both publish to the same command topic.

**Timing in checked-in firmware:** nominal RPM measurement every 20 ms, control every 100 ms, LCD every 500 ms and telemetry slightly over 200 ms. Actual elapsed time is used for RPM and PID integration. Interrupts preserve encoder events between loop updates, but blocking network reconnection, serial parsing and tuning delays prevent hard real-time guarantees. The report's 50 ms control-loop examples are not the current sketch's timing.

Gains start at zero: the current sketch permits **feedforward-only motion before auto-tuning**. Feedback correction requires successful tuning, despite older comments suggesting motion is blocked until then.

### Communication and dashboards

| Interface | Implemented use |
| --- | --- |
| GPIO/PWM | H-bridge direction and 8-bit duty command via `analogWrite`; PWM frequency is not explicitly configured |
| I2C | LCD backpack at default `0x27` |
| UART/USB serial | Local commands, diagnostic output and calibration data at 115200 baud |
| Wi-Fi + MQTT/TLS | ESP32 connects to configured EMQX broker on port 8883 with a CA certificate; network time obtained before TLS |
| MQTT over WSS | Browsers connect to broker on port 8084 at `/mqtt`; this is broker-mediated communication, not a direct ESP32 WebSocket server |

| MQTT topic | Payload / direction |
| --- | --- |
| `motor/command/setpoint` | Browser → ESP32: plain numeric RPM, `0` stop, `9999` tune |
| `motor/status` | ESP32 → dashboards: state-dependent JSON with mode, actual RPM and estimated power; running adds target/PWM |
| `motor/autotune/result` | ESP32 → PID dashboard: JSON round results and averaged gains |
| `motor/ack/setpoint` | ESP32 publishes command acknowledgments |

The PID dashboard monitors tracking and tuning. The smart fan dashboard computes a blended heat-index estimate from entered temperature/humidity, maps it to 0–250 RPM and, in budget mode, caps that demand using hourly cost and a discrete power/RPM table. Firmware power telemetry comes from an **example PWM-to-watts table**, not a current sensor. Energy/cost figures are estimates and do not prove energy savings or enforce a measured energy budget.

## Repository structure

| Path | Contents |
| --- | --- |
| [Code/ESP32 Code](Code/ESP32%20Code/) | Main controller sketch |
| [Code/Calibration Code](Code/Calibration%20Code/) | Open-loop sketch and Python serial collector producing CSV/JSON |
| [Code/PID Dashboard](Code/PID%20Dashboard/) | React motor telemetry and tuning UI |
| [Code/Smart Fan Dashboard](Code/Smart%20Fan%20Dashboard/) | React manual/climate/budget UI |
| [Demos](Demos/) | Original JPEG photographs and external video link |
| [Presentation](Presentation/) | Original presentation PDF and link |
| [Report](Report/) | Original technical report PDF and link |

Some older directory READMEs and report excerpts describe different settings or paths. Use the source paths and behavior above. Standalone KiCad schematics, STL models and a PlatformIO configuration mentioned or implied elsewhere are not present.

## Prerequisites and running the existing software

### Configuring credentials

No credentials are stored in this repository. Create these git-ignored files from their examples before building:

```bash
cp "Code/ESP32 Code/secrets.example.h" "Code/ESP32 Code/secrets.h"
cp "Code/PID Dashboard/.env.example" "Code/PID Dashboard/.env"
cp "Code/Smart Fan Dashboard/.env.example" "Code/Smart Fan Dashboard/.env"
```

| File | Values to set |
| --- | --- |
| `Code/ESP32 Code/secrets.h` | `WIFI_SSID`, `WIFI_PASSWORD`, `MQTT_SERVER` (hostname only), `MQTT_USER`, `MQTT_PASSWORD` |
| `.env` in each dashboard | `REACT_APP_MQTT_URL` (for example `wss://your-broker-hostname:8084/mqtt`), `REACT_APP_MQTT_USERNAME`, `REACT_APP_MQTT_PASSWORD` |

Re-upload the sketch after changing `secrets.h`. Restart `npm start`, or rebuild, after changing `.env`. A dashboard with a missing value shows an error naming it instead of connecting. The calibration sketch uses no network and needs no credentials.

**Use a separate MQTT account for the dashboards.** `REACT_APP_` values are **not secret**: they are built into the JavaScript bundle and anyone who can open the dashboard can read them. Give the dashboard its own low-privilege MQTT account, never the ESP32's or an admin account. On the broker, create two accounts and restrict each to the topics it needs:

| Account | Subscribe | Publish |
| --- | --- | --- |
| ESP32 (`secrets.h`) | `motor/command/setpoint` | `motor/status`, `motor/autotune/result`, `motor/ack/setpoint` |
| Dashboards (`.env`) | `motor/status`, `motor/autotune/result` | `motor/command/setpoint` |

Even this restricted account can start the motor, so do not host a built dashboard where untrusted people can open it.

### Firmware compilation and upload

Use an ESP32-compatible Arduino toolchain, a USB data cable and the existing hardware. The repository does not pin the Arduino-ESP32 core, board selection or library versions; compilation/upload has not been verified during this documentation review.

1. Install the ESP32 board support in Arduino IDE and select the board/serial port matching the actual development board.
2. Install the existing sketch dependencies: **PubSubClient** and a compatible **LiquidCrystal_I2C** library. `Arduino`, `WiFi`, `WiFiClientSecure` and `Wire` come from the ESP32 Arduino environment.
3. Create `secrets.h` as described above, then open [code.ino](Code/ESP32%20Code/code.ino). If the IDE requires a matching sketch directory name, copy it to a local `code/code.ino` sketch folder outside this repository, together with your `secrets.h`. Verify/compile, then upload.
4. Open Serial Monitor at **115200 baud**. Boot requires the configured Wi-Fi, NTP access and reachable authenticated MQTT broker.

### Dashboards

Prerequisites: Node.js/npm compatible with `react-scripts` 5, a browser and access to the configured broker. Exact Node version is not pinned. The PID UI uses React 19; the smart fan UI uses React 18. Both use MQTT.js, Chart.js and react-chartjs-2.

Create the dashboard's `.env` as described above, then run one dashboard from the repository root:

```bash
cd "Code/PID Dashboard"
npm ci
npm start
```

Or, in a separate terminal from the repository root:

```bash
cd "Code/Smart Fan Dashboard"
npm ci
npm start
```

Open the development URL shown by the server (normally `http://localhost:3000`). These commands use existing manifests/lockfiles. No dependency installation or build was performed for this documentation-only change.

### Operating the prototype

With the existing assembly powered and connected, confirm LCD/serial startup and dashboard broker status. Start auto-tuning from the PID dashboard or send `9999` over serial; allow the five rounds to finish. Then request a modest RPM, observe measured speed and send `0` to stop. Positive/negative serial setpoints select forward/reverse. The local interface remains dependent on the loop progressing through broker reconnection.

For the smart fan UI, select manual speed or enter temperature/humidity in auto mode; budget mode additionally uses electricity price and an hourly cost limit. Avoid simultaneous command publishers, especially during tuning.

### Existing calibration tools

[calibrate.ino](Code/Calibration%20Code/calibrate.ino) is a separate open-loop firmware, not part of normal operation. [calibrate_collect.py](Code/Calibration%20Code/calibrate_collect.py) requires Python 3 and `pyserial` and sweeps PWM while exporting sample means/deviations as CSV/JSON. Its `--direction` option labels a dataset; it does not reverse the motor. The sketch fixes direction and uses GPIO33 STBY. Do not assume `--both` automatically collects both directions on unchanged hardware/firmware. Existing calibration tables are already embedded in the main sketch.

## Engineering concepts and challenges

- **Interrupt-based sensing and synchronization:** A/B transitions update volatile counts; an interrupt-protected snapshot avoids concurrent count/reset operations.
- **GPIO and actuator control:** PWM controls driver duty while two outputs select motor direction; the driver separates logic commands from motor power.
- **Feedback and system identification:** Measured RPM closes the loop; forward/reverse calibration captures nonlinear motor response, while relay oscillations estimate tuning parameters.
- **Noise and saturation handling:** RPM/derivative filtering, integral limits and low-speed gain scaling address noisy feedback, windup and low-speed behavior.
- **State and timing coordination:** Explicit operating states share one loop with independently timed acquisition, control, display and messaging.
- **Hardware/software integration:** I2C reduces display wiring; MQTT decouples browser control from the embedded controller. The report discusses grounding/noise, thermal management and encoder alignment as integration challenges.
- **Power distribution:** A documented buck stage supplies logic/peripherals from the motor supply. This is voltage distribution, not implemented sleep-mode power management or measured energy optimization.


