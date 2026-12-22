/*
 ===========================================================
 LANDSLIDE MONITORING - SLAVE NODE (Board A)
 ESP32 + LoRa02 + BMI160 + NEO-8M GNSS + Soil Moisture + 3x Strain Gauges
 ===========================================================
*/

#include <SPI.h>
#include <LoRa.h>
#include <Wire.h>
#include <BMI160Gen.h>
#include <TinyGPS++.h>

#define LORA_SS     5
#define LORA_RST    12
#define LORA_DIO0   13
#define LORA_SCK    18
#define LORA_MISO   19
#define LORA_MOSI   23

#define I2C_SDA 21
#define I2C_SCL 22
const int bmi160_i2c_addr = 0x68;

#define GPS_RX_PIN  16
#define GPS_TX_PIN  17

// --- Soil Moisture Sensor Pin ---
#define SOIL_PIN    34

// --- HX711 Strain Gauge Configuration ---
#define DOUT1       27
#define DOUT2       32
#define DOUT3       13
#define SCK_HX      33
#define BASELINE_SAMPLES 20
#define THRESHOLD   1000

long baseline1 = 0;
long baseline2 = 0;
long baseline3 = 0;

const int dryValue = 3200;
const int wetValue = 1200;

HardwareSerial gpsSerial(2);
TinyGPSPlus gps;

const uint8_t UBX_BACKUP_MODE[] = { 0xB5, 0x62, 0x06, 0x04, 0x04, 0x00, 0x00, 0x00, 0x08, 0x00, 0x16, 0x74 };
const uint8_t UBX_WAKEUP_MODE[] = { 0xB5, 0x62, 0x06, 0x04, 0x04, 0x00, 0x00, 0x00, 0x09, 0x00, 0x17, 0x76 };

#define BMI160_REG_CMD          0x7E
#define BMI160_CMD_ACC_NORMAL   0x11
#define BMI160_CMD_ACC_LOWPOWER 0x12
#define BMI160_CMD_GYR_SUSPEND  0x14
#define BMI160_CMD_GYR_NORMAL   0x15

const float GYRO_SENSITIVITY = 131.2;

enum PowerMode { MODE_LOW_POWER, MODE_FULL_POWER, MODE_CALIBRATING, MODE_LORA_DUTY_CYCLE };
PowerMode currentMode = MODE_LOW_POWER;

// LoRa Duty Cycle tracking variables
unsigned long dutyCycleTimer = 0;
bool isLoRaListening = false;
const unsigned long LORA_SLEEP_DURATION = 9000;  // 9 seconds sleep
const unsigned long LORA_LISTEN_DURATION = 1000; // 1 second listen

// Alarm & Calibration States
bool isCalibrated = false;
String currentAlarmState = "";

// Calibration Offsets
float pitchOffsetLP = 0.0, rollOffsetLP  = 0.0;
float pitchOffsetFP = 0.0, rollOffsetFP  = 0.0;

// Filters & Batching
float filteredPitch = 0.0, filteredRoll  = 0.0;
unsigned long lastFilterTime = 0;
const float FILTER_ALPHA = 0.98;

const int SAMPLE_BATCH = 30;
float pitchSamples[SAMPLE_BATCH];
float rollSamples[SAMPLE_BATCH];
int sampleIndex = 0;
const unsigned long SAMPLE_INTERVAL_MS = 20;
unsigned long lastSampleTime = 0;

unsigned long lastLowPowerPrintTime = 0;
const unsigned long LOW_POWER_PRINT_INTERVAL_MS = 1000;

void sendStatusUpdate(const char* statusStr) {
  String payload = "STATUS:" + String(statusStr);
  Serial.println("[LoRa TX] " + payload);
  delay(50);
  for (int i = 0; i < 2; i++) {
    LoRa.beginPacket();
    LoRa.print(payload);
    LoRa.endPacket();
    LoRa.receive();
    if (i == 0) delay(100);
  }
}

void sendAlarmUpdate(const String &alarmStr) {
  String payload = "ALARM:" + alarmStr;
  Serial.println("[LoRa TX] " + payload);
  delay(20);
  LoRa.beginPacket();
  LoRa.print(payload);
  LoRa.endPacket();
  LoRa.receive();
}

