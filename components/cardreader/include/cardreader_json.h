/*
 * A small JSON writer: enough to print the result of a card read as one object.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define JSON_WRITER_MAX_DEPTH 8

typedef struct {
    char   *buffer;
    size_t  size;
    size_t  length;
    bool    failed;
    uint8_t depth;
    bool    needs_comma[JSON_WRITER_MAX_DEPTH];
    bool    has_item[JSON_WRITER_MAX_DEPTH];
} json_writer_t;

void json_init(json_writer_t *writer, char *buffer, size_t size);

void json_object_begin(json_writer_t *writer);
void json_object_end(json_writer_t *writer);
void json_array_begin(json_writer_t *writer);
void json_array_end(json_writer_t *writer);
void json_key(json_writer_t *writer, const char *key);
void json_string(json_writer_t *writer, const char *value);
void json_number(json_writer_t *writer, long value);
void json_boolean(json_writer_t *writer, bool value);
void json_null(json_writer_t *writer);
void json_hex(json_writer_t *writer, const uint8_t *data, size_t len);
void json_raw(json_writer_t *writer, const char *text);

#ifdef __cplusplus
}
#endif
