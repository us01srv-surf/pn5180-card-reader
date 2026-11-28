/*
 * Reading of a payment card: the poll, the selection of the card, the discovery
 * of the applications of the card and the reading of the records of the selected
 * application.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "pn5180-14443.h"
#include "pn5180.h"

#ifdef __cplusplus
extern "C" {
#endif

#define CARDREADER_MAX_APPS        8
#define CARDREADER_MAX_RECORDS     8
#define CARDREADER_MAX_RECORD_SIZE 256
#define CARDREADER_MAX_FCI_SIZE    256

typedef struct {
    uint8_t aid[16];
    size_t  aid_len;
    char    brand[32];
    char    label[64];
    uint8_t priority;
    bool    has_priority;
} cardreader_app_t;

typedef struct {
    uint8_t bytes[CARDREADER_MAX_RECORD_SIZE];
    size_t  len;
    uint8_t sfi;
    uint8_t record;
} cardreader_record_t;

typedef struct {
    /* The card itself. */
    uint8_t uid[10];
    size_t  uid_len;
    uint8_t atqa[2];
    uint8_t sak;
    char    card_type[32];

    /* The applications the card offers. */
    cardreader_app_t apps[CARDREADER_MAX_APPS];
    size_t           app_count;
    bool             has_ppse;

    /* The application that was read. */
    bool             app_read;
    cardreader_app_t app;
    uint8_t          fci[CARDREADER_MAX_FCI_SIZE];
    size_t           fci_len;
    uint8_t          gpo[CARDREADER_MAX_FCI_SIZE];
    size_t           gpo_len;
    cardreader_record_t records[CARDREADER_MAX_RECORDS];
    size_t              record_count;

    /* The values decoded from the records. */
    bool     has_track;
    bool     has_expiry;
    bool     has_cardholder;
    bool     has_issuer_country;
    char     pan[24];
    char     pan_masked[24];
    char     expiry[8];
    char     cardholder[64];
    char     issuer_country[8];
    uint16_t status;
    char     error[96];
} cardreader_report_t;

typedef struct {
    bool reveal_pan;    /* the card number is printed without the mask */
    bool read_records;  /* the records of the application are read */
} cardreader_options_t;

void cardreader_options_default(cardreader_options_t *options);

/* Reads the card in the field of the reader. Returns false when there is no card. */
bool cardreader_read(pn5180_t *pn5180, pn5180_proto_t *proto, const cardreader_options_t *options,
                      cardreader_report_t *report);

/*
 * Sends a command to the card in the field and returns its answer.
 *
 * The card is selected before the command is sent and released afterwards.
 */
bool cardreader_send_raw(pn5180_t *pn5180, pn5180_proto_t *proto, const uint8_t *apdu, size_t apdu_len,
                          uint8_t *response, size_t response_capacity, size_t *response_len, uint16_t *status);

/* Formats the report as text for a terminal. */
void cardreader_format_text(const cardreader_report_t *report, char *out, size_t out_size);

/* Formats the report as one JSON object. */
void cardreader_format_json(const cardreader_report_t *report, char *out, size_t out_size);

/* The name of a card type of the driver. */
const char *cardreader_card_type_name(pn5180_card_type_t type);

#ifdef __cplusplus
}
#endif
