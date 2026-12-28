#include <cassert>
#include <cstdio>
#include <string>
#include <vector>

#include "AsyncMqttClient.hpp"

// A PUBACK or PUBCOMP must send the next queued packet itself. Waiting for the TCP
// poll (every 500 ms) limits QoS 1 and 2 to about two messages per second.

static uint16_t packetId(const std::vector<uint8_t>& packet) {
  size_t i = 1;
  while (packet[i++] & 0x80) {}
  const size_t topicLength = packet[i] << 8 | packet[i + 1];
  i += 2 + topicLength;
  return packet[i] << 8 | packet[i + 1];
}

static void ack(AsyncClient& tcp, uint8_t type, uint16_t id) {
  tcp.receive({type, 2, static_cast<uint8_t>(id >> 8), static_cast<uint8_t>(id)});
}

static void connect(AsyncMqttClient& mqtt, AsyncClient& tcp) {
  mqtt.setServer("broker", 1883).setClientId("ack-test");
  mqtt.connect();
  tcp.completeConnect();
  tcp.receive({0x20, 2, 0, 0});
  assert(mqtt.connected());
}

static void testQos1Burst(int count) {
  AsyncMqttClient mqtt;
  AsyncClient& tcp = *AsyncClient::instance;
  std::vector<uint16_t> ids;
  // queued from the connect callback, as Homie does
  mqtt.onConnect([&](bool) {
    for (int i = 0; i < count; ++i) {
      const std::string topic = "home/some-device/some-node/some-property-" + std::to_string(i) + "/$settable";
      const uint16_t id = mqtt.publish(topic.c_str(), 1, true, "some description");
      assert(id != 0);  // nothing dropped
      ids.push_back(id);
    }
  });
  connect(mqtt, tcp);
  const size_t first = tcp.sent.size() - 1;
  for (int i = 0; i < count; ++i) {
    assert(tcp.sent.size() == first + i + 1);  // one in flight, order kept
    assert(packetId(tcp.sent.back()) == ids[i]);
    ack(tcp, 0x40, ids[i]);                    // no poll
  }
  assert(tcp.sent.size() == first + count);
  assert(mqtt.queueSize() == 0);
}

static void testQos2() {
  AsyncMqttClient mqtt;
  AsyncClient& tcp = *AsyncClient::instance;
  connect(mqtt, tcp);
  const uint16_t a = mqtt.publish("a", 2, false, "1");
  const uint16_t b = mqtt.publish("b", 1, false, "2");
  assert(packetId(tcp.sent.back()) == a);
  ack(tcp, 0x50, a);
  tcp.poll();
  assert(tcp.sent.back()[0] == 0x62);
  ack(tcp, 0x70, a);
  assert(packetId(tcp.sent.back()) == b);
  ack(tcp, 0x40, b);
  assert(mqtt.queueSize() == 0);
}

int main() {
#ifdef ESP32
  testQos1Burst(400);
#else
  testQos1Burst(50);
#endif
  testQos2();
  std::puts("Acknowledgments drive the queue");
}
