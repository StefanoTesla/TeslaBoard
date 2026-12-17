#include "../SafetyModule.h"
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


SafetyModule::CommandResult SafetyModule::executeCommand(SafetyCommandEnum cmd, const CmdNeeds& n) {
    //Validation
    
    int ret = 0;
    bool async = false;

    switch (cmd){

        case SafetyCommandEnum::IsSafe:
            return {Err::Ok, ResultTag::Bool,isSafe()};


        case SafetyCommandEnum::Action:
            return {Err::ActionNotImplemented,ResultTag::None};

        case SafetyCommandEnum::CmdBlind:
        case SafetyCommandEnum::CmdBool:
        case SafetyCommandEnum::CmdString:
            return {Err::NotImplemented};

        case SafetyCommandEnum::Connect:
            if(isEnable()){
                return {Err::Ok, ResultTag::Bool,true};
            } else {
                return {Err::Ok, ResultTag::Bool,false};
            }
        
        case SafetyCommandEnum::Connecting:
            return {Err::Ok, ResultTag::Bool,false};

        case SafetyCommandEnum::Connected:
            if(isEnable()){
                return {Err::Ok, ResultTag::Bool,true};
            } else {
                return {Err::Ok, ResultTag::Bool,false};
            }

        case SafetyCommandEnum::Disconnect:
            return {Err::Ok, ResultTag::None};

        case SafetyCommandEnum::Name:
            _fullName = getIdentifier() + " - " + Board.getIdentifier();
            return {Err::Ok, ResultTag::String,false,0,_fullName.c_str()};

        case SafetyCommandEnum::Description:
            return {Err::Ok, ResultTag::String,false,0,DRIVER_DESCRIPTION};

        case SafetyCommandEnum::DriverVersion:
            return {Err::Ok, ResultTag::String,false,0,DRIVER_VERSION};

        case SafetyCommandEnum::DriverInfo:
            return {Err::Ok, ResultTag::String,false,0,DRIVER_INFO};

        case SafetyCommandEnum::InterfaceVersion:
            return {Err::Ok, ResultTag::Int,false,INTERFACE_VERSION};

        case SafetyCommandEnum::SupportedActions:
            return {Err::Ok, ResultTag::Actions,false,0,"",SUPPORTED_ACTIONS};

    }

return {Err::EndOfSwitch,ResultTag::None};

}