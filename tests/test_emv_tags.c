/* The tests of the names of the data objects, of the schemes and of the commands. */
#include "emv.h"

#include "test_harness.h"

static void test_tag_names(void)
{
    CHECK(strcmp(emv_tag_name(0x9F26), "Application Cryptogram") == 0);
    CHECK(strcmp(emv_tag_name(0x50), "Application Label") == 0);
    CHECK(strcmp(emv_tag_name(0x57), "Track 2 Equivalent Data") == 0);
    CHECK(strcmp(emv_tag_name(0x5F24), "Application Expiration Date") == 0);
    CHECK(strcmp(emv_tag_name(0x9F38), "Processing Options Data Object List") == 0);
    CHECK(emv_tag_is_private(0xBF0C));
}

static void test_brands(void)
{
    const uint8_t visa[]  = { 0xA0, 0x00, 0x00, 0x03, 0x10, 0x10 };
    const uint8_t master[] = { 0xA0, 0x00, 0x00, 0x04, 0x10, 0x10 };
    const uint8_t amex[]  = { 0xA0, 0x00, 0x00, 0x02, 0x10, 0x10 };
    const uint8_t jcb[]   = { 0xA0, 0x00, 0x00, 0x00, 0x65, 0x10, 0x10 };
    const uint8_t other[] = { 0x50, 0x00, 0x00, 0x00, 0x00, 0x00 };

    CHECK(strcmp(emv_aid_brand(visa, sizeof(visa)), "Visa") == 0);
    CHECK(strcmp(emv_aid_brand(master, sizeof(master)), "Mastercard") == 0);
    CHECK(strcmp(emv_aid_brand(amex, sizeof(amex)), "American Express") == 0);
    CHECK(strcmp(emv_aid_brand(jcb, sizeof(jcb)), "JCB") == 0);
    CHECK(emv_aid_brand(other, sizeof(other)) == NULL);
}

static void test_select_command(void)
{
    const uint8_t ppse[] = { 0x2F, 0x00 };

    uint8_t apdu[16];

    const size_t length = emv_build_select(apdu, sizeof(apdu), ppse, sizeof(ppse));

    CHECK_EQ_INT(length, 8);

    const uint8_t expected[] = { 0x00, 0xA8, 0x04, 0x00, 0x02, 0x2F, 0x00, 0x00 };

    CHECK_EQ_BYTES(apdu, expected, sizeof(expected));

    const uint8_t visa[] = { 0xA0, 0x00, 0x00, 0x03, 0x10, 0x10 };

    const size_t aid_length = emv_build_select(apdu, sizeof(apdu), visa, sizeof(visa));

    CHECK_EQ_INT(aid_length, 12);

    const uint8_t expected_aid[] = { 0x00, 0xA8, 0x04, 0x00, 0x06, 0xA0, 0x00, 0x00, 0x03, 0x10, 0x10, 0x00 };

    CHECK_EQ_BYTES(apdu, expected_aid, sizeof(expected_aid));
}

static void test_processing_options_command(void)
{
    uint8_t apdu[EMV_APDU_MAX_LEN];

    const size_t length = emv_build_gpo(apdu, sizeof(apdu), NULL, 0, NULL, 0);

    CHECK_EQ_INT(length, 8);

    const uint8_t expected[] = { 0x80, 0xA8, 0x08, 0x00, 0x02, 0x83, 0x00, 0x00 };

    CHECK_EQ_BYTES(apdu, expected, sizeof(expected));

    /* A list of data objects with one value of two bytes. */
    const uint8_t pdol[]     = { 0x9F, 0x66, 0x02 };
    const uint8_t pdol_data[] = { 0x00, 0x00 };

    const size_t pdol_length = emv_build_gpo(apdu, sizeof(apdu), pdol, sizeof(pdol), pdol_data, sizeof(pdol_data));

    CHECK_EQ_INT(pdol_length, 13);

    const uint8_t expected_pdol[] = { 0x80, 0xA8, 0x08, 0x00, 0x07, 0x83, 0x03, 0x9F, 0x66, 0x02, 0x00, 0x00, 0x00 };

    CHECK_EQ_BYTES(apdu, expected_pdol, sizeof(expected_pdol));
}

static void test_read_record_command(void)
{
    uint8_t apdu[8];

    CHECK_EQ_INT(emv_build_read_record(apdu, sizeof(apdu), 1, 1), 5);

    const uint8_t expected[] = { 0x00, 0xB2, 0x01, 0x0C, 0x00 };

    CHECK_EQ_BYTES(apdu, expected, sizeof(expected));

    CHECK_EQ_INT(emv_build_read_record(apdu, sizeof(apdu), 2, 3), 5);

    const uint8_t expected_second[] = { 0x00, 0xB2, 0x03, 0x14, 0x00 };

    CHECK_EQ_BYTES(apdu, expected_second, sizeof(expected_second));
}

static void test_status_words(void)
{
    const uint8_t response[] = { 0x31, 0x41, 0x90, 0x00 };

    const uint8_t *data     = NULL;
    size_t        data_len = 0;
    uint16_t      status   = 0;

    CHECK(emv_parse_response(response, sizeof(response), &data, &data_len, &status));
    CHECK_EQ_INT(data_len, 2);
    CHECK_EQ_INT(status, 0x9000);
    CHECK(emv_status_ok(status));
    CHECK(!emv_status_ok(0x6A82));
    CHECK(strcmp(emv_status_text(0x6A82), "file or application not found") == 0);
}

int main(void)
{
    test_tag_names();
    test_brands();
    test_select_command();
    test_processing_options_command();
    test_read_record_command();
    test_status_words();

    TEST_REPORT("emv_tags");
}
