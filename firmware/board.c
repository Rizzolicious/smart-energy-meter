#include "board.h"

/* Register addresses and fields are from ST RM0008 and the Cortex-M3 TRM. */
#define REGISTER(address) (*(volatile uint32_t *)(address))
#define BIT(n) (1u << (n))

#define RCC_CFGR    REGISTER(0x40021004u)
#define RCC_APB2ENR REGISTER(0x40021018u)
#define GPIOA_CRL   REGISTER(0x40010800u)
#define GPIOA_CRH   REGISTER(0x40010804u)
#define GPIOB_CRL   REGISTER(0x40010C00u)
#define GPIOB_IDR   REGISTER(0x40010C08u)
#define GPIOB_BSRR  REGISTER(0x40010C10u)
#define ADC1_SR     REGISTER(0x40012400u)
#define ADC1_CR2    REGISTER(0x40012408u)
#define ADC1_SMPR2  REGISTER(0x40012410u)
#define ADC1_SQR3   REGISTER(0x40012434u)
#define ADC1_DR     REGISTER(0x4001244Cu)
#define USART1_SR   REGISTER(0x40013800u)
#define USART1_DR   REGISTER(0x40013804u)
#define USART1_BRR  REGISTER(0x40013808u)
#define USART1_CR1  REGISTER(0x4001380Cu)
#define CORE_DEMCR  REGISTER(0xE000EDFCu)
#define DWT_CTRL    REGISTER(0xE0001000u)
#define DWT_CYCCNT  REGISTER(0xE0001004u)

#define ADC_POWER_ON   BIT(0)
#define ADC_CALIBRATE  BIT(2)
#define ADC_RESET_CAL  BIT(3)
#define ADC_EOC        BIT(1)
#define ADC_SOFTWARE_TRIGGER ((7u << 17) | BIT(20))
#define ADC_START      BIT(22)
#define PIN_SCL        BIT(6)
#define PIN_SDA        BIT(7)

enum { CORE_CLOCK_HZ = 8000000, SERIAL_BAUD = 115200, BUS_HALF_PERIOD_US = 5 };

uint32_t board_ticks(void)
{
    return DWT_CYCCNT;
}

void board_delay_us(uint32_t microseconds)
{
    const uint32_t start = board_ticks();
    while (board_ticks() - start < microseconds * CORE_CYCLES_PER_US) {}
}

static bool wait_for_bits(volatile const uint32_t *reg, uint32_t mask, uint32_t expected)
{
    const uint32_t start = board_ticks();
    while ((*reg & mask) != expected) {
        if (board_ticks() - start >= 1000u * CORE_CYCLES_PER_US) {
            return false;
        }
    }
    return true;
}

void board_init(void)
{
    /* Use the reset clock tree: 8 MHz HSI, AHB/APB2 undivided. */
    CORE_DEMCR |= BIT(24); /* TRCENA */
    DWT_CYCCNT = 0;
    DWT_CTRL |= BIT(0);

    RCC_APB2ENR |= BIT(2) | BIT(3) | BIT(9) | BIT(14);
    (void)RCC_APB2ENR;
    GPIOA_CRL &= ~0xFFu; /* PA0/PA1 analog input. */
    GPIOA_CRH = (GPIOA_CRH & ~(0xFu << 4)) | (0xAu << 4); /* PA9 USART1 TX. */
    GPIOB_BSRR = PIN_SCL | PIN_SDA;
    GPIOB_CRL = (GPIOB_CRL & 0x00FFFFFFu) | 0x66000000u; /* PB6/PB7 open drain. */

    USART1_BRR = (CORE_CLOCK_HZ + SERIAL_BAUD / 2u) / SERIAL_BAUD;
    USART1_CR1 = BIT(13) | BIT(3); /* UART enabled, transmit only, 8N1. */
}

bool board_adc_init(void)
{
    RCC_CFGR &= ~(3u << 14); /* ADC clock = PCLK2 / 2. */
    ADC1_SMPR2 = (5u << 3) | 5u; /* 55.5 cycles on channels 0 and 1. */
    ADC1_CR2 = ADC_POWER_ON;
    board_delay_us(10);
    ADC1_CR2 |= ADC_RESET_CAL;
    if (!wait_for_bits(&ADC1_CR2, ADC_RESET_CAL, 0)) {
        return false;
    }
    ADC1_CR2 |= ADC_CALIBRATE;
    if (!wait_for_bits(&ADC1_CR2, ADC_CALIBRATE, 0)) {
        return false;
    }
    ADC1_CR2 |= ADC_SOFTWARE_TRIGGER;
    return true;
}

bool board_adc_read(unsigned channel, uint16_t *sample)
{
    ADC1_SQR3 = channel;
    ADC1_CR2 |= ADC_START;
    if (!wait_for_bits(&ADC1_SR, ADC_EOC, ADC_EOC)) {
        return false;
    }
    *sample = (uint16_t)ADC1_DR;
    return true;
}

void board_serial_write(const char *text)
{
    while (*text) {
        while (!(USART1_SR & BIT(7))) {} /* TXE */
        USART1_DR = (uint8_t)*text++;
    }
}

static bool clock_high(void)
{
    GPIOB_BSRR = PIN_SCL;
    return wait_for_bits(&GPIOB_IDR, PIN_SCL, PIN_SCL);
}

static bool i2c_send(uint8_t data)
{
    for (unsigned i = 0; i < 8; ++i) {
        GPIOB_BSRR = (data & 0x80u) ? PIN_SDA : PIN_SDA << 16;
        board_delay_us(BUS_HALF_PERIOD_US);
        if (!clock_high()) {
            return false;
        }
        board_delay_us(BUS_HALF_PERIOD_US);
        GPIOB_BSRR = PIN_SCL << 16;
        data <<= 1;
    }

    GPIOB_BSRR = PIN_SDA;
    board_delay_us(BUS_HALF_PERIOD_US);
    if (!clock_high()) {
        return false;
    }
    board_delay_us(BUS_HALF_PERIOD_US);
    const bool acknowledged = !(GPIOB_IDR & PIN_SDA);
    GPIOB_BSRR = PIN_SCL << 16;
    return acknowledged;
}

bool board_i2c_write_byte(uint8_t address, uint8_t data)
{
    GPIOB_BSRR = PIN_SCL | PIN_SDA;
    if (!wait_for_bits(&GPIOB_IDR, PIN_SCL | PIN_SDA, PIN_SCL | PIN_SDA)) {
        return false;
    }

    board_delay_us(BUS_HALF_PERIOD_US);
    GPIOB_BSRR = PIN_SDA << 16; /* START */
    board_delay_us(BUS_HALF_PERIOD_US);
    GPIOB_BSRR = PIN_SCL << 16;
    const bool sent = i2c_send((uint8_t)(address << 1)) && i2c_send(data);

    GPIOB_BSRR = (PIN_SCL | PIN_SDA) << 16;
    board_delay_us(BUS_HALF_PERIOD_US);
    const bool clock_released = clock_high();
    board_delay_us(BUS_HALF_PERIOD_US);
    GPIOB_BSRR = PIN_SDA; /* STOP */
    board_delay_us(BUS_HALF_PERIOD_US);
    return sent && clock_released;
}
