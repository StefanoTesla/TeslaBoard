#include "CoverCalibratorModule.h"
#include "esp_log.h"
#undef LOG_TAG
#define LOG_TAG "CovCal"
#define ALPACA_CC_PREFIX "/api/v1/covercalibrator/0/"
#ifdef COVER_CALIBRATOR_LOG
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

#pragma region Configuration
/* here we write additional data if nvs was empty*/
void CoverCalibratorModule::initSecondaryData() {
    NvsManager::getInstance().putString("calibrator", "{}");
    NvsManager::getInstance().putString("cover", "{}");
}

/* here we load secondary data during the begin */
void CoverCalibratorModule::loadSecondaryData() {
    String cfg;
    tmpCfg.clear();

    /* load calibrator data */
    LOGI("deserialization of calibrator json configuration");
    cfg = NvsManager::getInstance().getString("calibrator","{}");
    LOGD("raw calibrator json is: %s",cfg.c_str());
    DeserializationError error = deserializeJson(tmpCfg, cfg);
    LOGD("calibrator deserialization ret val: %d 0=no error",error);
    if(!error){
        calibrator.begin(tmpCfg);
    }

    /* load cover data */
    cfg = NvsManager::getInstance().getString("cover","{}");
    LOGD("raw cover json is: %s",cfg.c_str());
    error = deserializeJson(tmpCfg, cfg);
    LOGD("cover cover ret val: %d 0=no error",error);

    if(!error){
        cover.begin(tmpCfg);
    }
    tmpCfg.clear();


    if(!cover.isEnable() && !calibrator.isEnable()){
      LOGD("Cover and Calibrator aren't enabled, going to disable the main module");
      moduleEnable = false;
    }
}


/* here we update the nvs when new schema is given */
bool CoverCalibratorModule::applySchemaUpgradeStep(uint16_t currentVersion) {
    LOGI("Applying schema upgrade step from version %u", currentVersion);

    if (!NvsManager::getInstance().openNVS(false, COVERC_SCHEMA_NAME)) {
        LOGE("Unable to open board namespace for schema upgrade");
        return false;
    }

    switch (currentVersion) {
        case 0:
            NvsManager::getInstance().putString("identifier", "CoverC");
            NvsManager::getInstance().putInt("schema", 1);
            NvsManager::getInstance().closeNVS();
            return true;

        default:
            LOGE("Unknown schema version %u for board upgrade", currentVersion);
            NvsManager::getInstance().closeNVS();
            return false;
    }
}

/* here we read secondary data during the get config */
void CoverCalibratorModule::appendSecondaryConfig(JsonObject dest) {
    JsonObject calibObj = dest["calibrator"].to<JsonObject>();
    calibrator.getConfiguration(calibObj);
    JsonObject coverObj = dest["cover"].to<JsonObject>();
    cover.getConfiguration(coverObj);
}


/* here the validation of secondary data when store configuration is called*/
bool CoverCalibratorModule::validateSecondaryConfig(const JsonObject &toBeValidated, JsonObject response) {
  JsonArray err = response["errors"].as<JsonArray>();

  if(!toBeValidated["calibrator"].is<JsonObject>()){
      err.add("Calibrator Configuration is missing");
      LOGE("Calibrator object is missing");
      return false;
  }

  calibrator.validateConfiguration(toBeValidated["calibrator"],response);

  if(err.size()>0){
      return false;
  }

  if(!toBeValidated["cover"].is<JsonObject>()){
      LOGE("Cover object is missing");
      err.add("Calibrator Configuration is missing");
      return false;
  }

  cover.validateConfiguration(toBeValidated["cover"],response);

  if(err.size()>0){
      return false;
  }

  rebootNeeded = response["reboot"].as<bool>();

  return err.size() == 0;
}

/* here we store secondary data during the save config */
void CoverCalibratorModule::storeSecondaryConfig(const JsonObject &toBeStored) {
    LOGI("Writing calibrator config");
    calibrator.storeConfiguration(toBeStored["calibrator"]);

    LOGI("Writing cover config");
    cover.storeConfiguration(toBeStored["cover"]);
}

