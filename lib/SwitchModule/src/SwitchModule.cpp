#include "SwitchModule.h"
#include "esp_system.h"
#undef LOG_TAG
#define LOG_TAG "Switch"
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

#define ALPACA_SW_PREFIX "/api/v1/switch/0/"
char SwitchModule::_deviceStateBuffer[512];

#pragma region Configuration

/* here we write additional data if nvs was empty*/
void SwitchModule::initSecondaryData() {
  NvsManager::getInstance().putInt("cfg_sw", 0);
  for (size_t i = 0; i < SWITCH_MAX_SWITCHES; i++) {
    char key[10];
    sprintf(key, "sw%d", i);
    NvsManager::getInstance().removeKey(key);
  }
  NvsManager::getInstance().putInt("schema", 1);
}

/* here we load secondary data during the begin */
void SwitchModule::loadSecondaryData() {

  configuredSwitches = NvsManager::getInstance().getInt("cfg_sw", 0);

    if (configuredSwitches == 0) {
      LOGI("Any switches configured yet, disabling the module...");
      moduleEnable = false;
      return;
  }

  int id = -1;
  
  for (size_t i = 0; i < configuredSwitches; i++) {
    id++;
    tmpCfg.clear();
    // prepare the page key "swX"
    char key[10];
    sprintf(key, "sw%d", i);
    // get the string stored
    String swString;
    swString = NvsManager::getInstance().getString(key, "{\"type\":0}");
    DeserializationError err;
    err = deserializeJson(tmpCfg, swString);

    if (err != DeserializationError::Ok) {
      LOGE("Error during switch id: %d deserializzation");
      continue;
    }

    JsonObjectConst tmp = tmpCfg.as<JsonObjectConst>();

    Type type;
    type = static_cast<Type>(tmp["type"].as<int>());

    if (type == Type::NotPresent) {
      continue;
    } else if (type == Type::Input) {
      Switches[i] = new DigitalInput;
      Switches[i]->jsonSetup(tmp);
    } else if (type == Type::Output) {
      Switches[i] = new DigitalOutput;
      Switches[i]->jsonSetup(tmp);
    } else if (type == Type::PWM) {
      Switches[i] = new PWMOutput(chMgr);
      if (!Switches[i]->jsonSetup(tmp)) {
        LOGE("unable to setup PWM Output");
        Switches[i] = nullptr;
      };
    } else if (type == Type::Servo) {
      Switches[i] = new ServoOutput(chMgr);
      if (!Switches[i]->jsonSetup(tmp)) {
        LOGE("unable to setup Servo Output");
        Switches[i] = nullptr;
      };
    } else if (type == Type::Virtual) {
      Switches[i] = new VirtualInput;
      if (!Switches[i]->jsonSetup(tmp)) {
        LOGE("unable to setup Virtual Input");
        Switches[i] = nullptr;
      };
    } else {
      LOGE("Wrong Type stored on NVS");
    }
  }

  configuredSwitches = id + 1;

  LOGV("Switch begin finished");
  LOGV("%d confugred switches", configuredSwitches);
}

