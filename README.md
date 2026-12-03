# Smart Energy Meter

An STM32 classroom prototype that samples AC voltage and current and displays RMS voltage, RMS current, and real power on a 16×2 I²C LCD. The same measurements are sent over serial at 115200 baud.

## How it works

```mermaid
flowchart LR
    Voltage[ZMPT101B voltage sensor] --> MCU[STM32 ADC and measurement firmware]
    Current[ACS712 current sensor] --> MCU
    MCU --> LCD[16×2 I²C LCD]
    MCU --> Serial[Serial monitor]
```

At startup, the firmware estimates a baseline offset for each sensor. It then samples both analog inputs over 200 ms windows. It computes RMS voltage and current from the mean squares of the centered samples, and estimates real power from the mean of the paired voltage and current products.

| Component | Firmware role |
| --- | --- |
| STM32 | Samples two analog inputs at 12-bit resolution and computes the readings |
| ACS712 | Current sensor read on `A0` (`PA0` on the reference board) |
| ZMPT101B | Voltage sensor read on `A1` (`PA1` on the reference board) |
| 16×2 I²C LCD | Shows voltage, current, and power. The sketch uses address `0x27` |

## Build the firmware

The sketch compiled with Arduino CLI 1.5.1 for **Blue Pill F103C8** using STM32 Arduino core **2.12.0** and LiquidCrystal I2C **1.1.2**. The library declares AVR support and emits an architecture warning during compilation. The build completed successfully, and the LCD and sensors still need testing on hardware.

The original report does not establish the exact chip variant, so check the marking on your board before selecting a target for upload.

### Arduino IDE 2

1. Install [STM32 support for Arduino](https://github.com/stm32duino/Arduino_Core_STM32/wiki/Getting-Started) using Boards Manager. Select version **2.12.0** for the reference build.
2. In Library Manager, install **LiquidCrystal I2C 1.1.2** by Frank de Brabander.
3. Open [SmartEnergyMeter.ino](firmware/SmartEnergyMeter/SmartEnergyMeter.ino), select **Generic STM32F1 series** and **BluePill F103C8**, and click **Verify**.

### Arduino CLI

Run these commands from the repository root:

```sh
stm32_index='https://github.com/stm32duino/BoardManagerFiles/raw/main/package_stmicroelectronics_index.json'
arduino-cli core update-index --additional-urls "$stm32_index"
arduino-cli core install STMicroelectronics:stm32@2.12.0 --additional-urls "$stm32_index"
arduino-cli lib install 'LiquidCrystal I2C@1.1.2'
arduino-cli compile --fqbn 'STMicroelectronics:stm32:GenF1:pnum=BLUEPILL_F103C8' firmware/SmartEnergyMeter
```

## Prototype scope

- The sketch was recovered from the project report. This copy explicitly selects 12-bit ADC reads and starts without waiting for a serial connection. It retains the original measurement formulas and calibration constants.
- The sensor scaling values are specific to the prototype. Bench validation is needed for the ADC input range, sensor calibration, and the error from sampling the channels sequentially. Use an isolated, low-voltage setup for bench tests. Keep mains voltage off solderless breadboards and STM32 pins.
- The available firmware covers voltage, current, and real power. Energy accumulation in Wh or kWh, wireless telemetry, and cloud logging were discussed in the report but are outside the recovered sketch.

## Credits

Semester 5 Advanced Microcontroller team project, Electronics and Communication Engineering, Government Engineering College, Bharuch, academic year 2025–26. Project team: Nai Hitanshu, Nandini Tiwari, Nitin Mourya, and Aditya Panchal. Guided by Prof. Devendra R. Patel.
