#include "GlassUI.h"
#include "DisplayDriver.h"
#include "AudioManager.h"
#include "PowerManager.h"
#include <esp_heap_caps.h>
#include <math.h>

GlassUI glassUI;

// Helper to pack RGB888 into byte-swapped RGB565 (matching LV_COLOR_16_SWAP 1)
static inline uint16_t packRGB565Swap(uint8_t r, uint8_t g, uint8_t b) {
    uint16_t c = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
    return (uint16_t)((c >> 8) | (c << 8));
}

void GlassUI::generateBokehBackdrop() {
    size_t bufSize = (size_t)LCD_WIDTH * LCD_HEIGHT * sizeof(uint16_t);
    _bgBuf = (uint16_t*)heap_caps_malloc(bufSize, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!_bgBuf) {
        Serial.println("[UI] PSRAM alloc for bokeh backdrop failed, using solid bg.");
        return;
    }

    // 3 soft glowing aurora/bokeh orbs on deep obsidian canvas
    struct Orb {
        float cx, cy, invR2;
        float r, g, b;
    };
    const Orb orbs[3] = {
        {125.0f, 120.0f, 1.0f / (190.0f * 190.0f), 14.0f, 165.0f, 233.0f}, // Cyan
        {345.0f, 175.0f, 1.0f / (210.0f * 210.0f), 139.0f, 92.0f, 246.0f}, // Violet
        {210.0f, 360.0f, 1.0f / (200.0f * 200.0f), 236.0f, 72.0f, 153.0f}  // Rose
    };

    for (int y = 0; y < LCD_HEIGHT; y++) {
        for (int x = 0; x < LCD_WIDTH; x++) {
            float r = 7.0f, g = 10.0f, b = 20.0f; // Deep midnight base

            for (int k = 0; k < 3; k++) {
                float dx = (float)x - orbs[k].cx;
                float dy = (float)y - orbs[k].cy;
                float d2 = (dx * dx + dy * dy) * orbs[k].invR2;
                if (d2 < 1.0f) {
                    // Smooth quartic falloff for zero harsh edges
                    float w = 1.0f - d2;
                    w = w * w * 0.58f;
                    r += orbs[k].r * w;
                    g += orbs[k].g * w;
                    b += orbs[k].b * w;
                }
            }

            // Subtle ordered dither to eliminate 16-bit gradient banding on AMOLED
            int dither = ((x & 1) ^ (y & 1)) ? 2 : -2;
            int ri = constrain((int)r + dither, 0, 255);
            int gi = constrain((int)g + dither, 0, 255);
            int bi = constrain((int)b + dither, 0, 255);

            _bgBuf[y * LCD_WIDTH + x] = packRGB565Swap((uint8_t)ri, (uint8_t)gi, (uint8_t)bi);
        }
    }

    _bgImgDsc.header.always_zero = 0;
    _bgImgDsc.header.w = LCD_WIDTH;
    _bgImgDsc.header.h = LCD_HEIGHT;
    _bgImgDsc.header.cf = LV_IMG_CF_TRUE_COLOR;
    _bgImgDsc.data_size = bufSize;
    _bgImgDsc.data = (const uint8_t*)_bgBuf;
}

void GlassUI::initStyles() {
    // Frosted Glass Card
    lv_style_init(&_styleGlassCard);
    lv_style_set_bg_color(&_styleGlassCard, lv_color_hex(0x162038));
    lv_style_set_bg_opa(&_styleGlassCard, LV_OPA_40);
    lv_style_set_border_color(&_styleGlassCard, lv_color_hex(0xFFFFFF));
    lv_style_set_border_width(&_styleGlassCard, 1);
    lv_style_set_border_opa(&_styleGlassCard, LV_OPA_20);
    lv_style_set_radius(&_styleGlassCard, 24);
    lv_style_set_shadow_color(&_styleGlassCard, lv_color_hex(0x000000));
    lv_style_set_shadow_width(&_styleGlassCard, 24);
    lv_style_set_shadow_opa(&_styleGlassCard, LV_OPA_30);

    // Frosted Glass Pill (status badges, list items)
    lv_style_init(&_styleGlassPill);
    lv_style_set_bg_color(&_styleGlassPill, lv_color_hex(0xFFFFFF));
    lv_style_set_bg_opa(&_styleGlassPill, LV_OPA_10);
    lv_style_set_border_color(&_styleGlassPill, lv_color_hex(0xFFFFFF));
    lv_style_set_border_width(&_styleGlassPill, 1);
    lv_style_set_border_opa(&_styleGlassPill, LV_OPA_20);
    lv_style_set_radius(&_styleGlassPill, LV_RADIUS_CIRCLE);

    // Frosted Glass Button
    lv_style_init(&_styleGlassBtn);
    lv_style_set_bg_color(&_styleGlassBtn, lv_color_hex(0xFFFFFF));
    lv_style_set_bg_opa(&_styleGlassBtn, LV_OPA_10);
    lv_style_set_border_color(&_styleGlassBtn, lv_color_hex(0xFFFFFF));
    lv_style_set_border_width(&_styleGlassBtn, 1);
    lv_style_set_border_opa(&_styleGlassBtn, LV_OPA_20);
    lv_style_set_radius(&_styleGlassBtn, LV_RADIUS_CIRCLE);
}

