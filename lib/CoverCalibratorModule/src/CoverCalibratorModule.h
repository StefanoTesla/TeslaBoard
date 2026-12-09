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

#define COVERC_SCHEMA_VERSION 1
#define COVERC_SCHEMA_NAME "cccfg"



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
    bool handlePacket(char* payload, Stream& out);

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

    enum class CCCommandEnum : uint8_t {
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
        Brightness,
        MaxBrightness,
        CalibratorChanging,
        CalibratorState,
        CalibratorOff,
        CalibratorOn, 
        CoverMoving,
        CoverState,
        CloseCover,
        OpenCover,
        HaltCover,
        DriverVersion,
        DriverInfo
  };

  CCCommandEnum parseUsbCommand(const char* cmd);  
  CCCommandEnum parseGetAlpacaCommand(const char* cmd);
  CCCommandEnum parsePutAlpacaCommand(const char* cmd);

  CCCommandEnum alpacaCmd = CCCommandEnum::Unknown;

  struct CCAlpacaParams {
    int brightness = -1;
  };

  CCAlpacaParams alP;

  void readNeedParameters(AsyncWebServerRequest* request, bool brightness=true);
  void handleAlpacaRequest(AsyncWebServerRequest* request);

};

#endif


