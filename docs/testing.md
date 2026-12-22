# Testing and Limitations

## Testing plan

These are the steps to follow. No results are recorded here yet.

| Stage | What to check |
|---|---|
| 1. Each sensor | Tilt angles, dry and wet soil readings, strain baseline stability, GNSS fix |
| 2. Sensor node | Start-up, calibration, mode changes, packet format |
| 3. Gateway | LoRa reception, Wi-Fi, MQTT topics, command forwarding |
| 4. End to end | A physical change appears on the monitoring side |
| 5. Experiments | Inclination, moisture, bending, noise, range, battery voltage, weather |

Also test failures: lost radio link, Wi-Fi drop, no GNSS fix, sensor fault and power cut.

## Current limitations

- Detection uses fixed thresholds, not a trained model.
- Moisture, strain and tilt thresholds need experimental validation.
- LoRa range depends on terrain, obstacles and antenna placement.
- Battery life has not been measured.
- The broker certificate is not verified.
