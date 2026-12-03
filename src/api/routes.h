#ifndef API_WEBSERVER
#define API_WEBSERVER

extern TeslaWiFiManager WiFiManager;
extern BoardModule Board;
extern DomeModule Dome;
extern CoverCalibratorModule CoverCalibrator;
extern SwitchModule Switches;
extern SafetyModule Safety;

#pragma region Board
void setupBoardApi(){

    server.on("/api/cfg", HTTP_GET, [](AsyncWebServerRequest * request) {
        AsyncJsonResponse* response = new AsyncJsonResponse();
        JsonObject doc = response->getRoot().to<JsonObject>();

        doc["locale"] = Board.getLocale();
        #ifdef IS_ESP32S3
        doc["espType"] = 1;
        #else
        doc["espType"] = 0;
        #endif
        JsonArray modules = doc["modules"].to<JsonArray>();
        JsonObject dome = modules.add<JsonObject>();
        dome["name"] = "dome";
        dome["enable"] = Dome.isEnable();
        dome["order"] = Dome.getUiOrder();
        JsonObject sw = modules.add<JsonObject>();
        sw["name"] = "switch";
        sw["enable"] = Switches.isEnable();
        sw["order"] = Switches.getUiOrder();
        JsonObject coverc = modules.add<JsonObject>();
        coverc["name"] = "coverc";
        coverc["enable"] = CoverCalibrator.isEnable();
        coverc["order"] = CoverCalibrator.getUiOrder();
        JsonObject safety = modules.add<JsonObject>();
        safety["name"] = "safety";
        safety["enable"] = Safety.isEnable();
        safety["order"] = Safety.getUiOrder();

        doc["version"] = SW_VERSION;
        response->setLength();
        request->send(response);
    });

    server.on("/api/board/cfg", HTTP_GET, [](AsyncWebServerRequest * request) {
        AsyncJsonResponse* response = new AsyncJsonResponse();
        JsonObject doc = response->getRoot().to<JsonObject>();

        Board.getConfiguration(doc);

        JsonObject wifi = doc["wifi"].to<JsonObject>();
        wifi["actualip"] = WiFi.localIP();
        wifi["mac"] = WiFi.macAddress();

        response->setLength();
        request->send(response);
    });

    server.on("/api/board/status", HTTP_GET, [](AsyncWebServerRequest * request) {
        AsyncJsonResponse* response = new AsyncJsonResponse();
        JsonObject doc = response->getRoot().to<JsonObject>();

        JsonObject wifi = doc["wifi"].to<JsonObject>();
        wifi["uptime"] = WiFiManager.getUptime();
        wifi["ssid"] = WiFi.SSID();
        wifi["db"] = WiFi.RSSI();
        wifi["ip"] = WiFi.localIP();
        wifi["sub"] = WiFi.subnetMask();
        wifi["mac"] = WiFi.macAddress();

        JsonObject memo = doc["memory"].to<JsonObject>();
        memo["heapSize"] = ESP.getHeapSize();
        memo["freeHeap"] = ESP.getFreeHeap();
        memo["minHeap"] = ESP.getMinFreeHeap();

        JsonObject board = doc["board"].to<JsonObject>();
        board["uptime"] = Board.getUptime();
        board["cpu"] = ESP.getChipModel();
        board["cores"] = ESP.getChipCores();
        board["rev"] = ESP.getChipRevision();
        board["freq"] = ESP.getCpuFreqMHz();
        
        response->setLength();
        request->send(response);
    });


    AsyncCallbackJsonWebHandler* boardConfigHandler = new AsyncCallbackJsonWebHandler("/api/board/cfg");

    boardConfigHandler->setMethod(HTTP_POST | HTTP_PUT);
    boardConfigHandler->onRequest([](AsyncWebServerRequest* request, JsonVariant& root) {
        AsyncJsonResponse* response = new AsyncJsonResponse();
        JsonObject doc = response->getRoot().to<JsonObject>();

        const JsonObject& incomingObj = root.as<JsonObject>();

        JsonArray err = doc["errors"].to<JsonArray>();

        Board.validateConfiguration(incomingObj,doc);

        if(err.size()>0){
            response->setCode(500);
            response->setLength();
            request->send(response);
            return;
        }


        Board.storeConfiguration(incomingObj);
        response->setLength();
        request->send(response);
        });

    server.addHandler(boardConfigHandler);


    server.on("/api/board/reboot", HTTP_GET, [](AsyncWebServerRequest * request) {
        AsyncJsonResponse* response = new AsyncJsonResponse();
        JsonObject doc = response->getRoot().to<JsonObject>();

        doc["execute"] = "See you next time...";
        
        response->setLength();
        request->send(response);
        ESP.restart();
    });

}

