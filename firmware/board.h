#ifndef BOARD_H
#define BOARD_H

#include <stdbool.h>
#include <stdint.h>

enum { CORE_CYCLES_PER_US = 8 };
enum { ADC_CURRENT_CHANNEL = 0, ADC_VOLTAGE_CHANNEL = 1 };

void board_init(void);
uint32_t board_ticks(void);
void board_delay_us(uint32_t microseconds);
bool board_adc_init(void);
bool board_adc_read(unsigned channel, uint16_t *sample);
void board_serial_write(const char *text);
bool board_i2c_write_byte(uint8_t address, uint8_t data);

#endif
