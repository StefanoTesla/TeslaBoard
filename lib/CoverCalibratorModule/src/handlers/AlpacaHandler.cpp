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
        case Err::CoverIsMoving:          return 1035;
        case Err::ActionNotImplemented:   return 1036;
        case Err::MethodNotImplemented:   return 1024;
        default:                          return 1024;
    }
}

const char* CoverCalibratorModule::alpacaErrMessage(Err e) {
    switch (e) {
        case Err::Ok:                     return "";
        case Err::CalibratorNotEnable:    return "Calibrator not enabled";
        case Err::BrightnessBelowMin:     return "Brightness below minimum";
        case Err::BrightnessAboveMax:     return "Brightness above maximum";
        case Err::CoverNotEnable:         return "Cover not enabled";
        case Err::CoverIsMoving:          return "Cover is moving";
        case Err::MethodNotImplemented:   return "Method no implemented";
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

bool CoverCalibratorModule::parseStrictUInt32(const char* s) {
    if (s == nullptr || *s == '\0') return false;
    uint8_t len = 0;

    while (*s) {
        if (!isdigit((unsigned char)*s)) return false;
        if (++len > 10) return false; 
        s++;
    }

    return true;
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
      if(parseStrictUInt32(p->value().c_str())){
        alpaP.brightnsess = p->value().toInt();
      }
      
      continue;
    }
  }
}


CoverCalibratorModule::CoverCalCommandEnum CoverCalibratorModule::parseGetAlpacaCommand(const char* subPath) {

  switch (*subPath)
  {
  case 'b':
            if (strcmp(subPath, "brightness") == 0)               return CoverCalCommandEnum::Brightness;//common
    break;
  case 'c': 
            if (strcmp(subPath, "calibratorchanging") == 0)       return CoverCalCommandEnum::CalibratorChanging;
            if (strcmp(subPath, "calibratorstate") == 0)          return CoverCalCommandEnum::CalibratorState;
            if (strcmp(subPath, "covermoving") == 0)              return CoverCalCommandEnum::CoverMoving;
            if (strcmp(subPath, "coverstate") == 0)               return CoverCalCommandEnum::CoverState;
            if (strcmp(subPath, "connected") == 0)                return CoverCalCommandEnum::Connected;//common
            if (strcmp(subPath, "connecting") == 0)               return CoverCalCommandEnum::Connecting;//common
    break;

  case 'd':
            if (strcmp(subPath, "devicestate") == 0)              return CoverCalCommandEnum::DeviceState;
            if (strcmp(subPath, "description") == 0)              return CoverCalCommandEnum::Description;//common
            if (strcmp(subPath, "driverversion") == 0)            return CoverCalCommandEnum::DriverVersion;//common
            if (strcmp(subPath, "driverinfo") == 0)               return CoverCalCommandEnum::DriverInfo;//common
    break; 

  case 'i':
            if (strcmp(subPath, "interfaceversion") == 0)         return CoverCalCommandEnum::InterfaceVersion; //common
    break;  
  case 'n': 
            if (strcmp(subPath, "name") == 0)                     return CoverCalCommandEnum::Name;//common
    break;

  case 'm':
            if (strcmp(subPath, "maxbrightness") == 0)            return CoverCalCommandEnum::MaxBrightness;
    break;

  case 's':
            if (strcmp(subPath, "supportedactions") == 0)         return CoverCalCommandEnum::SupportedActions;//common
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
        if (strcmp(subPath, "calibratoroff") == 0)                return CoverCalCommandEnum::CalibratorOff;
        if (strcmp(subPath, "calibratoron") == 0)                 return CoverCalCommandEnum::CalibratorOn;
        if (strcmp(subPath, "closecover") == 0)                   return CoverCalCommandEnum::CloseCover;
        if (strcmp(subPath, "connect") == 0)                      return CoverCalCommandEnum::Connect;
        if (strcmp(subPath, "connect") == 0)                      return CoverCalCommandEnum::Connect;
        if (strcmp(subPath, "connect") == 0)                      return CoverCalCommandEnum::Connect;//common
        if (strcmp(subPath, "connected") == 0)                    return CoverCalCommandEnum::Connected;//common
        if (strcmp(subPath, "commandblind") == 0)                 return CoverCalCommandEnum::CmdBlind;//common
        if (strcmp(subPath, "commandbool") == 0)                  return CoverCalCommandEnum::CmdBool;//common
        if (strcmp(subPath, "commandstring") == 0)                return CoverCalCommandEnum::CmdString;//common
        break;
    case 'd':
        if (strcmp(subPath, "disconnect") == 0)                   return CoverCalCommandEnum::Disconnect;//common
        break;
    
    case 'h':
        if (strcmp(subPath, "haltcover") == 0)                   return CoverCalCommandEnum::HaltCover;
      break;

    case 'o':
        if (strcmp(subPath, "opencover") == 0)                   return CoverCalCommandEnum::OpenCover;
        break;
  }
 
  return CoverCalCommandEnum::Unknown;
}

void CoverCalibratorModule::handleAlpacaRequest(AsyncWebServerRequest* request){
  auto& alpaca = AlpacaModule::getInstance();
  const char* subPath = request->url().c_str() + (sizeof(ALPACA_SW_PREFIX) - 1);
  CoverCalCommandEnum command = CoverCalCommandEnum::Unknown;
    
  if(request->method() == HTTP_GET){
      command = parseGetAlpacaCommand(subPath);
  } else if (request->method() == HTTP_PUT){
      command = parsePutAlpacaCommand(subPath);
  }

  if(command == CoverCalCommandEnum::Unknown){
    request->send(400, "text/plain", "Unknown Command");
    return;
  }

  CmdNeeds need = needsFor(command);
  readNeedParameters(request,need);

  AsyncJsonResponse* response = alpaca.prepareResponse(request);
  JsonObject doc = response->getRoot();

  if (command == CoverCalCommandEnum::DeviceState){
    JsonArray Value = doc["Value"].to<JsonArray>();
    
    JsonObject calState = Value.add<JsonObject>();
    calState["Name"] = "CalibratorState";
    calState["Value"] = calibrator.getStatus();

    if(calibrator.getStatus() != 0){

      JsonObject bri = Value.add<JsonObject>();
      bri["Name"] = "Brightness";
      bri["Value"] = calibrator.getBrightness();

      JsonObject calCh = Value.add<JsonObject>();
      calCh["Name"] = "CalibratorChanging";
      calCh["Value"] = false;

    }

    JsonObject covState = Value.add<JsonObject>();
    covState["Name"] = "CoverState";
    covState["Value"] = cover.getStatus();

    if(cover.getStatus() != 0){

      JsonObject covMov = Value.add<JsonObject>();
      covMov["Name"] = "CoverMoving";
      covMov["Value"] = cover.isMoving();

    }

    response->setLength();
    request->send(response);
    return;

  }





  CommandResult r = executeCommand(command,need, alpaP.brightnsess);

  if(r.error==Err::EndOfSwitch){
    request->send(500, "text/plain", "Executer EOS exception");
  }
  
  formatAlpacaOutput(r, doc);
  response->setLength();
  request->send(response);
  }

#pragma endregion
