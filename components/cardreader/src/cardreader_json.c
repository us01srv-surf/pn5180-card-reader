#include "cardreader_json.h"

#include <stdio.h>
#include <string.h>

static void json_put(json_writer_t *writer, const char *text)
{
    if (writer->failed) {
        return;
    }

    const size_t text_len = strlen(text);

    if (writer->length + text_len + 1u > writer->size) {
        writer->failed = true;
        return;
    }

    memcpy(&writer->buffer[writer->length], text, text_len);
    writer->length += text_len;
    writer->buffer[writer->length] = '\0';
}

static void json_put_separator(json_writer_t *writer)
{
    if (writer->depth >= JSON_WRITER_MAX_DEPTH) {
        writer->failed = true;
        return;
    }

    if (writer->has_item[writer->depth]) {
        json_put(writer, ",");
    }

    writer->has_item[writer->depth] = true;
}

static void json_push(json_writer_t *writer)
{
    if (writer->depth + 1u >= JSON_WRITER_MAX_DEPTH) {
        writer->failed = true;
        return;
    }

    writer->depth++;
    writer->has_item[writer->depth] = false;
}

static void json_pop(json_writer_t *writer)
{
    if (writer->depth == 0) {
        writer->failed = true;
        return;
    }

    writer->depth--;
}

void json_init(json_writer_t *writer, char *buffer, size_t size)
{
    memset(writer, 0, sizeof(*writer));

    writer->buffer = buffer;
    writer->size   = size;

    if (buffer != NULL && size > 0) {
        buffer[0] = '\0';
    }
}

void json_object_begin(json_writer_t *writer)
{
    json_put_separator(writer);
    json_put(writer, "{");
    json_push(writer);
}

void json_object_end(json_writer_t *writer)
{
    json_pop(writer);
    json_put(writer, "}");
}

void json_array_begin(json_writer_t *writer)
{
    json_put_separator(writer);
    json_put(writer, "[");
    json_push(writer);
}

void json_array_end(json_writer_t *writer)
{
    json_pop(writer);
    json_put(writer, "]");
}

void json_key(json_writer_t *writer, const char *key)
{
    json_put_separator(writer);

    char quoted[128];
    snprintf(quoted, sizeof(quoted), "\"%s\":", key);
    json_put(writer, quoted);

    /* The value that follows belongs to the same level, it must not add a comma. */
    if (writer->depth < JSON_WRITER_MAX_DEPTH) {
        writer->has_item[writer->depth] = false;
    }
}

void json_string(json_writer_t *writer, const char *value)
{
    json_put_separator(writer);

    json_put(writer, "\"");

    if (value != NULL) {
        for (const char *index = value; *index != '\0'; index++) {
            const unsigned char character = (unsigned char)*index;

            switch (character) {
            case '"':
                json_put(writer, "\\\"");
                break;
            case '\\':
                json_put(writer, "\\\\");
                break;
            case '\n':
                json_put(writer, "\\n");
                break;
            case '\r':
                json_put(writer, "\\r");
                break;
            case '\t':
                json_put(writer, "\\t");
                break;
            default:
                if (character < 0x20u) {
                    char escaped[8];
                    snprintf(escaped, sizeof(escaped), "\\u%04x", character);
                    json_put(writer, escaped);
                } else {
                    char plain[2] = { (char)character, '\0' };
                    json_put(writer, plain);
                }
                break;
            }
        }
    }

    json_put(writer, "\"");
}

void json_number(json_writer_t *writer, long value)
{
    json_put_separator(writer);

    char text[24];
    snprintf(text, sizeof(text), "%ld", value);
    json_put(writer, text);
}

void json_boolean(json_writer_t *writer, bool value)
{
    json_put_separator(writer);
    json_put(writer, value ? "true" : "false");
}

void json_null(json_writer_t *writer)
{
    json_put_separator(writer);
    json_put(writer, "null");
}

void json_hex(json_writer_t *writer, const uint8_t *data, size_t len)
{
    json_put_separator(writer);
    json_put(writer, "\"");

    for (size_t index = 0; index < len; index++) {
        char byte[3];
        snprintf(byte, sizeof(byte), "%02X", data[index]);
        json_put(writer, byte);
    }

    json_put(writer, "\"");
}

void json_raw(json_writer_t *writer, const char *text)
{
    json_put_separator(writer);
    json_put(writer, text);
}
