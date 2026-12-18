#include "../DomeModule.h"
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


static void swOk(Stream& out)                    { out.print("<DO:OK>"); }
static void swMsg(Stream& out, const char* m)  { out.printf("<DO:%s>", m); }
static void swBool(Stream& out, bool b)          { out.print(b ? "<DO:true>" : "<SW:false>"); }
static void swInt(Stream& out, long v)           { out.printf("<DO:%ld>", v); }
static void swStr(Stream& out, const char* s)    { out.printf("<DO:%s>", s); }
static void swErr(Stream& out, const char* code) { out.printf("<DO:ERR:%s>", code); }

void DomeModule::formatSerialOutput(const CommandResult& r, Stream& out) {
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

const char* DomeModule::serialErrToken(Err e) {
    switch (e) {
        case Err::Ok:             return "";

        case Err::MethodNotImplemented: return "NOT_IMPL_METHOD";
        case Err::PropertyNotImplemented: return "NOT_IMPL_PROP";
        case Err::UnknowError:    return "UNKWON";
        case Err::EndOfSwitch:    return "CMD_NOT_HANDLED";
        default:                  return "UNKNOW";
    }
}


DomeModule::DomeCommandEnum DomeModule::parseUsbCommand(const char* cmd) {
  switch (*cmd)
  {
  case 'A':
    if (strcmp(cmd, "ACTION") == 0)             return DomeCommandEnum::Action;
    break;
  case 'C':
    if (strcmp(cmd, "CMD_BLIND") == 0)          return DomeCommandEnum::CmdBlind;
    if (strcmp(cmd, "CMD_BOOL") == 0)           return DomeCommandEnum::CmdBool;
    if (strcmp(cmd, "CMD_STRING") == 0)         return DomeCommandEnum::CmdString;
    if (strcmp(cmd, "CONNECT") == 0)            return DomeCommandEnum::Connect;
    if (strcmp(cmd, "CONNECTING") == 0)         return DomeCommandEnum::Connecting;
    if (strcmp(cmd, "CONNECTED") == 0)          return DomeCommandEnum::Connected;
    break;
  
  case 'D':
    if (strcmp(cmd, "DEVICE_STATE") == 0)       return DomeCommandEnum::DeviceState;
    if (strcmp(cmd, "DESC") == 0)               return DomeCommandEnum::Description;
    if (strcmp(cmd, "DISCONNECT") == 0)         return DomeCommandEnum::Disconnect;
    break;

  case 'I':
    if (strcmp(cmd, "INT_VRS") == 0)            return DomeCommandEnum::InterfaceVersion;
    break;

  case 'N':
    if (strcmp(cmd, "NAME") == 0)               return DomeCommandEnum::Name;
    break;

  case 'S':
    if (strcmp(cmd, "SUP_ACTIONS") == 0)        return DomeCommandEnum::SupportedActions;
    break;
  
  }

  return DomeCommandEnum::Unknown;
}


void DomeModule::serialHandler(char* payload, Stream& out) {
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

    DomeCommandEnum command = DomeCommandEnum::Unknown;
    command = parseUsbCommand(cmd);
    /*
    If command is not listed return the error
    */
    if (command == DomeCommandEnum::Unknown) {
      swErr(out,"UNKNOW");
      return;
    }




    if(command == DomeCommandEnum::DeviceState){

      return;
    }
    

    CommandResult r = executeCommand(command);
    formatSerialOutput(r, out);
    return;
  }


#pragma endregion