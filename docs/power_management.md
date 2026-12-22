# Power Management

What the firmware does:

- Runs the ESP32 at 80 MHz.
- Puts the BMI160 in low-power mode, with the gyroscope off, outside full power.
- Sleeps the LoRa radio for 9 of every 10 seconds in duty-cycle mode.
- Stops GNSS tracking until a location is requested.

Not yet done: ESP32 sleep modes, switching off the soil and HX711 supplies, and true GNSS backup mode.

Current draw and battery life have not been measured.
