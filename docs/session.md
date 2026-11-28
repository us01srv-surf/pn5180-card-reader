# The state of the work

A short summary of what was built, why it was built that way and what is still
open. The conversation that led to it is in [session-log.md](session-log.md), it is
written by `tools/export_session.py`.

## The project

A reader of payment cards: a **PN5180** that is connected to an **ESP32-S3** (N16R8,
16 MB flash, 8 MB octal PSRAM). The reader finds a card in the field of the antenna,
reads the applications of the card, selects the application the card prefers and reads
the records of that application. It brings up an access point, a browser shows what the
reader does and every card that comes to the reader is captured into a file on the SD
card.

The repository is public: <https://github.com/us01srv-surf/pn5180-card-reader>

| The release | What is in it |
| ----------- | ------------- |
| `v1.0.0` | the reader: the radio of the chip, the EMV layer, the console, the build on GitHub |
| `v1.1.0` | the access point, the web interface, the capture, the SD card |
| `v1.2.0` | the download mode of the chip, to flash it without the buttons |

The build runs on GitHub only, the computer has no space for a toolchain. Every push
runs the tests of the logic and builds the firmware in the container of Espressif.

## The layout

```
main/                  the start of the reader, the console, the commands, the capture
components/cardreader/ the reading of a payment card, the formatting as text and JSON
components/emv/        the data objects of EMV, the commands of the card, the decoding
components/network/    the access point, the web server, the websocket, the web interface
components/settings/   the settings in the flash of the board (NVS)
components/storage/    the records on the SD card
components/readerdata/ the record of a captured card (pure C, tested on the host)
components/download/   the download mode of the chip
components/pn5180_fwu/ the installer of the firmware of the PN5180
components/pn5180/     the driver of the chip of the project jef-sure (MIT, see NOTICE.md)
tests/                 the tests that run on the computer
tools/                 the script for the firmware image, the script to flash, the export
docs/                  the wiring, this file, the log of the session
```

## The decisions that matter

