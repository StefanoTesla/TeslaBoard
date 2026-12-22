#include "../CoverCalibratorModule.h"
#define LOG_TAG "CoverCalibrator Serial Handler"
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


static void swOk(Stream& out)                    { out.print("<CC:OK>"); }
static void swMsg(Stream& out, const char* m)  { out.printf("<CC:%s>", m); }
static void swBool(Stream& out, bool b)          { out.print(b ? "<CC:true>" : "<CC:false>"); }
static void swInt(Stream& out, long v)           { out.printf("<CC:%ld>", v); }
static void swStr(Stream& out, const char* s)    { out.printf("<CC:%s>", s); }
static void swErr(Stream& out, const char* code) { out.printf("<CC:ERR:%s>", code); }

void CoverCalibratorModule::formatSerialOutput(const CommandResult& r, Stream& out) {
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
        out.print("<CC:");
        if (r.actionsArray != nullptr) {
            for (int i = 0; r.actionsArray[i] != nullptr; i++) {
                if (i > 0) out.print(",");
                out.print(r.actionsArray[i]);
            }
        }
        out.print(">");
    }
}

const char* CoverCalibratorModule::serialErrToken(Err e) {
    switch (e) {
        case Err::Ok:                     return "";
        case Err::CalibratorNotEnable:    return "CAL_NOT_ENABLE";  
        case Err::BrightnessBelowMin:     return "BRI_UNDER_MIN";
        case Err::BrightnessAboveMax:     return "BRI_ABOVE_MAX";
        case Err::CoverNotEnable:         return "COV_NOT_ENABLE";
        case Err::CoverIsMoving:          return "COV_IS_MOVING";
        case Err::MethodNotImplemented:   return "NOT_IMPL_METHOD";
        case Err::UnknowError:            return "UNKWON";
        case Err::EndOfSwitch:            return "CMD_NOT_HANDLED";
        default:                          return "UNKNOW";
    }
}

CoverCalibratorModule::CoverCalCommandEnum CoverCalibratorModule::parseUsbCommand(const char* cmd) {
  switch (*cmd)
  {
  case 'A':
    if (strcmp(cmd, "ACTION") == 0)             return CoverCalCommandEnum::Action;
    break;
  case 'C':
    
    if (strcmp(cmd, "COV_STATE") == 0)          return CoverCalCommandEnum::CoverState;
    if (strcmp(cmd, "COV_MOVING") == 0)         return CoverCalCommandEnum::CoverMoving;
    if (strcmp(cmd, "COV_OPEN") == 0)           return CoverCalCommandEnum::OpenCover;
    if (strcmp(cmd, "COV_CLOSE") == 0)          return CoverCalCommandEnum::CloseCover;
    if (strcmp(cmd, "COV_HALT") == 0)           return CoverCalCommandEnum::HaltCover;
    if (strcmp(cmd, "CMD_BLIND") == 0)          return CoverCalCommandEnum::CmdBlind;
    if (strcmp(cmd, "CMD_BOOL") == 0)           return CoverCalCommandEnum::CmdBool;
    if (strcmp(cmd, "CMD_STRING") == 0)         return CoverCalCommandEnum::CmdString;
    if (strcmp(cmd, "CONNECT") == 0)            return CoverCalCommandEnum::Connect;
    if (strcmp(cmd, "CONNECTING") == 0)         return CoverCalCommandEnum::Connecting;
    if (strcmp(cmd, "CONNECTED") == 0)          return CoverCalCommandEnum::Connected;
    break;

  case 'F':
    if (strcmp(cmd, "FLA_STATE") == 0)          return CoverCalCommandEnum::CalibratorState;
    if (strcmp(cmd, "FLA_BRI") == 0)            return CoverCalCommandEnum::Brightness;
    if (strcmp(cmd, "FLA_MAX_BRI") == 0)        return CoverCalCommandEnum::MaxBrightness;
    if (strcmp(cmd, "FLA_CHANGING") == 0)       return CoverCalCommandEnum::CalibratorChanging;
    if (strcmp(cmd, "FLA_OFF") == 0)            return CoverCalCommandEnum::CalibratorOff;
    if (strcmp(cmd, "FLA_ON") == 0)             return CoverCalCommandEnum::CalibratorOn;
    break;
  case 'D':
    if (strcmp(cmd, "DEVICE_STATE") == 0)       return CoverCalCommandEnum::DeviceState;
    if (strcmp(cmd, "DESC") == 0)               return CoverCalCommandEnum::Description;
    if (strcmp(cmd, "DISCONNECT") == 0)         return CoverCalCommandEnum::Disconnect;
    if (strcmp(cmd, "DRV_INFO") == 0)           return CoverCalCommandEnum::DriverInfo;
    if (strcmp(cmd, "DRV_VERSION") == 0)        return CoverCalCommandEnum::DriverVersion;
    break;

  case 'I':
    if (strcmp(cmd, "INT_VRS") == 0)            return CoverCalCommandEnum::InterfaceVersion;
    break;

  case 'M':
    if (strcmp(cmd, "MAX_BRI") == 0)         return CoverCalCommandEnum::MaxBrightness;
    break;

  case 'N':
    if (strcmp(cmd, "NAME") == 0)               return CoverCalCommandEnum::Name;
    break;

  case 'S':
    if (strcmp(cmd, "SUP_ACTIONS") == 0)        return CoverCalCommandEnum::SupportedActions;
    break;
  
  }

  return CoverCalCommandEnum::Unknown;
}


void CoverCalibratorModule::serialHandler(char* payload, Stream& out) {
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

    CoverCalCommandEnum command = CoverCalCommandEnum::Unknown;
    command = parseUsbCommand(cmd);
    /*
    If command is not listed return the error
    */
    if (command == CoverCalCommandEnum::Unknown) {
      swErr(out,"UNKNOW");
      return;
    }

    CmdNeeds need = needsFor(command);

    int brightness = 0;


    //<CC:calibState:calibBrightness#CoverState>
    //moving value calculated from cover state by driver
    if(command == CoverCalCommandEnum::DeviceState){
      out.print("<CC:");

      out.print(calibrator.getStatus());
      if(calibrator.isEnable()){
        out.print(":");
        out.print(calibrator.getBrightness());
      }
      out.print("#");
      out.print(cover.getStatus());
      out.print(">");
      return;
    }
    
    if(need.action){
    }

    if(need.brightness){
        LOGE("Need brightness");
        valueStr = strtok_r(nullptr, ":", &saveptr);
        if (valueStr == nullptr || *valueStr == '\0') {
          swErr(out,"VALUE_NULLPTR");
          return;
        }
        char* endPtr = nullptr;
        long val = strtol(valueStr, &endPtr, 10);

        if (*endPtr != '\0') {
          swErr(out,"BRI_MALFORMED");
          return;
        }
        brightness = static_cast<int>(val);
        LOGE("Value given is %d",brightness);
    }


    CommandResult r = executeCommand(command,need, brightness);
    formatSerialOutput(r, out);
    return;
  }


#pragma endregion