#include "../CoverCalibratorModule.h"
#define LOG_TAG "Cover Calibrator Executor"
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


CoverCalibratorModule::CommandResult CoverCalibratorModule::executeCommand(CoverCalCommandEnum cmd, const CmdNeeds& n, int brightness) {

    if(n.brightness){
        if(brightness > calibrator.getMaxBrightness()){
            return {Err::BrightnessAboveMax, ResultTag::None};
        }
        if(brightness < 0){
            return {Err::BrightnessBelowMin, ResultTag::None};
        }
    }

    int ret = 0;


    switch (cmd){

        case CoverCalCommandEnum::Action:
            return {Err::MethodNotImplemented};

        case CoverCalCommandEnum::CalibratorOff:
            if(!calibrator.isEnable()){ return {Err::CalibratorNotEnable}; }
            calibrator.shutDown();
            return {Err::Ok, ResultTag::None};

        case CoverCalCommandEnum::CalibratorOn:
            if(!calibrator.isEnable()){ return {Err::CalibratorNotEnable}; }
            calibrator.setBrightness(brightness);
            return {Err::Ok, ResultTag::None};

        case CoverCalCommandEnum::CloseCover:
            if(!cover.isEnable()){ return {Err::CoverNotEnable}; }
            if(cover.isMoving()){ return {Err::CoverIsMoving}; }
            cover.close();
            return {Err::Ok, ResultTag::None};

        case CoverCalCommandEnum::CmdBlind:
        case CoverCalCommandEnum::CmdBool:
        case CoverCalCommandEnum::CmdString:
            return {Err::MethodNotImplemented};

        case CoverCalCommandEnum::Connect:
            if(isEnable()){
                return {Err::Ok, ResultTag::Bool,true};
            } else {
                return {Err::Ok, ResultTag::Bool,false};
            }

        case CoverCalCommandEnum::Disconnect:
            return {Err::Ok, ResultTag::None};

        case CoverCalCommandEnum::HaltCover:
            if(!cover.isEnable()){ return {Err::CoverNotEnable}; }
            cover.halt();
            return {Err::Ok, ResultTag::None};

        case CoverCalCommandEnum::OpenCover:
            if(!cover.isEnable()){ return {Err::CoverNotEnable}; }
            if(cover.isMoving()){ return {Err::CoverIsMoving}; }
            cover.open();
            return {Err::Ok, ResultTag::None};

        case CoverCalCommandEnum::Brightness:
            if(!calibrator.isEnable()){ return {Err::CalibratorNotEnable}; }
            return {Err::Ok, ResultTag::Int,false,calibrator.getBrightness()};

        case CoverCalCommandEnum::CalibratorChanging:
            if(!calibrator.isEnable()){ return {Err::CalibratorNotEnable}; }
            return {Err::Ok, ResultTag::Bool,false};

        case CoverCalCommandEnum::CalibratorState:
            return {Err::Ok, ResultTag::Int,false,calibrator.getStatus()};

        case CoverCalCommandEnum::Connected:
            if(isEnable()){
                return {Err::Ok, ResultTag::Bool,true};
            } else {
                return {Err::Ok, ResultTag::Bool,false};
            }

        case CoverCalCommandEnum::Connecting:
            return {Err::Ok, ResultTag::Bool,false};

        case CoverCalCommandEnum::CoverMoving:
            if(!cover.isEnable()){ return {Err::Ok, ResultTag::Bool,false}; }
            return {Err::Ok, ResultTag::Bool,cover.isMoving()};

        case CoverCalCommandEnum::CoverState:
            return {Err::Ok, ResultTag::Int,false,cover.getStatus()};

        case CoverCalCommandEnum::Description:
            return {Err::Ok, ResultTag::String,false,0,DRIVER_DESCRIPTION};

        case CoverCalCommandEnum::DriverInfo:
            return {Err::Ok, ResultTag::String,false,0,DRIVER_INFO};

        case CoverCalCommandEnum::DriverVersion:
            return {Err::Ok, ResultTag::String,false,0,DRIVER_VERSION};

        case CoverCalCommandEnum::InterfaceVersion:
            return {Err::Ok, ResultTag::Int,false,INTERFACE_VERSION};

        case CoverCalCommandEnum::MaxBrightness:
            if(!calibrator.isEnable()){ return {Err::CalibratorNotEnable}; }
            return {Err::Ok, ResultTag::Int,false,calibrator.getMaxBrightness()};

        case CoverCalCommandEnum::Name:
            _fullName = getIdentifier() + " - " + Board.getIdentifier();
            return {Err::Ok, ResultTag::String,false,0,_fullName.c_str()};

        case CoverCalCommandEnum::SupportedActions:
            return {Err::Ok, ResultTag::Actions,false,0,"",SUPPORTED_ACTIONS};

    }

return {Err::EndOfSwitch,ResultTag::None};

}