/* before begin ends setup alpaca routes*/
void CoverCalibratorModule::onAfterFullLoad(){
    auto& alpaca = AlpacaModule::getInstance();

    alpaca.getServer().on(AsyncURIMatcher::prefix(ALPACA_CC_PREFIX), HTTP_GET | HTTP_PUT, [this](AsyncWebServerRequest* request) 
        { this->handleAlpacaRequest(request); }).addMiddleware(&getParams);
}

#pragma endregion


void CoverCalibratorModule::loop(){
    
    if(isEnable()){
        if(calibrator.isEnable()){
            calibrator.loop();
        }
        if(cover.isEnable()){
            cover.loop();
        }
    }
}


#pragma region Serial
/* SERIAL MANAGER */
CoverCalibratorModule::CCCommandEnum CoverCalibratorModule::parseUsbCommand(const char* cmd) {
    switch (*cmd)
    {

    case 'a':
        if (strcmp(cmd, "ACTION") == 0)             return CCCommandEnum::Action;
        break;
    case 'c':
        if (strcmp(cmd, "CAL_STATE") == 0)          return CCCommandEnum::CalibratorState;
        if (strcmp(cmd, "COV_STATE") == 0)          return CCCommandEnum::CoverState;
        if (strcmp(cmd, "CAL_BRI") == 0)            return CCCommandEnum::Brightness;
        if (strcmp(cmd, "CAL_MAX_BRI") == 0)        return CCCommandEnum::MaxBrightness;
        if (strcmp(cmd, "CAL_CHANGING") == 0)       return CCCommandEnum::CalibratorChanging;
        if (strcmp(cmd, "CAL_OFF") == 0)            return CCCommandEnum::CalibratorOff;
        if (strcmp(cmd, "CAL_ON") == 0)             return CCCommandEnum::CalibratorOn;
        if (strcmp(cmd, "COV_MOVING") == 0)         return CCCommandEnum::CoverMoving;
        if (strcmp(cmd, "COV_OPEN") == 0)           return CCCommandEnum::OpenCover;
        if (strcmp(cmd, "COV_CLOSE") == 0)          return CCCommandEnum::CloseCover;
        if (strcmp(cmd, "COV_HALT") == 0)           return CCCommandEnum::HaltCover;
        if (strcmp(cmd, "CMD_BLIND") == 0)          return CCCommandEnum::CmdBlind;
        if (strcmp(cmd, "CMD_BOOL") == 0)           return CCCommandEnum::CmdBool;
        if (strcmp(cmd, "CMD_STRING") == 0)         return CCCommandEnum::CmdString;
        if (strcmp(cmd, "CONNECT") == 0)            return CCCommandEnum::Connect;
        if (strcmp(cmd, "CONNECTING") == 0)         return CCCommandEnum::Connecting;
        if (strcmp(cmd, "CONNECTED") == 0)          return CCCommandEnum::Connected;

    case 'd':
        if (strcmp(cmd, "DEVICE_STATE") == 0)       return CCCommandEnum::DeviceState;
        if (strcmp(cmd, "DESC") == 0)               return CCCommandEnum::Desc;
        if (strcmp(cmd, "DISCONNECT") == 0)         return CCCommandEnum::Disconnect;
        break;
    
    case 'i':
        if (strcmp(cmd, "INT_VRS") == 0)            return CCCommandEnum::IntVersion;
    
    case 'n':
        if (strcmp(cmd, "NAME") == 0)               return CCCommandEnum::Name;
    case 's':
        if (strcmp(cmd, "SUP_ACTIONS") == 0)        return CCCommandEnum::SupportedActions;
    default:
        break;
    }


  LOGI("Command not found: %s",cmd);
  return CCCommandEnum::Unknown;
}


