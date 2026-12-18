# serprog-f405 — flashrom serprog programmer on an STM32F405 flight controller

English | [Русский](README.ru.md)

Firmware that turns a Vyriy F405 V5.1 flight controller into a USB programmer for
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
| 4 | `O_SPIOP` — reading SPI flash chips | ✔ |
| 4.1 | `S_SPI_FREQ` — SPI clock from 164 kHz to 21 MHz | ✔ |
| 4.2 | `S_PIN_STATE` — release SCK, MOSI and CS (inputs, high-Z) | ✔ |
| 5 | EDI access to ENE KB9012 (read-only), via flashrom's `KB9012 (EDI)` driver | ✔ |
| 6 | I2C/SMBus on I2C1 (PB8/PB9) — read-word + block read (battery telemetry and identity) | ✔ |
| 7 | Smart-battery service — write-word/byte (`0x83`/`0x85`), 2-word unseal (`0x86`) and 32-byte block write (`0x87`) built and verified; gauge identified as a TI bq8055a; unseal blocked on the pack's OEM key, not on code | partial |

flashrom reads SPI flash chips, and the dump matches the reference image at every SPI clock
up to 21 MHz. A full read of an 8 MiB W25Q64JV takes 1 min 26 s at 2.6 MHz and about 1 min 6 s
at 10.5 or 21 MHz: above ~10 MHz the per-byte HAL call and USB are the limit, not the SPI clock.

The 128 KB firmware of an ENE KB9012 embedded controller was read over EDI on a Lenovo G580
board (Compal LA-7981P) in 3 min 19 s at 164 kHz; two reads gave identical images.
The LED on PC13 blinks slowly when idle and fast while a transfer is running.

## Hardware

| | |
|---|---|
| Board | Vyriy F405 V5.1 (flight controller, marked `F405V5.1` on the PCB) |
| MCU | STM32F405RGT6, 168 MHz from an 8 MHz crystal |
| USB | USB-C on the board, CDC ACM (`0483:5740`) |

### Pinout

| Signal | MCU pin | Board pad | Note |
|---|---|---|---|
| SPI2 SCK | PB10 | M7 | 200 Ω series resistor on the board |
| SPI2 MOSI | PB15 | S1 | |
| SPI2 MISO | PB14 | wire straight to PB14 | **not** the CAM pad, see below |
| Flash CS | PA15 | M8 | 200 Ω series resistor on the board |
| I2C1 SCL | PB8 | SCL | pull-ups on the board |
| I2C1 SDA | PB9 | SDA | pull-ups on the board |
| Debug UART TX (115200 8N1) | PA9 | T1 | |
| GND | — | any G | |
| 3.3 V for the flash chip | — | 3V3 | |
| LED | PC13 | on board | |

SPI2 runs at 2.625 MHz (APB1 42 MHz / 16), mode 0. MISO has the internal pull-up enabled,
so a chip that does not answer reads as `FF`, not as random data.

The on-board gyro, OSD and SD card chip selects (PA4, PB12, PC14) are held high so that they stay off the bus.

**CAM pad.** In Betaflight the CAM pad is `CAMERA_CONTROL` on PB14, but it is not a plain
connection: the camera-control network on the board (tens of kΩ in series, a low resistance to
GND behind it) keeps MISO stuck at `00`. Solder the MISO wire to the round test point to the right of
the MCU, next to the USB connector: it is connected straight to PB14 (~0 Ω). If you would rather
solder to the PB14 pin itself, use a thin wire and fix it with a drop of glue. Pin numbers of the LQFP64 package go **counter-clockwise** from the pin 1 dot,
viewed from the top: PB14 is pin 35, the third pin from the bottom on the right side.

The full Betaflight `resource` dump of this board is in [docs/vyriy_f405_v5_resources.txt](docs/vyriy_f405_v5_resources.txt).

### Flash chip wiring (SOIC-8, W25Qxx and compatible)

| Flash pin | Signal | Board |
|---|---|---|
| 1 | /CS | M8 |
| 2 | DO | PB14 (MISO) |
| 3 | /WP | 3V3 |
| 4 | GND | G |
| 5 | DI | S1 (MOSI) |
| 6 | CLK | M7 |
| 7 | /HOLD | 3V3 |
| 8 | VCC | 3V3 |

/WP and /HOLD must not float: a floating /HOLD pauses the chip and it reads as `FF FF FF`.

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

JEDEC ID test (stage 4): with a flash chip wired up, the boot output is
```
boot
JEDEC ID:  EF 40 17
```
`EF 40 17` is a Winbond W25Q64 (manufacturer `EF`, type `40`, size 2^0x17 = 8 MiB).
`FF FF FF` means the chip does not answer (check /CS, DI, CLK, /HOLD);
`00 00 00` means MISO is held low (wrong pad, or the CAM pad, see Pinout).

