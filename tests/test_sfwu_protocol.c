/* The tests of the framing of the secure firmware update. */
#include "pn5180_fwu_protocol.h"

#include "test_harness.h"

static void test_checksum(void)
{
    const uint8_t text[] = "123456789";

    /* The checksum of the protocol is CRC-16/CCITT-FALSE. */
    CHECK_EQ_INT(pn5180_fwu_crc16(text, sizeof(text) - 1u), 0x29B1);
}

static void test_frame(void)
{
    const uint8_t payload[] = { PN5180_FWU_OPCODE_GET_VERSION, 0x00, 0x00, 0x00 };

    uint8_t frame[32];

    const size_t length = pn5180_fwu_build_frame(frame, sizeof(frame), payload, sizeof(payload), false);

    CHECK_EQ_INT(length, sizeof(payload) + PN5180_FWU_FRAME_OVERHEAD);
    CHECK_EQ_INT(frame[0], PN5180_FWU_DIRECTION);
    CHECK_EQ_INT(frame[1], 0x00);
    CHECK_EQ_INT(frame[2], sizeof(payload));
    CHECK_EQ_INT(frame[3], PN5180_FWU_OPCODE_GET_VERSION);

    const uint16_t crc = pn5180_fwu_crc16(&frame[1], sizeof(payload) + 2u);

    CHECK_EQ_INT(frame[3 + sizeof(payload)], crc >> 8);
    CHECK_EQ_INT(frame[4 + sizeof(payload)], crc & 0xFF);
}

static void test_frame_with_more_chunks(void)
{
    const uint8_t payload[] = { 0xC0, 0x01, 0x02 };

    uint8_t frame[32];

    const size_t length = pn5180_fwu_build_frame(frame, sizeof(frame), payload, sizeof(payload), true);

    CHECK_EQ_INT(length, sizeof(payload) + PN5180_FWU_FRAME_OVERHEAD);
    /* The third bit of the first header byte tells the chip that more chunks follow. */
    CHECK_EQ_INT(frame[1] & 0x04, 0x04);
}

static void test_answer(void)
{
    const uint8_t payload[] = { 0x00, 0x00, 0x00, 0x00 };

    uint8_t frame[32];

    const size_t length = pn5180_fwu_build_frame(frame, sizeof(frame), payload, sizeof(payload), false);

    CHECK(length > 0);

    /* The answer of the chip has the same shape as a frame. */
    uint8_t answer[32];

    memcpy(answer, frame, length);
    answer[3] = PN5180_FWU_STATUS_NEXT_CHUNK;

    const uint16_t crc = pn5180_fwu_crc16(&answer[1], length - 3u);

    answer[length - 2u] = (uint8_t)(crc >> 8);
    answer[length - 1u] = (uint8_t)(crc & 0xFF);

    uint8_t status = 0;

    CHECK(pn5180_fwu_check_response(answer, length, &status));
    CHECK_EQ_INT(status, PN5180_FWU_STATUS_NEXT_CHUNK);

    /* A broken checksum is refused. */
    answer[length - 1u] ^= 0xFF;

    CHECK(!pn5180_fwu_check_response(answer, length, &status));
}

static void test_image(void)
{
    /* Two blocks: the length in two bytes, then the block itself. */
    const uint8_t image[] = {
        0x00, 0x04, 0xC0, 0x00, 0x01, 0x04,
        0x00, 0x03, 0xC0, 0x00, 0x01,
    };

    pn5180_fwu_image_t reader;

    pn5180_fwu_image_init(&reader, image, sizeof(image));

    const uint8_t *payload = NULL;
    size_t         payload_len = 0;

    CHECK(pn5180_fwu_image_next_block(&reader, &payload, &payload_len));
    CHECK_EQ_INT(payload_len, 4);
    CHECK_EQ_INT(payload[0], 0xC0);
    CHECK_EQ_INT(payload[2], 0x01);
    CHECK_EQ_INT(payload[3], 0x04);

    CHECK(pn5180_fwu_image_next_block(&reader, &payload, &payload_len));
    CHECK_EQ_INT(payload_len, 3);
    CHECK_EQ_INT(payload[0], 0xC0);

    CHECK(!pn5180_fwu_image_next_block(&reader, &payload, &payload_len));

    uint8_t major = 0;
    uint8_t minor = 0;

    CHECK(pn5180_fwu_image_version(image, sizeof(image), &major, &minor));
    CHECK_EQ_INT(major, 0x04);
    CHECK_EQ_INT(minor, 0x01);
}

int main(void)
{
    test_checksum();
    test_frame();
    test_frame_with_more_chunks();
    test_answer();
    test_image();

    TEST_REPORT("pn5180_fwu_protocol");
}
