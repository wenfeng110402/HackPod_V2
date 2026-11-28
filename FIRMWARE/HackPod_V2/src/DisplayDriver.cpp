#include "DisplayDriver.h"
#include <driver/spi_master.h>
#include <esp_heap_caps.h>

DisplayDriver displayDriver;

static spi_device_handle_t s_spi = nullptr;
static constexpr size_t MAX_DMA_CHUNK_BYTES = 32768; // 32KB per DMA transaction

bool DisplayDriver::begin() {
    pinMode(LCD_RST_PIN, OUTPUT);
    pinMode(LCD_TE_PIN, INPUT);

    // Hardware reset CO5300
    digitalWrite(LCD_RST_PIN, HIGH);
    delay(10);
    digitalWrite(LCD_RST_PIN, LOW);
    delay(20);
    digitalWrite(LCD_RST_PIN, HIGH);
    delay(150);

    spi_bus_config_t buscfg = {};
    buscfg.data0_io_num = LCD_QSPI_D0_PIN;
    buscfg.data1_io_num = LCD_QSPI_D1_PIN;
    buscfg.sclk_io_num  = LCD_QSPI_CLK_PIN;
    buscfg.data2_io_num = LCD_QSPI_D2_PIN;
    buscfg.data3_io_num = LCD_QSPI_D3_PIN;
    buscfg.max_transfer_sz = MAX_DMA_CHUNK_BYTES + 16;
    buscfg.flags = SPICOMMON_BUSFLAG_MASTER | SPICOMMON_BUSFLAG_QUAD;

    esp_err_t ret = spi_bus_initialize(SPI2_HOST, &buscfg, SPI_DMA_CH_AUTO);
    if (ret != ESP_OK) {
        Serial.printf("[LCD] spi_bus_initialize failed: %d\n", ret);
        return false;
    }

    spi_device_interface_config_t devcfg = {};
    devcfg.command_bits = 8;
    devcfg.address_bits = 24;
    devcfg.mode = 0;
    devcfg.clock_speed_hz = 40 * 1000 * 1000; // 40 MHz QSPI
    devcfg.spics_io_num = LCD_QSPI_CS_PIN;
    devcfg.queue_size = 4;
    devcfg.flags = SPI_DEVICE_HALFDUPLEX;

    ret = spi_bus_add_device(SPI2_HOST, &devcfg, &s_spi);
    if (ret != ESP_OK) {
        Serial.printf("[LCD] spi_bus_add_device failed: %d\n", ret);
        return false;
    }

    initCO5300();
    setBrightness(_brightness);
    Serial.println("[LCD] CO5300 460x460 QSPI AMOLED initialized.");
    return true;
}

void DisplayDriver::writeCmd(uint8_t cmd) {
    spi_transaction_t t = {};
    t.cmd = 0x02;
    t.addr = ((uint32_t)cmd) << 8;
    spi_device_polling_transmit(s_spi, &t);
}

void DisplayDriver::writeCmdData(uint8_t cmd, const uint8_t* data, size_t len) {
    spi_transaction_t t = {};
    t.cmd = 0x02;
    t.addr = ((uint32_t)cmd) << 8;
    t.length = len * 8;
    t.tx_buffer = data;
    spi_device_polling_transmit(s_spi, &t);
}