#pragma endregion


#pragma region CoverCalibrator

#pragma region Middleware 


AsyncMiddlewareFunction isCoverCalibratorModuleEnable([](AsyncWebServerRequest* request, ArMiddlewareNext next) {
    if(CoverCalibrator.isEnable()){
      next();
    } else {
      request->send(500, "text/plain", "Module not enabled");
    }
    
});
AsyncMiddlewareFunction isCoverEnable([](AsyncWebServerRequest* request, ArMiddlewareNext next) {
    if(CoverCalibrator.cover.isEnable()){
      next();
    } else {
      request->send(500, "text/plain", "Module not enabled");
    }
    
});
AsyncMiddlewareFunction isCalibratorEnable([](AsyncWebServerRequest* request, ArMiddlewareNext next) {
    if(CoverCalibrator.calibrator.isEnable()){
      next();
    } else {
      request->send(500, "text/plain", "Module not enabled");
    }
    
});

AsyncMiddlewareFunction checkBrightness([](AsyncWebServerRequest *request, ArMiddlewareNext next) {
    	String id = request->getAttribute("brightness", String("null"));
		if (id == "null") {
			//missingIdErrorMessage(request);
			return;
		} else {
			next();
		}
});

#pragma endregion 

#pragma region Api
void setupCoverCalibratorApi(){



    server.on("/api/coverc/cfg", HTTP_GET, [](AsyncWebServerRequest * request) {
        AsyncJsonResponse* response = new AsyncJsonResponse();
        JsonObject doc = response->getRoot().to<JsonObject>();

        CoverCalibrator.getConfiguration(doc);

        response->setLength();
        request->send(response);
    });

    server.on("/api/coverc/status", HTTP_GET, [](AsyncWebServerRequest * request) {
        AsyncJsonResponse* response = new AsyncJsonResponse();
        JsonObject doc = response->getRoot().to<JsonObject>();

        JsonObject calibrator = doc["calibrator"].to<JsonObject>();
        calibrator["status"] = CoverCalibrator.calibrator.getStatus();
        if(CoverCalibrator.calibrator.isEnable()){
            calibrator["brightness"] = CoverCalibrator.calibrator.getBrightness();
        }

        JsonObject cover = doc["cover"].to<JsonObject>();
        cover["status"] = CoverCalibrator.cover.getStatus();
        if(CoverCalibrator.cover.isEnable()){
            cover["angle"] = CoverCalibrator.cover.getPosition(); /* TODO */
        }
        
        response->setLength();
        request->send(response);
    }).addMiddleware(&isCoverCalibratorModuleEnable); 

    server.on("/api/coverc/open", HTTP_POST, [](AsyncWebServerRequest * request) {
        AsyncJsonResponse* response = new AsyncJsonResponse();
        JsonObject doc = response->getRoot().to<JsonObject>();

        
        if(CoverCalibrator.cover.canOpen()){
            doc["execute"] = true;
            CoverCalibrator.cover.open();
        } else {
            if(CoverCalibrator.cover.isMoving()){
                doc["error"] = "coverIsMoving";
            } else if(CoverCalibrator.cover.isOpen()){
                doc["error"] = "coverIsOpen";
            }
        }

        response->setLength();
        request->send(response);
    }).addMiddleware(&isCoverEnable);
    
    server.on("/api/coverc/halt", HTTP_POST, [](AsyncWebServerRequest * request) {
        AsyncJsonResponse* response = new AsyncJsonResponse();
        JsonObject doc = response->getRoot().to<JsonObject>();

        CoverCalibrator.cover.halt();
        doc["execute"] = true;

        response->setLength();
        request->send(response);
    }).addMiddleware(&isCoverEnable);

    server.on("/api/coverc/close", HTTP_POST, [](AsyncWebServerRequest * request) {
        AsyncJsonResponse* response = new AsyncJsonResponse();
        JsonObject doc = response->getRoot().to<JsonObject>();

        if(CoverCalibrator.cover.canClose()){
            doc["execute"] = true;
            CoverCalibrator.cover.close();
        } else {
            if(CoverCalibrator.cover.isMoving()){
                doc["error"] = "coverIsMoving";
            } else if(CoverCalibrator.cover.isClosed()){
                doc["error"] = "coverIsOpen";
            }
        }

        response->setLength();
        request->send(response);
    }).addMiddleware(&isCoverEnable);

    server.on("/api/coverc/brightness", HTTP_POST, [](AsyncWebServerRequest * request) {
        AsyncJsonResponse* response = new AsyncJsonResponse();
        JsonObject doc = response->getRoot().to<JsonObject>();
        String parameter;
        bool present = false;
        bool inRange = false;
        int value = 0;

        doc["execute"] = false;

        int paramsNr = request->params();

        for (int i = 0; i < paramsNr; i++) {
            const AsyncWebParameter* p = request->getParam(i);
            parameter = p->name();
            if (parameter == "brightness") {
                present = true;
                value = p->value().toInt();
                if(value >=0 && value <= CoverCalibrator.calibrator.getMaxBrightness()){
                    CoverCalibrator.calibrator.setBrightness(value);
                    inRange = true;
                    doc["execute"] = true;
                }
                else{
                    inRange = false;
                }
            }  
        }
        if(!present){
            doc["error"] = "calibBrightnessNotPresent";
        } else {
            if(!inRange){
                doc["error"] = "calibBrightnessNotInRange";
            }
        }

        response->setLength();
        request->send(response);
    }).addMiddleware(&isCalibratorEnable); 

    server.on("/api/coverc/on", HTTP_POST, [](AsyncWebServerRequest * request) {
        AsyncJsonResponse* response = new AsyncJsonResponse();
        JsonObject doc = response->getRoot().to<JsonObject>();
        doc["execute"] = false;

        CoverCalibrator.calibrator.setBrightness(4095);
        doc["execute"] = true;

        response->setLength();
        request->send(response);
    }).addMiddlewares({&isCalibratorEnable}); 

    server.on("/api/coverc/off", HTTP_POST, [](AsyncWebServerRequest * request) {
        AsyncJsonResponse* response = new AsyncJsonResponse();
        JsonObject doc = response->getRoot().to<JsonObject>();

        CoverCalibrator.calibrator.setBrightness(0);

        doc["execute"] = true;

        response->setLength();
        request->send(response);
    }).addMiddleware(&isCalibratorEnable); 


    AsyncCallbackJsonWebHandler* coverCConfigHandler = new AsyncCallbackJsonWebHandler("/api/coverc/cfg");

    coverCConfigHandler->setMethod(HTTP_POST | HTTP_PUT);
    coverCConfigHandler->onRequest([](AsyncWebServerRequest* request, JsonVariant& root) {
        AsyncJsonResponse* response = new AsyncJsonResponse();
        JsonObject doc = response->getRoot().to<JsonObject>();
        
        //convert the JsonVariant to JsonObject
        const JsonObject& incomingObj = root.as<JsonObject>();

        JsonArray err = doc["errors"].to<JsonArray>();

        CoverCalibrator.validateConfiguration(incomingObj,doc);

        if(err.size()>0){
            response->setCode(500);
            response->setLength();
            request->send(response);
            return;
        }


        CoverCalibrator.storeConfiguration(incomingObj);
        
        response->setLength();
        request->send(response);
        
    });

    server.addHandler(coverCConfigHandler);



}

