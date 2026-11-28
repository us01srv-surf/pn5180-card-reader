/*
 * The reading of a payment card: the poll, the selection, the applications of the
 * card and the records of the application that was read.
 */
#include "cardreader.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cardreader_json.h"
#include "emv.h"
#include "emv_tlv.h"

#define CARDREADER_BUFFER_SIZE 512

bool cardreader_send_raw(pn5180_t *pn5180, pn5180_proto_t *proto, const uint8_t *apdu, size_t apdu_len,
                          uint8_t *response, size_t response_capacity, size_t *response_len, uint16_t *status)
{
    *response_len = response_capacity;
    *status       = 0;

    pn5180_uids_array_t *uids = proto->get_all_uids(proto);

    if (uids == NULL || uids->uids_count < 1) {
        free(uids);
        return false;
    }

    pn5180_uid_t uid = uids->uids[0];

    free(uids);

    int blocks_count = 0;
    int block_size   = 0;

    const bool select_again = proto->detect_card_type_and_capacity(pn5180, &uid, &blocks_count, &block_size);

    if (!proto->select_by_uid(proto, &uid)) {
        return false;
    }

    if (select_again && !proto->select_by_uid(proto, &uid)) {
        return false;
    }

    if (!pn5180->iso14443_layer4_active) {
        return false;
    }

    if (!pn5180_14443_4_transceive(pn5180, apdu, apdu_len, response, response_len)) {
        return false;
    }

    uint16_t status_word = 0;

    emv_parse_response(response, *response_len, NULL, NULL, &status_word);

    *status = status_word;

    proto->halt(proto);

    return true;
}

static void cardreader_copy(char *destination, size_t destination_size, const char *source)
{
    if (destination_size == 0) {
        return;
    }

    if (source == NULL) {
        destination[0] = '\0';
        return;
    }

    snprintf(destination, destination_size, "%s", source);
}

static void cardreader_copy_value(char *destination, size_t destination_size, const uint8_t *value, size_t value_len)
{
    if (destination_size == 0) {
        return;
    }

    if (value == NULL || value_len == 0) {
        destination[0] = '\0';
        return;
    }

    snprintf(destination, destination_size, "%.*s", (int)value_len, (const char *)value);
}

const char *cardreader_card_type_name(pn5180_card_type_t type)
{
    switch (type) {
    case PN5180_MIFARE_CLASSIC_1K:
        return "MIFARE Classic 1K";
    case PN5180_MIFARE_CLASSIC_MINI:
        return "MIFARE Classic Mini";
    case PN5180_MIFARE_CLASSIC_4K:
        return "MIFARE Classic 4K";
    case PN5180_MIFARE_PLUS_2K:
        return "MIFARE Plus 2K";
    case PN5180_MIFARE_PLUS_4K:
        return "MIFARE Plus 4K";
    case PN5180_MIFARE_ULTRALIGHT:
        return "MIFARE Ultralight";
    case PN5180_MIFARE_ULTRALIGHT_C:
        return "MIFARE Ultralight C";
    case PN5180_MIFARE_ULTRALIGHT_EV1:
        return "MIFARE Ultralight EV1";
    case PN5180_MIFARE_NTAG210:
        return "NTAG210";
    case PN5180_MIFARE_NTAG212:
        return "NTAG212";
    case PN5180_MIFARE_NTAG213:
        return "NTAG213";
    case PN5180_MIFARE_NTAG215:
        return "NTAG215";
    case PN5180_MIFARE_NTAG216:
        return "NTAG216";
    case PN5180_MIFARE_DESFIRE:
        return "ISO14443-4 card";
    case PN5180_15693:
        return "ISO15693 tag";
    default:
        return "unknown card";
    }
}

void cardreader_options_default(cardreader_options_t *options)
{
    options->reveal_pan   = false;
    options->read_records = true;
}

static bool cardreader_exchange(pn5180_t *pn5180, const uint8_t *apdu, size_t apdu_len, uint8_t *response,
                                size_t response_capacity, size_t *response_len, uint16_t *status)
{
    *response_len = response_capacity;

    if (!pn5180_14443_4_transceive(pn5180, apdu, apdu_len, response, response_len)) {
        *status = 0;
        return false;
    }

    uint16_t status_word = 0;

    if (!emv_parse_response(response, *response_len, NULL, NULL, &status_word)) {
        *status = 0;
        return false;
    }

    *status = status_word;

    return true;
}

