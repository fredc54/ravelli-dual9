// Fausses déclarations (signatures du cœur Arduino-ESP32) pour vérifier la syntaxe de main.cpp hors ESP32.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <math.h>
#include <algorithm>
#define PROGMEM
#define constrain(a, lo, hi) ((a) < (lo) ? (lo) : ((a) > (hi) ? (hi) : (a)))
unsigned long millis(); void delay(unsigned long);
class String { public: std::string s; String() {} String(const char* c) : s(c) {} String(const std::string& x) : s(x) {} const char* c_str() const { return s.c_str(); } size_t length() const { return s.size(); } long toInt() const { return atol(s.c_str()); } };
struct HardwareSerial { void end(); void begin(unsigned long, uint32_t = 0x800001c, int8_t = -1, int8_t = -1, bool = false); size_t setRxBufferSize(size_t); size_t write(const uint8_t*, size_t); size_t write(uint8_t); void flush(); int available(); int read(); void printf(const char*, ...); };
extern HardwareSerial Serial, Serial2;
#define SERIAL_8N1 0x800001c
typedef void* SemaphoreHandle_t; typedef void* TaskHandle_t; typedef void (*TaskFunction_t)(void*);
#define portMAX_DELAY 0xFFFFFFFF
SemaphoreHandle_t xSemaphoreCreateMutex(); int xSemaphoreTake(SemaphoreHandle_t, uint32_t); int xSemaphoreGive(SemaphoreHandle_t);
int xTaskCreatePinnedToCore(TaskFunction_t, const char*, uint32_t, void*, unsigned, TaskHandle_t*, int); void vTaskDelay(uint32_t);
struct EspClass { void restart(); const char* getChipModel(); uint8_t getChipRevision(); uint8_t getChipCores(); uint32_t getFreeHeap(); uint32_t getSketchSize(); uint32_t getFreeSketchSpace(); }; extern EspClass ESP;
void configTzTime(const char*, const char*, const char* = nullptr, const char* = nullptr);
#include <time.h>
bool getLocalTime(struct tm*, uint32_t = 5000);

void delayMicroseconds(unsigned int); void pinMode(int, int); void digitalWrite(int, int); enum { OUTPUT = 1, INPUT = 2, INPUT_PULLUP = 3, LOW = 0, HIGH = 1 }; int digitalRead(int); unsigned long micros();
