// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file pbkdf2_check.c
 * @brief Holds the HMAC-SHA-512 and PBKDF2 of includes/codecs/pbkdf2 to published vectors from outside the tree.
 *
 * @note Every expected value comes from a file that pbkdf2_check.sh fetches and checks against MANIFEST.tsv. No
 *       expected value is in this source. The four sources:
 *         RFC 4231 section 4, the HMAC-SHA-512 rows of test cases 1 to 7.
 *         Wycheproof hmac_sha512_test.json, valid and invalid tags at several tag sizes.
 *         Wycheproof pbkdf2_hmacsha512_test.json.
 *         The BIP-39 vectors of trezor/python-mnemonic, english, passphrase TREZOR, 2048 iterations.
 * @note BIP-39 normalizes the mnemonic and the passphrase to NFKD. For ASCII text, NFKD is the identity. Thus the
 *       english vectors need no normalization, and the check reads only those.
 * @note Each source must yield at least one case, or the check fails. A parser that reads nothing would
 *       otherwise pass.
 *
 * Usage: pbkdf2_check RFC4231 HMAC_JSON PBKDF2_JSON BIP39_JSON
 */
#include "../../../../../includes/codecs/pbkdf2/pbkdf2.h"
#include "../../../../../includes/platform/platform.h"
#include "embed_types.h"

#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

/** @brief Bytes of the largest value that one line of a source carries, after hex decode. */
#define LONGEST_VALUE_BYTES 8192u

/** @brief Bytes of a BIP-39 seed. */
#define BIP39_SEED_BYTES 64u

/** @brief Iterations of PBKDF2 in BIP-39. */
#define BIP39_ITERATIONS 2048u

/** @brief Count of the RFC 4231 test cases. */
#define RFC4231_CASES 7u

/** @brief Counts of checks and failures across all sources. */
typedef struct
{
    unsigned long run;
    unsigned long failed;
} Tally;

/**
 * @brief Reads a whole file into a buffer, with a zero at the end.
 *
 * @param[in] path The file [BORROWS].
 * @return         The text, or EMBED_NULL where the read fails [OWNS].
 */
static char *file_read(const char *path)
{
    PlatformFile *const file = platform_file_open(path, "rb");
    if (file == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    if (platform_file_seek(file, 0, PLATFORM_FILE_FROM_END) != 0)
    {
        platform_file_close(file);
        return EMBED_NULL;
    }
    const long size = platform_file_tell(file);
    if ((size < 0) || (platform_file_seek(file, 0, PLATFORM_FILE_FROM_START) != 0))
    {
        platform_file_close(file);
        return EMBED_NULL;
    }
    // A long that ftell returns non-negative fits an embed_word on every target of this tree. The text lasts past this
    // call until the caller gives it back. No call below the caller holds that life: the persistent tier
    char *const text =
        (char *)platform_cell_taken((embed_word)size + 1u, platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if (text == EMBED_NULL)
    {
        platform_file_close(file);
        return EMBED_NULL;
    }
    const embed_word got = platform_file_read_items(text, 1u, (embed_word)size, file);
    platform_file_close(file);
    text[got] = '\0';
    return text;
}

/**
 * @brief Gives the value of one hex digit.
 *
 * @param[in] digit The character.
 * @return          The value 0 to 15, or -1 where the character is not a hex digit.
 */
static int hex_digit(char digit)
{
    // Explicit casts read the byte as its code point, and the folded letter as a count from 'a'
    const embed_u8 code = (embed_u8)digit;
    if (!EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_HEX, .byte = code))
    {
        return -1;
    }
    return EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_NUM, .byte = code)
               ? (int)(code - '0')
               : (int)(EMBED_CALL(ascii.lower, AsciiCfg, .byte = code) - 'a') + 10;
}

/**
 * @brief Appends the bytes of a run of hex digits to a buffer.
 *
 * @param[in]     hex    The digits [BORROWS].
 * @param[in]     digits How many digits, an even count.
 * @param[in,out] out    The buffer [BORROWS].
 * @param[in,out] length Bytes in the buffer [BORROWS].
 * @return               1 on success, 0 where a digit is bad, the count is odd, or the buffer is full.
 */
