//------------------------------------------------------------------------------------------------------------------
//
// DOOR BELL - Doorbell with Home Assistant
// NodeMCU 1.0 (ESP-12E module)
//⠀⠀⠀            ⠀⣀⡀
//⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⣾⡛⢻⣧
//⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⣠⣾⣿⣟⢷⣄
//⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⣸⣿⣿⣿⣿⣆⠹⣆
//⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⢰⣿⣿⣿⣿⣿⣿⡄⢹⡄
//⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⣿⣿⣿⣿⣿⣿⣿⡇⠈⣷
//⠀       ⠀⠀⣼⣿⣿⣿⣿⣿⣿⣿⣇⠀⢻⣇
//⠀      ⠀⢀⣼⣿⣿⣿⣿⣿⣿⣿⣿⣿⡄⠀⠻⣧⡀
//⠀      ⠀⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣷⠀⠀⠹⣷
//⠀      ⠀⠙⠛⠿⠿⢿⣿⣿⣿⣿⣿⣿⡿⠷⠶⠚⠋
//
//------------------------------------------------------------------------------------------------------------------
// source code: https://github.com/fortalbrz/doorbell
//
// Simple doorbell with NodeMCU: publishes MQTT notifications (e.g., to Home Assistant) when a push button is pressed,
// plays tunes on a buzzer and drives 4 relays (door lock, external light and two of general purpose).
//
// See README.md for materials, wiring, setup, MQTT topics, commands and usage examples.
//
// Files:
//  - config.h             features, MQTT topics, timers and pinout
//  - secrets.h            network credentials (create it from secrets.example.h)
//  - tunes.h              melodies
//
// Concurrency model:
//  - interrupt handlers only set a flag: MQTT, delay(), tone() and memory allocation are unsafe in interrupt context
//  - everything else runs on loop(), which never waits: the door pulse, the sounds and the reconnections are state
//    machines that compare millis() against the time of their last step
//  - network calls are the only ones able to block loop(): they are bounded by NETWORK_TIMEOUT, and no connection is
//    attempted while the front door relay is powered on
//
// References:
// [1] https://medium.com/@arthurmehl/como-usar-um-buzzer-no-nodemcu-40b46973e99b
// [2] https://www.makerhero.com/blog/controle-monitoramento-iot-nodemcu-e-mqtt/
// [3] https://projecthub.arduino.cc/tmekinyan/playing-popular-songs-with-arduino-and-a-buzzer-546f4a
// [4] https://github.com/robsoncouto/arduino-songs/blob/master/starwars/starwars.ino
// [5] https://newbiely.com/tutorials/esp8266/esp8266-pinout
//
//------------------------------------------------------------------------------------------------------------------
//
// Jorge Albuquerque (2024) - https://linkedin.com/in/jorgealbuquerque
// https://www.jorgealbuquerque.com
//
//------------------------------------------------------------------------------------------------------------------
#include "config.h"

#include <EEPROM.h>
#include <ESP8266WiFi.h>
#include <PubSubClient.h>

#if (USE_BUZZER == true && PLAY_TUNES == true)
  #include "tunes.h"
  static_assert(DOORBELL_TUNE < TUNES_COUNT, "DOORBELL_TUNE: unknown tune");
#endif

#if (DEBUG_MODE == true)
  #define DEBUG_PRINT(value) Serial.print(value)
  #define DEBUG_PRINTLN(value) Serial.println(value)
#else
  #define DEBUG_PRINT(value)
  #define DEBUG_PRINTLN(value)
#endif

//------------------------------------------------------------------------------------------------------------------
//
// types and globals
//
//------------------------------------------------------------------------------------------------------------------
struct Button {
  const uint8_t pin;
  volatile bool edge;    // set by the interrupt handler, cleared by loop()
  bool locked;           // ignoring presses (see BUTTON_SINGLE_PUSH_TIME)
  uint32_t pressedAt;    // last accepted press
  uint32_t downAt;       // last time seen pressed
};

