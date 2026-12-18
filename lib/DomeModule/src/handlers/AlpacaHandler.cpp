#include "../DomeModule.h"

#undef LOG_TAG
#define LOG_TAG "Dome Alpaca Handler"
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

int DomeModule::alpacaErrNumber(Err e) {
    switch (e) {
        case Err::Ok:                     return 0;

        case Err::MethodNotImplemented:
        case Err::PropertyNotImplemented:
          return 1024;
        
        case Err::ActionNotImplemented:   return 1036;
        default:                          return 1024;
    }
}

const char* DomeModule::alpacaErrMessage(Err e) {
    switch (e) {
        case Err::Ok:                           return "";
        case Err::MethodNotImplemented:         return "Method not implemented";
        case Err::PropertyNotImplemented:       return "Method not implemented";
        case Err::ActionNotImplemented:         return "Action not implemented";
        default:                                return "Unknown error";
    }
}

void DomeModule::formatAlpacaOutput(const CommandResult& r, JsonObject doc) {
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

void DomeModule::readNeedParameters(AsyncWebServerRequest* request){


}


DomeModule::DomeCommandEnum DomeModule::parseGetAlpacaCommand(const char* subPath) {

  switch (*subPath)
  {
  case 'a':

    break;
  case 'c':

            if (strcmp(subPath, "connected") == 0)              return DomeCommandEnum::Connected;//common
            if (strcmp(subPath, "connecting") == 0)             return DomeCommandEnum::Connecting;//common
    break;
  case 'd':
            if (strcmp(subPath, "devicestate") == 0)            return DomeCommandEnum::DeviceState;
            if (strcmp(subPath, "description") == 0)            return DomeCommandEnum::Description;//common
            if (strcmp(subPath, "driverversion") == 0)          return DomeCommandEnum::DriverVersion;//common
            if (strcmp(subPath, "driverinfo") == 0)             return DomeCommandEnum::DriverInfo;//common
    break;
  case 'g':

    break;
  case 'i':
            if (strcmp(subPath, "interfaceversion") == 0)       return DomeCommandEnum::InterfaceVersion; //common
    break;
  case 'm':

    break;

  case 's':
            if (strcmp(subPath, "supportedactions") == 0)       return DomeCommandEnum::SupportedActions;//common
    break;
  case 'n':
            if (strcmp(subPath, "name") == 0)                   return DomeCommandEnum::Name;//common
    break;
    
  }
    return DomeCommandEnum::Unknown;
}

DomeModule::DomeCommandEnum DomeModule::parsePutAlpacaCommand(const char* subPath) {
  switch(*subPath)
  {
    case 'a':

        if (strcmp(subPath, "action") == 0)                       return DomeCommandEnum::Action;//common
        break;
    case 'c':
        if (strcmp(subPath, "connect") == 0)                      return DomeCommandEnum::Connect;//common
        if (strcmp(subPath, "connected") == 0)                    return DomeCommandEnum::Connected;//common
        if (strcmp(subPath, "commandblind") == 0)                 return DomeCommandEnum::CmdBlind;//common
        if (strcmp(subPath, "commandbool") == 0)                  return DomeCommandEnum::CmdBool;//common
        if (strcmp(subPath, "commandstring") == 0)                return DomeCommandEnum::CmdString;//common
        break;
    case 'd':
        if (strcmp(subPath, "disconnect") == 0)                   return DomeCommandEnum::Disconnect;//common
        break;

    case 's':
        break;
  }
 
  return DomeCommandEnum::Unknown;
}

void DomeModule::handleAlpacaRequest(AsyncWebServerRequest* request){
  auto& alpaca = AlpacaModule::getInstance();
  const char* subPath = request->url().c_str() + (sizeof(ALPACA_SW_PREFIX) - 1);
  DomeCommandEnum command = DomeCommandEnum::Unknown;
    
  if(request->method() == HTTP_GET){
      command = parseGetAlpacaCommand(subPath);
  } else if (request->method() == HTTP_PUT){
      command = parsePutAlpacaCommand(subPath);
  }

  if(command == DomeCommandEnum::Unknown){
    request->send(400, "text/plain", "Unknown Command");
    return;
  }


  AsyncJsonResponse* response = alpaca.prepareResponse(request);
  JsonObject doc = response->getRoot();

  if (command == DomeCommandEnum::DeviceState){
    JsonArray Value = doc["Value"].to<JsonArray>();
    

    response->setLength();
    request->send(response);
    return;
  }


  CommandResult r = executeCommand(command);

  if(r.error==Err::EndOfSwitch){
    request->send(500, "text/plain", "Executer EOS exception");
  }
  
  formatAlpacaOutput(r, doc);
  response->setLength();
  request->send(response);
  }

#pragma endregion
