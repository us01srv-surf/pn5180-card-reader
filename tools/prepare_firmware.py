#!/usr/bin/env python3
"""Makes the image of the firmware of the PN5180 usable by the firmware of the reader.

The PN5180 comes without the firmware that does the radio work. The file of NXP
holds this firmware in the format of the secure firmware update: blocks of data,
each of them with its length in two bytes in front.

The script writes the file as a C array into the component of the reader, the build
picks it up and the reader writes the firmware into the chip when it is missing.

    python3 tools/prepare_firmware.py path/to/firmware.sfwu

The file of NXP can be found in the download area of NXP for the PN5180 or in the
projects that install the firmware of the chip, for example the updater of
JanLoebel (PN5180_ESP32_Updater) which holds the image as an array of bytes.
"""

from __future__ import annotations

import argparse
import pathlib
import sys

TARGET = pathlib.Path("components/pn5180_fwu/src/pn5180_fw_image.c")

HEADER = """/*
 * The image of the inner reader firmware of the PN5180.
 *
 * This file is made by tools/prepare_firmware.py, do not change it by hand.
 */
#include "pn5180_fw_image.h"

const uint8_t pn5180_firmware_image[] = {
"""

FOOTER = """};

const size_t pn5180_firmware_image_size = sizeof(pn5180_firmware_image);
"""


def blocks(data: bytes) -> int:
    """Counts the blocks of the image and checks that they fit together."""
    offset = 0
    count = 0

    while offset + 2 <= len(data):
        length = (data[offset] << 8) | data[offset + 1]

        if length == 0:
            break

        if offset + 2 + length > len(data):
            raise ValueError(f"the block at the offset {offset} is longer than the file")

        offset += 2 + length
        count += 1

    if offset != len(data):
        raise ValueError(f"the file holds {len(data) - offset} bytes that are not a block")

    return count


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("image", type=pathlib.Path, help="the file of the firmware of the PN5180")
    parser.add_argument(
        "--output",
        type=pathlib.Path,
        default=TARGET,
        help=f"the file that is written, {TARGET} by default",
    )
    arguments = parser.parse_args()

    if not arguments.image.is_file():
        print(f"the file {arguments.image} does not exist", file=sys.stderr)
        return 1

    data = arguments.image.read_bytes()

    try:
        count = blocks(data)
    except ValueError as error:
        print(f"the file {arguments.image} is not a firmware image: {error}", file=sys.stderr)
        return 1

    if len(data) < 6:
        print("the file is too short to hold a firmware", file=sys.stderr)
        return 1

    major = data[5]
    minor = data[4]

    output = arguments.output
    output.parent.mkdir(parents=True, exist_ok=True)

    with output.open("w", encoding="utf-8") as target:
        target.write(HEADER)

        for offset in range(0, len(data), 12):
            chunk = data[offset : offset + 12]
            target.write("    " + " ".join(f"0x{byte:02X}," for byte in chunk) + "\n")

        target.write(FOOTER)

    print(f"{output} was written: {len(data)} bytes, {count} blocks, firmware {major}.{minor}")

    return 0


if __name__ == "__main__":
    sys.exit(main())
