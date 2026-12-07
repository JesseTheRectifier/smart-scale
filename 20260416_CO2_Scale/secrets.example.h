#pragma once
// Copy this file to secrets.h (same folder) and fill in your own values.
// secrets.h is listed in .gitignore so your credentials stay out of git.

#define WIFI_SSID          "your-wifi-ssid"
#define WIFI_PASSWORD      "your-wifi-password"

#define MQTT_SERVER        "192.168.1.100"
#define MQTT_PORT          1883
#define MQTT_USER          ""   // Leave empty if no auth
#define MQTT_PASS          ""   // Leave empty if no auth
#define MQTT_CLIENT_ID     "fermenter_scale"

#define MQTT_SCALE_TOPIC   "brewery/fermenter/scale"
#define MQTT_SETTING_TOPIC "brewery/fermenter/scale/set"