static int hex_append(const char *hex, embed_word digits, unsigned char *out, embed_word *length)
{
    if ((digits % 2u) != 0u)
    {
        return 0;
    }
    for (embed_word at = 0u; at < digits; at += 2u)
    {
        const int high = hex_digit(hex[at]);
        const int low = hex_digit(hex[at + 1u]);
        if ((high < 0) || (low < 0) || (*length >= LONGEST_VALUE_BYTES))
        {
            return 0;
        }
        // Two hex digits make one value from 0 to 255, which a byte represents.
        out[*length] = (unsigned char)((high << 4) | low);
        *length += 1u;
    }
    return 1;
}

/**
 * @brief Records one check and prints a failure.
 *
 * @param[in,out] tally   The counts [BORROWS].
 * @param[in]     source  The name of the source [BORROWS].
 * @param[in]     label   The name of the case [BORROWS].
 * @param[in]     passed  Nonzero where the case passed.
 */
static void record(Tally *tally, const char *source, const char *label, int passed)
{
    tally->run += 1u;
    if (!passed)
    {
        tally->failed += 1u;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  [FAIL] ");
            mmgr_line_put(output_line, source);
            mmgr_line_put(output_line, " ");
            mmgr_line_put(output_line, label);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
}

/**
 * @brief Finds the quoted string value of a named field on one JSON line.
 *
 * @param[in]  line   The line [BORROWS].
 * @param[in]  name   The field name, without quotes [BORROWS].
 * @param[out] start  Receives the first character of the value [BORROWS].
 * @param[out] length Receives the length of the value [BORROWS].
 * @return            1 where the line carries the field with a string value, else 0.
 * @note The JSON of the vector files puts one field on each line. The values here are hex or plain ASCII, and
 *       carry no escaped quote.
 */
static int json_string_field(const char *line, const char *name, const char **start, embed_word *length)
{
    char key[64];
    {
        VerbaLinea buffer_line = mmgr_line_over(key, EMBED_SIZEOF(key));
        mmgr_line_put(&buffer_line, "\"");
        mmgr_line_put(&buffer_line, name);
        mmgr_line_put(&buffer_line, "\"");
        (void)mmgr_line_finish(&buffer_line);
    }
    const char *at = EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                .other = key, .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
    if (at == EMBED_NULL)
    {
        return 0;
    }
    at = EMBED_CALL(cellul.chr, CatenaFinitaCfg,
                    .src = at + EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = key, .cap = PLATFORM_TEXT_TO_TERMINATOR),
                    .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = ':');
    if (at == EMBED_NULL)
    {
        return 0;
    }
    at = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '"');
    if (at == EMBED_NULL)
    {
        return 0;
    }
    const char *const end =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = at + 1, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '"');
    if (end == EMBED_NULL)
    {
        return 0;
    }
    *start = at + 1;
    // The pointer difference is non-negative, because end follows at.
    *length = (embed_word)(end - (at + 1));
    return 1;
}

/**
 * @brief Finds the number value of a named field on one JSON line.
 *
 * @param[in]  line  The line [BORROWS].
 * @param[in]  name  The field name, without quotes [BORROWS].
 * @param[out] value Receives the value [BORROWS].
 * @return           1 where the line carries the field, else 0.
 */
static int json_number_field(const char *line, const char *name, unsigned long *value)
{
    char key[64];
    {
        VerbaLinea buffer_line = mmgr_line_over(key, EMBED_SIZEOF(key));
        mmgr_line_put(&buffer_line, "\"");
        mmgr_line_put(&buffer_line, name);
        mmgr_line_put(&buffer_line, "\"");
        (void)mmgr_line_finish(&buffer_line);
    }
    const char *at = EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                .other = key, .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
    if (at == EMBED_NULL)
    {
        return 0;
    }
    at = EMBED_CALL(cellul.chr, CatenaFinitaCfg,
                    .src = at + EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = key, .cap = PLATFORM_TEXT_TO_TERMINATOR),
                    .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = ':');
    if (at == EMBED_NULL)
    {
        return 0;
    }
    *value =
        (unsigned long)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = at + 1, .end = EMBED_NULL, .base = 10);
    return 1;
}

/**
 * @brief Gives the next line of a text, and moves the cursor past it.
 *
 * @param[in,out] cursor The position in the text, moved past the line [BORROWS].
 * @return               The line with its end replaced by a zero, or EMBED_NULL at the end of the text.
 */
