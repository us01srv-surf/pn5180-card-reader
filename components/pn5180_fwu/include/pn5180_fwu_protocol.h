/*
 * The framing of the secure firmware update of the PN5180.
 *
 * The protocol is described in the library SW4055 of NXP. It is kept free of any
 * ESP-IDF dependency so that it can be tested on a host.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The first byte of every frame that the host sends. */
#define PN5180_FWU_DIRECTION 0x7Fu

/* The opcodes of the commands of the download mode. */
#define PN5180_FWU_OPCODE_RESET          0xF0u
#define PN5180_FWU_OPCODE_GET_VERSION    0xF1u
#define PN5180_FWU_OPCODE_GET_SESSION    0xF2u
#define PN5180_FWU_OPCODE_GET_DIE_ID     0xF4u
#define PN5180_FWU_OPCODE_CHECK_INTEGRITY 0xE0u
#define PN5180_FWU_OPCODE_SECURE_WRITE   0xC0u
#define PN5180_FWU_OPCODE_READ           0xA2u

/* The answers of the chip. */
#define PN5180_FWU_STATUS_OK              0x00u
#define PN5180_FWU_STATUS_FIRST_CHUNK     0x2Du
#define PN5180_FWU_STATUS_NEXT_CHUNK      0x2Eu

/* The largest piece of a frame that the chip accepts. */
#define PN5180_FWU_MAX_CHUNK 256u

/* The overhead of a frame: the direction byte, the two header bytes and the checksum. */
#define PN5180_FWU_FRAME_OVERHEAD 5u

/* The checksum of the protocol: CRC-16/CCITT-FALSE. */
uint16_t pn5180_fwu_crc16(const uint8_t *data, size_t len);

/*
 * Builds a frame of the download mode.
 *
 * The frame is the direction byte, the two header bytes with the length of the
 * payload, the payload and the checksum. With more_chunks the chip expects
 * another frame with the rest of the command.
 *
 * Returns the length of the frame, 0 when it does not fit into the buffer.
 */
size_t pn5180_fwu_build_frame(uint8_t *out, size_t out_size, const uint8_t *payload, size_t payload_len,
                               bool more_chunks);

/*
 * Checks the answer of the chip: the checksum of the frame and the status byte.
 *
 * The status is one of PN5180_FWU_STATUS_OK, PN5180_FWU_STATUS_FIRST_CHUNK or
 * PN5180_FWU_STATUS_NEXT_CHUNK.
 */
bool pn5180_fwu_check_response(const uint8_t *frame, size_t frame_len, uint8_t *status);

/* A firmware image: the blocks of the image, one after the other. */
typedef struct {
    const uint8_t *data;
    size_t         size;
    size_t         offset;
} pn5180_fwu_image_t;

void pn5180_fwu_image_init(pn5180_fwu_image_t *image, const uint8_t *data, size_t size);

/*
 * The next block of the image: the length of the block in two bytes, then the
 * block itself. The first byte of a block is the opcode of the command.
 *
 * Returns false when the image is used up.
 */
bool pn5180_fwu_image_next_block(pn5180_fwu_image_t *image, const uint8_t **payload, size_t *payload_len);

/* The version of the firmware in the image: the major version and the minor version. */
bool pn5180_fwu_image_version(const uint8_t *data, size_t size, uint8_t *major, uint8_t *minor);

#ifdef __cplusplus
}
#endif
