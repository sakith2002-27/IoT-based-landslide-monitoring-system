# Pin Configuration

**LoRa-02 (both nodes)**

| LoRa | SCK | MISO | MOSI | NSS | RST | DIO0 |
|---|---|---|---|---|---|---|
| ESP32 GPIO | 18 | 19 | 23 | 5 | 12 | 13 |

**Sensors (slave node)**

| Sensor | Pin | ESP32 GPIO |
|---|---|---|
| BMI160 | SDA / SCL | 21 / 22 |
| NEO-8M | TX / RX | 16 / 17 |
| Soil moisture | Analog out | 34 |
| HX711 (0.5 m, 1.5 m, 2.5 m) | DOUT | 27, 32, 13 |
| HX711 (shared) | SCK | 33 |

> ⚠️ GPIO 13 is assigned to both LoRa DIO0 and the third HX711 data line. Move one before building.
