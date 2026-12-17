#ifndef COVERCMODULE_H
#define COVERCMODULE_H

#include <Arduino.h>
#include "Cover/Cover.h"
#include "Calibrator/Calibrator.h"
#include <ArduinoJson.h>
#include <PWMManager.h>
#include <BaseModule.h>
#include <NVSManager.h>
#include "AlpacaModule.h"
#include "BoardModule.h"
extern BoardModule Board;  

#define COVERC_SCHEMA_VERSION 1
#define COVERC_SCHEMA_NAME "cccfg"

#undef DRIVER_VERSION
#undef DRIVER_DESCRIPTION
#undef DRIVER_INFO
#undef INTERFACE_VERSION
#undef ALPACA_SW_PREFIX

#define DRIVER_VERSION "4.0.1"
#define DRIVER_DESCRIPTION "CoverCalibrator driver with reduced RAM usage"
#define DRIVER_INFO "CoverCalibrator module handled by TeslaBoard"
#define INTERFACE_VERSION 2
#define ALPACA_SW_PREFIX "/api/v1/covercalibrator/0/"

class CoverCalibratorModule : public BaseModule {
public:
    CoverCalibratorModule(PWMManager* channelManager) :
        chMgr(channelManager),       
        cover(channelManager),       
        calibrator(channelManager)      
    {}
    Cover cover;
    Calibrator calibrator;

    void loop();
    void serialHandler(char* payload, Stream& out);

protected:
    const char* schemaName() const override { return COVERC_SCHEMA_NAME; }
    uint16_t schemaVersion() const override { return COVERC_SCHEMA_VERSION; }
    const char* defaultIdentifier() const override { return "CoverCal"; }

    void initSecondaryData() override;
    void loadSecondaryData() override;
    void appendSecondaryConfig(JsonObject dest) override;
    bool validateSecondaryConfig(const JsonObject &toBeValidated, JsonObject response) override;
    void storeSecondaryConfig(const JsonObject &toBeStored) override;
    bool applySchemaUpgradeStep(uint16_t currentVersion) override;
    void onAfterFullLoad() override;

private:
    PWMManager* chMgr;
    bool parseStrictUInt32(const char* s);

  struct CCAlpacaParams {
    int brightness = -1;
  };

  CCAlpacaParams alP;

  void readNeedParameters(AsyncWebServerRequest* request, bool brightness=true);
  void handleAlpacaRequest(AsyncWebServerRequest* request);



#pragma region  Global Commands

  static const char* const SUPPORTED_ACTIONS[];

  enum class CoverCalCommandEnum : uint8_t {
    Unknown = 0,
    //methods
    Action,
    CalibratorOff,
    CalibratorOn,
    CloseCover,
    CmdBlind,
    CmdBool,
    CmdString,
    Connect,
    Disconnect,
    HaltCover,
    OpenCover,
    //properties
    Brightness,
    CalibratorChanging,
    CalibratorState,
    Connected,
    Connecting,
    CoverMoving,
    CoverState,
    Description,
    DeviceState,
    DriverInfo,  //just for alpaca
    DriverVersion, //just for alpaca
    InterfaceVersion,
    MaxBrightness,
    Name,
    SupportedActions,
  };

  struct CmdNeeds {
        bool action;
        int brightness;
  };

  static CmdNeeds needsFor(CoverCalCommandEnum cmd){
    bool needAction = false;
    bool needBrigntness = false;
    switch (cmd)
    {
      case CoverCalCommandEnum::Action:
        needAction = true;
        break;
      case CoverCalCommandEnum::CalibratorOn:
        needBrigntness = true;
      break;
   
    }
    return {needAction,needBrigntness};
  }

  enum class Err : int16_t {
    Ok = 0,
    CalibratorNotEnable,
    CoverNotEnable,
    BrightnessBelowMin,
    BrightnessAboveMax,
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

  CommandResult executeCommand(CoverCalCommandEnum cmd,const CmdNeeds& n, int brightness);
#pragma endregion

#pragma region Serial Handler
  static const char* serialErrToken(Err e);

  static void formatSerialOutput(const CommandResult& r, Stream& out);

  CoverCalCommandEnum parseUsbCommand(const char* cmd);     
  String _fullName;

#pragma endregion

#pragma region Alpaca Handler
  CoverCalCommandEnum parseGetAlpacaCommand(const char* cmd);
  CoverCalCommandEnum parsePutAlpacaCommand(const char* cmd);

  struct CovCalAlpacaParams {
    char action[30] = {}; 
    int brightnsess = -1;
  };

  CovCalAlpacaParams alpaP;

  char _DeviceStateName[25] = "";

  void readNeedParameters(AsyncWebServerRequest* request, CmdNeeds needs);
  void handleAlpacaRequest(AsyncWebServerRequest* request);
  void formatAlpacaOutput(const CommandResult& r, JsonObject doc);

  static int alpacaErrNumber(Err e);
  static const char* alpacaErrMessage(Err e);
#pragma endregion
};

#endif