static void cardreader_parse_application_entry(const uint8_t *data, size_t data_len, cardreader_report_t *report)
{
    if (report->app_count >= CARDREADER_MAX_APPS) {
        return;
    }

    emv_tlv_list_t list;

    if (!emv_tlv_flatten(data, data_len, &list)) {
        return;
    }

    const emv_tlv_t *aid = emv_tlv_list_find(&list, 0x4F);

    if (aid == NULL || aid->length == 0 || aid->length > sizeof(report->apps[0].aid)) {
        return;
    }

    cardreader_app_t *application = &report->apps[report->app_count];

    memset(application, 0, sizeof(*application));

    memcpy(application->aid, aid->value, aid->length);
    application->aid_len = aid->length;

    const char *brand = emv_aid_brand(application->aid, application->aid_len);
    cardreader_copy(application->brand, sizeof(application->brand), brand != NULL ? brand : "unknown scheme");

    const emv_tlv_t *label = emv_tlv_list_find(&list, 0x50);

    if (label == NULL) {
        label = emv_tlv_list_find(&list, 0x9F12);
    }

    if (label != NULL) {
        cardreader_copy_value(application->label, sizeof(application->label), label->value, label->length);
    }

    const emv_tlv_t *priority = emv_tlv_list_find(&list, 0x87);

    if (priority != NULL && priority->length >= 1u) {
        /* The priority is in the lower five bits, the upper bit says if it is there at all. */
        application->priority     = priority->value[0] & 0x1Fu;
        application->has_priority = (priority->value[0] & 0x80u) != 0u;
    }

    report->app_count++;
}

static void cardreader_parse_directory(const uint8_t *data, size_t data_len, cardreader_report_t *report)
{
    emv_tlv_reader_t reader;

    emv_tlv_reader_init(&reader, data, data_len);

    emv_tlv_t fci;

    if (!emv_tlv_next(&reader, &fci) || fci.tag != 0x6F) {
        return;
    }

    emv_tlv_reader_t fci_reader;

    emv_tlv_reader_init(&fci_reader, fci.value, fci.length);

    emv_tlv_t template;

    while (emv_tlv_next(&fci_reader, &template)) {
        if (template.tag == 0x88) {
            cardreader_parse_application_entry(template.value, template.length, report);
            continue;
        }

        if (template.tag != 0xA5 && template.tag != 0xBF0C) {
            continue;
        }

        emv_tlv_reader_t proprietary;

        emv_tlv_reader_init(&proprietary, template.value, template.length);

        emv_tlv_t entry;

        while (emv_tlv_next(&proprietary, &entry)) {
            if (entry.tag == 0x88) {
                cardreader_parse_application_entry(entry.value, entry.length, report);
            }
        }
    }
}

static bool cardreader_select_ppse(pn5180_t *pn5180, cardreader_report_t *report)
{
    static const uint8_t ppse_name[] = { 0x2F, 0x00 };

    uint8_t apdu[16];

    const size_t apdu_len = emv_build_select(apdu, sizeof(apdu), ppse_name, sizeof(ppse_name));

    if (apdu_len == 0) {
        cardreader_copy(report->error, sizeof(report->error), "the PPSE command could not be built");
        return false;
    }

    uint8_t  response[CARDREADER_BUFFER_SIZE];
    size_t   response_len = 0;
    uint16_t status       = 0;

    if (!cardreader_exchange(pn5180, apdu, apdu_len, response, sizeof(response), &response_len, &status)) {
        cardreader_copy(report->error, sizeof(report->error), "the card did not answer the PPSE selection");
        return false;
    }

    report->status = status;

    if (!emv_status_ok(status)) {
        snprintf(report->error, sizeof(report->error), "the PPSE selection failed (status %04X)", status);
        return false;
    }

    cardreader_parse_directory(response, response_len - 2u, report);

    report->has_ppse = true;

    return true;
}

