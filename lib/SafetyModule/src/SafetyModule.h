#ifndef SAFETYMODULE_H
#define SAFETYMODULE_H

#include <Arduino.h>
#include <ArduinoJson.h>
#include <BaseModule.h>
#include <NVSManager.h>
#include "Condition/Condition.h"
#include <ESPAsyncWebServer.h>
#include "AlpacaModule.h"
#include "BoardModule.h"
extern BoardModule Board;

#define SAFETY_SCHEMA_VERSION 1
#define SAFETY_SCHEMA_NAME "sfcfg"
#define SAFETY_MAX_CONDITIONS 20

#undef DRIVER_VERSION
#undef DRIVER_DESCRIPTION
#undef DRIVER_INFO
#undef INTERFACE_VERSION
#undef ALPACA_SW_PREFIX
#define DRIVER_VERSION "4.0.1"
#define DRIVER_DESCRIPTION "Safety driver with reduced RAM usage"
#define DRIVER_INFO "Safety module handled by TeslaBoard"
#define INTERFACE_VERSION 3
#define ALPACA_SW_PREFIX "/api/v1/safetymonitor/0/"


class SafetyModule : public BaseModule {
public:
    SafetyModule(SwitchModule* sw) : switchModule(sw) {
    for (size_t i = 0; i < SAFETY_MAX_CONDITIONS; i++)
        conditions[i].setSwitchModule(sw); 
    }

    void loop();
    void serialHandler(char* payload, Stream& out);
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
        Action,
        CmdBlind,
        CmdBool,
        CmdString,
        Connect,
        Disconnect,
        Connected,
        Connecting,
        DeviceState,
        DriverInfo,
        DriverVersion,
        InterfaceVersion,
        IsSafe,
        Description,       
        Name,
        SupportedActions,
    };

    enum class SafetyStatusEnum : uint8_t {
        Invalid = 0,
        Unknown ,
        Safe,
        Unsafe,
    };

    SafetyStatusEnum status = SafetyStatusEnum::Invalid;

    SafetyCommandEnum parseAlpacaCommand(const char* subPath);

#pragma region Global Commands

  static const char* const SUPPORTED_ACTIONS[];


  struct CmdNeeds {
      bool action;
  };

  static CmdNeeds needsFor(SafetyCommandEnum cmd){
    bool needAction = false;
    return {needAction};
  }

  enum class Err : int16_t {
    Ok = 0,
    NotImplemented,
    ActionNotImplemented,
    UnknowError,
    EndOfSwitch
  };

  enum class ResultTag : uint8_t { None, Bool, Int, String, Actions };

  struct CommandResult {
      Err         error;
      ResultTag   tag;
      bool        boolValue;
      int32_t     intValue;
      const char* stringValue;
      const char* const* actionsArray; 
  };

  CommandResult executeCommand(SafetyCommandEnum cmd,const CmdNeeds& n);
#pragma endregion

#pragma region Serial Handler
  static const char* serialErrToken(Err e);

  static void formatSerialOutput(const CommandResult& r, Stream& out);

  SafetyCommandEnum parseUsbCommand(const char* cmd);     
  String _fullName;

#pragma endregion

#pragma region Alpaca Handler
  SafetyCommandEnum parseGetAlpacaCommand(const char* cmd);
  SafetyCommandEnum parsePutAlpacaCommand(const char* cmd);

  struct SafetyAlpacaParams {
    char action[30] = {}; 
  };

  SafetyAlpacaParams alpaP;

  char _DeviceStateName[25] = "";

  void readNeedParameters(AsyncWebServerRequest* request, CmdNeeds needs);
  void handleAlpacaRequest(AsyncWebServerRequest* request);
  void formatAlpacaOutput(const CommandResult& r, JsonObject doc);

  static int alpacaErrNumber(Err e);
  static const char* alpacaErrMessage(Err e);
#pragma endregion
};

#endif