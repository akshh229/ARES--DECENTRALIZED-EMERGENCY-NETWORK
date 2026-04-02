# ARES-Net

ARES-Net is a single-node ESP32 emergency support prototype that creates its own local Wi-Fi network, monitors thermal and acoustic signals, and exposes a browser dashboard for rescue responders when normal infrastructure is unavailable.

## Stack

- ESP32 (`esp32dev`) on PlatformIO + Arduino
- MLX90614 non-contact thermal sensor over I2C
- KY-038 style analog sound sensor over `ADC`
- LittleFS-hosted HTML/CSS/JS dashboard
- Rule-based `normal/watch/alert` detection engine

## Project Layout

```text
ARES-Net/
├── data/                # Dashboard assets uploaded to LittleFS
├── src/
│   ├── core/            # Detection, JSON serialization, event log, faults
│   ├── device/          # ESP32-specific sensor, alert, and HTTP adapters
│   ├── config.h         # Runtime defaults and pin assignments
│   └── main.cpp         # Application orchestration
├── test/test_native/    # PlatformIO native unit tests
└── platformio.ini
```

## Default Wiring

- `MLX90614 SDA` -> `GPIO21`
- `MLX90614 SCL` -> `GPIO22`
- `KY-038 AO` -> `GPIO34`
- `Status LED` -> `GPIO2`
- `Buzzer` -> `GPIO4`

Update pin assignments in `src/config.h` if your hardware differs.

## Build and Flash

1. Install PlatformIO Core or use the PlatformIO IDE extension.
2. Upload the dashboard filesystem image:

```powershell
pio run -t uploadfs
```

3. Flash firmware:

```powershell
pio run -t upload
```

4. Open the serial monitor:

```powershell
pio device monitor
```

## Runtime Behavior

- ESP32 boots as SoftAP `ARES_NET` with password `ARES-RESCUE`
- Dashboard is served from `http://192.168.4.1/`
- JSON endpoints:
  - `GET /api/dashboard`
  - `GET /api/status`
  - `GET /api/sensors`
  - `GET /api/events?limit=50`
  - `GET /api/config`
  - `POST /api/ack`
  - `POST /api/config`
  - `POST /api/check`
  - `POST /api/dispatch/team`
  - `POST /api/dispatch/drone`
- The dashboard includes a simulated response workflow so field teams can demo rescue-team and relief-drone escalation from an active alert without claiming real autonomous dispatch.

## Detection Rules

- Weak thermal evidence: `tempDelta >= 3.0°C` for `2` samples
- Strong thermal evidence: `tempDelta >= 5.0°C` for `3` samples
- Audio cluster: at least `3` peaks in `5` seconds
- Peak threshold: `baseline + max(250, 3*sigma)`
- Score weights:
  - Weak thermal `+30`
  - Strong thermal `+50`
  - Audio cluster `+25`
  - Sustained anomaly over `10s` `+15`
  - Combined thermal + audio evidence `+15`
- State thresholds:
  - `normal < 30`
  - `watch 30..69`
  - `alert >= 70`
- State transitions require `2` confirmation cycles
- De-escalation from elevated states is delayed by a `10s` cooldown

## Validation

Run native unit tests for the core logic:

```powershell
pio test -e native
```

Build the ESP32 target:

```powershell
pio run -e esp32dev
```

Build the LittleFS dashboard image:

```powershell
pio run -e esp32dev -t buildfs
```

## Field Demo Checklist

- Power on ESP32 and confirm `ARES_NET` appears
- Connect a phone or laptop to the SoftAP
- Load the dashboard and verify live telemetry updates every second
- Present a warm object near the MLX90614 and observe `watch` behavior
- Add repeated tapping near the microphone and verify combined evidence escalation
- Use the dashboard to acknowledge alerts and mark an area as checked

## Notes

- Configuration changes are RAM-only in v1 and reset on reboot
- Battery monitoring is intentionally out of scope for this phase
- This prototype is a decision-support tool, not a medically accurate victim detector
