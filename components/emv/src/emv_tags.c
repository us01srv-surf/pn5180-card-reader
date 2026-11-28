/*
 * Names of the EMV data objects and the AIDs of the payment schemes.
 *
 * The AID table holds prefixes: an AID of a card matches when it starts with the
 * bytes of an entry, so that the different variants of a scheme are covered.
 */
#include "emv.h"

#include <string.h>

typedef struct {
    uint16_t    tag;
    const char *name;
} emv_tag_entry_t;

static const emv_tag_entry_t emv_tag_table[] = {
    { 0x4F,   "Application Identifier (AID) - card" },
    { 0x50,   "Application Label" },
    { 0x51,   "Template 51" },
    { 0x52,   "Reserved for ISO Use" },
    { 0x53,   "Template 53" },
    { 0x56,   "Track 1 Discretionary Data" },
    { 0x57,   "Track 2 Equivalent Data" },
    { 0x58,   "Track 3 Equivalent Data" },
    { 0x5A,   "Application PAN" },
    { 0x5F20, "Cardholder Name" },
    { 0x5F24, "Application Expiration Date" },
    { 0x5F25, "Application Effective Date" },
    { 0x5F28, "Issuer Country Code" },
    { 0x5F2A, "Transaction Currency Code" },
    { 0x5F2D, "Language Preference" },
    { 0x5F34, "Application PAN Sequence Number" },
    { 0x5F35, "Application PAN Sequence Number" },
    { 0x5F50, "Issuer Country Code" },
    { 0x5F52, "Application Currency Code" },
    { 0x5F53, "Application Currency Exponent" },
    { 0x5F54, "Cash Back Available" },
    { 0x5F55, "Cash Back Limit" },
    { 0x5F56, "Cash Back Amount" },
    { 0x5F57, "Cash Back Currency Code" },
    { 0x5F58, "Cash Back Currency Exponent" },
    { 0x5F5A, "Issuer Country Code" },
    { 0x60,   "Application Template" },
    { 0x61,   "Application Template" },
    { 0x62,   "File Template" },
    { 0x63,   "Cardholder Verification Method Template" },
    { 0x64,   "Application Template" },
    { 0x67,   "Response Message Template Format 2" },
    { 0x68,   "Response Message Template Format 1" },
    { 0x69,   "Response Message Template Format 2" },
    { 0x6A,   "Response Message Template Format 1" },
    { 0x6E,   "Form Factor Indicator" },
    { 0x6F,   "FCI - File Control Information Template" },
    { 0x70,   "Record Template" },
    { 0x71,   "Response Message Template Format 2" },
    { 0x72,   "Response Message Template Format 2" },
    { 0x73,   "Response Message Template Format 2" },
    { 0x77,   "Response Message Template Format 2" },
    { 0x80,   "Response Code" },
    { 0x81,   "Authorisation Response Code" },
    { 0x82,   "Application Interchange Profile" },
    { 0x83,   "Command Template" },
    { 0x84,   "Dedicated File (DF) Name" },
    { 0x86,   "Issuer Public Key Certificate" },
    { 0x87,   "Application Priority Indicator" },
    { 0x88,   "Directory Entry" },
    { 0x89,   "Authentication Request" },
    { 0x8A,   "Authorisation Response Code" },
    { 0x8C,   "CDOL1 - Card Risk Management Data Object List" },
    { 0x8D,   "CDOL2 - Card Risk Management Data Object List" },
    { 0x8E,   "Cardholder Verification Method List" },
    { 0x8F,   "Certification Authority Public Key Index" },
    { 0x90,   "Issuer Public Key Certificate" },
    { 0x91,   "Issuer Public Key Authentication" },
    { 0x92,   "Issuer Public Key Certificate" },
    { 0x93,   "SHA-1 (RSA) Digest" },
    { 0x94,   "Application Public Key Certificate" },
    { 0x95,   "Application Public Key" },
    { 0x96,   "SDA Signed Dynamic Application Data" },
    { 0x97,   "Certification Authority Public Key" },
    { 0x98,   "Certificate Holder Public Key" },
    { 0x99,   "Cardholder Verification Method List" },
    { 0x9A,   "Transaction Date" },
    { 0x9B,   "Transaction Status Information" },
    { 0x9C,   "Cardholder Verification Method Type" },
    { 0x9D,   "Cardholder Verification Method Results" },
    { 0x9E,   "Cardholder Verification Method List" },
    { 0x9F01, "Acquirer Identifier" },
    { 0x9F02, "Amount, Authorised (Numeric)" },
    { 0x9F03, "Amount, Other (Numeric)" },
    { 0x9F04, "Amount, Other (Binary)" },
    { 0x9F05, "Amount, Authorised (Binary)" },
    { 0x9F06, "Application PAN (Binary)" },
    { 0x9F07, "Application Usage Control" },
    { 0x9F08, "Application Version Number" },
    { 0x9F09, "Application Interchange Profile" },
    { 0x9F0A, "Cardholder Verification Method List" },
    { 0x9F0B, "Card Issuer Cooperation" },
    { 0x9F0C, "Card Issuer Cooperation" },
    { 0x9F0D, "Issuer Action Code - Default" },
    { 0x9F0E, "Issuer Action Code - Denial" },
    { 0x9F0F, "Issuer Action Code - Online" },
    { 0x9F10, "Issuer Application Data" },
    { 0x9F11, "Issuer Code Table" },
    { 0x9F12, "Application Preferred Name" },
    { 0x9F13, "Last Online Authorisation Transaction Register" },
    { 0x9F14, "Lower Consecutive Offline Limit" },
    { 0x9F15, "Merchant Category Code" },
    { 0x9F16, "Merchant Identifier" },
    { 0x9F17, "Personal Identification Number (PIN) Try Counter" },
    { 0x9F18, "Issuer Script Command" },
    { 0x9F19, "Issuer Script Command" },
    { 0x9F1A, "Terminal Country Code" },
    { 0x9F1B, "Terminal Floor Limit" },
    { 0x9F1C, "Terminal Identification" },
    { 0x9F1D, "Terminal Action Code - Default" },
    { 0x9F1E, "Terminal Action Code - Denial" },
    { 0x9F1F, "Track 1 Discretionary Data" },
    { 0x9F20, "Track 2 Discretionary Data" },
    { 0x9F21, "Transaction Time" },
    { 0x9F22, "Maximum Number of PIN Try Counter" },
    { 0x9F23, "Card Reference Number" },
    { 0x9F24, "Network Specific Reference Number" },
    { 0x9F25, "Terminal Capability - Requesting CVM" },
    { 0x9F26, "Application Cryptogram" },
    { 0x9F27, "Cryptogram Information Data" },
    { 0x9F28, "Issuer Master File" },
    { 0x9F29, "Issuer Master File" },
    { 0x9F2A, "Issuer Master File" },
    { 0x9F2B, "Issuer Master File" },
    { 0x9F2C, "Issuer Master File" },
    { 0x9F2D, "Issuer Master File" },
    { 0x9F2E, "Issuer Master File" },
    { 0x9F2F, "Issuer Master File" },
    { 0x9F30, "Issuer Master File" },
    { 0x9F31, "Issuer Master File" },
    { 0x9F32, "Issuer Master File" },
    { 0x9F33, "Terminal Capabilities" },
    { 0x9F34, "Cardholder Verification Method Results" },
    { 0x9F35, "Terminal Type" },
    { 0x9F36, "Application Transaction Counter" },
    { 0x9F37, "Unpredictable Number" },
    { 0x9F38, "Processing Options Data Object List" },
    { 0x9F39, "Point-of-Service Device Code" },
    { 0x9F3A, "Additional Terminal Capabilities" },
    { 0x9F3B, "Additional Terminal Capabilities" },
    { 0x9F3C, "Additional Terminal Capabilities" },
    { 0x9F3D, "Additional Terminal Capabilities" },
    { 0x9F3E, "Additional Terminal Capabilities" },
    { 0x9F40, "Service Code" },
    { 0x9F41, "Transaction Sequence Counter" },
    { 0x9F42, "Application Currency Code" },
    { 0x9F43, "Application Currency Exponent" },
    { 0x9F44, "Application Currency Exponent" },
    { 0x9F45, "Additional Terminal Capabilities" },
    { 0x9F46, "Additional Terminal Capabilities" },
    { 0x9F47, "Additional Terminal Capabilities" },
    { 0x9F48, "Additional Terminal Capabilities" },
    { 0x9F49, "Additional Terminal Capabilities" },
    { 0x9F4A, "Transaction Reference Number" },
    { 0x9F4B, "Last Online Authorisation Transaction Counter Register" },
    { 0x9F4C, "Transaction Type" },
    { 0x9F4D, "Last Offline Authorisation Transaction Counter Register" },
    { 0x9F4E, "Individual Issuer Identifier" },
    { 0x9F50, "Issuer Country Code" },
    { 0x9F51, "Issuer Currency Code" },
    { 0x9F52, "Application Identifier (AID) - terminal" },
    { 0x9F53, "Transaction Currency Code" },
    { 0x9F54, "Amount, Authorised (Numeric)" },
    { 0x9F55, "Tip Amount" },
    { 0x9F56, "Transaction Currency" },
    { 0x9F57, "Amount, Authorised (Numeric)" },
    { 0x9F58, "Amount, Other (Numeric)" },
    { 0x9F59, "Additional Terminal Capabilities" },
    { 0x9F5A, "Terminal Country Code" },
    { 0x9F5B, "Issuer Country Code" },
    { 0x9F5C, "Amount, Other (Numeric)" },
    { 0x9F5D, "Terminal State" },
    { 0x9F5E, "Additional Terminal Capabilities" },
    { 0x9F60, "Additional Terminal Capabilities" },
    { 0x9F61, "Additional Terminal Capabilities" },
    { 0x9F62, "Additional Terminal Capabilities" },
    { 0x9F63, "Card Product Service Life Cycle" },
    { 0x9F64, "Application Version Number" },
    { 0x9F65, "Application Version Number" },
    { 0x9F66, "Terminal Supported CVM" },
    { 0x9F67, "CVM Conditions" },
    { 0x9F68, "Additional Terminal Capabilities" },
    { 0x9F69, "POS Entry Mode" },
    { 0x9F6A, "POS Entry Mode" },
    { 0x9F6B, "Device Capabilities" },
    { 0x9F6C, "Card Issuer Cooperation" },
    { 0x9F6D, "Card Issuer Cooperation" },
    { 0x9F6E, "Form Factor Indicator" },
    { 0x9F6F, "Card Product Service Life Cycle" },
    { 0x9F70, "Card Product Service Life Cycle" },
    { 0x9F71, "Card Product Service Life Cycle" },
    { 0x9F72, "Card Product Service Life Cycle" },
    { 0x9F73, "Card Product Service Life Cycle" },
    { 0x9F74, "Card Product Service Life Cycle" },
    { 0x9F75, "Card Product Service Life Cycle" },
    { 0x9F76, "Card Product Service Life Cycle" },
    { 0x9F77, "Card Product Service Life Cycle" },
    { 0x9F78, "Card Product Service Life Cycle" },
    { 0x9F79, "Card Product Service Life Cycle" },
    { 0x9F7C, "Customer Exclusive Data" },
    { 0x9F7E, "Cardholder Verification Method List" },
};

