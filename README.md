# Airflux-Dual-Flow---Final-Thesis
IoT-Based Air Exchanger system for indoor air quality management. Built with ESP32, sensors (CO₂, PM2.5, VOC, temp, humidity), and Arduino IoT Cloud. Features automated fan control, SD card logging, LCD display, and remote monitoring for computer labs.

IoT-Based Air Exchanger for Indoor Air Quality Management

This project is an IoT-powered air exchanger designed for **computer laboratories and small rooms**. It uses an **ESP32 microcontroller** to monitor air quality (CO₂, PM2.5, VOC, temperature, humidity) and control a ventilation fan automatically. Data is logged locally to an SD card and published to the **Arduino IoT Cloud** for remote monitoring.

---

##  Features
- 📊 **Real-time sensor monitoring**: CO₂, PM2.5, PM10, VOC, temperature, and humidity  
- 💾 **Data logging**: Saves readings with timestamps to an SD card in CSV format  
- ☁️ **Arduino IoT Cloud integration**: Remote monitoring and control  
- 🔄 **Automated fan control**: Relay-based, with safe, moderate, and dangerous thresholds  
- 🎛️ **Manual override**: Enable/disable fan control remotely via the IoT Cloud  
- 🕒 **Real-Time Clock (RTC)**: Accurate timestamping using DS3231  

---

##  Hardware Requirements
- **ESP32 Devkit V1**
- **CO₂ Sensor**  (SCD-41 Sensor)  
- **PM2.5 / PM10 Sensor** (Nova fitness SDS011 PM sensor)
- **VOC Sensor** (SGP 40 Sensor)
- **Temperature & humidity Sensor (SHT-31 Sensor)
- **RTC DS3231**
- **MicroSD card module** (CS pin = GPIO 5)
- **Relay module** (fan control, GPIO 27)
- **Ventilation fan**

---

##  Code Structure
- **`SensorBox_Save25.ino`** → Main Arduino sketch  
- **`thingProperties.h`** → Auto-generated Arduino IoT Cloud properties (variables, WiFi credentials):contentReference[oaicite:0]{index=0}  
- **`arduino_secrets.h`** → Stores WiFi SSID, password, and device key:contentReference[oaicite:1]{index=1}  
- **`datalog.h`** → Handles RTC + SD card initialization and CSV logging:contentReference[oaicite:2]{index=2}  
- **`fan_control.h`** → Fan relay logic (automatic thresholds + manual override):contentReference[oaicite:3]{index=3}  

---

##  How It Works
1. **Setup**  
   - Initializes RTC and SD card  
   - Connects to WiFi & Arduino IoT Cloud  

2. **Data Collection**  
   - Reads raw values from sensors  
   - Applies calibration factors (stored in ESP32 preferences memory)  

3. **Data Logging**  
   - Saves values to `/data.csv` on SD card with timestamps  

4. **Cloud Sync**  
   - Publishes values to Arduino IoT Cloud dashboard  
   - Allows user to toggle fan or override settings remotely  

5. **Fan Control**  
   - Automatically turns **ON** when any sensor exceeds *dangerous* limits  
   - Turns **OFF** when all readings are within *safe* limits  
   - Stays unchanged in *moderate* range  
   - Manual override available via IoT Cloud  

---