static char *next_line(char **cursor)
{
    char *const line = *cursor;
    if (*line == '\0')
    {
        return EMBED_NULL;
    }
    // the line end reached through the line itself, which the call writes
    const char *const end_found =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '\n');
    char *const end = (end_found != EMBED_NULL) ? &line[end_found - line] : EMBED_NULL;
    if (end == EMBED_NULL)
    {
        *cursor = line + EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR);
        return line;
    }
    *end = '\0';
    if ((end > line) && (end[-1] == '\r'))
    {
        end[-1] = '\0';
    }
    *cursor = end + 1;
    return line;
}

/** @brief The field of an RFC 4231 test case that a line feeds. */
typedef enum
{
    RFC_FIELD_NONE,
    RFC_FIELD_KEY,
    RFC_FIELD_DATA,
    RFC_FIELD_TAG
} RfcField;

/** @brief The fields of one RFC 4231 test case under assembly. */
typedef struct
{
    unsigned char key[LONGEST_VALUE_BYTES];
    embed_word key_bytes;
    unsigned char data[LONGEST_VALUE_BYTES];
    embed_word data_bytes;
    unsigned char tag[LONGEST_VALUE_BYTES];
    embed_word tag_bytes;
} RfcCase;

/**
 * @brief Checks one assembled RFC 4231 case.
 *
 * @param[in,out] tally  The counts [BORROWS].
 * @param[in]     test   The case [BORROWS].
 * @param[in]     number The number of the case.
 * @note Test case 5 prints its tag truncated to 128 bits. The check compares the leading bytes that the RFC prints.
 */
static void rfc4231_case_check(Tally *tally, const RfcCase *test, unsigned number)
{
    unsigned char tag[HMAC_SHA512_BYTES];
    hmac_sha512(test->key, test->key_bytes, test->data, test->data_bytes, tag);
    char label[32];
    {
        VerbaLinea buffer_line = mmgr_line_over(label, EMBED_SIZEOF(label));
        mmgr_line_put(&buffer_line, "test case ");
        mmgr_line_decimal(&buffer_line, number, 1u);
        (void)mmgr_line_finish(&buffer_line);
    }
    const int passed =
        (test->tag_bytes > 0u) && (test->tag_bytes <= HMAC_SHA512_BYTES) &&
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = tag, .other = test->tag, .bytes = test->tag_bytes) == 0);
    record(tally, "RFC 4231", label, passed);
}

/**
 * @brief Reads the HMAC-SHA-512 rows of RFC 4231 section 4 and checks each case.
 *
 * @param[in,out] tally The counts [BORROWS].
 * @param[in]     text  The text of the RFC [BORROWS].
 * @return              How many cases the check found.
 * @note A field line starts with Key, Data or HMAC-SHA-512 after three spaces. Test case 3 prints Key without its
 *       equals sign, and the reader accepts that. A continuation line starts with eighteen spaces. A word in
 *       parentheses after the hex is a comment of the RFC, and the reader skips it.
 */
static unsigned rfc4231_check(Tally *tally, char *text)
{
    static RfcCase test;
    unsigned found = 0u;
    unsigned number = 0u;
    RfcField field = RFC_FIELD_NONE;
    char *cursor = text;
    char *line;
    while ((line = next_line(&cursor)) != EMBED_NULL)
    {
        unsigned case_number = 0u;
        PlatformFields scanned;
        if ((platform_fields_text(&scanned, line) && platform_field_text(&scanned, "4.") &&
             platform_field_u32(&scanned, EMBED_NULL) && platform_field_text(&scanned, ".  Test Case ") &&
             platform_field_u32(&scanned, &case_number)))
        {
            if (number != 0u)
            {
                rfc4231_case_check(tally, &test, number);
                found += 1u;
            }
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &test, .bytes = EMBED_SIZEOF(test), .val = 0);
            number = case_number;
            field = RFC_FIELD_NONE;
            continue;
        }
        if (number == 0u)
        {
            continue;
        }
        if (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "5.  Security Considerations", .ci = EMBED_FALSE))
        {
            break;
        }

        const char *hex = EMBED_NULL;
        if (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "   Key", .ci = EMBED_FALSE))
        {
            field = RFC_FIELD_KEY;
            hex = line + 6;
        }
        else if (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "   Data", .ci = EMBED_FALSE))
        {
            field = RFC_FIELD_DATA;
            hex = line + 7;
        }
        else if (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "   HMAC-SHA-512", .ci = EMBED_FALSE))
        {
            field = RFC_FIELD_TAG;
            hex = line + 15;
        }
        else if (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "   HMAC-SHA-", .ci = EMBED_FALSE))
        {
            field = RFC_FIELD_NONE;
        }
        else if ((EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = "                  ", .ci = EMBED_FALSE)) &&
                 (hex_digit(line[18]) >= 0))
        {
            hex = line + 18;
        }
        else if (line[0] != '\0')
        {
            field = RFC_FIELD_NONE;
        }
        if ((hex == EMBED_NULL) || (field == RFC_FIELD_NONE))
        {
            continue;
        }

        hex += EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = hex, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " =");
        embed_word digits = 0u;
        while (hex_digit(hex[digits]) >= 0)
        {
            digits += 1u;
        }
        unsigned char *const target = (field == RFC_FIELD_KEY)    ? test.key
                                      : (field == RFC_FIELD_DATA) ? test.data
                                                                  : test.tag;
        embed_word *const length = (field == RFC_FIELD_KEY)    ? &test.key_bytes
                                   : (field == RFC_FIELD_DATA) ? &test.data_bytes
                                                               : &test.tag_bytes;
        if (!hex_append(hex, digits, target, length))
        {
            record(tally, "RFC 4231", "a field that does not decode", 0);
        }
    }
    if (number != 0u)
    {
        rfc4231_case_check(tally, &test, number);
        found += 1u;
    }
    return found;
}

