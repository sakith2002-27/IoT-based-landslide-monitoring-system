# Sensor Node Wiring

```mermaid
flowchart LR
    ESP["ESP32"]
    ESP ---|"SPI: 18, 19, 23, 5 · RST 12 · DIO0 13"| LORA["LoRa-02"]
    ESP ---|"I²C: SDA 21, SCL 22"| IMU["BMI160"]
    ESP ---|"UART: RX 16, TX 17"| GPS["NEO-8M"]
    ESP ---|"Analog: 34"| SOIL["Soil moisture sensor"]
    ESP ---|"DOUT 27, 32, 13 · SCK 33"| HX["HX711 ×3"]
    HX --- BR["Strain gauge bridges ×3"]
```

Pin 13 appears twice. See [pin configuration](../pin_configuration.md).
