/*
 * Building of the commands the reader sends and decoding of the values the card
 * answers with.
 */
#include "emv.h"

#include <stdio.h>
#include <string.h>

size_t emv_build_select(uint8_t *out, size_t out_size, const uint8_t *name, size_t name_len)
{
    if (out == NULL || name == NULL || name_len == 0 || name_len > EMV_APDU_DATA_MAX_LEN) {
        return 0;
    }

    if (out_size < name_len + 7u) {
        return 0;
    }

    size_t index = 0;

    out[index++] = 0x00; /* CLA */
    out[index++] = EMV_INS_SELECT;
    out[index++] = 0x04; /* P1: by DF name or AID */
    out[index++] = 0x00; /* P2: first occurrence */
    out[index++] = (uint8_t)name_len;
    memcpy(&out[index], name, name_len);
    index += name_len;
    out[index++] = 0x00; /* Le: 256 bytes */

    return index;
}

size_t emv_build_gpo(uint8_t *out, size_t out_size, const uint8_t *pdol, size_t pdol_len, const uint8_t *pdol_data,
                     size_t pdol_data_len)
{
    if (out == NULL) {
        return 0;
    }

    if (pdol_len > 0 && pdol == NULL) {
        return 0;
    }

    if (pdol_data_len > 0 && pdol_data == NULL) {
        return 0;
    }

    const size_t data_len = pdol_len + pdol_data_len;
    const size_t lc       = 2u + data_len; /* the tag 83 and its length byte */

    if (lc > EMV_APDU_DATA_MAX_LEN || out_size < lc + 6u) {
        return 0;
    }

    size_t index = 0;

    out[index++] = EMV_CLA_GPO; /* CLA */
    out[index++] = EMV_INS_GPO;
    out[index++] = 0x08; /* P1: get processing options */
    out[index++] = 0x00; /* P2 */
    out[index++] = (uint8_t)lc;
    out[index++] = 0x83; /* Command template */
    out[index++] = (uint8_t)pdol_len;

    if (pdol_len > 0) {
        memcpy(&out[index], pdol, pdol_len);
        index += pdol_len;
    }

    if (pdol_data_len > 0) {
        memcpy(&out[index], pdol_data, pdol_data_len);
        index += pdol_data_len;
    }

    out[index++] = 0x00; /* Le */

    return index;
}

size_t emv_build_read_record(uint8_t *out, size_t out_size, uint8_t sfi, uint8_t record)
{
    if (out == NULL || out_size < 5u || sfi > 30u || record == 0 || record > 31u) {
        return 0;
    }

    out[0] = 0x00;                                  /* CLA */
    out[1] = EMV_INS_READ;                          /* INS */
    out[2] = record;                                /* P1: record number */
    out[3] = (uint8_t)((sfi << 3) | 0x04u);        /* P2: file identifier and record access mode */
    out[4] = 0x00;                                  /* Le */

    return 5;
}

size_t emv_build_get_challenge(uint8_t *out, size_t out_size, uint8_t len)
{
    if (out == NULL || out_size < 5u || len == 0) {
        return 0;
    }

    out[0] = 0x00; /* CLA */
    out[1] = 0x84; /* INS */
    out[2] = 0x00; /* P1 */
    out[3] = 0x00; /* P2 */
    out[4] = len;  /* Le */

    return 5;
}

bool emv_parse_response(const uint8_t *response, size_t response_len, const uint8_t **data, size_t *data_len,
                         uint16_t *status)
{
    if (response == NULL || response_len < 2u) {
        return false;
    }

    if (data != NULL) {
        *data = response;
    }

    if (data_len != NULL) {
        *data_len = response_len - 2u;
    }

    if (status != NULL) {
        *status = (uint16_t)(((uint16_t)response[response_len - 2u] << 8) | response[response_len - 1u]);
    }

    return true;
}

bool emv_status_ok(uint16_t status)
{
    return status == 0x9000u;
}

const char *emv_status_text(uint16_t status)
{
    switch (status) {
    case 0x9000u:
        return "success";
    case 0x6282u:
        return "end of file reached before reading the requested data";
    case 0x6300u:
        return "authentication failed";
    case 0x6400u:
        return "execution error";
    case 0x6700u:
        return "wrong length";
    case 0x6982u:
        return "security status not satisfied";
    case 0x6985u:
        return "conditions of use not satisfied";
    case 0x6A80u:
        return "incorrect parameters in the data field";
    case 0x6A81u:
        return "function not supported";
    case 0x6A82u:
        return "file or application not found";
    case 0x6A86u:
        return "incorrect parameters P1-P2";
    case 0x6D00u:
        return "instruction not supported";
    case 0x6E00u:
        return "class not supported";
    case 0x6F00u:
        return "no precise diagnosis";
    default:
        return "unknown status";
    }
}

