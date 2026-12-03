#include <stdint.h>

extern uint32_t _estack, _sidata, _sdata, _edata, _sbss, _ebss;
int main(void);

static void Default_Handler(void)
{
    for (;;) {}
}

void Reset_Handler(void)
{
    const uint32_t *source = &_sidata;
    for (volatile uint32_t *data = &_sdata; data != &_edata; ++data) {
        *data = *source++;
    }
    for (volatile uint32_t *bss = &_sbss; bss != &_ebss; ++bss) {
        *bss = 0;
    }

    main();
    Default_Handler();
}

#define DEFAULT_VECTOR (uintptr_t)Default_Handler
#define DEFAULT_4 DEFAULT_VECTOR, DEFAULT_VECTOR, DEFAULT_VECTOR, DEFAULT_VECTOR

/* This firmware polls peripherals and never enables external IRQs. */
__attribute__((section(".isr_vector"), used))
static const uintptr_t vectors[] = {
    (uintptr_t)&_estack, (uintptr_t)Reset_Handler,
    DEFAULT_4, DEFAULT_VECTOR, 0, 0, 0, 0,
    DEFAULT_VECTOR, DEFAULT_VECTOR, 0, DEFAULT_VECTOR, DEFAULT_VECTOR,
    /* IRQ 0 through 42 on the medium-density STM32F103. */
    DEFAULT_4, DEFAULT_4, DEFAULT_4, DEFAULT_4, DEFAULT_4,
    DEFAULT_4, DEFAULT_4, DEFAULT_4, DEFAULT_4, DEFAULT_4,
    DEFAULT_VECTOR, DEFAULT_VECTOR, DEFAULT_VECTOR
};