/**
 * @brief Reads the Wycheproof HMAC-SHA-512 vectors and checks each case.
 *
 * @param[in,out] tally The counts [BORROWS].
 * @param[in]     text  The JSON text [BORROWS].
 * @return              How many cases the check found.
 * @note A valid case must match its tag, after truncation of the computed tag to the tagSize of its group. An
 *       invalid case must not match.
 */
static unsigned wycheproof_hmac_check(Tally *tally, char *text)
{
    static unsigned char key[LONGEST_VALUE_BYTES];
    static unsigned char message[LONGEST_VALUE_BYTES];
    static unsigned char expected[LONGEST_VALUE_BYTES];
    embed_word key_bytes = 0u;
    embed_word message_bytes = 0u;
    embed_word expected_bytes = 0u;
    unsigned long tag_bits = 0u;
    unsigned long case_id = 0u;
    unsigned found = 0u;
    int decoded = 1;

    char *cursor = text;
    char *line;
    while ((line = next_line(&cursor)) != EMBED_NULL)
    {
        const char *value = EMBED_NULL;
        embed_word length = 0u;
        unsigned long number = 0u;
        if (json_number_field(line, "tagSize", &number))
        {
            tag_bits = number;
        }
        else if (json_number_field(line, "tcId", &number))
        {
            case_id = number;
            key_bytes = 0u;
            message_bytes = 0u;
            expected_bytes = 0u;
            decoded = 1;
        }
        else if (json_string_field(line, "key", &value, &length))
        {
            decoded = hex_append(value, length, key, &key_bytes) && decoded;
        }
        else if (json_string_field(line, "msg", &value, &length))
        {
            decoded = hex_append(value, length, message, &message_bytes) && decoded;
        }
        else if (json_string_field(line, "tag", &value, &length))
        {
            decoded = hex_append(value, length, expected, &expected_bytes) && decoded;
        }
        else if (json_string_field(line, "result", &value, &length))
        {
            unsigned char tag[HMAC_SHA512_BYTES];
            hmac_sha512(key, key_bytes, message, message_bytes, tag);
            const embed_word tag_bytes = tag_bits / 8u;
            const int same =
                (tag_bytes <= HMAC_SHA512_BYTES) && (expected_bytes == tag_bytes) &&
                (EMBED_CALL(memor.cmp, MemoriaCfg, .src = tag, .other = expected, .bytes = tag_bytes) == 0);
            const int valid =
                (length == 5u) && (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = value,
                                              .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "valid", .ci = EMBED_FALSE));
            char label[48];
            {
                VerbaLinea buffer_line = mmgr_line_over(label, EMBED_SIZEOF(label));
                mmgr_line_put(&buffer_line, "tcId ");
                mmgr_line_decimal(&buffer_line, case_id, 1u);
                mmgr_line_put(&buffer_line, " (");
                mmgr_line_put(&buffer_line, valid ? "valid" : "invalid");
                mmgr_line_put(&buffer_line, ")");
                (void)mmgr_line_finish(&buffer_line);
            }
            record(tally, "Wycheproof HMAC-SHA512", label, decoded && (valid ? same : !same));
            found += 1u;
        }
    }
    return found;
}

