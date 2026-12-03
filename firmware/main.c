#include <math.h>
#include <stdint.h>

#include "board.h"
#include "lcd.h"

enum {
    ADC_MAX = 4095, OFFSET_SAMPLES = 1500, SETTLE_US = 50,
    SAMPLE_WINDOW_US = 200000, DISPLAY_INTERVAL_US = 600000,
    NUMBER_CAPACITY = 16
};

/* Calibration values recovered from the report. Confirm on the bench. */
static const double adc_reference_v = 3.30;
static const double acs_divider_gain = 3.0;
static const double acs_volts_per_amp = 0.0087;
static const double zmpt_voltage_scale = 3375.0;

typedef struct {
    double current_adc;
    double voltage_adc;
} SensorOffsets;

typedef struct {
    double rms_volts;
    double rms_amps;
    double watts;
} Readings;

static bool read_settled(unsigned channel, uint16_t *sample)
{
    uint16_t unused;
    if (!board_adc_read(channel, &unused)) {
        return false;
    }
    board_delay_us(SETTLE_US);
    return board_adc_read(channel, sample);
}

static bool read_offsets(SensorOffsets *offsets)
{
    uint32_t total_current = 0, total_voltage = 0;
    for (unsigned i = 0; i < OFFSET_SAMPLES; ++i) {
        uint16_t current, voltage;
        if (!read_settled(ADC_CURRENT_CHANNEL, &current) ||
            !read_settled(ADC_VOLTAGE_CHANNEL, &voltage)) {
            return false;
        }
        total_current += current;
        total_voltage += voltage;
        board_delay_us(20);
    }
    offsets->current_adc = total_current / (double)OFFSET_SAMPLES;
    offsets->voltage_adc = total_voltage / (double)OFFSET_SAMPLES;
    return true;
}

static bool measure(const SensorOffsets *offsets, Readings *readings)
{
    const double amps_per_count = adc_reference_v * acs_divider_gain / (ADC_MAX * acs_volts_per_amp);
    const double volts_per_count = adc_reference_v * zmpt_voltage_scale / ADC_MAX;
    double sum_i_squared = 0, sum_v_squared = 0, sum_vi = 0;
    unsigned count = 0;
    const uint32_t start = board_ticks();
    do {
        uint16_t raw_i, raw_v;
        if (!read_settled(ADC_CURRENT_CHANNEL, &raw_i) ||
            !read_settled(ADC_VOLTAGE_CHANNEL, &raw_v)) {
            return false;
        }
        const double amps = (raw_i - offsets->current_adc) * amps_per_count;
        const double volts = (raw_v - offsets->voltage_adc) * volts_per_count;
        sum_i_squared += amps * amps;
        sum_v_squared += volts * volts;
        sum_vi += volts * amps;
        ++count;
        board_delay_us(8);
    } while (board_ticks() - start < SAMPLE_WINDOW_US * CORE_CYCLES_PER_US);

    readings->rms_amps = sqrt(sum_i_squared / count);
    readings->rms_volts = sqrt(sum_v_squared / count);
    readings->watts = sum_vi / count;
    return true;
}

/* The call sites use one to three decimal places. No heap or printf is needed. */
static unsigned format_decimal(char result[NUMBER_CAPACITY], double value, unsigned decimals)
{
    unsigned scale = 1;
    for (unsigned i = 0; i < decimals; ++i) {
        scale *= 10;
    }
    const bool negative = value < 0;
    const double rounded = (negative ? -value : value) * scale + 0.5;
    if (!(rounded < UINT32_MAX)) {
        result[0] = '#';
        result[1] = '\0';
        return 1;
    }
    const uint32_t scaled_value = (uint32_t)rounded;
    uint32_t integer = scaled_value / scale;
    char reversed[10];
    unsigned digits = 0;
    do {
        reversed[digits++] = (char)('0' + integer % 10u);
        integer /= 10u;
    } while (integer);

    unsigned length = 0;
    if (negative && scaled_value) {
        result[length++] = '-';
    }
    while (digits) {
        result[length++] = reversed[--digits];
    }
    result[length++] = '.';
    for (unsigned place = scale / 10u; place > 0; place /= 10u) {
        result[length++] = (char)('0' + (scaled_value / place) % 10u);
    }
    result[length] = '\0';
    return length;
}

static void serial_readings(const Readings *readings)
{
    char number[NUMBER_CAPACITY];
    board_serial_write("V: ");
    format_decimal(number, readings->rms_volts, 2);
    board_serial_write(number);
    board_serial_write(" V  I: ");
    format_decimal(number, readings->rms_amps, 3);
    board_serial_write(number);
    board_serial_write(" A  P: ");
    format_decimal(number, readings->watts, 2);
    board_serial_write(number);
    board_serial_write(" W\r\n");
}

static void display_field(char *field, unsigned width, double value, unsigned decimals)
{
    char number[NUMBER_CAPACITY];
    const unsigned length = format_decimal(number, value, decimals);
    for (unsigned i = 0; i < width; ++i) {
        field[i] = length > width ? '#' : (i < length ? number[i] : ' ');
    }
}

static bool display_readings(const Readings *readings)
{
    char first[]  = "V:       I:     ";
    char second[] = "P:       W      ";
    display_field(first + 2, 6, readings->rms_volts, 1);
    display_field(first + 11, 5, readings->rms_amps, 2);
    display_field(second + 2, 7, readings->watts, 1);
    return lcd_write_row(0, first) && lcd_write_row(1, second);
}

static void stop_after_adc_error(bool display_available)
{
    board_serial_write("ADC error. Reset to retry.\r\n");
    if (display_available) {
        lcd_write_row(0, "ADC error");
        lcd_write_row(1, "Reset to retry");
    }
    for (;;) {}
}

int main(void)
{
    board_init();
    bool display_available = lcd_init() && lcd_write_row(0, "Power Monitor") &&
                             lcd_write_row(1, "Zeroing sensors");
    if (!display_available) {
        board_serial_write("LCD unavailable. Continuing on serial.\r\n");
    }
    board_serial_write("Zeroing sensor offsets.\r\n");
    SensorOffsets offsets;
    if (!board_adc_init() || !read_offsets(&offsets)) {
        stop_after_adc_error(display_available);
    }

    uint32_t last_display = board_ticks() - DISPLAY_INTERVAL_US * CORE_CYCLES_PER_US;
    for (;;) {
        Readings readings;
        if (!measure(&offsets, &readings)) {
            stop_after_adc_error(display_available);
        }
        serial_readings(&readings);
        const uint32_t now = board_ticks();
        if (display_available && now - last_display >= DISPLAY_INTERVAL_US * CORE_CYCLES_PER_US) {
            last_display = now;
            display_available = display_readings(&readings);
            if (!display_available) {
                board_serial_write("LCD unavailable. Continuing on serial.\r\n");
            }
        }
        board_delay_us(10000);
    }
}