bool CoverCalibratorModule::handlePacket(char* payload, Stream& out) {
    char* saveptr = nullptr;
    char* cmd = strtok_r(payload, ":", &saveptr);

    if (cmd == nullptr) {
        out.print("<CC:ERR:NULLPTR>");
        return false;
    }

    CCCommandEnum command;
    LOGI("Command recived: %s", cmd);
    command = parseUsbCommand(cmd);

    if (command == CCCommandEnum::Unknown) {
        out.print("<CC:ERR:UNKNOW>");
        return false;
    }

    switch (command) {

        case CCCommandEnum::Desc:
            out.print("<CC:OK:");
            out.print(getIdentifier());
            out.print("- TeslaBoard via USB>");
            return true;

        case CCCommandEnum::IntVersion:
            out.print("<CC:2>");
            return true;

        case CCCommandEnum::Name:
            out.print("<CC:");
            out.print(getIdentifier());
            out.print(">");
            return true;

        case CCCommandEnum::Connect:
        case CCCommandEnum::Disconnect:
            out.print("<CC:OK>");
            return true;

        case CCCommandEnum::Connected:
            out.print("<CC:true>");
            return true;

        case CCCommandEnum::Connecting:
            out.print("<CC:false>");
            return true;

        case CCCommandEnum::SupportedActions:
            out.print("<CC:>");
            return true;

        case CCCommandEnum::Action:
        case CCCommandEnum::CmdBlind:
        case CCCommandEnum::CmdBool:
        case CCCommandEnum::CmdString:
            out.print("<CC:ERR:NOT_IMPL_METHOD>");
            return true;

        case CCCommandEnum::DeviceState:
            out.print("<CC:");
            out.print(cover.getStatus());
            out.print(",");
            out.print(cover.getStatus() == 2 ? 1 : 0);
            out.print(",");
            out.print(calibrator.getStatus());
            out.print(",0,"); // calibratorChanging always at 0 pwm is update immidiatly
            out.print(calibrator.getBrightness());
            out.print(",");
            out.print(calibrator.getMaxBrightness());
            out.print(">");
            return true;
    }

    #pragma region Calibrator

    switch (command) {

        case CCCommandEnum::CalibratorState:
            out.print("<CC:");
            out.print(calibrator.getStatus());
            out.print(">");
            return true;

        case CCCommandEnum::CalibratorChanging:
            out.print("<CC:false>");
            return true;

        case CCCommandEnum::CalibratorOff:
            if (!calibrator.isEnable()) {
                out.print("<CC:ERR:NOT_IMPL_METHOD>");
                return false;
            }
            calibrator.setBrightness(0);
            out.print("<CC:OK>");
            return true;

        case CCCommandEnum::CalibratorOn:
        {
            if (!calibrator.isEnable()) {
                out.print("<CC:ERR:NOT_IMPL_METHOD>");
                return false;
            }

            char* chBrightness = strtok_r(nullptr, ":", &saveptr);
            if (chBrightness == nullptr || *chBrightness == '\0') {
                out.print("<CC:ERR:NO_BRI>");
                return false;
            }

            char* endPtr = nullptr;
            long val = strtol(chBrightness, &endPtr, 10);

            if (*endPtr != '\0') {
                out.print("<CC:ERR:BRI_MALFORMED>");
                return false;
            }

            if (val < 0 || val > calibrator.getMaxBrightness()) {
                out.print("<CC:ERR:BRIGHT_OUT_OF_RANGE>");
                return false;
            }

            int brightness = static_cast<int>(val);

            calibrator.setBrightness(brightness);
            out.print("<CC:OK>");
            return true;
        }

        case CCCommandEnum::Brightness:
            if (!calibrator.isEnable()) {
                out.print("<CC:ERR:NOT_IMPL_PROP>");
                return false;
            }
            out.print("<CC:");
            out.print(calibrator.getBrightness());
            out.print(">");
            return true;

        case CCCommandEnum::MaxBrightness:
            if (!calibrator.isEnable()) {
                out.print("<CC:ERR:NOT_IMPL_PROP>");
                return false;
            }
            out.print("<CC:");
            out.print(calibrator.getMaxBrightness());
            out.print(">");
            return true;
    }

    #pragma endregion

    #pragma region Cover

    switch (command) {

        case CCCommandEnum::CoverState:
            out.print("<CC:");
            out.print(cover.getStatus());
            out.print(">");
            return true;

        case CCCommandEnum::CoverMoving:
            out.print("<CC:");
            out.print(cover.getStatus() == 2 ? "true" : "false");
            out.print(">");
            return true;

        case CCCommandEnum::OpenCover:
            if (!cover.isEnable()) {
                out.print("<CC:ERR:NOT_IMPL_METHOD>");
                return false;
            }
            if (cover.canOpen()) {
                cover.open();
                out.print("<CC:OK>");
                return true;
            }
            out.print("<CC:ERR:CAN_T_OPEN>");
            return false;

        case CCCommandEnum::CloseCover:
            if (!cover.isEnable()) {
                out.print("<CC:ERR:NOT_IMPL_METHOD>");
                return false;
            }
            if (cover.canClose()) {
                cover.close();
                out.print("<CC:OK>");
                return true;
            }
            out.print("<CC:ERR:CAN_T_CLOSE>");
            return false;

        case CCCommandEnum::HaltCover:
            if (!cover.isEnable()) {
                out.print("<CC:ERR:NOT_IMPL_METHOD>");
                return false;
            }
            cover.halt();
            out.print("<CC:OK>");
            return true;
    }

    #pragma endregion

    // Se siamo qui, il comando non è stato gestito
    LOGE("Command not handled: %s", cmd);
    out.print("<CC:ERR:UNKNOW_CMD>");
    return false;
}


