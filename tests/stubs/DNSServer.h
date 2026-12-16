#pragma once
#include "WiFi.h"
struct DNSServer { bool start(int, const char*, IPAddress); void stop(); void processNextRequest(); };