void evaluateAlarmAndMode(float pitch, float roll) {
  if (!isCalibrated) {
    if (currentAlarmState != "UNCALIBRATED") {
      sendAlarmUpdate("UNCALIBRATED");
      currentAlarmState = "UNCALIBRATED";
      Serial.println("[STATE] Sensor uncalibrated. Awaiting CALIBRATE command.");
    }
    return;
  }

  float maxVal = max(abs(pitch), abs(roll));
  String newAlarm = "NORMAL";

  if (maxVal >= 10.0) newAlarm = "EVACUATE";
  else if (maxVal >= 5.0) newAlarm = "CAUTION";
  else if (maxVal >= 1.0) newAlarm = "INTERRUPTED";

  if (newAlarm != currentAlarmState) {
    Serial.printf("\n[ALARM] State changed: %s -> %s (Max Delta: %.2f)\n", currentAlarmState.c_str(), newAlarm.c_str(), maxVal);
    sendAlarmUpdate(newAlarm);
    currentAlarmState = newAlarm;
  }

  if (maxVal >= 1.0 && currentMode == MODE_LOW_POWER) {
    Serial.println("\n[INTERRUPT] Threshold exceeded! Auto-escalating to FULL_POWER.");
    currentMode = MODE_FULL_POWER;
    setBMI160FullPower();
    sampleIndex = 0;
    lastFilterTime = millis();
    sendStatusUpdate("FULL_POWER");
  }
}

void putGPS_To_Sleep() {
  Serial.println("[GPS] Putting GNSS to Sleep...");
  gpsSerial.write(UBX_BACKUP_MODE, sizeof(UBX_BACKUP_MODE));
  delay(100);
}
void wakeGPS_Up() {
  Serial.println("[GPS] Waking GNSS Up...");
  gpsSerial.write(0xFF); delay(10);
  gpsSerial.write(UBX_WAKEUP_MODE, sizeof(UBX_WAKEUP_MODE));
  delay(100);
}

void acquireAndSendLocation() {
  Serial.println("\n[GPS] LOCATE_UNIT triggered. Waking GNSS...");
  wakeGPS_Up();

  int validReadingsCount = 0;
  double sumLat = 0.0;
  double sumLng = 0.0;
  unsigned long lastReportTime = 0;

  Serial.println("[GPS] Searching for satellites... (Holding lock for 10 highly accurate readings)");

  while (validReadingsCount < 10) {
    while (gpsSerial.available() > 0) {
      if (gps.encode(gpsSerial.read())) {
        if (gps.location.isValid() && gps.location.isUpdated() && gps.location.age() < 2000) {
          sumLat += gps.location.lat();
          sumLng += gps.location.lng();
          validReadingsCount++;
          Serial.printf("[GPS] Acquired reading %d/10 (Lat: %.6f, Lng: %.6f)\n", validReadingsCount, gps.location.lat(), gps.location.lng());
        }
      }
    }

    if (millis() - lastReportTime >= 10000) {
      lastReportTime = millis();
      int satCount = gps.satellites.isValid() ? gps.satellites.value() : 0;
      Serial.printf("[GPS] Status: SEARCHING | Satellites in view: %d | Readings: %d/10\n", satCount, validReadingsCount);

      String statusMsg = "GPS:SEARCHING,SATS:" + String(satCount);
      LoRa.beginPacket();
      LoRa.print(statusMsg);
      LoRa.endPacket();
      LoRa.receive();
    }
    vTaskDelay(10 / portTICK_PERIOD_MS);
  }

  float avgLat = sumLat / 10.0;
  float avgLng = sumLng / 10.0;

  Serial.printf("\n[GPS] FIX ACQUIRED! Averaged Lat: %.6f, Lng: %.6f\n", avgLat, avgLng);

  String payload = "GPS:LAT:" + String(avgLat, 6) + ",LNG:" + String(avgLng, 6);
  Serial.println("[LoRa TX] Transmitting Accurate Location: " + payload);

  LoRa.beginPacket();
  LoRa.print(payload);
  LoRa.endPacket();
  LoRa.receive();

  putGPS_To_Sleep();
  Serial.println("[GPS] Unit located and GNSS returned to sleep.");
}

bool readAllHX711(long &value1, long &value2, long &value3) {
  unsigned long startTime = millis();
  while (digitalRead(DOUT1) || digitalRead(DOUT2) || digitalRead(DOUT3)) {
    if (millis() - startTime > 1000) return false;
    delay(1);
  }

  uint32_t data1 = 0, data2 = 0, data3 = 0;
  for (int i = 0; i < 24; i++) {
    digitalWrite(SCK_HX, HIGH);
    delayMicroseconds(1);
    data1 = (data1 << 1) | digitalRead(DOUT1);
    data2 = (data2 << 1) | digitalRead(DOUT2);
    data3 = (data3 << 1) | digitalRead(DOUT3);
    digitalWrite(SCK_HX, LOW);
    delayMicroseconds(1);
  }

  digitalWrite(SCK_HX, HIGH);
  delayMicroseconds(1);
  digitalWrite(SCK_HX, LOW);
  delayMicroseconds(1);

  if (data1 & 0x800000) data1 |= 0xFF000000;
  if (data2 & 0x800000) data2 |= 0xFF000000;
  if (data3 & 0x800000) data3 |= 0xFF000000;

  value1 = (int32_t)data1;
  value2 = (int32_t)data2;
  value3 = (int32_t)data3;
  return true;
}