struct Command {
  const char* name;
  void (*run)();
};

const uint8_t MAX_COMMAND_LENGTH = 31;
const int EEPROM_DOOR_BUTTON_ADDRESS = 0;   // 0: button disabled, any other value (e.g., erased flash): enabled

WiFiClient espClient;
PubSubClient MQTT(espClient);

Button _doorbellButton = { DOORBELL_BUTTON_PIN, false, false, 0, 0 };
Button _openDoorButton = { OPEN_DOOR_BUTTON_PIN, false, false, 0, 0 };

bool _ringing = false;            // ringing state
bool _alarm = false;              // alarm state
bool _doorOn = false;             // front door relay state
bool _lightOn = false;            // external light state
bool _relay3On = false;           // relay 3 state
bool _relay4On = false;           // relay 4 state
bool _enablesDoorOpen = true;     // enables/disables the physical button to open the front door

uint32_t _lastAvailabilityTime = 0;
uint32_t _lastStatusUpdateTime = 0;
uint32_t _lastRingTime = 0;
uint32_t _lastAlarmTime = 0;
uint32_t _lastDoorOpenTime = 0;

bool _mqttAttempted = false;      // an MQTT connection was already attempted since the Wi-fi is up
uint32_t _lastMqttAttemptTime = 0;
uint32_t _lastWiFiWarningTime = 0;
uint32_t _lastWiFiBeginTime = 0;

//------------------------------------------------------------------------------------------------------------------
//
// prototypes
//
//------------------------------------------------------------------------------------------------------------------
void onDoorBell();
void onOpenDoor();
bool wasPressed(Button& button);
void pressDoorbell();
void pressOpenDoor();
void ring(bool state);
void setAlarm(bool state);
void openDoor();
void updateDoor();
void setRelay(uint8_t pin, bool state);
void enableDoorButton(bool state);
void onMessage(char* topic, byte* payload, unsigned int length);
void updateStates();
void sendAvailability();
void updateMQTT();
void startWiFi();
void maintainConnection();
bool connectMQTT();
void playTune(uint8_t song);
void playRandomTune();
void beep(uint8_t n, uint32_t time);
void stopSound();
void updateSound();
void wait(uint32_t time);
void wiringTest();

//------------------------------------------------------------------------------------------------------------------
//
// main functions
//
//------------------------------------------------------------------------------------------------------------------

void setup() {
  //
  // initialization
  //
  #if (DEBUG_MODE == true)
    Serial.begin(SERIAL_BAUDRATE);
  #endif
  DEBUG_PRINTLN(F("\n-- Debug Mode --"));

  // relays are active LOW: sets the level before the pin mode, otherwise they are powered on for an instant
  for (const uint8_t pin : { DOOR_RELAY_PIN, LIGHT_RELAY_PIN, RELAY_03_PIN, RELAY_04_PIN }) {
    digitalWrite(pin, HIGH);
    pinMode(pin, OUTPUT);
  }

  // the "open front door" button must stay disabled after a power failure
  EEPROM.begin(1);
  _enablesDoorOpen = EEPROM.read(EEPROM_DOOR_BUTTON_ADDRESS) != 0;

  // push buttons
  pinMode(DOORBELL_BUTTON_PIN, INPUT_PULLUP);
  pinMode(OPEN_DOOR_BUTTON_PIN, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(DOORBELL_BUTTON_PIN), onDoorBell, FALLING);
  attachInterrupt(digitalPinToInterrupt(OPEN_DOOR_BUTTON_PIN), onOpenDoor, FALLING);

  // starting beep
  pinMode(BUZZER_PIN, OUTPUT);
  beep(1, 100);

  #if (WIRING_TEST_MODE == false)
    // the connections are completed by loop(): the doorbell also works offline
    espClient.setTimeout(NETWORK_TIMEOUT);
    MQTT.setSocketTimeout(NETWORK_TIMEOUT / 1000);
    MQTT.setServer(MQTT_BROKER_ADDRESS, MQTT_BROKER_PORT);
    MQTT.setCallback(onMessage);
    WiFi.mode(WIFI_STA);
    startWiFi();
    _lastWiFiWarningTime = millis();
  #endif
}

