# Limitations and Future Work

## Limitations

- Scaled-down prototype, not a full-size field unit.
- Fixed thresholds that still need experimental validation.
- Alert levels are not certified evacuation warnings.
- GPIO 13 is shared by LoRa DIO0 and the third HX711.
- `BMI160.begin(..., Wire, ...)` does not match the current `BMI160-Arduino` library and may not compile.
- The tilt filter appears to have the pitch and roll gyro axes swapped.
- A GNSS request blocks tilt monitoring until 10 fixes arrive.
- The strain baseline resets at every power-up.
- The broker certificate is not verified.
- LoRa range and battery life have not been measured.

## Future work

- Web and mobile access with stored history and notifications
- Several sensor nodes on one gateway
- Solar charging and battery monitoring
- Anomaly detection and risk estimation with machine learning
