#ifndef CALIBRATOR_H
#define CALIBRATOR_H

#include <Arduino.h>
#include "IOManager.h"
#include <ArduinoJson.h>
#include <PWMManager.h>
#include <NVSManager.h>

class Calibrator {
public:
    enum Status {
        NotPresent,
        Off,
        NotReady,
        Ready,
        Unknow,
        Error
    };


private:
    PWMManager* chMgr;
    PWMOutput calibrator;
    
    bool moduleEnable = false;
    bool active = false;
    Status status = NotPresent;
    
    JsonDocument tmpCfg;

public:
    Calibrator(PWMManager* channelManager) : 
        chMgr(channelManager), 
        calibrator(channelManager)
        {}

    void begin(const JsonDocument& shutter);
    bool isEnable(){ return moduleEnable; }

    void shutDown(){
        if(isEnable()){
            status = Status::Off;
            _brightness = 0;
            calibrator.write(_brightness);
        }

    }
    void setBrightness(int brightness){
        if(isEnable()){
            status = Status::Ready;   
            _brightness = brightness;
            calibrator.write(_brightness);
        }

    }
    int getBrightness(){ return _brightness; }
    int getMaxBrightness(){ return calibrator.getMax(); }
    Status getStatus() const;

    void validateConfiguration(const JsonObject &obj, JsonObject response);
    void storeConfiguration(JsonObject toBeStored);
    void getConfiguration(JsonObject obj);


private:
    //Reading the ledc channel can (rarelly)
    //jump on rounding problem, this cause ascom error and flat are not maded.
    //we use a variable just to print out the value was commanded
    int _brightness;
};

#endif