void loop() {
  //
  // main loop: none of these functions wait
  //
  #if (WIRING_TEST_MODE == true)
    wiringTest();
  #else
    if (wasPressed(_doorbellButton))
      pressDoorbell();
    if (wasPressed(_openDoorButton))
      pressOpenDoor();

    updateDoor();
    updateSound();
    maintainConnection();
    updateMQTT();

    // lets the Wi-fi stack run
    delay(1);
  #endif
}

//------------------------------------------------------------------------------------------------------------------
//
// push buttons
//
//------------------------------------------------------------------------------------------------------------------

IRAM_ATTR void onDoorBell() {
  // ISR: keep it minimal (see "concurrency model")
  _doorbellButton.edge = true;
}

IRAM_ATTR void onOpenDoor() {
  // ISR: keep it minimal (see "concurrency model")
  _openDoorButton.edge = true;
}

bool wasPressed(Button& button) {
  //
  // Checks for a new button press: contact bounces and repeated presses are ignored
  //
  const uint32_t now = millis();

  if (digitalRead(button.pin) == LOW)
    button.downAt = now;

  if (button.locked && (now - button.pressedAt) >= BUTTON_SINGLE_PUSH_TIME && (now - button.downAt) >= BUTTON_SETTLE_TIME)
    button.locked = false;

  if (!button.edge)
    return false;

  button.edge = false;
  if (button.locked)
    return false;

  button.locked = true;
  button.pressedAt = now;
  button.downAt = now;
  return true;
}

void pressDoorbell() {
  //
  // On doorbell pressed: notifies and plays a tune (even if offline)
  //
  ring(true);
  #if (DOORBELL_TUNE >= 0)
    playTune(DOORBELL_TUNE);
  #else
    playRandomTune();
  #endif
}

void pressOpenDoor() {
  //
  // On physical "open front door" button pressed
  //
  if (_enablesDoorOpen)
    openDoor();
  else
    setAlarm(true);
}

//------------------------------------------------------------------------------------------------------------------
//
// actions
//
//------------------------------------------------------------------------------------------------------------------

void ring(bool state) {
  //
  // Sets the ringing state. If offline, it's published on the next connection
  //
  _ringing = state;
  if (state)
    _lastRingTime = millis();
  MQTT.publish(MQTT_RINGING_TOPIC, state ? "on" : "off");
}

void setAlarm(bool state) {
  //
  // Sets the alarm state: the physical "open front door" button was pressed while disabled
  //
  #if (USE_ALARM_TOPIC == true)
    _alarm = state;
    if (state)
      _lastAlarmTime = millis();
    MQTT.publish(MQTT_ALARM_TOPIC, state ? "on" : "off");
  #else
    (void)state;
  #endif
}

void openDoor() {
  //
  // Opens the front door (pulsed): updateDoor() ends the pulse
  //
  if (_doorOn)
    return;
  setRelay(DOOR_RELAY_PIN, true);
  _lastDoorOpenTime = millis();
}

void updateDoor() {
  //
  // Powers off the front door relay at the end of the pulse
  //
  if (_doorOn && (millis() - _lastDoorOpenTime) >= DOOR_RELAY_POWER_ON_TIME)
    setRelay(DOOR_RELAY_PIN, false);
}

void setRelay(uint8_t pin, bool state) {
  //
  // Sets a relay state (on/off)
  //
  digitalWrite(pin, state ? LOW : HIGH);   // relays are active LOW
  DEBUG_PRINT(F(" - relay on pin "));
  DEBUG_PRINT(pin);
  DEBUG_PRINTLN(state ? F(": on") : F(": off"));

  switch (pin) {
    case DOOR_RELAY_PIN:
      _doorOn = state;
      return;   // pulsed: not part of the status
    case LIGHT_RELAY_PIN:
      _lightOn = state;
      break;
    case RELAY_03_PIN:
      _relay3On = state;
      break;
    case RELAY_04_PIN:
      _relay4On = state;
      break;
  }
  updateStates();
}

