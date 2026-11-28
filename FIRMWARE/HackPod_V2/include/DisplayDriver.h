#pragma once
#include <Arduino.h>
#include <lvgl.h>
#include "config.h"

class DisplayDriver {
public:
    bool begin();
    void setBrightness(uint8_t level); // 0..255
    uint8_t getBrightness() const { return _brightness; }
    void sleep(bool enter);
    bool isSleeping() const { return _sleeping; }

    // LVGL callbacks
    static void lvglFlushCb(lv_disp_drv_t* drv, const lv_area_t* area, lv_color_t* color_p);
    static void lvglRounderCb(lv_disp_drv_t* drv, lv_area_t* area);

    void pushColors(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, uint16_t* data, uint32_t len);

private:
    uint8_t _brightness = DEFAULT_BRIGHTNESS;
    bool _sleeping = false;

    void writeCmd(uint8_t cmd);
    void writeCmdData(uint8_t cmd, const uint8_t* data, size_t len);
    void initCO5300();
};

extern DisplayDriver displayDriver;