#pragma endregion
#pragma endregion


#pragma region Switches
void setupSwitchesApi() {

    

    server.on("/api/switch/cfg", HTTP_GET, [](AsyncWebServerRequest * request) {
        AsyncJsonResponse * response = new AsyncJsonResponse();
        JsonObject doc = response -> getRoot().to < JsonObject > ();
        doc["enable"] = Switches.isEnable();
        doc["order"] = Switches.getUiOrder();
        doc["identifier"] = Switches.getIdentifier();

        Switches.getConfiguration(doc);

        response -> setLength();
        request -> send(response);
    });

    server.on("/api/switch/status", HTTP_GET, [](AsyncWebServerRequest * request) {
        AsyncJsonResponse * response = new AsyncJsonResponse();
        JsonObject doc = response -> getRoot().to < JsonObject > ();
        JsonArray array = doc["Switches"].to < JsonArray > ();

        for (size_t i = 0; i < Switches.getConfiguredSwitch(); i++) {
            JsonObject swi = array.add < JsonObject > ();
            Switches.reportSwitchState(i, swi);
        }

        response -> setLength();
        request -> send(response);
    });

    server.on("/api/switch/set-value", HTTP_POST, [](AsyncWebServerRequest * request) {
            AsyncJsonResponse * response = new AsyncJsonResponse();
            JsonObject doc = response -> getRoot().to < JsonObject > ();
            String parameter;
            doc["execute"] = false;
            bool inRange = false;
            int id = -1;
            int value = -1;
            int paramsNr = request -> params();

            for (int i = 0; i < paramsNr; i++) {
                const AsyncWebParameter * p = request -> getParam(i);
                parameter = p -> name();
                if (parameter == "id") {
                    id = p -> value().toInt();
                }
                if (parameter == "value") {
                    value = p -> value().toInt();
                }
            }

            if (id == -1) {
                doc["error"] = "SwIdOAbsent";
                response -> setLength();
                request -> send(response);
                return;
            }

            if (value == -1) {
                doc["error"] = "SwValueAbsent";
                response -> setLength();
                request -> send(response);
                return;
            }

            switch (Switches.setSwitchValue(id, value)) {
            case 1:
                doc["execute"] = true;
                break;
            case -1:
                doc["error"] = "SwIdOutOfRange";
                break;
            case -2:
                doc["error"] = "SwIdNotConfigured";
                break;
            case -3:
                doc["error"] = "SwNotWritable";
                break;
            case -4:
                doc["error"] = "SwValueBehindMin";
                break;
            case -5:
                doc["error"] = "SwValueOverMax";
                break;

            default:
                doc["error"] = "Undefined Error";
                break;
            }
            response -> setLength();
            request -> send(response);
    });

    AsyncCallbackJsonWebHandler * switchConfigHandler = new AsyncCallbackJsonWebHandler("/api/switch/cfg");

    switchConfigHandler -> setMethod(HTTP_POST | HTTP_PUT);
    switchConfigHandler -> onRequest([](AsyncWebServerRequest * request, JsonVariant & root) {
        AsyncJsonResponse * response = new AsyncJsonResponse();
        JsonObject doc = response -> getRoot().to < JsonObject > ();

        // convert the JsonVariant to JsonObject
        const JsonObject & incomingObj = root.as < JsonObject > ();

        JsonArray err = doc["errors"].to < JsonArray > ();

        Switches.validateConfiguration(incomingObj, doc);

        if (err.size() > 0) {
            response -> setCode(500);
            response -> setLength();
            request -> send(response);
            return;
        }

        Switches.storeConfiguration(incomingObj);

        response -> setLength();
        request -> send(response);
    });

    server.addHandler(switchConfigHandler);

    AsyncCallbackJsonWebHandler * virtualSwitchHandler = new AsyncCallbackJsonWebHandler("/api/switch/virtual");

    virtualSwitchHandler -> setMethod(HTTP_POST | HTTP_PUT);
virtualSwitchHandler->onRequest([](AsyncWebServerRequest* request, JsonVariant& root) {
    AsyncJsonResponse* response = new AsyncJsonResponse();

    const bool inputWasObject = root.is<JsonObject>();

    JsonDocument tempDoc;
    if (inputWasObject) {
        JsonArray arr = tempDoc.to<JsonArray>();
        arr.add(root);
    }

    JsonArrayConst input;
    if (inputWasObject) {
        input = tempDoc.as<JsonArrayConst>();
    } else if (root.is<JsonArray>()) {
        input = root.as<JsonArrayConst>();
    }

    if (input.isNull()) {
        response->setCode(400);
        response->getRoot()["error"] = "Body must be an object or an array";
        response->setLength();
        response->setContentType("application/json");
        request->send(response);
        return;
    }

    if (input.size() > 32) {
        response->setCode(413);
        response->getRoot()["error"] = "Too many entries (max 32)";
        response->setLength();
        response->setContentType("application/json");
        request->send(response);
        return;
    }

    JsonDocument outDoc;
    JsonArray out = outDoc.to<JsonArray>();
    int okCount = 0;
    int koCount = 0;

    for (JsonVariantConst entry : input) {
        JsonObject item = out.add<JsonObject>();

        if (!entry["uniqueId"].is<const char*>() || !entry["value"].is<int>()) {
            item["execute"] = false;
            item["error"]   = "uniqueId or value missing/malformed";
            koCount++;
            continue;
        }

        const char* uid = entry["uniqueId"].as<const char*>();
        int value       = entry["value"].as<int>();

        item["uniqueId"] = uid;

        int switchId = Switches.findSwitchByUid(uid);
        if (switchId == -1) {
            item["execute"] = false;
            item["error"]   = "uniqueId not found";
            koCount++;
            continue;
        }

        if (Switches.getType(switchId) != 5) {
            item["execute"] = false;
            item["error"]   = "Not a virtual switch";
            koCount++;
            continue;
        }

        int ret = Switches.setSwitchValue(switchId, value);
        if (ret == 1) {
            item["execute"] = true;
            okCount++;
        } else {
            item["execute"] = false;
            switch (ret) {
                case -1: item["error"] = "Switch Id outside limits"; break;
                case -2: item["error"] = "Unconfigured Switch";      break;
                case -3: item["error"] = "Not a virtual switch";     break;
                case -4: item["error"] = "Value below min limit";    break;
                case -5: item["error"] = "Value above max limit";    break;
                default: item["error"] = "Unexpected error";         break;
            }
            koCount++;
        }
    }

    if (koCount == 0)       response->setCode(200);
    else if (okCount == 0)  response->setCode(422);
    else                    response->setCode(207);

    if (inputWasObject && out.size() == 1) {
        response->getRoot().set(out[0]);
    } else {
        response->getRoot().set(out);
    }

    response->setLength();
    response->setContentType("application/json");
    request->send(response);
});

    server.addHandler(virtualSwitchHandler);

}
#pragma endregion


