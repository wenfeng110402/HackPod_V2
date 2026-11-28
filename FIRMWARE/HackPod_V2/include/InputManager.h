#pragma once
#include <Arduino.h>
#include <OneButton.h>
#include <functional>
#include "config.h"

typedef std::function<void(const char*)> InputActionCb;

class InputManager {
public:
    InputManager();
    void begin(InputActionCb cb);
    void loop();

private:
    OneButton _btnK1;
    OneButton _btnK2;
    InputActionCb _cb;
};

extern InputManager inputMgr;
