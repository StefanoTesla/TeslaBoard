#include "../DomeModule.h"
#define LOG_TAG "Switch Executor"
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


DomeModule::CommandResult DomeModule::executeCommand(DomeCommandEnum cmd) {

    switch (cmd){


        case DomeCommandEnum::Action:
            return {Err::NotImplemented}; 

        case DomeCommandEnum::CmdBlind:
        case DomeCommandEnum::CmdBool:
        case DomeCommandEnum::CmdString:
        case DomeCommandEnum::SetSwitchName:
            return {Err::NotImplemented};

        case DomeCommandEnum::Connect:
            if(isEnable()){
                return {Err::Ok, ResultTag::Bool,true};
            } else {
                return {Err::Ok, ResultTag::Bool,false};
            }
        
        case DomeCommandEnum::Connecting:
            return {Err::Ok, ResultTag::Bool,false};

        case DomeCommandEnum::Connected:
            if(isEnable()){
                return {Err::Ok, ResultTag::Bool,true};
            } else {
                return {Err::Ok, ResultTag::Bool,false};
            }

        case DomeCommandEnum::Disconnect:
            return {Err::Ok, ResultTag::None};

        case DomeCommandEnum::Name:
            _fullName = getIdentifier() + " - " + Board.getIdentifier();
            return {Err::Ok, ResultTag::String,false,0,_fullName.c_str()};

        case DomeCommandEnum::Description:
            return {Err::Ok, ResultTag::String,false,0,DRIVER_DESCRIPTION};

        case DomeCommandEnum::DriverVersion:
            return {Err::Ok, ResultTag::String,false,0,DRIVER_VERSION};

        case DomeCommandEnum::DriverInfo:
            return {Err::Ok, ResultTag::String,false,0,DRIVER_INFO};

        case DomeCommandEnum::InterfaceVersion:
            return {Err::Ok, ResultTag::Int,false,INTERFACE_VERSION};

        case DomeCommandEnum::SupportedActions:
            return {Err::Ok, ResultTag::Actions,false,0,"",SUPPORTED_ACTIONS};
    
    }

return {Err::EndOfSwitch,ResultTag::None};

}