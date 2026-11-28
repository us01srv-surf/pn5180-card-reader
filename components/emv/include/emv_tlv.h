/*
 * BER-TLV parsing for EMV data objects.
 *
 * The reader follows EMV Book 3, Annex A: tags are one or two bytes, lengths are
 * short form (1 byte) or long form (up to 3 length bytes). Indefinite lengths are
 * not used by EMV and are rejected.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define EMV_TLV_MAX_ITEMS 192
#define EMV_TLV_MAX_DEPTH 8

typedef struct {
    uint16_t       tag;         /* tag number, e.g. 0x9F26 */
    uint8_t        length;      /* length of the value in bytes */
    const uint8_t *value;       /* value bytes, not owned */
    bool           constructed; /* the value holds a nested template */
    uint8_t        depth;       /* 0 for the top level */
} emv_tlv_t;

typedef struct {
    const uint8_t *data;
    size_t         len;
    size_t         pos;
} emv_tlv_reader_t;

/* A flat list of the data objects of a template, nested objects included. */
typedef struct {
    emv_tlv_t items[EMV_TLV_MAX_ITEMS];
    size_t    count;
    bool      truncated;
} emv_tlv_list_t;

void emv_tlv_reader_init(emv_tlv_reader_t *reader, const uint8_t *data, size_t len);

/* Reads the next data object. Returns false at the end of the data or on a malformed object. */
bool emv_tlv_next(emv_tlv_reader_t *reader, emv_tlv_t *out);

/* Parses the first data object of a buffer. */
bool emv_tlv_parse(const uint8_t *data, size_t len, emv_tlv_t *out);

/* Finds the first data object with the given tag, searching nested templates as well. */
bool emv_tlv_find(const uint8_t *data, size_t len, uint16_t tag, emv_tlv_t *out);

/* Collects the data objects of a template into a flat list. */
bool emv_tlv_flatten(const uint8_t *data, size_t len, emv_tlv_list_t *list);

/* Finds the first data object with the given tag in a flat list. */
const emv_tlv_t *emv_tlv_list_find(const emv_tlv_list_t *list, uint16_t tag);

#ifdef __cplusplus
}
#endif