void takeBaseline() {
  long sum1 = 0, sum2 = 0, sum3 = 0;
  int collected = 0;
  Serial.println("[HX711] Taking baseline for strain gauges...");
  while (collected < BASELINE_SAMPLES) {
    long v1, v2, v3;
    if (readAllHX711(v1, v2, v3)) {
      sum1 += v1; sum2 += v2; sum3 += v3;
      collected++;
    }
  }
  baseline1 = sum1 / BASELINE_SAMPLES;
  baseline2 = sum2 / BASELINE_SAMPLES;
  baseline3 = sum3 / BASELINE_SAMPLES;
  Serial.println("[HX711] Baseline locked successfully.");
}

void writeBMI160Reg(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(bmi160_i2c_addr);
  Wire.write(reg);
  Wire.write(val);
  Wire.endTransmission();
}

void setBMI160FullPower() {
  Serial.println("[BMI160] Switching to FULL POWER mode.");
  writeBMI160Reg(BMI160_REG_CMD, BMI160_CMD_ACC_NORMAL); delay(10);
  writeBMI160Reg(BMI160_REG_CMD, BMI160_CMD_GYR_NORMAL); delay(100);
}

void setBMI160LowPower() {
  Serial.println("[BMI160] Switching to LOW POWER mode.");
  writeBMI160Reg(BMI160_REG_CMD, BMI160_CMD_ACC_LOWPOWER); delay(10);
  writeBMI160Reg(BMI160_REG_CMD, BMI160_CMD_GYR_SUSPEND); delay(10);
}

void getRawAccelAngle(float &pitch, float &roll) {
  int rawX, rawY, rawZ;
  BMI160.readAccelerometer(rawX, rawY, rawZ);
  roll  = atan2(rawY, rawZ) * 180.0 / PI;
  pitch = atan2(-rawX, sqrt((float)rawY * rawY + (float)rawZ * rawZ)) * 180.0 / PI;
}

void updateFilteredAngles() {
  int gx, gy, gz;
  BMI160.readGyro(gx, gy, gz);
  float accelPitch, accelRoll;
  getRawAccelAngle(accelPitch, accelRoll);
  unsigned long now = millis();
  float dt = (lastFilterTime == 0) ? 0.02 : (now - lastFilterTime) / 1000.0;
  lastFilterTime = now;
  filteredPitch = FILTER_ALPHA * (filteredPitch + (gx / GYRO_SENSITIVITY) * dt) + (1.0 - FILTER_ALPHA) * accelPitch;
  filteredRoll  = FILTER_ALPHA * (filteredRoll  + (gy / GYRO_SENSITIVITY) * dt) + (1.0 - FILTER_ALPHA) * accelRoll;
}

float median(float arr[], int n) {
  float sorted[SAMPLE_BATCH]; memcpy(sorted, arr, sizeof(float) * n);
  for (int i = 1; i < n; i++) {
    float key = sorted[i]; int j = i - 1;
    while (j >= 0 && sorted[j] > key) { sorted[j + 1] = sorted[j]; j--; }
    sorted[j + 1] = key;
  }
  return (n % 2 == 0) ? (sorted[n / 2 - 1] + sorted[n / 2]) / 2.0 : sorted[n / 2];
}

void calibrateOffsets() {
  Serial.println("\n[CALIBRATION] Starting calibration sequence...");
  currentMode = MODE_CALIBRATING;

  sendStatusUpdate("CALIBRATING_LP");
  setBMI160LowPower(); delay(200);
  double pSum = 0.0, rSum = 0.0; long count = 0; unsigned long start = millis();
  while (millis() - start < 30000) {
    float p, r; getRawAccelAngle(p, r);
    pSum += p; rSum += r; count++; delay(20);
  }
  pitchOffsetLP = pSum / count; rollOffsetLP  = rSum / count;

  sendStatusUpdate("CALIBRATING_FP");
  setBMI160FullPower(); delay(200);
  lastFilterTime = millis(); filteredPitch = pitchOffsetLP; filteredRoll = rollOffsetLP;
  pSum = 0.0; rSum = 0.0; count = 0; start = millis();
  while (millis() - start < 30000) {
    updateFilteredAngles();
    pSum += filteredPitch; rSum += filteredRoll; count++; delay(20);
  }
  pitchOffsetFP = pSum / count; rollOffsetFP  = rSum / count;

  isCalibrated = true;
  sendStatusUpdate("CALIBRATION_DONE");

  currentMode = MODE_LOW_POWER;
  setBMI160LowPower();
  lastLowPowerPrintTime = millis();
  sendStatusUpdate("LOW_POWER");
}