void GlassUI::begin() {
    generateBokehBackdrop();
    initStyles();

    lv_obj_t* scr = lv_scr_act();
    lv_obj_set_style_bg_color(scr, lv_color_hex(0x070A14), 0);
    lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

    // Background bokeh image
    if (_bgBuf) {
        lv_obj_t* bgImg = lv_img_create(scr);
        lv_img_set_src(bgImg, &_bgImgDsc);
        lv_obj_center(bgImg);
        lv_obj_clear_flag(bgImg, LV_OBJ_FLAG_CLICKABLE);
    }

    // Swipeable TileView (Playlist | Now Playing | Settings)
    _tileview = lv_tileview_create(scr);
    lv_obj_set_size(_tileview, LCD_WIDTH, LCD_HEIGHT);
    lv_obj_set_style_bg_opa(_tileview, LV_OPA_TRANSP, 0);
    lv_obj_set_scrollbar_mode(_tileview, LV_SCROLLBAR_MODE_OFF);

    _tilePlaylist = lv_tileview_add_tile(_tileview, 0, 0, LV_DIR_RIGHT);
    _tilePlayer   = lv_tileview_add_tile(_tileview, 1, 0, (lv_dir_t)(LV_DIR_LEFT | LV_DIR_RIGHT));
    _tileSettings = lv_tileview_add_tile(_tileview, 2, 0, LV_DIR_LEFT);

    buildPlaylistTile();
    buildPlayerTile();
    buildSettingsTile();

    // Start on Now Playing (center tile)
    lv_obj_set_tile_id(_tileview, 1, 0, LV_ANIM_OFF);

    _lastActivityMs = millis();
}

