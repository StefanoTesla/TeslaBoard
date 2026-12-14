#include "../SwitchModule.h"



void SwitchModule::readNeedParameters(AsyncWebServerRequest* request, bool id, bool value, bool state){

  alP.id = -1;
  alP.state = -1;
  alP.value = -1;

  if(!id && !value && !state){
    return;
  }

  int paramsNr = request->params();
  for (int i = 0; i < paramsNr; i++) {
    const AsyncWebParameter* p = request->getParam(i);
    const char* name = p->name().c_str();

    if (id && strcasecmp(name, "id") == 0){ 
      alP.id = p->value().toInt();
      continue;
    }

    if (value && strcasecmp(name, "value") == 0 ){ 
      alP.value = p->value().toInt();
      continue; 
    }
    if (state && strcasecmp(name, "state") == 0) {
      if (p->value().equalsIgnoreCase("true"))       alP.state = 1;
      else if (p->value().equalsIgnoreCase("false")) alP.state = 0;
      }
  }
}


SwitchModule::SwitchCommandEnum SwitchModule::parseGetAlpacaCommand(const char* subPath) {

  switch (*subPath)
  {
  case 'a':

    break;
  case 'c':
            if (strcmp(subPath, "canasync") == 0)               return SwitchCommandEnum::CanAsync;
            if (strcmp(subPath, "canwrite") == 0)               return SwitchCommandEnum::CanWrite;
            if (strcmp(subPath, "connected") == 0)              return SwitchCommandEnum::Connected;//common
            if (strcmp(subPath, "connecting") == 0)             return SwitchCommandEnum::Connecting;//common
    break;
  case 'd':
            if (strcmp(subPath, "devicestate") == 0)            return SwitchCommandEnum::DeviceState;
            if (strcmp(subPath, "description") == 0)            return SwitchCommandEnum::Description;//common
            if (strcmp(subPath, "driverversion") == 0)          return SwitchCommandEnum::DriverVersion;//common
            if (strcmp(subPath, "driverinfo") == 0)             return SwitchCommandEnum::DriverInfo;//common
    break;
  case 'g':
            if (strcmp(subPath, "getswitch") == 0)              return SwitchCommandEnum::GetSwitchState;
            if (strcmp(subPath, "getswitchdescription") == 0)   return SwitchCommandEnum::GetSwitchDesc;
            if (strcmp(subPath, "getswitchname") == 0)          return SwitchCommandEnum::GetSwitchName;
            if (strcmp(subPath, "getswitchvalue") == 0)         return SwitchCommandEnum::GetSwitchValue;
    break;
  case 'i':
            if (strcmp(subPath, "interfaceversion") == 0)       return SwitchCommandEnum::InterfaceVersion; //common
    break;
  case 'm':
            if (strcmp(subPath, "maxswitch") == 0)              return SwitchCommandEnum::MaxSwitch;
            if (strcmp(subPath, "minswitchvalue") == 0)         return SwitchCommandEnum::MinSwitchValue;
            if (strcmp(subPath, "maxswitchvalue") == 0)         return SwitchCommandEnum::MaxSwitchValue;
    break;

  case 's':
            if (strcmp(subPath, "supportedactions") == 0)       return SwitchCommandEnum::SupportedActions;//common
            if (strcmp(subPath, "statechangecomplete") == 0)    return SwitchCommandEnum::StateChangeComplete;
            if (strcmp(subPath, "switchstep") == 0)             return SwitchCommandEnum::GetSwitchStep;
    break;
  case 'n':
            if (strcmp(subPath, "name") == 0)                   return SwitchCommandEnum::Name;//common
    break;
    
  }
    return SwitchCommandEnum::Unknown;
}

SwitchModule::SwitchCommandEnum SwitchModule::parsePutAlpacaCommand(const char* subPath) {
  switch(*subPath)
  {
    case 'a':

        if (strcmp(subPath, "action") == 0)                       return SwitchCommandEnum::Action;//common
        break;
    case 'c':
        if (strcmp(subPath, "cancelasync") == 0)                  return SwitchCommandEnum::CancelAsync;//common
        if (strcmp(subPath, "connect") == 0)                      return SwitchCommandEnum::Connect;//common
        if (strcmp(subPath, "connected") == 0)                    return SwitchCommandEnum::Connected;//common
        if (strcmp(subPath, "commandblind") == 0)                 return SwitchCommandEnum::CmdBlind;//common
        if (strcmp(subPath, "commandbool") == 0)                  return SwitchCommandEnum::CmdBool;//common
        if (strcmp(subPath, "commandstring") == 0)                return SwitchCommandEnum::CmdString;//common
        break;
    case 'd':
        if (strcmp(subPath, "disconnect") == 0)                   return SwitchCommandEnum::Disconnect;//common
        break;

    case 's':
        if (strcmp(subPath, "setasync") == 0)                     return SwitchCommandEnum::SetSwitchAsyncState;
        if (strcmp(subPath, "setasyncvalue") == 0)                return SwitchCommandEnum::SetSwitchAsyncValue;
        if (strcmp(subPath, "setswitch") == 0)                    return SwitchCommandEnum::SetSwitchState;
        if (strcmp(subPath, "setswitchname") == 0)                return SwitchCommandEnum::SetSwitchName;
        if (strcmp(subPath, "setswitchvalue") == 0)               return SwitchCommandEnum::SetSwitchValue;
        break;
  }
 
  return SwitchCommandEnum::Unknown;
}