void transmitReading(float pitch, float roll) {
  String payload = "P:" + String(pitch, 2) + ",R:" + String(roll, 2);
  Serial.println("[LoRa TX] Telemetry: " + payload);
  LoRa.beginPacket(); LoRa.print(payload); LoRa.endPacket(); LoRa.receive();
}

void transmitSoilMoisture() {
  int rawValue = analogRead(SOIL_PIN);
  float moisturePercent = (float)(dryValue - rawValue) / (dryValue - wetValue) * 100.0;

  if (moisturePercent < 0.0) moisturePercent = 0.0;
  if (moisturePercent > 100.0) moisturePercent = 100.0;

  String dangerLevel = "Normal";
  if (moisturePercent > 85.0) dangerLevel = "Evacuate";
  else if (moisturePercent > 70.0) dangerLevel = "Cautious";
  else if (moisturePercent > 50.0) dangerLevel = "Interrupt";

  String payload = "SM:" + String(moisturePercent, 2) + ",LEVEL:" + dangerLevel;
  Serial.println("[LoRa TX] Soil Moisture Data: " + payload);
  LoRa.beginPacket();
  LoRa.print(payload);
  LoRa.endPacket();
  LoRa.receive();
}

void transmitStrainAndSlipSurface() {
  long v1, v2, v3;
  if (!readAllHX711(v1, v2, v3)) return;

  long d1 = v1 - baseline1;
  long d2 = v2 - baseline2;
  long d3 = v3 - baseline3;

  bool c1 = (d1 < -THRESHOLD);
  bool c2 = (d2 < -THRESHOLD);
  bool c3 = (d3 < -THRESHOLD);

  String slipStr = "Normal";
  if (c1 && !c2 && !c3)        slipStr = "0.5m";
  else if (c1 && c2 && !c3)    slipStr = "1.5m";
  else if (c1 && c2 && c3)     slipStr = ">=2.5m";

  String payload = "SG:" + String(d1) + "," + String(d2) + "," + String(d3) + ",SLIP:" + slipStr;
  Serial.println("[LoRa TX] Strain & Slip Data: " + payload);
  LoRa.beginPacket();
  LoRa.print(payload);
  LoRa.endPacket();
  LoRa.receive();
}

void handleCommand(String cmd) {
  cmd.trim();
  Serial.println("[CMD EXEC] Processing command: " + cmd);
  if (cmd == "FULL_POWER") {
    if (currentMode != MODE_FULL_POWER) {
      currentMode = MODE_FULL_POWER;
      setBMI160FullPower();
      sampleIndex = 0;
      lastFilterTime = millis();
    }
    sendStatusUpdate("FULL_POWER");
  } else if (cmd == "LOW_POWER") {
    if (currentMode != MODE_LOW_POWER) {
      currentMode = MODE_LOW_POWER;
      setBMI160LowPower();
      lastLowPowerPrintTime = millis();
    }
    sendStatusUpdate("LOW_POWER");
  } else if (cmd == "LORA_DUTY_CYCLE") {
    currentMode = MODE_LORA_DUTY_CYCLE;
    dutyCycleTimer = millis();
    isLoRaListening = true;
    LoRa.receive();
    sendStatusUpdate("LORA_DUTY_CYCLE");
  } else if (cmd == "CALIBRATE") {
    calibrateOffsets();
  } else if (cmd == "LOCATE_UNIT") {
    acquireAndSendLocation();
  } else {
    Serial.println("[CMD ERROR] Unknown command requested.");
  }
}

void checkForCommand() {
  int packetSize = LoRa.parsePacket();
  if (packetSize) {
    String received = "";
    while (LoRa.available()) received += (char)LoRa.read();
    Serial.printf("\n[LoRa RX] Received: '%s' | RSSI: %d dBm\n", received.c_str(), LoRa.packetRssi());
    if (received.startsWith("CMD:")) handleCommand(received.substring(4));
    else handleCommand(received);
  }
}