/* here we update the nvs when new schema is given */
bool SwitchModule::applySchemaUpgradeStep(uint16_t currentVersion) {
    LOGI("Applying schema upgrade step from version %u", currentVersion);

    if (!NvsManager::getInstance().openNVS(false, SWITCH_SCHEMA_NAME)) {
        LOGE("Unable to open board namespace for schema upgrade");
        return false;
    }

    switch (currentVersion) {
        case 0:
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
void SwitchModule::appendSecondaryConfig(JsonObject dest) {
  JsonArray switchesArray = dest["Switches"].to<JsonArray>();
    for (size_t i = 0; i < configuredSwitches; i++) {
    if (Switches[i] == nullptr || Switches[i]->getType() > Type::Virtual) {
      continue;
    }

    JsonObject swi = switchesArray.add<JsonObject>();
    Switches[i]->getConfiguration(swi);
  }
}

/* here the validation of secondary data when store configuration is called*/
bool SwitchModule::validateSecondaryConfig( const JsonObject& toBeValidated, JsonObject response) {
    JsonArray err = response["errors"].as<JsonArray>();

    if (!toBeValidated["Switches"].is<JsonArray>()) {
        LOGE("Switches is not an array");
        err.add("Switches is not an array");
        return false;
    }

    JsonArray switches = toBeValidated["Switches"].as<JsonArray>();

    /* Guardia sul limite: senza questo check un payload con piu' di
       SWITCH_MAX_SWITCHES voci valide verrebbe salvato e al reboot
       l'init scriverebbe oltre Switches[] (corruzione di memoria). */
    if (switches.size() > SWITCH_MAX_SWITCHES) {
        LOGE("Too many switches: %u (max %d)", (unsigned)switches.size(), SWITCH_MAX_SWITCHES);
        JsonObject e = err.add<JsonObject>();
        e["error"] = "Too many switches";
        e["max"] = SWITCH_MAX_SWITCHES;
        return false;
    }

    JsonArray incomingSwitches = tmpCfg["Switches"].to<JsonArray>();

    /* id  = indice "denso" tra gli switch configurati (usato per NVS e
             checkIfRebootNeeded)
       idx = indice nell'array ricevuto, quello che la UI usa per mostrare
             l'errore: con un type NotPresent i due valori divergono. */
    int id = -1;
    int idx = -1;

    for (JsonObject singleSW : switches) {
        ++idx;

        if (!singleSW["type"].is<unsigned int>()) {
            LOGE("Type is missing or invalid");
            err.add("Switch type is missing or invalid");
            return false;
        }

        unsigned int typeValue = singleSW["type"].as<unsigned int>();
        
        if (typeValue > Type::Virtual) {
            LOGE("Type value is out of range");
            JsonObject e = err.add<JsonObject>();
            e["error"] = "Type out of range";
            return false;
        }

        Type type = static_cast<Type>(typeValue);

        if (type == Type::NotPresent) {
            LOGV("Type is NotPresent, skipping");
            continue;
        }

        ++id;

        int retVal = validateSwitchType(type, singleSW);

        if (retVal != 1) {
            LOGE( "Validation failed for switch id: %d", id);
            JsonObject e = err.add<JsonObject>();
            e["id"] = idx;
            e["error"] = retVal;
            return false;
        }

        const char* incomingUid = singleSW["uniqueId"].as<const char*>();

        if (incomingUid == nullptr ||
            incomingUid[0] == '\0') {
            char generatedUid[UID_LENGTH + 1];

            do {generateSwitchUid(generatedUid);} while 
            (
                uidAlreadyUsed(
                    incomingSwitches,
                    generatedUid
                )
            );

            singleSW["uniqueId"] = generatedUid;
        } else {
            if (!validSwitchUid(incomingUid)) {
                JsonObject e = err.add<JsonObject>();
                e["id"] = idx;
                e["error"] = "Invalid uniqueId";
                e["uniqueId"] = incomingUid;

                return false;
            }

            if (uidAlreadyUsed(incomingSwitches,incomingUid)) {
                JsonObject e = err.add<JsonObject>();
                e["id"] = idx;
                e["error"] = "Duplicate uniqueId";
                e["uniqueId"] = incomingUid;

                return false;
            }

            if (findSwitchByUid(incomingUid) < 0) {
                JsonObject e = err.add<JsonObject>();
                e["id"] = idx;
                e["error"] = "Unknown uniqueId";
                e["uniqueId"] = incomingUid;

                return false;
            }
        }
        incomingSwitches.add(singleSW);
        checkIfRebootNeeded(id, type, singleSW, response);
    }

    if (incomingSwitches.size() != configuredSwitches) {
        response["reboot"] = true;
    }

    rebootNeeded = response["reboot"].as<bool>();
    LOGI("All switches validated successfully");

    return err.size() == 0;
}

void SwitchModule::storeSecondaryConfig(const JsonObject& toBeStored) {
    int id = -1;

    JsonDocument sanDoc;
    JsonObject sanitizedObject = sanDoc.to<JsonObject>();

    JsonArray configured = toBeStored["Switches"].as<JsonArray>();

    for (JsonObject inSwitch : configured) {
        sanitizedObject.clear();

        if (!inSwitch["type"].is<int>()) {
            LOGE("Missing type while storing configuration");
            continue;
        }

        Type type = static_cast<Type>(inSwitch["type"].as<unsigned int>());

        if (type == NotPresent) {
            LOGE("NotPresent type while storing configuration");
            continue;
        }

        ++id;

        switch (type) {
        case Input:
            DigitalInput::copyJsonCfg(inSwitch, sanitizedObject);
            break;
        case Output:
            DigitalOutput::copyJsonCfg(inSwitch,sanitizedObject);
            break;
        case PWM:
            PWMOutput::copyJsonCfg(inSwitch, sanitizedObject);
            break;
        case Servo:
            ServoOutput::copyJsonCfg(inSwitch, sanitizedObject);
            break;
        case Virtual:
            VirtualInput::copyJsonCfg(inSwitch, sanitizedObject);
            break;

        default:
            LOGE("Undefined type during sanitization");
            continue;
        }

        const char* uid = sanitizedObject["uniqueId"].as<const char*>();

        int oldId = findSwitchByUid(uid);

        if (oldId >= 0 && Switches[oldId]->getType() == sanitizedObject["type"].as<int>() &&
            Switches[oldId]->getPinNumber() == sanitizedObject["pin"].as<int>()) {

            Switches[oldId]->setName(sanitizedObject["name"].as<const char*>());
            Switches[oldId]->setDescription(sanitizedObject["desc"].as<const char*>());

            switch (type) {
            case Input:
                Switches[oldId]->setDelays(sanitizedObject["dOn"].as<unsigned int>(),sanitizedObject["dOff"].as<unsigned int>());

                Switches[oldId]->setInvert(sanitizedObject["invert"].as<bool>());
                break;

            case Output:
                Switches[oldId]->setInvert(sanitizedObject["invert"].as<bool>()
                );
                break;

            case PWM:
                break;

            case Servo:
                Switches[oldId]->setMoveTime(sanitizedObject["moveTime"].as<unsigned int>());
                break;

            case Virtual:
                Switches[oldId]->setDefault(sanitizedObject["defaultValue"].as<int>());
                Switches[oldId]->setExpiration(sanitizedObject["expiration"].as<int>());
                break;

            default:
                break;
            }
        }

        char key[10];
        sprintf(key, "sw%d", id);

        String swString;

        serializeJson(sanitizedObject, swString);
        LOGI("Switch json: %s", swString.c_str());
        NvsManager::getInstance().putString(key,swString);
    }

    NvsManager::getInstance().putInt("cfg_sw", id + 1);
}

/* helpers */
int SwitchModule::validateSwitchType(Type type, const JsonObject &singleSW) {
  switch (type) {
  case NotPresent:
    return 1;
  case Input:
    return DigitalInput::validateJsonCfg(singleSW);
  case Output:
    return DigitalOutput::validateJsonCfg(singleSW);
  case PWM:
    return PWMOutput::validateJsonCfg(singleSW);
  case Servo:
    return ServoOutput::validateJsonCfg(singleSW);
  case Virtual:
    return VirtualInput::validateJsonCfg(singleSW);
  default:
    LOGV("Undefined type");
    return 0;
  }
}

void SwitchModule::checkIfRebootNeeded(int newId, Type type, const JsonObject& singleSW, JsonObject response) {
    const char* uid = singleSW["uniqueId"].as<const char*>();

    if (uid == nullptr || uid[0] == '\0') {
        LOGV("Switch %d: missing uniqueId, reboot needed", newId);
        response["reboot"] = true;
        return;
    }

    int oldId = findSwitchByUid(uid);

    if (oldId < 0) {
        LOGV("Switch %d: new switch, reboot needed", newId);
        response["reboot"] = true;
        return;
    }

    if (Switches[oldId]->getType() !=
            static_cast<int>(type)) {
        LOGV("Switch %d: type changed, reboot needed", newId);
        response["reboot"] = true;

        return;
    }


    if (type != Type::Virtual){
      if(Switches[oldId]->getPinNumber() != singleSW["pin"].as<int>()) {
          LOGV("Switch %d: pin changed, reboot needed", newId);
          response["reboot"] = true;
          return;
        }
    }

    if (oldId != newId) {
        LOGV("Switch moved from %d to %d, reboot needed", oldId, newId);
        response["reboot"] = true;
        return;
    }

    LOGV("Switch %d: soft changes only", newId);
}



/* before begin ends setup alpaca routes*/
void SwitchModule::onAfterFullLoad(){
    auto& alpaca = AlpacaModule::getInstance();

    alpaca.getServer().on(AsyncURIMatcher::prefix(ALPACA_SW_PREFIX), HTTP_GET | HTTP_PUT, [this](AsyncWebServerRequest* request) 
        { this->handleAlpacaRequest(request); }).addMiddleware(&getParams);
}


#pragma endregion

void SwitchModule::loop() {

  for (size_t i = 0; i < configuredSwitches; i++) {
    if (Switches[i] == nullptr) {
      continue;
    }

    if (
        Switches[i]->getType() == Type::Input
        || Switches[i]->getType() == Type::Servo 
        || Switches[i]->getType() == Type::Virtual
       ) {
      Switches[i]->loop();
    }
  }
}

void SwitchModule::reportSwitchState(int id, JsonObject status) {

  if (Switches[id] == nullptr) {
    return;
  }
  status["type"] = Switches[id]->getType();
  status["name"] = Switches[id]->getName();
  status["desc"] = Switches[id]->getDescription();
  status["min"] = Switches[id]->getMin();
  status["max"] = Switches[id]->getMax();
  status["uId"] = Switches[id]->getUniqueId();
  if (Switches[id]->getType() <= 2) {
    status["status"] = (bool)Switches[id]->status();
  } else {
    status["status"] = Switches[id]->status();
  }
}

/*
Check if provided id is valid
1 = OK
-1 = ID outside limits
-2 = unconfigured Switch
*/
int SwitchModule::isValidID(int id){

  if(id<0 || id>= configuredSwitches){
    return -1;
  }

  if(Switches[id] == nullptr){
    return -2;
  }

  return 1;
}


/*
Check if provided id is writable
1 = OK
-1 = ID outside limits
-2 = unconfigured Switch
-3 = unwritable switch
*/
int SwitchModule::isWritable(int id){

  int validID = isValidID(id);

  if(validID != 1){ return validID;}

  if(Switches[id]->getType() == Type::Input || Switches[id]->getType() == Type::Virtual){
    return -3;
  }

  return 1;
}
/*
Check if provided id is valid
1 = OK
-1 = ID outside limits
-2 = unconfigured Switch
-4 = value lower than min value
-5 = value greater than max value
*/
int SwitchModule::isValidValue(int id, int value){

  int validID=isValidID(id);
  if(validID!=1){ return validID; }

  int min = Switches[id]->getMin();
  int max = Switches[id]->getMax();

  if(value < min){ return -4; }
  if(value > max){ return -5; }

  return 1;
}


/*
To be used only for servo
1 = OK
-1 = ID outside limits
-2 = unconfigured Switch
-3 = unwritable Switch
-4 = value lower than min value
-5 = value greater than max value
-6 = is not a servo
*/
int SwitchModule::setServoPositionAsync(int id, int position){

  int validID=isValidID(id);
  if(validID!=1){ return validID; }

  if(!isWritable(id)){ return -3;}

  int validPos = isValidValue(id,position);
  if(validPos != 1){ return validPos; }
  
  if (Switches[id]->getType() == Type::Servo) {
      ServoOutput *servo = static_cast<ServoOutput *>(Switches[id]);
      servo->goTo(position, false, false);
      return 1;
  }
  
  return -6;

}

/*
Write a value on the Switch

Return:

1 = OK
-1 = ID outside limits
-2 = unconfigured Switch
-3 = unwritable Switch
-4 = value lower than min value
-5 = value greater than max value

*/
int SwitchModule::setSwitchValue(int id, int value) {

  LOGD("Writing switch id:%d with value %d",id,value);
  int validID = isValidID(id);
  if(validID != 1){ return validID; }

  if (!isWritable(id)) { return -3;}

  int validState = isValidValue(id,value);
  if(validState != 1){ return validState;}


  if (Switches[id]->getType() == Type::Servo) {
    ServoOutput *servo = static_cast<ServoOutput *>(Switches[id]);
    LOGD("Sending the position to the servo");
    servo->goTo(value, false, true);
    return 1;
  } else {
    LOGV("Writing switch id:%d with value %d",id,value);
    Switches[id]->write(value);
    return 1;
  }


  return false;
}

/*
Write a value on the Switch

Return:

1 = OK
-1 = ID outside limits
-2 = unconfigured Switch
-3 = unwritable Switch
-4 = value lower than min value
-5 = value greater than max value

*/
int SwitchModule::setVirtualSwitchValue(int id, int value) {

  if (getType(id) != Type::Virtual) { return -3;}

  int validState = isValidValue(id,value);
  if(validState != 1){ return validState;}

  Switches[id]->write(value);
  return 1;

}

int SwitchModule::getSwitchState(int id) {

  if (id >= configuredSwitches) {
    LOGE("Accessing outside the array");
    return -1;
  }
  if (Switches[id] == nullptr) {
    LOGE("Accessing to a nullptr, id: %d", id);
    return -1;
  }

  return Switches[id]->status();
}

int SwitchModule::getType(int id) { return Switches[id]->getType(); }
int SwitchModule::getMax(int id) { return Switches[id]->getMax(); }
int SwitchModule::getMin(int id) { return Switches[id]->getMin(); }

const char* SwitchModule::getSwitchName(int id){

  int retVal = isValidID(id);
  if(isValidID(id) == 1){
      return Switches[id]->getName();
  }

  return "notExist";
}

const char* SwitchModule::getSwitchDescription(int id){

  int retVal = isValidID(id);
  if(isValidID(id) == 1){
      return Switches[id]->getDescription();
  }

  return "notExist";
}


bool SwitchModule::getIsExpired(int id) { return Switches[id]->isExpired(); }
/*
Check if provided id is valid
1 = Is Moving
0 = Is not moving
-1 = ID outside limits
-2 = unconfigured Switch
*/
int SwitchModule::getServoIsMoving(int id){

  int validID = isValidID(id);
  if(validID != 1){
    return validID;
  }

  if(getType(id) == Type::Servo){
    ServoOutput *servo = static_cast<ServoOutput *>(Switches[id]);
    if(servo->isMoving()){
      return 1;
    }
  } 
  return 0;
}

void SwitchModule::generateSwitchUid(char uid[UID_LENGTH + 1]) {
    const char alphabet[] =
        "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";

    const size_t alphabetLength =
        sizeof(alphabet) - 1;

    uid[0] = 'S';

    for (size_t i = 1; i < UID_LENGTH; ++i) {
        uid[i] = alphabet[
            esp_random() % alphabetLength
        ];
    }

    uid[UID_LENGTH] = '\0';
}


bool SwitchModule::validSwitchUid(const char* uid) {
    if (uid == nullptr || strlen(uid) != UID_LENGTH) {
        return false;
    }

    if (uid[0] != 'S') {
        return false;
    }

    const char alphabet[] =
        "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";

    for (size_t i = 1; i < UID_LENGTH; ++i) {
        if (strchr(alphabet, uid[i]) == nullptr) {
            return false;
        }
    }

    return true;
}

bool SwitchModule::uidAlreadyUsed(JsonArray switches, const char* uid) {
    if (uid == nullptr || uid[0] == '\0') {
        return false;
    }

    for (JsonObject item : switches) {
        const char* existingUid =
            item["uniqueId"].as<const char*>();

        if (existingUid != nullptr &&
            strcmp(existingUid, uid) == 0) {
            return true;
        }
    }

    return false;
}

int SwitchModule::findSwitchByUid( const char* uid ) const {
    if (uid == nullptr || uid[0] == '\0') {
        return -1;
    }

    for (int i = 0; i < configuredSwitches; ++i) {
        if (Switches[i] == nullptr) {
            continue;
        }

        if (strcmp(Switches[i]->getUniqueId(),uid) == 0) {
            return i;
        }
    }

    return -1;
}

#pragma region Serial

/* SERIAL MANAGER */
SwitchModule::SwitchCommandEnum SwitchModule::parseUsbCommand(const char* cmd) {
  if (strcmp(cmd, "MAX_SWITCH") == 0)         return SwitchCommandEnum::MaxSwitch;
  if (strcmp(cmd, "DESC") == 0)               return SwitchCommandEnum::Description;
  if (strcmp(cmd, "INT_VRS") == 0)            return SwitchCommandEnum::InterfaceVersion;
  if (strcmp(cmd, "NAME") == 0)               return SwitchCommandEnum::Name;
  if (strcmp(cmd, "SUP_ACTIONS") == 0)        return SwitchCommandEnum::SupportedActions;
  if (strcmp(cmd, "ACTION") == 0)             return SwitchCommandEnum::Action;
  if (strcmp(cmd, "CAN_ASYNC") == 0)          return SwitchCommandEnum::CanAsync;
  if (strcmp(cmd, "CANC_ASYNC") == 0)         return SwitchCommandEnum::CancelAsync;
  if (strcmp(cmd, "CAN_WRITE") == 0)          return SwitchCommandEnum::CanWrite;
  if (strcmp(cmd, "CMD_BLIND") == 0)          return SwitchCommandEnum::CmdBlind;
  if (strcmp(cmd, "CMD_BOOL") == 0)           return SwitchCommandEnum::CmdBool;
  if (strcmp(cmd, "CMD_STRING") == 0)         return SwitchCommandEnum::CmdString;
  if (strcmp(cmd, "CONNECT") == 0)            return SwitchCommandEnum::Connect;
  if (strcmp(cmd, "CONNECTING") == 0)         return SwitchCommandEnum::Connecting;
  if (strcmp(cmd, "DISCONNECT") == 0)         return SwitchCommandEnum::Disconnect;
  if (strcmp(cmd, "CONNECTED") == 0)          return SwitchCommandEnum::Connected;
  if (strcmp(cmd, "GET_SWITCH_VALUE") == 0)   return SwitchCommandEnum::GetSwitchValue;
  if (strcmp(cmd, "GET_SWITCH_DESC") == 0)    return SwitchCommandEnum::GetSwitchDesc;
  if (strcmp(cmd, "GET_SWITCH_NAME") == 0)    return SwitchCommandEnum::GetSwitchName;
  if (strcmp(cmd, "GET_SWITCH_MAX") == 0)     return SwitchCommandEnum::MaxSwitchValue;
  if (strcmp(cmd, "GET_SWITCH_MIN") == 0)     return SwitchCommandEnum::MinSwitchValue;
  if (strcmp(cmd, "SET_ASYNC") == 0)          return SwitchCommandEnum::SetSwitchAsyncState;
  if (strcmp(cmd, "SET_ASYNC_VAL") == 0)      return SwitchCommandEnum::SetSwitchAsyncValue;
  if (strcmp(cmd, "STATE_CHANGE_OK") == 0)    return SwitchCommandEnum::StateChangeComplete;
  if (strcmp(cmd, "SET") == 0)                return SwitchCommandEnum::SetSwitchState;
  if (strcmp(cmd, "SET_NAME") == 0)           return SwitchCommandEnum::SetSwitchName;
  if (strcmp(cmd, "SET_VALUE") == 0)          return SwitchCommandEnum::SetSwitchValue;
  if (strcmp(cmd, "STEP") == 0)               return SwitchCommandEnum::GetSwitchStep;
  if (strcmp(cmd, "DEVICE_STATE") == 0)       return SwitchCommandEnum::DeviceState;

  return SwitchCommandEnum::Unknown;
}

bool SwitchModule::handlePacket(char* payload, Stream& out) {
    char* saveptr = nullptr;
    char* cmd = strtok_r(payload, ":", &saveptr);
    int cfgSwitches = getConfiguredSwitch();
    if (cmd == nullptr) {
      out.print("<SW:ERR:NULLPTR>");
      return false;
    }

    if(!isEnable()){
      out.print("<SW:ERR:NOT_ENABLE>");
      return false;
    }

    SwitchCommandEnum command;
    LOGI("Command received: %s", cmd ? cmd : "(null)");
    command = parseUsbCommand(cmd);
    /*
    If command is not listed return the error
    */
    if (command == SwitchCommandEnum::Unknown) {
      out.print("<SW:ERR:UNKNOW>");
      return false;
    }

    /* command that don't require the ID Valitation*/
    #pragma region CmdWithoutIDValidation 
    
    switch (command){

      case SwitchCommandEnum::MaxSwitch:
        out.print("<SW:");
        out.print(getConfiguredSwitch());
        out.print(">");
        return true;

      case SwitchCommandEnum::Description:
        out.print("<SW:OK:Switch - TeslaBoard 4.0>");
        return true;

      case SwitchCommandEnum::InterfaceVersion:
        out.print("<3>");
        return true;

      case SwitchCommandEnum::Name:
        out.print("<SW:");
        out.print(getIdentifier());
        out.print(">");
        return true;

      case SwitchCommandEnum::Connect:
      case SwitchCommandEnum::Disconnect:
        out.print("<SW:OK>");
        return true;

      case SwitchCommandEnum::Connected:
        out.print("<SW:true>");
        return true;

      case SwitchCommandEnum::Connecting:
        out.print("<SW:false>");
        return true;
      case SwitchCommandEnum::SupportedActions:
        out.print("<SW:>");
        return true;

      /* Not Implemented metods/property*/
      case SwitchCommandEnum::Action:
      case SwitchCommandEnum::CmdBlind:
      case SwitchCommandEnum::CmdBool:
      case SwitchCommandEnum::CmdString:
      case SwitchCommandEnum::SetSwitchName:
      case  SwitchCommandEnum::CancelAsync: //va fatto, non è corretto così
        out.print("<SW:ERR:NOT_IMPL_METHOD>");
        return true;

      case SwitchCommandEnum::DeviceState:
      {
        _deviceStateBuffer[0] = '\0'; 
        int offset = 0;
        const int BUFFER_SIZE = sizeof(_deviceStateBuffer);
    
        int numSwitches = getConfiguredSwitch(); 
    
        for (int i = 0; i < numSwitches; i++) {
            int value = Switches[i]->status();
            bool state = (value != 0);
            
            // StateChangeComplete: true se NON è in movimento
            bool complete = true;
            if (Switches[i]->getType() == Type::Servo) {
                complete = (getServoIsMoving(i) == 0);  // 0 = fermo → completo
            }
            
            bool writable = (isWritable(i) == 1);
            bool canAsync = writable && (Switches[i]->getType() == Type::Servo);
            
            // Scrive nel buffer in modo sicuro
            offset += snprintf(_deviceStateBuffer + offset,
                              BUFFER_SIZE - offset,
                              "%d,%d,%d,%d,%d",
                              value,
                              state ? 1 : 0,
                              complete ? 1 : 0,
                              writable ? 1 : 0,
                              canAsync ? 1 : 0);
            
            if (i < numSwitches - 1) {
                offset += snprintf(_deviceStateBuffer + offset,
                                  BUFFER_SIZE - offset, ";");
            }
        }
      }
    
        // Invia la risposta
        out.print("<SW:");
        out.print(_deviceStateBuffer);
        out.println(">");
        return true;
    }
   
    #pragma endregion

    /* get the switch id */
    char* chStr = strtok_r(nullptr, ":", &saveptr);

      if (chStr == nullptr || *chStr == '\0') {
          out.print("<SW:ERR:INVALID_SW_ID>");
          return false;
      }

      /* convert with error checking */
      char* endPtr = nullptr;
      long val = strtol(chStr, &endPtr, 10);

      /* must be a pure integer, no trailing chars */
      if (*endPtr != '\0') {
          out.print("<SW:ERR:INVALID_SW_ID>");
          return false;
      }

      /* id is 1-based in the protocol, array is 0-based */
      if (val < 1 || val > getConfiguredSwitch()) {  
          out.print("<SW:ERR:SW_ID_RANGE>");
          return false;
      }

      const int id = static_cast<int>(val) - 1;

    if(isValidID(id) != 1){
      out.print("<SW:ERR:INVALID_ID>");
      return false;
    }

    #pragma region IDValidation

    switch (command){

      case  SwitchCommandEnum::CanAsync:
        if(isWritable(id)==1){
          out.print("<SW:TRUE>");
        } else {
          out.print("<SW:FALSE>");
        }
        return true;

      case SwitchCommandEnum::GetSwitchName:
        out.print("<SW:");
        out.print(Switches[id]->getName());
        out.print(">");
        return true;

      case SwitchCommandEnum::GetSwitchDesc:
        out.print("<SW:");
        out.print(Switches[id]->getDescription());
        out.print(">");
        return true;

      case SwitchCommandEnum::MinSwitchValue:
        out.print("<SW:");
        out.print(Switches[id]->getMin());
        out.print(">");
        return true;

      case SwitchCommandEnum::MaxSwitchValue:
        out.print("<SW:");
        out.print(Switches[id]->getMax());
        out.print(">");
        return true;

      case SwitchCommandEnum::GetSwitchStep:
        out.print("<SW:1>");
        return true;

      case SwitchCommandEnum::CanWrite:
        if(isWritable(id) == 1){
          out.print("<SW:true>");
        } else {
          out.print("<SW:false>");
        }
        return true;
      case SwitchCommandEnum::GetSwitchValue:
        out.print("<SW:");
        out.print(Switches[id]->status());
        out.print(">");
        return true;
      case SwitchCommandEnum::StateChangeComplete:
        if(Switches[id]->getType() == Type::Servo){
          if(getServoIsMoving(id) == 1){
            out.print("<SW:false>");
            return true;
          }
        }
        out.print("<SW:true>");
        return true;
            
    }

    #pragma endregion

    /*
    from here only command whre the switch need to be writable
    */

    if(isWritable(id) != 1){
      out.print("<SW:ERR:ID_NOT_WRITABLE>");
      return false;
    }

    char* stateStr =nullptr;
    char* valueStr =nullptr;
    bool State;
    int Value;
    /* state commands min or max*/
    #pragma region StateValidation 

    switch (command){

      case SwitchCommandEnum::SetSwitchAsyncState:
      case SwitchCommandEnum::SetSwitchState:
        stateStr = strtok_r(nullptr, ":", &saveptr);
        if (stateStr == nullptr) {
          out.print("<SW:ERR:STATE_NULLPTR>");
          return false;
        }
        State = false;

        if( 
          strcmp(stateStr,"True")==0 ||
          strcmp(stateStr,"TRUE")==0 ||
          strcmp(stateStr,"true")==0
        ){
          State= true;
        } else if(
          strcmp(stateStr,"False")==0 ||
          strcmp(stateStr,"FALSE")==0 ||
          strcmp(stateStr,"false")==0
        ){
          State = false;
        } else {
          out.print("<SW:ERR:STATE_MALFORMED>");
          return false;
        }

        Switches[id]->write(State ? Switches[id]->getMax() : Switches[id]->getMin());
        out.print("<SW:OK>");
        return true;

    }

    #pragma endregion


    #pragma region ValueValidation 

    switch (command){

      case SwitchCommandEnum::SetSwitchAsyncValue:
      case SwitchCommandEnum::SetSwitchValue:
        valueStr = strtok_r(nullptr, ":", &saveptr);
        if (valueStr == nullptr || *valueStr == '\0') {
          out.print("<SW:ERR:VALUE_NULLPTR>");
          return false;
        }

        {
          char* endPtr = nullptr;
          long val = strtol(valueStr, &endPtr, 10);

          if (*endPtr != '\0') {
            out.print("<SW:ERR:VALUE_MALFORMED>");
            return false;
          }

          // opzionale: controllo overflow rispetto a int
          if (val < INT_MIN || val > INT_MAX) {
            out.print("<SW:ERR:VALUE_OUT_RANGE>");
            return false;
          }

          Value = static_cast<int>(val);
        }

        if (Value < Switches[id]->getMin()) {
          out.print("<SW:ERR:VALUE_UNDER_MIN>");
          return false;
        }
        if (Value > Switches[id]->getMax()) {
          out.print("<SW:ERR:VALUE_ABOVE_MAX>");
          return false;
        }

        Switches[id]->write(Value);
        out.print("<SW:OK>");
        return true;
      }

      #pragma endregion

    /* If i'm here I don't know why :( */
    out.print("<SW:ERR:UNKNOW_CMD>");
    return false;
  }


#pragma endregion

#pragma region Alpaca

void SwitchModule::readNeedParameters(AsyncWebServerRequest* request, bool id=false, bool value=false, bool state=false){

  alP.id = -1;
  alP.state = -1;
  alP.value = -1;

  if(!id && !value && !state){
    return;
  }

  int paramsNr = request->params();
  for (int i = 0; i < paramsNr; i++) {
    const AsyncWebParameter* p = request->getParam(i);
    const char* name = p->name().c_str();

    if (id && strcasecmp(name, "id") == 0){ 
      alP.id = p->value().toInt();
      continue;
    }

    if (value && strcasecmp(name, "value") == 0 ){ 
      alP.value = p->value().toInt();
      continue; 
    }
    if (state && strcasecmp(name, "state") == 0) {
      if (p->value().equalsIgnoreCase("true"))       alP.state = 1;
      else if (p->value().equalsIgnoreCase("false")) alP.state = 0;
      }
  }
}


SwitchModule::SwitchCommandEnum SwitchModule::parseGetAlpacaCommand(const char* subPath) {

  LOGE("richista GET da alpaca");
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
            if (strcmp(subPath, "getswitch") == 0)              return SwitchCommandEnum::GetSwitchState;
            if (strcmp(subPath, "getswitchdescription") == 0)   return SwitchCommandEnum::GetSwitchDesc;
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
            LOGE("padella");
            if (strcmp(subPath, "switchstep") == 0)             return SwitchCommandEnum::GetSwitchStep;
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
    case 'c':
        if (strcmp(subPath, "cancelasync") == 0)                  return SwitchCommandEnum::CancelAsync;//common
        if (strcmp(subPath, "connect") == 0)                      return SwitchCommandEnum::Connect;//common
        if (strcmp(subPath, "connected") == 0)                    return SwitchCommandEnum::Connected;//common
        if (strcmp(subPath, "commandblind") == 0)                 return SwitchCommandEnum::CmdBlind;//common
        if (strcmp(subPath, "commandbool") == 0)                  return SwitchCommandEnum::CmdBool;//common
        if (strcmp(subPath, "commandstring") == 0)                return SwitchCommandEnum::CmdString;//common
    case 'd':
        if (strcmp(subPath, "disconnect") == 0)                   return SwitchCommandEnum::Disconnect;//common

    case 's':
        if (strcmp(subPath, "setasync") == 0)                     return SwitchCommandEnum::SetSwitchAsyncState;
        if (strcmp(subPath, "setasyncvalue") == 0)                return SwitchCommandEnum::SetSwitchAsyncValue;
        if (strcmp(subPath, "setswitch") == 0)                    return SwitchCommandEnum::SetSwitchState;
        if (strcmp(subPath, "setswitchname") == 0)                return SwitchCommandEnum::SetSwitchName;
        if (strcmp(subPath, "setswitchvalue") == 0)               return SwitchCommandEnum::SetSwitchValue;

  }
 
  return SwitchCommandEnum::Unknown;
}

void SwitchModule::handleAlpacaRequest(AsyncWebServerRequest* request){
  auto& alpaca = AlpacaModule::getInstance();
  const char* subPath = request->url().c_str() + (sizeof(ALPACA_SW_PREFIX) - 1);
  alpacaCmd = SwitchCommandEnum::Unknown;
 int ret;
    
  if(request->method() == HTTP_GET){
      alpacaCmd = parseGetAlpacaCommand(subPath);
  } else if (request->method() == HTTP_PUT){
      alpacaCmd = parsePutAlpacaCommand(subPath);
  }

  if(alpacaCmd == SwitchCommandEnum::Unknown){
    request->send(400, "text/plain", "Unknown Command");
    return;
  }

  AsyncJsonResponse* response = alpaca.prepareResponse(request);
  JsonObject doc = response->getRoot();

  // commands that don't need id
  bool found = false;
  switch (alpacaCmd)
  {

  case SwitchCommandEnum::DeviceState:
        {
          LOGE("Richiesto Device State");
          JsonArray Value = doc["Value"].to<JsonArray>();
          char message[25];

          for (int i = 0; i < configuredSwitches ; i++) {
              JsonObject getSwitch = Value.add<JsonObject>();
              sprintf(message, "GetSwitch%d", i);
              getSwitch["Name"] = message;
              getSwitch["Value"] = getSwitchState(i) ? true : false;
              // GetSwitchValue - valore numerico
              JsonObject getSwitchValue = Value.add<JsonObject>();
              sprintf(message, "GetSwitchValue%d", i);
              getSwitchValue["Name"] = message;
              getSwitchValue["Value"] = getSwitchState(i);
              // StateChangeComplete - operazione completata
              JsonObject StateChangeComplete = Value.add<JsonObject>();
              sprintf(message, "StateChangeComplete%d", i);
              StateChangeComplete["Name"] = message;
              if(getType(i) == Type::Servo){
                LOGE("è un motore servo");
                StateChangeComplete["Value"] = getServoIsMoving(alP.id) ? false : true;
              } else {
                StateChangeComplete["Value"] = true;
              }
        }
        found = true;
      }
      break;
      
  case SwitchCommandEnum::MaxSwitch:
    doc["Value"]= configuredSwitches;
    found = true;
    break;
    //commons
  case SwitchCommandEnum::Connected:
      doc["Value"] = isEnable();
      found = true;
      break;
  case SwitchCommandEnum::Connecting:
      doc["Value"] = false;
      found = true;
      break;
  case SwitchCommandEnum::Description:
      doc["Value"] = "Switches handled by Stefano TeslaBoard";
      found = true;
      break;
  case SwitchCommandEnum::DriverVersion:
      doc["Value"] = "4.0.1";
      found = true;
      break;
  case SwitchCommandEnum::DriverInfo:
      doc["Value"] = "Dome driver with reduced RAM usage";
      found = true;
      break;
  case SwitchCommandEnum::InterfaceVersion:
      doc["Value"] = 3;
      found = true;
      break;
  case SwitchCommandEnum::Name:
      doc["Value"] = getIdentifier() + " - TeslaBoard";
      found = true;
      break;
  case SwitchCommandEnum::SupportedActions:
      doc["Value"].to<JsonArray>();
      found = true;
      break;
  case SwitchCommandEnum::Action :
  case SwitchCommandEnum::CmdBlind :
  case SwitchCommandEnum::CmdBool :
  case SwitchCommandEnum::CmdString :
      return alpaca.methodNotImplemented(request);
      
  case SwitchCommandEnum::Connect:
  case SwitchCommandEnum::Disconnect:
      found = true;
      break;
  default:
    break;
  }

  if(found){
    response->setLength();
    request->send(response);
    return;
  }

  //requests that only need id
  readNeedParameters(request,true);

  //id validation
  ret = isValidID(alP.id);

  switch (ret)
  {

    case 0:
          doc["ErrorMessage"] = "Unknow Error";
          doc["ErrorNumber"] = 1025;
          response->setLength();
          request->send(response);
          return;

    case -1:
          doc["ErrorMessage"] = "Switch ID out of range";
          doc["ErrorNumber"] = 1025;
          response->setLength();
          request->send(response);
          return;

    case -2:
        doc["ErrorMessage"] = "Unconfigures Switch";
        doc["ErrorNumber"] = 1025;
        response->setLength();
        request->send(response);
        return;
    }


  switch (alpacaCmd)
  {
    case SwitchCommandEnum::CanAsync:
      doc["Value"] = Switches[alP.id]->getType() == Type::Servo ? true : false;
      found = true;
      break;

    case SwitchCommandEnum::CanWrite:
      if(Switches[alP.id]->getType() != Type::Input
          && Switches[alP.id]->getType() != Type::Virtual){
        doc["Value"]= true;
      } else {
        doc["Value"]= false;
      }
      found = true;
      break;

    case SwitchCommandEnum::GetSwitchName:
      doc["Value"]= Switches[alP.id]->getName();
      found = true;
      break;
    case SwitchCommandEnum::GetSwitchDesc:
      doc["Value"]= Switches[alP.id]->getDescription();
      found = true;
      break;
    case SwitchCommandEnum::MaxSwitchValue:
      doc["Value"]= Switches[alP.id]->getMax();
      found = true;
      break;
    case SwitchCommandEnum::MinSwitchValue:
      doc["Value"]= Switches[alP.id]->getMin();
      found = true;
      break;
    
    case SwitchCommandEnum::GetSwitchStep:
      doc["Value"]= 1;
      found = true;
      break;
    case SwitchCommandEnum::GetSwitchState:
      if(Switches[alP.id]->status() > 0){
        doc["Value"]= true;
      } else {
        doc["Value"]= false;
      }
      found = true;
      break;
    case SwitchCommandEnum::GetSwitchValue:
      doc["Value"]= Switches[alP.id]->status();
      found = true;
      break;


    case SwitchCommandEnum::CancelAsync:
      if(Switches[alP.id]->getType() == Type::Servo){

        if(getServoIsMoving(alP.id)){
            ServoOutput *servo = static_cast<ServoOutput *>(Switches[alP.id]);
            servo->halt();
            break;
        } else {
          doc["ErrorMessage"] = "Servo is not moving";
          doc["ErrorNumber"] = 1035;
          response->setLength();
          request->send(response);
          return;
        }
      }

      doc["ErrorMessage"] = "Unable to stop async motion on non async switch type";
      doc["ErrorNumber"] = 1035;
      response->setLength();
      request->send(response);
      return;

    case SwitchCommandEnum::StateChangeComplete:
      if(Switches[alP.id]->getType() == Type::Servo){
        doc["Value"] = getServoIsMoving(alP.id) ? false : true;
      } else {
        doc["Value"] = true;
      }
      found = true;
      LOGE("state change complete richiesto all'id: %d",alP.id);
      break;

    case SwitchCommandEnum::SetSwitchName:
      return alpaca.methodNotImplemented(request);

  }

  if(found){
    response->setLength();
    request->send(response);
    return;
  }

  //requests that need value or state
  //from here only writing
  //id is aready checked before
  readNeedParameters(request,true,true,true);

  if(!isWritable(alP.id)){
    doc["ErrorNumber"]="1035";
    doc["ErrorMessage"]="Switch not writable";
    response->setLength();
    request->send(response);
    return;
  }

  bool async = false;

  switch (alpacaCmd)
  {
    case SwitchCommandEnum::SetSwitchAsyncValue:
      async = true; //don't add the break
    case SwitchCommandEnum::SetSwitchValue:
      found = true;
      if(async && getType(alP.id) == Type::Servo){
        ret = setServoPositionAsync(alP.id,alP.value);
      } else {
        ret = setSwitchValue(alP.id,alP.value);
      }
      switch(ret){
        case 1:
          break;
        case -4:
            doc["ErrorNumber"]="1025";
            doc["ErrorMessage"]="Value given below minimum value allowed";
            response->setLength();
            request->send(response);
            return;
        case -5:
            doc["ErrorNumber"]="1025";
            doc["ErrorMessage"]="Value given above maximum value allowed";
            response->setLength();
            request->send(response);
            return;
        case -6:
            doc["ErrorNumber"]="1035";
            doc["ErrorMessage"]="Switch not a servo";
            response->setLength();
            request->send(response);
            return;

        default:
            doc["ErrorNumber"]="1024";
            doc["ErrorMessage"]="Unknown error";
            response->setLength();
            request->send(response);
            return;
      
      }
  }

  if(found){
    response->setLength();
    request->send(response);
    return;
  }
  

  //state writing
  switch (alpacaCmd)
  {
    case SwitchCommandEnum::SetSwitchAsyncState:
      async = true; //don't add the break
    case SwitchCommandEnum::SetSwitchState:
      found = true;

      if(alP.state == -1){
        doc["ErrorNumber"]="1025";
        doc["ErrorMessage"]="State parameter not given";
        response->setLength();
        request->send(response);
        return;
      }


      if(alP.state == 1){
        alP.value = getMax(alP.id);
      } else {
        alP.value = getMin(alP.id);
      }

      if(async && getType(alP.id) == Type::Servo){
        ret = setServoPositionAsync(alP.id,alP.value);
      } else {
        ret = setSwitchValue(alP.id,alP.value);
      }
      switch(ret){
        case 1:
          break;
        case -4:
            doc["ErrorNumber"]="1025";
            doc["ErrorMessage"]="Value given below min";
            response->setLength();
            request->send(response);
            return;
        case -5:
            doc["ErrorNumber"]="1025";
            doc["ErrorMessage"]="Value given above max value";
            response->setLength();
            request->send(response);
            return;
        case -6:
            doc["ErrorNumber"]="1035";
            doc["ErrorMessage"]="Switch not a servo";
            response->setLength();
            request->send(response);
            return;

        default:
            doc["ErrorNumber"]="1024";
            doc["ErrorMessage"]="Unknown error";
            response->setLength();
            request->send(response);
            return;
      
      }
  }

  if(found){
    response->setLength();
    request->send(response);
    return;
  }
  
  
  request->send(500, "application/json", "{\"ErrorMessage\":\"Missing command statement\"}");
  return;
}

#pragma endregion