#pragma once

// =============================================================================
// HackPod V2 Hardware Pin Configuration
// Verified against Board/Netlist_HackPod_v2_2026-11-08.net & Player.epru
// =============================================================================

// --- 1. AMOLED Display (AM200Q460460FLS1: CO5300 460x460 QSPI 4-bit) ---
#define LCD_WIDTH           460
#define LCD_HEIGHT          460
#define LCD_QSPI_CS_PIN     8
#define LCD_QSPI_CLK_PIN    9
#define LCD_QSPI_D0_PIN     10
#define LCD_QSPI_D1_PIN     11
#define LCD_QSPI_D2_PIN     12
#define LCD_QSPI_D3_PIN     13
#define LCD_RST_PIN         7
#define LCD_TE_PIN          6

// --- 2. Capacitive Touch (CST820 I2C) & IMU (QMI8658C shared bus) ---
#define TP_SDA_PIN          3
#define TP_SCL_PIN          2
#define TP_RST_PIN          5
#define TP_INT_PIN          4
#define CST820_I2C_ADDR     0x15

// --- 3. I2S Hi-Fi Audio DAC (TI PCM5100APWR) ---
#define I2S_LRCK_PIN        38
#define I2S_DATA_PIN        39
#define I2S_BCK_PIN         40
#define DAC_XSMT_PIN        48  // HIGH = unmute, LOW = soft mute

// --- 4. PDM Microphone (MSM261D4030H1CPM) ---
#define PDM_DATA_PIN        45
#define PDM_SCK_PIN         46

// --- 5. MicroSD Card (SD_MMC 1-bit / 4-bit) ---
#define SD_CLK_PIN          16
#define SD_CMD_PIN          17
#define SD_D0_PIN           15
#define SD_D1_PIN           21
#define SD_D2_PIN           14
#define SD_D3_PIN           18

// --- 6. Physical Buttons ---
#define BTN_K1_PIN          0   // K1: GPIO0 (active LOW, 10k pull-up)
#define BTN_K2_PIN          47  // K2: GPIO47 via D1 to power latch U21 (active LOW)

// --- 7. Battery Voltage ADC (10k / 10k 1:1 divider) ---
#define BAT_ADC_PIN         1   // GPIO1 -> R81(10k to BAT+) / R82(10k to GND)
#define BAT_DIVIDER_RATIO   2.0f
#define BATTERY_MAX_VOLT    4.20f
#define BATTERY_MIN_VOLT    3.30f
#define BATTERY_SAMPLES     32

// --- 8. Audio & UI Defaults ---
#define DEFAULT_VOLUME      12  // 0..21
#define DEFAULT_BRIGHTNESS  210 // 0..255
#define MUSIC_DIR           "/music"
#define SYSTEM_AUDIO_DIR    "/system"
#define SCREEN_TIMEOUT_MS   30000 // 30s auto dim/sleep (0 = never)
