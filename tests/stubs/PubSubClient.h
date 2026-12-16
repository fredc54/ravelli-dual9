#pragma once
#include "WiFi.h"
#include <functional>
#define MQTT_CALLBACK_SIGNATURE std::function<void(char*, uint8_t*, unsigned int)> callback
class PubSubClient { public: PubSubClient(WiFiClient&); PubSubClient& setServer(const char*, uint16_t); PubSubClient& setCallback(MQTT_CALLBACK_SIGNATURE); bool setBufferSize(uint16_t); PubSubClient& setSocketTimeout(uint16_t);
  bool connect(const char*, const char*, const char*, const char*, uint8_t, bool, const char*); bool connected(); bool publish(const char*, const char*, bool = false); bool subscribe(const char*, uint8_t = 0); bool unsubscribe(const char*); bool loop(); int state(); };
