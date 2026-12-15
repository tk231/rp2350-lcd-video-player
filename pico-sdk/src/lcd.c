// ST7796S driver over SPI (blocking writes; plenty fast for low-fps video).
#include "lcd.h"
#include "board_config.h"
#include "pico/stdlib.h"
#include "hardware/spi.h"
#include "hardware/gpio.h"

static inline void cs_low(void)  { gpio_put(LCD_PIN_CS, 0); }
static inline void cs_high(void) { gpio_put(LCD_PIN_CS, 1); }

static void write_cmd(uint8_t cmd) {
    gpio_put(LCD_PIN_DC, 0);
    cs_low();
    spi_write_blocking(LCD_SPI, &cmd, 1);
    cs_high();
}

static void write_data(const uint8_t *d, size_t n) {
    gpio_put(LCD_PIN_DC, 1);
    cs_low();
    spi_write_blocking(LCD_SPI, d, n);
    cs_high();
}

// Command followed by 0..n parameter bytes.
static void cmd_args(uint8_t cmd, const uint8_t *args, size_t n) {
    write_cmd(cmd);
    if (n) write_data(args, n);
}

#define CMD(c, ...) do { const uint8_t a_[] = { __VA_ARGS__ }; cmd_args((c), a_, sizeof a_); } while (0)
#define CMD0(c)     write_cmd(c)

void lcd_init(void) {
    spi_init(LCD_SPI, LCD_SPI_HZ);
    spi_set_format(LCD_SPI, 8, SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST);
    gpio_set_function(LCD_PIN_SCK,  GPIO_FUNC_SPI);
    gpio_set_function(LCD_PIN_MOSI, GPIO_FUNC_SPI);

    const uint outs[] = { LCD_PIN_CS, LCD_PIN_DC, LCD_PIN_RST };
    for (size_t i = 0; i < 3; i++) {
        gpio_init(outs[i]);
        gpio_set_dir(outs[i], GPIO_OUT);
    }
    cs_high();

    // Hardware reset
    gpio_put(LCD_PIN_RST, 1); sleep_ms(10);
    gpio_put(LCD_PIN_RST, 0); sleep_ms(20);
    gpio_put(LCD_PIN_RST, 1); sleep_ms(120);

    CMD0(0x01); sleep_ms(120);            // software reset
    CMD0(0x11); sleep_ms(120);            // sleep out

    CMD(0xF0, 0xC3);                      // enable extended command set
    CMD(0xF0, 0x96);
    CMD(0x36, LCD_MADCTL);                // memory access control (orientation / colour order)
    CMD(0x3A, 0x55);                      // 16 bit/pixel RGB565
    CMD(0xB4, 0x01);                      // 1-dot inversion
    CMD(0xB6, 0x80, 0x02, 0x3B);          // display function control
    CMD(0xE8, 0x40, 0x8A, 0x00, 0x00, 0x29, 0x19, 0xA5, 0x33);
    CMD(0xC1, 0x06);                      // power control 2
    CMD(0xC2, 0xA7);                      // power control 3
    CMD(0xC5, 0x18);                      // VCOM
    sleep_ms(120);
    CMD(0xE0, 0xF0, 0x09, 0x0B, 0x06, 0x04, 0x15, 0x2F, 0x54, 0x42, 0x3C, 0x17, 0x14, 0x18, 0x1B);
    CMD(0xE1, 0xE0, 0x09, 0x0B, 0x06, 0x04, 0x03, 0x2B, 0x43, 0x42, 0x3B, 0x16, 0x14, 0x17, 0x1B);
    sleep_ms(120);
    CMD(0xF0, 0x3C);                      // disable extended command set
    CMD(0xF0, 0x69);
    sleep_ms(120);

    if (LCD_INVERT) CMD0(0x21); else CMD0(0x20);
    CMD0(0x29);                           // display on
    sleep_ms(20);

    lcd_fill(0x0000);

#if LCD_PIN_BL >= 0
    gpio_init(LCD_PIN_BL);
    gpio_set_dir(LCD_PIN_BL, GPIO_OUT);
    gpio_put(LCD_PIN_BL, 1);              // backlight on only after the screen is cleared
#endif
}

static void set_window(int x, int y, int w, int h) {
    int x1 = x + w - 1, y1 = y + h - 1;
    uint8_t col[] = { (uint8_t)(x >> 8), (uint8_t)x, (uint8_t)(x1 >> 8), (uint8_t)x1 };
    uint8_t row[] = { (uint8_t)(y >> 8), (uint8_t)y, (uint8_t)(y1 >> 8), (uint8_t)y1 };
    cmd_args(0x2A, col, 4);
    cmd_args(0x2B, row, 4);
    write_cmd(0x2C);                      // RAMWR
}

void lcd_begin(int x, int y, int w, int h) {
    set_window(x, y, w, h);
    gpio_put(LCD_PIN_DC, 1);
    cs_low();
}

void lcd_push(const void *data, size_t bytes) {
    spi_write_blocking(LCD_SPI, (const uint8_t *)data, bytes);
}

void lcd_end(void) {
    cs_high();
}

void lcd_fill(uint16_t rgb565) {
    uint8_t line[LCD_WIDTH * 2];
    for (int i = 0; i < LCD_WIDTH; i++) {
        line[2 * i]     = rgb565 >> 8;
        line[2 * i + 1] = rgb565 & 0xFF;
    }
    lcd_begin(0, 0, LCD_WIDTH, LCD_HEIGHT);
    for (int y = 0; y < LCD_HEIGHT; y++) lcd_push(line, sizeof line);
    lcd_end();
}
