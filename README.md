# 🏔️ IoT-Based Landslide Monitoring and Early Warning System

![Board](https://img.shields.io/badge/board-ESP32-blue)
![Radio](https://img.shields.io/badge/radio-LoRa%20433MHz-green)
![Protocol](https://img.shields.io/badge/protocol-MQTT%20over%20TLS-orange)

A low-cost, modular prototype that watches a slope for **tilt**, **soil moisture** and **underground movement**, and reports to the cloud. The field node needs no internet: it talks to a gateway over LoRa.

> ⚠️ This is a student prototype. Its alert levels are not certified evacuation warnings.

## 🎯 Why This Project

Cyclone Ditwa hit Sri Lanka and triggered major landslides, including at our university. **That experience inspired us to build this project.**

Landslides threaten lives, homes, roads and farmland in hilly regions. Soil often gets wetter and the ground starts to move before a major slide, but:

- manual inspection is not continuous,
- risky sites are remote and hard to reach,
- they often have no Wi-Fi or mains power, and
- professional monitoring equipment is expensive.

**Goal:** measure these changes continuously and raise an alert early, using affordable hardware.

## 📐 System Overview

```
              ┌───────────────────────────┐
              │      SENSOR NODE          │
              │       ESP32               │
              │                           │
              │  ┌─────────────────────┐  │
              │  │ BMI160              │  │
              │  │ Tilt / Inclination  │  │
              │  └─────────────────────┘  │
              │                           │
              │  ┌─────────────────────┐  │
              │  │ Soil Moisture Sensor│  │
              │  └─────────────────────┘  │
              │                           │
              │  ┌─────────────────────┐  │
              │  │ Strain Gauges       │  │
              │  │ + HX711             │  │
              │  └─────────────────────┘  │
              │                           │
              │  ┌─────────────────────┐  │
              │  │ GNSS / GPS          │  │
              │  └─────────────────────┘  │
              │                           │
              │       LoRa Module         │
              └─────────────┬─────────────┘
                            │
                       LoRa 433 MHz
                            │
                            ▼
              ┌───────────────────────────┐
              │      GATEWAY NODE         │
              │       ESP32               │
              │                           │
              │       LoRa Module         │
              │                           │
              │       Wi-Fi Module        │
              └─────────────┬─────────────┘
                            │
                         Wi-Fi
                            │
                            ▼
              ┌───────────────────────────┐
              │       CLOUD PLATFORM      │
              │                           │
              │       MQTT Broker         │
              │       HiveMQ Cloud        │
              └─────────────┬─────────────┘
                            │
                            ▼
              ┌───────────────────────────┐
              │     MONITORING SYSTEM     │
              │                           │
              │  Dashboard / Web Interface│
              │  Sensor Data              │
              │  Alerts                    │
              │  GPS Location              │
              └───────────────────────────┘
```

## 🔌 Wiring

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

### Our Custom Strain Gauge Circuit

We built our own strain gauge system as a **Wheatstone bridge** using the strain gauge, resistors and a trimming potentiometer. An **HX711** amplifies the small bridge signal and reads it with 24-bit resolution, which improves the accuracy of the readings.

<p align="center"><img src="docs/images/strain_gauge_circuit.jpg" alt="Strain gauge bridge circuit mounted on the pole" width="360"></p>

## 🪛 Sensing Underground Movement

Three strain gauges sit at different depths along a monitoring pole. As soil slides, the pole bends, and the pattern of bent gauges indicates how deep the slip is.

<p align="center"><img src="docs/images/sensor_pole.jpg" alt="Sensor pole with the three gauge positions labelled" width="480"></p>

## 🚨 Alert Levels

**Tilt** (larger of pitch or roll change from the calibrated position)

| Tilt | Alarm |
|---|---|
| below 1° | 🟢 `NORMAL` |
| 1° to below 5° | 🟡 `INTERRUPTED` |
| 5° to below 10° | 🟠 `CAUTION` |
| 10° or more | 🔴 `EVACUATE` |

Before calibration the alarm reads `UNCALIBRATED`.

**Soil moisture**

| Moisture | Level |
|---|---|
| 50% or less | `Normal` |
| above 50% | `Interrupt` |
| above 70% | `Cautious` |
| above 85% | `Evacuate` |

**Slip depth** (a gauge triggers when it drops more than 1000 counts below its baseline)

| Gauges triggered | Reported depth |
|---|---|
| 0.5 m only | `0.5m` |
| 0.5 m and 1.5 m | `1.5m` |
| All three | `>=2.5m` |
| None, or any other combination | `Normal` |

## 🔄 Operating Modes

```
              ┌───────────────────┐
              │    STARTUP        │
              └─────────┬─────────┘
                        │
                        ▼
              ┌───────────────────┐
              │ INITIALIZATION    │
              │ Sensors + LoRa    │
              └─────────┬─────────┘
                        │
                        ▼
              ┌───────────────────┐
              │   LOW-POWER MODE  │
              └─────────┬─────────┘
                        │
            ┌───────────┼────────────┐
            │           │            │
            ▼           ▼            ▼
       Tilt change   Gateway      Calibration /
       detected      command      GPS command
            │           │            │
            ▼           ▼            ▼
       FULL-POWER   FULL-POWER   SPECIAL MODE
            │
            ▼
       Collect detailed
       sensor readings
            │
            ▼
       Transmit through LoRa
            │
            ▼
       Evaluate conditions
            │
            ▼
       Continue monitoring
```

## 🖥️ Remote Monitoring and SCADA

We built our SCADA dashboard in **Ignition**. It receives the readings through HiveMQ Cloud (MQTT over TLS), and we **send commands to the sensor node from the same screen**.

- **Monitor:** pitch and roll, soil moisture, strain and slip depth, location, operating mode and alarm
- **Control:** full power, low power, calibrate and locate unit

![Ignition SCADA dashboard](docs/images/scada_dashboard.jpg)

## 🔭 Future Work

- Web and mobile access with stored history and notifications
- Several sensor nodes on one gateway
- Solar charging and battery monitoring
- Anomaly detection and risk estimation with machine learning

---

📄 More detail: [packet formats](docs/communication.md) · [testing plan and limitations](docs/testing.md)
