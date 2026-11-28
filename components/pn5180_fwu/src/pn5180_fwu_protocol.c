#include "pn5180_fwu_protocol.h"

#include <string.h>

uint16_t pn5180_fwu_crc16(const uint8_t *data, size_t len)
{
    uint16_t crc = 0xFFFFu;

    for (size_t index = 0; index < len; index++) {
        uint16_t next = (uint16_t)((crc >> 8) | (crc << 8));

        next ^= data[index];
        next ^= (uint16_t)((next & 0xFFu) >> 4);
        next ^= (uint16_t)(next << 12);
        next ^= (uint16_t)((next & 0xFFu) << 5);

        crc = next;
    }

    return crc;
}

size_t pn5180_fwu_build_frame(uint8_t *out, size_t out_size, const uint8_t *payload, size_t payload_len,
                               bool more_chunks)
{
    if (out == NULL || payload == NULL || payload_len == 0 || payload_len > 0x3FFu) {
        return 0;
    }

    if (out_size < payload_len + PN5180_FWU_FRAME_OVERHEAD) {
        return 0;
    }

    out[0] = PN5180_FWU_DIRECTION;

    if (more_chunks) {
        /* The third bit of the first header byte tells the chip that more chunks follow. */
        out[1] = (uint8_t)(((payload_len >> 8) | 0x04u) & 0x07u);
    } else {
        out[1] = (uint8_t)((payload_len >> 8) & 0x03u);
    }

    out[2] = (uint8_t)(payload_len & 0xFFu);

    memcpy(&out[3], payload, payload_len);

    const uint16_t crc = pn5180_fwu_crc16(&out[1], payload_len + 2u);

    out[3 + payload_len]     = (uint8_t)(crc >> 8);
    out[4 + payload_len]     = (uint8_t)(crc & 0xFFu);

    return payload_len + PN5180_FWU_FRAME_OVERHEAD;
}

bool pn5180_fwu_check_response(const uint8_t *frame, size_t frame_len, uint8_t *status)
{
    if (frame == NULL || frame_len < PN5180_FWU_FRAME_OVERHEAD) {
        return false;
    }

    const uint16_t crc = pn5180_fwu_crc16(&frame[1], frame_len - 3u);

    if (frame[frame_len - 2u] != (uint8_t)(crc >> 8) || frame[frame_len - 1u] != (uint8_t)(crc & 0xFFu)) {
        return false;
    }

    if (status != NULL) {
        *status = frame[3];
    }

    return true;
}

void pn5180_fwu_image_init(pn5180_fwu_image_t *image, const uint8_t *data, size_t size)
{
    image->data   = data;
    image->size   = size;
    image->offset = 0;
}

bool pn5180_fwu_image_next_block(pn5180_fwu_image_t *image, const uint8_t **payload, size_t *payload_len)
{
    if (image == NULL || image->data == NULL) {
        return false;
    }

    if (image->offset + 2u > image->size) {
        return false;
    }

    const size_t length = ((size_t)image->data[image->offset] << 8) | image->data[image->offset + 1u];

    if (length == 0) {
        return false;
    }

    if (image->offset + 2u + length > image->size) {
        return false;
    }

    if (payload != NULL) {
        *payload = &image->data[image->offset + 2u];
    }

    if (payload_len != NULL) {
        *payload_len = length;
    }

    image->offset += 2u + length;

    return true;
}

bool pn5180_fwu_image_version(const uint8_t *data, size_t size, uint8_t *major, uint8_t *minor)
{
    if (data == NULL || size < 6u) {
        return false;
    }

    if (major != NULL) {
        *major = data[5];
    }

    if (minor != NULL) {
        *minor = data[4];
    }

    return true;
}
