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

const char* const SwitchModule::SUPPORTED_ACTIONS[] = { "allOn", "allOff", nullptr };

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

  if (configuredSwitches > SWITCH_MAX_SWITCHES) {
    LOGE("cfg_sw=%d exceeds max, clamping", configuredSwitches);
    configuredSwitches = SWITCH_MAX_SWITCHES;
  } 
  if (configuredSwitches == 0) {
    LOGI("Any switches configured yet, disabling the module...");
    moduleEnable = false;
    return;
  }

  int id = -1;
  
  for (size_t i = 0; i < configuredSwitches; i++) {
    id++;
    Switches[i] = nullptr;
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

void SwitchModule::allOn(){
  for (int i = 0; i < configuredSwitches; i++)
  {
    if(isWritable(i) == 1){
      int max = getMax(i);
      if(getType(i) == Type::Servo){
        setServoPositionAsync(i,max);
      }else {
        setSwitchValue(i,max);
      }
    }
  }
  
}

void SwitchModule::allOff(){
  for (int i = 0; i < configuredSwitches; i++)
  {
    if(isWritable(i) == 1){
      int min = getMin(i);
      if(getType(i) == Type::Servo){
        setServoPositionAsync(i,min);
      }else {
        setSwitchValue(i,min);
      }
    }
  }
  
}