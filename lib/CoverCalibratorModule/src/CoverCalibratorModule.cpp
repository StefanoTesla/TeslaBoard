#include "CoverCalibratorModule.h"
#include "esp_log.h"
#undef LOG_TAG
#define LOG_TAG "CovCal"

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

const char* const CoverCalibratorModule::SUPPORTED_ACTIONS[] = { nullptr };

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

    alpaca.getServer().on(AsyncURIMatcher::prefix(ALPACA_SW_PREFIX), HTTP_GET | HTTP_PUT, [this](AsyncWebServerRequest* request) 
        { this->handleAlpacaRequest(request); }).addMiddleware(&getParams);
}

#pragma endregion


void CoverCalibratorModule::loop(){
    
    if(isEnable()){
        if(cover.isEnable()){
            cover.loop();
        }
    }
}
