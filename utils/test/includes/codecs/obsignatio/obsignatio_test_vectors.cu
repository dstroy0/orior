// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// obsignatio_test_vectors.cu: files, hex and the test vectors
#include "../../../../../includes/platform/platform.h"
#include "../../../../../includes/platform/platform_device.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"
#include "obsignatio_test_internal.h"

void test_count(TestResults *results, int passed)
{
    if ((passed == 0) && (results->failures == 0ULL))
    {
        results->first_failure = results->cases;
    }
    results->failures += (passed == 0) ? 1ULL : 0ULL;
    results->cases += 1ULL;
}

static char *test_file_read(const char *path)
{
    PlatformFile *const file = platform_file_open(path, "rb");
    if (file == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    const int sought = platform_file_seek(file, 0L, PLATFORM_FILE_FROM_END);
    const long size = (sought == 0) ? platform_file_tell(file) : -1L;
    // a size of zero or more from ftell converts to embed_word exactly. The text lasts past this call until
    // test_vectors_load gives it back. No call below the caller holds that life: the persistent tier
    char *const text = (size >= 0L) ? (char *)platform_cell_taken((embed_word)size + 1u, platform_place_g_program_owner,
                                                                  PLATFORM_TIER_PERSISTENT)
                                    : EMBED_NULL;
    const int rewound = (text != EMBED_NULL) ? platform_file_seek(file, 0L, PLATFORM_FILE_FROM_START) : -1;
    // a size of zero or more from ftell converts to embed_word exactly
    const embed_word read = (rewound == 0) ? platform_file_read_items(text, 1u, (embed_word)size, file) : 0u;
    platform_file_close(file);
    // a size of zero or more from ftell converts to embed_word exactly
    if ((text == EMBED_NULL) || (read != (embed_word)size))
    {
        platform_cell_released(text, platform_place_g_program_owner);
        return EMBED_NULL;
    }
    text[read] = '\0';
    return text;
}

static const char *test_string_after(const char *from, const char *key, unsigned long long *length)
{
    const char *const found = EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = from, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                         .other = key, .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
    if (found == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    const char *const start =
        found + EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = key, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const char *const end =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = start, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '"');
    if (end == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    // the closing quote lies after the start. The difference is positive
    *length = (unsigned long long)(end - start);
    return start;
}

static int test_hex_nibble(char digit, unsigned int *value)
{
    // Explicit cast reads the byte as its code point. The vectors write their hex in lower case
    if (EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_NUM, .byte = (embed_u8)digit))
    {
        // a decimal digit less '0' lies in 0 to 9
        *value = (unsigned int)(digit - '0');
        return 1;
    }
    if ((digit >= 'a') && (digit <= 'f'))
    {
        // a hex character less 'a' lies in 0 to 5
        *value = (unsigned int)(digit - 'a') + 10u;
        return 1;
    }
    return 0;
}

static unsigned char *test_hex_decode(const char *hex, unsigned long long digits)
{
    if ((digits % 2ULL) != 0ULL)
    {
        return EMBED_NULL;
    }
    // The bytes last past this call until test_vectors_release. No call below the caller holds that life: the
    // persistent tier
    unsigned char *const bytes = (unsigned char *)platform_cell_taken(
        (embed_word)(digits / 2ULL) + 1u, platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if (bytes == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    for (unsigned long long byte = 0ULL; byte < (digits / 2ULL); byte += 1ULL)
    {
        unsigned int high = 0u;
        unsigned int low = 0u;
        if ((test_hex_nibble(hex[2ULL * byte], &high) == 0) || (test_hex_nibble(hex[(2ULL * byte) + 1ULL], &low) == 0))
        {
            platform_cell_released(bytes, platform_place_g_program_owner);
            return EMBED_NULL;
        }
        // two nibbles make one byte below 256
        bytes[byte] = (unsigned char)((high << 4u) | low);
    }
    return bytes;
}

void test_vectors_release(TestVectors *vectors)
{
    for (unsigned int index = 0u; index < vectors->count; index += 1u)
    {
        platform_cell_released(vectors->cases[index].hash, platform_place_g_program_owner);
        platform_cell_released(vectors->cases[index].keyed, platform_place_g_program_owner);
        platform_cell_released(vectors->cases[index].derived, platform_place_g_program_owner);
    }
    platform_cell_released(vectors->cases, platform_place_g_program_owner);
    platform_cell_released(vectors->context, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = vectors, .bytes = EMBED_SIZEOF(*vectors), .val = 0);
}

int test_vectors_load(const char *path, TestVectors *vectors)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = vectors, .bytes = EMBED_SIZEOF(*vectors), .val = 0);
    char *const text = test_file_read(path);
    if (text == EMBED_NULL)
    {
        return 0;
    }
    unsigned long long key_length = 0ULL;
    unsigned long long context_length = 0ULL;
    const char *const key = test_string_after(text, "\"key\": \"", &key_length);
    const char *const context = test_string_after(text, "\"context_string\": \"", &context_length);
    unsigned int count = 0u;
    for (const char *at =
             EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "\"input_len\": ", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
         at != EMBED_NULL;
         at = EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = at + 1, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                         .other = "\"input_len\": ", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE))
    {
        count += 1u;
    }
    int ok = (key != EMBED_NULL) && (key_length == OBSIGNATIO_KEY_BYTES) && (context != EMBED_NULL) && (count != 0u);
    // The cases and the context last past this call until test_vectors_release. No call below the caller holds that
    // life: the persistent tier
    vectors->cases = ok ? (TestCase *)platform_cell_cleared(count, EMBED_SIZEOF(TestCase),
                                                            platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT)
                        : EMBED_NULL;
    vectors->context = ok ? (char *)platform_cell_taken((embed_word)context_length + 1u, platform_place_g_program_owner,
                                                        PLATFORM_TIER_PERSISTENT)
                          : EMBED_NULL;
    ok = ok && (vectors->cases != EMBED_NULL) && (vectors->context != EMBED_NULL);
    if (ok)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = vectors->key, .src = key, .bytes = OBSIGNATIO_KEY_BYTES);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = vectors->context, .src = context, .bytes = (embed_word)context_length);
        vectors->context[context_length] = '\0';
        vectors->count = count;
    }
    const char *at = text;
    for (unsigned int index = 0u; ok && (index < count); index += 1u)
    {
        at = EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "\"input_len\": ", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
        TestCase *const one = &vectors->cases[index];
        char *after = EMBED_NULL;
        one->length = (unsigned long long)EMBED_CALL(
            cellul.to_ulong_in, TransfiguroCfg,
            .src = at + EMBED_CALL(cellul.len, CatenaFinitaCfg,
                                   .src = "\"input_len\": ", .cap = PLATFORM_TEXT_TO_TERMINATOR),
            .end = (const char **)(&after), .base = 10);
        unsigned long long hash_digits = 0ULL;
        unsigned long long keyed_digits = 0ULL;
        unsigned long long derived_digits = 0ULL;
        const char *const hash = test_string_after(after, "\"hash\": \"", &hash_digits);
        const char *const keyed = test_string_after(after, "\"keyed_hash\": \"", &keyed_digits);
        const char *const derived = test_string_after(after, "\"derive_key\": \"", &derived_digits);
        ok = (hash != EMBED_NULL) && (keyed != EMBED_NULL) && (derived != EMBED_NULL) &&
             (hash_digits == keyed_digits) && (hash_digits == derived_digits) &&
             (hash_digits >= (2ULL * OBSIGNATIO_SIGNUM_BYTES));
        one->out_bytes = hash_digits / 2ULL;
        one->hash = ok ? test_hex_decode(hash, hash_digits) : EMBED_NULL;
        one->keyed = ok ? test_hex_decode(keyed, keyed_digits) : EMBED_NULL;
        one->derived = ok ? test_hex_decode(derived, derived_digits) : EMBED_NULL;
        ok = ok && (one->hash != EMBED_NULL) && (one->keyed != EMBED_NULL) && (one->derived != EMBED_NULL);
        vectors->longest = (one->length > vectors->longest) ? one->length : vectors->longest;
        at = after;
    }
    platform_cell_released(text, platform_place_g_program_owner);
    if (ok == 0)
    {
        test_vectors_release(vectors);
    }
    return ok;
}