Reference image for dump tests: [dumps/test_random.bin](dumps/test_random.bin) (8 MiB of random data,
written to a W25Q64 with a T48 programmer). A dump read from that chip must have the same hash
as the one in [dumps/sha256.txt](dumps/sha256.txt):
```sh
flashrom -p serprog:dev=/dev/ttyACM0 -c "W25Q64JV-.Q" -r dump.bin
sha256sum dump.bin
cat dumps/sha256.txt
```
W25Q64 revisions share the same JEDEC ID, so flashrom asks for the chip name with `-c`.

The SPI clock is set with `spispeed`, e.g. `-p serprog:dev=/dev/ttyACM0,spispeed=11M`.
The firmware picks the fastest clock that does not exceed the request (42 MHz / 2…256),
so ask slightly above the wanted step: `6M` gives 5.25 MHz, `11M` gives 10.5 MHz, `21M` gives 21 MHz.

When flashrom exits it sends `S_PIN_STATE 0`: SCK, MOSI and CS become inputs, so the programmer
does not drive the target's lines. On a bare test chip these lines then float; add a 10 kΩ pull-up
from /CS to 3V3 if you want the chip to stay deselected.

USB loopback test (stage 2, needs the old echo firmware):
```sh
stty -F /dev/ttyACM0 raw -echo
head -c 100000 /dev/urandom > in.bin
cat /dev/ttyACM0 > out.bin &
cat in.bin > /dev/ttyACM0; sleep 1; kill %1
cmp in.bin out.bin && ls -l out.bin
```
`cmp` prints nothing, `out.bin` is 100000 bytes, the UART shows `lost 0`.

## Reading an ENE KB9012 over EDI

EDI is the KB9012's debug interface. It uses four keyboard-matrix pins of the EC, so on a laptop
it can be reached on the keyboard connector without desoldering anything.

| EC pin | Matrix line | EDI signal | Programmer |
|---|---|---|---|
| 59 | KSI4 | CS | M8 (PA15) |
| 60 | KSI5 | CLK | M7 (PB10) |
| 61 | KSI6 | MOSI | S1 (PB15) |
| 62 | KSI7 | MISO | PB14 |
| 42 | KSO3 | test mode, tie to GND | — |
| GND | | | G |

On the Lenovo G580 (Compal LA-7981P) these lines are on JKB1 (keyboard connector, 30 pins) and on
the unpopulated footprint JKB2 next to it (24 pins), which is easier to solder to:

| Signal | JKB1 pin | JKB2 pad |
|---|---|---|
| KSI7 (MISO) | 2 | 23 |
| KSI6 (MOSI) | 3 | 22 |
| KSI4 (CS) | 5 | 20 |
| KSI5 (CLK) | 6 | 19 |
| KSO3 (pin 42) | 18 | 7 |
| GND | 27–30, tabs | tabs 25, 26 |

JKB2 pad 24 is marked on the silkscreen. Check every wire against the EC pins with a continuity tester.

The stock KB9012 firmware disables EDI at boot, so pin 42 must be grounded **before** the EC gets power:
then the 8051 core does not start and EDI stays available. The EC is powered by the laptop's own
adapter (battery removed, laptop off); do not feed 3.3 V from the programmer.

When flashrom finishes, it disables EDI and releases the programmer's lines. For every new session:

1. Unplug the adapter for 3–5 minutes (20 s is not enough), then plug it in fully.
2. Turn the lines on and probe until the EC answers `5f 50 c3`
   (`5f` = busy, `50` = ready, `c3` = hardware version register at 0xFF00):
   ```sh
   ./tools/sp.sh '\x14\x10\x98\x02\x00' 5    # 170 kHz
   ./tools/sp.sh '\x15\x01' 1                 # S_PIN_STATE 1
   ./tools/sp.sh '\x13\x04\x00\x00\x08\x00\x00\x30\x00\xff\x00' 9
   ```
   The first answer after power-up may be `00`; repeat the probe. Only `ff` means the EC is not
   in EDI mode (power or pin 42), only `00` usually means the EC has no power.
3. Read:
   ```sh
   flashrom -p serprog:dev=/dev/ttyACM0,spispeed=170k -c "KB9012 (EDI)" -r ec.bin
   ```

Use read only (`-r`). Do not erase or write the EC with this setup.

## SMBus / I2C — reading a smart battery

`S_CMD_X_SMB_RD` (0x81) performs an SMBus read-word over I2C1 (PB8 = SCL,
PB9 = SDA, 100 kHz), to read a Smart Battery (SBS) directly, bypassing the host.

- Request: `0x81 <addr> <cmd>` — `addr` is the **8-bit** I2C address
  (battery = `0x16`, i.e. 7-bit `0x0B` shifted left); `cmd` is the SBS register.
- Reply: `ACK <status> <lo> <hi>` — `status` is the HAL result
  (0 = OK, 1 = error/NACK, 2 = busy, 3 = timeout). On OK the word is
  `lo | (hi << 8)`, little-endian.

