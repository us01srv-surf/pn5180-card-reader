/* The tests of the decoding of the values of the card. */
#include "emv.h"

#include "test_harness.h"

static void test_track2(void)
{
    const uint8_t track[] = "4532123456789012=2912101...";

    emv_track_t decoded;

    CHECK(emv_decode_track2(track, sizeof(track) - 1u, &decoded));
    CHECK_EQ_INT(decoded.pan_len, 16);
    CHECK(strcmp(decoded.pan, "4532123456789012") == 0);
    CHECK(decoded.has_expiry);
    CHECK(strcmp(decoded.expiry, "2912") == 0);
    CHECK(decoded.has_service_code);
    CHECK(strcmp(decoded.service_code, "101") == 0);
}

static void test_track2_without_separator(void)
{
    const uint8_t track[] = "45321234567890122912101";

    emv_track_t decoded;

    CHECK(emv_decode_track2(track, sizeof(track) - 1u, &decoded));
    CHECK(strcmp(decoded.pan, "4532123456789012") == 0);
    CHECK(strcmp(decoded.expiry, "2912") == 0);
}

static void test_track2_discretionary(void)
{
    const uint8_t discretionary[] = "2912101ABCDEF";

    emv_track_t decoded;

    CHECK(emv_decode_track2_discretionary(discretionary, sizeof(discretionary) - 1u, &decoded));
    CHECK(strcmp(decoded.expiry, "2912") == 0);
    CHECK(strcmp(decoded.service_code, "101") == 0);
    CHECK_EQ_INT(decoded.pan_len, 0);
}

static void test_masking(void)
{
    const uint8_t pan[] = "4532123456789012";

    char masked[24];

    CHECK_EQ_INT(emv_mask_pan(pan, 16, masked, sizeof(masked)), 16);
    CHECK(strcmp(masked, "453212******9012") == 0);

    /* A short number keeps only the last four digits. */
    const uint8_t short_pan[] = "9012";

    CHECK_EQ_INT(emv_mask_pan(short_pan, 4, masked, sizeof(masked)), 4);
    CHECK(strcmp(masked, "9012") == 0);
}

static void test_formats(void)
{
    char text[32];

    const uint8_t expiry[] = { 0x25, 0x09 };

    CHECK(emv_format_expiry(expiry, sizeof(expiry), text, sizeof(text)));
    CHECK(strcmp(text, "09/25") == 0);

    const uint8_t date[] = { 0x24, 0x11, 0x05 };

    CHECK(emv_format_date(date, sizeof(date), text, sizeof(text)));
    CHECK(strcmp(text, "2024-11-05") == 0);

    const uint8_t amount[] = { 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x23, 0x45 };

    CHECK(emv_format_amount(amount, sizeof(amount), text, sizeof(text)));
    CHECK(strcmp(text, "0000000000012345") == 0);

    const uint8_t country[] = { 0x02, 0x76 };

    CHECK(emv_format_country(country, sizeof(country), text, sizeof(text)));
    CHECK(strcmp(text, "DE") == 0);

    const uint8_t unknown_country[] = { 0x99, 0x99 };

    CHECK(emv_format_country(unknown_country, sizeof(unknown_country), text, sizeof(text)));
    CHECK(strcmp(text, "9999") == 0);

    CHECK(emv_format_expiry_digits("2912", text, sizeof(text)));
    CHECK(strcmp(text, "12/29") == 0);
}

int main(void)
{
    test_track2();
    test_track2_without_separator();
    test_track2_discretionary();
    test_masking();
    test_formats();

    TEST_REPORT("emv_values");
}
