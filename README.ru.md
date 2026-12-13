# serprog-f405 — программатор flashrom (serprog) на полётном контроллере STM32F405

[English](README.md) | Русский

Прошивка превращает полётный контроллер Vyriy F405 V5 в USB-программатор для
[flashrom](https://www.flashrom.org/) по
[протоколу serprog](https://www.flashrom.org/supported_hw/supported_prog/serprog/serprog-protocol.html).
Написана с нуля на STM32CubeMX + HAL, собирается через CMake.

Конечная цель — прочитать прошивку EC ENE KB9012 через интерфейс EDI (только чтение)
в рамках исследования Lenovo G580 из проекта [ecmon](https://github.com/rockstar177/ecmon).

## Состояние

В разработке.

| Этап | Что | Состояние |
|---|---|---|
| 1 | Тактирование, светодиод, отладочный вывод в UART | ✔ |
| 2 | USB CDC с кольцевыми буферами RX/TX и управлением потоком (NAK) | ✔ |
| 3 | Команды опроса serprog (`NOP`, `Q_IFACE`, `Q_CMDMAP`, `Q_PGMNAME`, …) | ✔ |
| 4 | `O_SPIOP`, `S_SPI_FREQ`, `S_PIN_STATE` — чтение SPI-флешек | в планах |
| 5 | Доступ по EDI к ENE KB9012 (только чтение) | в планах |
| 6 | I2C/SMBus доступ по I2C1 (PB8/PB9), например чтение параметров батареи ноутбука | в планах |

flashrom опрееляет программатор; SPI операции ещё не реализованы.

## Железо

| | |
|---|---|
| Плата | Vyriy F405 V5 (полётный контроллер) |
| МК | STM32F405RGT6, 168 МГц от кварца 8 МГц |
| USB | USB-C на плате, CDC ACM (`0483:5740`) |

### Распиновка

| Сигнал | Вывод МК | Площадка на плате |
|---|---|---|
| SPI2 SCK | PB10 | M7 |
| SPI2 MOSI | PB15 | M5 |
| SPI2 MISO | PB14 | CAM |
| CS флешки | PA15 | M8 |
| TX отладочного UART (115200 8N1) | PA9 | T1 |
| GND | — | любая G |
| Светодиод | PC13 | на плате |

Выводы CS гироскопа, OSD и SD-карты на плате (PA4, PB12, PC14) держатся в высоком уровне, чтобы эти микросхемы не мешали на шине.

Логические уровни — 3,3 В. Не подключайте площадки питания программатора (5 В или 3,3 В) к плате, у которой есть своё питание.

## Сборка

HAL, CMSIS и USB-библиотеки ST в репозитории нет. Сначала их нужно сгенерировать:

1. Открыть `serprog_f405.ioc` в STM32CubeMX и нажать **Generate Code**
   (Project Manager → Toolchain: CMake). Код между метками `USER CODE` сохраняется.
2. Сконфигурировать и собрать:
   ```sh
   cmake -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/gcc-arm-none-eabi.cmake
   cmake --build build
   ```
   `serprog_f405.bin` появится в папке сборки рядом с `.elf`.

## Прошивка

Разъёма SWD на плате нет, поэтому используется встроенный DFU-загрузчик STM32:

1. Зажать кнопку **BOOT** и подключить USB. `lsusb` должен показать `0483:df11`.
2. Прошить:
   ```sh
   cmake --build build --target flash
   ```
   или вручную:
   ```sh
   dfu-util -a 0 -s 0x08000000:leave -D build/serprog_f405.bin
   ```

Чтобы `dfu-util` работал без `sudo`, добавьте правило udev `/etc/udev/rules.d/50-stm32-dfu.rules`:
```
SUBSYSTEM=="usb", ATTRS{idVendor}=="0483", ATTRS{idProduct}=="df11", TAG+="uaccess"
```

Прошивка заменяет Betaflight на плате. Betaflight можно вернуть в любой момент через Betaflight Configurator в режиме DFU.

## Проверка

Отладочный вывод (сообщение о старте и счётчик потерянных байт) идёт в UART1 на 115200:
```sh
picocom -b 115200 /dev/ttyUSB0
```

Проверка USB-эха (этап 2):
```sh
stty -F /dev/ttyACM0 raw -echo
head -c 100000 /dev/urandom > in.bin
cat /dev/ttyACM0 > out.bin &
cat in.bin > /dev/ttyACM0; sleep 1; kill %1
cmp in.bin out.bin && ls -l out.bin
```
`cmp` ничего не выводит, `out.bin` — 100000 байт, в UART — `lost 0`.

## Лицензия

GPL-3.0-or-later. См. [LICENSE](LICENSE).
