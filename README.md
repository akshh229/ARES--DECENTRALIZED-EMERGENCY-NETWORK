# ARES-Net

ARES-Net is an offline-first emergency response platform built around ESP32 field nodes. The current repository contains a working single-node prototype that detects thermal and sound-trigger anomalies, exposes a local Wi-Fi dashboard, logs responder actions, and simulates rescue-team and relief-drone escalation for field demos.

This repository is also the foundation for the next phase: a multi-sector mission command system where many ARES nodes report into a laptop or tablet-based command hub for coordinated rescue operations.

## Table of Contents

- [Project Status](#project-status)
- [Mission Goals](#mission-goals)
- [Current Capabilities](#current-capabilities)
- [Planned Mission Command Expansion](#planned-mission-command-expansion)
- [Repository Layout](#repository-layout)
- [Tech Stack](#tech-stack)
- [Hardware Overview](#hardware-overview)
- [Getting Started](#getting-started)
- [Build Flash and Monitor](#build-flash-and-monitor)
- [Runtime Behavior](#runtime-behavior)
- [Dashboard Operator Workflow](#dashboard-operator-workflow)
- [Firmware Architecture](#firmware-architecture)
- [Current API Surface](#current-api-surface)
- [Detection and Decision Logic](#detection-and-decision-logic)
- [Configuration Model](#configuration-model)
- [Testing and Validation](#testing-and-validation)
- [Roadmap Summary](#roadmap-summary)
- [Known Limitations](#known-limitations)
- [Field Notes](#field-notes)

## Project Status

### Implemented in this repository today

- ESP32 firmware built with PlatformIO and Arduino
- SoftAP-hosted local dashboard served from LittleFS
- Thermal sensing via MLX90614 over I2C
- Digital sound-trigger sensing via an LM393 module on `GPIO32`
- Rule-based anomaly scoring with `normal`, `watch`, and `alert` states
- Local event log with alert acknowledgment, manual field notes, and dispatch workflow updates
- Simulated dispatch workflow for rescue teams and relief drones
- Native unit tests for core logic

### Planned next phase

- Multi-node mission networking
- AP plus STA node behavior for shared mission LAN participation
- A laptop/tablet `command_hub/` subsystem
- Team tracking, sector prioritization, weather risk scoring, and recommendation generation
- Public mission board plus authenticated commander/team workflows

## Mission Goals

ARES-Net is meant for degraded or disconnected disaster environments where responders need a lightweight local system that can:

- detect potentially human-relevant thermal and sound-trigger anomalies
- keep responders informed through a simple browser dashboard
- preserve incident history on-device
- support coordinated response decisions even when normal infrastructure is unavailable
- evolve into a multi-sector mission command platform without throwing away the existing field-node firmware

## Current Capabilities

The code in this repository currently behaves as a single-node local emergency support device:

- boots an ESP32 as a Wi-Fi access point named `ARES_NET`
- serves a browser dashboard at `http://192.168.4.1/`
- samples MLX90614 temperature and LM393 sound-trigger signals on a schedule
- computes evidence strength and transitions between `normal`, `watch`, and `alert`
- logs boots, state transitions, acknowledgments, manual checks, config updates, faults, and dispatch updates
- lets a responder acknowledge alerts
- lets a responder add a manual note such as "area checked"
- lets a responder trigger simulated rescue-team and relief-drone workflows from the dashboard

## Planned Mission Command Expansion

The next major phase is the ARES-Net Multi-Sector Mission Command system. This is not fully implemented yet, but it is the active architectural direction for the project.

### Firmware direction

- Extend `RuntimeConfig.network` with:
  - `sectorId`
  - `sectorLabel`
  - `missionBackhaulEnabled`
  - `missionBackhaulSsid`
  - `missionBackhaulPassword`
  - `mdnsHostname`
- Move from single-node `WIFI_AP` behavior to `WIFI_AP_STA`
- Keep local node fallback access while allowing nodes to join a shared mission network
- Expose sector and sync metadata in `GET /api/status` and `GET /api/dashboard`
- Expand event sync to support incremental fetches using `sinceId`
- Increase the local event buffer from `50` to `128`

### Command hub direction

Planned top-level subsystem:

- `command_hub/`
- `FastAPI`
- `SQLite`
- `SQLAlchemy`
- plain HTML/CSS/JS frontends

Planned hub responsibilities:

- aggregate many sector nodes
- persist mission events and projections
- authenticate teams and commander roles
- provide a public read-only mission board
- support offline-first team-phone submissions with local queue replay
- compute deterministic recommendation outputs for commanders

### Planned analytics

Version 1 of "AI analytics" is intentionally explainable and deterministic, not opaque cloud inference. The goal is decision support, not autonomous control.

Planned scoring outputs:

- team strain score
- sector priority score
- weather risk score
- mission progress score

Planned recommendations:

- `reassign_team`
- `send_support`
- `request_drone`
- `hold_sector`
- `evacuate_sector`
- `recheck_sector`
- `weather_shelter`

## Repository Layout

```text
ARES- DECENTRALIZED EMERGENCY NETWORK/
├── data/
│   ├── index.html              # LittleFS dashboard shell
│   ├── app.js                  # Dashboard logic and polling
│   └── style.css               # Dashboard styling
├── src/
│   ├── core/
│   │   ├── ares_types.*        # Shared enums and transport structs
│   │   ├── api_formatter.*     # JSON serialization and config patching
│   │   ├── detection_engine.*  # Evidence scoring and state transitions
│   │   ├── event_log.*         # In-memory event ring buffer
│   │   └── fault_registry.*    # Active device fault tracking
│   ├── device/
│   │   ├── alert_manager.*     # LED/buzzer behavior
│   │   ├── sensor_audio.*      # Audio sensor adapter
│   │   ├── sensor_thermal.*    # MLX90614 adapter
│   │   └── web_server.*        # HTTP API and file serving
│   ├── config.h                # Runtime defaults and pin/network config
│   └── main.cpp                # Firmware orchestration
├── test/
│   └── test_native/
│       └── test_main.cpp       # Native unit tests for core logic
├── platformio.ini              # PlatformIO environments
├── TODO.md                     # Current work summary and next steps
└── README.md
```

## Tech Stack

### Current implementation

- **Firmware platform**: ESP32 (`esp32dev`)
- **Framework**: Arduino on PlatformIO
- **Language**: C++17
- **Filesystem**: LittleFS
- **HTTP server**: `WebServer`
- **JSON**: ArduinoJson
- **Thermal sensor**: Adafruit MLX90614 library
- **Testing**: PlatformIO native tests with Unity

### Planned command hub

- **Backend**: FastAPI
- **Database**: SQLite
- **ORM**: SQLAlchemy
- **Frontend**: plain HTML, CSS, and JavaScript
- **Weather provider**: Open-Meteo

## Hardware Overview

### Default wiring

| Component | Signal | ESP32 Pin |
| --- | --- | --- |
| MLX90614 | SDA | `GPIO21` |
| MLX90614 | SCL | `GPIO22` |
| LM393 sound sensor | DO | `GPIO32` |
| Yellow LED | digital out | `GPIO26` |
| Red LED (reserved) | digital out | `GPIO25` |
| Buzzer | digital out | `GPIO27` |

Update these defaults in [`src/config.h`](/f:/ARES-%20DECENTRALIZED%20EMERGENCY%20NETWORK/src/config.h) if your board or wiring differs.

Current local indicator behavior:

- `normal`: steady yellow LED, buzzer off
- `watch`: slow yellow blink, buzzer off
- `alert`: fast yellow blink plus buzzer until the red LED is installed and enabled

### Field-node assumptions

- Node is powered locally in a degraded or disconnected environment
- A responder can connect directly over Wi-Fi using a phone or laptop
- Thermal and sound-trigger readings are treated as decision-support signals only
- This device is not a medical instrument and should not be treated as an autonomous victim detector

## Getting Started

### Prerequisites

- PlatformIO Core or the PlatformIO IDE extension
- Python environment capable of running PlatformIO
- ESP32 dev board
- MLX90614 thermal sensor
- LM393 sound sensor module using the digital `DO` output

### Clone the repository

```powershell
git clone <your-repo-url>
cd "ARES- DECENTRALIZED EMERGENCY NETWORK"
```

### Install dependencies

PlatformIO will resolve firmware dependencies from [`platformio.ini`](/f:/ARES-%20DECENTRALIZED%20EMERGENCY%20NETWORK/platformio.ini) on first build. Current dependencies are:

- `adafruit/Adafruit MLX90614 Library`
- `bblanchon/ArduinoJson`

## Build Flash and Monitor

### Run native tests

```powershell
pio test -e native
```

### Build ESP32 firmware

```powershell
pio run -e esp32dev
```

### Build filesystem image

```powershell
pio run -e esp32dev -t buildfs
```

### Upload filesystem image

```powershell
pio run -e esp32dev -t uploadfs
```

### Flash firmware

```powershell
pio run -e esp32dev -t upload
```

### Open the serial monitor

```powershell
pio device monitor
```

## Runtime Behavior

On boot, the firmware currently performs this sequence:

1. Start serial logging
2. Append a boot event to the local event log
3. Mount LittleFS
4. Initialize the MLX90614 thermal sensor
5. Initialize and calibrate the audio sensor
6. Start the ESP32 in `WIFI_AP` mode
7. Bring up the local dashboard web server
8. Enter the sampling loop for sensors, detection, alerts, and web requests

### Current network defaults

| Setting | Value |
| --- | --- |
| Node ID | `ares-node-01` |
| SSID | `ARES_NET` |
| Password | `ARES-RESCUE` |
| Wi-Fi channel | `1` |
| Max clients | `4` |
| Default node IP | `192.168.4.1` |

### Current access model

- Device acts as a local access point only
- Browser dashboard is available at `http://192.168.4.1/`
- No command hub is required for the current prototype

## Dashboard Operator Workflow

The current dashboard polls the node every second, or every three seconds when the tab is hidden.

### What the operator can see

- threat state: `Normal`, `Watch`, or `Alert`
- threat summary
- confidence score
- node ID
- uptime
- connected client count
- dispatch workflow state
- thermal values
- sound trigger state, active level, and recent trigger counts
- node SSID and IP
- alert acknowledgment state
- active faults
- event timeline

### What the operator can do

- acknowledge an active alert
- add a manual field note
- tune selected runtime thresholds
- request a simulated rescue team
- request a simulated relief drone

### Dispatch workflow simulation

Team workflow states:

- `pending`
- `requested`
- `enroute`
- `onsite`

Drone workflow states:

- `pending`
- `requested`
- `airborne`
- `delivering`
- `complete`

These are simulation states for demo and workflow validation. They do not dispatch real responders or aircraft.

## Firmware Architecture

### High-level data flow

```text
Thermal Sensor + Audio Sensor
            |
            v
      SensorSnapshot
            |
            v
     DetectionEngine
            |
            v
  DetectionResult + FaultRegistry
            |
            +--> AlertManager (LED/Buzzer)
            |
            +--> EventLog
            |
            +--> AresWebServer
                     |
                     v
              Browser Dashboard
```

### Core modules

#### `src/main.cpp`

Owns the main runtime state:

- active config
- event log
- fault registry
- detection engine
- sensor adapters
- alert manager
- web server
- current snapshot and dispatch state

#### `src/core/detection_engine.*`

Converts thermal and sound-trigger evidence into:

- a confidence score
- evidence flags
- final system state
- state transition timing and cooldown behavior

#### `src/core/event_log.*`

Maintains an in-memory ring buffer of recent events. Current characteristics:

- fixed capacity of `50`
- monotonically increasing event ID
- newest-first retrieval through `recent(limit)`

#### `src/core/api_formatter.*`

Handles:

- JSON responses for status, sensors, events, config, and dashboard payloads
- runtime config patch merges for `POST /api/config`

#### `src/device/web_server.*`

Registers and serves:

- static dashboard assets from LittleFS
- JSON API routes
- POST actions for acknowledge, manual check, and dispatch simulation

#### `src/device/sensor_thermal.*`

Wraps the MLX90614 and performs smoothing over a configurable thermal window.

#### `src/device/sensor_audio.*`

Handles:

- digital sound-trigger reads
- trigger debouncing
- windowed trigger counting

#### `src/device/alert_manager.*`

Drives local LED and buzzer outputs based on state and acknowledgment status.

## Current API Surface

### Read endpoints

| Method | Route | Purpose |
| --- | --- | --- |
| `GET` | `/api/dashboard` | Combined dashboard payload: status, sensors, config, events |
| `GET` | `/api/status` | Current node state and evidence summary |
| `GET` | `/api/sensors` | Raw-ish sensor snapshot values |
| `GET` | `/api/events?limit=50` | Recent event timeline |
| `GET` | `/api/config` | Current runtime config |

### Write endpoints

| Method | Route | Purpose |
| --- | --- | --- |
| `POST` | `/api/ack` | Acknowledge active alert |
| `POST` | `/api/config` | Patch selected runtime config values |
| `POST` | `/api/check` | Add a manual field note |
| `POST` | `/api/dispatch/team` | Start simulated rescue team workflow |
| `POST` | `/api/dispatch/drone` | Start simulated relief drone workflow |

### Route behavior notes

- all current writes are local to the node
- configuration is RAM-only in the current prototype
- no authentication layer exists in the current node dashboard
- no multi-node sync exists yet

## Detection and Decision Logic

### Current evidence model

- weak thermal evidence when `objectC >= 34.0 C` for `1` sample
- strong thermal evidence when `objectC >= 35.0 C` for `1` sample
- audio cluster evidence when at least `1` digital sound trigger occurs inside `5` seconds
- sustained anomaly evidence after `10` seconds
- combined evidence when alert-level temperature and sound-trigger evidence overlap

### Score weights

| Evidence | Score |
| --- | --- |
| Weak thermal | `+30` |
| Strong thermal | `+70` |
| Audio cluster | `+70` |
| Sustained anomaly | `+15` |
| Combined thermal and audio | `+15` |

### State thresholds

| Score | State |
| --- | --- |
| `< 30` | `normal` |
| `30..69` | `watch` |
| `>= 70` | `alert` |

### Additional state logic

- state transitions require `2` confirmation cycles
- de-escalation is blocked by a `10s` cooldown
- audio-only evidence can reach `alert` after confirmation
- weak thermal evidence can enter `watch` before the `35 C` alert threshold
- until the red LED is installed, the yellow LED is reused as the local alert light

## Configuration Model

Current runtime config is defined in [`src/config.h`](/f:/ARES-%20DECENTRALIZED%20EMERGENCY%20NETWORK/src/config.h).

### Current `NetworkConfig`

- `nodeId`
- `ssid`
- `password`
- `wifiChannel`
- `maxClients`

### Current `SensorConfig`

- `thermalSampleIntervalMs`
- `audioSampleIntervalMs`
- `audioWindowMs`
- `audioPeakDebounceMs`
- `thermalSmoothingWindow`
- `audioDigitalActiveLow`

### Current `DetectionConfig`

- `tempWatchC`
- `tempAlertC`
- `thermalWeakSamples`
- `thermalStrongSamples`
- `audioClusterPeaks`
- `thermalWeakScore`
- `thermalStrongScore`
- `audioClusterScore`
- `sustainedScore`
- `combinedScore`
- `sustainedAnomalyMs`
- `stateChangeConfirmCycles`
- `deEscalationCooldownMs`

### Current `HardwarePins`

- `sdaPin`
- `sclPin`
- `audioDigitalPin`
- `yellowLedPin`
- `redLedPin`
- `buzzerPin`
- `redLedInstalled`

### Planned network additions

For the mission-command phase, `NetworkConfig` is expected to grow with:

- `sectorId`
- `sectorLabel`
- `missionBackhaulEnabled`
- `missionBackhaulSsid`
- `missionBackhaulPassword`
- `mdnsHostname`

These are planned but not yet part of the checked-in firmware at the time of this README update.

## Testing and Validation

### Current automated coverage

Native tests in [`test/test_native/test_main.cpp`](/f:/ARES-%20DECENTRALIZED%20EMERGENCY%20NETWORK/test/test_native/test_main.cpp) currently cover:

- thermal-only watch escalation behavior
- audio-only alert confirmation behavior
- combined evidence alert behavior
- noise rejection
- alert cooldown and recovery behavior
- event-log rollover behavior
- config patch parsing
- status and dashboard JSON generation

### Recommended validation loop

```powershell
pio test -e native
pio run -e esp32dev
pio run -e esp32dev -t buildfs
```

### Hardware validation checklist

- verify SoftAP appears as `ARES_NET`
- verify dashboard loads from `http://192.168.4.1/`
- verify MLX90614 readings are stable in your mounting position
- verify the LM393 trigger polarity matches your module behavior
- verify the yellow LED on `GPIO26` and buzzer on `GPIO27` respond to alert conditions
- verify event timeline updates while triggering sensor activity and manual actions

## Roadmap Summary

The current project context can be summarized in two layers.

### Layer 1: present repository

- local field node firmware
- on-device dashboard
- anomaly scoring
- responder interaction and logging
- simulated dispatch support

### Layer 2: next implementation target

- multi-sector mission network
- shared mission LAN
- AP plus STA node participation
- command hub for commanders and teams
- weather and sector analytics
- human-approved recommendations
- public read-only overview plus restricted write actions

### Planned command hub entities

The implementation plan calls for these persistent models:

- `Sector`
- `SectorNode`
- `Team`
- `MissionEvent`
- `HazardReport`
- `WeatherSnapshot`
- `MissionRecommendation`
- `CommanderAction`
- `SyncCursor`

### Planned hub endpoints

- `POST /api/auth/team`
- `POST /api/auth/commander`
- `GET /api/public/overview`
- `GET /api/public/sectors`
- `GET /api/public/teams`
- `GET /api/public/recommendations`
- `POST /api/team/checkins`
- `POST /api/team/hazards`
- `POST /api/commander/actions`

## Known Limitations

Current limitations in the checked-in implementation:

- single-node architecture only
- AP mode only, no shared mission network backhaul
- no `command_hub/` directory yet
- no authentication for local dashboard writes
- runtime config resets on reboot
- event log is in-memory only
- no database persistence
- no weather integration
- no offline queue for team devices
- no sector map or commander UI
- no real dispatch integration

## Field Notes

- treat the device as decision support, not as autonomous rescue authority
- always validate thermal and sound-trigger anomalies with human observation
- tune thresholds using your actual enclosure, sensor placement, and ambient noise profile
- bench-test alert timing and cooldown behavior before any real field exercise
- use the current prototype as a resilient local node, then layer multi-sector coordination on top rather than replacing it

---

If you are picking up this project fresh, the most important context is this:

1. The repository already contains a solid single-node ESP32 emergency-monitoring prototype.
2. The intended next milestone is a multi-sector mission-command system centered on a new `command_hub/` backend and upgraded field-node networking.
3. The design philosophy is offline-first, explainable, and human-in-the-loop.