* **The driver of the chip is taken from another project.** The radio of the PN5180
  (anticollision, selection, the exchange of data) is a solved problem, the project
  [jef-sure/esp32-component-pn5180](https://github.com/jef-sure/esp32-component-pn5180)
  does it well and is used under the MIT license. It is vendored in `components/pn5180`,
  everything around it is new code of this project.
* **The firmware of the PN5180 is not in the repository.** It is the firmware of NXP, it
  is made from the file of NXP with `tools/prepare_firmware.py`. Without it the reader
  works with the firmware that is already in the chip.
* **The tests run on the computer, not only in the build.** The parts that hold the
  logic (the parser of the data objects, the commands of the card, the record of a
  captured card, the framing of the firmware update) are plain C without ESP-IDF, so
  they are compiled and run with `cc` in `tests/run_tests.sh`.
* **The card number is masked.** It is masked in the console, in the web interface and
  in the file on the SD card, unless it is switched on with `pan show`.
* **Nothing leaves the reader.** There is no client for the internet, the records stay
  on the SD card of the reader and in the browser.

## The corners that cost time

They are written down here so that they are not searched again.

* **GitHub Actions does not accept an `if:` with two quotes.**
  `if: startsWith(github.ref, "refs/tags/v")` makes the whole workflow file invalid and
  the run fails in a second with the hint that the workflow file may be broken. With
  single quotes it works.
* **The action `espressif/idf` does not exist any more.** The build runs in the
  container `espressif/idf:v5.3.6` instead, and the script of ESP-IDF has to be taken
  into use in the same step:
  `. /opt/esp/idf/export.sh && idf.py set-target esp32s3 && idf.py build`.
* **The names of the functions of ESP-IDF 5.3.6 are not the ones of the examples.**
  `esp_netif_create_default_wifi_ap()` stands in `esp_wifi_default.h`, the number of
  the devices at the access point comes from `esp_wifi_ap_get_sta_list()`, and the
  websocket uses `httpd_ws_frame_t`, `httpd_ws_send_frame()` and
  `httpd_ws_recv_frame()`.
* **The embedded web file has a symbol without the path.** The file
  `components/network/www/index.html` becomes `_binary_index_html_start` and
  `_binary_index_html_end`, not `_binary_www_index_html_start`.
* **The mount of the SD card takes a pointer to the host.** In 5.3.6 it is
  `esp_vfs_fat_sdspi_mount(path, &host, &slot, &mount_config, &card)` with
  `esp_vfs_fat_mount_config_t`.
* **The tag 88 holds a template although its bit says otherwise.** The directory entry
  of the payment system environment is parsed as a template, the other tags follow the
  bit.
* **The commands of the card have their own shape.** The processing options are sent
  with the class `80 A8 08 00`, the reading of a record with `00 B2 <record> <sfi*8+4>
  00`, the record number stands in P1 and the file in P2.

## The wiring

| The PN5180 | The ESP32-S3 | | The SD card | The ESP32-S3 |
| ---------- | ------------ | --- | ----------- | ------------ |
| 5V        | 5V           | | CS         | GPIO 12      |
| 3V3       | 3V3          | | MOSI       | GPIO 11      |
| GND       | GND          | | MISO       | GPIO 13      |
| RST       | GPIO 4       | | SCK        | GPIO 14      |
| NSS       | GPIO 5       | | VCC        | 3V3          |
| MOSI      | GPIO 6       | | GND        | GND          |
| MISO      | GPIO 7       | |            | |
| SCK       | GPIO 8       | | | |
| BUSY      | GPIO 9       | | | |
| IRQ       | GPIO 10      | | | |
| REQ       | GPIO 11      | | | |

The pins are in `main/reader_config.h` and in `components/storage/include/storage_config.h`.

## The commands of the console

`help`, `status`, `scan`, `read [-j]`, `loop [seconds]`, `raw <hex>`, `pan show|hide`,
`selftest`, `wifi [show|ssid <name>|pass <password>]`, `capture [on|off|interval <ms>]`,
`records [number]`, `download`, `reboot`.

The console is the USB port of the board, `picocom -b 115200 /dev/ttyACM0`.

## The web interface

The access point is `FreeNet` with the password `123456`, the reader is at
`http://192.168.4.1`. The name and the password can be changed in the interface or over
the console, they are kept in the flash of the board.

The interface is one file, `components/network/www/index.html`, it is put into the
firmware by the build.

| The way | What it does |
| ------ | ------------ |
| `GET /api/status` | the state of the reader, the network and the SD card |
| `GET /api/settings` | the name, the password and the capture |
| `POST /api/settings` | writes the settings and puts the new name into use |
| `GET /api/records` | the records of the SD card |
| `POST /api/records/clear` | removes the records |
| `POST /api/read` | reads the card in the field right now |
| `POST /api/reboot` | restarts the reader |
| `POST /api/download` | puts the chip into the download mode |
| `POST /api/time` | sets the clock of the board |
| `GET /ws` | the websocket, it pushes the captured cards |

## What is still open

Nothing of the firmware was run on the hardware, the whole dialogue with the card, the
access point and the SD card is untested. The points to check first:

1. the chip answers and the version of its firmware is right (`status`),
2. a card is found and read (`scan`, `read`),
3. the access point comes up and the web interface shows the status,
4. the SD card is mounted and the records are written into it,
5. a card that is held on the reader is captured and shows up in the table,
6. `download` puts the chip into the download mode and `tools/flash.sh` writes the
   firmware.

## The commands

```sh
./tests/run_tests.sh                      # the tests of the logic
git push                                  # the build runs on GitHub
gh run list                               # the state of the build
python3 tools/prepare_firmware.py <file>  # the image of the firmware of the PN5180
tools/flash.sh /dev/ttyACM0               # write the firmware into the board
python3 tools/export_session.py           # save the session of Crush in a file
```
