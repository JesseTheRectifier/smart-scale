# smart-scale
A connected scale for measuring the weight of kegs, fermenters, and CO2 tanks

## Fermenter / CO2 scale (`20260416_CO2_Scale`)

ESP32 + HX711 load cell sketch that publishes readings over MQTT once per second.

### Setup

1. Copy `20260416_CO2_Scale/secrets.example.h` to `20260416_CO2_Scale/secrets.h` and fill in your WiFi, MQTT broker and topic settings.
2. Install the libraries: `PubSubClient`, `HX711`, `ArduinoJson`.
3. Set `HX711_DT` / `HX711_CLK` to match your wiring, then build and upload.

### Published payload

Published to `MQTT_SCALE_TOPIC` as JSON:

```json
{"weight":1234.56,"ip":"192.168.1.57","rssi":-62}
```

- `weight` – calibrated weight (grams)
- `ip` – the device's current IP address
- `rssi` – WiFi signal strength in dBm

### Settings topic

Send JSON to `MQTT_SETTING_TOPIC` to adjust the scale at runtime:

- `{"averagingSamples": 10}` – number of HX711 readings averaged per sample
- `{"zero": true}` – tare using the current raw reading
- `{"calWeight": 1000}` – calibrate with a known weight (grams) on the scale

The zero point and calibration factor set by `zero` and `calWeight` are saved to the ESP32's flash (Preferences) and restored on boot, so calibration survives power cycles. The values in the sketch are only used until the first calibration is saved. `averagingSamples` is not saved and resets on reboot.
