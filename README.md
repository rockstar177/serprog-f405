# serprog-f405 — flashrom serprog programmer on an STM32F405 flight controller

English | [Русский](README.ru.md)

Firmware that turns a Vyriy F405 V5 flight controller into a USB programmer for
[flashrom](https://www.flashrom.org/) using the
[serprog protocol](https://www.flashrom.org/supported_hw/supported_prog/serprog/serprog-protocol.html).
Written from scratch on STM32CubeMX + HAL, built with CMake.

The end goal is to read the firmware of an ENE KB9012 embedded controller over its EDI interface
(read-only), as part of the [ecmon](https://github.com/rockstar177/ecmon) research on the Lenovo G580.

## Status

Work in progress.

| Stage | What | State |
|---|---|---|
| 1 | Clocks, LED, UART debug output | ✔ |
| 2 | USB CDC with RX/TX ring buffers and flow control (NAK) | ✔ |
| 3 | serprog query commands (`NOP`, `Q_IFACE`, `Q_CMDMAP`, `Q_PGMNAME`, …) | ✔ |
| 4 | `O_SPIOP`, `S_SPI_FREQ`, `S_PIN_STATE` — reading SPI flash chips | planned |
| 5 | EDI access to ENE KB9012 (read-only) | planned |
| 6 | I2C/SMBus access on I2C1 (PB8/PB9), e.g. reading a smart battery | planned |

flashrom detects the programmer; SPI operations are not implemented yet.

## Hardware

| | |
|---|---|
| Board | Vyriy F405 V5 (flight controller) |
| MCU | STM32F405RGT6, 168 MHz from an 8 MHz crystal |
| USB | USB-C on the board, CDC ACM (`0483:5740`) |

### Pinout

| Signal | MCU pin | Board pad |
|---|---|---|
| SPI2 SCK | PB10 | M7 |
| SPI2 MOSI | PB15 | M5 |
| SPI2 MISO | PB14 | CAM |
| Flash CS | PA15 | M8 |
| Debug UART TX (115200 8N1) | PA9 | T1 |
| GND | — | any G |
| LED | PC13 | on board |

The on-board gyro, OSD and SD card chip selects (PA4, PB12, PC14) are held high so that they stay off the bus.

Logic levels are 3.3 V. Do not connect the programmer's 5 V or 3.3 V supply pads to a board that is powered on its own.

## Building

The ST HAL, CMSIS and USB middleware are not in this repository. Generate them first:

1. Open `serprog_f405.ioc` in STM32CubeMX and press **Generate Code**
   (Project Manager → Toolchain: CMake). Code between `USER CODE` markers is preserved.
2. Configure and build:
   ```sh
   cmake -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/gcc-arm-none-eabi.cmake
   cmake --build build
   ```
   `serprog_f405.bin` is created next to the `.elf` in the build directory.

## Flashing

The board has no SWD connector, so the built-in STM32 DFU bootloader is used:

1. Hold the **BOOT** button and plug in USB. `lsusb` should show `0483:df11`.
2. Flash:
   ```sh
   cmake --build build --target flash
   ```
   or by hand:
   ```sh
   dfu-util -a 0 -s 0x08000000:leave -D build/serprog_f405.bin
   ```

To use `dfu-util` without `sudo`, add a udev rule `/etc/udev/rules.d/50-stm32-dfu.rules`:
```
SUBSYSTEM=="usb", ATTRS{idVendor}=="0483", ATTRS{idProduct}=="df11", TAG+="uaccess"
```

This replaces Betaflight on the board. Betaflight can be restored at any time from Betaflight Configurator in DFU mode.

## Testing

Debug output (boot message and the lost-bytes counter) goes to UART1 at 115200 baud:
```sh
picocom -b 115200 /dev/ttyUSB0
```

USB loopback test (stage 2):
```sh
stty -F /dev/ttyACM0 raw -echo
head -c 100000 /dev/urandom > in.bin
cat /dev/ttyACM0 > out.bin &
cat in.bin > /dev/ttyACM0; sleep 1; kill %1
cmp in.bin out.bin && ls -l out.bin
```
`cmp` prints nothing, `out.bin` is 100000 bytes, the UART shows `lost 0`.

## License

GPL-3.0-or-later. See [LICENSE](LICENSE).
