#ifndef DATALOG_H
#define DATALOG_H

#include <Wire.h>
#include "RTClib.h"
#include <SD.h>
#include <SPI.h>
#include <Preferences.h>

#define SD_CS 5

extern bool sdInitSuccess;  // defined in main.ino

RTC_DS3231 rtc;
File dataFile;

// -----------------------
// Calibration Loaders
// -----------------------
static inline float loadCO2CalibrationFactor() {
  Preferences prefs;
  prefs.begin("calib", true);
  float f = prefs.getFloat("co2_factor", 1.0);
  prefs.end();
  return f;
}

static inline float loadPM25CalibrationFactor() {
  Preferences prefs;
  prefs.begin("calib", true);
  float f = prefs.getFloat("pm25_factor", 1.0);
  prefs.end();
  return f;
}

// -----------------------
// Initialize RTC & SD
// -----------------------
inline void setupDataLogging() {
  // I2C for RTC
  Wire.begin(21, 22);

  // RTC init
  Serial.println("Initializing RTC DS3231...");
  if (!rtc.begin()) {
    Serial.println("RTC init failed!");
  } else {
    Serial.println("RTC OK");
    if (rtc.lostPower()) {
      Serial.println("RTC lost power; setting compile time");
      rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));
    }
  }

  // SD init
  Serial.println("Initializing SD card...");
  if (!SD.begin(SD_CS)) {
    Serial.println("SD card init failed!");
    sdInitSuccess = false;
  } else {
    Serial.println("SD card initialized.");
    sdInitSuccess = true;

    // Create file & header if missing
    if (!SD.exists("/data.csv")) {
      dataFile = SD.open("/data.csv", FILE_WRITE);
      if (dataFile) {
        dataFile.println("Timestamp,CO2 (ppm),PM2.5 (ug/m3),PM10 (ug/m3),VOC,Temperature (C),Humidity (%)");
        dataFile.close();
      } else {
        Serial.println("Error creating data.csv");
      }
    }
  }
}

// -----------------------
// Append a line to CSV
// -----------------------
inline void logData(int co2_raw,
                    float pm25_calibrated,
                    float pm10,
                    uint16_t voc,
                    float temperature,
                    float humidity) 
{
  if (!sdInitSuccess) {
    // Skip logging if SD not present
    return;
  }

  // Apply CO₂ calibration here; PM₂.₅ is already calibrated
  float co2Factor = loadCO2CalibrationFactor();
  int   calibratedCO2 = (int)(co2_raw * co2Factor);
  float calibratedPM25 = pm25_calibrated;

  // Build timestamp
  DateTime now = rtc.now();
  char ts[20];
  sprintf(ts, "%04d-%02d-%02d %02d:%02d:%02d",
          now.year(), now.month(), now.day(),
          now.hour(), now.minute(), now.second());

  // Append to file
  dataFile = SD.open("/data.csv", FILE_APPEND);
  if (dataFile) {
    dataFile.print(ts);            dataFile.print(",");
    dataFile.print(calibratedCO2); dataFile.print(",");
    dataFile.print(calibratedPM25);dataFile.print(",");
    dataFile.print(pm10);          dataFile.print(",");
    dataFile.print(voc);           dataFile.print(",");
    dataFile.print(temperature);   dataFile.print(",");
    dataFile.println(humidity);
    dataFile.close();
  } else {
    Serial.println("Error opening data.csv");
  }
}

#endif // DATALOG_H
