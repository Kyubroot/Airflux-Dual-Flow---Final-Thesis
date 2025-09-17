/*******************************************************
  main.ino
  – SCD40 CO₂ (I²C)
  – SDS011 PM₂.₅/PM₁₀ (UART1)
  – SHT31 Temp/Humidity (I²C)
  – SGP40 VOC (I²C)
  – Nextion on HardwareSerial2 (pins 16=RX2, 17=TX2)
  – Cloud calibration, fan control, SD logging
  – Wi‑Fi status on t16; SD status on t17; 
    Sensor‑init status on t18; Fan mode on t19 (page0)
*******************************************************/
#include <Update.h> 
#include <Wire.h>
#include <WiFi.h>
#include <SparkFun_SCD4x_Arduino_Library.h>
#include <SDS011.h>
#include <Adafruit_SGP40.h>
#include <Adafruit_SHT31.h>
#include <SD.h>                      // <--- for SD.begin
#include "fan_control.h"
#include "datalog.h"
#include "thingProperties.h"
#include <Preferences.h>

// Pin definitions
#define SDS011_RX_PIN   32
#define SDS011_TX_PIN   33
#define NEXTION_RX_PIN  16  // ESP32 RX2
#define NEXTION_TX_PIN  17  // ESP32 TX2

// Calibration persistence
static void saveCalibrationFactor(float f) {
  Preferences p; p.begin("calib", false);
  p.putFloat("co2_factor", f); p.end();
}
static void savePM25CalibrationFactor(float f) {
  Preferences p; p.begin("calib", false);
  p.putFloat("pm25_factor", f); p.end();
}

// Sensor objects
SCD4x          scd;
HardwareSerial sdsSerial(1);
SDS011         sds;
Adafruit_SHT31 sht31 = Adafruit_SHT31();
Adafruit_SGP40 sgp40;

// Raw readings
uint16_t rawCO2_value   = 0;
float    pm25_raw_value = -1, pm10_raw_value = -1;
float    lastGoodPm25   = -1, lastGoodPm10   = -1;

// Status flags
bool sdInitSuccess = false;
bool scdOk         = false;
bool sdsOk         = false;
bool shtOk         = false;
bool sgpOk         = false;

// Send a text update to Nextion
inline void sendToNextion(const String &obj, const String &txt) {
  Serial2.print(obj + ".txt=\"" + txt + "\"");
  Serial2.write(0xFF);
  Serial2.write(0xFF);
  Serial2.write(0xFF);
}

// Forward declarations
void setupSensors();
void readSensors();
void updateNextionDisplay();

void setup() {
  Serial.begin(115200);
  delay(1000);

  // — Cloud & calibration load —
  initProperties();
  ArduinoCloud.begin(ArduinoIoTPreferredConnection);
  setDebugMessageLevel(2);
  ArduinoCloud.printDebugInfo();
  {
    float c = loadCO2CalibrationFactor();
    if (c > 0) co2CalFactor = c;
    float p = loadPM25CalibrationFactor();
    if (p > 0) pM25CalFactor = p;
  }

  // — Nextion on HardwareSerial2 —
  Serial2.begin(9600, SERIAL_8N1, NEXTION_RX_PIN, NEXTION_TX_PIN);

  // — Sensors & fan setup —
  setupSensors();
  setupFan();

  // — SD logging init (no halt on failure) —
  setupDataLogging();                       // Initialize RTC, try creating data.csv
  sdInitSuccess = SD.begin(SD_CS);          // Actually detect card presence

  Serial.println("→ Setup complete");
}

void loop() {
  ArduinoCloud.update();
  readSensors();
  controlFan();
  updateNextionDisplay();

  // Log readings — pass calibrated pm25value instead of raw
  logData(
    (int)rawCO2_value,
    pm25value,           // calibrated PM₂.₅
    pm10_raw_value,
    (uint16_t)vocIndex,
    temperature,
    humidity
  );

  delay(2000);
}

