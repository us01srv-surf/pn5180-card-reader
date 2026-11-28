# pn5180-card-reader

A reader of payment cards with a **PN5180** that is connected to an **ESP32-S3** (N16R8,
16 MB flash and 8 MB PSRAM). The firmware of the reader is built with ESP-IDF and the
build runs on GitHub, so no toolchain is needed on the computer.

The reader does what a payment terminal does until the first transaction: it finds the
card in the field of the antenna, reads the applications the card offers, selects the
application the card prefers and reads the records of that application.

It brings up an access point, a browser can reach it and change the settings of the
reader, every card that comes to the reader is captured, written into a file on the SD
card and pushed to the browser.

## The hardware

| The PN5180 | The ESP32-S3 | What it is |
| ---------- | ------------ | ---------- |
| 5V        | 5V           | the power of the transmitter |
| 3V3       | 3V3          | the power of the logic |
| GND       | GND          | |
| RST       | GPIO 4       | the reset of the chip, low is active |
| NSS       | GPIO 5       | the chip select of the SPI bus |
| MOSI      | GPIO 6       | the data to the chip |
| MISO      | GPIO 7       | the data from the chip |
| SCK       | GPIO 8       | the clock of the SPI bus |
| BUSY      | GPIO 9       | the chip is busy |
| IRQ       | GPIO 10      | optional, the reader polls the chip instead |
| REQ       | GPIO 11      | only needed to write the firmware into the chip |

The SD card has its own SPI bus:

| The SD card | The ESP32-S3 | What it is |
| ----------- | ------------ | ---------- |
| CS         | GPIO 12      | the chip select of the card |
| MOSI       | GPIO 11      | the data to the card |
| MISO       | GPIO 13      | the data from the card |
| SCK        | GPIO 14      | the clock of the bus |

The pins are in `main/reader_config.h` and in `components/storage/include/storage_config.h`.
More about the wiring is in [docs/wiring.md](docs/wiring.md).

## The network and the web interface

The reader brings up an access point:

| | |
| --- | --- |
| Name | `FreeNet` |
| Password | `123456` |
| Address of the reader | `http://192.168.4.1` |

The name and the password can be changed in the web interface or over the serial
console, the settings are kept in the flash of the board.

The interface is a dark page with three panels and a table:

* **Status**: the name of the access point, the address, the number of the connected
  devices, the state of the capture, the SD card, the number of the records, the uptime
  and the free memory. Buttons to read a card right now, to set the clock of the reader
  and to reboot it.
* **Access point**: the name and the password of the network.
* **Capture**: the capture of the cards can be switched on and off, the interval between
  two polls is set there.
* **Captured cards**: the table with the cards that were captured. The newest card comes
  first, the table is filled when the page is opened and grows while it stays open. The
  records can be reloaded and the file on the SD card can be cleared.

The records are sent to the browser over a websocket, the browser asks for the list that
is already on the SD card when it connects.

## The capture

The reader looks for a card in the field of the antenna. Every card that is found is
read and written into `/sdcard/records.jsonl` on the SD card, one line of JSON per card:

```json
{"time":"2026-11-28T11:30:00Z","uptime":4242,"uid":"048A1234567890","brand":"Visa","label":"VISA DEBIT","cardholder":"DOE JOHN","expiry":"07/29","issuer":"DE","pan":"453212******9012","status":"9000"}
```

The same record is sent to the browsers that are connected. The card number is masked,
it is never written to the file in full.

Without an SD card the reader keeps working, the records are then only sent to the
browser.

## The console

The console of the board is the USB port of the ESP32-S3, a program like `picocom`,
`screen` or `minicom` shows it:

```sh
picocom -b 115200 /dev/ttyACM0
```

| The command | What it does |
| ----------- | ------------ |
| `help` | the list of the commands |
| `status` | the state of the reader, the network, the capture and the SD card |
| `scan` | the cards that answer in the field of the reader |
| `read` | reads the card and prints what it holds |
| `read -j` | the same as `read`, but as one JSON object |
| `loop 30` | reads the card again and again for thirty seconds |
| `raw 00A4040007A0000000031010` | sends a command to the card and prints the answer |
| `pan show` / `pan hide` | the card number is printed without or with the mask |
| `selftest` | switches the field of the reader on and off and looks for a card |
| `wifi show` | the name, the password and the address of the access point |
| `wifi ssid <name>` | changes the name of the access point |
| `wifi pass <password>` | changes the password of the access point |
| `capture on` / `capture off` | switches the capture on and off |
| `capture interval <ms>` | the time between two polls |
| `records [number]` | the cards that were captured |
| `download` | puts the chip into the download mode, it waits for a new firmware |
| `reboot` | restarts the reader |

An example of the answer of a card:

