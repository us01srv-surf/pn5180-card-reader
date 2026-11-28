# The wiring of the reader

## The parts

* a PN5180 module with an antenna, the common breakout with the pins `5V`, `3V3`, `GND`,
  `RST`, `BUSY`, `NSS`, `MOSI`, `MISO`, `SCK` and `IRQ`,
* an ESP32-S3 with 16 MB of flash and 8 MB of PSRAM (N16R8), a board with a USB port is
  the easiest, the USB port of the chip is the console of the reader,
* a cable for the SPI bus, keep it short, the clock of the bus is 1 MHz.

## The table

| The PN5180 | The ESP32-S3 | What it is |
| ---------- | ------------ | ---------- |
| 5V        | 5V           | the power of the transmitter, the current is up to 450 mA |
| 3V3       | 3V3          | the power of the logic, many modules have a regulator that needs the 5V |
| GND       | GND          | the ground of the module and of the board have to be connected |
| RST       | GPIO 4       | the reset of the chip, low is active |
| NSS       | GPIO 5       | the chip select of the SPI bus |
| MOSI      | GPIO 6       | the data to the chip |
| MISO      | GPIO 7       | the data from the chip |
| SCK       | GPIO 8       | the clock of the SPI bus |
| BUSY      | GPIO 9       | the chip is busy, it is an output of the chip |
| IRQ       | GPIO 10      | optional, the reader polls the chip when it is not connected |
| REQ       | GPIO 11      | only needed to write the firmware into the chip |

The pins are in `main/reader_config.h`.

## The SD card

The SD card holds the records of the captured cards. It has its own SPI bus, so it does
not slow the reader down:

| The SD card | The ESP32-S3 | What it is |
| ----------- | ------------ | ---------- |
| CS         | GPIO 12      | the chip select of the card |
| MOSI       | GPIO 11      | the data to the card |
| MISO       | GPIO 13      | the data from the card |
| SCK        | GPIO 14      | the clock of the bus |
| VCC        | 3V3          | the power of the card |
| GND        | GND          | |

The card is a microSD card in a holder, the contacts of the holder are soldered or glued
to the board. A card of up to 32 GB works, the file system has to be FAT.

The pins are in `components/storage/include/storage_config.h`.

## The network

The reader brings up an access point, the name `FreeNet` and the password `123456`. Join
the network and open `http://192.168.4.1` in the browser. The name and the password can
be changed in the interface or over the serial console, they are kept in the flash of the
board.

The access point takes the power of the radio of the board, the reader is slower while
the radio is on, the capture of the cards takes a little longer then.


## The power

The transmitter of the PN5180 works with 5 V, the logic with 3.3 V. Many modules have a
regulator on the board that takes the 5 V and makes the 3.3 V. Feed such a module with
the 5 V of the board and leave the 3V3 pin of the module alone, otherwise the regulators
of the two boards work against each other.

The current of the transmitter is high when the field is on, up to 450 mA. The supply of
the board has to be able to give it, a USB port of a laptop is at the limit.

## The SPI bus

The bus runs with the mode 0 of the SPI, the clock is 1 MHz. The chip is a little slow
with a long cable, when the reader does not find a card a lower clock helps.

The chip uses the same bus for the radio and for the update of its firmware. The reader
writes the firmware into the chip before it starts the driver, so the bus is free at that
time.

## The pin REQ

The chip needs the "inner reader firmware" of NXP. Modules that come with it do not need
the pin REQ. When the firmware is written into the chip, the pin REQ is pulled high while
the chip is reset, that puts the chip into the mode in which the firmware can be
written.

Modules with a header of four pins (`GPO1`, `IRQ`, `AUX1`, `REQ`) have the pin. The
reader writes the firmware only when the image of the firmware is part of the build, see
the README.

## The USB port

The ESP32-S3 has a USB port in the chip itself. When the board routes `GPIO19` and
`GPIO20` to a USB connector, the console of the reader is this port and no adapter is
needed. The port shows up as `/dev/ttyACM0` on Linux, as `COM3` on Windows.

Boards without a USB port for the chip need an adapter with a serial port for the
console. The reader then uses the serial port of the board, the speed is 115200 baud.

## The check of the wiring

After the firmware is written into the board, open the console and try:

```
status
selftest
scan
```

`status` shows the version of the firmware of the chip, `selftest` switches the field of
the reader on and off and `scan` looks for a card. When `status` reports that the chip
does not answer, the wiring or the power is wrong.