#pragma endregion


#pragma region Alpaca

bool CoverCalibratorModule::parseStrictUInt32(const char* s) {
    if (s == nullptr || *s == '\0') return false;
    if (s[0] == '-')                return false;
    char* endPtr = nullptr;
    errno = 0;
    unsigned long v = strtoul(s, &endPtr, 10);
    if (endPtr == s)        return false;
    if (*endPtr != '\0')    return false;
    if (errno == ERANGE)    return false;
    if (v > UINT32_MAX)     return false;
    return true;
}

void CoverCalibratorModule::readNeedParameters(AsyncWebServerRequest* request, bool brightness){

  alP.brightness = -1;

  int paramsNr = request->params();
  for (int i = 0; i < paramsNr; i++) {
    const AsyncWebParameter* p = request->getParam(i);
    const char* name = p->name().c_str();
    const char* val  = p->value().c_str();
    
    if (val && strcasecmp(name, "brightness") == 0 ){ 
      if(parseStrictUInt32(val)){
        alP.brightness = p->value().toInt();
        }
      return; 
    }

  }
}

CoverCalibratorModule::CCCommandEnum CoverCalibratorModule::parseGetAlpacaCommand(const char* subPath) {
  switch (*subPath)
  {
    case 'b':
            if (strcmp(subPath, "brightness") == 0)         return CCCommandEnum::Brightness;
    break;
    case 'c':
            if (strcmp(subPath, "calibratorchanging") == 0) return CCCommandEnum::CalibratorChanging;
            if (strcmp(subPath, "calibratorstate") == 0)    return CCCommandEnum::CalibratorState;
            if (strcmp(subPath, "covermoving") == 0)     return CCCommandEnum::CoverMoving;
            if (strcmp(subPath, "coverstate") == 0)      return CCCommandEnum::CoverState;
            if (strcmp(subPath, "connected") == 0)          return CCCommandEnum::Connected;//common
            if (strcmp(subPath, "connecting") == 0)         return CCCommandEnum::Connecting;//common
    break;
    case 'd':
            if (strcmp(subPath, "devicestate") == 0)        return CCCommandEnum::DeviceState;
            if (strcmp(subPath, "description") == 0)        return CCCommandEnum::Desc;//common
            if (strcmp(subPath, "driverversion") == 0)      return CCCommandEnum::DriverVersion;//common
            if (strcmp(subPath, "driverinfo") == 0)         return CCCommandEnum::DriverInfo;//common
    break;
    case 'i':
            if (strcmp(subPath, "interfaceversion") == 0)   return CCCommandEnum::IntVersion; //common
    break;
    case 's':
            if (strcmp(subPath, "supportedactions") == 0)   return CCCommandEnum::SupportedActions;//common
    break;
    case 'm':
        if (strcmp(subPath, "maxbrightness") == 0)         return CCCommandEnum::MaxBrightness;
    break;
    case 'n':
            if (strcmp(subPath, "name") == 0)               return CCCommandEnum::Name;//common
    break;
    
  }
    return CCCommandEnum::Unknown;
}

