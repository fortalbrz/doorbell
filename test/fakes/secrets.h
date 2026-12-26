// dummy credentials: used by the host tests when doorbell/secrets.h does not exist
#pragma once
#define WIFI_SSID "test-ssid"
#define WIFI_PASSWORD "test-password"
#define MQTT_BROKER_ADDRESS "192.0.2.1"
#ifndef MQTT_USERNAME
#define MQTT_USERNAME "test-user"
#endif
#ifndef MQTT_PASSWORD
#define MQTT_PASSWORD "test-mqtt-password"
#endif
