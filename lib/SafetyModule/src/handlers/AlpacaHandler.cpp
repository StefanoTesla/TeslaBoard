#include "../SafetyModule.h"

#undef LOG_TAG
#define LOG_TAG "Safety Alpaca Handler"
#ifdef SWITCHES_LOG
  #define LOGV(...) ESP_LOGV(LOG_TAG, __VA_ARGS__)
  #define LOGD(...) ESP_LOGD(LOG_TAG, __VA_ARGS__)
  #define LOGI(...) ESP_LOGI(LOG_TAG, __VA_ARGS__)
  #define LOGW(...) ESP_LOGW(LOG_TAG, __VA_ARGS__)
  #define LOGE(...) ESP_LOGE(LOG_TAG, __VA_ARGS__)
#else
  #define LOGV(...) do {} while (0)
  #define LOGD(...) do {} while (0)
  #define LOGI(...) do {} while (0)
  #define LOGW(...) do {} while (0)
  #define LOGE(...) ESP_LOGE(LOG_TAG, __VA_ARGS__)
#endif

int SafetyModule::alpacaErrNumber(Err e) {
    switch (e) {
        case Err::Ok:                     return 0;
        case Err::NotImplemented:         return 1024;
        case Err::ActionNotImplemented:   return 1036;
        default:                          return 1024;
    }
}

const char* SafetyModule::alpacaErrMessage(Err e) {
    switch (e) {
        case Err::Ok:                     return "";
        case Err::NotImplemented:         return "Method not implemented";
        case Err::ActionNotImplemented:   return "Action not implemented";
        default:                          return "Unknown error";
    }
}

void SafetyModule::formatAlpacaOutput(const CommandResult& r, JsonObject doc) {
    doc["ErrorNumber"]  = alpacaErrNumber(r.error);
    doc["ErrorMessage"] = (r.error == Err::Ok) ? "" : alpacaErrMessage(r.error);

    if (r.error != Err::Ok) {
        doc.remove("Value");
        return;
    }

    switch (r.tag) {
        case ResultTag::None:   doc.remove("Value");       break;
        case ResultTag::Bool:   doc["Value"] = r.boolValue;   break;
        case ResultTag::Int:    doc["Value"] = r.intValue;    break;
        case ResultTag::String: doc["Value"] = r.stringValue; break;

        case ResultTag::Actions:
          JsonArray array = doc["Value"].to<JsonArray>();
            if (r.actionsArray != nullptr) {
            for (int i = 0; r.actionsArray[i] != nullptr; i++) {
              array.add(r.actionsArray[i]);
            }
        }
    }

}

void SafetyModule::readNeedParameters(AsyncWebServerRequest* request, CmdNeeds needs){

  if(!needs.action){
    return;
  }

  alpaP.action[0] = '\0';

  int paramsNr = request->params();
  for (int i = 0; i < paramsNr; i++) {
    const AsyncWebParameter* p = request->getParam(i);
    const char* name = p->name().c_str();

    if(needs.action && strcasecmp(name, "action")== 0){
      p->value().toCharArray(alpaP.action,30);
      continue;
    }

  }
}

SafetyModule::SafetyCommandEnum SafetyModule::parseGetAlpacaCommand(const char* subPath) {

  switch (*subPath)
  {
  case 'a':

    break;
  case 'c':
            if (strcmp(subPath, "connected") == 0)              return SafetyCommandEnum::Connected;//common
            if (strcmp(subPath, "connecting") == 0)             return SafetyCommandEnum::Connecting;//common
    break;
  case 'd':
            if (strcmp(subPath, "devicestate") == 0)            return SafetyCommandEnum::DeviceState;
            if (strcmp(subPath, "description") == 0)            return SafetyCommandEnum::Description;//common
            if (strcmp(subPath, "driverversion") == 0)          return SafetyCommandEnum::DriverVersion;//common
            if (strcmp(subPath, "driverinfo") == 0)             return SafetyCommandEnum::DriverInfo;//common
    break;
    break;
  case 'i':
            if (strcmp(subPath, "issafe") == 0)       return SafetyCommandEnum::IsSafe; //common
            if (strcmp(subPath, "interfaceversion") == 0)       return SafetyCommandEnum::InterfaceVersion; //common
    break;

  case 's':
            if (strcmp(subPath, "supportedactions") == 0)       return SafetyCommandEnum::SupportedActions;//common
    break;
  case 'n':
            if (strcmp(subPath, "name") == 0)                   return SafetyCommandEnum::Name;//common
    break;
    
  }
    return SafetyCommandEnum::Unknown;
}

SafetyModule::SafetyCommandEnum SafetyModule::parsePutAlpacaCommand(const char* subPath) {
  switch(*subPath)
  {
    case 'a':

        if (strcmp(subPath, "action") == 0)                       return SafetyCommandEnum::Action;//common
        break;
    case 'c':
        if (strcmp(subPath, "connect") == 0)                      return SafetyCommandEnum::Connect;//common
        if (strcmp(subPath, "connected") == 0)                    return SafetyCommandEnum::Connected;//common
        if (strcmp(subPath, "commandblind") == 0)                 return SafetyCommandEnum::CmdBlind;//common
        if (strcmp(subPath, "commandbool") == 0)                  return SafetyCommandEnum::CmdBool;//common
        if (strcmp(subPath, "commandstring") == 0)                return SafetyCommandEnum::CmdString;//common
        break;
    case 'd':
        if (strcmp(subPath, "disconnect") == 0)                   return SafetyCommandEnum::Disconnect;//common
        break;
  
  }
 
  return SafetyCommandEnum::Unknown;
}

void SafetyModule::handleAlpacaRequest(AsyncWebServerRequest* request){
  auto& alpaca = AlpacaModule::getInstance();
  const char* subPath = request->url().c_str() + (sizeof(ALPACA_SF_PREFIX) - 1);
  SafetyCommandEnum command = SafetyCommandEnum::Unknown;
    
  if(request->method() == HTTP_GET){
      command = parseGetAlpacaCommand(subPath);
  } else if (request->method() == HTTP_PUT){
      command = parsePutAlpacaCommand(subPath);
  }

  if(command == SafetyCommandEnum::Unknown){
    request->send(400, "text/plain", "Unknown Command");
    return;
  }

  CmdNeeds need = needsFor(command);
  readNeedParameters(request,need);

  AsyncJsonResponse* response = alpaca.prepareResponse(request);
  JsonObject doc = response->getRoot();

  if (command == SafetyCommandEnum::DeviceState){
    JsonArray Value = doc["Value"].to<JsonArray>();
    JsonObject isSafeObj = Value.add();

    isSafeObj["Name"] = "isSafe";
    isSafeObj["Value"] = isSafe();

    response->setLength();
    request->send(response);
    return;
  }


  CommandResult r = executeCommand(command, need);

  if(r.error==Err::EndOfSwitch){
    request->send(500, "text/plain", "Executer EOS exception");
  }
  
  formatAlpacaOutput(r, doc);
  response->setLength();
  request->send(response);
  }

#pragma endregion
