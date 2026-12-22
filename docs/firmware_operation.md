# Firmware Operation

| Mode | Behaviour |
|---|---|
| `LOW_POWER` | Sends tilt about once a second |
| `FULL_POWER` | Sends filtered tilt, soil moisture and strain |
| `LORA_DUTY_CYCLE` | Radio sleeps 9 s and listens 1 s; sends tilt about every 10 s |
| Calibration | About 60 s; sets the tilt zero point |
| Locate | Averages 10 GNSS fixes and sends the position |

A tilt of 1° or more moves the node from low power to full power. It returns only on command. The strain baseline is taken at each power-up.

## Tilt filter

$$\theta_t = \alpha(\theta_{t-1} + \omega_t \Delta t) + (1-\alpha)\,\theta_{acc}, \quad \alpha = 0.98$$

## Soil moisture

$$M = \frac{D - V}{D - W} \times 100$$

D = 3200 (dry), W = 1200 (wet), V = current reading.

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

