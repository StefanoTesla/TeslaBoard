#ifndef SAFETY_WEBSERVER
#define SAFETY_WEBSERVER

extern SafetyModule Safety;

void SafetyApi() {

    #pragma region webApi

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



    #pragma endregion


}
#endif