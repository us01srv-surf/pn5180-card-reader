# The parts of other projects

## The driver of the PN5180

`components/pn5180` is the driver of the PN5180 of the project
[jef-sure/esp32-component-pn5180](https://github.com/jef-sure/esp32-component-pn5180),
version 0.8.3, commit `6fd0bacc857203c36d35b8c758aafe36795ac74a`. It is used under the
MIT license, the license is in `components/pn5180/LICENSE`.

The driver does the work with the radio of the chip: the field, the anticollision, the
selection of the card and the exchange of data with it. Everything around it, the reading
of the payment cards, the console and the installer of the firmware of the chip, is new
code of this project.

## The firmware of the PN5180

The chip needs the "inner reader firmware" of NXP. This firmware is not part of this
repository, it is made from the file of NXP with `tools/prepare_firmware.py`. See the
section about the firmware of the chip in the README.

The protocol of the update follows the library SW4055 of NXP, as it is described in the
projects that install the firmware of the chip, for example
[JanLoebel/PN5180_ESP32_Updater](https://github.com/JanLoebel/PN5180_ESP32_Updater) and
[zGrEaNz/PN5180_Updater](https://github.com/zGrEaNz/PN5180_Updater).
