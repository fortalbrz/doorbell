// Host-side stand-in for the ESP8266 Arduino core, driven by a simulated clock.
// It models only what the doorbell sketch relies on (see "Development" on README.md).
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <string>
#include <vector>

typedef uint8_t byte;

#define IRAM_ATTR
#define ICACHE_RAM_ATTR
#define PROGMEM
#define F(text) (text)
#define pgm_read_word(address) (*(const uint16_t*)(address))
#define HEX 16
#define LOW 0
#define HIGH 1
#define INPUT_PULLUP 2
#define OUTPUT 1
#define FALLING 2
#define digitalPinToInterrupt(pin) (pin)

// NodeMCU pin map
#define D1 5
#define D2 4
#define D3 0
#define D4 2
#define D5 14
#define D6 12
#define D7 13

namespace sim {

struct PinEvent { uint64_t at; int pin; int level; };
struct ToneEvent { uint64_t at; unsigned int frequency; unsigned long duration; };
struct TimeLimit {};  // thrown out of delay() once the simulated deadline is reached

inline uint64_t now = 0;
inline uint64_t deadline = UINT64_MAX;
inline bool inIsr = false;
inline std::vector<std::string> isrViolations;
inline std::multimap<uint64_t, std::function<void()>> schedule;

inline bool isOutput[17];
inline int latch[17];                 // output register: LOW after reset, as on the chip
inline int input[17] = {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1};
inline void (*isr[17])();
inline std::vector<PinEvent> pinEvents;
inline std::vector<ToneEvent> tones;

inline void forbidInIsr(const char* what) {
  if (inIsr) isrViolations.push_back(what);
}

inline void advance(uint64_t ms) {
  for (const uint64_t end = now + ms; now < end;) {
    if (now >= deadline) throw TimeLimit{};
    now++;
    while (!schedule.empty() && schedule.begin()->first <= now) {
      auto action = schedule.begin()->second;
      schedule.erase(schedule.begin());
      action();
    }
  }
}

inline void after(uint64_t ms, std::function<void()> action) {
  schedule.emplace(now + ms, std::move(action));
}

// a falling edge runs the interrupt handler, exactly once, in "ISR context"
inline void press(int pin) {
  const bool falling = input[pin] == HIGH;
  input[pin] = LOW;
  if (falling && isr[pin]) {
    inIsr = true;
    isr[pin]();
    inIsr = false;
  }
}
inline void release(int pin) { input[pin] = HIGH; }
inline void click(int pin, uint64_t heldFor = 100) {
  press(pin);
  after(heldFor, [pin] { release(pin); });
}

}  // namespace sim

inline unsigned long millis() { return (uint32_t)sim::now; }

inline void delay(unsigned long ms) {
  // on the ESP8266, delay() cannot suspend in interrupt context: it returns immediately
  sim::forbidInIsr("delay");
  if (!sim::inIsr) sim::advance(ms);
}

inline void pinMode(uint8_t pin, uint8_t mode) {
  sim::isOutput[pin] = mode == OUTPUT;
  if (mode == OUTPUT) sim::pinEvents.push_back({sim::now, pin, sim::latch[pin]});
}

inline void digitalWrite(uint8_t pin, uint8_t level) {
  if (sim::isOutput[pin] && sim::latch[pin] != level) sim::pinEvents.push_back({sim::now, pin, level});
  sim::latch[pin] = level;
}

inline int digitalRead(uint8_t pin) { return sim::isOutput[pin] ? sim::latch[pin] : sim::input[pin]; }
inline void attachInterrupt(uint8_t pin, void (*handler)(), int) { sim::isr[pin] = handler; }

inline void tone(uint8_t, unsigned int frequency, unsigned long duration = 0) {
  sim::forbidInIsr("tone");
  sim::tones.push_back({sim::now, frequency, duration});
}
inline void noTone(uint8_t pin) { digitalWrite(pin, LOW); }

inline long random(long max) { return rand() % max; }
inline long random(long min, long max) { return min + random(max - min); }

class String {
 public:
  String(const char* text = "") : _text(text) { sim::forbidInIsr("String"); }
  void replace(const char* from, const char* to) {
    for (size_t at = 0; (at = _text.find(from, at)) != std::string::npos; at += strlen(to))
      _text.replace(at, strlen(from), to);
  }
  String& operator+=(const String& other) { _text += other._text; return *this; }
  unsigned int length() const { return _text.size(); }
  void toCharArray(char* buffer, unsigned int size) const { snprintf(buffer, size, "%s", _text.c_str()); }
  const char* c_str() const { return _text.c_str(); }
 private:
  std::string _text;
};

struct FakeSerial {
  void begin(unsigned long) {}
  template <typename... Args> void print(const Args&...) {}
  template <typename... Args> void println(const Args&...) {}
};
inline FakeSerial Serial;
