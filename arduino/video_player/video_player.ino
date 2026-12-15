// MJPEG video player for the Waveshare RP2350-Touch-LCD-3.5 (Arduino IDE / arduino-pico).
//
// Requirements
//   Board package : "Raspberry Pi Pico/RP2040/RP2350" by Earle F. Philhower, III
//   Board         : Raspberry Pi Pico 2
//   Flash Size    : 4MB (no FS)   <- the video lives in the sketch's flash
//   Library       : JPEGDEC by Larry Bank (Library Manager)
//
// Pins are from Waveshare's DEV_Config.h for this board. The LCD controller is not named there;
// an ST7796 is assumed.
#include <Arduino.h>
#include <JPEGDEC.h>
#include "hardware/spi.h"
#include "pico/stdlib.h"
#include "video_data.h"

// ---- Board configuration ----------------------------------------------------------------
#define LCD_SPI        spi0          // GPIO18/19 are SPI0 SCK/TX
#define LCD_PIN_SCK    18
#define LCD_PIN_MOSI   19
#define LCD_PIN_CS     21
#define LCD_PIN_DC     20
#define LCD_PIN_RST    23
#define LCD_PIN_BL     22            // -1 if not wired
#define LCD_SPI_HZ     (50 * 1000 * 1000)

#define LCD_WIDTH      480           // panel is 320x480 portrait, used in landscape
#define LCD_HEIGHT     320
#define LCD_MADCTL     0x28          // mirrored/flipped: 0xE8, 0x68, 0x88; R/B swapped: toggle 0x08
#define LCD_INVERT     1             // colours look negative -> 0
// ------------------------------------------------------------------------------------------

struct __attribute__((packed)) VideoHeader {
  uint32_t magic;                    // 'MJV1' = 0x3156564D
  uint16_t width, height, fps, reserved;
  uint32_t frame_count;
};
struct __attribute__((packed)) FrameEntry {
  uint32_t offset, length;
};

// ---- ST7796 driver -----------------------------------------------------------------------
static inline void csLow()  { gpio_put(LCD_PIN_CS, 0); }
static inline void csHigh() { gpio_put(LCD_PIN_CS, 1); }

static void writeCmd(uint8_t c) {
  gpio_put(LCD_PIN_DC, 0);
  csLow();
  spi_write_blocking(LCD_SPI, &c, 1);
  csHigh();
}
static void cmdArgs(uint8_t c, const uint8_t *a, size_t n) {
  writeCmd(c);
  if (n) {
    gpio_put(LCD_PIN_DC, 1);
    csLow();
    spi_write_blocking(LCD_SPI, a, n);
    csHigh();
  }
}
#define CMD(c, ...) do { const uint8_t a_[] = { __VA_ARGS__ }; cmdArgs((c), a_, sizeof a_); } while (0)

static void lcdBegin(int x, int y, int w, int h) {
  int x1 = x + w - 1, y1 = y + h - 1;
  const uint8_t col[] = { (uint8_t)(x >> 8), (uint8_t)x, (uint8_t)(x1 >> 8), (uint8_t)x1 };
  const uint8_t row[] = { (uint8_t)(y >> 8), (uint8_t)y, (uint8_t)(y1 >> 8), (uint8_t)y1 };
  cmdArgs(0x2A, col, 4);
  cmdArgs(0x2B, row, 4);
  writeCmd(0x2C);                    // RAMWR
  gpio_put(LCD_PIN_DC, 1);
  csLow();
}
static inline void lcdPush(const void *d, size_t n) { spi_write_blocking(LCD_SPI, (const uint8_t *)d, n); }
static inline void lcdEnd() { csHigh(); }

static void lcdFill(uint16_t c) {
  static uint8_t line[LCD_WIDTH * 2];
  for (int i = 0; i < LCD_WIDTH; i++) { line[2 * i] = c >> 8; line[2 * i + 1] = c & 0xFF; }
  lcdBegin(0, 0, LCD_WIDTH, LCD_HEIGHT);
  for (int y = 0; y < LCD_HEIGHT; y++) lcdPush(line, sizeof line);
  lcdEnd();
}