void enableDoorButton(bool state) {
  //
  // Enables/disables the physical "open front door" button (survives a power failure)
  //
  _enablesDoorOpen = state;
  EEPROM.write(EEPROM_DOOR_BUTTON_ADDRESS, state ? 1 : 0);
  EEPROM.commit();   // the flash is written only if the value has changed
  updateStates();
}

//------------------------------------------------------------------------------------------------------------------
//
//  MQTT
//
//------------------------------------------------------------------------------------------------------------------

const Command COMMANDS[] = {
  { "open door",      [] { openDoor(); } },
  { "light on",       [] { setRelay(LIGHT_RELAY_PIN, true); } },
  { "light off",      [] { setRelay(LIGHT_RELAY_PIN, false); } },
  { "relay3 on",      [] { setRelay(RELAY_03_PIN, true); } },
  { "relay3 off",     [] { setRelay(RELAY_03_PIN, false); } },
  { "relay4 on",      [] { setRelay(RELAY_04_PIN, true); } },
  { "relay4 off",     [] { setRelay(RELAY_04_PIN, false); } },
  { "open door on",   [] { enableDoorButton(true); } },
  { "open door off",  [] { enableDoorButton(false); } },
  { "ring",           [] { pressDoorbell(); } },
  { "refresh",        [] { updateStates(); } },
  { "play",           [] { playRandomTune(); } },
  { "play sw",        [] { playTune(0); } },
  { "play dv",        [] { playTune(1); } },
  { "play tetris",    [] { playTune(2); } },
  { "play mario",     [] { playTune(3); } },
  { "play got",       [] { playTune(4); } },
  { "play gf",        [] { playTune(5); } },
};

void onMessage(char*, byte* payload, unsigned int length) {
  //
  // On MQTT message: runs from MQTT.loop(), thus the commands can't wait either
  //
  if (length > MAX_COMMAND_LENGTH)
    return;

  char message[MAX_COMMAND_LENGTH + 1];
  memcpy(message, payload, length);
  message[length] = '\0';
  DEBUG_PRINT(F(" - mqtt command: "));
  DEBUG_PRINTLN(message);

  for (const Command& command : COMMANDS) {
    if (strcmp(message, command.name) == 0) {
      command.run();
      return;
    }
  }
}

void updateStates() {
  //
  // Publishes the relays and button states. Retained: Home Assistant gets it right after a restart
  //
  char message[96];
  snprintf(message, sizeof(message), "{\"light\": \"%s\", \"relay3\": \"%s\", \"relay4\": \"%s\", \"enabled\": \"%s\" }",
           _lightOn ? "on" : "off", _relay3On ? "on" : "off", _relay4On ? "on" : "off", _enablesDoorOpen ? "on" : "off");
  MQTT.publish(MQTT_STATUS_TOPIC, message, true);
  _lastStatusUpdateTime = millis();
}

void sendAvailability() {
  // the broker publishes "offline" by itself when the connection is lost (see connectMQTT)
  MQTT.publish(MQTT_AVAILABILITY_TOPIC, "online", true);
  _lastAvailabilityTime = millis();
}

void updateMQTT() {
  //
  // Receives the MQTT commands and sends the timed messages
  //
  // these states expire even if offline
  if (_ringing && (millis() - _lastRingTime) >= MQTT_STATUS_RINGING_TIME)
    ring(false);
  if (_alarm && (millis() - _lastAlarmTime) >= MQTT_STATUS_RINGING_TIME)
    setAlarm(false);

  if (!MQTT.loop())
    return;

  if ((millis() - _lastAvailabilityTime) >= MQTT_AVAILABILITY_TIME)
    sendAvailability();
  if ((millis() - _lastStatusUpdateTime) >= MQTT_STATUS_UPDATE_TIME)
    updateStates();
}

