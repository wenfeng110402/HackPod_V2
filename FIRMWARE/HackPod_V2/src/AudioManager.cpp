#include "AudioManager.h"
#include <algorithm>
#include <random>

AudioManager audioMgr;

// ESP32-audioI2S global callbacks
void audio_eof_mp3(const char* info) {
    audioMgr.onEndOfStream();
}

void audio_id3data(const char* info) {
    if (!info) return;
    // Extract Title if present
    const char* t = strstr(info, "Title: ");
    if (t) {
        audioMgr.onId3Title(t + 7);
    }
}

void AudioManager::begin() {
    // Unmute PCM5100A DAC (GPIO48 -> XSMT)
    pinMode(DAC_XSMT_PIN, OUTPUT);
    digitalWrite(DAC_XSMT_PIN, HIGH);

    _cmdQueue = xQueueCreate(16, sizeof(AudioCmd));

    // Mount MicroSD in 1-bit SD_MMC mode
    SD_MMC.setPins(SD_CLK_PIN, SD_CMD_PIN, SD_D0_PIN);
    if (!SD_MMC.begin("/sdcard", true, false, 40000)) {
        Serial.println("[SD] Mount failed!");
        _sdMounted = false;
    } else {
        _sdMounted = true;
        Serial.println("[SD] Mounted successfully.");
        scanDirectory(MUSIC_DIR);
        if (_playlist.empty()) {
            scanDirectory("/");
        }
        buildShuffleOrder();
        Serial.printf("[SD] Found %d audio tracks.\n", (int)_playlist.size());
    }

    // Configure I2S DAC pins
    _audio.setPinout(I2S_BCK_PIN, I2S_LRCK_PIN, I2S_DATA_PIN);
    _audio.setVolume(_volume);

    if (!_playlist.empty()) {
        _currentIndex = 0;
    }
}

void AudioManager::startTask() {
    xTaskCreatePinnedToCore(
        audioTask,
        "AudioTask",
        8192,
        this,
        3, // High priority for glitch-free audio
        &_taskHandle,
        0  // Core 0
    );
}

void AudioManager::audioTask(void* param) {
    AudioManager* self = static_cast<AudioManager*>(param);
    uint32_t lastTimeCheck = 0;

    // Auto-start first track if available (paused or playing — start paused so user sees UI, or play)
    if (!self->_playlist.empty()) {
        self->internalPlayIndex(0);
    }

    for (;;) {
        self->processCommands();
        self->_audio.loop();

        uint32_t now = millis();
        if (now - lastTimeCheck >= 250) {
            lastTimeCheck = now;
            self->_curSec = self->_audio.getAudioCurrentTime();
            self->_totSec = self->_audio.getAudioFileDuration();
            self->_isPlaying = self->_audio.isRunning();
        }
        vTaskDelay(pdMS_TO_TICKS(2));
    }
}

void AudioManager::processCommands() {
    AudioCmd cmd;
    while (xQueueReceive(_cmdQueue, &cmd, 0) == pdTRUE) {
        switch (cmd.type) {
            case CMD_PLAY_PAUSE:
                if (_playlist.empty()) break;
                if (!_audio.isRunning() && _currentIndex >= 0 && _curSec == 0) {
                    internalPlayIndex(_currentIndex);
                } else {
                    _audio.pauseResume();
                    _isPlaying = _audio.isRunning();
                }
                break;

            case CMD_NEXT:
                internalNext(false);
                break;

            case CMD_PREV:
                internalPrev();
                break;

            case CMD_PLAY_INDEX:
                internalPlayIndex(cmd.arg);
                break;

            case CMD_SET_VOL:
                _volume = constrain(cmd.arg, 0, 21);
                _audio.setVolume(_volume);
                break;

            case CMD_SET_MODE:
                _playMode = static_cast<PlayMode>(cmd.arg);
                if (_playMode == PLAYMODE_RANDOM) {
                    buildShuffleOrder();
                }
                break;

            case CMD_PLAY_SYS: {
                if (!_sdMounted) break;
                String path = String(SYSTEM_AUDIO_DIR) + "/" + String(cmd.text);
                if (SD_MMC.exists(path.c_str())) {
                    _isPlayingSystem = true;
                    _audio.connecttoFS(SD_MMC, path.c_str());
                }
                break;
            }
        }
    }
}

void AudioManager::scanDirectory(const char* dirname) {
    File root = SD_MMC.open(dirname);
    if (!root || !root.isDirectory()) return;

    File file = root.openNextFile();
    while (file) {
        if (!file.isDirectory()) {
            String name = String(file.name());
            String lower = name;
            lower.toLowerCase();
            if (lower.endsWith(".mp3") || lower.endsWith(".wav") ||
                lower.endsWith(".flac") || lower.endsWith(".aac") ||
                lower.endsWith(".m4a")) {
                // Build full path
                String fullPath = String(dirname);
                if (!fullPath.endsWith("/")) fullPath += "/";
                // file.name() on ESP32 SD_MMC may be just basename or full path
                int slash = name.lastIndexOf('/');
                String base = (slash >= 0) ? name.substring(slash + 1) : name;
                fullPath += base;

                // Strip extension for clean UI title
                int dot = base.lastIndexOf('.');
                String title = (dot > 0) ? base.substring(0, dot) : base;

                _playlist.push_back(fullPath);
                _displayNames.push_back(title);
            }
        }
        file = root.openNextFile();
    }
    root.close();
}