void setup() {
  setCpuFrequencyMhz(80);
  Serial.begin(115200);
  delay(1000);
  Serial.println("\n\n===================================");
  Serial.println("    LANDSLIDE SLAVE NODE BOOTING   ");
  Serial.println("===================================");

  pinMode(SOIL_PIN, INPUT);

  pinMode(DOUT1, INPUT);
  pinMode(DOUT2, INPUT);
  pinMode(DOUT3, INPUT);
  pinMode(SCK_HX, OUTPUT);
  digitalWrite(SCK_HX, LOW);
  delay(500);
  takeBaseline();

  Serial.println("[INIT] Starting GPS Serial...");
  gpsSerial.begin(9600, SERIAL_8N1, GPS_RX_PIN, GPS_TX_PIN); delay(100); putGPS_To_Sleep();

  Serial.println("[INIT] Connecting to I2C (BMI160)...");
  Wire.begin(I2C_SDA, I2C_SCL);
  if (!BMI160.begin(BMI160GenClass::I2C_MODE, Wire, bmi160_i2c_addr)) {
    Serial.println("[ERROR] BMI160 I2C connection failed.");
    while (1);
  }
  BMI160.setAccelerometerRange(2);
  BMI160.setGyroRange(250);

  Serial.println("[INIT] Starting LoRa...");
  SPI.begin(LORA_SCK, LORA_MISO, LORA_MOSI, LORA_SS);
  LoRa.setPins(LORA_SS, LORA_RST, LORA_DIO0);
  if (!LoRa.begin(433E6)) {
    Serial.println("[ERROR] LoRa init failed.");
    while (1);
  }
  LoRa.setTxPower(17);
  LoRa.receive();

  currentMode = MODE_LOW_POWER;
  setBMI160LowPower();
  lastLowPowerPrintTime = millis();
  sendStatusUpdate("LOW_POWER");
  Serial.println("[INIT] Slave Node Ready and Monitoring.\n");
}

void loop() {
  if (currentMode == MODE_FULL_POWER) {
    checkForCommand();
    if (millis() - lastSampleTime >= SAMPLE_INTERVAL_MS) {
      lastSampleTime = millis();
      updateFilteredAngles();
      pitchSamples[sampleIndex] = filteredPitch;
      rollSamples[sampleIndex] = filteredRoll;
      sampleIndex++;

      if (sampleIndex >= SAMPLE_BATCH) {
        float medPitch = median(pitchSamples, SAMPLE_BATCH) - pitchOffsetFP;
        float medRoll  = median(rollSamples, SAMPLE_BATCH) - rollOffsetFP;

        evaluateAlarmAndMode(medPitch, medRoll);
        transmitReading(medPitch, medRoll);

        transmitSoilMoisture();
        transmitStrainAndSlipSurface();

        sampleIndex = 0;
      }
    }
  } else if (currentMode == MODE_LOW_POWER) {
    checkForCommand();
    if (millis() - lastLowPowerPrintTime >= LOW_POWER_PRINT_INTERVAL_MS) {
      lastLowPowerPrintTime = millis();
      float pSum = 0, rSum = 0;
      for (int i = 0; i < 10; i++) {
        float p, r; getRawAccelAngle(p, r);
        pSum += p; rSum += r; delay(20);
      }
      float accPitch = (pSum / 10.0) - pitchOffsetLP;
      float accRoll  = (rSum / 10.0) - rollOffsetLP;

      evaluateAlarmAndMode(accPitch, accRoll);
      transmitReading(accPitch, accRoll);
    }
  } else if (currentMode == MODE_LORA_DUTY_CYCLE) {
    unsigned long currentMillis = millis();

    if (isLoRaListening) {
      checkForCommand();

      if (currentMillis - dutyCycleTimer >= LORA_LISTEN_DURATION) {
        LoRa.sleep();
        isLoRaListening = false;
        dutyCycleTimer = currentMillis;
      }
    } else {
      if (currentMillis - dutyCycleTimer >= LORA_SLEEP_DURATION) {
        LoRa.receive();
        isLoRaListening = true;
        dutyCycleTimer = currentMillis;

        float pSum = 0, rSum = 0;
        for (int i = 0; i < 10; i++) {
          float p, r; getRawAccelAngle(p, r);
          pSum += p; rSum += r; delay(5);
        }
        float accPitch = (pSum / 10.0) - pitchOffsetLP;
        float accRoll  = (rSum / 10.0) - rollOffsetLP;

        evaluateAlarmAndMode(accPitch, accRoll);
        transmitReading(accPitch, accRoll);
      }
    }
  }
}