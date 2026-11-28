#include "PowerManager.h"

PowerManager powerMgr;

void PowerManager::begin() {
    pinMode(BAT_ADC_PIN, INPUT);
    analogReadResolution(12);
    analogSetAttenuation(ADC_11db);
    update();
}

void PowerManager::update() {
    uint32_t mvSum = 0;
    for (int i = 0; i < BATTERY_SAMPLES; i++) {
        mvSum += analogReadMilliVolts(BAT_ADC_PIN);
    }
    float pinVolt = (mvSum / (float)BATTERY_SAMPLES) / 1000.0f;
    float vbat = pinVolt * BAT_DIVIDER_RATIO;

    if (!_initialized) {
        _voltage = vbat;
        _initialized = true;
    } else {
        // Smooth EMA filter
        _voltage = _voltage * 0.8f + vbat * 0.2f;
    }

    float pct = ((_voltage - BATTERY_MIN_VOLT) / (BATTERY_MAX_VOLT - BATTERY_MIN_VOLT)) * 100.0f;
    _percentage = constrain((int)pct, 0, 100);
}