#pragma region Dome
#pragma region Middleware 
AsyncMiddlewareFunction isDomeEnable([](AsyncWebServerRequest* request, ArMiddlewareNext next) {
    if(Dome.isEnable()){
      next();
    } else {
      request->send(500, "application/json", "{\"enable\":false}");
    }
    
});


#pragma endregion


#pragma region Api
void setupDomeApi(){



    server.on("/api/dome/cfg", HTTP_GET, [](AsyncWebServerRequest * request) {
        AsyncJsonResponse* response = new AsyncJsonResponse();
        JsonObject doc = response->getRoot().to<JsonObject>();

        Dome.getConfiguration(doc);
        
        response->setLength();
        request->send(response);
    });

    server.on("/api/dome/status", HTTP_GET, [](AsyncWebServerRequest * request) {
        AsyncJsonResponse* response = new AsyncJsonResponse();
        JsonObject doc = response->getRoot().to<JsonObject>();

        doc["enable"] = Dome.isEnable();

        JsonObject shutter = doc["shutter"].to<JsonObject>();
            shutter["roofState"] = Dome.shutter.getStatus();
            shutter["actualCommand"] = Dome.shutter.getActualCommand();
            shutter["canOpen"] = Dome.shutter.canOpen();
            shutter["canClose"] = Dome.shutter.canClose();
            shutter["lastTravelTime"] = Dome.shutter.lastTravelTime();

        JsonObject input = shutter["input"].to<JsonObject>();
            input["open"] = Dome.shutter.getOpenSensorRaw();
            input["close"] = Dome.shutter.getCloseSensorRaw();

        JsonObject autoclose = shutter["autoClose"].to<JsonObject>();
            autoclose["enable"] = Dome.shutter.isAutoCloseEnable();

        response->setLength();
        request->send(response);
    }).addMiddleware(&isDomeEnable);

    server.on("/api/dome/open", HTTP_POST, [](AsyncWebServerRequest * request) {
        AsyncJsonResponse* response = new AsyncJsonResponse();
        JsonObject doc = response->getRoot().to<JsonObject>();

        doc["execute"] = false;

        if(Dome.shutter.isMoving())
        {
            doc["error"] = "ShAlreadyMoving";
            response->setLength();
            request->send(response);
            return;
        }

        if (Dome.shutter.isOpen()){
            doc["error"] = "ShAlreadyOpen";
            response->setLength();
            request->send(response);
            return;
        }
        
        doc["execute"] = true;
        Dome.shutter.open();
        
        response->setLength();
        request->send(response);
    }).addMiddleware(&isDomeEnable);

    server.on("/api/dome/close", HTTP_POST, [](AsyncWebServerRequest * request) {
        AsyncJsonResponse* response = new AsyncJsonResponse();
        JsonObject doc = response->getRoot().to<JsonObject>();

        doc["execute"] = false;

        if(Dome.shutter.isMoving())
        {
            doc["error"] = "ShAlreadyMoving";
            response->setLength();
            request->send(response);
            return;
        }

        if (Dome.shutter.isClosed()){
            doc["error"] = "ShAlreadyClosed";
            response->setLength();
            request->send(response);
            return;
        }

        doc["execute"] = true;
        Dome.shutter.close();

        response->setLength();
        request->send(response);
    }).addMiddleware(&isDomeEnable);

    server.on("/api/dome/halt", HTTP_POST, [](AsyncWebServerRequest * request) {
        AsyncJsonResponse* response = new AsyncJsonResponse();
        JsonObject doc = response->getRoot().to<JsonObject>();

        doc["execute"] = true;

        Dome.shutter.halt();
        response->setLength();
        request->send(response);
    }).addMiddleware(&isDomeEnable);

    AsyncCallbackJsonWebHandler* domeConfigHandler = new AsyncCallbackJsonWebHandler("/api/dome/cfg");

    domeConfigHandler->setMethod(HTTP_POST | HTTP_PUT);
    domeConfigHandler->onRequest([](AsyncWebServerRequest* request, JsonVariant& root) {
        
        AsyncJsonResponse* response = new AsyncJsonResponse();
        JsonObject doc = response->getRoot().to<JsonObject>();
        
        //convert the JsonVariant to JsonObject
        const JsonObject& incomingObj = root.as<JsonObject>();

        JsonArray err = doc["errors"].to<JsonArray>();

        Dome.validateConfiguration(incomingObj,doc);

        if(err.size()>0){
            response->setCode(500);
            response->setLength();
            request->send(response);
            return;
        }


        Dome.storeConfiguration(incomingObj);
        
        response->setLength();
        request->send(response);
    });

    server.addHandler(domeConfigHandler);

}

