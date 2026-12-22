# Gateway Firmware

Receives LoRa packets, publishes them to HiveMQ Cloud over MQTT (TLS) and forwards commands to the sensor node.

**Libraries:** `LoRa` (Sandeep Mistry), `PubSubClient` (Nick O'Leary)

**Set up**
1. Arduino IDE needs a sketch to sit in a folder of the same name. Copy `master_node.ino` and `config.example.h` into a folder called `master_node`.
2. Rename `config.example.h` to `config.h` and fill in your Wi-Fi and MQTT details.
3. Open `master_node.ino` and upload.

Never upload `config.h` to GitHub.
