#pragma once
#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

void lcd_init(void);
void lcd_fill(uint16_t rgb565);

// Open a write window and start a RAM write. Follow with lcd_push() calls, then lcd_end().
// Pixel bytes must already be in panel order (big-endian RGB565).
void lcd_begin(int x, int y, int w, int h);
void lcd_push(const void *data, size_t bytes);
void lcd_end(void);

#ifdef __cplusplus
}
#endif
