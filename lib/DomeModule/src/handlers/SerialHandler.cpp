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
static void swBool(Stream& out, bool b)          { out.print(b ? "<DO:true>" : "<DO:false>"); }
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
        out.print("<DO:");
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
        case Err::Ok:                     return "";
        case Err::ShutterAlreadyMoving:   return "SH_MOVING";
        case Err::MethodNotImplemented:   return "NOT_IMPL_METHOD";
        case Err::PropertyNotImplemented: return "NOT_IMPL_PROP";
        case Err::UnknowError:            return "UNKWON";
        case Err::EndOfSwitch:            return "CMD_NOT_HANDLED";
        default:                          return "UNKNOW";
    }
}


DomeModule::DomeCommandEnum DomeModule::parseUsbCommand(const char* cmd) {
  switch (*cmd)
  {
  case 'A':
    if (strcmp(cmd, "ABORT") == 0)              return DomeCommandEnum::AbortSlew;
    if (strcmp(cmd, "ALTITUDE") == 0)           return DomeCommandEnum::Altitude;
    if (strcmp(cmd, "AZIMUTH") == 0)            return DomeCommandEnum::Azimuth;
    if (strcmp(cmd, "AT_HOME") == 0)            return DomeCommandEnum::AtHome;
    if (strcmp(cmd, "AT_PARK") == 0)            return DomeCommandEnum::AtPark;
    if (strcmp(cmd, "ACTION") == 0)             return DomeCommandEnum::Action;
    break;
  case 'C':
    if (strcmp(cmd, "CLOSE_SH") == 0)           return DomeCommandEnum::CloseShutter;
    if (strcmp(cmd, "CAN_SET_SH") == 0)         return DomeCommandEnum::CanSetShutter;
    if (strcmp(cmd, "CAN_HOME") == 0)           return DomeCommandEnum::CanFindHome;
    if (strcmp(cmd, "CAN_PARK") == 0)           return DomeCommandEnum::CanPark;
    if (strcmp(cmd, "CAN_SET_AZI") == 0)        return DomeCommandEnum::CanSetAzimuth;
    if (strcmp(cmd, "CAN_SET_ALT") == 0)        return DomeCommandEnum::CanSetAltitude;
    if (strcmp(cmd, "CAN_SET_PARK") == 0)       return DomeCommandEnum::CanSetPark;
    if (strcmp(cmd, "CAN_SLAVE") == 0)          return DomeCommandEnum::CanSlave;
    if (strcmp(cmd, "CAN_SYNC_AZI") == 0)       return DomeCommandEnum::CanSyncAzimuth;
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
    if (strcmp(cmd, "DRV_INFO") == 0)           return DomeCommandEnum::DriverInfo;
    if (strcmp(cmd, "DRV_VERSION") == 0)        return DomeCommandEnum::DriverVersion;
    break;

  case 'F':
    if (strcmp(cmd, "FIND_HOME") == 0)          return DomeCommandEnum::FindHome;
    break;
  case 'G':
    if (strcmp(cmd, "GET_SLAVED") == 0)         return DomeCommandEnum::SlavedGet;
    break;

  case 'I':
    if (strcmp(cmd, "INT_VRS") == 0)            return DomeCommandEnum::InterfaceVersion;
    break;

  case 'N':
    if (strcmp(cmd, "NAME") == 0)               return DomeCommandEnum::Name;
    break;

  case 'O':
    if (strcmp(cmd, "OPEN_SH") == 0)            return DomeCommandEnum::OpenShutter;
    break;
  case 'S':
    if (strcmp(cmd, "SH_STATUS") == 0)          return DomeCommandEnum::ShutterStatus;
    if (strcmp(cmd, "SET_PARK") == 0)           return DomeCommandEnum::SetPark;
    if (strcmp(cmd, "SLEW_ALTI") == 0)          return DomeCommandEnum::SlewToAltitude;
    if (strcmp(cmd, "SLEW_AZI") == 0)           return DomeCommandEnum::SlewToAzimuth;
    if (strcmp(cmd, "SYNC_AZI") == 0)           return DomeCommandEnum::SyncToAzimuth;
    if (strcmp(cmd, "SET_SLAVED") == 0)         return DomeCommandEnum::SlavedSet;
    if (strcmp(cmd, "SLEWING") == 0)            return DomeCommandEnum::Slewing;
    if (strcmp(cmd, "SUP_ACTIONS") == 0)        return DomeCommandEnum::SupportedActions;
    break;

  case 'P':
    if (strcmp(cmd, "PARK") == 0)               return DomeCommandEnum::Park;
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


    // Device state, since only R.O.R the slewing is only the shutter moving, rebuild this info from driver directly
    if(command == DomeCommandEnum::DeviceState){
      out.print("<DO:");
      out.print(shutter.getStatus());
      out.print(">");
      return;
    }
    

    CommandResult r = executeCommand(command);
    formatSerialOutput(r, out);
    return;
  }


#pragma endregion