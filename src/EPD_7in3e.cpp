/*****************************************************************************
* | File        :   EPD_7in3e.cpp
* | Function    :   7.3inch e-Paper (E) Spectra-6, Treiber fuer ESP32-C3/Arduino
******************************************************************************/
#include "EPD_7in3e.h"
#include <SPI.h>

// BUSY-Wartezeiten. Ein Vollbild-Refresh des Spectra 6 dauert je nach
// Temperatur 25-35 s, deshalb der grosszuegige Wert.
static const uint32_t BUSY_TIMEOUT_MS    = 60000;
static const uint32_t BUSY_TIMEOUT_MS_IO = 5000;

static int      s_cs = -1, s_dc = -1, s_rst = -1, s_busy = -1;
static SPISettings s_spi(4000000, MSBFIRST, SPI_MODE0);

static inline void dev_write(int pin, int val) { digitalWrite(pin, val ? HIGH : LOW); }
static inline int  dev_read(int pin)           { return digitalRead(pin); }

void EPD_7IN3E_InitPins(int cs, int dc, int rst, int busy,
                        int sck, int mosi, uint32_t spi_hz) {
    s_cs = cs; s_dc = dc; s_rst = rst; s_busy = busy;
    s_spi = SPISettings(spi_hz, MSBFIRST, SPI_MODE0);

    pinMode(s_cs,   OUTPUT);
    pinMode(s_dc,   OUTPUT);
    pinMode(s_rst,  OUTPUT);
    pinMode(s_busy, INPUT);
    digitalWrite(s_cs,  HIGH);
    digitalWrite(s_dc,  LOW);
    digitalWrite(s_rst, HIGH);

    // Der C3 hat kein festes SPI-Pinout — MISO auf -1, damit GPIO9 (BOOT)
    // unberuehrt bleibt. CS steuern wir selbst.
    SPI.begin(sck, -1, mosi, -1);
}

static void send_command(uint8_t reg) {
    dev_write(s_dc, 0);
    dev_write(s_cs, 0);
    SPI.beginTransaction(s_spi);
    SPI.transfer(reg);
    SPI.endTransaction();
    dev_write(s_cs, 1);
}

static void send_data(uint8_t data) {
    dev_write(s_dc, 1);
    dev_write(s_cs, 0);
    SPI.beginTransaction(s_spi);
    SPI.transfer(data);
    SPI.endTransaction();
    dev_write(s_cs, 1);
}

/* Block am Stueck schieben: CS bleibt unten, das ist um Groessenordnungen
   schneller als 192000 Einzeltransaktionen. */
static void send_data_bulk(const uint8_t* buf, size_t len) {
    dev_write(s_dc, 1);
    dev_write(s_cs, 0);
    SPI.beginTransaction(s_spi);
    SPI.writeBytes(buf, len);
    SPI.endTransaction();
    dev_write(s_cs, 1);
}

/* BUSY ist beim 7in3e HIGH = bereit, LOW = beschaeftigt. */
static bool wait_busy(uint32_t timeout_ms) {
    const uint32_t start = millis();
    while (!dev_read(s_busy)) {
        if (millis() - start > timeout_ms) {
            Serial.printf("[epd] BUSY-Timeout nach %lu ms\n",
                          (unsigned long)(millis() - start));
            return false;
        }
        delay(1);
    }
    return true;
}

static void reset_panel(void) {
    dev_write(s_rst, 1); delay(20);
    dev_write(s_rst, 0); delay(2);
    dev_write(s_rst, 1); delay(20);
}

static bool turn_on_display(void) {
    send_command(0x04);                       // POWER_ON
    if (!wait_busy(BUSY_TIMEOUT_MS_IO)) return false;

    send_command(0x06);
    send_data(0x6F); send_data(0x1F); send_data(0x17); send_data(0x49);

    send_command(0x12);                       // DISPLAY_REFRESH
    send_data(0x00);
    if (!wait_busy(BUSY_TIMEOUT_MS)) return false;

    send_command(0x02);                       // POWER_OFF
    send_data(0x00);
    return wait_busy(BUSY_TIMEOUT_MS_IO);
}

bool EPD_7IN3E_Init(void) {
    reset_panel();
    if (!wait_busy(BUSY_TIMEOUT_MS_IO)) return false;
    delay(30);

    send_command(0xAA);                       // CMDH
    send_data(0x49); send_data(0x55); send_data(0x20);
    send_data(0x08); send_data(0x09); send_data(0x18);

    send_command(0x01);
    send_data(0x3F);

    send_command(0x00);
    send_data(0x5F); send_data(0x69);

    send_command(0x03);
    send_data(0x00); send_data(0x54); send_data(0x00); send_data(0x44);

    send_command(0x05);
    send_data(0x40); send_data(0x1F); send_data(0x1F); send_data(0x2C);

    send_command(0x06);
    send_data(0x6F); send_data(0x1F); send_data(0x17); send_data(0x49);

    send_command(0x08);
    send_data(0x6F); send_data(0x1F); send_data(0x1F); send_data(0x22);

    send_command(0x30);
    send_data(0x03);

    send_command(0x50);
    send_data(0x3F);

    send_command(0x60);
    send_data(0x02); send_data(0x00);

    send_command(0x61);
    send_data(0x03); send_data(0x20); send_data(0x01); send_data(0xE0);

    send_command(0x84);
    send_data(0x01);

    send_command(0xE3);
    send_data(0x2F);

    send_command(0x04);                       // PWR on
    return wait_busy(BUSY_TIMEOUT_MS_IO);
}

bool EPD_7IN3E_Clear(uint8_t color) {
    const uint16_t width  = EPD_7IN3E_WIDTH / 2;
    static uint8_t row[EPD_7IN3E_WIDTH / 2];
    memset(row, (uint8_t)((color << 4) | color), sizeof(row));

    send_command(0x10);
    for (uint16_t j = 0; j < EPD_7IN3E_HEIGHT; j++) {
        send_data_bulk(row, width);
    }
    return turn_on_display();
}

void EPD_7IN3E_Sleep(void) {
    send_command(0x02);                       // POWER_OFF
    send_data(0x00);
    wait_busy(BUSY_TIMEOUT_MS_IO);

    send_command(0x07);                       // DEEP_SLEEP
    send_data(0xA5);
}

void EPD_7IN3E_StreamBegin(void) {
    send_command(0x10);                       // DATA_START
}

void EPD_7IN3E_StreamWrite(const uint8_t* buf, size_t len) {
    send_data_bulk(buf, len);
}

bool EPD_7IN3E_StreamEnd(void) {
    return turn_on_display();
}
