#include "../CoverCalibratorModule.h"

#undef LOG_TAG
#define LOG_TAG "Cover Calibrato Alpaca Handler"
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

int CoverCalibratorModule::alpacaErrNumber(Err e) {
    switch (e) {
        case Err::Ok:                     return 0;
        case Err::BrightnessBelowMin:     return 1025;
        case Err::BrightnessAboveMax:     return 1025;
        case Err::CalibratorNotEnable:    return 1024;
        case Err::CoverNotEnable:         return 1024;
        case Err::ActionNotImplemented:   return 1036;
        default:                          return 1024;
    }
}

const char* CoverCalibratorModule::alpacaErrMessage(Err e) {
    switch (e) {
        case Err::Ok:                     return "";
        case Err::BrightnessBelowMin:     return "Brightness below minimum";
        case Err::BrightnessAboveMax:     return "Brightness above maximum";
        case Err::CalibratorNotEnable:    return "Calibrator not enabled";
        case Err::CoverNotEnable:         return "Cover not enabled";
        case Err::ActionNotImplemented:   return "Action not implemented";
        default:                          return "Unknown error";
    }
}


void CoverCalibratorModule::formatAlpacaOutput(const CommandResult& r, JsonObject doc) {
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

void CoverCalibratorModule::readNeedParameters(AsyncWebServerRequest* request, CmdNeeds needs){

  if(!needs.action && !needs.brightness){
    return;
  }

  alpaP.brightnsess = -1;
  alpaP.action[0] = '\0';

  int paramsNr = request->params();
  for (int i = 0; i < paramsNr; i++) {
    const AsyncWebParameter* p = request->getParam(i);
    const char* name = p->name().c_str();

    if(needs.action && strcasecmp(name, "action")== 0){
      p->value().toCharArray(alpaP.action,30);
      continue;
    }
    if (needs.brightness && strcasecmp(name, "brightness") == 0){ 
      alpaP.brightnsess = p->value().toInt();
      continue;
    }
  }
}


CoverCalibratorModule::CoverCalCommandEnum CoverCalibratorModule::parseGetAlpacaCommand(const char* subPath) {

  switch (*subPath)
  {
  case 'a':

    break;
  case 'c':
            if (strcmp(subPath, "connected") == 0)              return CoverCalCommandEnum::Connected;//common
            if (strcmp(subPath, "connecting") == 0)             return CoverCalCommandEnum::Connecting;//common
    break;
  case 'd':
            if (strcmp(subPath, "devicestate") == 0)            return CoverCalCommandEnum::DeviceState;
            if (strcmp(subPath, "description") == 0)            return CoverCalCommandEnum::Description;//common
            if (strcmp(subPath, "driverversion") == 0)          return CoverCalCommandEnum::DriverVersion;//common
            if (strcmp(subPath, "driverinfo") == 0)             return CoverCalCommandEnum::DriverInfo;//common
    break;
    break;
  case 'i':
            if (strcmp(subPath, "interfaceversion") == 0)       return CoverCalCommandEnum::InterfaceVersion; //common
    break;
  case 'm':
            if (strcmp(subPath, "maxbrightness") == 0)              return CoverCalCommandEnum::MaxBrightness;

    break;

  case 's':
            if (strcmp(subPath, "supportedactions") == 0)       return CoverCalCommandEnum::SupportedActions;//common
    break;
  case 'n':
            if (strcmp(subPath, "name") == 0)                   return CoverCalCommandEnum::Name;//common
    break;
    
  }
    return CoverCalCommandEnum::Unknown;
}

CoverCalibratorModule::CoverCalCommandEnum CoverCalibratorModule::parsePutAlpacaCommand(const char* subPath) {
  switch(*subPath)
  {
    case 'a':

        if (strcmp(subPath, "action") == 0)                       return CoverCalCommandEnum::Action;//common
        break;
    case 'c':
        if (strcmp(subPath, "connect") == 0)                      return CoverCalCommandEnum::Connect;//common
        if (strcmp(subPath, "connected") == 0)                    return CoverCalCommandEnum::Connected;//common
        if (strcmp(subPath, "commandblind") == 0)                 return CoverCalCommandEnum::CmdBlind;//common
        if (strcmp(subPath, "commandbool") == 0)                  return CoverCalCommandEnum::CmdBool;//common
        if (strcmp(subPath, "commandstring") == 0)                return CoverCalCommandEnum::CmdString;//common
        break;
    case 'd':
        if (strcmp(subPath, "disconnect") == 0)                   return CoverCalCommandEnum::Disconnect;//common
        break;

        break;
  }
 
  return CoverCalCommandEnum::Unknown;
}
/*
void SwitchModule::handleAlpacaRequest(AsyncWebServerRequest* request){
  auto& alpaca = AlpacaModule::getInstance();
  const char* subPath = request->url().c_str() + (sizeof(ALPACA_SW_PREFIX) - 1);
  SwitchCommandEnum command = SwitchCommandEnum::Unknown;
    
  if(request->method() == HTTP_GET){
      command = parseGetAlpacaCommand(subPath);
  } else if (request->method() == HTTP_PUT){
      command = parsePutAlpacaCommand(subPath);
  }

  if(command == SwitchCommandEnum::Unknown){
    request->send(400, "text/plain", "Unknown Command");
    return;
  }

  CmdNeeds need = needsFor(command);
  readNeedParameters(request,need);

  AsyncJsonResponse* response = alpaca.prepareResponse(request);
  JsonObject doc = response->getRoot();

  if (command == SwitchCommandEnum::DeviceState){
    JsonArray Value = doc["Value"].to<JsonArray>();
    

    for (int i = 0; i < configuredSwitches ; i++) {
      if (Switches[i] == nullptr) continue;

      JsonObject getSwitch = Value.add<JsonObject>();
      sprintf(_DeviceStateName, "GetSwitch%d", i);
      getSwitch["Name"] = _DeviceStateName;
      getSwitch["Value"] = getSwitchState(i) ? true : false;

      // GetSwitchValue - valore numerico
      JsonObject getSwitchValue = Value.add<JsonObject>();
      sprintf(_DeviceStateName, "GetSwitchValue%d", i);
      getSwitchValue["Name"] = _DeviceStateName;
      getSwitchValue["Value"] = getSwitchState(i);

      // StateChangeComplete - operazione completata
      JsonObject StateChangeComplete = Value.add<JsonObject>();
      sprintf(_DeviceStateName, "StateChangeComplete%d", i);
      StateChangeComplete["Name"] = _DeviceStateName;

      if(getType(i) == Type::Servo){
        StateChangeComplete["Value"] = getServoIsMoving(i) ? false : true;
      } else {
        StateChangeComplete["Value"] = true;
      }
    }

    response->setLength();
    request->send(response);
    return;
  }


  CommandResult r = executeCommand(command,need, alpaP.id, alpaP.value, alpaP.state);

  formatAlpacaOutput(r, doc);
  response->setLength();
  request->send(response);
  }
*/
#pragma endregion
