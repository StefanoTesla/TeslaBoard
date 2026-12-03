#ifndef SWITCH_WEBSERVER
#define SWITCH_WEBSERVER

extern SwitchModule Switches;


void SwitchApi() {

    #pragma region webApi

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
#endif