//------------------------------------------------------------------------------------------------------------------
//
//  connections
//
//------------------------------------------------------------------------------------------------------------------

void startWiFi() {
  DEBUG_PRINT(F("connecting to wifi network: "));
  DEBUG_PRINTLN(WIFI_SSID);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  _lastWiFiBeginTime = millis();
}

void maintainConnection() {
  //
  // Keeps the Wi-fi and MQTT connections alive, with a single attempt at a time
  //
  // an attempt may block for a while: never risks to extend the front door pulse
  if (_doorOn || MQTT.connected())
    return;

  const uint32_t now = millis();

  if (WiFi.status() != WL_CONNECTED) {
    _mqttAttempted = false;
    if ((now - _lastWiFiWarningTime) >= RECONNECT_TIME) {
      beep(2, 100);
      _lastWiFiWarningTime = now;
    }
    // the SDK reconnects by itself: starting over is the last resort
    if ((now - _lastWiFiBeginTime) >= WIFI_RETRY_TIME)
      startWiFi();
    return;
  }

  if (_mqttAttempted && (now - _lastMqttAttemptTime) < RECONNECT_TIME)
    return;

  if (!connectMQTT())
    beep(3, 100);
  _mqttAttempted = true;
  _lastMqttAttemptTime = millis();
}

bool connectMQTT() {
  //
  // Connects to the MQTT broker (single attempt)
  //
  DEBUG_PRINT(F("wifi connected, IP address: "));
  DEBUG_PRINTLN(WiFi.localIP());
  DEBUG_PRINT(F(" - MAC: "));
  DEBUG_PRINTLN(WiFi.macAddress());
  DEBUG_PRINT(F(" - RSSI [dBm]: "));
  DEBUG_PRINTLN(WiFi.RSSI());
  DEBUG_PRINT(F("connecting to MQTT broker: "));
  DEBUG_PRINTLN(MQTT_BROKER_ADDRESS);

  const char* username = strlen(MQTT_USERNAME) > 0 ? MQTT_USERNAME : nullptr;
  const char* password = strlen(MQTT_PASSWORD) > 0 ? MQTT_PASSWORD : nullptr;

  // last will: the broker publishes "offline" when the doorbell vanishes
  if (!MQTT.connect(MQTT_DEVICE_ID, username, password, MQTT_AVAILABILITY_TOPIC, 0, true, "offline")) {
    DEBUG_PRINT(F("MQTT connection failed, state: "));
    DEBUG_PRINTLN(MQTT.state());
    return false;
  }

  DEBUG_PRINTLN(F("MQTT broker connected!"));
  MQTT.subscribe(MQTT_COMMAND_TOPIC);
  sendAvailability();
  updateStates();
  // events that happened while offline
  MQTT.publish(MQTT_RINGING_TOPIC, _ringing ? "on" : "off");
  #if (USE_ALARM_TOPIC == true)
    MQTT.publish(MQTT_ALARM_TOPIC, _alarm ? "on" : "off");
  #endif
  return true;
}

//------------------------------------------------------------------------------------------------------------------
//
// sounds: one step (a note, a beep or the silence after it) at a time, advanced by updateSound()
//
//------------------------------------------------------------------------------------------------------------------
#if (USE_BUZZER == true)
  uint32_t _soundStepTime = 0;        // when the current step has started
  uint32_t _soundStepDuration = 0;    // duration of the current step
  uint8_t _beepSteps = 0;             // remaining beep steps (on, off, on, off...), including the current one
  #if (PLAY_TUNES == true)
    const Tune* _tune = nullptr;      // tune being played, if any
    uint16_t _tuneNote = 0;           // next note
  #endif
#endif

