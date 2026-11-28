#include "InputManager.h"

InputManager inputMgr;

InputManager::InputManager()
    : _btnK1(BTN_K1_PIN, true, true)
    , _btnK2(BTN_K2_PIN, true, true) {}

void InputManager::begin(InputActionCb cb) {
    _cb = cb;

    _btnK1.attachClick([](void* scope) {
        auto* self = static_cast<InputManager*>(scope);
        if (self->_cb) self->_cb("K1_CLICK");
    }, this);

    _btnK1.attachDoubleClick([](void* scope) {
        auto* self = static_cast<InputManager*>(scope);
        if (self->_cb) self->_cb("K1_DBLCLICK");
    }, this);

    _btnK1.attachLongPressStart([](void* scope) {
        auto* self = static_cast<InputManager*>(scope);
        if (self->_cb) self->_cb("K1_LONG");
    }, this);

    _btnK2.attachClick([](void* scope) {
        auto* self = static_cast<InputManager*>(scope);
        if (self->_cb) self->_cb("K2_CLICK");
    }, this);
}

void InputManager::loop() {
    _btnK1.tick();
    _btnK2.tick();
}
