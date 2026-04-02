# ARES-Net Remaining Work

## Completed in This Repo

- PlatformIO project scaffold with ESP32 and native test environments
- Core detection engine, event log, fault tracking, and JSON API formatting
- ESP32 adapters for thermal sensor, audio sensor, alert outputs, and HTTP server
- LittleFS dashboard assets for live monitoring, alert acknowledgment, config tuning, and field notes
- README with wiring, flashing, routes, and demo checklist
- PlatformIO native unit tests passed
- `esp32dev` firmware build passed
- LittleFS filesystem image build passed

## Still To Do

- Upload the filesystem image to the ESP32:
  - `pio run -e esp32dev -t uploadfs`
- Flash the firmware to the ESP32:
  - `pio run -e esp32dev -t upload`
- Open the serial monitor and confirm boot logs look healthy:
  - `pio device monitor`
- Verify the SoftAP comes up as `ARES_NET` with password `ARES-RESCUE`.
- Validate dashboard asset serving on real hardware by opening `http://192.168.4.1/` from a phone.
- Verify the simulated dashboard dispatch workflow:
  - trigger an alert
  - request rescue team and relief drone
  - confirm workflow stages advance on the dashboard over time
- Bench-test MLX90614 reads and tune thermal thresholds for your actual sensor placement and field of view.
- Bench-test KY-038 analog behavior and tune `audioMinThreshold`, debounce, and calibration timing for your microphone module.
- Verify alert outputs match your board wiring for LED and buzzer pins; change pin defaults in `src/config.h` if needed.
- Run controlled field simulations:
  - heat only
  - audio only
  - combined evidence
  - noisy background
  - post-alert cooldown and recovery
- Capture the best threshold values from real tests and harden them in `src/config.h`.

## Nice Next Steps After v1 Validation

- Persist runtime config across reboot with `Preferences` or NVS
- Add a tiny OLED status screen for local no-browser diagnostics
- Expand health reporting with battery telemetry once hardware supports it
- Add multi-node or relay hooks after single-node behavior is stable