static void cardreader_parse_fci(const uint8_t *data, size_t data_len, cardreader_app_t *application)
{
    emv_tlv_list_t list;

    if (!emv_tlv_flatten(data, data_len, &list)) {
        return;
    }

    const emv_tlv_t *label = emv_tlv_list_find(&list, 0x50);

    if (label == NULL) {
        label = emv_tlv_list_find(&list, 0x9F12);
    }

    if (label != NULL) {
        cardreader_copy_value(application->label, sizeof(application->label), label->value, label->length);
    }

    const emv_tlv_t *priority = emv_tlv_list_find(&list, 0x87);

    if (priority != NULL && priority->length >= 1u) {
        application->priority     = priority->value[0] & 0x1Fu;
        application->has_priority = (priority->value[0] & 0x80u) != 0u;
    }
}

static bool cardreader_select_application(pn5180_t *pn5180, const cardreader_app_t *application,
                                           cardreader_report_t *report)
{
    uint8_t apdu[32];

    const size_t apdu_len = emv_build_select(apdu, sizeof(apdu), application->aid, application->aid_len);

    if (apdu_len == 0) {
        cardreader_copy(report->error, sizeof(report->error), "the select command could not be built");
        return false;
    }

    uint8_t  response[CARDREADER_BUFFER_SIZE];
    size_t   response_len = 0;
    uint16_t status       = 0;

    if (!cardreader_exchange(pn5180, apdu, apdu_len, response, sizeof(response), &response_len, &status)) {
        cardreader_copy(report->error, sizeof(report->error), "the card did not answer the selection of the application");
        return false;
    }

    report->status = status;

    if (!emv_status_ok(status)) {
        snprintf(report->error, sizeof(report->error), "the application refused the selection (status %04X)", status);
        return false;
    }

    const size_t data_len = response_len - 2u;

    if (data_len > sizeof(report->fci)) {
        cardreader_copy(report->error, sizeof(report->error), "the file control information is too long");
        return false;
    }

    memcpy(report->fci, response, data_len);
    report->fci_len = data_len;

    report->app = *application;

    cardreader_parse_fci(report->fci, report->fci_len, &report->app);

    return true;
}

static size_t cardreader_build_pdol_data(const uint8_t *pdol, size_t pdol_len, uint8_t *out, size_t out_size)
{
    size_t written = 0;
    size_t offset  = 0;

    while (offset + 1u < pdol_len) {
        const uint8_t first = pdol[offset++];

        if ((first & 0x1Fu) == 0x1Fu) {
            if (offset >= pdol_len) {
                break;
            }

            offset++; /* The second byte of the tag. */
        }

        const uint8_t length = pdol[offset++];

        if (written + length > out_size) {
            break;
        }

        /* The reader is not a terminal, the values of the list are not known and stay zero. */
        memset(&out[written], 0, length);
        written += length;
    }

    return written;
}

static bool cardreader_get_processing_options(pn5180_t *pn5180, cardreader_report_t *report)
{
    uint8_t pdol[64];
    size_t  pdol_len = 0;

    emv_tlv_list_t fci_list;

    if (emv_tlv_flatten(report->fci, report->fci_len, &fci_list)) {
        const emv_tlv_t *pdol_tag = emv_tlv_list_find(&fci_list, 0x9F38);

        if (pdol_tag != NULL && pdol_tag->length <= sizeof(pdol)) {
            memcpy(pdol, pdol_tag->value, pdol_tag->length);
            pdol_len = pdol_tag->length;
        }
    }

    uint8_t pdol_data[64];

    const size_t pdol_data_len = cardreader_build_pdol_data(pdol, pdol_len, pdol_data, sizeof(pdol_data));

    uint8_t apdu[EMV_APDU_MAX_LEN];

    const size_t apdu_len = emv_build_gpo(apdu, sizeof(apdu), pdol, pdol_len, pdol_data, pdol_data_len);

    if (apdu_len == 0) {
        cardreader_copy(report->error, sizeof(report->error), "the processing options command could not be built");
        return false;
    }

    uint8_t  response[CARDREADER_BUFFER_SIZE];
    size_t   response_len = 0;
    uint16_t status       = 0;

    if (!cardreader_exchange(pn5180, apdu, apdu_len, response, sizeof(response), &response_len, &status)) {
        cardreader_copy(report->error, sizeof(report->error), "the card did not answer the processing options");
        return false;
    }

    report->status = status;

    const size_t data_len = response_len - 2u;

    if (data_len > sizeof(report->gpo)) {
        cardreader_copy(report->error, sizeof(report->error), "the processing options answer is too long");
        return false;
    }

    memcpy(report->gpo, response, data_len);
    report->gpo_len = data_len;

    if (!emv_status_ok(status)) {
        snprintf(report->error, sizeof(report->error), "the processing options failed (status %04X)", status);
        return false;
    }

    return true;
}