size_t emv_extract_digits(const uint8_t *value, size_t value_len, char *out, size_t out_size)
{
    if (value == NULL || out == NULL || out_size == 0) {
        return 0;
    }

    size_t written = 0;

    for (size_t index = 0; index < value_len; index++) {
        const uint8_t digit = value[index];

        if (digit < '0' || digit > '9') {
            continue;
        }

        if (written + 1u >= out_size) {
            break;
        }

        out[written++] = (char)digit;
    }

    out[written] = '\0';

    return written;
}

size_t emv_mask_pan(const uint8_t *pan, size_t pan_len, char *out, size_t out_size)
{
    if (pan == NULL || out == NULL || out_size == 0) {
        return 0;
    }

    if (pan_len == 0) {
        out[0] = '\0';
        return 0;
    }

    const size_t visible_head = pan_len > 10u ? 6u : 0u;
    const size_t visible_tail = pan_len > 4u ? 4u : pan_len;

    size_t written = 0;

    for (size_t index = 0; index < pan_len; index++) {
        if (written + 1u >= out_size) {
            break;
        }

        const bool visible = (index < visible_head) || (index >= pan_len - visible_tail);

        out[written++] = visible ? (char)pan[index] : '*';
    }

    out[written] = '\0';

    return written;
}

static bool emv_split_pan(const uint8_t *value, size_t value_len, char *pan, size_t pan_size, size_t *pan_len,
                           const uint8_t **rest, size_t *rest_len)
{
    size_t digits = 0;

    while (digits < value_len && value[digits] >= '0' && value[digits] <= '9') {
        digits++;
    }

    size_t separator = digits;

    if (separator < value_len && value[separator] == '=') {
        separator++;
    } else if (separator == digits && digits > 19u) {
        /* The data has no separator, the last seven digits hold the expiry and the service code. */
        digits -= 7u;
        separator = digits;
    }

    if (digits == 0 || digits >= pan_size) {
        return false;
    }

    memcpy(pan, value, digits);
    pan[digits] = '\0';
    *pan_len = digits;

    *rest     = &value[separator];
    *rest_len = value_len - separator;

    return true;
}

bool emv_decode_track2(const uint8_t *value, size_t value_len, emv_track_t *out)
{
    if (value == NULL || out == NULL) {
        return false;
    }

    memset(out, 0, sizeof(*out));

    char        pan[20];
    size_t      pan_len      = 0;
    const uint8_t *rest     = NULL;
    size_t      rest_len     = 0;

    if (!emv_split_pan(value, value_len, pan, sizeof(pan), &pan_len, &rest, &rest_len)) {
        return false;
    }

    memcpy(out->pan, pan, pan_len + 1u);
    out->pan_len = pan_len;

    if (rest_len >= 4u && rest[0] >= '0' && rest[0] <= '9' && rest[1] >= '0' && rest[1] <= '9' && rest[2] >= '0' &&
        rest[2] <= '9' && rest[3] >= '0' && rest[3] <= '9') {
        memcpy(out->expiry, rest, 4);
        out->expiry[4]       = '\0';
        out->has_expiry      = true;
    }

    if (rest_len >= 7u && rest[4] >= '0' && rest[4] <= '9' && rest[5] >= '0' && rest[5] <= '9' && rest[6] >= '0' &&
        rest[6] <= '9') {
        memcpy(out->service_code, rest + 4, 3);
        out->service_code[3]  = '\0';
        out->has_service_code = true;
    }

    return true;
}

bool emv_decode_track2_discretionary(const uint8_t *value, size_t value_len, emv_track_t *out)
{
    if (value == NULL || out == NULL || value_len < 7u) {
        return false;
    }

    memset(out, 0, sizeof(*out));

    if (value[0] < '0' || value[0] > '9' || value[3] < '0' || value[3] > '9' || value[6] < '0' || value[6] > '9') {
        return false;
    }

    memcpy(out->expiry, value, 4);
    out->expiry[4]       = '\0';
    out->has_expiry      = true;

    memcpy(out->service_code, value + 4, 3);
    out->service_code[3]  = '\0';
    out->has_service_code = true;

    return true;
}

