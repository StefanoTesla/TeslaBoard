#include "DomeModule.h"
#undef LOG_TAG
#undef LOG_TAG
#define LOG_TAG "Dome"
#ifdef DOME_LOG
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
#define ALPACA_DOME_PREFIX "/api/v1/dome/0/"

#pragma region Configuration
/* here we write additional data if nvs was empty*/
void DomeModule::initSecondaryData() {
    NvsManager::getInstance().putString("shutter", "{}");
}

/* here we load secondary data during the begin */
void DomeModule::loadSecondaryData() {

    String cfg = NvsManager::getInstance().getString("shutter","{}");
    LOGD("raw shutter json is: %s",cfg.c_str());
    DeserializationError error = deserializeJson(tmpCfg, cfg);
    
    LOGD("shutter deserialization ret val: %d 0=no error",error);

    if(!error){
        shutter.begin(tmpCfg);
    }

    if(shutter.isEnable()){
      moduleEnable = true;
    }
    tmpCfg.clear();
}


/* here we update the nvs when new schema is given */
bool DomeModule::applySchemaUpgradeStep(uint16_t currentVersion) {
    LOGI("Applying schema upgrade step from version %u", currentVersion);

    if (!NvsManager::getInstance().openNVS(false, DOME_SCHEMA_NAME)) {
        LOGE("Unable to open board namespace for schema upgrade");
        return false;
    }

    switch (currentVersion) {
        case 0:
            NvsManager::getInstance().putString("identifier", "Dome");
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
void DomeModule::appendSecondaryConfig(JsonObject dest) {
    JsonObject shutterObj = dest["shutter"].to<JsonObject>();
    shutter.getConfiguration(shutterObj);
}


/* here the validation of secondary data when store configuration is called*/
bool DomeModule::validateSecondaryConfig(const JsonObject &toBeValidated, JsonObject response) {
    JsonArray err = response["errors"].as<JsonArray>();
    if(!toBeValidated["shutter"].is<JsonObject>()){
        LOGE("Shutter Configuration is missing or is not a json object");
        err.add("Shutter Configuration is missing");
        return false;
    }
    
    shutter.validateConfiguration(toBeValidated["shutter"],response);

    rebootNeeded = response["reboot"].as<bool>();
    
    return err.size() == 0;
}

/* here we store secondary data during the save config */
void DomeModule::storeSecondaryConfig(const JsonObject &toBeStored) {
    shutter.storeConfiguration(toBeStored["shutter"],DOME_SCHEMA_NAME);
}

/* before begin ends setup alpaca routes*/
void DomeModule::onAfterFullLoad(){
    auto& alpaca = AlpacaModule::getInstance();

    alpaca.getServer().on(AsyncURIMatcher::prefix("ALPACA_DOME_PREFIX"), HTTP_GET | HTTP_PUT, [this](AsyncWebServerRequest* request) 
        { this->handleAlpacaRequest(request); }).addMiddleware(&getParams);
}

#pragma endregion


bool DomeModule::isEnable(){
    return moduleEnable;
}


void DomeModule::loop(){
    
    if(isEnable()){
        shutter.loop();
    }
}

/* SERIAL MANAGER */
#pragma region Serial


DomeModule::DomeCommandEnum DomeModule::parseUsbCommand(const char* cmd) {
  if (strcmp(cmd, "DEVICE_STATE") == 0)   return DomeCommandEnum::DeviceState;
  if (strcmp(cmd, "OPEN_SH") == 0)        return DomeCommandEnum::OpenShutter;
  if (strcmp(cmd, "CLOSE_SH") == 0)       return DomeCommandEnum::CloseShutter;
  if (strcmp(cmd, "CAN_SET_SH") == 0)     return DomeCommandEnum::CanSetShutter;
  if (strcmp(cmd, "SH_STATUS") == 0)      return DomeCommandEnum::ShutterStatus;
  if (strcmp(cmd, "ABORT") == 0)          return DomeCommandEnum::AbortSlew;
  if (strcmp(cmd, "NAME") == 0)           return DomeCommandEnum::Name;
  if (strcmp(cmd, "DESC") == 0)           return DomeCommandEnum::Desc;
  if (strcmp(cmd, "INT_VRS") == 0)        return DomeCommandEnum::IntVersion;
  if (strcmp(cmd, "SUP_ACTIONS") == 0)    return DomeCommandEnum::SupportedActions;
  if (strcmp(cmd, "ACTION") == 0)         return DomeCommandEnum::Action;
  if (strcmp(cmd, "CMD_BLIND") == 0)      return DomeCommandEnum::CmdBlind;
  if (strcmp(cmd, "CMD_BOOL") == 0)       return DomeCommandEnum::CmdBool;
  if (strcmp(cmd, "CMD_STRING") == 0)     return DomeCommandEnum::CmdString;
  if (strcmp(cmd, "CONNECT") == 0)        return DomeCommandEnum::Connect;
  if (strcmp(cmd, "CONNECTING") == 0)     return DomeCommandEnum::Connecting;
  if (strcmp(cmd, "CONNECTED") == 0)      return DomeCommandEnum::Connected;
  if (strcmp(cmd, "DISCONNECT") == 0)     return DomeCommandEnum::Disconnect;
  if (strcmp(cmd, "SLAVED") == 0)         return DomeCommandEnum::Slaved;
  if (strcmp(cmd, "SLEWING") == 0)        return DomeCommandEnum::Slewing;
  if (strcmp(cmd, "ALTITUDE") == 0)       return DomeCommandEnum::Altitude;
  if (strcmp(cmd, "AZIMUTH") == 0)        return DomeCommandEnum::Azimuth;
  if (strcmp(cmd, "AT_HOME") == 0)        return DomeCommandEnum::AtHome;
  if (strcmp(cmd, "AT_PARK") == 0)        return DomeCommandEnum::AtPark;
  if (strcmp(cmd, "SLEW_ALTI") == 0)      return DomeCommandEnum::SlewToAltitude;
  if (strcmp(cmd, "SLEW_AZI") == 0)       return DomeCommandEnum::SlewToAzimuth;
  if (strcmp(cmd, "SYNC_AZI") == 0)       return DomeCommandEnum::SyncToAzimuth;
  if (strcmp(cmd, "CAN_HOME") == 0)       return DomeCommandEnum::CanFindHome;
  if (strcmp(cmd, "CAN_SET_AZI") == 0)    return DomeCommandEnum::CanSetAzi;
  if (strcmp(cmd, "CAN_SET_ALTI") == 0)    return DomeCommandEnum::CanSetAltitude;
  if (strcmp(cmd, "CAN_SET_PARK") == 0)   return DomeCommandEnum::CanSetPark;
  if (strcmp(cmd, "CAN_SLAVE") == 0)      return DomeCommandEnum::CanSlave;
  if (strcmp(cmd, "CAN_SYNC_AZI") == 0)   return DomeCommandEnum::CanSyncAzimuth;
  if (strcmp(cmd, "FIND_HOME") == 0)      return DomeCommandEnum::FindHome;
  if (strcmp(cmd, "PARK") == 0)           return DomeCommandEnum::Park;
  if (strcmp(cmd, "SET_PARK") == 0)       return DomeCommandEnum::SetPark;

  return DomeCommandEnum::Unknown;
}

#pragma region Serial

bool DomeModule::handlePacket(char* payload, Stream& out) {
    char* saveptr = nullptr;
    char* cmd = strtok_r(payload, ":", &saveptr);

    if (cmd == nullptr) {
      out.print("<DO:ERR:NULLPTR>");
      return false;
    }

    /*
    If module is not enable refuse all commands
    */

    if(!isEnable()){
      out.print("<DO:ERR:NOT_ENABLE>");
      return false;
    }

    DomeCommandEnum command;
    LOGI("Command recived: %d",cmd);
    command = parseUsbCommand(cmd);
    /*
    If command is not listed return the error
    */
    if (command == DomeCommandEnum::Unknown) {
      out.print("<DO:ERR:UNKNOW>");
      return false;
    }
    
    shutter.updateLastCommunication();
    switch (command){

      case DomeCommandEnum::Name:
        out.print("<DO:");
        out.print(getIdentifier());
        out.print(">");
        return true;

      case DomeCommandEnum::Desc:
        out.print("<DO:OK:");
        out.print("Dome - TeslaBoard 4.0 via USB");
        out.print(">");
        return true;

      case DomeCommandEnum::IntVersion:
        out.print("<DO:");
        out.print("3");
        out.print(">");
        return true;

      case DomeCommandEnum::Connect:
      case DomeCommandEnum::Disconnect:
        out.print("<DO:OK>");
        return true;

      case DomeCommandEnum::Connecting:
        out.print("<DO:false>");
        return true;
      case DomeCommandEnum::Connected:
        out.print("<DO:true>");
        return true;

      case DomeCommandEnum::SupportedActions:
        out.print("<DO:>");
        return true;

      case DomeCommandEnum::Altitude:
      case DomeCommandEnum::AtHome:
      case DomeCommandEnum::AtPark:
      case DomeCommandEnum::Azimuth:
      case DomeCommandEnum::Slaved:
          out.print("<DO:ERR:NOT_IMPL_PROP>");
          return true;
      /* Not Implemented metods/property*/
      case DomeCommandEnum::Action:
      case DomeCommandEnum::CmdBlind:
      case DomeCommandEnum::CmdBool:
      case DomeCommandEnum::CmdString:
      case DomeCommandEnum::FindHome:
      case DomeCommandEnum::SetPark:
      case DomeCommandEnum::Park:
      case DomeCommandEnum::SlewToAltitude:
      case DomeCommandEnum::SlewToAzimuth:
      case DomeCommandEnum::SyncToAzimuth:
        out.print("<DO:ERR:NOT_IMPL_METHOD>");
        return true;

      /* thing this board can't do*/
      case DomeCommandEnum::CanFindHome:
      case DomeCommandEnum::CanSetAzi:
      case DomeCommandEnum::CanSetPark:
      case DomeCommandEnum::CanSlave:
      case DomeCommandEnum::CanSyncAzimuth:
      case DomeCommandEnum::CanSetAltitude:
        out.print("<DO:false>");
        return true;
      /* thing this board can do*/ 
      case DomeCommandEnum::CanSetShutter:
        if(shutter.isEnable()){
          out.print("<DO:true>");
        } else {
          out.print("<DO:false>");
        }
        return true;

      case DomeCommandEnum::DeviceState:
          out.print("<DO:");
          out.print(static_cast<int>(shutter.getStatus()));
          out.print(",");
          out.print(shutter.getActualCommand() != 0 ? "1" : "0");
          out.print(">");
          return true;

      case DomeCommandEnum::ShutterStatus:
        out.print("<DO:");
        out.print(shutter.getStatus());
        out.print(">");
        return true;

      case DomeCommandEnum::AbortSlew:
        shutter.halt();
        out.print("<DO:OK>");
        return true;

      case DomeCommandEnum::OpenShutter:
        if(shutter.canOpen()){
          shutter.open();
          out.print("<DO:OK>");
          return true;
        }

        if(shutter.getActualCommand() != 0 ){
          out.print("<DO:ERR:ALREADY_MOVING>");
        } else {
          out.print("<DO:ERR:ALREADY_OPEN>");
        }
        return false;
        
      case DomeCommandEnum::CloseShutter:
        if(shutter.canClose()){
          shutter.close();
          out.print("<DO:OK>");
          return true;
        }

        if(shutter.getActualCommand() != 0 ){
          out.print("<DO:ERR:ALREADY_MOVING>");
        } else {
          out.print("<DO:ERR:ALREADY_CLOSED>");
        }
        return false;

      case DomeCommandEnum::Slewing:
        if(shutter.getActualCommand() != 0){
          out.print("<DO:true>");
          return true;
        }
        out.print("<DO:false>");
        return true;

    }


    /* If i'm here I don't know why :( */
    out.print("<DO:ERR:UNKNOW_CMD>");
    return false;
  }

  #pragma endregion



#pragma region Alpaca


DomeModule::DomeCommandEnum DomeModule::parseGetAlpacaCommand(const char* subPath) {
  switch (*subPath)
  {
  case 'a':
            if (strcmp(subPath, "altitude") == 0)           return DomeCommandEnum::Altitude;
            if (strcmp(subPath, "athome") == 0)             return DomeCommandEnum::AtHome;
            if (strcmp(subPath, "atpark") == 0)             return DomeCommandEnum::AtPark;
            if (strcmp(subPath, "azimuth") == 0)            return DomeCommandEnum::Azimuth;
    break;
  case 'c':
            if (strcmp(subPath, "canfindhome") == 0)        return DomeCommandEnum::CanFindHome;
            if (strcmp(subPath, "canpark") == 0)            return DomeCommandEnum::CanPark;
            if (strcmp(subPath, "cansetaltitude") == 0)     return DomeCommandEnum::CanSetAltitude;
            if (strcmp(subPath, "cansetazimuth") == 0)      return DomeCommandEnum::CanSetAzi;
            if (strcmp(subPath, "cansetpark") == 0)         return DomeCommandEnum::CanSetPark;
            if (strcmp(subPath, "cansetshutter") == 0)      return DomeCommandEnum::CanSetShutter;
            if (strcmp(subPath, "canslave") == 0)           return DomeCommandEnum::CanSlave;
            if (strcmp(subPath, "cansyncazimuth") == 0)     return DomeCommandEnum::CanSyncAzimuth;
            if (strcmp(subPath, "connected") == 0)          return DomeCommandEnum::Connected;//common
            if (strcmp(subPath, "connecting") == 0)         return DomeCommandEnum::Connecting;//common
    break;
  case 'd':
            if (strcmp(subPath, "devicestate") == 0)        return DomeCommandEnum::DeviceState;
            if (strcmp(subPath, "description") == 0)        return DomeCommandEnum::Desc;//common
            if (strcmp(subPath, "driverversion") == 0)      return DomeCommandEnum::DriverVersion;//common
            if (strcmp(subPath, "driverinfo") == 0)         return DomeCommandEnum::DriverInfo;//common
    break;
  case 'i':
            if (strcmp(subPath, "interfaceversion") == 0)   return DomeCommandEnum::IntVersion; //common
    break;
  case 's':
            if (strcmp(subPath, "shutterstatus") == 0)      return DomeCommandEnum::ShutterStatus;
            if (strcmp(subPath, "slaved") == 0)             return DomeCommandEnum::Slaved;
            if (strcmp(subPath, "slewing") == 0)            return DomeCommandEnum::Slewing;
            if (strcmp(subPath, "supportedactions") == 0)   return DomeCommandEnum::SupportedActions;//common
    break;
  case 'n':
            if (strcmp(subPath, "name") == 0)               return DomeCommandEnum::Name;//common
    break;
    
  }
    return DomeCommandEnum::Unknown;
}

DomeModule::DomeCommandEnum DomeModule::parsePutAlpacaCommand(const char* subPath) {
  switch(*subPath)
  {
    case 'a':
        if (strcmp(subPath, "abortslew") == 0)              return DomeCommandEnum::AbortSlew;
        if (strcmp(subPath, "action") == 0)                 return DomeCommandEnum::Action;//common
    case 'c':
        if (strcmp(subPath, "closeshutter") == 0)           return DomeCommandEnum::CloseShutter;
        if (strcmp(subPath, "connect") == 0)                return DomeCommandEnum::Connect;//common
        if (strcmp(subPath, "connected") == 0)              return DomeCommandEnum::Connected;//common
        if (strcmp(subPath, "commandblind") == 0)           return DomeCommandEnum::CmdBlind;//common
        if (strcmp(subPath, "commandbool") == 0)            return DomeCommandEnum::CmdBool;//common
        if (strcmp(subPath, "commandstring") == 0)          return DomeCommandEnum::CmdString;//common
    case 'd':
        if (strcmp(subPath, "disconnect") == 0)             return DomeCommandEnum::Disconnect;//common
    case 'f':
        if (strcmp(subPath, "findhome") == 0)               return DomeCommandEnum::FindHome;
    case 'o':
        if (strcmp(subPath, "openshutter") == 0)            return DomeCommandEnum::OpenShutter;
    case 'p':
        if (strcmp(subPath, "park") == 0)                   return DomeCommandEnum::Park;
    case 's':
        if (strcmp(subPath, "slaved") == 0)                 return DomeCommandEnum::Slaved;
        if (strcmp(subPath, "setpark") == 0)                return DomeCommandEnum::SetPark;
        if (strcmp(subPath, "slewtoaltitude") == 0)         return DomeCommandEnum::SlewToAzimuth;
        if (strcmp(subPath, "slewtoazimuth") == 0)          return DomeCommandEnum::SlewToAltitude;
        if (strcmp(subPath, "synctoazimuth") == 0)          return DomeCommandEnum::SyncToAzimuth;
        //commons
  }
 
  return DomeCommandEnum::Unknown;
}
void DomeModule::handleAlpacaRequest(AsyncWebServerRequest* request){
    auto& alpaca = AlpacaModule::getInstance();
    const char* subPath = request->url().c_str() + (sizeof(ALPACA_DOME_PREFIX) - 1);
    alpacaCmd = DomeCommandEnum::Unknown;
    
    if(request->method() == HTTP_GET){
        alpacaCmd = parseGetAlpacaCommand(subPath);
    } else if (request->method() == HTTP_PUT){
        alpacaCmd = parsePutAlpacaCommand(subPath);
    }
    
    if(alpacaCmd == DomeCommandEnum::Unknown){
        request->send(400, "text/plain", "Unvalid Command");
        return;
    }

    shutter.updateLastCommunication();

    AsyncJsonResponse* response = alpaca.prepareResponse(request);
    JsonObject doc = response->getRoot();
    switch (alpacaCmd)
        {

        case DomeCommandEnum::AbortSlew:
            if(shutter.isMoving())  shutter.halt();
            break;

        case DomeCommandEnum::CloseShutter:
          if(shutter.isEnable()){
            shutter.close();
          } else {
            return alpaca.methodNotImplemented(request);
          }
          break;

        case DomeCommandEnum::FindHome:
          return alpaca.methodNotImplemented(request);

        case DomeCommandEnum::OpenShutter:
          if(shutter.isEnable()){
            shutter.open();
          } else {
            return alpaca.methodNotImplemented(request);
          }
          break;

        case DomeCommandEnum::Park:
        case DomeCommandEnum::SetPark:
        case DomeCommandEnum::SlewToAltitude:
        case DomeCommandEnum::SlewToAzimuth:
        case DomeCommandEnum::SyncToAzimuth:
            return alpaca.methodNotImplemented(request);

        case DomeCommandEnum::Altitude:
        case DomeCommandEnum::AtHome:
        case DomeCommandEnum::AtPark:
        case DomeCommandEnum::Azimuth:
        case DomeCommandEnum::Slaved:
            return alpaca.propertyNotImplemented(request);

        case DomeCommandEnum::CanFindHome:
        case DomeCommandEnum::CanPark:
        case DomeCommandEnum::CanSetAltitude:
        case DomeCommandEnum::CanSetAzi:
        case DomeCommandEnum::CanSetPark:
        case DomeCommandEnum::CanSlave:
        case DomeCommandEnum::CanSyncAzimuth:
            return alpaca.cant(request);

        case DomeCommandEnum::CanSetShutter:
            doc["Value"] = shutter.isEnable();
            break;

        case DomeCommandEnum::DeviceState:
            {
            JsonArray valueArray = doc["Value"].to<JsonArray>();
            JsonObject shutterObj = valueArray.add<JsonObject>();
            shutterObj["Name"] = "ShutterStatus";
            shutterObj["Value"] = shutter.getStatus();
            JsonObject slewingObj = valueArray.add<JsonObject>();
            slewingObj["Name"] = "Slewing";
            slewingObj["Value"] = shutter.isMoving();
            }
            break;

        case DomeCommandEnum::Slewing:
            doc["Value"] = shutter.isMoving();
            break;

        //commons
        case DomeCommandEnum::Connected:
            doc["Value"] = isEnable();
            break;
        case DomeCommandEnum::Connecting:
            doc["Value"] = false;
            break;
        case DomeCommandEnum::Desc:
            doc["Value"] = "Dome handled by Stefano TeslaBoard";
            break;
        case DomeCommandEnum::DriverVersion:
            doc["Value"] = "4.0.1";
            break;
        case DomeCommandEnum::DriverInfo:
            doc["Value"] = "Dome driver with reduced RAM usage";
            break;
        case DomeCommandEnum::IntVersion:
            doc["Value"] = 3;
            break;
        case DomeCommandEnum::Name:
            doc["Value"] = getIdentifier() + " - TeslaBoard";
            break;
        case DomeCommandEnum::SupportedActions:
            doc["Value"].to<JsonArray>();
            break;
        case DomeCommandEnum::Action :
        case DomeCommandEnum::CmdBlind :
        case DomeCommandEnum::CmdBool :
        case DomeCommandEnum::CmdString :
                return alpaca.methodNotImplemented(request);
            
        case DomeCommandEnum::Connect:
        case DomeCommandEnum::Disconnect:
            break;
        default:
            request->send(500, "application/json", "{\"ErrorMessage\":\"Missing command statement\"}");
            return;
        }
    response->setLength();
    request->send(response);
}

#pragma endregion


#pragma endregion