static bool cardreader_read_records(pn5180_t *pn5180, cardreader_report_t *report)
{
    emv_tlv_list_t list;

    if (!emv_tlv_flatten(report->gpo, report->gpo_len, &list)) {
        cardreader_copy(report->error, sizeof(report->error), "the answer of the card is not a valid template");
        return false;
    }

    const emv_tlv_t *afl = emv_tlv_list_find(&list, 0x94);

    if (afl == NULL) {
        cardreader_copy(report->error, sizeof(report->error), "the card did not name the files to read");
        return false;
    }

    for (size_t offset = 0; offset + 4u <= afl->length; offset += 4u) {
        const uint8_t first_record = afl->value[offset];
        const uint8_t last_record  = afl->value[offset + 1u];
        const uint8_t sfi          = afl->value[offset + 2u];

        if (sfi == 0 || sfi > 30u) {
            continue;
        }

        for (uint8_t record = first_record; record <= last_record; record++) {
            if (report->record_count >= CARDREADER_MAX_RECORDS) {
                return true;
            }

            uint8_t apdu[8];

            const size_t apdu_len = emv_build_read_record(apdu, sizeof(apdu), sfi, record);

            if (apdu_len == 0) {
                continue;
            }

            uint8_t  response[CARDREADER_BUFFER_SIZE];
            size_t   response_len = 0;
            uint16_t status       = 0;

            if (!cardreader_exchange(pn5180, apdu, apdu_len, response, sizeof(response), &response_len, &status)) {
                break;
            }

            report->status = status;

            if (!emv_status_ok(status)) {
                break;
            }

            const size_t data_len = response_len - 2u;

            if (data_len > sizeof(report->records[0].bytes)) {
                break;
            }

            cardreader_record_t *entry = &report->records[report->record_count];

            memcpy(entry->bytes, response, data_len);
            entry->len    = data_len;
            entry->sfi    = sfi;
            entry->record = record;

            report->record_count++;
        }
    }

    return true;
}

static void cardreader_decode_records(cardreader_report_t *report, const cardreader_options_t *options)
{
    for (size_t index = 0; index < report->record_count; index++) {
        emv_tlv_list_t list;

        if (!emv_tlv_flatten(report->records[index].bytes, report->records[index].len, &list)) {
            continue;
        }

        const emv_tlv_t *track2 = emv_tlv_list_find(&list, 0x57);

        if (track2 != NULL) {
            emv_track_t track;

            if (emv_decode_track2(track2->value, track2->length, &track)) {
                report->has_track = true;

                if (options->reveal_pan) {
                    cardreader_copy(report->pan, sizeof(report->pan), track.pan);
                }

                emv_mask_pan((const uint8_t *)track.pan, track.pan_len, report->pan_masked, sizeof(report->pan_masked));

                if (track.has_expiry && !report->has_expiry) {
                    char formatted[8];

                    if (emv_format_expiry_digits(track.expiry, formatted, sizeof(formatted))) {
                        cardreader_copy(report->expiry, sizeof(report->expiry), formatted);
                        report->has_expiry = true;
                    }
                }
            }
        }

        const emv_tlv_t *track2_discretionary = emv_tlv_list_find(&list, 0x9F20);

        if (track2_discretionary != NULL && !report->has_expiry) {
            emv_track_t track;

            if (emv_decode_track2_discretionary(track2_discretionary->value, track2_discretionary->length, &track)) {
                char formatted[8];

                if (emv_format_expiry_digits(track.expiry, formatted, sizeof(formatted))) {
                    cardreader_copy(report->expiry, sizeof(report->expiry), formatted);
                    report->has_expiry = true;
                }
            }
        }

        const emv_tlv_t *cardholder = emv_tlv_list_find(&list, 0x5F20);

        if (cardholder != NULL && !report->has_cardholder) {
            cardreader_copy_value(report->cardholder, sizeof(report->cardholder), cardholder->value, cardholder->length);
            report->has_cardholder = true;
        }

        const emv_tlv_t *expiry = emv_tlv_list_find(&list, 0x5F24);

        if (expiry != NULL && !report->has_expiry) {
            char formatted[8];

            if (emv_format_expiry(expiry->value, expiry->length, formatted, sizeof(formatted))) {
                cardreader_copy(report->expiry, sizeof(report->expiry), formatted);
                report->has_expiry = true;
            }
        }

        const emv_tlv_t *country = emv_tlv_list_find(&list, 0x5F28);

        if (country != NULL && !report->has_issuer_country) {
            char formatted[8];

            if (emv_format_country(country->value, country->length, formatted, sizeof(formatted))) {
                cardreader_copy(report->issuer_country, sizeof(report->issuer_country), formatted);
                report->has_issuer_country = true;
            }
        }
    }
}

