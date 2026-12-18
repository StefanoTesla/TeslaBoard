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


const char* const DomeModule::SUPPORTED_ACTIONS[] = { nullptr };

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

    alpaca.getServer().on(AsyncURIMatcher::prefix(ALPACA_SW_PREFIX), HTTP_GET | HTTP_PUT, [this](AsyncWebServerRequest* request) 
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
