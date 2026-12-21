#include "../SwitchModule.h"
#define LOG_TAG "Switch Serial Handler"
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


static void swOk(Stream& out)                    { out.print("<SW:OK>"); }
static void swMsg(Stream& out, const char* m)  { out.printf("<SW:%s>", m); }
static void swBool(Stream& out, bool b)          { out.print(b ? "<SW:true>" : "<SW:false>"); }
static void swInt(Stream& out, long v)           { out.printf("<SW:%ld>", v); }
static void swStr(Stream& out, const char* s)    { out.printf("<SW:%s>", s); }
static void swErr(Stream& out, const char* code) { out.printf("<SW:ERR:%s>", code); }

void SwitchModule::formatSerialOutput(const CommandResult& r, Stream& out) {
    if (r.error != Err::Ok) {
        swErr(out, serialErrToken(r.error));
        return;
    }
    switch (r.tag) {
      case ResultTag::None:
        swOk(out);
        break;
      
      case ResultTag::Bool:
        swBool(out, r.boolValue);
        break;
      
      case ResultTag::Int:
        swInt(out, r.intValue);
        break;
      
      case ResultTag::String:
        swStr(out, r.stringValue);
        break;
      
      case ResultTag::Actions:
        out.print("<SW:");
        if (r.actionsArray != nullptr) {
            for (int i = 0; r.actionsArray[i] != nullptr; i++) {
                if (i > 0) out.print(",");
                out.print(r.actionsArray[i]);
            }
        }
        out.print(">");
    }
}

const char* SwitchModule::serialErrToken(Err e) {
    switch (e) {
        case Err::Ok:             return "";
        case Err::InvalidId:      return "INVALID_ID";
        case Err::NotWritable:    return "NOT_WRITABLE";
        case Err::ValueBelowMin:  return "VALUE_UNDER_MIN";
        case Err::ValueAboveMax:  return "VALUE_ABOVE_MAX";
        case Err::NotAsyncSwitch: return "NOT_ASYNC_SWITCH";
        case Err::NotImplemented: return "NOT_IMPL_METHOD";
        case Err::UnknowError:    return "UNKWON";
        case Err::EndOfSwitch:    return "CMD_NOT_HANDLED";
        default:                  return "UNKNOW";
    }
}

char SwitchModule::_deviceStateBuffer[512];

SwitchModule::SwitchCommandEnum SwitchModule::parseUsbCommand(const char* cmd) {
  switch (*cmd)
  {
  case 'A':
    if (strcmp(cmd, "ACTION") == 0)             return SwitchCommandEnum::Action;
    break;
  case 'C':
    if (strcmp(cmd, "CAN_ASYNC") == 0)          return SwitchCommandEnum::CanAsync;
    if (strcmp(cmd, "CANC_ASYNC") == 0)         return SwitchCommandEnum::CancelAsync;
    if (strcmp(cmd, "CAN_WRITE") == 0)          return SwitchCommandEnum::CanWrite;
    if (strcmp(cmd, "CMD_BLIND") == 0)          return SwitchCommandEnum::CmdBlind;
    if (strcmp(cmd, "CMD_BOOL") == 0)           return SwitchCommandEnum::CmdBool;
    if (strcmp(cmd, "CMD_STRING") == 0)         return SwitchCommandEnum::CmdString;
    if (strcmp(cmd, "CONNECT") == 0)            return SwitchCommandEnum::Connect;
    if (strcmp(cmd, "CONNECTING") == 0)         return SwitchCommandEnum::Connecting;
    if (strcmp(cmd, "CONNECTED") == 0)          return SwitchCommandEnum::Connected;
    break;
  
  case 'D':
    if (strcmp(cmd, "DEVICE_STATE") == 0)       return SwitchCommandEnum::DeviceState;
    if (strcmp(cmd, "DESC") == 0)               return SwitchCommandEnum::Description;
    if (strcmp(cmd, "DISCONNECT") == 0)         return SwitchCommandEnum::Disconnect;
    if (strcmp(cmd, "DRV_INFO") == 0)           return SwitchCommandEnum::DriverInfo;
    if (strcmp(cmd, "DRV_VERSION") == 0)        return SwitchCommandEnum::DriverVersion;
    break;

  case 'I':
    if (strcmp(cmd, "INT_VRS") == 0)            return SwitchCommandEnum::InterfaceVersion;
    break;

  case 'G':
    if (strcmp(cmd, "GET_SWITCH_VALUE") == 0)   return SwitchCommandEnum::GetSwitchValue;
    if (strcmp(cmd, "GET_SWITCH_DESC") == 0)    return SwitchCommandEnum::GetSwitchDescription;
    if (strcmp(cmd, "GET_SWITCH_NAME") == 0)    return SwitchCommandEnum::GetSwitchName;
    if (strcmp(cmd, "GET_SWITCH_MAX") == 0)     return SwitchCommandEnum::MaxSwitchValue;
    if (strcmp(cmd, "GET_SWITCH_MIN") == 0)     return SwitchCommandEnum::MinSwitchValue;
    break;

  case 'M':
    if (strcmp(cmd, "MAX_SWITCH") == 0)         return SwitchCommandEnum::MaxSwitch;
    break;

  case 'N':
    if (strcmp(cmd, "NAME") == 0)               return SwitchCommandEnum::Name;
    break;

  case 'S':
    if (strcmp(cmd, "SET_VALUE") == 0)          return SwitchCommandEnum::SetSwitchValue;
    if (strcmp(cmd, "SET") == 0)                return SwitchCommandEnum::SetSwitch;
    if (strcmp(cmd, "SET_ASYNC") == 0)          return SwitchCommandEnum::SetAsync;
    if (strcmp(cmd, "SET_ASYNC_VAL") == 0)      return SwitchCommandEnum::SetAsyncValue;
    if (strcmp(cmd, "STEP") == 0)               return SwitchCommandEnum::SwitchStep;
    if (strcmp(cmd, "STATE_CHANGE_OK") == 0)    return SwitchCommandEnum::StateChangeComplete;
    if (strcmp(cmd, "SET_NAME") == 0)           return SwitchCommandEnum::SetSwitchName;
    if (strcmp(cmd, "SUP_ACTIONS") == 0)        return SwitchCommandEnum::SupportedActions;
    break;
  
  }

  return SwitchCommandEnum::Unknown;
}