void playTune(uint8_t song) {
  //
  // Starts a tune, replacing the current one. If the tunes are disabled, it's a simple beep
  //
  // parameters:
  //     song    position on TUNES (see tunes.h)
  //
  #if (USE_BUZZER == true && PLAY_TUNES == true)
    if (song >= TUNES_COUNT)
      return;
    stopSound();
    _tune = &TUNES[song];
    _tuneNote = 0;
    _soundStepDuration = 0;   // the first note starts on the next updateSound()
  #else
    (void)song;
    beep(1, BUZZER_POWER_ON_TIME);
  #endif
}

void playRandomTune() {
  #if (USE_BUZZER == true && PLAY_TUNES == true)
    playTune(random(TUNES_COUNT));
  #else
    playTune(0);
  #endif
}

void beep(uint8_t n, uint32_t time) {
  //
  // Starts a sequence of beeps, unless a tune is being played
  //
  // parameters:
  //     n       number of beeps
  //     time    beep duration (in milliseconds)
  //
  #if (USE_BUZZER == true)
    #if (PLAY_TUNES == true)
      if (_tune != nullptr)
        return;
    #endif
    stopSound();
    _beepSteps = 2 * n;
    _soundStepDuration = time;
    _soundStepTime = millis();
    digitalWrite(BUZZER_PIN, HIGH);
  #else
    (void)n;
    (void)time;
  #endif
}

void stopSound() {
  #if (USE_BUZZER == true)
    noTone(BUZZER_PIN);
    _beepSteps = 0;
    #if (PLAY_TUNES == true)
      _tune = nullptr;
    #endif
  #endif
}

void updateSound() {
  //
  // Advances the current tune or beep sequence
  //
  #if (USE_BUZZER == true)
    const uint32_t now = millis();
    if ((now - _soundStepTime) < _soundStepDuration)
      return;

    if (_beepSteps > 0) {
      _beepSteps--;
      _soundStepTime = now;
      // an even number of remaining steps is a beep, an odd number is a silence
      digitalWrite(BUZZER_PIN, (_beepSteps > 0 && _beepSteps % 2 == 0) ? HIGH : LOW);
      return;
    }

    #if (PLAY_TUNES == true)
      if (_tune == nullptr)
        return;
      if (_tuneNote >= _tune->notes) {
        stopSound();
        return;
      }

      const int16_t note = pgm_read_word(&_tune->melody[2 * _tuneNote]);
      const int16_t divider = pgm_read_word(&_tune->melody[2 * _tuneNote + 1]);
      _tuneNote++;

      // duration of a whole note, in ms, divided by the note type
      const uint32_t wholeNote = (60000 * 4) / _tune->tempo;
      _soundStepDuration = wholeNote / abs(divider);
      if (divider < 0)
        _soundStepDuration += _soundStepDuration / 2;   // dotted note
      _soundStepTime = now;

      // plays the note for 90% of its duration, leaving 10% as a pause
      if (note == REST)
        noTone(BUZZER_PIN);
      else
        tone(BUZZER_PIN, note, _soundStepDuration * 9 / 10);
    #endif
  #endif
}

//------------------------------------------------------------------------------------------------------------------
//
// TESTING ONLY
//
//------------------------------------------------------------------------------------------------------------------

void wait(uint32_t time) {
  //
  // Waits while keeping the door pulse and the sounds running (wiring test only)
  //
  const uint32_t start = millis();
  while ((millis() - start) < time) {
    updateDoor();
    updateSound();
    delay(1);
  }
}

void wiringTest() {
  //
  // Routine for testing the wiring: powers on each relay, one at a time, and plays the first tune
  // Remark: sets WIRING_TEST_MODE as true
  //
  DEBUG_PRINTLN(F("\nwiring test: relay ch1 (door)"));
  openDoor();
  wait(DOOR_RELAY_POWER_ON_TIME + 1000);

  for (const uint8_t pin : { LIGHT_RELAY_PIN, RELAY_03_PIN, RELAY_04_PIN }) {
    setRelay(pin, true);
    wait(1000);
    setRelay(pin, false);
    wait(1000);
  }

  DEBUG_PRINTLN(F("wiring test: buzzer"));
  playTune(0);
  wait(15000);
}
