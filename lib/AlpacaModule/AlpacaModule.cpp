#include "AlpacaModule.h"
#include <cstring>

#include "DomeModule.h"
#include "SwitchModule.h"
#include "CoverCalibratorModule.h"
#include "SafetyModule.h"
#include "BoardModule.h"
extern BoardModule Board;                 
extern DomeModule Dome;                   
extern SwitchModule Switches;
extern CoverCalibratorModule CoverCalibrator;
extern SafetyModule Safety;

AsyncMiddlewareFunction getParams(AlpacaModule::paramsMiddleware);

void AlpacaModule::init(AsyncWebServer& server) {
  _server = &server;
  setupManagementRoutes();
}

void AlpacaModule::paramsMiddleware(AsyncWebServerRequest* request, ArMiddlewareNext next) {
  uint32_t currentStid = ++getInstance()._serverTransactionID;
  request->setAttribute("stid", static_cast<long>(currentStid));
  request->setAttribute("ctid", static_cast<long>(0));

  int paramsNr = request->params();
  for (int i = 0; i < paramsNr; i++) {
    const AsyncWebParameter* p = request->getParam(i);
    const char* name = p->name().c_str();
    const char* val  = p->value().c_str();

    if (strcasecmp(name, "clienttransactionid") == 0) {
      request->setAttribute("ctid", static_cast<long>(strtoul(val, nullptr, 10)));
      continue;
    }
    /*
    if (strcasecmp(name, "id") == 0)         { request->setAttribute("id", val); continue; }
    if (strcasecmp(name, "value") == 0)      { request->setAttribute("value", val); continue; }
    */
    if (strcasecmp(name, "brightness") == 0) { request->setAttribute("brightness", val); continue; }

    if (strcasecmp(name, "state") == 0) {
      if (strcasecmp(val, "true") == 0)       request->setAttribute("state", static_cast<long>(1));
        else if (strcasecmp(val, "false") == 0) request->setAttribute("state", static_cast<long>(0));
      }

 }

  next();
}

AsyncJsonResponse* AlpacaModule::prepareResponse(AsyncWebServerRequest* request) {
  AsyncJsonResponse* response = new AsyncJsonResponse();
  JsonObject doc = response->getRoot();

  doc["ClientTransactionID"] = static_cast<uint32_t>(strtoul(request->getAttribute("ctid").c_str(), nullptr, 10));
  doc["ServerTransactionID"] = static_cast<uint32_t>(strtoul(request->getAttribute("stid").c_str(), nullptr, 10));
  doc["ErrorNumber"] = 0;
  doc["ErrorMessage"] = "";
  return response;
}

void AlpacaModule::sendError(AsyncWebServerRequest* request, int errNum, const char* errMsg) {
  AsyncJsonResponse* response = prepareResponse(request);
  JsonObject doc = response->getRoot();
  doc["ErrorNumber"] = errNum;
  doc["ErrorMessage"] = errMsg;
  response->setLength();
  request->send(response);
}

void AlpacaModule::methodNotImplemented(AsyncWebServerRequest* request)   { sendError(request, 1024, "Method not implemented"); }
void AlpacaModule::propertyNotImplemented(AsyncWebServerRequest* request) { sendError(request, 1024, "Property not implemented"); }
void AlpacaModule::actionNotImplemented(AsyncWebServerRequest* request)   { sendError(request, 1036, "Action not implemented"); }

void AlpacaModule::cant(AsyncWebServerRequest* request) {
  AsyncJsonResponse* response = prepareResponse(request);
  JsonObject doc = response->getRoot();
  doc["Value"] = false;
  response->setLength();
  request->send(response);
}

void AlpacaModule::noActions(AsyncWebServerRequest* request) {
  AsyncJsonResponse* response = prepareResponse(request);
  JsonObject doc = response->getRoot();
  doc["Value"].to<JsonArray>();
  response->setLength();
  request->send(response);
}