void SwitchModule::serialHandler(char* payload, Stream& out) {
    char* stateStr =nullptr;
    char* valueStr =nullptr;
    char* saveptr = nullptr;
    char* cmd = strtok_r(payload, ":", &saveptr);

    if (cmd == nullptr) {
      swErr(out,"NULLPTR");
      return;
    }

    if(!isEnable()){
      swErr(out,"NOT_ENABLE");
      return;
    }

    SwitchCommandEnum command = SwitchCommandEnum::Unknown;
    command = parseUsbCommand(cmd);
    /*
    If command is not listed return the error
    */
    if (command == SwitchCommandEnum::Unknown) {
      swErr(out,"UNKNOW");
      return;
    }

    CmdNeeds need = needsFor(command);

    int id = -1;
    int value = 0;
    int state = -1;


    if(command == SwitchCommandEnum::DeviceState){
      _deviceStateBuffer[0] = '\0'; 
      int offset = 0;
      const int BUFFER_SIZE = sizeof(_deviceStateBuffer);
    
      int numSwitches = getConfiguredSwitch(); 
    
      for (int i = 0; i < numSwitches; i++) {

        if (Switches[i] == nullptr) continue;

        int value = Switches[i]->status();
        bool state = (value != 0);
        
        // StateChangeComplete: true se NON è in movimento
        bool complete = true;
        if (Switches[i]->getType() == Type::Servo) {
            complete = (getServoIsMoving(i) == 0);  // 0 = fermo → completo
        }
        
        bool writable = (isWritable(i) == 1);
        bool canAsync = writable && (Switches[i]->getType() == Type::Servo);
        
        // Scrive nel buffer in modo sicuro
        offset += snprintf(_deviceStateBuffer + offset,
                          BUFFER_SIZE - offset,
                          "%d,%d,%d,%d,%d",
                          value,
                          state ? 1 : 0,
                          complete ? 1 : 0,
                          writable ? 1 : 0,
                          canAsync ? 1 : 0);
        
        if (i < numSwitches - 1) {
          offset += snprintf(_deviceStateBuffer + offset, BUFFER_SIZE - offset, ";");
        }
      }
      // Invia la risposta
      swStr(out,_deviceStateBuffer);
      return;
    }
    
    if(need.id){
      LOGE("Need id");
      char* chStr = strtok_r(nullptr, ":", &saveptr);

        if (chStr == nullptr || *chStr == '\0') {
            swErr(out,"INVALID_SW_ID");
            return;
        }

        /* convert with error checking */
        char* endPtr = nullptr;
        long val = strtol(chStr, &endPtr, 10);

        /* must be a pure integer, no trailing chars */
        if (*endPtr != '\0') {
            swErr(out,"INVALID_SW_ID");
            return;
        }

        id = static_cast<int>(val);
        
        LOGE("Id given is %d",value);
    }

    if(need.value && need.state){
      swErr(out,"IM_AN_IDIOT");
      return;
    }
    if(need.value){
        LOGE("Need value");
        valueStr = strtok_r(nullptr, ":", &saveptr);
        if (valueStr == nullptr || *valueStr == '\0') {
          swErr(out,"VALUE_NULLPTR");
          return;
        }
        char* endPtr = nullptr;
        long val = strtol(valueStr, &endPtr, 10);

        if (*endPtr != '\0') {
          swErr(out,"VALUE_MALFORMED");
          return;
        }
        value = static_cast<int>(val);
        LOGE("Value given is %d",value);
    }

    if(need.state){
        LOGE("Need state");
        stateStr = strtok_r(nullptr, ":", &saveptr);
        if (stateStr == nullptr) {
          swErr(out,"STATE_NULLPTR");
          return;
        }
        if(strcasecmp(stateStr,"true")==0){
          state= 1;
          LOGE("State is true");
        } else if(strcasecmp(stateStr,"false") == 0){
          state = 0;
        } else {
          LOGE("State is false");
          swErr(out,"STATE_MALFORMED");
          return;
        }
      
    }

    CommandResult r = executeCommand(command,need, id, value, state);
    formatSerialOutput(r, out);
    return;
  }


#pragma endregion