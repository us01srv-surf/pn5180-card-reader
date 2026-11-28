# pn5180-card-reader

A reader of payment cards with a **PN5180** that is connected to an **ESP32-S3** (N16R8,
16 MB flash and 8 MB PSRAM). The firmware of the reader is built with ESP-IDF and the
build runs on GitHub, so no toolchain is needed on the computer.

The reader does what a payment terminal does until the first transaction: it finds the
card in the field of the antenna, reads the applications the card offers, selects the
application the card prefers and reads the records of that application. The result is
printed on the console of the board as text or as JSON.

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

The pins are in `main/reader_config.h`. More about the wiring is in
[docs/wiring.md](docs/wiring.md).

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

## The console

The console of the board is the USB port of the ESP32-S3, a program like `picocom`,
`screen` or `minicom` shows it:

```sh
picocom -b 115200 /dev/ttyACM0
```

| The command | What it does |
| ----------- | ------------ |
| `help` | the list of the commands |
| `status` | the state of the reader, the version of the firmware of the chip, the pins |
| `scan` | the cards that answer in the field of the reader |
| `read` | reads the card and prints what it holds |
| `read -j` | the same as `read`, but as one JSON object |
| `loop 30` | reads the card again and again for thirty seconds |
| `raw 00A4040007A0000000031010` | sends a command to the card and prints the answer |
| `pan show` / `pan hide` | the card number is printed without or with the mask |
| `selftest` | switches the field of the reader on and off and looks for a card |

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

The card number is masked unless it is switched on with `pan show`, so that it does not
lie around in a log or on a screen.

## The tests

The tests of the parser of the data objects, of the commands of the card, of the decoding
of the values and of the framing of the firmware update run on the computer:

```sh
./tests/run_tests.sh
```

They are part of the build on GitHub, so a broken change is noticed before it is written
into the board.

## The repository

| The directory | What is in it |
| ------------- | ------------- |
| `main/` | the start of the reader, the console and the commands |
| `components/cardreader/` | the reading of a payment card and the formatting of the result |
| `components/emv/` | the data objects of EMV, the commands of the card, the decoding of the values |
| `components/pn5180_fwu/` | the installer of the firmware of the chip |
| `components/pn5180/` | the driver of the chip of the project jef-sure (MIT), see [NOTICE.md](NOTICE.md) |
| `tests/` | the tests that run on the computer |
| `tools/` | the script that makes the image of the firmware of the chip |
| `docs/` | the wiring of the reader |

## The use

The reader is a tool for the development: it shows what a card holds and how it answers.
Use it with your own cards or with cards that you are allowed to test. Nothing that the
reader reads is sent anywhere, the result stays on the console of the board.

The license of the project is MIT, see [LICENSE](LICENSE). The parts of other projects are
named in [NOTICE.md](NOTICE.md).