/**
 * @brief Reads the Wycheproof PBKDF2-HMAC-SHA512 vectors and checks each case.
 *
 * @param[in,out] tally The counts [BORROWS].
 * @param[in]     text  The JSON text [BORROWS].
 * @return              How many cases the check found.
 */
static unsigned wycheproof_pbkdf2_check(Tally *tally, char *text)
{
    static unsigned char password[LONGEST_VALUE_BYTES];
    static unsigned char salt[LONGEST_VALUE_BYTES];
    static unsigned char expected[LONGEST_VALUE_BYTES];
    static unsigned char derived[LONGEST_VALUE_BYTES];
    embed_word password_bytes = 0u;
    embed_word salt_bytes = 0u;
    embed_word expected_bytes = 0u;
    unsigned long iterations = 0u;
    unsigned long derived_bytes = 0u;
    unsigned long case_id = 0u;
    unsigned found = 0u;
    int decoded = 1;

    char *cursor = text;
    char *line;
    while ((line = next_line(&cursor)) != EMBED_NULL)
    {
        const char *value = EMBED_NULL;
        embed_word length = 0u;
        unsigned long number = 0u;
        if (json_number_field(line, "tcId", &number))
        {
            case_id = number;
            password_bytes = 0u;
            salt_bytes = 0u;
            expected_bytes = 0u;
            decoded = 1;
        }
        else if (json_number_field(line, "iterationCount", &number))
        {
            iterations = number;
        }
        else if (json_number_field(line, "dkLen", &number))
        {
            derived_bytes = number;
        }
        else if (json_string_field(line, "password", &value, &length))
        {
            decoded = hex_append(value, length, password, &password_bytes) && decoded;
        }
        else if (json_string_field(line, "salt", &value, &length))
        {
            decoded = hex_append(value, length, salt, &salt_bytes) && decoded;
        }
        else if (json_string_field(line, "dk", &value, &length))
        {
            decoded = hex_append(value, length, expected, &expected_bytes) && decoded;
        }
        else if (json_string_field(line, "result", &value, &length))
        {
            const int valid =
                (length == 5u) && (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = value,
                                              .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "valid", .ci = EMBED_FALSE));
            const int fits = derived_bytes <= LONGEST_VALUE_BYTES;
            const int made = fits && pbkdf2_hmac_sha512(password, password_bytes, salt, salt_bytes, iterations, derived,
                                                        derived_bytes);
            const int same =
                made && (expected_bytes == derived_bytes) &&
                (EMBED_CALL(memor.cmp, MemoriaCfg, .src = derived, .other = expected, .bytes = expected_bytes) == 0);
            char label[48];
            {
                VerbaLinea buffer_line = mmgr_line_over(label, EMBED_SIZEOF(label));
                mmgr_line_put(&buffer_line, "tcId ");
                mmgr_line_decimal(&buffer_line, case_id, 1u);
                mmgr_line_put(&buffer_line, " (");
                mmgr_line_put(&buffer_line, valid ? "valid" : "invalid");
                mmgr_line_put(&buffer_line, ")");
                (void)mmgr_line_finish(&buffer_line);
            }
            record(tally, "Wycheproof PBKDF2-HMAC-SHA512", label, decoded && (valid ? same : !same));
            found += 1u;
        }
    }
    return found;
}

/**
 * @brief Reads the english BIP-39 vectors of trezor/python-mnemonic and checks each seed.
 *
 * @param[in,out] tally The counts [BORROWS].
 * @param[in]     text  The JSON text [BORROWS].
 * @return              How many cases the check found.
 * @note Each vector is four strings: entropy, mnemonic, seed and extended key. The seed is PBKDF2-HMAC-SHA512 of the
 *       mnemonic, with the salt "mnemonic" followed by the passphrase TREZOR, at 2048 iterations, as BIP-39 states.
 */
