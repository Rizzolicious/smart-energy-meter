# Smart Energy Meter

An STM32 classroom prototype that samples AC voltage and current and displays RMS voltage, RMS current, and real power on a 16×2 I²C LCD. The firmware is written in bare-metal C. It also sends the readings over serial at 115200 baud.

## How it works

```mermaid
flowchart LR
    Voltage[ZMPT101B voltage sensor] --> MCU[STM32 ADC and measurement firmware]
    Current[ACS712 current sensor] --> MCU
    MCU --> LCD[16×2 I²C LCD]
    MCU --> Serial[Serial monitor]
```

At startup, the firmware estimates a baseline offset for each sensor. It then samples both analog inputs over 200 ms windows. It computes RMS voltage and current from the mean squares of the centered samples, and estimates real power from the mean of the paired voltage and current products.

## Build the firmware

The reference target is **Blue Pill STM32F103C8** with the internal 8 MHz HSI clock, 64 KiB of flash, and 20 KiB of RAM. The original report does not establish the exact chip variant. Confirm the chip marking before flashing.

Install GNU Make and the [Arm GNU Toolchain](https://developer.arm.com/downloads/-/arm-gnu-toolchain-downloads) for `arm-none-eabi`, including Newlib Nano. From the repository root run:

```sh
make
```

The build creates `build/smart-energy-meter.elf` and `build/smart-energy-meter.bin`. For an SWD programmer, load the ELF or write the binary at `0x08000000` and reset the board. Ensure the board is configured to boot user flash. The build was verified with Arm GCC 14.2.1. Flashing and the physical sensors and display still need bench testing.

## Reference pin assignments

| Component | Assignment |
| --- | --- |
| ACS712 current sensor | `PA0 / ADC1_IN0`. The calibration assumes the original 3:1 voltage divider |
| ZMPT101B voltage sensor | `PA1 / ADC1_IN1` |
| 16×2 LCD PCF8574 backpack | `PB6` SCL, `PB7` SDA, 7-bit address `0x27` |
| Serial output | `PA9 / USART1_TX`, 115200 baud, 8N1, 3.3 V UART logic |

If the LCD does not respond, the firmware continues reporting readings over serial. Confirm your backpack pin mapping, address, and pull-up voltages before connecting it. See [ST's reference manual](https://www.st.com/resource/en/reference_manual/cd00171190-stm32f101xx-stm32f102xx-stm32f103xx-stm32f105xx-and-stm32f107xx-advanced-arm-based-32-bit-mcus-stmicroelectronics.pdf) for the STM32 peripheral details.

## Prototype scope

- The C firmware ports the 12-bit ADC measurements, sensor scaling, and LCD display from the original sketch. Firmware startup and the ADC, UART, and LCD drivers are included in the C sources. The original Arduino version is available in the Git history.
- Start with zero measurement inputs when the firmware estimates sensor offsets. Confirm the ADC input range, calibration constants, and the power measurement error from sequential sampling on the bench. Use an isolated low-voltage source for testing. Keep mains voltage off solderless breadboards and STM32 pins.
- The available firmware covers voltage, current, and real power. Energy accumulation in Wh or kWh, wireless telemetry, and cloud logging were discussed in the report and remain outside the firmware scope.

## Credits

Semester 5 Advanced Microcontroller team project, Electronics and Communication Engineering, Government Engineering College, Bharuch, academic year 2025–26. Project team: Nai Hitanshu, Nandini Tiwari, Nitin Mourya, and Aditya Panchal. Guided by Prof. Devendra R. Patel.
