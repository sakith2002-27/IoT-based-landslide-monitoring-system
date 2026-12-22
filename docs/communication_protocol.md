# Communication Protocol

The nodes exchange plain text over LoRa at 433 MHz. The gateway converts each packet to JSON and publishes it over MQTT.

| Data | LoRa packet | MQTT topic (`landslide/slave01/…`) |
|---|---|---|
| Tilt | `P:<pitch>,R:<roll>` | `telemetry` |
| Soil moisture | `SM:<percent>,LEVEL:<level>` | `soilmoisture` |
| Strain | `SG:<d1>,<d2>,<d3>,SLIP:<depth>` | `strain` |
| GNSS searching | `GPS:SEARCHING,SATS:<count>` | `gps_status` |
| GNSS position | `GPS:LAT:<lat>,LNG:<lon>` | `location` |
| Mode | `STATUS:<status>` | `status` |
| Alarm | `ALARM:<level>` | `alarm` |
| Command (to slave) | `CMD:<command>` | `command` |

Commands: `CALIBRATE`, `LOW_POWER`, `FULL_POWER`, `LORA_DUTY_CYCLE`, `LOCATE_UNIT`.

The gateway holds a command until it hears from the sensor node, then repeats it 10 times.
