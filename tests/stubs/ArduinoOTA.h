#pragma once
#include "Arduino.h"
struct ArduinoOTAClass { void setHostname(const char*); void begin(); void handle(); }; extern ArduinoOTAClass ArduinoOTA;
