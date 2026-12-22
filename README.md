# 🏔️ IoT-Based Landslide Monitoring and Early Warning System

![Board](https://img.shields.io/badge/board-ESP32-blue)
![Radio](https://img.shields.io/badge/radio-LoRa%20433MHz-green)
![Protocol](https://img.shields.io/badge/protocol-MQTT%20over%20TLS-orange)

<p align="center"><img src="images/prototype.jpg" alt="Final prototype of the landslide sensor node" width="500"></p>
<p align="center"><b>Our final outcome: a scaled-down prototype of the sensor node.</b><br>It demonstrates the concept and is not a full-size field unit.</p>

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

```mermaid
flowchart TB
    subgraph NODE["⛰️ REMOTE MONITORING LOCATION · Sensor Node (ESP32)"]
        direction TB
        T["📐 BMI160<br/>Tilt / Inclination"]
        SM["💧 Soil Moisture<br/>Sensor"]
        SG["📏 Strain Gauges<br/>+ HX711"]
        G["🛰️ GNSS / GPS"]
    end
    NODE <== "📡 LoRa 433 MHz" ==> GW["📶 GATEWAY NODE<br/>ESP32 · LoRa + Wi-Fi"]
    GW <== "🌐 Wi-Fi" ==> CL["☁️ CLOUD PLATFORM<br/>HiveMQ Cloud MQTT Broker"]
    CL <==> MON
    subgraph MON["🖥️ MONITORING SYSTEM · Ignition SCADA Dashboard"]
        direction TB
        D["📊 Sensor Data"]
        AL["🚨 Alerts"]
        LOC["📍 GPS Location"]
    end

    classDef sensor fill:#e8f5e9,stroke:#2e7d32,stroke-width:2px,color:#1b5e20
    classDef gate fill:#fff3e0,stroke:#ef6c00,stroke-width:2px,color:#7a3600
    classDef cloud fill:#e3f2fd,stroke:#1565c0,stroke-width:2px,color:#0d3c75
    classDef view fill:#f3e5f5,stroke:#6a1b9a,stroke-width:2px,color:#4a126b
    class T,SM,SG,G sensor
    class GW gate
    class CL cloud
    class D,AL,LOC view
    style NODE fill:#f6fbf6,stroke:#2e7d32,stroke-width:2px,color:#1b5e20
    style MON fill:#fbf6fc,stroke:#6a1b9a,stroke-width:2px,color:#4a126b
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

<p align="center"><img src="images/strain_gauge_circuit.jpg" alt="Strain gauge bridge circuit mounted on the pole" width="360"></p>

## 🪛 Sensing Underground Movement

Three strain gauges sit at different depths along a monitoring pole. As soil slides, the pole bends, and the pattern of bent gauges indicates how deep the slip is.

<p align="center"><img src="images/hardware_setup.jpg" alt="Sensor pole with the three gauge positions labelled" width="480"></p>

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
flowchart TB
    A(["⚡ STARTUP"]) --> B["🔧 INITIALIZATION<br/>Sensors + LoRa"]
    B --> C["🌙 LOW-POWER MODE"]
    C --> D{{"📐 Tilt change<br/>detected"}}
    C --> E{{"📨 Gateway<br/>command"}}
    C --> F{{"🛠️ Calibration /<br/>GPS command"}}
    D --> G["🔥 FULL-POWER MODE"]
    E --> G
    F --> H["⭐ SPECIAL MODE"]
    G --> I["📊 Collect detailed<br/>sensor readings"]
    I --> J["📡 Transmit through LoRa"]
    J --> K["🧠 Evaluate conditions"]
    K --> L(["🔁 Continue monitoring"])

    classDef start fill:#eceff1,stroke:#455a64,stroke-width:2px,color:#263238
    classDef low fill:#e3f2fd,stroke:#1565c0,stroke-width:2px,color:#0d3c75
    classDef event fill:#fff8e1,stroke:#f9a825,stroke-width:2px,color:#6d4c00
    classDef full fill:#ffebee,stroke:#c62828,stroke-width:2px,color:#8e1b1b
    classDef special fill:#f3e5f5,stroke:#6a1b9a,stroke-width:2px,color:#4a126b
    classDef work fill:#e8f5e9,stroke:#2e7d32,stroke-width:2px,color:#1b5e20
    class A,B start
    class C low
    class D,E,F event
    class G full
    class H special
    class I,J,K,L work
```

## 🖥️ Remote Monitoring and SCADA

We built our SCADA dashboard in **Ignition**. It receives the readings through HiveMQ Cloud (MQTT over TLS), and we **send commands to the sensor node from the same screen**.

- **Monitor:** pitch and roll, soil moisture, strain and slip depth, location, operating mode and alarm
- **Control:** full power, low power, calibrate and locate unit

![Ignition SCADA dashboard](images/scada_dashboard.jpg)

## 🔭 Future Work

- Web and mobile access with stored history and notifications
- Several sensor nodes on one gateway
- Solar charging and battery monitoring
- Anomaly detection and risk estimation with machine learning

---

📂 **Explore:** [Firmware](firmware/) · [Components](hardware/components.md) · [Pins](hardware/pin_configuration.md) · [Architecture](docs/system_architecture.md) · [Protocol](docs/communication_protocol.md) · [Operation](docs/firmware_operation.md) · [Power](docs/power_management.md) · [Testing](docs/calibration_and_testing.md) · [Limitations](docs/limitations_and_future_work.md) · [Dashboard](dashboard/) · [Data](data/)