void AlpacaModule::setupManagementRoutes() {
  constexpr char MGMT_PREFIX[] = "/management";
  constexpr size_t MGMT_PREFIX_LEN = sizeof(MGMT_PREFIX) - 1; // 11

  _server->on(AsyncURIMatcher::prefix(MGMT_PREFIX), HTTP_GET, [this](AsyncWebServerRequest* request) {
    const char* subPath = request->url().c_str() + MGMT_PREFIX_LEN;

    if (strcmp(subPath, "/apiversions") == 0) {
      AsyncJsonResponse* response = this->prepareResponse(request);
      JsonObject doc = response->getRoot();
      JsonArray Value = doc["Value"].to<JsonArray>();
      Value.add(1);
      response->setLength();
      request->send(response);
      return;
    }

    if (strcmp(subPath, "/v1/description") == 0) {
      AsyncJsonResponse* response = this->prepareResponse(request);
      JsonObject doc = response->getRoot();
      JsonObject Value = doc["Value"].to<JsonObject>();
      Value["ServerName"] = "TeslaBoard Alpaca Device";
      Value["Manufacturer"] = "Stefano Tesla";
      Value["ManufacturerVersion"] = "4.0.1";
      Value["Location"] = "Empoli, IT";
      response->setLength();
      request->send(response);
      return;
    }

    if (strcmp(subPath, "/v1/configureddevices") == 0) {
      AsyncJsonResponse* response = this->prepareResponse(request);
      JsonObject doc = response->getRoot();
      JsonArray Value = doc["Value"].to<JsonArray>();

      uint64_t chipMac = ESP.getEfuseMac();
      uint8_t mac[6];
      for (int i = 0; i < 6; i++) {
        mac[i] = (chipMac >> (i * 8)) & 0xFF;
      }
      char macPart[9];
      snprintf(macPart, sizeof(macPart), "%02x%02x%02x%02x", mac[2], mac[3], mac[4], mac[5]);
      char fullID[46];
      char nameBuf[64];

      if (Dome.isEnable()) {
        JsonObject dome = Value.add<JsonObject>();
        snprintf(nameBuf, sizeof(nameBuf), "%s - %s", Dome.getIdentifier().c_str(), Board.getIdentifier().c_str());
        dome["DeviceName"] = nameBuf;
        dome["DeviceType"] = "Dome";
        dome["DeviceNumber"] = 0;
        snprintf(fullID, sizeof(fullID), "%s-ba0f-4834-b299-79a629f2ee59", macPart);
        dome["UniqueID"] = fullID;
      }

      if (Switches.isEnable()) {
        JsonObject switc = Value.add<JsonObject>();
        snprintf(nameBuf, sizeof(nameBuf), "%s - %s", Switches.getIdentifier().c_str(), Board.getIdentifier().c_str());
        switc["DeviceName"] = nameBuf;
        switc["DeviceType"] = "Switch";
        switc["DeviceNumber"] = 0;
        snprintf(fullID, sizeof(fullID), "%s-aa85-49ed-8799-9f50c0969ede", macPart);
        switc["UniqueID"] = fullID;
      }

      if (CoverCalibrator.isEnable()) {
        JsonObject cover = Value.add<JsonObject>();
        snprintf(nameBuf, sizeof(nameBuf), "%s - %s", CoverCalibrator.getIdentifier().c_str(), Board.getIdentifier().c_str());
        cover["DeviceName"] = nameBuf;
        cover["DeviceType"] = "CoverCalibrator";
        cover["DeviceNumber"] = 0;
        snprintf(fullID, sizeof(fullID), "%s-4862-4947-a8f5-196b2ee72529", macPart);
        cover["UniqueID"] = fullID;
      }

      if (Safety.isEnable()) {
        JsonObject safety = Value.add<JsonObject>();
        snprintf(nameBuf, sizeof(nameBuf), "%s - %s", Safety.getIdentifier().c_str(), Board.getIdentifier().c_str());
        safety["DeviceName"] = nameBuf;
        safety["DeviceType"] = "SafetyMonitor";
        safety["DeviceNumber"] = 0;
        snprintf(fullID, sizeof(fullID), "%s-4c7c-b4f8-ea35ef7208bc", macPart);
        safety["UniqueID"] = fullID;
      }

      response->setLength();
      request->send(response);
      return;
    }

    request->send(404, "text/plain", "Management endpoint not found");
  }).addMiddleware(&getParams);
}

void AlpacaModule::setupAlpacaDiscovery() {
    if (_udp.listen(32227)) {
        _udp.onPacket([](AsyncUDPPacket packet) {
            if (packet.length() < 16) {
                return;
            }
            if (strncmp("alpacadiscovery1", (char *)packet.data(), 16) != 0) {
                return;
            }
            packet.printf("{\"alpacaport\": %d}", 4567);
        });
    }
}

