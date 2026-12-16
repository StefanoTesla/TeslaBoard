#include "../SwitchModule.h"

#undef LOG_TAG
#define LOG_TAG "Switch Alpaca Handler"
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

int SwitchModule::alpacaErrNumber(Err e) {
    switch (e) {
        case Err::Ok:                     return 0;
        case Err::InvalidId:              return 1025;   // 0x401 InvalidValue
        case Err::NotWritable:            return 1024;   // 0x400 NotImplemented
        case Err::ValueBelowMin:          return 1025;
        case Err::ValueAboveMax:          return 1025;
        case Err::NotAsyncSwitch:         return 1024;
        case Err::NotImplemented:         return 1024;
        case Err::ActionNotImplemented:   return 1036;
        default:                          return 1024;
    }
}

const char* SwitchModule::alpacaErrMessage(Err e) {
    switch (e) {
        case Err::Ok:                     return "";
        case Err::InvalidId:              return "Switch ID does not exist";
        case Err::NotWritable:            return "Cannot write to a non-writable switch";
        case Err::ValueBelowMin:          return "Value below minimum";
        case Err::ValueAboveMax:          return "Value above maximum";
        case Err::NotAsyncSwitch:         return "Switch does not support async operation";
        case Err::NotImplemented:         return "Method not implemented";
        case Err::ActionNotImplemented:   return "Action not implemented";
        default:                          return "Unknown error";
    }
}

void SwitchModule::formatAlpacaOutput(const CommandResult& r, JsonObject doc) {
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

void SwitchModule::readNeedParameters(AsyncWebServerRequest* request, CmdNeeds needs){

  if(!needs.action && !needs.id && !needs.value && !needs.state){
    return;
  }

  alpaP.id = -1;
  alpaP.state = -1;
  alpaP.value = -1;
  alpaP.action[0] = '\0';

  int paramsNr = request->params();
  for (int i = 0; i < paramsNr; i++) {
    const AsyncWebParameter* p = request->getParam(i);
    const char* name = p->name().c_str();

    if(needs.action && strcasecmp(name, "action")== 0){
      p->value().toCharArray(alpaP.action,30);
      continue;
    }
    if (needs.id && strcasecmp(name, "id") == 0){ 
      alpaP.id = p->value().toInt();
      continue;
    }

    if (needs.value && strcasecmp(name, "value") == 0 ){ 
      alpaP.value = p->value().toInt();
      continue; 
    }
    if (needs.state && strcasecmp(name, "state") == 0) {
      LOGE("State parameter found, value is: %s",p->value().c_str());
      if (p->value().equalsIgnoreCase("true"))       alpaP.state = 1;
      else if (p->value().equalsIgnoreCase("false")) alpaP.state = 0;
      }
  }
}


SwitchModule::SwitchCommandEnum SwitchModule::parseGetAlpacaCommand(const char* subPath) {

  switch (*subPath)
  {
  case 'a':

    break;
  case 'c':
            if (strcmp(subPath, "canasync") == 0)               return SwitchCommandEnum::CanAsync;
            if (strcmp(subPath, "canwrite") == 0)               return SwitchCommandEnum::CanWrite;
            if (strcmp(subPath, "connected") == 0)              return SwitchCommandEnum::Connected;//common
            if (strcmp(subPath, "connecting") == 0)             return SwitchCommandEnum::Connecting;//common
    break;
  case 'd':
            if (strcmp(subPath, "devicestate") == 0)            return SwitchCommandEnum::DeviceState;
            if (strcmp(subPath, "description") == 0)            return SwitchCommandEnum::Description;//common
            if (strcmp(subPath, "driverversion") == 0)          return SwitchCommandEnum::DriverVersion;//common
            if (strcmp(subPath, "driverinfo") == 0)             return SwitchCommandEnum::DriverInfo;//common
    break;
  case 'g':
            if (strcmp(subPath, "getswitch") == 0)              return SwitchCommandEnum::GetSwitch;
            if (strcmp(subPath, "getswitchdescription") == 0)   return SwitchCommandEnum::GetSwitchDescription;
            if (strcmp(subPath, "getswitchname") == 0)          return SwitchCommandEnum::GetSwitchName;
            if (strcmp(subPath, "getswitchvalue") == 0)         return SwitchCommandEnum::GetSwitchValue;
    break;
  case 'i':
            if (strcmp(subPath, "interfaceversion") == 0)       return SwitchCommandEnum::InterfaceVersion; //common
    break;
  case 'm':
            if (strcmp(subPath, "maxswitch") == 0)              return SwitchCommandEnum::MaxSwitch;
            if (strcmp(subPath, "minswitchvalue") == 0)         return SwitchCommandEnum::MinSwitchValue;
            if (strcmp(subPath, "maxswitchvalue") == 0)         return SwitchCommandEnum::MaxSwitchValue;
    break;

  case 's':
            if (strcmp(subPath, "supportedactions") == 0)       return SwitchCommandEnum::SupportedActions;//common
            if (strcmp(subPath, "statechangecomplete") == 0)    return SwitchCommandEnum::StateChangeComplete;
            if (strcmp(subPath, "switchstep") == 0)             return SwitchCommandEnum::SwitchStep;
    break;
  case 'n':
            if (strcmp(subPath, "name") == 0)                   return SwitchCommandEnum::Name;//common
    break;
    
  }
    return SwitchCommandEnum::Unknown;
}

SwitchModule::SwitchCommandEnum SwitchModule::parsePutAlpacaCommand(const char* subPath) {
  switch(*subPath)
  {
    case 'a':

        if (strcmp(subPath, "action") == 0)                       return SwitchCommandEnum::Action;//common
        break;
    case 'c':
        if (strcmp(subPath, "cancelasync") == 0)                  return SwitchCommandEnum::CancelAsync;//common
        if (strcmp(subPath, "connect") == 0)                      return SwitchCommandEnum::Connect;//common
        if (strcmp(subPath, "connected") == 0)                    return SwitchCommandEnum::Connected;//common
        if (strcmp(subPath, "commandblind") == 0)                 return SwitchCommandEnum::CmdBlind;//common
        if (strcmp(subPath, "commandbool") == 0)                  return SwitchCommandEnum::CmdBool;//common
        if (strcmp(subPath, "commandstring") == 0)                return SwitchCommandEnum::CmdString;//common
        break;
    case 'd':
        if (strcmp(subPath, "disconnect") == 0)                   return SwitchCommandEnum::Disconnect;//common
        break;

    case 's':
        if (strcmp(subPath, "setasync") == 0)                     return SwitchCommandEnum::SetAsync;
        if (strcmp(subPath, "setasyncvalue") == 0)                return SwitchCommandEnum::SetAsyncValue;
        if (strcmp(subPath, "setswitch") == 0)                    return SwitchCommandEnum::SetSwitch;
        if (strcmp(subPath, "setswitchname") == 0)                return SwitchCommandEnum::SetSwitchName;
        if (strcmp(subPath, "setswitchvalue") == 0)               return SwitchCommandEnum::SetSwitchValue;
        break;
  }
 
  return SwitchCommandEnum::Unknown;
}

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

  LOGE("Id given is: %d",alpaP.id);
  LOGE("Value given is: %d",alpaP.value);
  LOGE("State given is: %d",alpaP.state);
  LOGE("Action given is: %s",alpaP.action);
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

#pragma endregion
