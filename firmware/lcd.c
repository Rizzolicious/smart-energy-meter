#include "lcd.h"

#include "board.h"

/* Common PCF8574 backpack mapping: P0 RS, P1 RW, P2 EN, P3 BL, P4–P7 D4–D7. */
enum { LCD_ADDRESS = 0x27, LCD_RS = 1, LCD_ENABLE = 4, LCD_BACKLIGHT = 8 };

static bool send_nibble(uint8_t nibble, uint8_t mode)
{
    const uint8_t pins = (nibble << 4) | LCD_BACKLIGHT | mode;
    return board_i2c_write_byte(LCD_ADDRESS, pins) &&
           board_i2c_write_byte(LCD_ADDRESS, pins | LCD_ENABLE) &&
           board_i2c_write_byte(LCD_ADDRESS, pins);
}

static bool send_byte(uint8_t byte, uint8_t mode)
{
    return send_nibble(byte >> 4, mode) && send_nibble(byte & 0xFu, mode);
}

bool lcd_init(void)
{
    board_delay_us(50000);
    if (!send_nibble(0x3, 0)) {
        return false;
    }
    board_delay_us(5000);
    if (!send_nibble(0x3, 0)) {
        return false;
    }
    board_delay_us(150);
    if (!send_nibble(0x3, 0) || !send_nibble(0x2, 0)) {
        return false;
    }
    if (!send_byte(0x28, 0) || !send_byte(0x08, 0) || !send_byte(0x01, 0)) {
        return false;
    }
    board_delay_us(2000);
    return send_byte(0x06, 0) && send_byte(0x0C, 0);
}

bool lcd_write_row(unsigned row, const char *text)
{
    if (!send_byte(row == 0 ? 0x80 : 0xC0, 0)) {
        return false;
    }
    for (unsigned column = 0; column < 16; ++column) {
        const char value = *text ? *text++ : ' ';
        if (!send_byte((uint8_t)value, LCD_RS)) {
            return false;
        }
    }
    return true;
}