void SwitchModule::handleAlpacaRequest(AsyncWebServerRequest* request){
  auto& alpaca = AlpacaModule::getInstance();
  const char* subPath = request->url().c_str() + (sizeof(ALPACA_SW_PREFIX) - 1);
  alpacaCmd = SwitchCommandEnum::Unknown;
 int ret;
    
  if(request->method() == HTTP_GET){
      alpacaCmd = parseGetAlpacaCommand(subPath);
  } else if (request->method() == HTTP_PUT){
      alpacaCmd = parsePutAlpacaCommand(subPath);
  }

  if(alpacaCmd == SwitchCommandEnum::Unknown){
    request->send(400, "text/plain", "Unknown Command");
    return;
  }

  AsyncJsonResponse* response = alpaca.prepareResponse(request);
  JsonObject doc = response->getRoot();

  // commands that don't need id
  bool found = false;
  switch (alpacaCmd)
  {

  case SwitchCommandEnum::DeviceState:
        {
          JsonArray Value = doc["Value"].to<JsonArray>();
          char message[25];

          for (int i = 0; i < configuredSwitches ; i++) {

              if (Switches[i] == nullptr) continue;
              JsonObject getSwitch = Value.add<JsonObject>();
              sprintf(message, "GetSwitch%d", i);
              getSwitch["Name"] = message;
              getSwitch["Value"] = getSwitchState(i) ? true : false;
              // GetSwitchValue - valore numerico
              JsonObject getSwitchValue = Value.add<JsonObject>();
              sprintf(message, "GetSwitchValue%d", i);
              getSwitchValue["Name"] = message;
              getSwitchValue["Value"] = getSwitchState(i);
              // StateChangeComplete - operazione completata
              JsonObject StateChangeComplete = Value.add<JsonObject>();
              sprintf(message, "StateChangeComplete%d", i);
              StateChangeComplete["Name"] = message;
              if(getType(i) == Type::Servo){
                StateChangeComplete["Value"] = getServoIsMoving(i) ? false : true;
              } else {
                StateChangeComplete["Value"] = true;
              }
        }
        found = true;
      }
      break;
      
  case SwitchCommandEnum::MaxSwitch:
    doc["Value"]= configuredSwitches;
    found = true;
    break;
    //commons
  case SwitchCommandEnum::Connected:
      doc["Value"] = isEnable();
      found = true;
      break;
  case SwitchCommandEnum::Connecting:
      doc["Value"] = false;
      found = true;
      break;
  case SwitchCommandEnum::Description:
      doc["Value"] = DRIVER_DESCRIPTION;
      found = true;
      break;
  case SwitchCommandEnum::DriverVersion:
      doc["Value"] = DRIVER_VERSION;
      found = true;
      break;
  case SwitchCommandEnum::DriverInfo:
      doc["Value"] = DRIVER_INFO;
      found = true;
      break;
  case SwitchCommandEnum::InterfaceVersion:
      doc["Value"] = INTERFACE_VERSION;
      found = true;
      break;
  case SwitchCommandEnum::Name:
      doc["Value"] = getIdentifier() + " - TeslaBoard";
      found = true;
      break;
  case SwitchCommandEnum::SupportedActions:
      doc["Value"].to<JsonArray>();
      found = true;
      break;
  case SwitchCommandEnum::Action :
  case SwitchCommandEnum::CmdBlind :
  case SwitchCommandEnum::CmdBool :
  case SwitchCommandEnum::CmdString :
      return alpaca.methodNotImplemented(request);
      
  case SwitchCommandEnum::Connect:
  case SwitchCommandEnum::Disconnect:
      found = true;
      break;
  default:
    break;
  }

  if(found){
    response->setLength();
    request->send(response);
    return;
  }

  //requests that only need id
  readNeedParameters(request,true);

  //id validation
  ret = isValidID(alP.id);

  switch (ret)
  {
    case 1:
          break;

    case -1:
          doc["ErrorMessage"] = "Switch ID out of range";
          doc["ErrorNumber"] = 1025;
          response->setLength();
          request->send(response);
          return;

    case -2:
        doc["ErrorMessage"] = "Unconfigures Switch";
        doc["ErrorNumber"] = 1025;
        response->setLength();
        request->send(response);
        return;

    default:
          doc["ErrorMessage"] = "Unknow Error";
          doc["ErrorNumber"] = 1025;
          response->setLength();
          request->send(response);
          return;
  }


  switch (alpacaCmd)
  {
    case SwitchCommandEnum::CanAsync:
      doc["Value"] = Switches[alP.id]->getType() == Type::Servo ? true : false;
      found = true;
      break;

    case SwitchCommandEnum::CanWrite:
      if(Switches[alP.id]->getType() != Type::Input && Switches[alP.id]->getType() != Type::Virtual){
        doc["Value"]= true;
      } else {
        doc["Value"]= false;
      }
      found = true;
      break;

    case SwitchCommandEnum::GetSwitchName:
      doc["Value"]= Switches[alP.id]->getName();
      found = true;
      break;
    case SwitchCommandEnum::GetSwitchDesc:
      doc["Value"]= Switches[alP.id]->getDescription();
      found = true;
      break;
    case SwitchCommandEnum::MaxSwitchValue:
      doc["Value"]= Switches[alP.id]->getMax();
      found = true;
      break;
    case SwitchCommandEnum::MinSwitchValue:
      doc["Value"]= Switches[alP.id]->getMin();
      found = true;
      break;
    
    case SwitchCommandEnum::GetSwitchStep:
      doc["Value"]= 1;
      found = true;
      break;
    case SwitchCommandEnum::GetSwitchState:
      if(Switches[alP.id]->status() > 0){
        doc["Value"]= true;
      } else {
        doc["Value"]= false;
      }
      found = true;
      break;
    case SwitchCommandEnum::GetSwitchValue:
      doc["Value"]= Switches[alP.id]->status();
      found = true;
      break;


    case SwitchCommandEnum::CancelAsync:
      found = true;
      if(Switches[alP.id]->getType() == Type::Servo){
        ServoOutput *servo = static_cast<ServoOutput *>(Switches[alP.id]);
        servo->halt();
      } else {
        doc["ErrorMessage"] = "Unable to stop async motion on non async switch type";
        doc["ErrorNumber"] = 1035;
      }

      response->setLength();
      request->send(response);
      return;

    case SwitchCommandEnum::StateChangeComplete:
      if(Switches[alP.id]->getType() == Type::Servo){
        doc["Value"] = getServoIsMoving(alP.id) ? false : true;
      } else {
        doc["Value"] = true;
      }
      found = true;
      break;

    case SwitchCommandEnum::SetSwitchName:
      return alpaca.methodNotImplemented(request);

  }

  if(found){
    response->setLength();
    request->send(response);
    return;
  }

  //requests that need value or state
  //from here only writing
  //id is aready checked before
  readNeedParameters(request,true,true,true);

  ret = isWritable(alP.id);

  if(ret != 1){
    doc["ErrorNumber"]=1035;
    doc["ErrorMessage"]="Switch not writable";
    response->setLength();
    request->send(response);
    return;
  }

  bool async = false;
  bool isState = false;


  switch (alpacaCmd)
  {
      case SwitchCommandEnum::SetSwitchAsyncValue:
        async = true;
      case SwitchCommandEnum::SetSwitchValue:
          found = true;        
          break;

      case SwitchCommandEnum::SetSwitchAsyncState:
          async   = true;
      case SwitchCommandEnum::SetSwitchState:
          found   = true;
          isState = true;
          break;
  }

  if (!found) {
      request->send(500, "application/json",
                    "{\"ErrorMessage\":\"Missing command statement\"}");
      return;
  }

  // Conversione state -> value (solo per i comandi di stato)
  if (isState) {
      if (alP.state == -1) {
          doc["ErrorNumber"]  = 1025;
          doc["ErrorMessage"] = "State parameter not given";
          response->setLength();
          request->send(response);
          return;
      }
      alP.value = (alP.state == 1) ? getMax(alP.id) : getMin(alP.id);
  }

  // Chiamata comune (sync o async, servo o no)
  ret = (async && getType(alP.id) == Type::Servo)
              ? setServoPositionAsync(alP.id, alP.value)
              : setSwitchValue(alP.id, alP.value);

  // Gestione errori comune
  switch (ret)
  {
      case 1:
          break;
      case -3:
          doc["ErrorNumber"]  = 1024;
          doc["ErrorMessage"] = "Switch not writable";
          response->setLength(); request->send(response); return;
      case -4:
          doc["ErrorNumber"]  = 1025;
          doc["ErrorMessage"] = "Value given below minimum value allowed";
          response->setLength(); request->send(response); return;
      case -5:
          doc["ErrorNumber"]  = 1025;
          doc["ErrorMessage"] = "Value given above maximum value allowed";
          response->setLength(); request->send(response); return;
      case -6:
          doc["ErrorNumber"]  = 1035;
          doc["ErrorMessage"] = "Switch not a servo";
          response->setLength(); request->send(response); return;
      default:
          doc["ErrorNumber"]  = 1024;
          doc["ErrorMessage"] = "Unknown error";
          response->setLength(); request->send(response); return;
  }

  response->setLength();
  request->send(response);
  }

#pragma endregion