long test_signum(const unsigned char *bytes, unsigned long long count, const unsigned char *key, unsigned int mode,
                 unsigned char *out, unsigned long long out_bytes)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const ObsignatioSignumRequest request = {bytes, count, key, mode, out, out_bytes, &error};
    return obsignatio_signum(&request);
}
#if (defined(__CUDACC__))
long test_many(const unsigned char *device_bytes, unsigned long long messages, unsigned long long length,
               unsigned long long stride, const unsigned char *key, unsigned int mode, unsigned char *device_signa)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const ObsignatioManyRequest request = {device_bytes, messages, length, stride, key, mode, device_signa, &error};
    return obsignatio_many(&request);
}
#endif

const unsigned char *test_mode_key(unsigned int mode, const TestVectors *vectors, const unsigned char *context_key)
{
    if (mode == OBSIGNATIO_MODE_KEYED)
    {
        return vectors->key;
    }
    return (mode == OBSIGNATIO_MODE_MATERIAL) ? context_key : EMBED_NULL;
}

static const unsigned char *test_mode_expected(unsigned int mode, const TestCase *one)
{
    if (mode == OBSIGNATIO_MODE_KEYED)
    {
        return one->keyed;
    }
    return (mode == OBSIGNATIO_MODE_MATERIAL) ? one->derived : one->hash;
}

