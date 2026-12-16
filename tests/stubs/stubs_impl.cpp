#include <tuple>
#include <vector>
#include <string>
#include "Arduino.h"
#include "WiFi.h"
#include "WebServer.h"
#include "PubSubClient.h"
#include "Preferences.h"
#include "ArduinoOTA.h"
#include "DNSServer.h"
#include "Update.h"
#include <map>
#include <vector>
unsigned long g_ms = 0; unsigned long millis() { return g_ms; } void delay(unsigned long) {}
void HardwareSerial::end() {} void HardwareSerial::begin(unsigned long, uint32_t, int8_t, int8_t, bool) {} size_t HardwareSerial::setRxBufferSize(size_t) { return 0; } size_t HardwareSerial::write(const uint8_t*, size_t n) { return n; } int HardwareSerial::available() { return 0; } int HardwareSerial::read() { return -1; } void HardwareSerial::printf(const char*, ...) {}
HardwareSerial Serial, Serial2; EspClass ESP; void EspClass::restart() {}
SemaphoreHandle_t xSemaphoreCreateMutex() { return (void*)1; } int xSemaphoreTake(SemaphoreHandle_t, uint32_t) { return 1; } int xSemaphoreGive(SemaphoreHandle_t) { return 1; }
int xTaskCreatePinnedToCore(TaskFunction_t, const char*, uint32_t, void*, unsigned, TaskHandle_t*, int) { return 1; } void vTaskDelay(uint32_t) {}
void configTzTime(const char*, const char*, const char*, const char*) {} bool getLocalTime(struct tm*, uint32_t) { return false; }
String IPAddress::toString() const { return String("0.0.0.0"); } void WiFiClass::mode(int) {} bool WiFiClass::setHostname(const char*) { return true; } int WiFiClass::begin(const char*, const char*) { return 0; } wl_status_t WiFiClass::status() { return WL_CONNECTED; } bool WiFiClass::reconnect() { return true; } int8_t WiFiClass::RSSI() { return -60; } IPAddress WiFiClass::localIP() { return {}; } WiFiClass WiFi;
WebServer::WebServer(int) {} void WebServer::on(const char*, HTTPMethod, THandlerFunction) {} void WebServer::begin() {} void WebServer::handleClient() {} String WebServer::arg(const char*) { return String(); } bool WebServer::hasArg(const char*) { return false; }
void WebServer::send(int, const char*, const String&) {} void WebServer::send(int, const char*, const char*) {} void WebServer::send_P(int, const char*, const char*) {} void WebServer::sendHeader(const char*, const char*, bool) {} bool WebServer::authenticate(const char*, const char*) { return true; } void WebServer::requestAuthentication() {}
PubSubClient::PubSubClient(WiFiClient&) {} PubSubClient& PubSubClient::setServer(const char*, uint16_t) { return *this; } PubSubClient& PubSubClient::setCallback(MQTT_CALLBACK_SIGNATURE) { return *this; } bool PubSubClient::setBufferSize(uint16_t) { return true; } PubSubClient& PubSubClient::setSocketTimeout(uint16_t) { return *this; }
// Bouchon MQTT : enregistre les publications (sujet, charge, retenu) quand g_enregistrerPublications est vrai ; g_mqttConnecte simule une perte de connexion.
std::vector<std::tuple<std::string, std::string, bool>> g_publications; bool g_enregistrerPublications = false, g_mqttConnecte = true;
bool PubSubClient::connect(const char*, const char*, const char*, const char*, uint8_t, bool, const char*) { g_mqttConnecte = true; return true; } bool PubSubClient::connected() { return g_mqttConnecte; } bool PubSubClient::publish(const char* pcSujet, const char* pcCharge, bool boRetenu) { if (g_enregistrerPublications) g_publications.emplace_back(pcSujet, pcCharge, boRetenu); return true; } bool PubSubClient::subscribe(const char*, uint8_t) { return true; } bool PubSubClient::unsubscribe(const char*) { return true; } bool PubSubClient::loop() { return true; }
static std::map<std::string, std::string> kv;
bool Preferences::begin(const char*, bool) { return true; } bool Preferences::getBool(const char*, bool d) { return d; } uint8_t Preferences::getUChar(const char*, uint8_t d) { return d; } uint32_t Preferences::getUInt(const char*, uint32_t d) { return d; } float Preferences::getFloat(const char*, float d) { return d; } String Preferences::getString(const char*, String d) { return d; }
size_t Preferences::putBool(const char*, bool) { return 1; } size_t Preferences::putUChar(const char*, uint8_t) { return 1; } size_t Preferences::putUInt(const char*, uint32_t) { return 1; } size_t Preferences::putFloat(const char*, float) { return 1; } size_t Preferences::putString(const char*, const char*) { return 1; }
void ArduinoOTAClass::setHostname(const char*) {} void ArduinoOTAClass::begin() {} void ArduinoOTAClass::handle() {} ArduinoOTAClass ArduinoOTA;
void delayMicroseconds(unsigned int) {} void pinMode(int, int) {} void digitalWrite(int, int) {}
size_t HardwareSerial::write(uint8_t) { return 1; } void HardwareSerial::flush() {}

const char* EspClass::getChipModel() { return "ESP32-D0WD"; } uint8_t EspClass::getChipRevision() { return 1; } uint8_t EspClass::getChipCores() { return 2; } uint32_t EspClass::getFreeHeap() { return 150000; } uint32_t EspClass::getSketchSize() { return 1000000; } uint32_t EspClass::getFreeSketchSpace() { return 900000; }
int digitalRead(int) { return 1; } IPAddress WiFiClass::softAPIP() { return {}; } String WiFiClass::macAddress() { return String("AA:BB:CC:DD:EE:FF"); } bool WiFiClass::softAP(const char*) { return true; } bool WiFiClass::softAPdisconnect(bool) { return true; }
int WiFiClass::scanNetworks(bool) { return 0; } int WiFiClass::scanComplete() { return 2; } String WiFiClass::SSID(int i) { return String(i ? "Voisin" : "Maison \"wifi\""); } int8_t WiFiClass::RSSI(int) { return -70; } int WiFiClass::encryptionType(int i) { return i; } void WiFiClass::scanDelete() {}
int PubSubClient::state() { return 0; } bool Preferences::clear() { return true; } bool Preferences::remove(const char*) { return true; }
void WebServer::on(const char*, HTTPMethod, THandlerFunction, THandlerFunction) {} void WebServer::onNotFound(THandlerFunction) {} HTTPUpload& WebServer::upload() { static HTTPUpload u; return u; }
bool DNSServer::start(int, const char*, IPAddress) { return true; } void DNSServer::stop() {} void DNSServer::processNextRequest() {}
bool UpdateClass::begin(size_t) { return true; } size_t UpdateClass::write(uint8_t*, size_t n) { return n; } bool UpdateClass::end(bool) { return true; } bool UpdateClass::hasError() { return false; } UpdateClass Update;

bool IPAddress::fromString(const char*) { return true; } void WiFiClass::persistent(bool) {} bool WiFiClass::setSleep(bool) { return true; } void WiFiClass::setAutoReconnect(bool) {} bool WiFiClass::config(IPAddress, IPAddress, IPAddress, IPAddress) { return true; } bool WiFiClass::disconnect(bool) { return true; }

unsigned long micros() { static unsigned long ulTemps = 0; return ulTemps += 50; }

size_t Preferences::getBytes(const char*, void*, size_t) { return 0; }
size_t Preferences::putBytes(const char*, const void*, size_t uiTaille) { return uiTaille; }
