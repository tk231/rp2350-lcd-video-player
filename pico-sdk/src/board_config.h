// board_config.h -- every board-specific value lives here.
//
// Pins taken from Waveshare's DEV_Config.h for the RP2350-Touch-LCD-3.5 (SPI0).
// The LCD controller model is NOT stated there; ST7796 is assumed (see lcd.c).
#pragma once

// ---- SPI wiring to the LCD --------------------------------------------------
#define LCD_SPI        spi0      // GPIO18/19 are SPI0 SCK/TX
#define LCD_PIN_SCK    18
#define LCD_PIN_MOSI   19
#define LCD_PIN_CS     21
#define LCD_PIN_DC     20
#define LCD_PIN_RST    23
#define LCD_PIN_BL     22        // backlight, driven high (set to -1 if not wired)
#define LCD_SPI_HZ     (50 * 1000 * 1000)

// ---- Panel ------------------------------------------------------------------
// Native panel is 320 x 480 portrait; we run it landscape (480 x 320).
#define LCD_WIDTH      480
#define LCD_HEIGHT     320

// MADCTL (0x36). Landscape = MV (0x20). BGR = 0x08. MX = 0x40, MY = 0x80.
// Image mirrored/upside down -> try 0xE8, 0x68 or 0x88.  Red/blue swapped -> flip the 0x08 bit.
#define LCD_MADCTL     0x28

// IPS panels on ST7796 usually need display inversion ON. If colours look negative, set to 0.
#define LCD_INVERT     1

// ---- Video placement --------------------------------------------------------
// The 480x270 video is centred vertically; the bars above/below stay black.
#define VIDEO_Y_OFFSET ((LCD_HEIGHT - 270) / 2)
