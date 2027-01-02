# DOORBELL - Doorbell with Home Assistant

![logo](img/logo_animated.gif)


## :house_with_garden: Doorbell Automation with Home Assistant and NodeMCU

**Optimized for NodeMCU 1.0 (ESP-12E Module)**

                ⠀⣀⡀
               ⣾⡛⢻⣧
              ⣠⣾⣿⣟⢷⣄
             ⣸⣿⣿⣿⣿⣆⠹⣆
            ⢰⣿⣿⣿⣿⣿⣿⡄⢹⡄
            ⣿⣿⣿⣿⣿⣿⣿⡇⠈⣷
           ⣼⣿⣿⣿⣿⣿⣿⣿⣇⠀⢻⣇
        ⢀⣼⣿⣿⣿⣿⣿⣿⣿⣿⣿⡄⠀⠻⣧⡀
       ⠀⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣷⠀⠀⠹⣷
       ⠀⠙⠛⠿⠿⢿⣿⣿⣿⣿⣿⣿⡿⠷⠶⠚⠋

This project is aimed at those who already have a video intercom (or any wired doorbell) and want to integrate it with Home Assistant. The path chosen was to simply connect the NodeMCU in parallel with the push button of the intercom.

Once the NodeMCU detects that the push button was pressed, it publishes a message via the [MQTT](https://www.home-assistant.io/integrations/mqtt/) protocol to [Home Assistant](https://home-assistant.io), which in turn can play voice messages on all compatible devices in the house, send notifications to your phone, turn on lights, etc.

```mermaid
flowchart LR
    B([doorbell button]) --> N[NodeMCU]
    P([open door button]) --> N
    N --> Z([buzzer])
    N --> R["4 relays: door lock, light, 2 spare"]
    N <-->|MQTT| M[MQTT broker]
    M <--> H[Home Assistant]
```

- **Video**: [YouTube](https://youtu.be/uQc_9umpfpI) [pt]
- **Source code**: https://github.com/fortalbrz/doorbell

**Contents**: [Features](#features) | [Quick start](#quick-start) | [Materials](#materials) | [Wiring](#circuit-wiring) | [Configuration](#configuration) | [Flashing](#flashing-the-code) | [Home Assistant](#home-assistant) | [MQTT reference](#mqtt-reference) | [Examples](#usage-examples) | [Troubleshooting](#troubleshooting) | [Upgrading](#upgrading-from-the-first-version) | [Development](#development)

## Features

| feature | how it works |
|---|---|
| **Doorbell notification** | Pressing the doorbell publishes `on` to `doorbell/ring`, which returns to `off` after 30 seconds. |
| **Works with an existing doorbell** | The NodeMCU is connected in parallel to the push button that is already installed. |
| **Tunes** | Plays one of six tunes (or a random one) on each press, or a single beep if you prefer. Home Assistant can also play them as notifications. |
| **Front door opener** | Relay #1 is pulsed for 1.5 seconds to release an electric door lock. |
| **External light** | Relay #2 turns the lights on and off. |
| **Two spare relays** | Relays #3 and #4 are free for general purpose use (garage door, garden lights, etc). |
| **Internal "open door" button** | A physical push button opens the front door from the inside. |
| **Button lock** | The internal button can be disabled remotely (at night, when travelling, etc). The lock survives power failures. The remote "open door" command keeps working. |
| **Alarm** (optional) | Notifies when somebody presses the internal button while it is disabled. |
| **Works offline** | Without Wi-fi or MQTT, the doorbell still sounds and the internal button still opens the door. If the connection returns within 30 seconds, the ring is still notified. |
| **Availability** | Home Assistant shows the entities as "unavailable" when the doorbell loses power or connection. |
| **Error codes** | Beeps tell if the problem is on Wi-fi or on the MQTT broker. |

## Quick start

1. Build the [circuit](#circuit-wiring).
2. Copy `doorbell/secrets.example.h` to `doorbell/secrets.h` and fill in your Wi-fi and MQTT credentials.
3. [Flash](#flashing-the-code) the sketch.
4. Add [mqtt.yaml](mqtt.yaml) to [Home Assistant](#home-assistant).
5. Press the doorbell!

You need a MQTT broker (e.g., the *Mosquitto broker* add-on of Home Assistant).

![mqtt diagram](https://github.com/fortalbrz/gardenino/blob/main/img/schema.png?raw=true)

## Materials
 - 1 x NodeMCU (ESP 8266-12e) - [[25 BRL](https://produto.mercadolivre.com.br/MLB-1211973212-modulo-wifi-esp8266-nodemcu-esp-12e-_JM)]
 - 1 x relay module 5v 4-ch, active LOW - [[24 BRL](https://produto.mercadolivre.com.br/MLB-1758894951-modulo-rele-rele-5v-4-canais-para-arduino-pic-raspberry-pi-_JM)] (or 2-ch, if you do not need the spare relays)
 - 1 x power supply 5vdc (1A) - [[14 BRL](https://produto.mercadolivre.com.br/MLB-3445635491-fonte-alimentaco-5v-1a-bivolt-roteador-wireles-modem-d-link-_JM)]
 - 1 x active buzzer 5v - [[2.30 BRL](https://www.a2robotics.com.br/buzzer-ativo-5v)]
 - 1 x NPN BC548 transistor - [[1.20 BRL](https://produto.mercadolivre.com.br/MLB-1712833525-transistor-bc548-npn-para-projetos-10-pecas-_JM)]
 - 2 x tactile push button - [[0.20 BRL](https://www.a2robotics.com.br/chave-tactil-6x6x5mm-4-terminais)] (doorbell, if you do not have one, and "open front door")
 - 1 x resistor 1k ohms (1/8w), for the transistor
 - 1 x resistor 10k ohms (1/8w), for the doorbell button
 - 1 x led and 1 x resistor 10k ohms (optional, indicates "power on")
 - flexible cable (22 awg)

**About the buzzer**: an *active* buzzer beeps by itself when powered, while a *passive* one needs a tone. The beeps of this project (start-up and error codes) need an active buzzer: a passive one only clicks. The tunes sound cleaner on a passive buzzer.

**Using a 12 Vdc door lock**: use a 12 Vdc (1A) power supply instead of the 5 Vdc one, and power the NodeMCU and the relay module from a voltage regulator:

- 1 x 7805 voltage regulator - [[2.50 BRL](https://www.robocore.net/regulador-de-tensao/regulador-de-tensao-5v-7805)]
- 2 x electrolytic capacitor 100 uF

## Circuit wiring

```text
                      (doorbell)
  -------------    [push button]--- GND
 |             |        |
 |          D1 |--------x-------[10k ohms]--- 3V3
 |             |
 |          D3 |---[push button "open front door"]--- GND
 |   NodeMCU   |
 |    ESP-12E  |
 |          D2 |--- relay IN1: door lock (pulsed)
 |          D5 |--- relay IN2: external light
 |          D6 |--- relay IN3: general purpose (optional)
 |          D4 |--- relay IN4: general purpose (optional)
 |             |
 |          D7 |---[1k ohms]--- base  (2)
  -------------                 BC548 collector (1) ---[- buzzer +]--- +5 V
                                      emitter   (3) --- GND
```

BC548 pins, looking at its flat face with the leads down: 1 = collector (left), 2 = base (middle), 3 = emitter (right).

### Step by step

| from | to |
|---|---|
| NodeMCU `Vin` | +5 Vdc |
| NodeMCU `GND` | GND |
| NodeMCU `D1` | doorbell push button, terminal 1 |
| doorbell push button, terminal 2 | GND |
| NodeMCU `D1` | 10k ohms resistor -> NodeMCU `3V3` |
| NodeMCU `D3` | "open front door" push button, terminal 1 |
| "open front door" push button, terminal 2 | GND |
| relay module `VCC` / `GND` | +5 Vdc / GND |
| NodeMCU `D2` | relay `IN1` (door lock) |
| NodeMCU `D5` | relay `IN2` (external light) |
| NodeMCU `D6` | relay `IN3` (general purpose) |
| NodeMCU `D4` | relay `IN4` (general purpose) |
| NodeMCU `D7` | 1k ohms resistor -> BC548 base (pin 2) |
| BC548 emitter (pin 3) | GND |
| BC548 collector (pin 1) | buzzer (-) |
| buzzer (+) | +5 Vdc |
| +5 Vdc (optional) | led (+); led (-) -> 10k ohms resistor -> GND |

For a 12 Vdc power supply:

| from | to |
|---|---|
| 7805 pin 1 (input) | +12 Vdc, and capacitor "A" (+) |
| 7805 pin 2 (ground) | GND, and both capacitors (-) |
| 7805 pin 3 (output) | the +5 Vdc of the table above, and capacitor "B" (+) |

### Remarks
 - **The NodeMCU inputs work with 3.3 V.** Pull `D1` up to `3V3`, never to 5 V or 12 V. Before connecting it in parallel to an intercom, measure the voltage on its button: if it is above 3.3 V, isolate the NodeMCU with an optocoupler or a relay.
 - `D3` and `D4` must be high on power up, otherwise the boot fails: do not hold the "open front door" button while powering on.
 - `D4` is also connected to the built-in LED: it lights up along with relay #4.

## Configuration

### Credentials: `doorbell/secrets.h`

Copy `doorbell/secrets.example.h` to `doorbell/secrets.h`. This file is ignored by git, so your credentials are never published.

| macro               | description                               |
|---------------------|-------------------------------------------|
| WIFI_SSID           | Wi-fi SSID (2.4 GHz network)              |
| WIFI_PASSWORD       | Wi-fi password                            |
| MQTT_BROKER_ADDRESS | MQTT broker server ip address             |
| MQTT_USERNAME       | MQTT broker username (`""` if not needed) |
| MQTT_PASSWORD       | MQTT broker password (`""` if not needed) |

### Options: `doorbell/config.h`

| macro            | default | description |
|------------------|---------|-------------|
| DEBUG_MODE       | false   | prints debug messages on the serial monitor (9600 bauds) |
| WIRING_TEST_MODE | false   | runs a wiring test routine instead of the doorbell |
| USE_BUZZER       | true    | enables/disables the buzzer |
| PLAY_TUNES       | true    | plays tunes; if false, the doorbell is a single 0.8 s beep (requires a buzzer) |
| DOORBELL_TUNE    | -1      | doorbell [tune](#tunes): -1 for random, or 0 to 5 |
| USE_ALARM_TOPIC  | false   | publishes the alarm when the disabled "open front door" button is pressed |
| MQTT_BROKER_PORT | 1883    | MQTT broker port |
| MQTT_DEVICE_ID   |         | MQTT session identifier: must be unique on the broker |
| MQTT_*_TOPIC     | doorbell/... | [MQTT topics](#mqtt-reference) |

| timer                    | default | description |
|--------------------------|---------|-------------|
| MQTT_STATUS_RINGING_TIME | 30 s    | time until the ring and alarm states return to "off" |
| MQTT_STATUS_UPDATE_TIME  | 5 min   | interval between periodic status updates |
| MQTT_AVAILABILITY_TIME   | 1 min   | interval between availability messages |
| BUTTON_SINGLE_PUSH_TIME  | 3 s     | minimum time between two presses of the same button |
| DOOR_RELAY_POWER_ON_TIME | 1.5 s   | duration of the door lock pulse |
| BUZZER_POWER_ON_TIME     | 0.8 s   | duration of the doorbell beep (when `PLAY_TUNES` is false) |
| RECONNECT_TIME           | 5 s     | interval between MQTT connection attempts, and between error beeps |
| WIFI_RETRY_TIME          | 30 s    | time without Wi-fi until the connection is restarted from scratch |
| NETWORK_TIMEOUT          | 2 s     | longest wait for each network operation |

### Tunes

| DOORBELL_TUNE | tune | MQTT command |
|----|---|---|
| -1 | random | `play` |
| 0  | Star Wars | `play sw` |
| 1  | Darth Vader (Imperial March) | `play dv` |
| 2  | Tetris | `play tetris` |
| 3  | Super Mario Bros | `play mario` |
| 4  | Game of Thrones | `play got` |
| 5  | The Godfather | `play gf` |

To add a tune: write its melody on `doorbell/tunes.h`, include it at the end of the `TUNES` list and add a `play` command to the `COMMANDS` list of `doorbell/doorbell.ino`.

### Examples

Always play Tetris (`doorbell/config.h`):

```cpp
#define DOORBELL_TUNE 2
```

No buzzer at all, only MQTT notifications:

```cpp
#define USE_BUZZER false
```

A second doorbell on the same broker:

```cpp
#define MQTT_DEVICE_ID "doorbell_backyard"
#define MQTT_RINGING_TOPIC "backyard/ring"
#define MQTT_COMMAND_TOPIC "backyard/cmd"
#define MQTT_STATUS_TOPIC "backyard/status"
#define MQTT_AVAILABILITY_TOPIC "backyard/available"
#define MQTT_ALARM_TOPIC "backyard/alarm"
```

## Flashing the code

**Drivers (CH340G)** for NodeMCU:
  - [CH340G USB/Serial driver](https://bit.ly/44WdzVF) (windows 11 compatible driver)
  - driver install instructions ([pt](https://bit.ly/3ZqIqc0))

### Arduino IDE

  - install the [Arduino IDE](https://www.arduino.cc/en/software)
  - go to File > Preferences and add to "Additional boards manager URLs": `https://arduino.esp8266.com/stable/package_esp8266com_index.json`
  - go to Tools > Board > Boards Manager, search for "**esp8266**" and install the package by *ESP8266 Community*
  - go to Tools > Manage Libraries, search for "**PubSubClient**" (by *Nick O'Leary*) and install it
  - open `doorbell/doorbell.ino`
  - select the board "**NodeMCU 1.0 (ESP-12E Module)**" and its COM port (check the Windows "device manager")
  - select Sketch > Upload

### Command line (arduino-cli)

```bash
arduino-cli config init --additional-urls https://arduino.esp8266.com/stable/package_esp8266com_index.json
arduino-cli core update-index
arduino-cli core install esp8266:esp8266
arduino-cli lib install PubSubClient
arduino-cli compile -b esp8266:esp8266:nodemcuv2 doorbell
arduino-cli upload -b esp8266:esp8266:nodemcuv2 -p COM3 doorbell
```

This version was built with the esp8266 core 3.1.2 and PubSubClient 2.8.

### Wiring test

Set `WIRING_TEST_MODE` as true and flash: the routine powers on each relay, one at a time (door, light, #3 and #4), and then plays a tune, over and over. It does not use the network nor the push buttons. **The door lock is really activated.** Set it back to false when finished.

### Serial monitor

Set `DEBUG_MODE` as true and open the serial monitor at 9600 bauds in order to see the connection details, the commands received and the relay changes.

## Home Assistant

Copy [mqtt.yaml](mqtt.yaml) to the folder of your *configuration.yaml*, and add this line to *configuration.yaml*:

```yaml
mqtt: !include mqtt.yaml
```

Restart Home Assistant. These entities are created:

| entity | description |
|---|---|
| `binary_sensor.doorbell_ringing` | "on" for 30 seconds after the doorbell is pressed |
| `switch.front_door_lights` | external light (relay #2) |
| `switch.enables_opening_front_door` | enables/disables the internal "open front door" button |
| `button.opens_front_door` | opens the front door (relay #1) |
| `switch.doorbell_relay_3`, `switch.doorbell_relay_4` | general purpose relays (optional) |
| `binary_sensor.front_door_button_alarm` | alarm (optional: remove the comments on *mqtt.yaml* and set `USE_ALARM_TOPIC` as true) |

## MQTT reference

### State topics (*doorbell -> home assistant*)

| topic | payload | retained | description |
|---|---|---|---|
| **doorbell/available** | `online` / `offline` | yes | "offline" is published by the broker itself (last will) when the doorbell disappears |
| **doorbell/ring** | `on` / `off` | no | doorbell ringing: returns to "off" after 30 seconds |
| **doorbell/status** | JSON (see below) | yes | published on every change, on connection and every 5 minutes |
| **doorbell/alarm** | `on` / `off` | no | the internal "open front door" button was pressed while disabled: returns to "off" after 30 seconds (requires `USE_ALARM_TOPIC`) |

```json
{"light": "on", "relay3": "off", "relay4": "off", "enabled": "on" }
```

 - *light*: external light (relay #2)
 - *relay3*, *relay4*: general purpose relays
 - *enabled*: the internal "open front door" button is enabled

### Command topic (*home assistant -> doorbell*)

Publish one of these commands to **doorbell/cmd**. They are case sensitive, and anything else is ignored.

| command | description |
|---|---|
| `open door` | opens the front door (relay #1, pulsed), even if the internal button is disabled |
| `light on` / `light off` | turns on/off the external light (relay #2) |
| `relay3 on` / `relay3 off` | turns on/off relay #3 |
| `relay4 on` / `relay4 off` | turns on/off relay #4 |
| `open door on` / `open door off` | enables/disables the internal "open front door" button |
| `play` | plays a random tune |
| `play sw`, `dv`, `tetris`, `mario`, `got`, `gf` | plays a [tune](#tunes) (e.g., `play sw`), replacing the current one |
| `ring` | simulates a press on the doorbell |
| `refresh` | publishes the status again |

If `PLAY_TUNES` is false, the `play` commands only beep.

> :warning: **Never publish `open door` as a retained message**: the broker would deliver it again, opening the door, every time the doorbell reconnects.

> :lock: Whoever can publish to the broker can open your door. Protect it with a username and a password, and do not expose it to the internet: the connection is not encrypted.

## Usage examples

### Command line

Using the [mosquitto](https://mosquitto.org/download/) clients (replace the address and the credentials):

```bash
# watch everything that the doorbell publishes
mosquitto_sub -h 192.168.0.10 -u user -P password -v -t "doorbell/#"

# open the front door
mosquitto_pub -h 192.168.0.10 -u user -P password -t doorbell/cmd -m "open door"

# disable the internal button
mosquitto_pub -h 192.168.0.10 -u user -P password -t doorbell/cmd -m "open door off"

# test the whole doorbell without leaving the couch
mosquitto_pub -h 192.168.0.10 -u user -P password -t doorbell/cmd -m "ring"
```

This is what `mosquitto_sub` shows when somebody rings:

```text
doorbell/ring on
doorbell/ring off        (30 seconds later)
```

### Home Assistant automations

Phone notification with a button that opens the door (replace `notify.mobile_app_phone` with your device):

```yaml
- alias: "Doorbell: notify"
  triggers:
    - trigger: state
      entity_id: binary_sensor.doorbell_ringing
      to: "on"
  actions:
    - action: notify.mobile_app_phone
      data:
        title: "Doorbell"
        message: "There is somebody at the front door"
        data:
          actions:
            - action: OPEN_FRONT_DOOR
              title: "Open the door"

- alias: "Doorbell: open the door from the notification"
  triggers:
    - trigger: event
      event_type: mobile_app_notification_action
      event_data:
        action: OPEN_FRONT_DOOR
  actions:
    - action: button.press
      target:
        entity_id: button.opens_front_door
```

Turn on the external light for 5 minutes when somebody rings at night:

```yaml
- alias: "Doorbell: light at night"
  triggers:
    - trigger: state
      entity_id: binary_sensor.doorbell_ringing
      to: "on"
  conditions:
    - condition: sun
      after: sunset
      before: sunrise
      after_offset: "-00:15:00"
  actions:
    - action: switch.turn_on
      target:
        entity_id: switch.front_door_lights
    - delay: "00:05:00"
    - action: switch.turn_off
      target:
        entity_id: switch.front_door_lights
```

Lock the internal button during the night:

```yaml
- alias: "Front door: lock the internal button"
  triggers:
    - trigger: time
      at: "23:00:00"
  actions:
    - action: switch.turn_off
      target:
        entity_id: switch.enables_opening_front_door

- alias: "Front door: unlock the internal button"
  triggers:
    - trigger: time
      at: "06:00:00"
  actions:
    - action: switch.turn_on
      target:
        entity_id: switch.enables_opening_front_door
```

Use the doorbell buzzer for any other notification:

```yaml
- alias: "Laundry is done"
  triggers:
    - trigger: state
      entity_id: binary_sensor.washing_machine
      to: "off"
  actions:
    - action: mqtt.publish
      data:
        topic: doorbell/cmd
        payload: "play mario"
```

## Troubleshooting

| symptom | meaning |
|---|---|
| 1 short beep on power up | normal: the doorbell has started |
| 2 fast beeps, every 5 seconds | no Wi-fi: check the SSID, the password and the signal (the ESP8266 only supports 2.4 GHz) |
| 3 fast beeps, every few seconds | Wi-fi is fine, but there is no MQTT connection: check the broker address, port and credentials |
| `Missing credentials` when compiling | create `doorbell/secrets.h` (see [Configuration](#configuration)) |
| boot fails | `D3` or `D4` is low on power up (see [Remarks](#remarks)) |
| relays are inverted | the relay module must be active LOW |
| the internal button does nothing | it may be disabled: check `switch.enables_opening_front_door` or send `open door on` |
| connects and disconnects repeatedly | another device is using the same `MQTT_DEVICE_ID` |
| the door opens by itself on reconnection | there is a retained `open door` on the broker: clear it with `mosquitto_pub ... -t doorbell/cmd -r -n` |

No error beeps are heard while a tune is playing, or if `USE_BUZZER` is false.

## Upgrading from the first version

 - The credentials moved from `doorbell.ino` to `doorbell/secrets.h`, and the options to `doorbell/config.h`.
 - `open door off` now disables only the internal button. Before, it also blocked the remote `open door` command.
 - Update your *mqtt.yaml*: the "Enables Opening Front Door" switch is no longer retained. Clear the old retained message once: `mosquitto_pub -h 192.168.0.10 -u user -P password -t doorbell/cmd -r -n`
 - The `ring` command now also plays the tune, like the real button.

## Development

| file | content |
|---|---|
| `doorbell/doorbell.ino` | the sketch |
| `doorbell/config.h` | features, topics, timers and pinout |
| `doorbell/secrets.example.h` | template for the credentials |
| `doorbell/tunes.h` | melodies |
| `mqtt.yaml` | Home Assistant entities |
| `test/` | tests that run on the computer, without a NodeMCU |

### Concurrency model

The ESP8266 has a single core, and an interrupt can happen in the middle of any instruction:

 - **Interrupt handlers only set a flag**: `delay()`, MQTT, `tone()` and memory allocation are not safe there. The flag is consumed by `loop()`, which also ignores the contact bounces.
 - **`loop()` never waits**: the door pulse, the sounds and the reconnections are state machines that advance a small step at a time. That is how the door opens in the middle of a tune.
 - **Network calls are the exception**: they may block for up to `NETWORK_TIMEOUT` each. A button pressed meanwhile is not lost, and no connection is attempted while the door lock is powered on.

When changing the code, do not add `delay()` calls to anything that runs from `loop()` or from a MQTT command.

### Tests

The tests build the real sketch against fake Arduino libraries (`test/fakes`) with a simulated clock, Wi-fi and MQTT broker. They require Python 3 and a C++17 compiler:

```bash
python test/run_tests.py

# if g++ is not on the PATH
CXX=/path/to/g++ python test/run_tests.py
```

They check the logic and the timing, but do not replace a test on the real hardware.

## Credits

 - tunes: [arduino-songs](https://github.com/robsoncouto/arduino-songs), by Robson Couto

<hr>


## Author

- **[Jorge Albuquerque](mailto:quantamentalguy@gmail.com)**, Ph.D. [[LinkedIn](https://www.linkedin.com/in/jorgealbuquerque)] [[X](https://x.com/quantamentalguy)]
- GitHub: [fortalbrz/doorbell](https://github.com/fortalbrz/doorbell)


## License

This repository is licensed by type of file:

- **Source code** (including scripts, tests, build, CI and configuration files, and the code snippets in the documentation):
  [Apache License 2.0](LICENSE-APACHE).
- **Everything else** (documentation, texts, diagrams and images):
  [Creative Commons Attribution 4.0 International (CC BY 4.0)](LICENSE-CC-BY).

When you reuse or redistribute this project, keep the copyright notices, the [NOTICE](NOTICE) file and the attribution
to the author with a link to this repository. [REUSE.toml](REUSE.toml) maps every file to its license.

*[Jorge Albuquerque](https://linkedin.com/in/jorgealbuquerque) (2024)*