bool emv_format_expiry(const uint8_t *value, size_t value_len, char *out, size_t out_size)
{
    if (value == NULL || out == NULL || out_size < 6u) {
        return false;
    }

    unsigned month = 0;
    unsigned year  = 0;

    /* The bytes hold the digits in the code of binary coded decimal. */
    if (value_len == 2u) {
        /* Two bytes hold the year and the month, the century is implied. */
        year  = 2000u + ((unsigned)value[0] >> 4) * 10u + ((unsigned)value[0] & 0x0Fu);
        month = ((unsigned)value[1] >> 4) * 10u + ((unsigned)value[1] & 0x0Fu);
    } else if (value_len == 3u) {
        year  = 2000u + ((unsigned)value[0] >> 4) * 10u + ((unsigned)value[0] & 0x0Fu);
        month = ((unsigned)value[1] >> 4) * 10u + ((unsigned)value[1] & 0x0Fu);
    } else {
        return false;
    }

    if (month < 1u || month > 12u) {
        return false;
    }

    snprintf(out, out_size, "%02u/%02u", month, year % 100u);

    return true;
}

bool emv_format_expiry_digits(const char *digits, char *out, size_t out_size)
{
    if (digits == NULL || out == NULL || out_size < 6u) {
        return false;
    }

    if (digits[0] < '0' || digits[0] > '9' || digits[1] < '0' || digits[1] > '9' || digits[2] < '0' || digits[2] > '9' ||
        digits[3] < '0' || digits[3] > '9') {
        return false;
    }

    const unsigned month = ((unsigned)(digits[2] - '0')) * 10u + (unsigned)(digits[3] - '0');

    if (month < 1u || month > 12u) {
        return false;
    }

    snprintf(out, out_size, "%02u/%02u", month, ((unsigned)(digits[0] - '0')) * 10u + (unsigned)(digits[1] - '0'));

    return true;
}

bool emv_format_date(const uint8_t *value, size_t value_len, char *out, size_t out_size)
{
    if (value == NULL || out == NULL || value_len != 3u || out_size < 12u) {
        return false;
    }

    const unsigned year   = ((unsigned)value[0] >> 4) * 10u + ((unsigned)value[0] & 0x0Fu);
    const unsigned month  = ((unsigned)value[1] >> 4) * 10u + ((unsigned)value[1] & 0x0Fu);
    const unsigned day    = ((unsigned)value[2] >> 4) * 10u + ((unsigned)value[2] & 0x0Fu);

    if (month < 1u || month > 12u || day < 1u || day > 31u) {
        return false;
    }

    snprintf(out, out_size, "20%02u-%02u-%02u", year, month, day);

    return true;
}

bool emv_format_validity_date(const uint8_t *value, size_t value_len, char *out, size_t out_size)
{
    return emv_format_date(value, value_len, out, out_size);
}

bool emv_format_amount(const uint8_t *value, size_t value_len, char *out, size_t out_size)
{
    if (value == NULL || out == NULL || value_len == 0 || out_size < value_len * 2u + 1u) {
        return false;
    }

    size_t written = 0;

    for (size_t index = 0; index < value_len; index++) {
        const unsigned high = (unsigned)value[index] >> 4;
        const unsigned low  = (unsigned)value[index] & 0x0Fu;

        out[written++] = (char)(high < 10u ? '0' + high : '?');
        out[written++] = (char)(low < 10u ? '0' + low : '?');
    }

    out[written] = '\0';

    return true;
}

bool emv_format_binary_amount(const uint8_t *value, size_t value_len, char *out, size_t out_size)
{
    if (value == NULL || out == NULL || value_len == 0 || value_len > 4u || out_size < 16u) {
        return false;
    }

    uint32_t amount = 0;

    for (size_t index = value_len; index > 0; index--) {
        amount = (amount << 8) | value[index - 1u];
    }

    snprintf(out, out_size, "%lu", (unsigned long)amount);

    return true;
}

bool emv_format_country(const uint8_t *value, size_t value_len, char *out, size_t out_size)
{
    if (value == NULL || out == NULL || value_len != 2u || out_size < 4u) {
        return false;
    }

    const unsigned code = ((unsigned)value[0] >> 4) * 1000u + ((unsigned)value[0] & 0x0Fu) * 100u +
                          ((unsigned)value[1] >> 4) * 10u + ((unsigned)value[1] & 0x0Fu);

    const char *name = emv_country_name(code);

    if (name != NULL) {
        snprintf(out, out_size, "%s", name);
        return true;
    }

    snprintf(out, out_size, "%03u", code);

    return true;
}
