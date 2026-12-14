#include "../SwitchModule.h"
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


SwitchModule::CommandResult SwitchModule::executeCommand(SwitchCommandEnum cmd, const CmdNeeds& n, int id, int value, bool state) {
    //Validation

    if (n.id && isValidID(id) != 1) {
        return { Err::InvalidId, ResultTag::None };
    }

    if(n.value || n.state){
        if(isWritable(id) != 1){
            return {Err::NotWritable, ResultTag::None};
        }
    }

    if(n.value){
        if(value > Switches[id]->getMax()){
            return {Err::ValueAboveMax, ResultTag::None};
        }
        if(value < Switches[id]->getMin()){
            return {Err::ValueBelowMin, ResultTag::None};
        }
    }
    
    bool async = false;

    switch (cmd){

        case SwitchCommandEnum::MaxSwitch:
            return {Err::Ok, ResultTag::Int, false, getConfiguredSwitch()};

        case SwitchCommandEnum::Action:
        case SwitchCommandEnum::CmdBlind:
        case SwitchCommandEnum::CmdBool:
        case SwitchCommandEnum::CmdString:
        case SwitchCommandEnum::SetSwitchName:
            return {Err::NotImplemented};

        case SwitchCommandEnum::Name:
            _fullName = getIdentifier() + " - " + Board.getIdentifier();
            return {Err::Ok, ResultTag::String,false,0,_fullName.c_str()};
        case SwitchCommandEnum::Description:
            return {Err::Ok, ResultTag::String,false,0,DRIVER_DESCRIPTION};

        case SwitchCommandEnum::DriverVersion:
            return {Err::Ok, ResultTag::String,false,0,DRIVER_VERSION};

        case SwitchCommandEnum::DriverInfo:
            return {Err::Ok, ResultTag::String,false,0,DRIVER_INFO};

        case SwitchCommandEnum::InterfaceVersion:
            return {Err::Ok, ResultTag::Int,false,INTERFACE_VERSION};

        case SwitchCommandEnum::SupportedActions:
            return {Err::Ok, ResultTag::String,false,0,""};

        case SwitchCommandEnum::CanAsync:
            return {Err::Ok, ResultTag::Bool,Switches[id]->getType() == Type::Servo};
        case SwitchCommandEnum::CanWrite:
            return {Err::Ok, ResultTag::Bool,isWritable(id) == 1};

        case SwitchCommandEnum::GetSwitchName:
            return {Err::Ok, ResultTag::String,false,0,Switches[id]->getName()};
        case SwitchCommandEnum::GetSwitchDesc:
            return {Err::Ok, ResultTag::String,false,0,Switches[id]->getDescription()};
        case SwitchCommandEnum::MaxSwitchValue:
            return {Err::Ok,ResultTag::Int,false,Switches[id]->getMax()};
        case SwitchCommandEnum::MinSwitchValue:
            return {Err::Ok,ResultTag::Int,false,Switches[id]->getMin()};
        case SwitchCommandEnum::GetSwitchStep:
            return {Err::Ok,ResultTag::Int,false,1};
        case SwitchCommandEnum::GetSwitchState:
            return {Err::Ok, ResultTag::Bool,Switches[id]->status() > 0};
        case SwitchCommandEnum::GetSwitchValue:
            return {Err::Ok,ResultTag::Int,false,Switches[id]->status()};
        case SwitchCommandEnum::CancelAsync:
            {
                if(Switches[id]->getType() != Type::Servo){
                    return {Err::NotAsyncSwitch,ResultTag::None};
                }
                ServoOutput *servo = static_cast<ServoOutput *>(Switches[id]);
                servo->halt();
                return {Err::Ok,ResultTag::None};
            }

        case SwitchCommandEnum::StateChangeComplete:
            if(Switches[id]->getType() != Type::Servo){
                return {Err::Ok,ResultTag::Bool,true};
            } else {
               return {Err::Ok,ResultTag::Bool,getServoIsMoving(id) == 0}; 
            }

        case SwitchCommandEnum::SetSwitchAsyncState:
        case SwitchCommandEnum::SetSwitchAsyncValue:
            if (getType(id) != Type::Servo) return {Err::NotAsyncSwitch, ResultTag::None};
            async = true;
            LOGE("Asyn functionality requested");
        case SwitchCommandEnum::SetSwitchValue:      
        case SwitchCommandEnum::SetSwitchState:
            if(n.state){
                if(state){
                    value = state ? Switches[id]->getMax() : Switches[id]->getMin();
                }  
            }
        
            if(async){
                setServoPositionAsync(id, value);
            } else {
                setSwitchValue(id, value);
            }

            return {Err::Ok,ResultTag::None};

    }


}