bool cardreader_read(pn5180_t *pn5180, pn5180_proto_t *proto, const cardreader_options_t *options,
                      cardreader_report_t *report)
{
    memset(report, 0, sizeof(*report));

    pn5180_uids_array_t *uids = proto->get_all_uids(proto);

    if (uids == NULL || uids->uids_count < 1) {
        free(uids);
        cardreader_copy(report->error, sizeof(report->error), "no card in the field of the reader");
        return false;
    }

    pn5180_uid_t uid = uids->uids[0];

    free(uids);

    report->uid_len = (size_t)uid.uid_length;

    if (report->uid_len > sizeof(report->uid)) {
        report->uid_len = sizeof(report->uid);
    }

    memcpy(report->uid, uid.uid, report->uid_len);
    memcpy(report->atqa, uid.atqa, sizeof(report->atqa));
    report->sak = uid.sak;

    int blocks_count = 0;
    int block_size   = 0;

    const bool select_again = proto->detect_card_type_and_capacity(pn5180, &uid, &blocks_count, &block_size);

    cardreader_copy(report->card_type, sizeof(report->card_type), cardreader_card_type_name(uid.subtype));

    if (!proto->select_by_uid(proto, &uid)) {
        cardreader_copy(report->error, sizeof(report->error), "the card could not be selected");
        return false;
    }

    if (select_again && !proto->select_by_uid(proto, &uid)) {
        cardreader_copy(report->error, sizeof(report->error), "the card could not be selected");
        return false;
    }

    if (!pn5180->iso14443_layer4_active) {
        snprintf(report->error, sizeof(report->error), "the card does not speak ISO14443-4, it holds no payment data");
        return false;
    }

    bool app_selected = false;

    if (!cardreader_select_ppse(pn5180, report)) {
        /* Cards without a PPSE are read with the AID of the known schemes. */
        static const uint8_t visa[]  = { 0xA0, 0x00, 0x00, 0x03, 0x10, 0x10 };
        static const uint8_t master[] = { 0xA0, 0x00, 0x00, 0x04, 0x10, 0x10 };

        cardreader_app_t fallback;

        memset(&fallback, 0, sizeof(fallback));

        memcpy(fallback.aid, visa, sizeof(visa));
        fallback.aid_len = sizeof(visa);
        cardreader_copy(fallback.brand, sizeof(fallback.brand), "Visa");

        if (cardreader_select_application(pn5180, &fallback, report)) {
            report->app_count = 1;
            report->apps[0]   = report->app;
            report->has_ppse  = false;
            app_selected      = true;
        } else {
            memcpy(fallback.aid, master, sizeof(master));
            fallback.aid_len = sizeof(master);
            cardreader_copy(fallback.brand, sizeof(fallback.brand), "Mastercard");

            if (!cardreader_select_application(pn5180, &fallback, report)) {
                return false;
            }

            report->app_count = 1;
            report->apps[0]   = report->app;
            report->has_ppse  = false;
            app_selected      = true;
        }
    }

    if (report->app_count == 0) {
        cardreader_copy(report->error, sizeof(report->error), "the card offers no application");
        return false;
    }

    if (!app_selected) {
        /* The application with the lowest priority number is the one the card prefers. */
        size_t chosen = 0;

        for (size_t index = 1; index < report->app_count; index++) {
            if (report->apps[index].has_priority && !report->apps[chosen].has_priority) {
                chosen = index;
            } else if (report->apps[index].has_priority && report->apps[chosen].has_priority &&
                       report->apps[index].priority < report->apps[chosen].priority) {
                chosen = index;
            }
        }

        if (!cardreader_select_application(pn5180, &report->apps[chosen], report)) {
            return false;
        }
    }

    if (!cardreader_get_processing_options(pn5180, report)) {
        return false;
    }

    if (options->read_records) {
        cardreader_read_records(pn5180, report);
    }

    cardreader_decode_records(report, options);

    report->app_read = true;

    proto->halt(proto);

    return true;
}