static void lcdInit() {
  spi_init(LCD_SPI, LCD_SPI_HZ);
  spi_set_format(LCD_SPI, 8, SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST);
  gpio_set_function(LCD_PIN_SCK, GPIO_FUNC_SPI);
  gpio_set_function(LCD_PIN_MOSI, GPIO_FUNC_SPI);
  const uint outs[] = { LCD_PIN_CS, LCD_PIN_DC, LCD_PIN_RST };
  for (uint p : outs) { gpio_init(p); gpio_set_dir(p, GPIO_OUT); }
  csHigh();

  gpio_put(LCD_PIN_RST, 1); delay(10);
  gpio_put(LCD_PIN_RST, 0); delay(20);
  gpio_put(LCD_PIN_RST, 1); delay(120);

  writeCmd(0x01); delay(120);        // software reset
  writeCmd(0x11); delay(120);        // sleep out
  CMD(0xF0, 0xC3);
  CMD(0xF0, 0x96);
  CMD(0x36, LCD_MADCTL);
  CMD(0x3A, 0x55);                   // RGB565
  CMD(0xB4, 0x01);
  CMD(0xB6, 0x80, 0x02, 0x3B);
  CMD(0xE8, 0x40, 0x8A, 0x00, 0x00, 0x29, 0x19, 0xA5, 0x33);
  CMD(0xC1, 0x06);
  CMD(0xC2, 0xA7);
  CMD(0xC5, 0x18);
  delay(120);
  CMD(0xE0, 0xF0, 0x09, 0x0B, 0x06, 0x04, 0x15, 0x2F, 0x54, 0x42, 0x3C, 0x17, 0x14, 0x18, 0x1B);
  CMD(0xE1, 0xE0, 0x09, 0x0B, 0x06, 0x04, 0x03, 0x2B, 0x43, 0x42, 0x3B, 0x16, 0x14, 0x17, 0x1B);
  delay(120);
  CMD(0xF0, 0x3C);
  CMD(0xF0, 0x69);
  delay(120);
  writeCmd(LCD_INVERT ? 0x21 : 0x20);
  writeCmd(0x29);                    // display on
  delay(20);
  lcdFill(0x0000);
#if LCD_PIN_BL >= 0
  gpio_init(LCD_PIN_BL);
  gpio_set_dir(LCD_PIN_BL, GPIO_OUT);
  gpio_put(LCD_PIN_BL, 1);
#endif
}

// ---- Video player ------------------------------------------------------------------------
static JPEGDEC jpeg;
static int g_x0, g_y0;

static int drawCb(JPEGDRAW *d) {     // big-endian RGB565 blocks from the decoder
  const int x = g_x0 + d->x, y = g_y0 + d->y;
  if (x >= LCD_WIDTH || y >= LCD_HEIGHT) return 1;
  if (d->iWidthUsed == d->iWidth) {
    lcdBegin(x, y, d->iWidth, d->iHeight);
    lcdPush(d->pPixels, (size_t)d->iWidth * d->iHeight * 2);
    lcdEnd();
  } else {                           // right-edge block with padding columns
    lcdBegin(x, y, d->iWidthUsed, d->iHeight);
    for (int r = 0; r < d->iHeight; r++)
      lcdPush(d->pPixels + (size_t)r * d->iWidth, (size_t)d->iWidthUsed * 2);
    lcdEnd();
  }
  return 1;
}

static const VideoHeader *hdr = (const VideoHeader *)video_bin;
static const FrameEntry *idx = (const FrameEntry *)(video_bin + sizeof(VideoHeader));

void setup() {
  Serial.begin(115200);
  lcdInit();
  if (hdr->magic != 0x3156564D || hdr->fps == 0) {   // red screen = bad video data
    lcdFill(0xF800);
    while (true) delay(1000);
  }
  g_x0 = (LCD_WIDTH - hdr->width) / 2;
  g_y0 = (LCD_HEIGHT - hdr->height) / 2;
  Serial.printf("video: %ux%u @ %u fps, %lu frames\n", hdr->width, hdr->height, hdr->fps,
                (unsigned long)hdr->frame_count);
}

void loop() {
  const uint64_t frameUs = 1000000ull / hdr->fps;
  uint64_t next = time_us_64();
  uint32_t lastOffset = 0xFFFFFFFFu;
  for (uint32_t i = 0; i < hdr->frame_count; i++) {
    if (idx[i].offset != lastOffset) {               // same JPEG as before: nothing to redraw
      lastOffset = idx[i].offset;
      if (jpeg.openFLASH((uint8_t *)(video_bin + idx[i].offset), idx[i].length, drawCb)) {
        jpeg.setPixelType(RGB565_BIG_ENDIAN);
        jpeg.decode(0, 0, 0);
        jpeg.close();
      } else {
        Serial.printf("frame %lu: JPEG error %d\n", (unsigned long)i, jpeg.getLastError());
      }
    }
    next += frameUs;
    sleep_until(from_us_since_boot(next));           // returns at once if we are late
  }
}