static unsigned trezor_bip39_check(Tally *tally, char *text)
{
    static const char salt[] = "mnemonicTREZOR";
    static unsigned char expected[LONGEST_VALUE_BYTES];
    char mnemonic[1024];
    int inside = 0;
    unsigned position = 0u;
    unsigned found = 0u;

    char *cursor = text;
    char *line;
    while ((line = next_line(&cursor)) != EMBED_NULL)
    {
        if (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "\"english\"", .other_cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .ci = EMBED_FALSE) != EMBED_NULL)
        {
            inside = 1;
            position = 0u;
            continue;
        }
        if (!inside)
        {
            continue;
        }
        // The next language key ends the english vectors.
        if ((EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = ':') !=
             EMBED_NULL) &&
            (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "\"english\"", .other_cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .ci = EMBED_FALSE) == EMBED_NULL))
        {
            break;
        }
        const char *const open =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '"');
        if (open == EMBED_NULL)
        {
            continue;
        }
        const char *const close =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = open + 1, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '"');
        if (close == EMBED_NULL)
        {
            continue;
        }
        // The pointer difference is non-negative, because close follows open.
        const embed_word length = (embed_word)(close - (open + 1));

        if (position == 1u)
        {
            const embed_word retained =
                (length < (EMBED_SIZEOF(mnemonic) - 1u)) ? length : (EMBED_SIZEOF(mnemonic) - 1u);
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = mnemonic, .src = open + 1, .bytes = retained);
            mnemonic[retained] = '\0';
        }
        else if (position == 2u)
        {
            embed_word expected_bytes = 0u;
            const int decoded = hex_append(open + 1, length, expected, &expected_bytes);
            unsigned char seed[BIP39_SEED_BYTES];
            const int made = pbkdf2_hmac_sha512(
                mnemonic, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = mnemonic, .cap = PLATFORM_TEXT_TO_TERMINATOR),
                salt, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = salt, .cap = PLATFORM_TEXT_TO_TERMINATOR),
                BIP39_ITERATIONS, seed, EMBED_SIZEOF(seed));
            const int same =
                decoded && made && (expected_bytes == EMBED_SIZEOF(seed)) &&
                (EMBED_CALL(memor.cmp, MemoriaCfg, .src = seed, .other = expected, .bytes = EMBED_SIZEOF(seed)) == 0);
            char label[48];
            {
                VerbaLinea buffer_line = mmgr_line_over(label, EMBED_SIZEOF(label));
                mmgr_line_put(&buffer_line, "english vector ");
                mmgr_line_decimal(&buffer_line, found + 1u, 1u);
                (void)mmgr_line_finish(&buffer_line);
            }
            record(tally, "Trezor BIP-39", label, same);
            found += 1u;
        }
        position = (position + 1u) % 4u;
    }
    return found;
}

int program_main(int argument_count, char **arguments)
{
    if (argument_count != 5)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "usage: pbkdf2_check RFC4231 HMAC_JSON PBKDF2_JSON BIP39_JSON");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 2;
    }

    char *texts[4];
    for (int which = 0; which < 4; which += 1)
    {
        texts[which] = file_read(arguments[which + 1]);
        if (texts[which] == EMBED_NULL)
        {
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "  cannot read ");
                mmgr_line_put(output_line, arguments[which + 1]);
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
            return 1;
        }
    }

    Tally tally = {0u, 0u};
    const unsigned rfc = rfc4231_check(&tally, texts[0]);
    const unsigned hmac = wycheproof_hmac_check(&tally, texts[1]);
    const unsigned pbkdf2 = wycheproof_pbkdf2_check(&tally, texts[2]);
    const unsigned bip39 = trezor_bip39_check(&tally, texts[3]);

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  RFC 4231 HMAC-SHA-512:            ");
        mmgr_line_decimal(output_line, rfc, 1u);
        mmgr_line_put(output_line, " cases");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  Wycheproof HMAC-SHA512:           ");
        mmgr_line_decimal(output_line, hmac, 1u);
        mmgr_line_put(output_line, " cases");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  Wycheproof PBKDF2-HMAC-SHA512:    ");
        mmgr_line_decimal(output_line, pbkdf2, 1u);
        mmgr_line_put(output_line, " cases");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  Trezor BIP-39, english:           ");
        mmgr_line_decimal(output_line, bip39, 1u);
        mmgr_line_put(output_line, " cases");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    // A source that yields no case means that its reader failed, and not that the code passed.
    const int complete = (rfc == RFC4231_CASES) && (hmac > 0u) && (pbkdf2 > 0u) && (bip39 > 0u);
    if (!complete)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  FAIL: a source yielded too few cases. RFC 4231 must yield ");
        mmgr_line_decimal(output_line, RFC4231_CASES, 1u);
        mmgr_line_put(output_line, ".");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  pbkdf2 check: ");
        mmgr_line_decimal(output_line, tally.run, 1u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, tally.failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    for (int which = 0; which < 4; which += 1)
    {
        platform_cell_released(texts[which], platform_place_g_program_owner);
    }
    return (complete && (tally.failed == 0u)) ? 0 : 1;
}
