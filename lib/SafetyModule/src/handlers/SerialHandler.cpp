#include "../SafetyModule.h"
#define LOG_TAG "Safety Serial Handler"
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


static void swOk(Stream& out)                    { out.print("<SF:OK>"); }
static void swMsg(Stream& out, const char* m)  { out.printf("<SF:%s>", m); }
static void swBool(Stream& out, bool b)          { out.print(b ? "<SF:true>" : "<SF:false>"); }
static void swInt(Stream& out, long v)           { out.printf("<SF:%ld>", v); }
static void swStr(Stream& out, const char* s)    { out.printf("<SF:%s>", s); }
static void swErr(Stream& out, const char* code) { out.printf("<SF:ERR:%s>", code); }

void SafetyModule::formatSerialOutput(const CommandResult& r, Stream& out) {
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
        out.print("<SF:");
        if (r.actionsArray != nullptr) {
            for (int i = 0; r.actionsArray[i] != nullptr; i++) {
                if (i > 0) out.print(",");
                out.print(r.actionsArray[i]);
            }
        }
        out.print(">");
    }
}

const char* SafetyModule::serialErrToken(Err e) {
    switch (e) {
        case Err::Ok:                     return "";
        case Err::ActionNotImplemented:   return"ACTION_NOT_IMPL";
        case Err::NotImplemented:         return "NOT_IMPL_METHOD";
        case Err::UnknowError:            return "UNKWON";
        case Err::EndOfSwitch:            return "CMD_NOT_HANDLED";
        default:                          return "UNKNOW";
    }
}


SafetyModule::SafetyCommandEnum SafetyModule::parseUsbCommand(const char* cmd) {
  switch (*cmd)
  {
  case 'A':
    if (strcmp(cmd, "ACTION") == 0)             return SafetyCommandEnum::Action;
    break;
  case 'C':
    if (strcmp(cmd, "CMD_BLIND") == 0)          return SafetyCommandEnum::CmdBlind;
    if (strcmp(cmd, "CMD_BOOL") == 0)           return SafetyCommandEnum::CmdBool;
    if (strcmp(cmd, "CMD_STRING") == 0)         return SafetyCommandEnum::CmdString;
    if (strcmp(cmd, "CONNECT") == 0)            return SafetyCommandEnum::Connect;
    if (strcmp(cmd, "CONNECTING") == 0)         return SafetyCommandEnum::Connecting;
    if (strcmp(cmd, "CONNECTED") == 0)          return SafetyCommandEnum::Connected;
    break;
  
  case 'D':
    if (strcmp(cmd, "DEVICE_STATE") == 0)       return SafetyCommandEnum::DeviceState;
    if (strcmp(cmd, "DESC") == 0)               return SafetyCommandEnum::Description;
    if (strcmp(cmd, "DISCONNECT") == 0)         return SafetyCommandEnum::Disconnect;
    if (strcmp(cmd, "DRV_INFO") == 0)           return SafetyCommandEnum::DriverInfo;
    if (strcmp(cmd, "DRV_VERSION") == 0)        return SafetyCommandEnum::DriverVersion;
    break;

  case 'I':
    if (strcmp(cmd, "INT_VRS") == 0)            return SafetyCommandEnum::InterfaceVersion;
    if (strcmp(cmd, "IS_SAFE") == 0)            return SafetyCommandEnum::IsSafe;
    break;


  case 'N':
    if (strcmp(cmd, "NAME") == 0)               return SafetyCommandEnum::Name;
    break;

  case 'S':
    if (strcmp(cmd, "SUP_ACTIONS") == 0)        return SafetyCommandEnum::SupportedActions;
    break;
  
  }

  return SafetyCommandEnum::Unknown;
}


void SafetyModule::serialHandler(char* payload, Stream& out) {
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

    SafetyCommandEnum command = SafetyCommandEnum::Unknown;
    command = parseUsbCommand(cmd);
    /*
    If command is not listed return the error
    */
    if (command == SafetyCommandEnum::Unknown) {
      swErr(out,"UNKNOW");
      return;
    }

    CmdNeeds need = needsFor(command);

    if(command == SafetyCommandEnum::DeviceState){
      out.print("<SF:");
      if(isSafe()){
        out.print("SAFE");
      }
      out.print(">");
      return;
    }
    

    CommandResult r = executeCommand(command,need);
    formatSerialOutput(r, out);
    return;
  }


#pragma endregion