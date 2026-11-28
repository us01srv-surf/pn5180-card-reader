/*
 * The reader: the setup of the chip and the protocol that is used to talk to the cards.
 */
#pragma once

#include <stdbool.h>

#include "pn5180-14443.h"
#include "pn5180.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Sets the chip up. Returns false when the chip does not answer. */
bool reader_init(void);

/* The chip, NULL when the setup failed. */
pn5180_t *reader_device(void);

/* The protocol of the reader, NULL when the setup failed. */
pn5180_proto_t *reader_protocol(void);

#ifdef __cplusplus
}
#endif