static const size_t emv_tag_table_count = sizeof(emv_tag_table) / sizeof(emv_tag_table[0]);

const char *emv_tag_name(uint16_t tag)
{
    for (size_t index = 0; index < emv_tag_table_count; index++) {
        if (emv_tag_table[index].tag == tag) {
            return emv_tag_table[index].name;
        }
    }

    return "PRIVATE";
}

bool emv_tag_is_private(uint16_t tag)
{
    return emv_tag_name(tag) == NULL || strcmp(emv_tag_name(tag), "PRIVATE") == 0;
}

/* The prefixes of the AIDs of the known payment schemes, longest prefix first. */
static const uint8_t emv_aid_maestro[]     = { 0xA0, 0x00, 0x00, 0x04, 0x30, 0x60 };
static const uint8_t emv_aid_visa[]        = { 0xA0, 0x00, 0x00, 0x03 };
static const uint8_t emv_aid_mastercard[] = { 0xA0, 0x00, 0x00, 0x04 };
static const uint8_t emv_aid_amex_new[]    = { 0xA0, 0x00, 0x00, 0x25 };
static const uint8_t emv_aid_amex_old[]    = { 0xA0, 0x00, 0x00, 0x02, 0x10 };
static const uint8_t emv_aid_cb[]          = { 0xA0, 0x00, 0x00, 0x00, 0x42 };
static const uint8_t emv_aid_jcb[]         = { 0xA0, 0x00, 0x00, 0x00, 0x65, 0x10 };
static const uint8_t emv_aid_diners[]      = { 0xA0, 0x00, 0x00, 0x15 };
static const uint8_t emv_aid_switch[]      = { 0xA0, 0x00, 0x00, 0x05, 0x00 };
static const uint8_t emv_aid_google_pay[]  = { 0xA0, 0x00, 0x00, 0x04, 0x76, 0x6C };
static const uint8_t emv_aid_rupay[]       = { 0xA0, 0x00, 0x00, 0x05, 0x24, 0x10 };