void DisplayDriver::initCO5300() {
    // CO5300 standard QSPI initialization for 460x460 AMOLED (AM200Q460460FLS1)
    writeCmd(0x11); // Sleep Out
    delay(120);

    uint8_t cmd_fe = 0x00;
    writeCmdData(0xFE, &cmd_fe, 1);

    uint8_t cmd_c4 = 0x80; // Enable QSPI
    writeCmdData(0xC4, &cmd_c4, 1);

    uint8_t cmd_3a = 0x55; // RGB565 16-bit/pixel
    writeCmdData(0x3A, &cmd_3a, 1);

    uint8_t cmd_35 = 0x00; // TE on
    writeCmdData(0x35, &cmd_35, 1);

    uint8_t cmd_53 = 0x20; // Brightness control enable
    writeCmdData(0x53, &cmd_53, 1);

    uint8_t cmd_51 = 0x00; // Initial brightness 0 before display on
    writeCmdData(0x51, &cmd_51, 1);

    uint8_t cmd_63 = 0xFF; // HBM brightness
    writeCmdData(0x63, &cmd_63, 1);

    // Optional: 0x36 MADCTL (0x00 = normal orientation)
    uint8_t cmd_36 = 0x00;
    writeCmdData(0x36, &cmd_36, 1);

    writeCmd(0x29); // Display On
    delay(20);
}

void DisplayDriver::setBrightness(uint8_t level) {
    _brightness = level;
    if (!_sleeping) {
        writeCmdData(0x51, &level, 1);
    }
}

void DisplayDriver::sleep(bool enter) {
    if (_sleeping == enter) return;
    _sleeping = enter;
    if (enter) {
        uint8_t zero = 0;
        writeCmdData(0x51, &zero, 1);
        writeCmd(0x28); // Display Off
        delay(20);
        writeCmd(0x10); // Sleep In
        delay(120);
    } else {
        writeCmd(0x11); // Sleep Out
        delay(120);
        writeCmd(0x29); // Display On
        delay(20);
        writeCmdData(0x51, &_brightness, 1);
    }
}

void DisplayDriver::pushColors(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, uint16_t* data, uint32_t len) {
    uint8_t col_data[4] = {
        (uint8_t)(x1 >> 8), (uint8_t)(x1 & 0xFF),
        (uint8_t)(x2 >> 8), (uint8_t)(x2 & 0xFF)
    };
    writeCmdData(0x2A, col_data, 4);

    uint8_t row_data[4] = {
        (uint8_t)(y1 >> 8), (uint8_t)(y1 & 0xFF),
        (uint8_t)(y2 >> 8), (uint8_t)(y2 & 0xFF)
    };
    writeCmdData(0x2B, row_data, 4);

    // Send pixel data using QSPI 4-bit opcode 0x32, addr 0x002C00
    const uint8_t* ptr = reinterpret_cast<const uint8_t*>(data);
    size_t remaining = len * 2;
    bool first = true;

    while (remaining > 0) {
        size_t chunk = (remaining > MAX_DMA_CHUNK_BYTES) ? MAX_DMA_CHUNK_BYTES : remaining;

        spi_transaction_ext_t t = {};
        t.base.flags = SPI_TRANS_MODE_QIO;
        t.base.length = chunk * 8;
        t.base.tx_buffer = ptr;

        if (first) {
            t.base.cmd = 0x32;
            t.base.addr = 0x002C00;
            first = false;
        } else {
            // Continuation write: no cmd/addr phase
            t.base.flags |= SPI_TRANS_VARIABLE_CMD | SPI_TRANS_VARIABLE_ADDR;
            t.command_bits = 0;
            t.address_bits = 0;
        }

        spi_device_polling_transmit(s_spi, (spi_transaction_t*)&t);
        ptr += chunk;
        remaining -= chunk;
    }
}

void DisplayDriver::lvglRounderCb(lv_disp_drv_t* drv, lv_area_t* area) {
    // CO5300 requires 2-pixel aligned window coordinates
    area->x1 &= ~1;
    area->y1 &= ~1;
    area->x2 |= 1;
    area->y2 |= 1;
}

void DisplayDriver::lvglFlushCb(lv_disp_drv_t* drv, const lv_area_t* area, lv_color_t* color_p) {
    uint32_t w = (area->x2 - area->x1 + 1);
    uint32_t h = (area->y2 - area->y1 + 1);
    displayDriver.pushColors(area->x1, area->y1, area->x2, area->y2, (uint16_t*)color_p, w * h);
    lv_disp_flush_ready(drv);
}
