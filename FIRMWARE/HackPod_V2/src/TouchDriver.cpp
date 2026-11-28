#include "TouchDriver.h"
#include <Wire.h>

TouchDriver touchDriver;

bool TouchDriver::begin() {
    pinMode(TP_INT_PIN, INPUT);
    pinMode(TP_RST_PIN, OUTPUT);

    // Hardware reset CST820
    digitalWrite(TP_RST_PIN, LOW);
    delay(10);
    digitalWrite(TP_RST_PIN, HIGH);
    delay(50);

    Wire.begin(TP_SDA_PIN, TP_SCL_PIN, 400000);

    // Probe CST820 at 0x15
    Wire.beginTransmission(CST820_I2C_ADDR);
    if (Wire.endTransmission() == 0) {
        // Disable auto-sleep on CST820 (reg 0xFE = 0xFF) so touch is always responsive
        Wire.beginTransmission(CST820_I2C_ADDR);
        Wire.write(0xFE);
        Wire.write(0xFF);
        Wire.endTransmission();

        _ready = true;
        Serial.println("[TP] CST820 touch controller detected at 0x15.");
    } else {
        _ready = false;
        Serial.println("[TP] CST820 not detected on I2C (SDA=3, SCL=2).");
    }
    return _ready;
}

bool TouchDriver::readPoint(uint16_t& x, uint16_t& y) {
    if (!_ready) return false;

    Wire.beginTransmission(CST820_I2C_ADDR);
    Wire.write(0x02); // Finger count + XY registers
    if (Wire.endTransmission(false) != 0) return false;

    if (Wire.requestFrom((uint8_t)CST820_I2C_ADDR, (uint8_t)5) != 5) return false;

    uint8_t points = Wire.read() & 0x0F;
    uint8_t xh = Wire.read();
    uint8_t xl = Wire.read();
    uint8_t yh = Wire.read();
    uint8_t yl = Wire.read();

    if (points == 0) return false;

    uint16_t rawX = ((uint16_t)(xh & 0x0F) << 8) | xl;
    uint16_t rawY = ((uint16_t)(yh & 0x0F) << 8) | yl;

    x = (rawX >= LCD_WIDTH) ? (LCD_WIDTH - 1) : rawX;
    y = (rawY >= LCD_HEIGHT) ? (LCD_HEIGHT - 1) : rawY;
    _lastX = x;
    _lastY = y;
    return true;
}

void TouchDriver::lvglReadCb(lv_indev_drv_t* indev_drv, lv_indev_data_t* data) {
    uint16_t x = 0, y = 0;
    if (touchDriver.readPoint(x, y)) {
        data->state = LV_INDEV_STATE_PR;
        data->point.x = x;
        data->point.y = y;
    } else {
        data->state = LV_INDEV_STATE_REL;
        data->point.x = touchDriver._lastX;
        data->point.y = touchDriver._lastY;
    }
}
