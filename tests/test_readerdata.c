/* The tests of the record of a captured card. */
#include "readerdata.h"

#include "test_harness.h"

static void test_record_to_json(void)
{
    readerdata_record_t record;

    memset(&record, 0, sizeof(record));

    snprintf(record.time, sizeof(record.time), "2026-11-28T11:30:00Z");
    record.uptime_s = 4242;
    snprintf(record.uid, sizeof(record.uid), "048A1234567890");
    snprintf(record.brand, sizeof(record.brand), "Visa");
    snprintf(record.label, sizeof(record.label), "VISA DEBIT");
    snprintf(record.cardholder, sizeof(record.cardholder), "DOE JOHN");
    snprintf(record.expiry, sizeof(record.expiry), "07/29");
    snprintf(record.issuer_country, sizeof(record.issuer_country), "DE");
    snprintf(record.pan, sizeof(record.pan), "453212******9012");
    record.status = 0x9000;

    char json[1024];

    const size_t length = readerdata_record_to_json(&record, json, sizeof(json));

    CHECK(length > 0);
    CHECK(json[0] == '{');
    CHECK(json[length - 1] == '}');
    CHECK(strstr(json, "\"uid\":\"048A1234567890\"") != NULL);
    CHECK(strstr(json, "\"brand\":\"Visa\"") != NULL);
    CHECK(strstr(json, "\"expiry\":\"07/29\"") != NULL);
    CHECK(strstr(json, "\"status\":\"9000\"") != NULL);
    CHECK(strstr(json, "\"uptime\":4242") != NULL);
}

static void test_quotes_in_the_values(void)
{
    readerdata_record_t record;

    memset(&record, 0, sizeof(record));

    snprintf(record.label, sizeof(record.label), "A \"B\" \\ C");

    char json[1024];

    const size_t length = readerdata_record_to_json(&record, json, sizeof(json));

    CHECK(length > 0);
    CHECK(strstr(json, "A \\\"B\\\" \\\\ C") != NULL);
}

static void test_small_buffer(void)
{
    readerdata_record_t record;

    memset(&record, 0, sizeof(record));

    char json[16];

    CHECK_EQ_INT(readerdata_record_to_json(&record, json, sizeof(json)), 0);
    CHECK_EQ_INT(readerdata_record_to_json(&record, json, 0), 0);
    CHECK_EQ_INT(readerdata_record_to_json(NULL, json, sizeof(json)), 0);
}

static void test_json_string(void)
{
    char out[64];

    CHECK_EQ_INT(readerdata_json_string(out, sizeof(out), "abc"), 5);
    CHECK(strcmp(out, "\"abc\"") == 0);

    CHECK_EQ_INT(readerdata_json_string(out, sizeof(out), NULL), 2);
    CHECK(strcmp(out, "\"\"") == 0);
}

int main(void)
{
    test_record_to_json();
    test_quotes_in_the_values();
    test_small_buffer();
    test_json_string();

    TEST_REPORT("readerdata");
}
