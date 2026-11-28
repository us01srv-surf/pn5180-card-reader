#include "readerdata.h"

#include <stdio.h>
#include <string.h>

size_t readerdata_json_string(char *out, size_t out_size, const char *value)
{
    if (out == NULL || out_size < 3u) {
        return 0;
    }

    size_t written = 0;

    out[written++] = '"';

    if (value != NULL) {
        for (const char *index = value; *index != '\0'; index++) {
            const unsigned char character = (unsigned char)*index;

            char   piece[8];
            size_t piece_len = 0;

            switch (character) {
            case '"':
                piece[0]  = '\\';
                piece[1]  = '"';
                piece_len = 2;
                break;
            case '\\':
                piece[0]  = '\\';
                piece[1]  = '\\';
                piece_len = 2;
                break;
            case '\n':
                piece[0]  = '\\';
                piece[1]  = 'n';
                piece_len = 2;
                break;
            case '\r':
                piece[0]  = '\\';
                piece[1]  = 'r';
                piece_len = 2;
                break;
            case '\t':
                piece[0]  = '\\';
                piece[1]  = 't';
                piece_len = 2;
                break;
            default:
                if (character < 0x20u) {
                    piece_len = (size_t)snprintf(piece, sizeof(piece), "\\u%04x", character);
                } else {
                    piece[0]  = (char)character;
                    piece_len = 1;
                }
                break;
            }

            if (written + piece_len + 2u > out_size) {
                break;
            }

            memcpy(&out[written], piece, piece_len);
            written += piece_len;
        }
    }

    out[written++] = '"';
    out[written]   = '\0';

    return written;
}

size_t readerdata_record_to_json(const readerdata_record_t *record, char *out, size_t out_size)
{
    if (record == NULL || out == NULL || out_size == 0) {
        return 0;
    }

    char text[1024];

    int written = snprintf(text, sizeof(text), "{\"time\":");

    if (written < 0 || (size_t)written >= sizeof(text)) {
        return 0;
    }

    written += (int)readerdata_json_string(&text[written], sizeof(text) - written, record->time);

    written += snprintf(&text[written], sizeof(text) - written, ",\"uptime\":%lu,\"uid\":", (unsigned long)record->uptime_s);

    if ((size_t)written >= sizeof(text)) {
        return 0;
    }

    written += (int)readerdata_json_string(&text[written], sizeof(text) - written, record->uid);

    written += snprintf(&text[written], sizeof(text) - written, ",\"brand\":");

    if ((size_t)written >= sizeof(text)) {
        return 0;
    }

    written += (int)readerdata_json_string(&text[written], sizeof(text) - written, record->brand);

    written += snprintf(&text[written], sizeof(text) - written, ",\"label\":");

    if ((size_t)written >= sizeof(text)) {
        return 0;
    }

    written += (int)readerdata_json_string(&text[written], sizeof(text) - written, record->label);

    written += snprintf(&text[written], sizeof(text) - written, ",\"cardholder\":");

    if ((size_t)written >= sizeof(text)) {
        return 0;
    }

    written += (int)readerdata_json_string(&text[written], sizeof(text) - written, record->cardholder);

    written += snprintf(&text[written], sizeof(text) - written, ",\"expiry\":");

    if ((size_t)written >= sizeof(text)) {
        return 0;
    }

    written += (int)readerdata_json_string(&text[written], sizeof(text) - written, record->expiry);

    written += snprintf(&text[written], sizeof(text) - written, ",\"issuer\":");

    if ((size_t)written >= sizeof(text)) {
        return 0;
    }

    written += (int)readerdata_json_string(&text[written], sizeof(text) - written, record->issuer_country);

    written += snprintf(&text[written], sizeof(text) - written, ",\"pan\":");

    if ((size_t)written >= sizeof(text)) {
        return 0;
    }

    written += (int)readerdata_json_string(&text[written], sizeof(text) - written, record->pan);

    written += snprintf(&text[written], sizeof(text) - written, ",\"status\":\"%04X\"}", record->status);

    if (written < 0 || (size_t)written >= sizeof(text)) {
        return 0;
    }

    if ((size_t)written >= out_size) {
        return 0;
    }

    memcpy(out, text, (size_t)written + 1u);

    return (size_t)written;
}
