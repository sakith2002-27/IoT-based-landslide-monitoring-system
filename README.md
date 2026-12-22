# 🏔️ IoT-Based Landslide Monitoring and Early Warning System

![Board](https://img.shields.io/badge/board-ESP32-blue)
![Radio](https://img.shields.io/badge/radio-LoRa%20433MHz-green)
![Protocol](https://img.shields.io/badge/protocol-MQTT%20over%20TLS-orange)

A low-cost, modular prototype that watches a slope for **tilt**, **soil moisture** and **underground movement**, and reports to the cloud. The field node needs no internet: it talks to a gateway over LoRa.

> ⚠️ This is a student prototype. Its alert levels are not certified evacuation warnings.

## 🎯 Why This Project

Landslides threaten lives, homes, roads and farmland in hilly regions. Soil often gets wetter and the ground starts to move before a major slide, but:

- manual inspection is not continuous,
- risky sites are remote and hard to reach,
- they often have no Wi-Fi or mains power, and
- professional monitoring equipment is expensive.

**Goal:** measure these changes continuously and raise an alert early, using affordable hardware.

## 📐 System Overview

```mermaid
flowchart LR
    subgraph SLOPE["⛰️ On the slope"]
        S["Slave node<br/>ESP32 + sensors"]
    end
    subgraph BASE["📡 Gateway"]
        M["Master node<br/>ESP32"]
    end
    S -- "LoRa: sensor data" --> M
    M -- "LoRa: commands" --> S
    M <-- "Wi-Fi / MQTT (TLS)" --> B["☁️ HiveMQ Cloud"]
    B <--> D["🖥️ SCADA dashboard"]
```

## 🔩 Hardware

| Part | Slave | Master |
|---|:---:|:---:|
| ESP32 | ✅ | ✅ |
| LoRa-02 module (433 MHz) | ✅ | ✅ |
| BMI160 accelerometer and gyroscope | ✅ | |
| NEO-8M GNSS module | ✅ | |
| Soil moisture sensor | ✅ | |
| 3 × BF350 strain gauge with HX711 | ✅ | |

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

> ⚠️ GPIO 13 is assigned to both LoRa DIO0 and the third HX711. See [Known issues](#-known-issues).

## 🪛 Sensing Underground Movement

Three strain gauges sit at different depths along a monitoring pole. As soil slides, the pole bends, and the pattern of bent gauges indicates how deep the slip is.

```mermaid
flowchart TB
    N["📦 Sensor node: tilt, GNSS"] --- G(["Ground surface"])
    G --- A["Gauge 1: 0.5 m"]
    A --- B["Gauge 2: 1.5 m"]
    B --- C["Gauge 3: 2.5 m"]
```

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

```mermaid
stateDiagram-v2
    [*] --> LOW_POWER
    LOW_POWER --> FULL_POWER : command, or tilt of 1° or more
    FULL_POWER --> LOW_POWER : command
    LOW_POWER --> DUTY_CYCLE : command
    DUTY_CYCLE --> LOW_POWER : command
    DUTY_CYCLE --> FULL_POWER : command
    LOW_POWER --> CALIBRATING : command
    CALIBRATING --> LOW_POWER : after about 60 s
```

| Mode | What it sends |
|---|---|
| `LOW_POWER` | Tilt, about once a second |
| `FULL_POWER` | Filtered tilt, soil moisture and strain |
| `LORA_DUTY_CYCLE` | Tilt, about every 10 s (radio sleeps 9 s, listens 1 s) |

## 📨 MQTT Topics

All topics start with `landslide/slave01/`.

| Topic | Direction | Example |
|---|---|---|
| `telemetry` | out | `{"pitch":0.25,"roll":-0.10}` |
| `soilmoisture` | out | `{"soil_moisture":42.50,"danger_level":"Normal"}` |
| `strain` | out | `{"delta_05m":-12,"delta_15m":5,"delta_25m":3,"slip_depth":"Normal"}` |
| `alarm` | out | `{"alarm":"CAUTION"}` |
| `status` | out | `{"status":"LOW_POWER"}` |
| `location` | out | `{"lat":7.254000,"lon":80.592000}` |
| `gps_status` | out | `{"status":"searching","sats":4}` |
| `command` | in | `CALIBRATE` |

**Commands:** `CALIBRATE`, `LOW_POWER`, `FULL_POWER`, `LORA_DUTY_CYCLE`, `LOCATE_UNIT`

### How a command reaches the slave

```mermaid
sequenceDiagram
    participant D as Dashboard
    participant M as Master
    participant S as Slave
    D->>M: MQTT command
    Note over M: Command is queued
    S->>M: Any LoRa packet
    M->>S: Command repeated 10 times
    S->>M: Status reply
    M->>D: MQTT status
```

## 🧮 How Readings Are Calculated

**Tilt** combines the gyroscope and accelerometer with a complementary filter (α = 0.98):

$$\theta_t = \alpha(\theta_{t-1} + \omega_t \Delta t) + (1-\alpha)\,\theta_{acc}$$

**Soil moisture** is scaled between a dry reading (D = 3200) and a wet reading (W = 1200), where V is the current reading:

$$M = \frac{D - V}{D - W} \times 100$$

This is a relative estimate, not volumetric water content.

**GNSS** wakes only on request, averages 10 fixes, sends the position and stops again.

📄 More detail: [packet formats](docs/communication.md) · [testing plan and limitations](docs/testing.md)

## 🚀 Getting Started

1. Install the Arduino IDE and the **ESP32 board package**.
2. Install these libraries: `LoRa` (Sandeep Mistry), `BMI160-Arduino` (hanyazou), `TinyGPSPlus` (Mikal Hart), `PubSubClient` (Nick O'Leary).
3. In `master_node/`, copy `secrets.h.example` to `secrets.h` and fill in your details.
4. Upload `slave_node/slave_node.ino` to the field board and `master_node/master_node.ino` to the gateway.
5. Mount the slave firmly, keep it still, and send `CALIBRATE`.

Calibration is held in memory only, so repeat it after every restart.

## 📁 Project Structure

```
├── slave_node/          Sensor node firmware
├── master_node/         Gateway firmware and secrets template
├── docs/                Protocol, testing and images
└── README.md
```

## 🔭 Future Work

- Web dashboard with live graphs and history
- Several sensor nodes on one gateway
- Solar charging and battery monitoring
- Anomaly detection and risk estimation with machine learning

## 🐞 Known Issues

- **Pin conflict:** GPIO 13 is used by both LoRa DIO0 and HX711 `DOUT3`. Move `DOUT3` to a free pin.
- **BMI160 start-up:** `BMI160.begin(..., Wire, ...)` does not match the current `BMI160-Arduino` library and may not compile. The library expects `BMI160.begin(BMI160GenClass::I2C_MODE, bmi160_i2c_addr)`.
- **Gyro axes:** the filter uses `gx` for pitch and `gy` for roll. With these angle formulas it should be the other way round.
- **GPS search:** `LOCATE_UNIT` blocks tilt monitoring until it gets 10 readings.
- **GPS sleep:** the UBX messages stop and start satellite tracking; they do not put the module in backup mode.
- **Security:** the master uses `setInsecure()`, so the broker certificate is not checked.
- **Strain baseline:** taken at every power-up, not on `CALIBRATE`. A restart after the pole has bent hides that movement.
