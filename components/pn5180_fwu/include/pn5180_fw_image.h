/*
 * The image of the inner reader firmware of the PN5180.
 *
 * The image is not part of the repository. It is made from the file of NXP with
 * tools/prepare_firmware.py, which writes src/pn5180_fw_image.c.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#if defined(CONFIG_PN5180_FIRMWARE_IMAGE_AVAILABLE)

extern const uint8_t pn5180_firmware_image[];
extern const size_t   pn5180_firmware_image_size;

#endif

#ifdef __cplusplus
}
#endif
