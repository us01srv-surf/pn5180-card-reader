#include "emv_tlv.h"

#include <string.h>

static bool emv_tlv_read_tag(emv_tlv_reader_t *reader, uint16_t *tag, bool *constructed)
{
    if (reader->pos >= reader->len) {
        return false;
    }

    const uint8_t first = reader->data[reader->pos++];

    if (first == 0x00) {
        /* Padding is not a valid data object. */
        return false;
    }

    if ((first & 0x1Fu) != 0x1Fu) {
        *tag        = first;
        *constructed = (first & 0x20u) != 0u;
        return true;
    }

    if (reader->pos >= reader->len) {
        return false;
    }

    const uint8_t second = reader->data[reader->pos++];

    *tag         = (uint16_t)(((uint16_t)first << 8) | second);
    *constructed = (first & 0x20u) != 0u;

    if ((second & 0x1Fu) == 0x1Fu) {
        /* EMV does not use tags longer than two bytes. */
        return false;
    }

    return true;
}

static bool emv_tlv_read_length(emv_tlv_reader_t *reader, uint32_t *length)
{
    if (reader->pos >= reader->len) {
        return false;
    }

    const uint8_t first = reader->data[reader->pos++];

    uint32_t value = 0;

    if (first < 0x80u) {
        value = first;
    } else if (first == 0x80u) {
        /* Indefinite length, not allowed in EMV. */
        return false;
    } else {
        const uint8_t count = first & 0x7Fu;

        if (count > 3u || reader->pos + count > reader->len) {
            return false;
        }

        for (uint8_t index = 0; index < count; index++) {
            value = (value << 8) | reader->data[reader->pos++];
        }
    }

    if (value > reader->len - reader->pos) {
        /* The value does not fit into the buffer. */
        return false;
    }

    *length = value;

    return true;
}

void emv_tlv_reader_init(emv_tlv_reader_t *reader, const uint8_t *data, size_t len)
{
    reader->data = data;
    reader->len  = len;
    reader->pos  = 0;
}

bool emv_tlv_next(emv_tlv_reader_t *reader, emv_tlv_t *out)
{
    uint16_t tag         = 0;
    bool     constructed = false;
    uint32_t length      = 0;

    if (!emv_tlv_read_tag(reader, &tag, &constructed)) {
        return false;
    }

    if (!emv_tlv_read_length(reader, &length)) {
        return false;
    }

    out->tag         = tag;
    out->length      = (uint8_t)length;
    out->value       = &reader->data[reader->pos];
    out->constructed = constructed;

    /*
     * The directory entry of the payment system environment holds a template although the
     * bit of the constructed format is not set in its tag.
     */
    if (tag == 0x88u) {
        out->constructed = true;
    }

    reader->pos += length;

    return true;
}

bool emv_tlv_parse(const uint8_t *data, size_t len, emv_tlv_t *out)
{
    emv_tlv_reader_t reader;

    emv_tlv_reader_init(&reader, data, len);

    return emv_tlv_next(&reader, out);
}

static bool emv_tlv_flatten_into(const uint8_t *data, size_t len, emv_tlv_list_t *list, uint8_t depth)
{
    emv_tlv_reader_t reader;

    emv_tlv_reader_init(&reader, data, len);

    emv_tlv_t item;
    while (emv_tlv_next(&reader, &item)) {
        if (list->count >= EMV_TLV_MAX_ITEMS) {
            list->truncated = true;
            return false;
        }

        item.depth = depth;
        list->items[list->count++] = item;

        if (item.constructed && depth + 1u < EMV_TLV_MAX_DEPTH) {
            if (!emv_tlv_flatten_into(item.value, item.length, list, depth + 1u)) {
                return false;
            }
        }
    }

    return true;
}

bool emv_tlv_flatten(const uint8_t *data, size_t len, emv_tlv_list_t *list)
{
    list->count     = 0;
    list->truncated = false;

    return emv_tlv_flatten_into(data, len, list, 0);
}

const emv_tlv_t *emv_tlv_list_find(const emv_tlv_list_t *list, uint16_t tag)
{
    for (size_t index = 0; index < list->count; index++) {
        if (list->items[index].tag == tag) {
            return &list->items[index];
        }
    }

    return NULL;
}

bool emv_tlv_find(const uint8_t *data, size_t len, uint16_t tag, emv_tlv_t *out)
{
    emv_tlv_list_t list;

    if (!emv_tlv_flatten(data, len, &list)) {
        return false;
    }

    const emv_tlv_t *found = emv_tlv_list_find(&list, tag);
    if (found == NULL) {
        return false;
    }

    *out = *found;
    return true;
}
