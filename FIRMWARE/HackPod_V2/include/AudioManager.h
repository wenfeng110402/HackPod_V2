#pragma once
#include <Arduino.h>
#include <Audio.h>
#include <SD_MMC.h>
#include <vector>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include "config.h"

enum PlayMode : uint8_t {
    PLAYMODE_LOOP_ALL = 0,
    PLAYMODE_RANDOM,
    PLAYMODE_SINGLE_LOOP
};

class AudioManager {
public:
    void begin();
    void startTask(); // Runs audio loop on Core 0

    // Thread-safe UI -> Audio commands
    void playPause();
    void next();
    void prev();
    void playTrackByIndex(int index);
    void setVolume(int vol);
    void changeVolume(int delta);
    void setPlayMode(PlayMode mode);
    void cyclePlayMode();
    void playSystemSound(const char* filename);

    // State getters (safe to read from Core 1)
    bool isSdMounted() const { return _sdMounted; }
    bool isPlaying() const { return _isPlaying; }
    int getVolume() const { return _volume; }
    PlayMode getPlayMode() const { return _playMode; }
    int getCurrentIndex() const { return _currentIndex; }
    int getTrackCount() const { return (int)_playlist.size(); }
    String getTrackName(int idx) const;
    String getCurrentTitle() const;
    uint32_t getCurrentTimeSec() const { return _curSec; }
    uint32_t getTotalTimeSec() const { return _totSec; }

    // Called by ESP32-audioI2S callbacks
    void onEndOfStream();
    void onId3Title(const char* title);

private:
    enum CmdType : uint8_t {
        CMD_PLAY_PAUSE,
        CMD_NEXT,
        CMD_PREV,
        CMD_PLAY_INDEX,
        CMD_SET_VOL,
        CMD_SET_MODE,
        CMD_PLAY_SYS
    };
    struct AudioCmd {
        CmdType type;
        int32_t arg;
        char text[64];
    };

    Audio _audio;
    QueueHandle_t _cmdQueue = nullptr;
    TaskHandle_t _taskHandle = nullptr;

    std::vector<String> _playlist;
    std::vector<String> _displayNames;
    std::vector<int> _shuffleOrder;

    volatile bool _sdMounted = false;
    volatile bool _isPlaying = false;
    volatile bool _isPlayingSystem = false;
    volatile int _volume = DEFAULT_VOLUME;
    volatile PlayMode _playMode = PLAYMODE_LOOP_ALL;
    volatile int _currentIndex = -1;
    volatile uint32_t _curSec = 0;
    volatile uint32_t _totSec = 0;
    String _id3Title;

    static void audioTask(void* param);
    void processCommands();
    void scanDirectory(const char* dirname);
    void buildShuffleOrder();
    void internalPlayIndex(int index);
    void internalNext(bool autoAdvance);
    void internalPrev();
};

extern AudioManager audioMgr;
