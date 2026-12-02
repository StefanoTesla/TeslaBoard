#ifndef COVERC_API
#define COVERC_API

extern CoverCalibratorModule CoverCalibrator;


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

void CoverCalibratorApi(){

#pragma region webAPI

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

#pragma endregion

}


#endif