const emv_aid_entry_t emv_known_aids[] = {
    { emv_aid_maestro, sizeof(emv_aid_maestro), "Maestro" },
    { emv_aid_visa, sizeof(emv_aid_visa), "Visa" },
    { emv_aid_mastercard, sizeof(emv_aid_mastercard), "Mastercard" },
    { emv_aid_amex_new, sizeof(emv_aid_amex_new), "American Express" },
    { emv_aid_amex_old, sizeof(emv_aid_amex_old), "American Express" },
    { emv_aid_cb, sizeof(emv_aid_cb), "Cartes Bancaires" },
    { emv_aid_jcb, sizeof(emv_aid_jcb), "JCB" },
    { emv_aid_diners, sizeof(emv_aid_diners), "Diners Club / Discover" },
    { emv_aid_switch, sizeof(emv_aid_switch), "Maestro UK / Solo" },
    { emv_aid_google_pay, sizeof(emv_aid_google_pay), "Google Pay" },
    { emv_aid_rupay, sizeof(emv_aid_rupay), "RuPay" },
};

const size_t emv_known_aids_count = sizeof(emv_known_aids) / sizeof(emv_known_aids[0]);

const char *emv_aid_brand(const uint8_t *aid, size_t aid_len)
{
    if (aid == NULL || aid_len == 0) {
        return NULL;
    }

    for (size_t index = 0; index < emv_known_aids_count; index++) {
        const emv_aid_entry_t *entry = &emv_known_aids[index];

        if (aid_len >= entry->aid_len && memcmp(aid, entry->aid, entry->aid_len) == 0) {
            return entry->brand;
        }
    }

    return NULL;
}

