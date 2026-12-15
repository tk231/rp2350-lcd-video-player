// MJPEG video player for the Waveshare RP2350-Touch-LCD-3.5.
// Frames live in flash (video.bin, built by tools/make_video_bin.py), are decoded one at a
// time with JPEGDEC, and streamed straight to the LCD one MCU block-row at a time.
#include <stdint.h>
#include <stdio.h>
#include "pico/stdlib.h"
#include "JPEGDEC.h"
#include "board_config.h"
#include "lcd.h"

extern "C" const uint8_t video_bin_start[];
extern "C" const uint8_t video_bin_end[];

struct __attribute__((packed)) VideoHeader {
    uint32_t magic;       // 'MJV1'
    uint16_t width;
    uint16_t height;
    uint16_t fps;
    uint16_t reserved;
    uint32_t frame_count;
};
struct __attribute__((packed)) FrameEntry {
    uint32_t offset;      // from start of video.bin
    uint32_t length;
};

static constexpr uint32_t VIDEO_MAGIC = 0x3156564D;

static JPEGDEC jpeg;
static int g_x0, g_y0;    // top-left of the video on screen

// Called by JPEGDEC for every block of decoded pixels (big-endian RGB565, row-major).
static int draw_cb(JPEGDRAW *d) {
    const int x = g_x0 + d->x;
    const int y = g_y0 + d->y;
    if (x >= LCD_WIDTH || y >= LCD_HEIGHT) return 1;

    if (d->iWidthUsed == d->iWidth) {
        // Common case: block is contiguous, send it in one go.
        lcd_begin(x, y, d->iWidth, d->iHeight);
        lcd_push(d->pPixels, (size_t)d->iWidth * d->iHeight * 2);
        lcd_end();
    } else {
        // Right-edge block with padding: send only the visible columns of each row.
        lcd_begin(x, y, d->iWidthUsed, d->iHeight);
        for (int row = 0; row < d->iHeight; row++)
            lcd_push(d->pPixels + (size_t)row * d->iWidth, (size_t)d->iWidthUsed * 2);
        lcd_end();
    }
    return 1;  // keep decoding
}

static void show_error(uint16_t colour) {
    // Make failures visible without a debugger: fill screen and halt.
    lcd_fill(colour);
    while (true) tight_loop_contents();
}

int main() {
    stdio_init_all();
    lcd_init();

    const VideoHeader *hdr = (const VideoHeader *)video_bin_start;
    if (hdr->magic != VIDEO_MAGIC || hdr->fps == 0) show_error(0xF800);  // red = bad video.bin

    const FrameEntry *index = (const FrameEntry *)(video_bin_start + sizeof(VideoHeader));
    const uint32_t frames = hdr->frame_count;
    const uint64_t frame_us = 1000000ull / hdr->fps;

    g_x0 = (LCD_WIDTH - hdr->width) / 2;
    g_y0 = VIDEO_Y_OFFSET;
    if (hdr->height != 270) g_y0 = (LCD_HEIGHT - hdr->height) / 2;

    printf("video: %ux%u @ %u fps, %lu frames\n", hdr->width, hdr->height, hdr->fps,
           (unsigned long)frames);

    while (true) {                                   // loop forever
        uint64_t next = time_us_64();
        uint32_t last_offset = 0xFFFFFFFFu;
        for (uint32_t i = 0; i < frames; i++) {
            // Identical consecutive entries point at the same JPEG: nothing to redraw.
            if (index[i].offset != last_offset) {
                last_offset = index[i].offset;
                if (jpeg.openFLASH(video_bin_start + index[i].offset, (int)index[i].length,
                                   draw_cb)) {
                    jpeg.setPixelType(RGB565_BIG_ENDIAN);
                    jpeg.decode(0, 0, 0);
                    jpeg.close();
                } else {
                    printf("frame %lu: JPEG error %d\n", (unsigned long)i, jpeg.getLastError());
                }
            }
            next += frame_us;
            sleep_until(from_us_since_boot(next));   // returns immediately if we are late
        }
    }
}
