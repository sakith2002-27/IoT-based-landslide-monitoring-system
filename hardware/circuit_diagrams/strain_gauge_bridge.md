# Strain Gauge Circuit

We built our own strain gauge circuit as a **Wheatstone bridge** using the gauge, resistors and a trimming potentiometer. An **HX711** amplifies the small bridge signal and reads it with 24-bit resolution.

General form of the bridge (check component positions and values against the built circuit):

```mermaid
flowchart TB
    VP(("E+")) --- R1["Resistor"] --- AP(("A+"))
    AP --- SG["Strain gauge"] --- VN(("E−"))
    VP --- R2["Resistor"] --- AN(("A−"))
    AN --- R3["Resistor + trimmer"] --- VN
```

![Built circuit](../../images/strain_gauge_circuit.jpg)
