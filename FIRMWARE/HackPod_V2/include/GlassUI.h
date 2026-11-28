#pragma once
#include <Arduino.h>
#include <lvgl.h>
#include "config.h"

class GlassUI {
public:
    void begin();
    void update(); // Periodic UI refresh (called from LVGL loop)
    void wakeScreen();
    void toggleSleep();
    bool isScreenAsleep() const;

private:
    // PSRAM-backed procedural bokeh backdrop
    uint16_t* _bgBuf = nullptr;
    lv_img_dsc_t _bgImgDsc = {};

    // Core LVGL objects
    lv_obj_t* _tileview = nullptr;
    lv_obj_t* _tilePlaylist = nullptr;
    lv_obj_t* _tilePlayer = nullptr;
    lv_obj_t* _tileSettings = nullptr;

    // Now Playing widgets
    lv_obj_t* _progressArc = nullptr;
    lv_obj_t* _lblModePill = nullptr;
    lv_obj_t* _lblBatPill = nullptr;
    lv_obj_t* _lblVolPill = nullptr;
    lv_obj_t* _glassDisc = nullptr;
    lv_obj_t* _discRing = nullptr;
    lv_obj_t* _eqBars[5] = {nullptr};
    lv_obj_t* _lblTitle = nullptr;
    lv_obj_t* _lblTime = nullptr;
    lv_obj_t* _btnPlay = nullptr;
    lv_obj_t* _lblPlayIcon = nullptr;

    // Playlist widgets
    lv_obj_t* _listContainer = nullptr;
    int _lastHighlightedTrack = -1;

    // Settings widgets
    lv_obj_t* _sliderVol = nullptr;
    lv_obj_t* _sliderBright = nullptr;
    lv_obj_t* _lblSettingsMode = nullptr;
    lv_obj_t* _lblSysInfo = nullptr;

    // Styles
    lv_style_t _styleGlassCard;
    lv_style_t _styleGlassPill;
    lv_style_t _styleGlassBtn;

    uint32_t _lastActivityMs = 0;
    uint32_t _lastUiSyncMs = 0;
    int _lastTrackIdx = -99;
    bool _lastPlayingState = false;
    uint8_t _eqPhase = 0;

    void generateBokehBackdrop();
    void initStyles();
    void buildPlayerTile();
    void buildPlaylistTile();
    void buildSettingsTile();
    void refreshPlaylistHighlight(int activeIdx);
    void formatTime(uint32_t sec, char* buf, size_t len);
};

extern GlassUI glassUI;
