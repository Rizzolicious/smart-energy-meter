#ifndef LCD_H
#define LCD_H

#include <stdbool.h>

bool lcd_init(void);
bool lcd_write_row(unsigned row, const char *text);

#endif
