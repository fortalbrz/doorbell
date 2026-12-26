#pragma once
#include "Arduino.h"
#include "ESP8266WiFi.h"

namespace sim {

struct Message { uint64_t at; std::string topic, payload; bool retained; };

// the MQTT broker, as seen from the other end of the wire
inline bool brokerUp = true;
inline bool session = false;
inline int connects = 0;
inline int connectAttempts = 0;
inline uint64_t lastActivity = 0;
inline bool hasUser = false;
inline std::string willTopic, willPayload;
inline bool willRetained = false;
inline std::vector<Message> published;
inline std::vector<std::string> inbox;

inline void send(const std::string& command) { inbox.push_back(command); }

}  // namespace sim

class PubSubClient {
 public:
  explicit PubSubClient(WiFiClient& client) : _client(client) {}
  void setServer(const char*, uint16_t) {}
  void setCallback(std::function<void(char*, byte*, unsigned int)> callback) { _callback = callback; }
  void setSocketTimeout(uint16_t) {}

  bool connected() {
    // a broker drops a client that stays silent for 1.5 x keepalive (15 s)
    if (sim::session && (!sim::wifiUp || !sim::brokerUp || sim::now - sim::lastActivity > 22500)) {
      sim::session = false;
    }
    return sim::session;
  }

  bool connect(const char* id, const char* user, const char* password) {
    return connect(id, user, password, nullptr, 0, false, nullptr);
  }
  bool connect(const char*, const char* user, const char*, const char* willTopic, uint8_t, bool willRetain,
               const char* willMessage) {
    sim::connectAttempts++;
    if (!sim::brokerUp || !sim::wifiUp) {
      sim::advance(_client.timeout);  // an unreachable broker blocks until the TCP timeout
      return false;
    }
    sim::hasUser = user != nullptr;
    sim::willTopic = willTopic ? willTopic : "";
    sim::willPayload = willMessage ? willMessage : "";
    sim::willRetained = willRetain;
    sim::session = true;
    sim::connects++;
    sim::lastActivity = sim::now;
    return true;
  }

  int state() { return connected() ? 0 : -2; }
  bool subscribe(const char*) { return connected(); }

  bool publish(const char* topic, const char* payload, bool retained = false) {
    sim::forbidInIsr("publish");
    if (!connected()) return false;
    sim::published.push_back({sim::now, topic, payload, retained});
    return true;
  }

  bool loop() {
    if (!connected()) return false;
    sim::lastActivity = sim::now;
    if (!sim::inbox.empty()) {
      std::string command = sim::inbox.front();
      sim::inbox.erase(sim::inbox.begin());
      char topic[] = "doorbell/cmd";
      _callback(topic, (byte*)command.data(), command.size());
    }
    return true;
  }

 private:
  WiFiClient& _client;
  std::function<void(char*, byte*, unsigned int)> _callback;
};
