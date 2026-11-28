/*
 * EMV helpers: AIDs, APDU builders, status words, tag names and value decoders.
 *
 * This component is plain C without ESP-IDF dependencies so that it can be
 * compiled and tested on a host.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "emv_tlv.h"

#ifdef __cplusplus
extern "C" {
#endif

#define EMV_PPSE_NAME          "2F00"
#define EMV_PPSE_NAME_LEN      2
#define EMV_APDU_MAX_LEN       261
#define EMV_APDU_DATA_MAX_LEN  255

/* CLA/INS of the commands used by the reader. */
#define EMV_INS_SELECT 0xA8
#define EMV_INS_READ   0xB2
#define EMV_INS_GPO    0xA8
#define EMV_CLA_GPO    0x80

typedef struct {
    const uint8_t *aid;
    size_t         aid_len;
    const char    *brand;
} emv_aid_entry_t;

/* The AIDs of the payment schemes the reader knows about. */
extern const emv_aid_entry_t emv_known_aids[];
extern const size_t           emv_known_aids_count;

/* Looks up the brand of an AID, NULL when it is not a known one. */
const char *emv_aid_brand(const uint8_t *aid, size_t aid_len);

/* Returns the name of an EMV tag, "PRIVATE" for proprietary tags. */
const char *emv_tag_name(uint16_t tag);

/* True for tags that are not defined by EMV. */
bool emv_tag_is_private(uint16_t tag);

/* SELECT by DF name, e.g. the PPSE (2F00) or an application by AID. */
size_t emv_build_select(uint8_t *out, size_t out_size, const uint8_t *name, size_t name_len);

/* GET PROCESSING OPTIONS. pdol may be NULL for an empty request. */
size_t emv_build_gpo(uint8_t *out, size_t out_size, const uint8_t *pdol, size_t pdol_len, const uint8_t *pdol_data,
                     size_t pdol_data_len);

/* READ RECORD of a record of the file at the given SFI. */
size_t emv_build_read_record(uint8_t *out, size_t out_size, uint8_t sfi, uint8_t record);

/* GET CHALLENGE (random number). */
size_t emv_build_get_challenge(uint8_t *out, size_t out_size, uint8_t len);

/* Splits a response APDU into its data and its status word. */
bool emv_parse_response(const uint8_t *response, size_t response_len, const uint8_t **data, size_t *data_len,
                         uint16_t *status);

/* A readable text for a status word. */
const char *emv_status_text(uint16_t status);

/* True when the status word says "successful". */
bool emv_status_ok(uint16_t status);

/* Formats a binary PAN with only the first six and the last four digits visible. */
size_t emv_mask_pan(const uint8_t *pan, size_t pan_len, char *out, size_t out_size);

/* A card number with the digits only, without the separators of track data. */
size_t emv_extract_digits(const uint8_t *value, size_t value_len, char *out, size_t out_size);

typedef struct {
    char   pan[20];
    size_t pan_len;
    char   expiry[8];     /* YYMM as found in the track data */
    char   service_code[4];
    bool   has_expiry;
    bool   has_service_code;
} emv_track_t;

/* Parses a track 2 equivalent data object (tag 57): PAN, separator, expiry, service code. */
bool emv_decode_track2(const uint8_t *value, size_t value_len, emv_track_t *out);

/* Parses the discretionary data of tag 9F20, the part that carries the track 2 data. */
bool emv_decode_track2_discretionary(const uint8_t *value, size_t value_len, emv_track_t *out);

/* Formats an expiry date (YYMM) as MM/YY. */
bool emv_format_expiry(const uint8_t *value, size_t value_len, char *out, size_t out_size);

/* Formats the four digits of an expiry date (YYMM) as MM/YY. */
bool emv_format_expiry_digits(const char *digits, char *out, size_t out_size);

/* Formats a transaction date (YYMMDD) as YYYY-MM-DD, the century is assumed to be 20xx. */
bool emv_format_date(const uint8_t *value, size_t value_len, char *out, size_t out_size);

/* Formats a numeric amount (n, 12) as a decimal string. */
bool emv_format_amount(const uint8_t *value, size_t value_len, char *out, size_t out_size);

/* Formats a binary amount (n, 8 or 4) as a decimal string. */
bool emv_format_binary_amount(const uint8_t *value, size_t value_len, char *out, size_t out_size);

/* Formats a country code (2 bytes, numeric) as "DE". */
bool emv_format_country(const uint8_t *value, size_t value_len, char *out, size_t out_size);

/* The two letters of a country from its numeric code, NULL when it is not known. */
const char *emv_country_name(unsigned code);

/* Formats a date of validity (tag 9F27 style YYMMDD is not used here, 6F31 is YYMMDD). */
bool emv_format_validity_date(const uint8_t *value, size_t value_len, char *out, size_t out_size);

#ifdef __cplusplus
}
#endif
