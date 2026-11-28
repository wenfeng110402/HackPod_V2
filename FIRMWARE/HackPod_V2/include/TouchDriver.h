#pragma once
#include <Arduino.h>
#include <lvgl.h>
#include "config.h"

class TouchDriver {
public:
    bool begin();
    bool readPoint(uint16_t& x, uint16_t& y);
    bool isAvailable() const { return _ready; }

    static void lvglReadCb(lv_indev_drv_t* indev_drv, lv_indev_data_t* data);

private:
    bool _ready = false;
    uint16_t _lastX = 0;
    uint16_t _lastY = 0;
};

extern TouchDriver touchDriver;
