# Sensor Node Firmware

Runs on the ESP32 mounted on the monitoring pole. It reads tilt, soil moisture, strain and location, and sends them over LoRa.

**Libraries:** `LoRa` (Sandeep Mistry), `BMI160-Arduino` (hanyazou), `TinyGPSPlus` (Mikal Hart)

**Upload:** install the ESP32 board package in Arduino IDE, open `sensor_node.ino` and upload. Then keep the pole still and send `CALIBRATE`.

See [firmware operation](../../docs/firmware_operation.md) and [known limitations](../../docs/limitations_and_future_work.md).
