#pragma once
#include <ESPAsyncWebServer.h>
#include <AsyncJson.h>
#include "AsyncUDP.h"

class AlpacaModule {
public:
  static AlpacaModule& getInstance() {
    static AlpacaModule instance;
    return instance;
  }

  void init(AsyncWebServer& server);
  AsyncWebServer& getServer() { return *_server; }

  // Middleware statico da agganciare alle rotte delle altre librerie
  static void paramsMiddleware(AsyncWebServerRequest* request, ArMiddlewareNext next);

  // Helper di risposta condivisi
  AsyncJsonResponse* prepareResponse(AsyncWebServerRequest* request);
  void methodNotImplemented(AsyncWebServerRequest* request);
  void propertyNotImplemented(AsyncWebServerRequest* request);
  void actionNotImplemented(AsyncWebServerRequest* request);
  void cant(AsyncWebServerRequest* request);
  void noActions(AsyncWebServerRequest* request);

private:
  AlpacaModule() = default;
  AlpacaModule(const AlpacaModule&) = delete;
  AlpacaModule& operator=(const AlpacaModule&) = delete;

  AsyncWebServer* _server = nullptr;
  AsyncUDP        _udp;
  uint32_t _serverTransactionID = 0;
  void setupAlpacaDiscovery();
  void setupManagementRoutes();
  static bool parseStrictUInt32(const char* s);
  void sendError(AsyncWebServerRequest* request, int errNum, const char* errMsg);
};

// Istanza/Middleware pronto all'uso per le altre librerie
extern AsyncMiddlewareFunction getParams;
