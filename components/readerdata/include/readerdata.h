/*
 * The record of a card that was captured.
 *
 * The record is written as one line of JSON into the file on the SD card and sent
 * to the browser in the same shape.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define READERDATA_UID_LEN        32
#define READERDATA_BRAND_LEN      32
#define READERDATA_LABEL_LEN      64
#define READERDATA_CARDHOLDER_LEN 64
#define READERDATA_EXPIRY_LEN     16
#define READERDATA_COUNTRY_LEN    8
#define READERDATA_PAN_LEN        32
#define READERDATA_TIME_LEN       32

typedef struct {
    char     time[READERDATA_TIME_LEN];
    uint32_t uptime_s;
    char     uid[READERDATA_UID_LEN];
    char     brand[READERDATA_BRAND_LEN];
    char     label[READERDATA_LABEL_LEN];
    char     cardholder[READERDATA_CARDHOLDER_LEN];
    char     expiry[READERDATA_EXPIRY_LEN];
    char     issuer_country[READERDATA_COUNTRY_LEN];
    char     pan[READERDATA_PAN_LEN];
    uint16_t status;
} readerdata_record_t;

/* Writes the record as one JSON object, without the line break. */
size_t readerdata_record_to_json(const readerdata_record_t *record, char *out, size_t out_size);

/* Writes a string into a JSON string, the quotes are part of it. */
size_t readerdata_json_string(char *out, size_t out_size, const char *value);

/* The name of the file with the records on the SD card. */
#define STORAGE_RECORDS_FILE "records.jsonl"

#ifdef __cplusplus
}
#endif
