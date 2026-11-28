/* The tests of the parser of the data objects of EMV. */
#include "emv_tlv.h"

#include "test_harness.h"

static void test_simple_tag(void)
{
    const uint8_t data[] = { 0x5A, 0x08, 0x41, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11 };

    emv_tlv_t tag = { 0 };

    CHECK(emv_tlv_parse(data, sizeof(data), &tag));
    CHECK_EQ_INT(tag.tag, 0x5A);
    CHECK_EQ_INT(tag.length, 8);
    CHECK_EQ_INT(tag.value[0], 0x41);
    CHECK(!tag.constructed);
}

static void test_two_byte_tag(void)
{
    const uint8_t data[] = { 0x9F, 0x26, 0x08, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08 };

    emv_tlv_t tag = { 0 };

    CHECK(emv_tlv_parse(data, sizeof(data), &tag));
    CHECK_EQ_INT(tag.tag, 0x9F26);
    CHECK_EQ_INT(tag.length, 8);
}

static void test_long_length(void)
{
    const uint8_t data[] = { 0x5F, 0x20, 0x81, 0x03, 'A', 'B', 'C' };

    emv_tlv_t tag = { 0 };

    CHECK(emv_tlv_parse(data, sizeof(data), &tag));
    CHECK_EQ_INT(tag.tag, 0x5F20);
    CHECK_EQ_INT(tag.length, 3);
    CHECK_EQ_INT(tag.value[0], 'A');
}

static void test_nested_template(void)
{
    /* A file control information template with the directory of the card inside. */
    const uint8_t data[] = {
        0x6F, 0x11,                          /* the template, 17 bytes */
        0x84, 0x02, 0x2F, 0x00,              /* the name of the file */
        0xA5, 0x0B,                          /* the proprietary template, 11 bytes */
        0x88, 0x09,                          /* a directory entry, 9 bytes */
        0x61, 0x07,                          /* the application template, 7 bytes */
        0x4F, 0x05, 0xA0, 0x00, 0x00, 0x03, 0x10, /* the identifier of the application */
    };

    emv_tlv_t template;

    CHECK(emv_tlv_parse(data, sizeof(data), &template));
    CHECK_EQ_INT(template.tag, 0x6F);
    CHECK(template.constructed);

    emv_tlv_t aid = { 0 };

    CHECK(emv_tlv_find(data, sizeof(data), 0x4F, &aid));
    CHECK_EQ_INT(aid.length, 5);

    if (aid.value != NULL) {
        CHECK_EQ_INT(aid.value[0], 0xA0);
        CHECK_EQ_INT(aid.value[4], 0x10);
    }

    emv_tlv_list_t list;

    CHECK(emv_tlv_flatten(data, sizeof(data), &list));
    CHECK(list.count >= 4);

    /* The directory entry is deeper than the template that holds it. */
    const emv_tlv_t *entry = emv_tlv_list_find(&list, 0x88);
    CHECK(entry != NULL);
    CHECK(entry != NULL && entry->depth == 2);
}

static void test_broken_data(void)
{
    /* The length promises more bytes than the buffer holds. */
    const uint8_t truncated[] = { 0x5A, 0x08, 0x41, 0x42 };

    emv_tlv_t tag = { 0 };

    CHECK(!emv_tlv_parse(truncated, sizeof(truncated), &tag));

    /* A tag without a length. */
    const uint8_t no_length[] = { 0x5A };

    CHECK(!emv_tlv_parse(no_length, sizeof(no_length), &tag));

    /* An indefinite length is not allowed in EMV. */
    const uint8_t indefinite[] = { 0x5A, 0x80, 0x41 };

    CHECK(!emv_tlv_parse(indefinite, sizeof(indefinite), &tag));

    /* The padding of the value does not change the result. */
    const uint8_t two_tags[] = { 0x5A, 0x01, 0x41, 0x5F, 0x20, 0x02, 'X', 'Y' };

    emv_tlv_reader_t reader;

    emv_tlv_reader_init(&reader, two_tags, sizeof(two_tags));

    CHECK(emv_tlv_next(&reader, &tag));
    CHECK_EQ_INT(tag.tag, 0x5A);
    CHECK(emv_tlv_next(&reader, &tag));
    CHECK_EQ_INT(tag.tag, 0x5F20);
    CHECK(!emv_tlv_next(&reader, &tag));
}

int main(void)
{
    test_simple_tag();
    test_two_byte_tag();
    test_long_length();
    test_nested_template();
    test_broken_data();

    TEST_REPORT("emv_tlv");
}