static void cardreader_append(char *out, size_t out_size, const char *text)
{
    const size_t length = strlen(out);

    if (length + 1u >= out_size) {
        return;
    }

    snprintf(&out[length], out_size - length, "%s", text);
}

void cardreader_format_text(const cardreader_report_t *report, char *out, size_t out_size)
{
    if (out == NULL || out_size == 0) {
        return;
    }

    out[0] = '\0';

    char line[256];

    snprintf(line, sizeof(line), "Card        : %s\n", report->card_type);
    cardreader_append(out, out_size, line);

    snprintf(line, sizeof(line), "UID         : ");
    cardreader_append(out, out_size, line);

    for (size_t index = 0; index < report->uid_len; index++) {
        snprintf(line, sizeof(line), "%02X%s", report->uid[index], index + 1u == report->uid_len ? "" : " ");
        cardreader_append(out, out_size, line);
    }

    cardreader_append(out, out_size, "\n");

    snprintf(line, sizeof(line), "ATQA        : %02X %02X\n", report->atqa[0], report->atqa[1]);
    cardreader_append(out, out_size, line);

    snprintf(line, sizeof(line), "SAK         : %02X\n", report->sak);
    cardreader_append(out, out_size, line);

    if (report->app_count > 0) {
        cardreader_append(out, out_size, "Applications:\n");

        for (size_t index = 0; index < report->app_count; index++) {
            const cardreader_app_t *application = &report->apps[index];

            char aid[40];

            size_t written = 0;

            aid[0] = '\0';

            for (size_t byte = 0; byte < application->aid_len; byte++) {
                written += (size_t)snprintf(&aid[written], sizeof(aid) - written, "%02X", application->aid[byte]);
            }

            snprintf(line, sizeof(line), "  %-14s %-40s \"%s\"", application->brand, aid, application->label);
            cardreader_append(out, out_size, line);

            if (application->has_priority) {
                snprintf(line, sizeof(line), "  priority %u", application->priority);
                cardreader_append(out, out_size, line);
            }

            cardreader_append(out, out_size, "\n");
        }
    }

    if (report->app_read) {
        snprintf(line, sizeof(line), "Application : %s (%s)\n", report->app.label, report->app.brand);
        cardreader_append(out, out_size, line);

        snprintf(line, sizeof(line), "Status      : %04X %s\n", report->status, emv_status_text(report->status));
        cardreader_append(out, out_size, line);

        if (report->has_cardholder) {
            snprintf(line, sizeof(line), "Cardholder  : %s\n", report->cardholder);
            cardreader_append(out, out_size, line);
        }

        if (report->has_expiry) {
            snprintf(line, sizeof(line), "Expiry      : %s\n", report->expiry);
            cardreader_append(out, out_size, line);
        }

        if (report->has_issuer_country) {
            snprintf(line, sizeof(line), "Issuer      : %s\n", report->issuer_country);
            cardreader_append(out, out_size, line);
        }

        if (report->pan_masked[0] != '\0') {
            snprintf(line, sizeof(line), "Card number : %s\n", report->pan_masked);
            cardreader_append(out, out_size, line);
        }
    }

    if (report->record_count > 0) {
        cardreader_append(out, out_size, "Records:\n");

        for (size_t index = 0; index < report->record_count; index++) {
            const cardreader_record_t *record = &report->records[index];

            snprintf(line, sizeof(line), "  SFI %u record %u: ", record->sfi, record->record);
            cardreader_append(out, out_size, line);

            for (size_t byte = 0; byte < record->len; byte++) {
                snprintf(line, sizeof(line), "%02X", record->bytes[byte]);
                cardreader_append(out, out_size, line);
            }

            cardreader_append(out, out_size, "\n");
        }
    }

    if (report->error[0] != '\0') {
        snprintf(line, sizeof(line), "Note        : %s\n", report->error);
        cardreader_append(out, out_size, line);
    }
}