void setupSensors() {
  Wire.begin();

  // SCD40 CO₂
  scdOk = scd.begin(Wire);
  if (scdOk) { scd.startPeriodicMeasurement(); Serial.println("✔️ SCD40 OK"); }
  else       Serial.println("⚠️ SCD40 init failed!");

  // SDS011 PM₂.₅/PM₁₀
  sdsSerial.begin(9600, SERIAL_8N1, SDS011_RX_PIN, SDS011_TX_PIN);
  sds.begin(&sdsSerial);
  delay(500);
  {
    float p25, p10;
    sdsOk = (sds.read(&p25, &p10) == 0);
    if (sdsOk) { lastGoodPm25 = p25; lastGoodPm10 = p10; Serial.println("✔️ SDS011 OK"); }
    else       Serial.println("⚠️ SDS011 init/read failed!");
  }

  // SHT31 T/H
  shtOk = sht31.begin(0x44);
  if (shtOk) Serial.println("✔️ SHT31 OK");
  else       Serial.println("⚠️ SHT31 init failed!");

  // SGP40 VOC
  sgpOk = sgp40.begin();
  if (sgpOk) Serial.println("✔️ SGP40 OK");
  else       Serial.println("⚠️ SGP40 init failed!");

  Serial.println("→ setupSensors() complete");
}

void readSensors() {
  if (!scd.readMeasurement()) Serial.println("SCD40 Waiting new data");
  rawCO2_value = scd.getCO2();
  co2ppm       = rawCO2_value * co2CalFactor;

  if (sds.read(&pm25_raw_value, &pm10_raw_value) == 0) {
    lastGoodPm25 = pm25_raw_value;
    lastGoodPm10 = pm10_raw_value;
  } else {
    pm25_raw_value = lastGoodPm25;
    pm10_raw_value = lastGoodPm10;
    Serial.println("⚠️ SDS011 read error; using last good values");
  }
  pm25value = pm25_raw_value * pM25CalFactor;

  vocIndex    = sgp40.measureVocIndex();
  temperature = sht31.readTemperature();
  humidity    = sht31.readHumidity();

  // Single‑line debug
  Serial.print("| CO₂ raw: ");   Serial.print(rawCO2_value);
  Serial.print("  calib: ");      Serial.print((int)co2ppm);
  Serial.print(" | PM₂.₅ raw: "); Serial.print(pm25_raw_value,1);
  Serial.print("  calib: ");      Serial.print(pm25value,1);
  Serial.print(" | VOC: ");       Serial.print((int)vocIndex);
  Serial.print(" | T: ");         Serial.print(temperature,1);
  Serial.print(" | H: ");         Serial.print(humidity,1);
  Serial.println(" |");
}

void updateNextionDisplay() {
  // Wi‑Fi status on t16
  int w = WiFi.status();
  String ws = (w == WL_CONNECTED)   ? "OK"
              : (w == WL_IDLE_STATUS) ? "..."
              : "x";
  sendToNextion("page0.t16", ws);

  // SD card status on t17
  sendToNextion("page0.t17", sdInitSuccess ? "OK" : "Fail");

  // Sensor‑init status on t18
  String ss = "OK";
  if (!scdOk)      ss = "CO2 fail";
  else if (!sdsOk) ss = "PM25 fail";
  else if (!shtOk) ss = "SHT fail";
  else if (!sgpOk) ss = "VOC fail";
  sendToNextion("page0.t18", ss);

  // Fan mode on t19
  sendToNextion("page0.t19", manualOverideEnable ? "MAN" : "AUTO");

  // Air quality status & readings on t0–t5
  String status = "SAFE";
  if      (co2ppm > 1000 || pm25value > 35.0 || vocIndex > 300) status = "BAD";
  else if (co2ppm >  600 || (pm25value > 25 && pm25value <= 35) ||
           (vocIndex > 160 && vocIndex <= 300))                 status = "MODERATE";

  sendToNextion("page0.t8",  String((int)co2ppm));
  sendToNextion("page0.t7",  String(pm25value,1));
  sendToNextion("page0.t9",  String((int)vocIndex));
  sendToNextion("page0.t10",  String(temperature,1) + " C");
  sendToNextion("page0.t11",  String(humidity,1)    + " %");
  sendToNextion("page0.t5",  status);
}

// Cloud callbacks
void onCo2CalFactorChange() {
  Serial.print("Cloud → CO₂ factor: "); Serial.println(co2CalFactor);
  saveCalibrationFactor(co2CalFactor);
}
void onPM25CalFactorChange() {
  Serial.print("Cloud → PM₂.₅ factor: "); Serial.println(pM25CalFactor);
  savePM25CalibrationFactor(pM25CalFactor);
}
// (Other callbacks…)
void onCo2PpmChange()            {}
void onPm25ValueChange()         {}
void onVocIndexChange()          {}
void onTemperatureChange()       {}
void onHumidityChange()          {}
void onManualFanStateChange()    { setManualOverride(manualOverideEnable, manualFanState); }
void onManualOverideEnableChange(){ setManualOverride(manualOverideEnable, manualFanState); }