void test_host_vectors(const TestVectors *vectors, const unsigned char *pattern, const unsigned char *context_key,
                       TestResults *results)
{
    for (unsigned int index = 0u; index < vectors->count; index += 1u)
    {
        const TestCase *const one = &vectors->cases[index];
        unsigned char *const out = (unsigned char *)platform_cell_taken(
            (embed_word)one->out_bytes, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        for (unsigned int mode = 0u; mode < 3u; mode += 1u)
        {
            const unsigned char *const key = test_mode_key(test_modes[mode], vectors, context_key);
            const unsigned char *const expected = test_mode_expected(test_modes[mode], one);
            const long extended = (out != EMBED_NULL)
                                      ? test_signum(pattern, one->length, key, test_modes[mode], out, one->out_bytes)
                                      : OBSIGNATIO_ERROR;
            test_count(results, (extended == 0L) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = out, .other = expected,
                                                                .bytes = (embed_word)one->out_bytes) == 0));
            unsigned char signum[OBSIGNATIO_SIGNUM_BYTES];
            const long plain =
                test_signum(pattern, one->length, key, test_modes[mode], signum, OBSIGNATIO_SIGNUM_BYTES);
            test_count(results, (plain == 0L) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = signum, .other = expected,
                                                             .bytes = OBSIGNATIO_SIGNUM_BYTES) == 0));
        }
        platform_cell_released(out, platform_place_g_program_owner);
    }
}
#if (defined(__CUDACC__))
void test_device_vectors(const TestVectors *vectors, const unsigned char *pattern, const unsigned char *context_key,
                         TestResults *results)
{
    for (unsigned int index = 0u; index < vectors->count; index += 1u)
    {
        const TestCase *const one = &vectors->cases[index];
        for (unsigned long long offset = 0ULL; offset < 2ULL; offset += 1ULL)
        {
            for (unsigned long long gap = 0ULL; gap < 2ULL; gap += 1ULL)
            {
                const unsigned long long stride = one->length + gap;
                const unsigned long long capacity = offset + (stride * TEST_LAYOUT_MESSAGES) + 1ULL;
                unsigned char *const host_messages = (unsigned char *)platform_cell_taken(
                    (embed_word)capacity, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
                unsigned char *device_messages = EMBED_NULL;
                unsigned char *device_signa = EMBED_NULL;
                unsigned char signa[TEST_LAYOUT_MESSAGES * OBSIGNATIO_SIGNUM_BYTES];
                int ready = (host_messages != EMBED_NULL) &&
                            (platform_device_room_taken((embed_word)capacity, platform_place_g_program_owner, 1,
                                                        (void **)&device_messages)) &&
                            (platform_device_room_taken(EMBED_SIZEOF(signa), platform_place_g_program_owner, 1,
                                                        (void **)&device_signa));
                if (ready)
                {
                    EMBED_CALL(memor.set, MemoriaCfg, .dst = host_messages, .bytes = (embed_word)capacity, .val = 0xFF);
                    for (unsigned long long message = 0ULL; message < TEST_LAYOUT_MESSAGES; message += 1ULL)
                    {
                        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &host_messages[offset + (message * stride)],
                                   .src = pattern, .bytes = (embed_word)one->length);
                    }
                    ready = platform_device_crossed_into(device_messages, host_messages, (embed_word)capacity);
                }
                for (unsigned int mode = 0u; mode < 3u; mode += 1u)
                {
                    const unsigned char *const key = test_mode_key(test_modes[mode], vectors, context_key);
                    const unsigned char *const expected = test_mode_expected(test_modes[mode], one);
                    EMBED_CALL(memor.set, MemoriaCfg, .dst = signa, .bytes = EMBED_SIZEOF(signa), .val = 0);
                    const int ran = ready &&
                                    (test_many(&device_messages[offset], TEST_LAYOUT_MESSAGES, one->length, stride, key,
                                               test_modes[mode], device_signa) == 0L) &&
                                    (platform_device_crossed_out(signa, device_signa, EMBED_SIZEOF(signa)));
                    for (unsigned long long message = 0ULL; message < TEST_LAYOUT_MESSAGES; message += 1ULL)
                    {
                        test_count(
                            results,
                            ran && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &signa[message * OBSIGNATIO_SIGNUM_BYTES],
                                               .other = expected, .bytes = OBSIGNATIO_SIGNUM_BYTES) == 0));
                    }
                }
                platform_device_given(device_signa, platform_place_g_program_owner);
                platform_device_given(device_messages, platform_place_g_program_owner);
                platform_cell_released(host_messages, platform_place_g_program_owner);
            }
        }
    }
}