void GlassUI::buildPlayerTile() {
    lv_obj_clear_flag(_tilePlayer, LV_OBJ_FLAG_SCROLLABLE);

    // 1. Outer Circular Progress Arc hugging the 460x460 bezel
    _progressArc = lv_arc_create(_tilePlayer);
    lv_obj_set_size(_progressArc, 444, 444);
    lv_obj_center(_progressArc);
    lv_arc_set_rotation(_progressArc, 270);
    lv_arc_set_bg_angles(_progressArc, 0, 360);
    lv_arc_set_range(_progressArc, 0, 1000);
    lv_arc_set_value(_progressArc, 0);
    lv_obj_remove_style(_progressArc, NULL, LV_PART_KNOB);
    lv_obj_clear_flag(_progressArc, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_arc_width(_progressArc, 5, LV_PART_MAIN);
    lv_obj_set_style_arc_color(_progressArc, lv_color_hex(0xFFFFFF), LV_PART_MAIN);
    lv_obj_set_style_arc_opa(_progressArc, LV_OPA_10, LV_PART_MAIN);
    lv_obj_set_style_arc_width(_progressArc, 5, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(_progressArc, lv_color_hex(0x38BDF8), LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(_progressArc, true, LV_PART_INDICATOR);

    // 2. Top Frosted Status Capsule (Mode | Vol | Battery)
    lv_obj_t* topPill = lv_obj_create(_tilePlayer);
    lv_obj_set_size(topPill, 224, 34);
    lv_obj_align(topPill, LV_ALIGN_TOP_MID, 0, 32);
    lv_obj_add_style(topPill, &_styleGlassPill, 0);
    lv_obj_clear_flag(topPill, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_pad_hor(topPill, 14, 0);
    lv_obj_set_flex_flow(topPill, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(topPill, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    _lblModePill = lv_label_create(topPill);
    lv_label_set_text(_lblModePill, LV_SYMBOL_LOOP " LOOP");
    lv_obj_set_style_text_font(_lblModePill, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(_lblModePill, lv_color_hex(0x7DD3FC), 0);

    _lblVolPill = lv_label_create(topPill);
    lv_label_set_text_fmt(_lblVolPill, LV_SYMBOL_VOLUME_MAX " %d", audioMgr.getVolume());
    lv_obj_set_style_text_font(_lblVolPill, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(_lblVolPill, lv_color_hex(0xE2E8F0), 0);

    _lblBatPill = lv_label_create(topPill);
    lv_label_set_text_fmt(_lblBatPill, LV_SYMBOL_BATTERY_FULL " %d%%", powerMgr.getBatteryPercentage());
    lv_obj_set_style_text_font(_lblBatPill, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(_lblBatPill, lv_color_hex(0xA7F3D0), 0);

    // 3. Center Frosted Glass Disc + Spectrum Visualizer
    _glassDisc = lv_obj_create(_tilePlayer);
    lv_obj_set_size(_glassDisc, 156, 156);
    lv_obj_align(_glassDisc, LV_ALIGN_CENTER, 0, -48);
    lv_obj_add_style(_glassDisc, &_styleGlassCard, 0);
    lv_obj_set_style_radius(_glassDisc, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(_glassDisc, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_bg_opa(_glassDisc, LV_OPA_10, 0);
    lv_obj_set_style_border_opa(_glassDisc, LV_OPA_30, 0);
    lv_obj_clear_flag(_glassDisc, LV_OBJ_FLAG_SCROLLABLE);

    _discRing = lv_obj_create(_glassDisc);
    lv_obj_set_size(_discRing, 118, 118);
    lv_obj_center(_discRing);
    lv_obj_set_style_radius(_discRing, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(_discRing, lv_color_hex(0x0F172A), 0);
    lv_obj_set_style_bg_opa(_discRing, LV_OPA_50, 0);
    lv_obj_set_style_border_color(_discRing, lv_color_hex(0x38BDF8), 0);
    lv_obj_set_style_border_width(_discRing, 2, 0);
    lv_obj_set_style_border_opa(_discRing, LV_OPA_50, 0);
    lv_obj_clear_flag(_discRing, LV_OBJ_FLAG_SCROLLABLE);

    // 5-bar glass spectrum visualizer inside the disc
    for (int i = 0; i < 5; i++) {
        _eqBars[i] = lv_obj_create(_discRing);
        lv_obj_set_width(_eqBars[i], 8);
        lv_obj_set_height(_eqBars[i], 14);
        lv_obj_align(_eqBars[i], LV_ALIGN_CENTER, (i - 2) * 14, 0);
        lv_obj_set_style_radius(_eqBars[i], 4, 0);
        lv_obj_set_style_bg_color(_eqBars[i], (i % 2 == 0) ? lv_color_hex(0x38BDF8) : lv_color_hex(0xC084FC), 0);
        lv_obj_set_style_bg_opa(_eqBars[i], LV_OPA_90, 0);
        lv_obj_set_style_border_width(_eqBars[i], 0, 0);
    }

    // 4. Track Title & Time
    _lblTitle = lv_label_create(_tilePlayer);
    lv_obj_set_width(_lblTitle, 320);
    lv_obj_align(_lblTitle, LV_ALIGN_CENTER, 0, 56);
    lv_label_set_long_mode(_lblTitle, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_obj_set_style_text_align(_lblTitle, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(_lblTitle, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(_lblTitle, lv_color_hex(0xF8FAFC), 0);
    lv_label_set_text(_lblTitle, audioMgr.getCurrentTitle().c_str());

    _lblTime = lv_label_create(_tilePlayer);
    lv_obj_align(_lblTime, LV_ALIGN_CENTER, 0, 84);
    lv_obj_set_style_text_font(_lblTime, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(_lblTime, lv_color_hex(0x94A3B8), 0);
    lv_label_set_text(_lblTime, "00:00 / 00:00");

    // 5. Bottom Frosted Glass Control Dock
    lv_obj_t* dock = lv_obj_create(_tilePlayer);
    lv_obj_set_size(dock, 256, 74);
    lv_obj_align(dock, LV_ALIGN_BOTTOM_MID, 0, -48);
    lv_obj_add_style(dock, &_styleGlassCard, 0);
    lv_obj_set_style_radius(dock, 37, 0);
    lv_obj_clear_flag(dock, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_pad_hor(dock, 18, 0);
    lv_obj_set_flex_flow(dock, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(dock, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    // Prev button
    lv_obj_t* btnPrev = lv_btn_create(dock);
    lv_obj_set_size(btnPrev, 48, 48);
    lv_obj_add_style(btnPrev, &_styleGlassBtn, 0);
    lv_obj_t* lblPrev = lv_label_create(btnPrev);
    lv_label_set_text(lblPrev, LV_SYMBOL_PREV);
    lv_obj_center(lblPrev);
    lv_obj_add_event_cb(btnPrev, [](lv_event_t* e) {
        glassUI.wakeScreen();
        audioMgr.prev();
    }, LV_EVENT_CLICKED, nullptr);

    // Play/Pause glowing glass orb
    _btnPlay = lv_btn_create(dock);
    lv_obj_set_size(_btnPlay, 58, 58);
    lv_obj_add_style(_btnPlay, &_styleGlassBtn, 0);
    lv_obj_set_style_bg_color(_btnPlay, lv_color_hex(0x38BDF8), 0);
    lv_obj_set_style_bg_opa(_btnPlay, LV_OPA_30, 0);
    lv_obj_set_style_border_color(_btnPlay, lv_color_hex(0x7DD3FC), 0);
    lv_obj_set_style_border_opa(_btnPlay, LV_OPA_60, 0);
    _lblPlayIcon = lv_label_create(_btnPlay);
    lv_label_set_text(_lblPlayIcon, LV_SYMBOL_PLAY);
    lv_obj_set_style_text_font(_lblPlayIcon, &lv_font_montserrat_20, 0);
    lv_obj_center(_lblPlayIcon);
    lv_obj_add_event_cb(_btnPlay, [](lv_event_t* e) {
        glassUI.wakeScreen();
        audioMgr.playPause();
    }, LV_EVENT_CLICKED, nullptr);

    // Next button
    lv_obj_t* btnNext = lv_btn_create(dock);
    lv_obj_set_size(btnNext, 48, 48);
    lv_obj_add_style(btnNext, &_styleGlassBtn, 0);
    lv_obj_t* lblNext = lv_label_create(btnNext);
    lv_label_set_text(lblNext, LV_SYMBOL_NEXT);
    lv_obj_center(lblNext);
    lv_obj_add_event_cb(btnNext, [](lv_event_t* e) {
        glassUI.wakeScreen();
        audioMgr.next();
    }, LV_EVENT_CLICKED, nullptr);

    // 6. Subtle page dots at bottom
    lv_obj_t* dots = lv_label_create(_tilePlayer);
    lv_label_set_text(dots, ".  o  .");
    lv_obj_align(dots, LV_ALIGN_BOTTOM_MID, 0, -22);
    lv_obj_set_style_text_font(dots, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(dots, lv_color_hex(0x64748B), 0);
}

void GlassUI::buildPlaylistTile() {
    lv_obj_clear_flag(_tilePlaylist, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* hdr = lv_obj_create(_tilePlaylist);
    lv_obj_set_size(hdr, 200, 34);
    lv_obj_align(hdr, LV_ALIGN_TOP_MID, 0, 32);
    lv_obj_add_style(hdr, &_styleGlassPill, 0);
    lv_obj_clear_flag(hdr, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* lblHdr = lv_label_create(hdr);
    lv_label_set_text_fmt(lblHdr, LV_SYMBOL_LIST "  LIBRARY (%d)", audioMgr.getTrackCount());
    lv_obj_set_style_text_font(lblHdr, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lblHdr, lv_color_hex(0xE2E8F0), 0);
    lv_obj_center(lblHdr);

    _listContainer = lv_obj_create(_tilePlaylist);
    lv_obj_set_size(_listContainer, 350, 310);
    lv_obj_align(_listContainer, LV_ALIGN_CENTER, 0, 14);
    lv_obj_set_style_bg_opa(_listContainer, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(_listContainer, 0, 0);
    lv_obj_set_scrollbar_mode(_listContainer, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_flex_flow(_listContainer, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(_listContainer, 10, 0);
    lv_obj_set_style_pad_ver(_listContainer, 6, 0);

    int count = audioMgr.getTrackCount();
    if (count == 0) {
        lv_obj_t* emptyCard = lv_obj_create(_listContainer);
        lv_obj_set_size(emptyCard, 320, 64);
        lv_obj_add_style(emptyCard, &_styleGlassCard, 0);
        lv_obj_t* lbl = lv_label_create(emptyCard);
        lv_label_set_text(lbl, audioMgr.isSdMounted() ? "Put MP3/WAV in /music" : "MicroSD Not Detected");
        lv_obj_center(lbl);
    } else {
        for (int i = 0; i < count; i++) {
            lv_obj_t* item = lv_btn_create(_listContainer);
            lv_obj_set_size(item, 326, 50);
            lv_obj_add_style(item, &_styleGlassCard, 0);
            lv_obj_set_style_radius(item, 18, 0);
            lv_obj_set_user_data(item, (void*)(intptr_t)i);

            lv_obj_t* lbl = lv_label_create(item);
            lv_label_set_long_mode(lbl, LV_LABEL_LONG_DOT);
            lv_obj_set_width(lbl, 270);
            lv_label_set_text_fmt(lbl, "%02d. %s", i + 1, audioMgr.getTrackName(i).c_str());
            lv_obj_set_style_text_font(lbl, &lv_font_montserrat_14, 0);
            lv_obj_set_style_text_color(lbl, lv_color_hex(0xE2E8F0), 0);
            lv_obj_align(lbl, LV_ALIGN_LEFT_MID, 6, 0);

            lv_obj_add_event_cb(item, [](lv_event_t* e) {
                glassUI.wakeScreen();
                int idx = (int)(intptr_t)lv_obj_get_user_data(lv_event_get_target(e));
                audioMgr.playTrackByIndex(idx);
            }, LV_EVENT_CLICKED, nullptr);
        }
    }
}

void GlassUI::buildSettingsTile() {
    lv_obj_clear_flag(_tileSettings, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* hdr = lv_obj_create(_tileSettings);
    lv_obj_set_size(hdr, 200, 34);
    lv_obj_align(hdr, LV_ALIGN_TOP_MID, 0, 32);
    lv_obj_add_style(hdr, &_styleGlassPill, 0);
    lv_obj_clear_flag(hdr, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* lblHdr = lv_label_create(hdr);
    lv_label_set_text(lblHdr, LV_SYMBOL_SETTINGS "  CONTROL");
    lv_obj_set_style_text_font(lblHdr, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lblHdr, lv_color_hex(0xE2E8F0), 0);
    lv_obj_center(lblHdr);

    // Brightness Glass Card
    lv_obj_t* brightCard = lv_obj_create(_tileSettings);
    lv_obj_set_size(brightCard, 310, 74);
    lv_obj_align(brightCard, LV_ALIGN_CENTER, 0, -86);
    lv_obj_add_style(brightCard, &_styleGlassCard, 0);
    lv_obj_clear_flag(brightCard, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* lblB = lv_label_create(brightCard);
    lv_label_set_text(lblB, LV_SYMBOL_EYE_OPEN "  AMOLED Brightness");
    lv_obj_set_style_text_font(lblB, &lv_font_montserrat_14, 0);
    lv_obj_align(lblB, LV_ALIGN_TOP_LEFT, 4, -2);

    _sliderBright = lv_slider_create(brightCard);
    lv_obj_set_size(_sliderBright, 260, 10);
    lv_obj_align(_sliderBright, LV_ALIGN_BOTTOM_MID, 0, -2);
    lv_slider_set_range(_sliderBright, 25, 255);
    lv_slider_set_value(_sliderBright, displayDriver.getBrightness(), LV_ANIM_OFF);
    lv_obj_set_style_bg_color(_sliderBright, lv_color_hex(0xFFFFFF), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(_sliderBright, LV_OPA_20, LV_PART_MAIN);
    lv_obj_set_style_bg_color(_sliderBright, lv_color_hex(0x38BDF8), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(_sliderBright, lv_color_hex(0xFFFFFF), LV_PART_KNOB);
    lv_obj_add_event_cb(_sliderBright, [](lv_event_t* e) {
        glassUI.wakeScreen();
        int val = lv_slider_get_value(lv_event_get_target(e));
        displayDriver.setBrightness((uint8_t)val);
    }, LV_EVENT_VALUE_CHANGED, nullptr);

    // Volume Glass Card
    lv_obj_t* volCard = lv_obj_create(_tileSettings);
    lv_obj_set_size(volCard, 310, 74);
    lv_obj_align(volCard, LV_ALIGN_CENTER, 0, 2);
    lv_obj_add_style(volCard, &_styleGlassCard, 0);
    lv_obj_clear_flag(volCard, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* lblV = lv_label_create(volCard);
    lv_label_set_text(lblV, LV_SYMBOL_VOLUME_MAX "  Hi-Fi DAC Volume");
    lv_obj_set_style_text_font(lblV, &lv_font_montserrat_14, 0);
    lv_obj_align(lblV, LV_ALIGN_TOP_LEFT, 4, -2);

    _sliderVol = lv_slider_create(volCard);
    lv_obj_set_size(_sliderVol, 260, 10);
    lv_obj_align(_sliderVol, LV_ALIGN_BOTTOM_MID, 0, -2);
    lv_slider_set_range(_sliderVol, 0, 21);
    lv_slider_set_value(_sliderVol, audioMgr.getVolume(), LV_ANIM_OFF);
    lv_obj_set_style_bg_color(_sliderVol, lv_color_hex(0xFFFFFF), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(_sliderVol, LV_OPA_20, LV_PART_MAIN);
    lv_obj_set_style_bg_color(_sliderVol, lv_color_hex(0xC084FC), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(_sliderVol, lv_color_hex(0xFFFFFF), LV_PART_KNOB);
    lv_obj_add_event_cb(_sliderVol, [](lv_event_t* e) {
        glassUI.wakeScreen();
        int val = lv_slider_get_value(lv_event_get_target(e));
        audioMgr.setVolume(val);
    }, LV_EVENT_VALUE_CHANGED, nullptr);

    // Play Mode Button
    lv_obj_t* btnMode = lv_btn_create(_tileSettings);
    lv_obj_set_size(btnMode, 250, 44);
    lv_obj_align(btnMode, LV_ALIGN_CENTER, 0, 78);
    lv_obj_add_style(btnMode, &_styleGlassCard, 0);
    lv_obj_set_style_radius(btnMode, 22, 0);
    _lblSettingsMode = lv_label_create(btnMode);
    lv_label_set_text(_lblSettingsMode, LV_SYMBOL_LOOP "  Mode: Loop All");
    lv_obj_center(_lblSettingsMode);
    lv_obj_add_event_cb(btnMode, [](lv_event_t* e) {
        glassUI.wakeScreen();
        audioMgr.cyclePlayMode();
    }, LV_EVENT_CLICKED, nullptr);

    // System Info Label
    _lblSysInfo = lv_label_create(_tileSettings);
    lv_obj_align(_lblSysInfo, LV_ALIGN_BOTTOM_MID, 0, -48);
    lv_obj_set_style_text_font(_lblSysInfo, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(_lblSysInfo, lv_color_hex(0x94A3B8), 0);
    lv_label_set_text(_lblSysInfo, "HackPod V2  •  CO5300 AMOLED");
}

void GlassUI::refreshPlaylistHighlight(int activeIdx) {
    if (!_listContainer || _lastHighlightedTrack == activeIdx) return;
    uint32_t cnt = lv_obj_get_child_cnt(_listContainer);
    for (uint32_t i = 0; i < cnt; i++) {
        lv_obj_t* child = lv_obj_get_child(_listContainer, i);
        if ((int)i == activeIdx) {
            lv_obj_set_style_bg_color(child, lv_color_hex(0x38BDF8), 0);
            lv_obj_set_style_bg_opa(child, LV_OPA_30, 0);
            lv_obj_set_style_border_color(child, lv_color_hex(0x7DD3FC), 0);
            lv_obj_set_style_border_opa(child, LV_OPA_60, 0);
        } else {
            lv_obj_set_style_bg_color(child, lv_color_hex(0x162038), 0);
            lv_obj_set_style_bg_opa(child, LV_OPA_40, 0);
            lv_obj_set_style_border_color(child, lv_color_hex(0xFFFFFF), 0);
            lv_obj_set_style_border_opa(child, LV_OPA_20, 0);
        }
    }
    _lastHighlightedTrack = activeIdx;
}

void GlassUI::formatTime(uint32_t sec, char* buf, size_t len) {
    uint32_t m = sec / 60;
    uint32_t s = sec % 60;
    snprintf(buf, len, "%02lu:%02lu", (unsigned long)m, (unsigned long)s);
}

void GlassUI::update() {
    uint32_t now = millis();

    // Auto-sleep check
    if (SCREEN_TIMEOUT_MS > 0 && !displayDriver.isSleeping()) {
        if (lv_disp_get_inactive_time(NULL) > SCREEN_TIMEOUT_MS &&
            (now - _lastActivityMs) > SCREEN_TIMEOUT_MS) {
            displayDriver.sleep(true);
            return;
        }
    }

    if (displayDriver.isSleeping()) return;

    // Animate 5-bar glass spectrum visualizer at ~12Hz while playing
    bool playing = audioMgr.isPlaying();
    if (now - _lastUiSyncMs < 80) return;
    _lastUiSyncMs = now;

    if (playing) {
        _eqPhase++;
        for (int i = 0; i < 5; i++) {
            int h = 14 + (int)(26.0f * (0.5f + 0.5f * sinf((_eqPhase * 0.45f) + i * 1.15f)));
            lv_obj_set_height(_eqBars[i], h);
        }
    } else if (_lastPlayingState != playing) {
        for (int i = 0; i < 5; i++) {
            lv_obj_set_height(_eqBars[i], 10);
        }
    }

    if (_lastPlayingState != playing) {
        _lastPlayingState = playing;
        lv_label_set_text(_lblPlayIcon, playing ? LV_SYMBOL_PAUSE : LV_SYMBOL_PLAY);
    }

    // Update track title & playlist highlight
    int curIdx = audioMgr.getCurrentIndex();
    if (curIdx != _lastTrackIdx) {
        _lastTrackIdx = curIdx;
        lv_label_set_text(_lblTitle, audioMgr.getCurrentTitle().c_str());
        refreshPlaylistHighlight(curIdx);
    }

    // Update progress arc & time
    uint32_t cur = audioMgr.getCurrentTimeSec();
    uint32_t tot = audioMgr.getTotalTimeSec();
    char tCur[12], tTot[12];
    formatTime(cur, tCur, sizeof(tCur));
    formatTime(tot, tTot, sizeof(tTot));
    lv_label_set_text_fmt(_lblTime, "%s / %s  •  %02d/%02d",
        tCur, tTot,
        (curIdx >= 0 ? curIdx + 1 : 0),
        audioMgr.getTrackCount());

    int arcVal = (tot > 0) ? (int)((cur * 1000ULL) / tot) : 0;
    lv_arc_set_value(_progressArc, constrain(arcVal, 0, 1000));

    // Update status pills & settings
    PlayMode mode = audioMgr.getPlayMode();
    const char* modeShort = (mode == PLAYMODE_RANDOM) ? LV_SYMBOL_SHUFFLE " SHUF"
                          : (mode == PLAYMODE_SINGLE_LOOP) ? LV_SYMBOL_LOOP " 1"
                          : LV_SYMBOL_LOOP " LOOP";
    const char* modeLong = (mode == PLAYMODE_RANDOM) ? LV_SYMBOL_SHUFFLE "  Mode: Shuffle"
                         : (mode == PLAYMODE_SINGLE_LOOP) ? LV_SYMBOL_LOOP "  Mode: Single"
                         : LV_SYMBOL_LOOP "  Mode: Loop All";
    lv_label_set_text(_lblModePill, modeShort);
    lv_label_set_text(_lblSettingsMode, modeLong);

    int vol = audioMgr.getVolume();
    lv_label_set_text_fmt(_lblVolPill, LV_SYMBOL_VOLUME_MAX " %d", vol);
    if (!lv_obj_has_state(_sliderVol, LV_STATE_PRESSED)) {
        lv_slider_set_value(_sliderVol, vol, LV_ANIM_OFF);
    }

    int batPct = powerMgr.getBatteryPercentage();
    lv_label_set_text_fmt(_lblBatPill, LV_SYMBOL_BATTERY_FULL " %d%%", batPct);
    lv_label_set_text_fmt(_lblSysInfo, "BAT %.2fV (%d%%)  •  PSRAM %luKB",
        powerMgr.getBatteryVoltage(), batPct, (unsigned long)(ESP.getFreePsram() / 1024));
}

void GlassUI::wakeScreen() {
    _lastActivityMs = millis();
    lv_disp_trig_activity(NULL);
    if (displayDriver.isSleeping()) {
        displayDriver.sleep(false);
    }
}

void GlassUI::toggleSleep() {
    if (displayDriver.isSleeping()) {
        wakeScreen();
    } else {
        displayDriver.sleep(true);
    }
}

bool GlassUI::isScreenAsleep() const {
    return displayDriver.isSleeping();
}