#pragma endregion
#pragma endregion


#pragma region Safety

void setupSafetyApi() {

   
    server.on("/api/safety/cfg", HTTP_GET, [](AsyncWebServerRequest * request) {
        AsyncJsonResponse * response = new AsyncJsonResponse();
        JsonObject doc = response -> getRoot().to < JsonObject > ();
        doc["enable"] = Safety.isEnable();
        doc["order"] = Safety.getUiOrder();
        doc["identifier"] = Safety.getIdentifier();

        Safety.getConfiguration(doc);

        response -> setLength();
        request -> send(response);
    });

    server.on("/api/safety/status", HTTP_GET, [](AsyncWebServerRequest * request) {
        AsyncJsonResponse * response = new AsyncJsonResponse();
        JsonObject doc = response -> getRoot().to < JsonObject > ();

        doc["isSafe"] = Safety.isSafe();
        JsonArray array = doc["Conditions"].to < JsonArray > ();

        for (size_t i = 0; i < Safety.getConfiguredConditions(); i++) {
            JsonObject cnd = array.add < JsonObject > ();
            Safety.reportConditionState(i, cnd);
        }

        response -> setLength();
        request -> send(response);
    });

    AsyncCallbackJsonWebHandler * safetyConfigHandler = new AsyncCallbackJsonWebHandler("/api/safety/cfg");

    safetyConfigHandler -> setMethod(HTTP_POST | HTTP_PUT);
    safetyConfigHandler -> onRequest([](AsyncWebServerRequest * request, JsonVariant & root) {
        AsyncJsonResponse * response = new AsyncJsonResponse();
        JsonObject doc = response -> getRoot().to < JsonObject > ();

        const JsonObject & incomingObj = root.as < JsonObject > ();

        JsonArray err = doc["errors"].to < JsonArray > ();

        Safety.validateConfiguration(incomingObj, doc);

        if (err.size() > 0) {
            response -> setCode(500);
            response -> setLength();
            request -> send(response);
            return;
        }

        Safety.storeConfiguration(incomingObj);

        response -> setLength();
        request -> send(response);
    });

    server.addHandler(safetyConfigHandler);



    

}

#pragma endregion

#endif