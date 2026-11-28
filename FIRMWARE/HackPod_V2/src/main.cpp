#include <Arduino.h>
#include <lvgl.h>
#include <esp_heap_caps.h>
#include "config.h"
#include "DisplayDriver.h"
#include "TouchDriver.h"
#include "AudioManager.h"
#include "PowerManager.h"
#include "InputManager.h"
#include "GlassUI.h"

static lv_disp_draw_buf_t s_drawBuf;
static lv_color_t* s_buf1 = nullptr;
static lv_color_t* s_buf2 = nullptr;

static void handlePhysicalButton(const char* action) {
    if (strcmp(action, "K1_CLICK") == 0) {
        if (glassUI.isScreenAsleep()) {
            glassUI.wakeScreen();
        } else {
            audioMgr.playPause();
        }
    } else if (strcmp(action, "K1_DBLCLICK") == 0) {
        glassUI.wakeScreen();
        audioMgr.next();
    } else if (strcmp(action, "K1_LONG") == 0) {
        glassUI.wakeScreen();
        audioMgr.cyclePlayMode();
    } else if (strcmp(action, "K2_CLICK") == 0) {
        glassUI.toggleSleep();
    }
}

void setup() {
    Serial.begin(115200);
    delay(200);
    Serial.println("\n=== HackPod V2 Starting (AM200Q460460FLS1 + LVGL Glassmorphism) ===");

    // 1. Power & Buttons
    powerMgr.begin();
    inputMgr.begin(handlePhysicalButton);

    // 2. Display (CO5300 QSPI 4-bit) & Touch (CST820 I2C)
    displayDriver.begin();
    touchDriver.begin();

    // 3. Audio (SD_MMC + PCM5100A I2S DAC on Core 0)
    audioMgr.begin();
    audioMgr.startTask();

    // 4. LVGL Init with PSRAM double-buffering (460 x 46 lines per buffer)
    lv_init();
    size_t bufPixels = LCD_WIDTH * 46;
    s_buf1 = (lv_color_t*)heap_caps_malloc(bufPixels * sizeof(lv_color_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    s_buf2 = (lv_color_t*)heap_caps_malloc(bufPixels * sizeof(lv_color_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!s_buf1) {
        // Fallback to internal DMA RAM if PSRAM unavailable
        bufPixels = LCD_WIDTH * 20;
        s_buf1 = (lv_color_t*)heap_caps_malloc(bufPixels * sizeof(lv_color_t), MALLOC_CAP_DMA);
    }
    lv_disp_draw_buf_init(&s_drawBuf, s_buf1, s_buf2, bufPixels);

    static lv_disp_drv_t dispDrv;
    lv_disp_drv_init(&dispDrv);
    dispDrv.hor_res = LCD_WIDTH;
    dispDrv.ver_res = LCD_HEIGHT;
    dispDrv.flush_cb = DisplayDriver::lvglFlushCb;
    dispDrv.rounder_cb = DisplayDriver::lvglRounderCb;
    dispDrv.draw_buf = &s_drawBuf;
    lv_disp_drv_register(&dispDrv);

    static lv_indev_drv_t indevDrv;
    lv_indev_drv_init(&indevDrv);
    indevDrv.type = LV_INDEV_TYPE_POINTER;
    indevDrv.read_cb = TouchDriver::lvglReadCb;
    lv_indev_drv_register(&indevDrv);

    // 5. Build Glassmorphism UI
    glassUI.begin();
    Serial.println("=== HackPod V2 Ready ===");
}

void loop() {
    static uint32_t lastBatUpdate = 0;

    inputMgr.loop();

    if (millis() - lastBatUpdate >= 5000) {
        lastBatUpdate = millis();
        powerMgr.update();
    }

    glassUI.update();
    lv_timer_handler();
    delay(5);
}
