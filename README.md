# IoT Smart Irrigation System (ESP8266)

An IoT-based smart irrigation and soil moisture monitoring system using ESP8266 (NodeMCU), soil moisture sensor, relay, and a web dashboard.

## Features
- Real-time soil moisture monitoring
- Automatic irrigation using threshold (Auto Mode)
- Manual watering from dashboard
- Web-based control panel (HTML/CSS/JS)
- Works with real hardware or mock mode

## Hardware
- ESP8266 NodeMCU
- Soil moisture sensor (Analog A0)
- Relay module (Pump control)
- Mini water pump
- Buzzer (optional)

## Project Structure
- `firmware/` → ESP8266 Arduino code
- `web-dashboard/` → Web dashboard files

## How it works
1. ESP8266 reads soil moisture from A0.
2. If moisture < threshold and Auto Mode ON → relay activates pump.
3. Dashboard communicates with ESP8266 over Wi-Fi to monitor and control system.

## Author
Abdulrahman Badr-aldeen