void AudioManager::buildShuffleOrder() {
    _shuffleOrder.resize(_playlist.size());
    for (size_t i = 0; i < _playlist.size(); i++) {
        _shuffleOrder[i] = (int)i;
    }
    if (_shuffleOrder.size() > 1) {
        std::mt19937 rng((uint32_t)esp_random());
        std::shuffle(_shuffleOrder.begin(), _shuffleOrder.end(), rng);
    }
}

void AudioManager::internalPlayIndex(int index) {
    if (_playlist.empty()) return;
    if (index < 0 || index >= (int)_playlist.size()) index = 0;
    _currentIndex = index;
    _id3Title = "";
    _curSec = 0;
    _totSec = 0;
    _isPlayingSystem = false;
    _audio.connecttoFS(SD_MMC, _playlist[index].c_str());
    _isPlaying = true;
}

void AudioManager::internalNext(bool autoAdvance) {
    if (_playlist.empty()) return;
    if (autoAdvance && _playMode == PLAYMODE_SINGLE_LOOP) {
        internalPlayIndex(_currentIndex);
        return;
    }
    if (_playMode == PLAYMODE_RANDOM && !_shuffleOrder.empty()) {
        auto it = std::find(_shuffleOrder.begin(), _shuffleOrder.end(), _currentIndex);
        int pos = (it != _shuffleOrder.end()) ? (int)std::distance(_shuffleOrder.begin(), it) : 0;
        pos = (pos + 1) % (int)_shuffleOrder.size();
        internalPlayIndex(_shuffleOrder[pos]);
    } else {
        int nextIdx = (_currentIndex + 1) % (int)_playlist.size();
        internalPlayIndex(nextIdx);
    }
}

void AudioManager::internalPrev() {
    if (_playlist.empty()) return;
    int prevIdx = _currentIndex - 1;
    if (prevIdx < 0) prevIdx = (int)_playlist.size() - 1;
    internalPlayIndex(prevIdx);
}

void AudioManager::onEndOfStream() {
    if (_isPlayingSystem) {
        _isPlayingSystem = false;
        _isPlaying = false;
        return;
    }
    internalNext(true);
}

void AudioManager::onId3Title(const char* title) {
    if (title && strlen(title) > 0) {
        _id3Title = String(title);
        _id3Title.trim();
    }
}

// --- Public Thread-Safe API ---

void AudioManager::playPause() {
    AudioCmd cmd{CMD_PLAY_PAUSE, 0, {0}};
    xQueueSend(_cmdQueue, &cmd, 0);
}

void AudioManager::next() {
    AudioCmd cmd{CMD_NEXT, 0, {0}};
    xQueueSend(_cmdQueue, &cmd, 0);
}

void AudioManager::prev() {
    AudioCmd cmd{CMD_PREV, 0, {0}};
    xQueueSend(_cmdQueue, &cmd, 0);
}

void AudioManager::playTrackByIndex(int index) {
    AudioCmd cmd{CMD_PLAY_INDEX, index, {0}};
    xQueueSend(_cmdQueue, &cmd, 0);
}

void AudioManager::setVolume(int vol) {
    AudioCmd cmd{CMD_SET_VOL, constrain(vol, 0, 21), {0}};
    xQueueSend(_cmdQueue, &cmd, 0);
}

void AudioManager::changeVolume(int delta) {
    setVolume(_volume + delta);
}

void AudioManager::setPlayMode(PlayMode mode) {
    AudioCmd cmd{CMD_SET_MODE, (int32_t)mode, {0}};
    xQueueSend(_cmdQueue, &cmd, 0);
}

void AudioManager::cyclePlayMode() {
    PlayMode nextMode = static_cast<PlayMode>((_playMode + 1) % 3);
    setPlayMode(nextMode);
}

void AudioManager::playSystemSound(const char* filename) {
    AudioCmd cmd{CMD_PLAY_SYS, 0, {0}};
    strncpy(cmd.text, filename, sizeof(cmd.text) - 1);
    xQueueSend(_cmdQueue, &cmd, 0);
}

String AudioManager::getTrackName(int idx) const {
    if (idx < 0 || idx >= (int)_displayNames.size()) return "";
    return _displayNames[idx];
}

String AudioManager::getCurrentTitle() const {
    if (_playlist.empty() || _currentIndex < 0) {
        return _sdMounted ? "No Audio Files" : "Insert MicroSD";
    }
    if (_id3Title.length() > 0) return _id3Title;
    return _displayNames[_currentIndex];
}
