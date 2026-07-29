/*****************************************************************************
* | File        :   EPD_7in3e.h
* | Function    :   7.3inch e-Paper (E) Spectra-6, Treiber fuer ESP32-C3/Arduino
* -----------------------------------------------------------------------------
* Die Befehlssequenzen stammen unveraendert aus dem Waveshare-Demo. Getauscht
* wurde nur die Hardware-Anbindung: explizite SPI-Pins (der C3 hat kein festes
* VSPI-Mapping) und Blocktransfers statt einzelner Bytes.
******************************************************************************/
#pragma once
#include <Arduino.h>

#define EPD_7IN3E_WIDTH   800
#define EPD_7IN3E_HEIGHT  480

// Hardware-Farbcodes, ein Nibble je Pixel
#define EPD_7IN3E_BLACK   0x0
#define EPD_7IN3E_WHITE   0x1
#define EPD_7IN3E_YELLOW  0x2
#define EPD_7IN3E_RED     0x3
#define EPD_7IN3E_BLUE    0x5
#define EPD_7IN3E_GREEN   0x6

/** Pins zuweisen und SPI starten. MISO wird nicht belegt (GPIO9 bleibt frei). */
void EPD_7IN3E_InitPins(int cs, int dc, int rst, int busy,
                        int sck, int mosi, uint32_t spi_hz);

/** Panel aufwecken und konfigurieren. false = BUSY-Timeout (Verkabelung?). */
bool EPD_7IN3E_Init(void);

/** Ganzes Panel einfarbig fuellen (EPD_7IN3E_WHITE usw.). */
bool EPD_7IN3E_Clear(uint8_t color);

/** Panel in den Tiefschlaf schicken — vor dem Trennen der Spannung noetig. */
void EPD_7IN3E_Sleep(void);

// --- Streaming: das Bild wird in Baendern uebertragen, siehe canvas.h ---
void EPD_7IN3E_StreamBegin(void);
void EPD_7IN3E_StreamWrite(const uint8_t* buf, size_t len);
bool EPD_7IN3E_StreamEnd(void);