CoverCalibratorModule::CCCommandEnum CoverCalibratorModule::parsePutAlpacaCommand(const char* subPath) {
  switch(*subPath)
  {
    case 'a':
        if (strcmp(subPath, "action") == 0)                 return CCCommandEnum::Action;//common
    case 'c':
        if (strcmp(subPath, "calibratoroff") == 0)          return CCCommandEnum::CalibratorOff;
        if (strcmp(subPath, "calibratoron") == 0)           return CCCommandEnum::CalibratorOn;
        if (strcmp(subPath, "closecover") == 0)             return CCCommandEnum::CloseCover;
        if (strcmp(subPath, "connect") == 0)                return CCCommandEnum::Connect;//common
        if (strcmp(subPath, "connected") == 0)              return CCCommandEnum::Connected;//common
        if (strcmp(subPath, "commandblind") == 0)           return CCCommandEnum::CmdBlind;//common
        if (strcmp(subPath, "commandbool") == 0)            return CCCommandEnum::CmdBool;//common
        if (strcmp(subPath, "commandstring") == 0)          return CCCommandEnum::CmdString;//common
    case 'd':
        if (strcmp(subPath, "disconnect") == 0)             return CCCommandEnum::Disconnect;//common
    case 'h':
        if (strcmp(subPath, "haltcover") == 0)              return CCCommandEnum::HaltCover;
    case 'o':
        if (strcmp(subPath, "opencover") == 0)              return CCCommandEnum::OpenCover;
  }
 
  return CCCommandEnum::Unknown;
}


