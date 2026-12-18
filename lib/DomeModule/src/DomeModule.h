#ifndef DOME_H
#define DOME_H

#include <Arduino.h>
#include "Shutter/Shutter.h"
#include <ArduinoJson.h>
#include "esp_log.h"
#include <NVSManager.h>
#include <BaseModule.h>
#include "AlpacaModule.h"
#include "BoardModule.h"
extern BoardModule Board; 

#define DOME_SCHEMA_VERSION 1
#define DOME_SCHEMA_NAME "domecfg"


#undef DRIVER_VERSION
#undef DRIVER_DESCRIPTION
#undef DRIVER_INFO
#undef INTERFACE_VERSION
#undef ALPACA_SW_PREFIX
#define DRIVER_VERSION "4.0.1"
#define DRIVER_DESCRIPTION "Dome driver with reduced RAM usage"
#define DRIVER_INFO "Dome module handled by TeslaBoard"
#define INTERFACE_VERSION 3
#define ALPACA_SW_PREFIX "/api/v1/dome/0/"

class DomeModule : public BaseModule {
public:
    Shutter shutter;

    DomeModule() = default;
    bool isEnable();
    void loop();
    void serialHandler(char* payload, Stream& out);
    
protected:
    const char* schemaName() const override { return DOME_SCHEMA_NAME; }
    uint16_t schemaVersion() const override { return DOME_SCHEMA_VERSION; }
    const char* defaultIdentifier() const override { return "Dome"; }
    void initSecondaryData() override;
    void loadSecondaryData() override;
    void onAfterFullLoad() override;
    void appendSecondaryConfig(JsonObject dest) override;
    bool validateSecondaryConfig(const JsonObject &toBeValidated, JsonObject response) override;
    void storeSecondaryConfig(const JsonObject &toBeStored) override;
    bool applySchemaUpgradeStep(uint16_t currentVersion) override;

private:

#pragma region  Global Commands

    static const char* const SUPPORTED_ACTIONS[];

    enum class DomeCommandEnum : uint8_t {
        Unknown = 0,
        //methods
        AbortSlew,
        Action,
        CloseShutter,
        CmdBlind,
        CmdBool,
        CmdString,
        Connect,
        Disconnect,
        FindHome,
        OpenShutter,
        Park,
        SetPark,
        SlewToAltitude,
        SlewToAzimuth,
        SyncToAzimuth,
        //properties
        Altitude,
        AtHome,
        AtPark,
        Azimuth,
        CanFindHome,
        CanPark,
        CanSetAltitude,
        CanSetAzimuth,
        CanSetPark,
        CanSetShutter,
        CanSlave,
        CanSyncAzimuth,
        Connected,
        Connecting,
        Description,
        DeviceState,
        DriverInfo,  //just for alpaca
        DriverVersion, //just for alpaca
        InterfaceVersion,
        Name,
        ShutterStatus,
        Slaved,
        Slewing,
        SupportedActions,
    };


    enum class Err : int16_t {
        Ok = 0,
        MethodNotImplemented,
        PropertyNotImplemented,
        MethodNotImplemented,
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
    CommandResult executeCommand(DomeCommandEnum cmd);

    String _fullName;
#pragma endregion

#pragma region Serial Handler
  static const char* serialErrToken(Err e);

  static void formatSerialOutput(const CommandResult& r, Stream& out);

  DomeCommandEnum parseUsbCommand(const char* cmd);     
  

#pragma endregion

#pragma region Alpaca Handler
  DomeCommandEnum parseGetAlpacaCommand(const char* cmd);
  DomeCommandEnum parsePutAlpacaCommand(const char* cmd);

  void readNeedParameters(AsyncWebServerRequest* request);
  void handleAlpacaRequest(AsyncWebServerRequest* request);
  void formatAlpacaOutput(const CommandResult& r, JsonObject doc);

  static int alpacaErrNumber(Err e);
  static const char* alpacaErrMessage(Err e);
#pragma endregion
};

#endif