```
Card        : ISO14443-4 card
UID         : 04 8A 12 34 56 78 90
ATQA        : 44 00
SAK         : 20
Applications:
  Visa             A0000000031010                     "VISA DEBIT"  priority 1
Application : VISA DEBIT (Visa)
Status      : 9000 success
Cardholder  : DOE JOHN
Expiry      : 07/29
Issuer      : DE
Card number : 453212******9012
Records:
  SFI 1 record 1: 70245F280208405F2A020840...
```

## The build on GitHub

Every push starts a build in the tab **Actions** of the repository:

1. the tests of the logic run, they need nothing but a C compiler,
2. the firmware of the reader is built for the ESP32-S3, in the container of Espressif with
   ESP-IDF 5.3,
3. the result is kept as the artifact `pn5180-card-reader`.

The artifact holds the file of the firmware together with the bootloader and the table of
the partitions. To write it into the board, with the tool of ESP-IDF:

```sh
python -m esptool --chip esp32s3 write_flash -z build/flash_args
```

The file `build/flash_args` names the port of the board, for example `/dev/ttyACM0`. With
the tool of ESP-IDF the same is done with `idf.py -p /dev/ttyACM0 flash`.

A tag of the form `v1.0.0` publishes the firmware as a release of the repository.

## The download mode

The chip of the board is flashed over its USB port. Normally the chip has to be
put into the download mode by hand: the button BOOT holds the pin GPIO0 low while
the button RESET restarts the chip.

The reader does this without the buttons. The command `download` in the console and
the button **Download mode** in the web interface put the chip into the download mode,
it waits there until the new firmware is written:

```
download
python -m esptool --chip esp32s3 --port /dev/ttyACM0 --before usb_reset --after hard_reset write_flash -z build/flash_args
```

The script `tools/flash.sh` does the same in one step:

```sh
tools/flash.sh /dev/ttyACM0
```

The script takes the port of the board and the way the chip is reset. `usb_reset` is
for the USB port of the chip of the ESP32-S3, `default_reset` is for a board with a USB
to serial adapter that has the lines for the reset. The script needs the file
`build/flash_args` of the build.

After the new firmware is written the chip starts it. When the chip stays in the
download mode, the board has to be unplugged once, the reader takes the request for
the download mode away when it starts.

## The firmware of the PN5180

The chip needs the "inner reader firmware" of NXP, without it the radio of the chip does
not work. Many modules come with it, others do not.

The reader checks the version of the firmware of the chip when it starts. When the
firmware is missing or too old and the image of the firmware is part of the build, the
reader writes it into the chip. For this the pin REQ has to be connected, it puts the
chip into the mode in which the firmware can be written.

The image is not part of the repository, it is made from the file of NXP:

```sh
python3 tools/prepare_firmware.py path/to/firmware.sfwu
```

The script writes `components/pn5180_fwu/src/pn5180_fw_image.c`, the build picks the file
up. The file of NXP can be found in the download area of NXP for the PN5180, the public
projects that install the firmware of the chip hold it as well, for example the updater
of JanLoebel (`PN5180_ESP32_Updater`).

## The tests

The tests of the parser of the data objects, of the commands of the card, of the decoding
of the values, of the record of a card and of the framing of the firmware update run on
the computer:

```sh
./tests/run_tests.sh
```

They are part of the build on GitHub, so a broken change is noticed before it is written
into the board.

## The state of the work

[docs/session.md](docs/session.md) holds a summary of what was built, the decisions
that were made and the corners that cost time, it is the place to start when the work
is taken up again. The conversation of the session is in
[docs/session-log.md](docs/session-log.md), it is written by:

```sh
python3 tools/export_session.py            # the conversation
python3 tools/export_session.py --full     # with the calls of the tools
```

## The repository

| The directory | What is in it |
| ------------- | ------------- |
| `main/` | the start of the reader, the console, the commands and the capture |
| `components/cardreader/` | the reading of a payment card and the formatting of the result |
| `components/emv/` | the data objects of EMV, the commands of the card, the decoding of the values |
| `components/network/` | the access point, the web server, the websocket and the web interface |
| `components/settings/` | the settings of the reader in the flash of the board |
| `components/storage/` | the records on the SD card |
| `components/readerdata/` | the record of a captured card |
| `components/download/` | the download mode of the chip, to flash it without the buttons |
| `components/pn5180_fwu/` | the installer of the firmware of the chip |
| `components/pn5180/` | the driver of the chip of the project jef-sure (MIT), see [NOTICE.md](NOTICE.md) |
| `tests/` | the tests that run on the computer |
| `tools/` | the script that makes the image of the firmware of the chip, the script that flashes, the export of the session |
| `docs/` | the wiring of the reader |

## The use

The reader is a tool for the development: it shows what a card holds and how it answers.
Use it with your own cards or with cards that you are allowed to test. Nothing that the
reader reads is sent anywhere, the result stays on the console of the board and on the
SD card of the reader.

The license of the project is MIT, see [LICENSE](LICENSE). The parts of other projects are
named in [NOTICE.md](NOTICE.md).
