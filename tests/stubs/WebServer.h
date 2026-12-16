#pragma once
#include "Arduino.h"
#include <functional>
enum HTTPMethod { HTTP_GET, HTTP_POST };
class WebServer { public: WebServer(int); typedef std::function<void(void)> THandlerFunction;
  void on(const char*, HTTPMethod, THandlerFunction); void begin(); void handleClient(); String arg(const char*); bool hasArg(const char*);
  void send(int, const char*, const String&); void send(int, const char*, const char*); void send_P(int, const char*, const char*); void sendHeader(const char*, const char*, bool = false);
  bool authenticate(const char*, const char*); void requestAuthentication(); void on(const char*, HTTPMethod, THandlerFunction, THandlerFunction); void onNotFound(THandlerFunction); struct HTTPUpload& upload(); };
enum { UPLOAD_FILE_START, UPLOAD_FILE_WRITE, UPLOAD_FILE_END, UPLOAD_FILE_ABORTED };
struct HTTPUpload { int status; uint8_t* buf; size_t currentSize; };
