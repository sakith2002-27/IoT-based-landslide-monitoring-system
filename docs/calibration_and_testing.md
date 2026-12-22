# Calibration and Testing

## Calibration

| Item | How |
|---|---|
| Tilt | Keep the pole still and send `CALIBRATE` |
| Strain | Automatic at power-up, with the pole unloaded |
| Soil moisture | Set `dryValue` and `wetValue` from readings in dry and wet soil |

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