void test_device_context(const TestVectors *vectors, const unsigned char *context_key, TestResults *results)
{
    const unsigned long long length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = vectors->context, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    unsigned char *device_context = EMBED_NULL;
    unsigned char *device_signum = EMBED_NULL;
    unsigned char signum[OBSIGNATIO_SIGNUM_BYTES];
    const int ran =
        (platform_device_room_taken((embed_word)length + 1u, platform_place_g_program_owner, 1,
                                    (void **)&device_context)) &&
        (platform_device_room_taken(OBSIGNATIO_SIGNUM_BYTES, platform_place_g_program_owner, 1,
                                    (void **)&device_signum)) &&
        (platform_device_crossed_into(device_context, vectors->context, (embed_word)length)) &&
        (test_many(device_context, 1ULL, length, length, EMBED_NULL, OBSIGNATIO_MODE_CONTEXT, device_signum) == 0L) &&
        (platform_device_crossed_out(signum, device_signum, OBSIGNATIO_SIGNUM_BYTES));
    test_count(results, ran && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = signum, .other = context_key,
                                           .bytes = OBSIGNATIO_SIGNUM_BYTES) == 0));
    platform_device_given(device_signum, platform_place_g_program_owner);
    platform_device_given(device_context, platform_place_g_program_owner);
}
#endif
