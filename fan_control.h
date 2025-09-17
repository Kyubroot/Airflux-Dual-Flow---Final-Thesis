#ifndef FAN_CONTROL_H
#define FAN_CONTROL_H

#include <Arduino.h>

// Externals (defined in main.ino / thingProperties.h)
extern float co2ppm;             // calibrated CO₂ in ppm
extern float pm25value;          // calibrated PM₂.₅ in µg/m³
extern float vocIndex;           // VOC index
extern bool  manualFanState;     // true=ON, false=OFF
extern bool  manualOverideEnable;// if true, ignore sensor logic

#define FAN_RELAY_PIN 27         // GPIO driving your fan relay

// Safe and dangerous thresholds
static constexpr float CO2_SAFE_LIMIT       = 600.0;
static constexpr float PM25_SAFE_LIMIT      = 25.0;
static constexpr float VOC_SAFE_LIMIT       = 100.0;
static constexpr float CO2_DANGEROUS_LIMIT  = 1000.0;
static constexpr float PM25_DANGEROUS_LIMIT = 35.0;
static constexpr float VOC_DANGEROUS_LIMIT  = 300.0;

// -----------------------------------------------------------------------------
// Call this (from Serial or your cloud callback) to flip into manual mode
// -----------------------------------------------------------------------------
inline void setManualOverride(bool enable, bool state) {
  manualOverideEnable = enable;
  manualFanState      = state;
  Serial.print("Manual Override ");
  Serial.print(enable ? "ENABLED" : "DISABLED");
  if (enable) {
    Serial.print("  → Fan ");
    Serial.println(state ? "ON" : "OFF");
  } else {
    Serial.println();
  }
}

// -----------------------------------------------------------------------------
// Must be called once in setup()
// -----------------------------------------------------------------------------
inline void setupFan() {
  pinMode(FAN_RELAY_PIN, OUTPUT);
  digitalWrite(FAN_RELAY_PIN, LOW);
}

// -----------------------------------------------------------------------------
// Call every loop() to drive the fan:
// - Turn ON only if any sensor exceeds its DANGEROUS limit
// - Turn OFF only if all sensors are within their SAFE limits
// - Do nothing (maintain previous state) if in MODERATE range
// -----------------------------------------------------------------------------
inline void controlFan() {
  static bool lastFanOn = false;  // track previous state across calls

  // 1) Manual override
  if (manualOverideEnable) {
    digitalWrite(FAN_RELAY_PIN, manualFanState ? HIGH : LOW);
    lastFanOn = manualFanState;
    Serial.print("Fan Manual: ");
    Serial.println(manualFanState ? "ON" : "OFF");
    return;
  }

  // 2) Determine ranges
  bool isBad    = (co2ppm   > CO2_DANGEROUS_LIMIT)
               || (pm25value> PM25_DANGEROUS_LIMIT)
               || (vocIndex > VOC_DANGEROUS_LIMIT);

  bool isSafe   = (co2ppm   <= CO2_SAFE_LIMIT)
               && (pm25value<= PM25_SAFE_LIMIT)
               && (vocIndex <= VOC_SAFE_LIMIT);

  // 3) Act based on ranges
  if (isBad) {
    if (!lastFanOn) {
      digitalWrite(FAN_RELAY_PIN, HIGH);
      lastFanOn = true;
      Serial.print("Fan ON (BAD)  | CO2="); Serial.print((int)co2ppm);
      Serial.print("  PM2.5="); Serial.print(pm25value,1);
      Serial.print("  VOC=");   Serial.println((int)vocIndex);
    }
  }
  else if (isSafe) {
    if (lastFanOn) {
      digitalWrite(FAN_RELAY_PIN, LOW);
      lastFanOn = false;
      Serial.print("Fan OFF (SAFE)| CO2<="); Serial.print((int)CO2_SAFE_LIMIT);
      Serial.print("  PM2.5<="); Serial.print(PM25_SAFE_LIMIT,1);
      Serial.print("  VOC<=");   Serial.println((int)VOC_SAFE_LIMIT);
    }
  }
  else {
    // MODERATE: do nothing, keep previous state
    Serial.print("Fan Unchanged (MODERATE): ");
    Serial.println(lastFanOn ? "ON" : "OFF");
  }
}

#endif // FAN_CONTROL_H
