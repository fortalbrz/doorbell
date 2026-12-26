//------------------------------------------------------------------------------------------------------------------
//
// Doorbell configuration
//
// Network credentials live in "secrets.h" (see "secrets.example.h").
// Every option can be edited here or overridden with a compiler flag (e.g., -DDEBUG_MODE=true).
//
//------------------------------------------------------------------------------------------------------------------
#pragma once

#if __has_include("secrets.h")
#include "secrets.h"
#else
#error "Missing credentials: copy doorbell/secrets.example.h to doorbell/secrets.h and fill in your values"
#endif

//
// features
//
// serial monitor debugging messages
#ifndef DEBUG_MODE
#define DEBUG_MODE false
#endif
// runs a wiring test routine instead of the doorbell (testing only)
#ifndef WIRING_TEST_MODE
#define WIRING_TEST_MODE false
#endif
// buzzer code (disable to not use a buzzer)
#ifndef USE_BUZZER
#define USE_BUZZER true
#endif
// plays a tune on doorbell press, or a single beep if disabled (requires a buzzer)
#ifndef PLAY_TUNES
#define PLAY_TUNES true
#endif
// doorbell tune: -1: random, 0: star wars, 1: darth vader, 2: tetris, 3: super mario bros,
// 4: game of thrones, 5: godfather
#ifndef DOORBELL_TUNE
#define DOORBELL_TUNE -1
#endif
// notifies when the "open front door" button is pressed while disabled
#ifndef USE_ALARM_TOPIC
#define USE_ALARM_TOPIC false
#endif

//
// MQTT
//
// for more than one doorbell on the same broker: use a distinct device id and distinct topics on each one
#ifndef MQTT_BROKER_PORT
#define MQTT_BROKER_PORT 1883
#endif
// MQTT session identifier: must be unique on the broker
#ifndef MQTT_DEVICE_ID
#define MQTT_DEVICE_ID "doorbell_1fmo43iowerwe23"
#endif
// doorbell ringing notification
#ifndef MQTT_RINGING_TOPIC
#define MQTT_RINGING_TOPIC "doorbell/ring"
#endif
// commands sent to the doorbell (e.g., open the front door)
#ifndef MQTT_COMMAND_TOPIC
#define MQTT_COMMAND_TOPIC "doorbell/cmd"
#endif
// relays and button states, as JSON
#ifndef MQTT_STATUS_TOPIC
#define MQTT_STATUS_TOPIC "doorbell/status"
#endif
// online/offline (home assistant "unavailable" state)
#ifndef MQTT_AVAILABILITY_TOPIC
#define MQTT_AVAILABILITY_TOPIC "doorbell/available"
#endif
// disabled "open front door" button pressed (see USE_ALARM_TOPIC)
#ifndef MQTT_ALARM_TOPIC
#define MQTT_ALARM_TOPIC "doorbell/alarm"
#endif

//
// timers, in milliseconds
//
#define MQTT_STATUS_RINGING_TIME 30000    // time until the "ring" and "alarm" states return to "off"
#define MQTT_STATUS_UPDATE_TIME 300000    // interval between periodic status updates
#define MQTT_AVAILABILITY_TIME 60000      // interval between availability messages
#define BUTTON_SINGLE_PUSH_TIME 3000      // minimum time between two presses of the same push button
#define BUTTON_SETTLE_TIME 50             // contact bounce time after a push button is released
#define DOOR_RELAY_POWER_ON_TIME 1500     // front door relay power on time (pulsed)
#define BUZZER_POWER_ON_TIME 800          // beep duration on doorbell press (PLAY_TUNES as false)
#define RECONNECT_TIME 5000               // interval between MQTT connection attempts and between error beeps
#define WIFI_RETRY_TIME 30000             // time without Wi-fi until the connection is restarted from scratch
#define NETWORK_TIMEOUT 2000              // longest wait for each network operation: the main loop is blocked meanwhile
#define SERIAL_BAUDRATE 9600              // serial monitor baud rate (only for debugging)

//
// NodeMCU pinout
//
#define DOORBELL_BUTTON_PIN D1
#define DOOR_RELAY_PIN D2
#define OPEN_DOOR_BUTTON_PIN D3           // (remark: boot fails if D3 is low - do not hold the button on power up)
#define RELAY_04_PIN D4                   // (remark: boot fails if D4 is low - also connected to the built-in LED)
#define LIGHT_RELAY_PIN D5
#define RELAY_03_PIN D6
#define BUZZER_PIN D7
