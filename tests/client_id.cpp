#include <cassert>
#include <cstdio>
#include <string>

#include "AsyncMqttClient.hpp"

// The generated client ID must fit its buffer, also with the 8 byte EUI-64 of the ESP32-C6.

int main() {
#ifdef ESP32
  ESP.efuseMac = 0xa4fc18bdf5f0;
  assert(std::string(AsyncMqttClient().getClientId()) == "esp32-a4fc18bdf5f0");
  ESP.efuseMac = 0xa4fc18feffbdf5f0;
  assert(std::string(AsyncMqttClient().getClientId()) == "esp32-a4fc18feffbdf5f0");
#else
  assert(std::string(AsyncMqttClient().getClientId()) == "esp8266-000001");
#endif
  std::puts("Generated client IDs are complete");
}
