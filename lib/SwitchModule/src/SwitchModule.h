#ifndef SWITCH_H
#define SWITCH_H

#include "esp_log.h"
#include <Arduino.h>
#include <ArduinoJson.h>
#include <DigitalInput/DigitalInput.h>
#include <DigitalOutput/DigitalOutput.h>
#include <IOManager.h>
#include <PWM/PWMOutput.h>
#include <Servo/ServoOutput.h>
#include <VirtualInput/VirtualInput.h>
#include <PWMManager.h>
#include <BaseModule.h>
#include <NVSManager.h>
#include "AlpacaModule.h"
#include "BoardModule.h"
extern BoardModule Board;  

#define SWITCH_SCHEMA_VERSION 1
#define SWITCH_SCHEMA_NAME "switchcfg"
#define SWITCH_MAX_SWITCHES 21

#define DRIVER_VERSION "4.0.1"
#define DRIVER_DESCRIPTION "Switch driver with reduced RAM usage"
#define DRIVER_INFO "Switch module handled by TeslaBoard"
#define INTERFACE_VERSION 3
#define ALPACA_SW_PREFIX "/api/v1/switch/0/"

class SwitchModule : public BaseModule {
public:
  enum Type { NotPresent =0, Input, Output, PWM, Servo, Virtual };

public:
  SwitchModule(PWMManager *channelManager) : chMgr(channelManager) {}

  void loop();

  int getConfiguredSwitch(){return configuredSwitches;}
  void serialHandler(char* payload, Stream& out);
  void reportSwitchState(int id,JsonObject state);
  
  int isValidID(int id);
  int isWritable(int id);
  int isValidValue(int id, int value);
  int setSwitchValue(int id, int state);
  int setVirtualSwitchValue(int id, int state);
  int setServoPositionAsync(int id,int position);
  int getServoIsMoving(int id);
  int getSwitchState(int id);
  int getType(int id);
  int getMax(int id);
  int getMin(int id);
  int findSwitchByUid(const char* uid) const;
  bool getIsExpired(int id);
  const char* getSwitchName(int id);
  const char* getSwitchDescription(int id);
  int maxConfigurableSwitches() { return SWITCH_MAX_SWITCHES; }

protected:
  const char* schemaName() const override { return SWITCH_SCHEMA_NAME; }
  uint16_t schemaVersion() const override { return SWITCH_SCHEMA_VERSION; }
  const char* defaultIdentifier() const override { return "Switch"; }
  void initSecondaryData() override;
  void loadSecondaryData() override;
  void onAfterFullLoad() override;
  void appendSecondaryConfig(JsonObject dest) override;
  bool validateSecondaryConfig(const JsonObject &toBeValidated, JsonObject response) override;
  void storeSecondaryConfig(const JsonObject &toBeStored) override;
  bool applySchemaUpgradeStep(uint16_t currentVersion) override;

private:
  JsonDocument tmpCfg;
  PWMManager *chMgr;
  IOBase *Switches[SWITCH_MAX_SWITCHES] = {nullptr};
  static char _deviceStateBuffer[512];
  unsigned int configuredSwitches;

  void setupAlpacaRoutes();
  void validateSwitches(const JsonArray &switches, JsonObject response);
  int validateSwitchType(Type type, const JsonObject &singleSW);
  void checkIfRebootNeeded(int id, Type type, const JsonObject &singleSW,
                           JsonObject response);
  static constexpr size_t UID_LENGTH = 8;

  static void generateSwitchUid(char uid[UID_LENGTH + 1]);

  static bool validSwitchUid(const char* uid);

  static bool uidAlreadyUsed(JsonArray switches, const char* uid);

  bool uidAlreadyUsedInOldConfiguration(const char* uid, int exceptIndex) const;

  enum class SwitchCommandEnum : uint8_t {
    Unknown = 0,
    //methods
    Action,
    CanAsync,
    CancelAsync,
    CanWrite,
    CmdBlind,
    CmdBool,
    CmdString,
    Connect,
    Disconnect,
    GetSwitchState,
    GetSwitchDesc,
    GetSwitchName,
    GetSwitchValue,
    MaxSwitchValue,
    MinSwitchValue,
    SetSwitchAsyncState,
    SetSwitchAsyncValue,
    SetSwitchState,
    SetSwitchName,
    SetSwitchValue,
    StateChangeComplete,
    GetSwitchStep,
    //properties
    Connected,
    Connecting,
    Description,
    DeviceState,
    DriverInfo,  //just for alpaca
    DriverVersion, //just for alpaca
    InterfaceVersion,
    MaxSwitch,
    Name,
    SupportedActions,
    

  };

  SwitchCommandEnum parseUsbCommand(const char* cmd);     
  
  SwitchCommandEnum parseGetAlpacaCommand(const char* cmd);
  SwitchCommandEnum parsePutAlpacaCommand(const char* cmd);

  SwitchCommandEnum alpacaCmd = SwitchCommandEnum::Unknown;

  struct SwitchAlpacaParams {
    int id = -1;
    int value = -1;
    int state = -1;
  };

  SwitchAlpacaParams alP;

  void readNeedParameters(AsyncWebServerRequest* request, bool id=false, bool value=false, bool state=false);
  void handleAlpacaRequest(AsyncWebServerRequest* request);

  struct CmdNeeds {
      bool id;
      bool value;
      bool state;
  };

  static CmdNeeds needsFor(SwitchCommandEnum cmd){
    bool needId = false;
    bool needValue = false;
    bool needState = false;
    switch (cmd)
    {
      case SwitchCommandEnum::GetSwitchState:
      case SwitchCommandEnum::GetSwitchDesc:
      case SwitchCommandEnum::GetSwitchName:
      case SwitchCommandEnum::GetSwitchValue:
      case SwitchCommandEnum::MaxSwitchValue:
      case SwitchCommandEnum::MinSwitchValue:
      case SwitchCommandEnum::CanWrite:
      case SwitchCommandEnum::StateChangeComplete:
      case SwitchCommandEnum::GetSwitchStep:
      case SwitchCommandEnum::CanAsync:
      case SwitchCommandEnum::CancelAsync:
        needId = true;
      break;

      case SwitchCommandEnum::SetSwitchAsyncValue:
      case SwitchCommandEnum::SetSwitchValue:
        needId = true;
        needValue = true;
        break;


      case SwitchCommandEnum::SetSwitchAsyncState:
      case SwitchCommandEnum::SetSwitchState:
        needId = true;
        needState = true;
        break;    
    }
    return {needId,needValue,needState};
  }

  enum class Err : int16_t {
    Ok = 0,
    InvalidId,
    NotWritable,
    ValueBelowMin,
    ValueAboveMax,
    NotAsyncSwitch,
    NotImplemented,
  };

  enum class ResultTag : uint8_t { None, Bool, Int, String };

  struct CommandResult {
      Err         error;
      ResultTag   tag;
      bool        boolValue;
      int32_t     intValue;
      const char* stringValue;
  };

  CommandResult executeCommand(SwitchCommandEnum cmd,const CmdNeeds& n, int id, int value, bool state);

  static void formatSerialOutput(const CommandResult& r, Stream& out);
  static const char* errToken(Err e);
  String _fullName;
};

#endif
