#ifndef SAFETYMODULE_H
#define SAFETYMODULE_H

#include <Arduino.h>
#include <ArduinoJson.h>
#include <BaseModule.h>
#include <NVSManager.h>
#include "Condition/Condition.h"
#include <ESPAsyncWebServer.h>
#include "AlpacaModule.h"


#define SAFETY_SCHEMA_VERSION 1
#define SAFETY_SCHEMA_NAME "sfcfg"
#define SAFETY_MAX_CONDITIONS 20

class SwitchModule;


class SafetyModule : public BaseModule {
public:
    SafetyModule(SwitchModule* sw) : switchModule(sw) {
    for (size_t i = 0; i < SAFETY_MAX_CONDITIONS; i++)
        conditions[i].setSwitchModule(sw); 
    }

    void loop();
    bool isSafe() { return status == SafetyStatusEnum::Safe;}
    bool handlePacket(char* payload, Stream& out);
    void reportConditionState(int id, JsonObject status);
    int getConfiguredConditions(){return configuredConditions;}

protected:
    const char* schemaName() const override { return SAFETY_SCHEMA_NAME; }
    uint16_t schemaVersion() const override { return SAFETY_SCHEMA_VERSION; }
    const char* defaultIdentifier() const override { return "Safety"; }

    void initSecondaryData() override;
    void loadSecondaryData() override;
    void onAfterFullLoad() override;
    void appendSecondaryConfig(JsonObject dest) override;
    bool validateSecondaryConfig(const JsonObject &toBeValidated, JsonObject response) override;
    void storeSecondaryConfig(const JsonObject &toBeStored) override;
    bool applySchemaUpgradeStep(uint16_t currentVersion) override;

private:
    SwitchModule* switchModule = nullptr;
    Condition conditions[SAFETY_MAX_CONDITIONS];
    unsigned long lastChekMillis = 0;
    size_t    configuredConditions = 0;

    enum class SafetyCommandEnum : uint8_t {
        Unknown = 0,
        Desc,
        IntVersion,
        Name,
        SupportedActions,
        Action,
        CmdBlind,
        CmdBool,
        CmdString,
        Connect,
        Disconnect,
        Connected,
        Connecting,
        DeviceState,
        IsSafe,
        DriverVersion, //just for alpaca
        DriverInfo  //just for alpaca
    };

    SafetyCommandEnum parseUsbCommand(const char* cmd);
    SafetyCommandEnum parseGetAlpacaCommand(const char* cmd);
    SafetyCommandEnum parsePutAlpacaCommand(const char* cmd);

    SafetyCommandEnum alpacaCmd = SafetyCommandEnum::Unknown;

    void handleAlpacaRequest(AsyncWebServerRequest* request);


    enum class SafetyStatusEnum : uint8_t {
        Invalid = 0,
        Unknown ,
        Safe,
        Unsafe,
    };

    SafetyStatusEnum status = SafetyStatusEnum::Invalid;

    SafetyCommandEnum parseAlpacaCommand(const char* subPath);


};

#endif