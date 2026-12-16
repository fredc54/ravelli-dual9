#pragma once
#include "Arduino.h"
class Preferences { public: bool begin(const char*, bool = false); bool getBool(const char*, bool = false); uint8_t getUChar(const char*, uint8_t = 0); uint32_t getUInt(const char*, uint32_t = 0); float getFloat(const char*, float = 0);
  String getString(const char*, String = String()); size_t putBool(const char*, bool); size_t putUChar(const char*, uint8_t); size_t putUInt(const char*, uint32_t); size_t putFloat(const char*, float); size_t putString(const char*, const char*); size_t getBytes(const char*, void*, size_t); size_t putBytes(const char*, const void*, size_t); bool clear(); bool remove(const char*); };