void cardreader_format_json(const cardreader_report_t *report, char *out, size_t out_size)
{
    if (out == NULL || out_size == 0) {
        return;
    }

    json_writer_t writer;

    json_init(&writer, out, out_size);

    json_object_begin(&writer);

    json_key(&writer, "card");

    json_object_begin(&writer);
    json_key(&writer, "type");
    json_string(&writer, report->card_type);
    json_key(&writer, "uid");
    json_hex(&writer, report->uid, report->uid_len);
    json_key(&writer, "atqa");
    json_hex(&writer, report->atqa, sizeof(report->atqa));
    json_key(&writer, "sak");
    {
        char hex[3];
        snprintf(hex, sizeof(hex), "%02X", report->sak);
        json_string(&writer, hex);
    }
    json_object_end(&writer);

    json_key(&writer, "applications");

    json_array_begin(&writer);

    for (size_t index = 0; index < report->app_count; index++) {
        const cardreader_app_t *application = &report->apps[index];

        json_object_begin(&writer);
        json_key(&writer, "aid");
        json_hex(&writer, application->aid, application->aid_len);
        json_key(&writer, "brand");
        json_string(&writer, application->brand);
        json_key(&writer, "label");
        json_string(&writer, application->label);
        json_object_end(&writer);
    }

    json_array_end(&writer);

    json_key(&writer, "application");

    if (report->app_read) {
        json_object_begin(&writer);
        json_key(&writer, "aid");
        json_hex(&writer, report->app.aid, report->app.aid_len);
        json_key(&writer, "brand");
        json_string(&writer, report->app.brand);
        json_key(&writer, "label");
        json_string(&writer, report->app.label);
        json_key(&writer, "status");
        {
            char status[8];
            snprintf(status, sizeof(status), "%04X", report->status);
            json_string(&writer, status);
        }
        json_object_end(&writer);
    } else {
        json_null(&writer);
    }

    json_key(&writer, "cardholder");

    if (report->has_cardholder) {
        json_string(&writer, report->cardholder);
    } else {
        json_null(&writer);
    }

    json_key(&writer, "expiry");

    if (report->has_expiry) {
        json_string(&writer, report->expiry);
    } else {
        json_null(&writer);
    }

    json_key(&writer, "issuer_country");

    if (report->has_issuer_country) {
        json_string(&writer, report->issuer_country);
    } else {
        json_null(&writer);
    }

    json_key(&writer, "pan");

    if (report->pan[0] != '\0') {
        json_string(&writer, report->pan);
    } else {
        json_null(&writer);
    }

    json_key(&writer, "pan_masked");

    if (report->pan_masked[0] != '\0') {
        json_string(&writer, report->pan_masked);
    } else {
        json_null(&writer);
    }

    json_key(&writer, "records");

    json_array_begin(&writer);

    for (size_t index = 0; index < report->record_count; index++) {
        const cardreader_record_t *record = &report->records[index];

        json_object_begin(&writer);
        json_key(&writer, "sfi");
        json_number(&writer, record->sfi);
        json_key(&writer, "record");
        json_number(&writer, record->record);
        json_key(&writer, "data");
        json_hex(&writer, record->bytes, record->len);
        json_object_end(&writer);
    }

    json_array_end(&writer);

    if (report->error[0] != '\0') {
        json_key(&writer, "note");
        json_string(&writer, report->error);
    }

    json_object_end(&writer);

    if (writer.failed) {
        snprintf(out, out_size, "{\"error\":\"the result does not fit into the buffer\"}");
    }
}
