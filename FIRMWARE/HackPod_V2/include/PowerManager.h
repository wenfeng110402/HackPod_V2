#pragma once
#include <Arduino.h>
#include "config.h"

class PowerManager {
public:
    void begin();
    void update();
    float getBatteryVoltage() const { return _voltage; }
    int getBatteryPercentage() const { return _percentage; }

private:
    float _voltage = 4.0f;
    int _percentage = 85;
    bool _initialized = false;
};

extern PowerManager powerMgr;
