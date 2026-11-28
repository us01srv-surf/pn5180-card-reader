/*
 * The records of the captured cards on the SD card.
 *
 * Every card that is captured is written as one line of JSON into the file
 * records.jsonl. The file is read from the end when the web interface asks for
 * the list of the records.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "readerdata.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The place where the SD card is mounted. */
#define STORAGE_MOUNT_POINT "/sdcard"

/* The name of the file with the records. */
#define STORAGE_FILE_PATH STORAGE_MOUNT_POINT "/" STORAGE_RECORDS_FILE

/* Mounts the SD card. Returns false when there is no card or it can not be read. */
bool storage_mount(void);

/* True when the SD card is mounted. */
bool storage_is_mounted(void);

/* Writes a record to the file, the newest record comes last. */
bool storage_append(const readerdata_record_t *record);

/*
 * Reads the newest records into a buffer as lines of JSON, the oldest comes
 * first. Returns the number of bytes that were written.
 */
size_t storage_read_last(char *out, size_t out_size, size_t max_records);

/* The number of the records in the file. */
bool storage_count(size_t *count);

/* Removes all the records. */
bool storage_clear(void);

#ifdef __cplusplus
}
#endif
