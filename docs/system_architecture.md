# System Architecture

![System architecture](../images/system_architecture.png)

| Stage | Role |
|---|---|
| Sensor node | Reads the sensors, classifies alarms, sends over LoRa |
| Gateway | Converts packets to JSON and publishes them; forwards commands |
| HiveMQ Cloud | MQTT broker |
| Ignition SCADA | Shows readings and sends commands |

Diagram sources are in [diagrams](diagrams/).
