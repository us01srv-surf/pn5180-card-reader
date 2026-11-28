#!/usr/bin/env bash
#
# Writes the firmware of the reader into the board, without touching the buttons
# of the board.
#
# The chip of the board is put into the download mode, either with the command
# "download" of the console or with the button in the web interface. The script
# then writes the firmware with the tool of ESP-IDF.
#
#   tools/flash.sh [port] [reset method]
#
# The port is the USB port of the board, for example /dev/ttyACM0. The reset
# method is usb_reset for the USB port of the chip of the ESP32-S3 and
# default_reset for a board with a USB to serial adapter that has the lines for
# the reset.
#
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$root"

port="${1:-/dev/ttyACM0}"
method="${2:-usb_reset}"

if [ ! -f build/flash_args ]; then
    echo "build/flash_args is missing, build the firmware first" >&2
    exit 1
fi

echo "the firmware is written into $port"

python3 -m esptool \
    --chip esp32s3 \
    --port "$port" \
    --before "$method" \
    --after hard_reset \
    write_flash -z build/flash_args

echo "the reader starts again"