Standard registers read this way: Voltage `0x09` (mV), Temperature `0x08`
(0.1 K), Current `0x0A` (mA, signed), RelativeSOC `0x0D` (%),
FullChargeCapacity `0x10`, CycleCount `0x17`, DesignCapacity `0x18`.

**STM32F4 I2C note.** The F4 I2C-v1 peripheral leaves its BUSY flag stuck
after a NACK (e.g. an unsupported register), and every later transfer then
returns HAL_BUSY. The firmware recovers by re-initialising I2C1
(`HAL_I2C_DeInit` / `HAL_I2C_Init`) after any non-OK status, so an
unsupported register returns a clean NACK instead of wedging the bus.

Block read (`S_CMD_X_SMB_BLK`, 0x82) returns an SMBus block: request
`0x82 <addr> <cmd>`, reply `ACK <status> <n> <n data bytes>` (status 0x00 OK /
0xFF error). It reads the count byte first, then exactly N bytes, so short blocks no
longer over-read the F4. Used for the identity strings: ManufacturerName `0x20`,
DeviceName `0x21`, DeviceChemistry `0x22`, and ManufacturerData `0x23` (which on the
stock pack carries the per-cell voltages).

On a Lenovo G580 battery (connector JBATT1): pins 1–2 = B+, pins 8–9 = GND;
SMBus clock (`EC_SMCA`) and data (`EC_SMDA`) are two of the middle contacts.
Wire SCL → clock, SDA → data, G → B−.

## SMBus writes and service mode (stage 7)

Four write commands drive the gauge directly:

- `S_CMD_X_SMB_WR` (0x83) — SMBus **write-word**. Request `0x83 <addr> <cmd> <lo> <hi>`,
  reply `ACK <status>`.
- `S_CMD_X_SMB_WB` (0x85) — SMBus **write-byte**. Request `0x85 <addr> <cmd> <data>`,
  reply `ACK <status>`.
- `S_CMD_X_SMB_UNSEAL` (0x86) — write **two key words** to `ManufacturerAccess` (0x00),
  back to back. Request `0x86 <a_lo> <a_hi> <b_lo> <b_hi> <with_pec>`, reply `ACK <status>`.
- `S_CMD_X_SMB_WBLK` (0x87) — fixed **32-byte block write**. Request
  `0x87 <cmd> <32 data bytes> <with_pec>`, reply `ACK <status>`.

`0x86` and `0x87` carry no `<addr>` byte: the gauge address is fixed at `0x16` in the
firmware. `with_pec` (0/1) tells the firmware whether to append the CRC-8 PEC.

`status` is 0x00 on success, otherwise a signed error code sent as an unsigned byte
(low byte of two's complement), telling you where the transfer stopped:

| status | code | where it failed |
|---|---|---|
| 0x00 | 0 | OK |
| 0xFF | −1 | bus busy at start |
| 0xFE | −2 | START (SB) timeout |
| 0xFD | −3 | NACK on the address |
| 0xFA | −6 | NACK on the command byte |
| 0xF9 | −7 | NACK on the first data byte |
| 0xF7 | −9 | NACK on the last data byte |
| 0xF6 | −10 | stop/BTF timeout |

(The read commands keep their own status byte: `0x81` returns the HAL result 0–3, and
`0x82` returns 0x00/0xFF — the encodings differ per command.)

**What the gauge allows while sealed.** Writing a standard SBS register works: a
write-word to `AtRate` (0x04) returns 0x00. Writing the control register
`ManufacturerAccess` (0x00) does not — the gauge ACKs the command and earlier bytes
but NACKs the final byte (status 0xF7), i.e. it accepts the frame and refuses to
commit it. So the gauge is sealed on its control / data-flash channel while ordinary
registers stay open.

**Unseal.** The gauge is a TI bq8055a (bq8030/8050 family: SBS 1.1 + PEC). On this
family the sealed→unsealed transition is a **2-word key written to `ManufacturerAccess`
(0x00)**, which `0x86` does. The datasheet default keys (`0x0414` / `0x3672`) are NACKed,
so the pack's OEM (Lenovo) changed them. A host-side probe
([tools/bq_unseal.py](tools/bq_unseal.py)) also checked for a SHA-1 challenge/response
unseal (present on newer bq30z/bq40z gauges): no register returns an HMAC-shaped
response, so this chip exposes no reachable SHA-1 unseal — the lock is the unknown
2-word OEM key, and brute-forcing 32 bits over SMBus is not practical.

So the write path and the unseal command are built and verified, but service mode
(unseal → clear-PF → reset) is blocked on the pack's OEM key rather than on any missing
code. Read access to the battery is complete; this is where the write side stands.

## License

GPL-3.0-or-later. See [LICENSE](LICENSE).