typedef struct {
    unsigned    code;
    const char *name;
} emv_country_entry_t;

static const emv_country_entry_t emv_country_table[] = {
    { 036, "AU" }, { 040, "AT" }, { 056, "BE" }, { 076, "BR" }, { 124, "CA" }, { 156, "CN" }, { 191, "HR" },
    { 203, "CZ" }, { 208, "DK" }, { 233, "EE" }, { 246, "FI" }, { 250, "FR" }, { 276, "DE" }, { 300, "GR" },
    { 348, "HU" }, { 352, "IS" }, { 356, "IN" }, { 360, "ID" }, { 372, "IE" }, { 380, "IT" }, { 392, "JP" },
    { 398, "KZ" }, { 410, "KR" }, { 428, "LV" }, { 440, "LT" }, { 442, "LU" }, { 484, "MX" }, { 492, "MC" },
    { 528, "NL" }, { 554, "NZ" }, { 566, "MY" }, { 578, "NO" }, { 616, "PL" }, { 620, "PT" }, { 642, "RO" },
    { 643, "RU" }, { 682, "SA" }, { 688, "RS" }, { 703, "SK" }, { 704, "VN" }, { 705, "SI" }, { 710, "ZA" },
    { 716, "ZW" }, { 724, "ES" }, { 752, "SE" }, { 756, "CH" }, { 764, "TH" }, { 784, "AE" }, { 792, "TR" },
    { 804, "UA" }, { 826, "GB" }, { 840, "US" }, { 858, "UY" }, { 862, "VE" }, { 704, "VN" }, { 344, "HK" },
    { 702, "SG" }, { 826, "UK" },
};

const char *emv_country_name(unsigned code)
{
    for (size_t index = 0; index < sizeof(emv_country_table) / sizeof(emv_country_table[0]); index++) {
        if (emv_country_table[index].code == code) {
            return emv_country_table[index].name;
        }
    }

    return NULL;
}
