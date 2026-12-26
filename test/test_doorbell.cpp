// Behaviour tests: the real sketch runs against the fakes in test/fakes, on a simulated clock.
// Each test runs in its own process (see run_tests.py), so it always starts from a fresh boot.
#include "Arduino.h"
#include "ESP8266WiFi.h"
#include "PubSubClient.h"
#include "EEPROM.h"
#ifndef SKETCH
#define SKETCH "../doorbell/doorbell.ino"
#endif
#include SKETCH

#include <set>

static int failures = 0;
#define CHECK(condition) \
  do { if (!(condition)) { failures++; printf("    %s:%d: CHECK(%s)\n", __FILE__, __LINE__, #condition); } } while (0)

namespace {

const int DOORBELL = D1, DOOR = D2, OPEN_BUTTON = D3, RELAY4 = D4, LIGHT = D5, RELAY3 = D6, BUZZER = D7;

// runs loop() for a span of simulated time
void run(uint64_t ms) {
  sim::deadline = sim::now + ms;
  try {
    while (true) {
      const uint64_t before = sim::now;
      loop();
      if (sim::now == before) sim::advance(1);
    }
  } catch (sim::TimeLimit&) {}
  sim::deadline = UINT64_MAX;
}

size_t bootEvents = 0;  // pin events seen during setup()

// returns false if setup() was still blocked after 10 s
bool boot() {
  sim::deadline = sim::now + 10000;
  bool finished = true;
  try { setup(); } catch (sim::TimeLimit&) { finished = false; }
  sim::deadline = UINT64_MAX;
  bootEvents = sim::pinEvents.size();
  return finished;
}

void bootOnline() { boot(); run(4000); }

void command(const char* text, uint64_t ms = 1500) { sim::send(text); run(ms); }

std::vector<sim::Message> messages(const std::string& topic) {
  std::vector<sim::Message> found;
  for (auto& m : sim::published) if (m.topic == topic) found.push_back(m);
  return found;
}

std::string last(const std::string& topic) {
  auto found = messages(topic);
  return found.empty() ? "" : found.back().payload;
}

int count(const std::string& topic, const std::string& payload) {
  int n = 0;
  for (auto& m : messages(topic)) n += m.payload == payload;
  return n;
}

// lengths of the LOW (= relay energized) pulses of an active-LOW relay, since the end of setup()
std::vector<uint64_t> pulses(int pin) {
  std::vector<uint64_t> lengths;
  int64_t since = -1;
  for (size_t i = bootEvents; i < sim::pinEvents.size(); i++) {
    const auto& e = sim::pinEvents[i];
    if (e.pin != pin) continue;
    if (e.level == LOW && since < 0) since = e.at;
    if (e.level == HIGH && since >= 0) { lengths.push_back(e.at - since); since = -1; }
  }
  if (since >= 0) lengths.push_back(sim::now - since);
  return lengths;
}

bool isDoorPulse(uint64_t ms) { return ms >= 1500 && ms <= 1600; }

int buzzerPulses() {
  int n = 0;
  for (auto& e : sim::pinEvents) n += e.pin == BUZZER && e.level == HIGH;
  return n;
}

}  // namespace

// ---------------------------------------------------------------- interrupts and concurrency

void isr_does_no_work_in_interrupt_context() {
  bootOnline();
  sim::click(DOORBELL); run(5000);
  sim::click(OPEN_BUTTON); run(5000);
  CHECK(sim::isrViolations.empty());
}

void physical_button_opens_door_for_full_pulse() {
  bootOnline();
  sim::click(OPEN_BUTTON); run(3000);
  auto p = pulses(DOOR);
  CHECK(p.size() == 1);
  CHECK(p.size() == 1 && isDoorPulse(p[0]));
}

void contact_bounce_opens_door_once() {
  bootOnline();
  for (int ms = 0; ms < 20; ms += 4) {
    sim::after(ms, [] { sim::press(OPEN_BUTTON); });
    sim::after(ms + 2, [] { sim::release(OPEN_BUTTON); });
  }
  run(5000);
  CHECK(pulses(DOOR).size() == 1);
}

void bounce_on_release_of_long_press_is_ignored() {
  bootOnline();
  sim::click(OPEN_BUTTON, 6000);
  sim::after(6002, [] { sim::press(OPEN_BUTTON); });
  sim::after(6004, [] { sim::release(OPEN_BUTTON); });
  run(12000);
  CHECK(pulses(DOOR).size() == 1);
}

void button_works_again_after_lockout() {
  bootOnline();
  sim::click(OPEN_BUTTON); run(4000);
  sim::click(OPEN_BUTTON); run(4000);
  CHECK(pulses(DOOR).size() == 2);
}

void button_works_right_after_boot() {
  boot(); run(500);
  sim::click(DOORBELL); run(2000);
  CHECK(count("doorbell/ring", "on") == 1);
}

void door_opens_while_tune_is_playing() {
  bootOnline();
  sim::send("play mario");
  sim::after(2000, [] { sim::send("open door"); });
  run(5000);  // a single run(): its deadline would otherwise cut a blocking tune short
  auto p = pulses(DOOR);
  CHECK(p.size() == 1 && isDoorPulse(p[0]));
}

void commands_run_while_door_is_open() {
  bootOnline();
  sim::send("open door"); sim::send("light on");
  run(1000);
  CHECK(digitalRead(DOOR) == LOW);
  CHECK(digitalRead(LIGHT) == LOW);
}

void repeated_open_commands_do_not_extend_pulse() {
  bootOnline();
  sim::send("open door"); run(1000);
  sim::send("open door"); run(4000);
  auto p = pulses(DOOR);
  CHECK(p.size() == 1 && isDoorPulse(p[0]));
}

void mqtt_session_survives_long_tunes() {
  bootOnline();
  for (const char* tune : {"play got", "play mario", "play gf", "play dv"}) command(tune, 60000);
  CHECK(sim::connects == 1);
}

// ---------------------------------------------------------------- offline operation

void setup_finishes_without_wifi() {
  sim::wifiUp = false;
  CHECK(boot());
}

void door_button_works_without_wifi() {
  sim::wifiUp = false;
  boot(); run(5000);
  sim::click(OPEN_BUTTON); run(5000);
  auto p = pulses(DOOR);
  CHECK(p.size() == 1 && isDoorPulse(p[0]));
}

void door_pulse_is_exact_while_broker_is_down() {
  sim::brokerUp = false;
  boot();
  for (int i = 0; i < 6; i++) { sim::click(OPEN_BUTTON); run(7300); }
  auto p = pulses(DOOR);
  CHECK(p.size() == 6);
  for (auto ms : p) CHECK(isDoorPulse(ms));
}

void doorbell_sounds_without_broker() {
  sim::brokerUp = false;
  boot(); run(5000);
  sim::click(DOORBELL); run(8000);
  CHECK(sim::tones.size() > 3);
}

void ring_is_reported_once_broker_returns() {
  sim::brokerUp = false;
  boot(); run(5000);
  sim::click(DOORBELL); run(3000);
  sim::brokerUp = true; run(10000);
  CHECK(last("doorbell/ring") == "on");
}

void reconnects_after_broker_restart() {
  bootOnline();
  sim::brokerUp = false; run(20000);
  sim::brokerUp = true; run(10000);
  CHECK(sim::connects == 2);
  command("light on");
  CHECK(digitalRead(LIGHT) == LOW);
}

void error_beeps_do_not_interrupt_tune() {
  bootOnline();
  sim::send("play mario"); run(1000);
  const size_t before = sim::tones.size();
  sim::wifiUp = false; run(8000);
  CHECK(sim::tones.size() > before + 10);
  CHECK(buzzerPulses() == 1);  // the start-up beep only
}

void wifi_error_is_two_beeps() {
  sim::wifiUp = false;
  boot(); run(5000);
  const int before = buzzerPulses();
  run(5000);
  CHECK(buzzerPulses() - before == 2);
}

void mqtt_error_is_three_beeps() {
  sim::brokerUp = false;
  boot(); run(4900);
  CHECK(sim::connectAttempts == 1);
  CHECK(buzzerPulses() == 1 + 3);  // start-up beep + error code
}

// ---------------------------------------------------------------- MQTT protocol

void availability_uses_last_will() {
  bootOnline();
  CHECK(sim::willTopic == "doorbell/available");
  CHECK(sim::willPayload == "offline");
  CHECK(sim::willRetained);
  CHECK(last("doorbell/available") == "online");
  CHECK(!messages("doorbell/available").empty() && messages("doorbell/available")[0].retained);
}

void status_is_retained_json() {
  bootOnline();
  command("light on"); command("relay3 on"); command("relay4 on"); command("relay4 off");
  CHECK(last("doorbell/status") == "{\"light\": \"on\", \"relay3\": \"on\", \"relay4\": \"off\", \"enabled\": \"on\" }");
  CHECK(messages("doorbell/status").back().retained);
}

void relays_follow_commands() {
  bootOnline();
  struct { const char* on; const char* off; int pin; } cases[] = {
    {"light on", "light off", LIGHT}, {"relay3 on", "relay3 off", RELAY3}, {"relay4 on", "relay4 off", RELAY4}};
  for (auto& c : cases) {
    command(c.on); CHECK(digitalRead(c.pin) == LOW);
    command(c.off); CHECK(digitalRead(c.pin) == HIGH);
  }
}

void unknown_commands_are_ignored() {
  bootOnline();
  const size_t events = sim::pinEvents.size();
  command(""); command("open doorx"); command("OPEN DOOR"); command(std::string(200, 'x').c_str());
  CHECK(sim::pinEvents.size() == events);
}

void ring_state_clears_after_30_seconds() {
  bootOnline();
  sim::click(DOORBELL); run(1500);
  CHECK(last("doorbell/ring") == "on");
  run(25000); CHECK(last("doorbell/ring") == "on");
  run(8000); CHECK(last("doorbell/ring") == "off");
}

void ring_command_behaves_like_the_button() {
  bootOnline();
  command("ring", 3000);
  CHECK(last("doorbell/ring") == "on");
  CHECK(!sim::tones.empty());
}

void periodic_updates_are_sent() {
  bootOnline();
  sim::published.clear();
  run(301000 + 5000);
  CHECK(count("doorbell/available", "online") == 5);
  CHECK(messages("doorbell/status").size() == 1);
}

void timers_survive_millis_rollover() {
  sim::now = 0xFFFFFFFFull - 5000;
  boot(); run(4500);
  sim::click(OPEN_BUTTON); sim::click(DOORBELL); run(40000);
  auto p = pulses(DOOR);
  CHECK(p.size() == 1 && isDoorPulse(p[0]));
  CHECK(last("doorbell/ring") == "off");
}

// ---------------------------------------------------------------- open door button lock

void disabled_button_does_not_open_door() {
  bootOnline();
  command("open door off");
  sim::click(OPEN_BUTTON); run(3000);
  CHECK(pulses(DOOR).empty());
}

void remote_open_works_while_button_is_disabled() {
  bootOnline();
  command("open door off");
  command("open door", 3000);
  CHECK(pulses(DOOR).size() == 1);
}

void button_lock_is_saved_to_flash() {
  bootOnline();
  command("open door off"); command("open door off");
  CHECK(sim::flash[0] == 0);
  CHECK(sim::flashCommits == 1);  // rewritten only on change
}

void button_lock_is_restored_on_boot() {
  sim::flash[0] = 0;
  bootOnline();
  sim::click(OPEN_BUTTON); run(3000);
  CHECK(pulses(DOOR).empty());
  CHECK(last("doorbell/status").find("\"enabled\": \"off\"") != std::string::npos);
}

// ---------------------------------------------------------------- hardware and sounds

void relays_do_not_glitch_on_boot() {
  boot();
  for (int pin : {DOOR, LIGHT, RELAY3, RELAY4}) {
    for (auto& e : sim::pinEvents) CHECK(!(e.pin == pin && e.level == LOW));
  }
}

void tune_plays_every_note_in_time() {
  bootOnline();
  sim::send("play sw"); run(12000);
  CHECK(sim::tones.size() == 16);
  CHECK(sim::tones.size() > 2 && sim::tones[0].frequency == 698 && sim::tones[1].frequency == 1047);
  // half note at 108 bpm: 240000 / 108 / 2 = 1111 ms
  CHECK(sim::tones.size() > 2 && std::llabs((long long)(sim::tones[1].at - sim::tones[0].at) - 1111) <= 5);
}

void random_tune_covers_all_six() {
  bootOnline();
  std::set<std::string> openings;
  for (int i = 0; i < 80; i++) {
    sim::tones.clear();
    command("play", 60000);
    std::string opening;
    for (size_t n = 0; n < 6 && n < sim::tones.size(); n++) opening += std::to_string(sim::tones[n].frequency) + " ";
    openings.insert(opening);
  }
  CHECK(openings.size() == 6);
}

// ---------------------------------------------------------------- build variants

#ifdef VARIANT_ALARM
void alarm_is_raised_then_cleared() {
  bootOnline();
  command("open door off");
  sim::click(OPEN_BUTTON); run(2000);
  CHECK(last("doorbell/alarm") == "on");
  run(32000);
  CHECK(last("doorbell/alarm") == "off");
  CHECK(sim::isrViolations.empty());
}
#endif

#ifdef VARIANT_NO_TUNES
void doorbell_without_tunes_is_one_long_beep() {
  bootOnline();
  const size_t before = sim::pinEvents.size();
  sim::click(DOORBELL); run(3000);
  std::vector<sim::PinEvent> buzzer;
  for (size_t i = before; i < sim::pinEvents.size(); i++)
    if (sim::pinEvents[i].pin == BUZZER) buzzer.push_back(sim::pinEvents[i]);
  CHECK(sim::tones.empty());
  CHECK(buzzer.size() == 2);
  CHECK(buzzer.size() == 2 && buzzer[1].at - buzzer[0].at >= 800 && buzzer[1].at - buzzer[0].at <= 810);
}
#endif

#ifdef VARIANT_SILENT
void silent_doorbell_still_notifies() {
  bootOnline();
  sim::click(DOORBELL); run(3000);
  CHECK(last("doorbell/ring") == "on");
  CHECK(buzzerPulses() == 0 && sim::tones.empty());
}
#endif

#ifdef VARIANT_ANONYMOUS
void empty_username_connects_anonymously() {
  bootOnline();
  CHECK(sim::connects == 1);
  CHECK(!sim::hasUser);
}
#endif

#ifdef VARIANT_WIRING
void wiring_test_cycles_every_output_offline() {
  sim::wifiUp = false;
  CHECK(boot());
  run(30000);
  auto door = pulses(DOOR);
  CHECK(!door.empty() && isDoorPulse(door[0]));
  for (int pin : {LIGHT, RELAY3, RELAY4}) CHECK(!pulses(pin).empty() && pulses(pin)[0] >= 1000);
  CHECK(!sim::tones.empty());
}
#endif

#define TEST(name) {#name, name}
const std::vector<std::pair<std::string, void (*)()>> TESTS = {
#if defined(VARIANT_ALARM)
  TEST(alarm_is_raised_then_cleared),
#elif defined(VARIANT_NO_TUNES)
  TEST(doorbell_without_tunes_is_one_long_beep),
#elif defined(VARIANT_SILENT)
  TEST(silent_doorbell_still_notifies),
#elif defined(VARIANT_ANONYMOUS)
  TEST(empty_username_connects_anonymously),
#elif defined(VARIANT_WIRING)
  TEST(wiring_test_cycles_every_output_offline),
#else
  TEST(isr_does_no_work_in_interrupt_context),
  TEST(physical_button_opens_door_for_full_pulse),
  TEST(contact_bounce_opens_door_once),
  TEST(bounce_on_release_of_long_press_is_ignored),
  TEST(button_works_again_after_lockout),
  TEST(button_works_right_after_boot),
  TEST(door_opens_while_tune_is_playing),
  TEST(commands_run_while_door_is_open),
  TEST(repeated_open_commands_do_not_extend_pulse),
  TEST(mqtt_session_survives_long_tunes),
  TEST(setup_finishes_without_wifi),
  TEST(door_button_works_without_wifi),
  TEST(door_pulse_is_exact_while_broker_is_down),
  TEST(doorbell_sounds_without_broker),
  TEST(ring_is_reported_once_broker_returns),
  TEST(reconnects_after_broker_restart),
  TEST(error_beeps_do_not_interrupt_tune),
  TEST(wifi_error_is_two_beeps),
  TEST(mqtt_error_is_three_beeps),
  TEST(availability_uses_last_will),
  TEST(status_is_retained_json),
  TEST(relays_follow_commands),
  TEST(unknown_commands_are_ignored),
  TEST(ring_state_clears_after_30_seconds),
  TEST(ring_command_behaves_like_the_button),
  TEST(periodic_updates_are_sent),
  TEST(timers_survive_millis_rollover),
  TEST(disabled_button_does_not_open_door),
  TEST(remote_open_works_while_button_is_disabled),
  TEST(button_lock_is_saved_to_flash),
  TEST(button_lock_is_restored_on_boot),
  TEST(relays_do_not_glitch_on_boot),
  TEST(tune_plays_every_note_in_time),
  TEST(random_tune_covers_all_six),
#endif
};

// no arguments: lists the tests; otherwise runs the named one
int main(int argc, char** argv) {
  for (auto& test : TESTS) {
    if (argc < 2) printf("%s\n", test.first.c_str());
    else if (test.first == argv[1]) { test.second(); return failures ? 1 : 0; }
  }
  return argc < 2 ? 0 : 2;
}