void CoverCalibratorModule::handleAlpacaRequest(AsyncWebServerRequest* request){
    auto& alpaca = AlpacaModule::getInstance();

    const char* subPath = request->url().c_str() + (sizeof(ALPACA_CC_PREFIX) - 1);
    alpacaCmd = CCCommandEnum::Unknown;
    
    if(request->method() == HTTP_GET){
        alpacaCmd = parseGetAlpacaCommand(subPath);
    } else if (request->method() == HTTP_PUT){
        alpacaCmd = parsePutAlpacaCommand(subPath);
    }
    
    if(alpacaCmd == CCCommandEnum::Unknown){
        request->send(400, "text/plain", "Unvalid Command");
        return;
    }


    AsyncJsonResponse* response = alpaca.prepareResponse(request);
    JsonObject doc = response->getRoot();

        switch (alpacaCmd)
        {

            case CCCommandEnum::CalibratorOff:
                if(!calibrator.isEnable()){
                    return alpaca.methodNotImplemented(request);
                } else {
                    calibrator.setBrightness(0);
                }
                break;

            case CCCommandEnum::CalibratorOn:
                {
                    if(!calibrator.isEnable()){
                        return alpaca.methodNotImplemented(request);
                    }

                    readNeedParameters(request);
                    int brightness = alP.brightness;
                    if( brightness < 0 || brightness > calibrator.getMaxBrightness()){
                        doc["ErrorNumber"] = 1025;
                        doc["ErrorMessage"] = "Brightness outside limits";
                    } else {
                        calibrator.setBrightness(brightness);
                    }
                }
                break;

            case CCCommandEnum::CloseCover:
                if(!cover.isEnable()){
                    return alpaca.methodNotImplemented(request);
                }
                if(cover.isMoving()){
                    doc["ErrorNumber"] = 1035;
                    doc["ErrorMessage"] = "Cover is moving";
                    response->setLength();
                    request->send(response);
                    return;
                }
                cover.close();
                break;

            case CCCommandEnum::HaltCover:
                if(!cover.isEnable()){
                    return alpaca.methodNotImplemented(request);
                }
                cover.halt();
                break;

            case CCCommandEnum::OpenCover:
                if(!cover.isEnable()){
                    return alpaca.methodNotImplemented(request);
                }
                if(cover.isMoving()){
                    doc["ErrorNumber"] = 1035;
                    doc["ErrorMessage"] = "Cover is moving";
                    response->setLength();
                    request->send(response);
                    return;
                }
                cover.open();
                break;

            case CCCommandEnum::Brightness:
                if(!calibrator.isEnable()){
                    return alpaca.propertyNotImplemented(request);
                }
                doc["Value"] = calibrator.getBrightness();
                break;
            case CCCommandEnum::CalibratorChanging:
                doc["Value"] = false;
                break;

            case CCCommandEnum::CalibratorState:
                doc["Value"] = calibrator.getStatus();
                break;
            case CCCommandEnum::CoverMoving:
                doc["Value"] = cover.isMoving();
                break;
            case CCCommandEnum::CoverState:
                doc["Value"] = cover.getStatus();
                break;

            case CCCommandEnum::MaxBrightness:
                if(calibrator.getStatus() == 0){
                    return alpaca.propertyNotImplemented(request);
                }
                doc["Value"]= calibrator.getMaxBrightness();
                break;
                

            case CCCommandEnum::DeviceState:
                {
                    JsonArray valueArray = doc["Value"].to<JsonArray>();
                    JsonObject calibStateObj = valueArray.add<JsonObject>();
                    calibStateObj["Name"] = "CalibratorState";
                    calibStateObj["Value"] = calibrator.getStatus();
                    
                    JsonObject calibReadyObj = valueArray.add<JsonObject>();
                    calibReadyObj["Name"] = "CalibratorReady";
                    if(calibrator.getStatus() == 0){
                        calibReadyObj["Value"] = false;
                    } else {
                        calibReadyObj["Value"] = true;
                    }
                    
                    if(calibrator.getStatus() != 0){
                        JsonObject brightnessObj = valueArray.add<JsonObject>();
                        brightnessObj["Name"] = "Brightness";
                        brightnessObj["Value"] = calibrator.getBrightness();
                    }

                    JsonObject coverStateObj = valueArray.add<JsonObject>();
                    coverStateObj["Name"] = "CoverState";
                    coverStateObj["Value"] = cover.getStatus();

                    if(cover.getStatus() != 0){
                        JsonObject coverStateObj = valueArray.add<JsonObject>();
                        coverStateObj["Name"] = "CoverMoving";
                        coverStateObj["Value"] = cover.isMoving();
                    }
                }
                break;

            //commons
            case CCCommandEnum::Connected:
                doc["Value"] = isEnable();
                break;
            case CCCommandEnum::Connecting:
                doc["Value"] = false;
                break;
            case CCCommandEnum::Desc:
                doc["Value"] = "Cover Calibrator handled by Stefano TeslaBoard";
                break;
            case CCCommandEnum::DriverVersion:
                doc["Value"] = "4.0.1";
                break;
            case CCCommandEnum::DriverInfo:
                doc["Value"] = "Cover Calibrator driver with reduced RAM usage";
                break;
            case CCCommandEnum::IntVersion:
                doc["Value"] = 2;
                break;
            case CCCommandEnum::Name:
                doc["Value"] = getIdentifier() + " - TeslaBoard";
                break;
            case CCCommandEnum::SupportedActions:
                doc["Value"].to<JsonArray>();
                break;
            case CCCommandEnum::Action :
            case CCCommandEnum::CmdBlind :
            case CCCommandEnum::CmdBool :
            case CCCommandEnum::CmdString :
                    return alpaca.methodNotImplemented(request);
                
            case CCCommandEnum::Connect:
            case CCCommandEnum::Disconnect:
                break;
            default:
                request->send(500, "application/json", "{\"ErrorMessage\":\"Missing command statement\"}");
                return;
        }
    response->setLength();
    request->send(response);
}
#pragma endregion
