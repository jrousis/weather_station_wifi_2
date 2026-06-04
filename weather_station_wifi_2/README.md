# Weather Station WiFi 2 (ESP32)

ESP32-based WiFi weather station firmware with local configuration UI, OTA updates, and periodic sensor uploads.

## Features
- WiFi STA with fallback AP + captive DNS
- Web UI via `ESPUI` for WiFi and user credentials
- OTA firmware updates via `esp32fota`
- Wind speed/direction sampling with interrupt-driven sensors
- Temperature/humidity via `DFRobot_SHT3x`
- Pressure/altitude via `DFRobot_ICP10111`
- Battery voltage monitoring (ADC + divider)
- Status LED (NeoPixel)
- Optional deep sleep for solar-powered deployments

## Hardware
- ESP32 (tested with NeoPixel on GPIO `48`)
- Wind speed sensor (rotation interrupt on GPIO `15`)
- Wind direction sensor (direction interrupt on GPIO `16`)
- SHT3x temperature/humidity sensor (I2C `SDA=21`, `SCL=22`)
- ICP10111 pressure/altitude sensor (I2C)
- Battery voltage divider to ADC on GPIO `14`

## Network / OTA
- AP fallback SSID: `rousis_hs`
- NTP server: `pool.ntp.org`
- OTA manifest: `http://smart-q.eu/fota/weather_station_wifi_2.json`

## Sampling & Upload
- Wind samples collected every `REPORT_PERIOD` (1 second)
- Buffer size: `WIND_SAMPLES` (100 samples)
- Aggregation + upload every `MEASUREMENT_TIME` seconds
- Upload endpoint: `http://smart-q.eu/weatherstation/wifiw2.php`

## Build & Flash
- IDE: Visual Studio + Visual Micro or Arduino IDE
- Target: ESP32
- Sketch: `weather_station_wifi_2\weather_station_wifi_2.ino`

## Configuration
WiFi credentials and UI login are stored in EEPROM. Use the web UI to update:
- WiFi SSID / Password
- User login / Password

## Notes
- Deep sleep is enabled when `SOLAR_PANEL` is set to `1`
- Watchdog is enabled (`WDT_TIMEOUT = 10` seconds)