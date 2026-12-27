// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// deflate_zlib_check.c: deflate_zlib_encode writes the streams of zlib 1.3.1 byte for byte (deflate_zlib.c).
//
// The expected streams come from zlib 1.3.1 itself, which deflate_zlib_vectors.py runs outside this tree, and none
// is in this source. Each input goes through every level and strategy at three memLevels and three
// windows. It also goes through every memLevel and window at zlib's default level and strategy. Some inputs are empty
// or tiny, and one is a long run. Others are random bytes past two windows, text, and image rows under Predictor 2.
// The last are long runs of two bytes, and a repeat at the edge of a window.
//
// A stream to match gives its bytes where it matches, and also where bytes follow it. A changed byte, a cut stream
// and a stream past the room for it each give their result. Settings out of zlib's range give an error.
//
//     utils/test/includes/codecs/deflate/deflate_zlib_check.sh
#include "../../../../../includes/codecs/deflate/deflate.h"
#include "../../../../../includes/platform/platform.h"
#include "memoria_operor/memoria_operor.h"

#define CHECK_INPUTS_MAX 32u
// a record's head in streams.bin: the input's index, the four settings, and the stream's bytes
#define CHECK_RECORD_HEAD 16ULL
// the input of the stream checks past the vectors: the text
#define CHECK_TEXT_INPUT 8u

static unsigned int s_passed;
static unsigned int s_failed;

static void check_line(const char *what, unsigned long long number, int passed)
{
    s_passed += passed ? 1u : 0u;
    s_failed += passed ? 0u : 1u;
    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, passed ? "  pass  " : "  FAIL  ");
    mmgr_line_put(out, what);
    mmgr_line_put(out, " ");
    mmgr_line_decimal(out, number, 1u);
    mmgr_line_ch(out, '\n');
    platform_line_out_ended();
}

// The whole file at `path` in a cell of one byte more, so that an empty file has a cell too
static unsigned char *check_file(const char *path, unsigned long long *bytes)
{
    *bytes = 0ULL;
    if (!platform_file_size(path, bytes))
    {
        return EMBED_NULL;
    }
    // The bytes last past this call until program_main gives them back. No call below the caller holds that life: the
    // persistent tier
    unsigned char *const cell =
        (unsigned char *)platform_cell_taken(*bytes + 1ULL, platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    unsigned long long got = 0ULL;
    if ((cell == EMBED_NULL) || !platform_file_read_at(path, 0ULL, cell, *bytes, &got) || (got != *bytes))
    {
        platform_cell_released(cell, platform_place_g_program_owner);
        return EMBED_NULL;
    }
    return cell;
}

static unsigned long long check_word(const unsigned char *bytes, unsigned int count)
{
    unsigned long long value = 0ULL;
    for (unsigned int place = count; place > 0u; place -= 1u)
    {
        value = (value << 8u) | bytes[place - 1u];
    }
    return value;
}

static long long check_encode(const unsigned char *in, unsigned long long in_bytes, unsigned char *out,
                              unsigned long long capacity, const unsigned char *against,
                              unsigned long long against_bytes, DeflateZlibRecipe recipe)
{
    const DeflateZlibRequest request = {in, in_bytes, out, capacity, against, against_bytes, recipe};
    return deflate_zlib_encode(&request);
}

static int check_same(const unsigned char *left, const unsigned char *right, unsigned long long bytes)
{
    for (unsigned long long at = 0ULL; at < bytes; at += 1ULL)
    {
        if (left[at] != right[at])
        {
            return 0;
        }
    }
    return 1;
}

// Every stream of streams.bin written again, and each input's count of streams that match. The file holds far more
// than the pool, and so the check reads one record at a time into `expected`
static void check_vectors(const unsigned char *const *inputs, const unsigned long long *input_bytes,
                          unsigned int input_count, const char *streams_path, unsigned char *out,
                          unsigned char *expected, unsigned long long capacity)
{
    unsigned long long matched[CHECK_INPUTS_MAX];
    unsigned long long total[CHECK_INPUTS_MAX];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = matched, .bytes = EMBED_SIZEOF(matched), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = total, .bytes = EMBED_SIZEOF(total), .val = 0);
    unsigned long long streams_bytes = 0ULL;
    unsigned int whole = (unsigned int)platform_file_size(streams_path, &streams_bytes);
    unsigned long long at = 0ULL;
    while (whole && (at < streams_bytes))
    {
        unsigned char head[CHECK_RECORD_HEAD];
        unsigned long long got = 0ULL;
        whole = ((streams_bytes - at) >= CHECK_RECORD_HEAD) &&
                platform_file_read_at(streams_path, at, head, CHECK_RECORD_HEAD, &got) && (got == CHECK_RECORD_HEAD);
        const unsigned long long length = whole ? check_word(&head[8], 8u) : 0ULL;
        const unsigned int index = (unsigned int)check_word(head, 4u);
        whole = whole && (length <= (streams_bytes - at - CHECK_RECORD_HEAD)) && (index < input_count) &&
                (length <= capacity) &&
                platform_file_read_at(streams_path, at + CHECK_RECORD_HEAD, expected, length, &got) && (got == length);
        if (!whole)
        {
            break;
        }
        const DeflateZlibRecipe recipe = {head[4], head[5], head[6], head[7]};
        const long long written =
            check_encode(inputs[index], input_bytes[index], out, capacity, EMBED_NULL, 0ULL, recipe);
        const unsigned int same =
            (written >= 0LL) && ((unsigned long long)written == length) && check_same(out, expected, length);
        matched[index] += same ? 1ULL : 0ULL;
        total[index] += 1ULL;
        if (!same)
        {
            VerbaLinea *const line = platform_line_out();
            mmgr_line_put(line, "  differs: input ");
            mmgr_line_decimal(line, index, 1u);
            mmgr_line_put(line, " at level ");
            mmgr_line_decimal(line, recipe.level, 1u);
            mmgr_line_put(line, ", memLevel ");
            mmgr_line_decimal(line, recipe.memory_level, 1u);
            mmgr_line_put(line, ", window ");
            mmgr_line_decimal(line, recipe.window_bits, 1u);
            mmgr_line_put(line, ", strategy ");
            mmgr_line_decimal(line, recipe.strategy, 1u);
            mmgr_line_ch(line, '\n');
            platform_line_out_ended();
        }
        at += CHECK_RECORD_HEAD + length;
    }
    check_line("streams.bin reads to its end, every record whole: bytes", streams_bytes,
               whole && (at == streams_bytes));
    for (unsigned int index = 0u; index < input_count; index += 1u)
    {
        check_line("every stream of zlib 1.3.1 written again byte for byte, input", index,
                   (total[index] != 0ULL) && (matched[index] == total[index]));
    }
}

// The stream to match, against the text under zlib's defaults: whole, with bytes after it, changed, cut, and past
// the room given
static void check_against(const unsigned char *text, unsigned long long text_bytes, unsigned char *out,
                          unsigned long long capacity, unsigned char *copy)
{
    const DeflateZlibRecipe defaults = {6u, 8u, 15u, DEFLATE_ZLIB_DEFAULT};
    const long long length = check_encode(text, text_bytes, out, capacity, EMBED_NULL, 0ULL, defaults);
    if ((length < 8LL) || (((unsigned long long)length + 3ULL) > capacity))
    {
        check_line("the text writes a stream to match: bytes", (unsigned long long)length, 0);
        return;
    }
    const unsigned long long bytes = (unsigned long long)length;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = copy, .src = out, .bytes = bytes);
    copy[bytes] = 0xA5u;
    copy[bytes + 1ULL] = 0x5Au;
    copy[bytes + 2ULL] = 0x00u;
    check_line("a stream that matches, with no output, gives its bytes:", bytes,
               check_encode(text, text_bytes, EMBED_NULL, 0ULL, copy, bytes, defaults) == length);
    check_line("a stream that matches with bytes after it gives its own bytes:", bytes,
               check_encode(text, text_bytes, EMBED_NULL, 0ULL, copy, bytes + 3ULL, defaults) == length);
    check_line("a stream cut by a byte differs: bytes", bytes - 1ULL,
               check_encode(text, text_bytes, EMBED_NULL, 0ULL, copy, bytes - 1ULL, defaults) == DEFLATE_ZLIB_DIFFERS);
    const unsigned long long places[3] = {2ULL, bytes / 2ULL, bytes - 1ULL};
    for (unsigned int place = 0u; place < 3u; place += 1u)
    {
        copy[places[place]] ^= 0x01u;
        check_line("a stream with a changed byte differs, at", places[place],
                   check_encode(text, text_bytes, EMBED_NULL, 0ULL, copy, bytes, defaults) == DEFLATE_ZLIB_DIFFERS);
        copy[places[place]] ^= 0x01u;
    }
    const DeflateZlibRecipe fast = {1u, 8u, 15u, DEFLATE_ZLIB_DEFAULT};
    check_line("another level's stream differs from the defaults': bytes", bytes,
               check_encode(text, text_bytes, EMBED_NULL, 0ULL, copy, bytes, fast) == DEFLATE_ZLIB_DIFFERS);
    check_line("a stream past its room is an error: room", bytes - 1ULL,
               check_encode(text, text_bytes, out, bytes - 1ULL, EMBED_NULL, 0ULL, defaults) == ENGINE_BYTES_ERROR);
    check_line("a stream that just fits its room gives its bytes: room", bytes,
               check_encode(text, text_bytes, out, bytes, EMBED_NULL, 0ULL, defaults) == length);
}

static void check_refusals(const unsigned char *text, unsigned long long text_bytes, unsigned char *out,
                           unsigned long long capacity)
{
    const DeflateZlibRecipe outside[8] = {{0u, 8u, 15u, 0u},  {10u, 8u, 15u, 0u},        {6u, 0u, 15u, 0u},
                                          {6u, 10u, 15u, 0u}, {6u, 8u, 7u, 0u},          {6u, 8u, 16u, 0u},
                                          {6u, 8u, 15u, 5u},  {6u, 8u, 15u, 4294967295u}};
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        check_line("settings out of zlib's range are an error, case", at,
                   check_encode(text, text_bytes, out, capacity, EMBED_NULL, 0ULL, outside[at]) == ENGINE_BYTES_ERROR);
    }
    const DeflateZlibRecipe defaults = {6u, 8u, 15u, DEFLATE_ZLIB_DEFAULT};
    check_line("no output and no stream to match is an error: bytes", text_bytes,
               check_encode(text, text_bytes, EMBED_NULL, 0ULL, EMBED_NULL, 0ULL, defaults) == ENGINE_BYTES_ERROR);
    check_line("no input with bytes to read is an error: bytes", text_bytes,
               check_encode(EMBED_NULL, text_bytes, out, capacity, EMBED_NULL, 0ULL, defaults) == ENGINE_BYTES_ERROR);
    check_line("no request is an error: bytes", 0ULL, deflate_zlib_encode(EMBED_NULL) == ENGINE_BYTES_ERROR);
}

int program_main(int count, char **words)
{
    if ((count < 3) || ((unsigned int)(count - 2) > CHECK_INPUTS_MAX))
    {
        VerbaLinea *const out = platform_line_out();
        mmgr_line_put(out, "usage: deflate_zlib_check <streams.bin> <in_0> <in_1> ...\n");
        platform_line_out_ended();
        return 2;
    }
    const unsigned int input_count = (unsigned int)(count - 2);
    const unsigned char *inputs[CHECK_INPUTS_MAX];
    unsigned long long input_bytes[CHECK_INPUTS_MAX];
    unsigned long long largest = 0ULL;
    unsigned int read = 1u;
    for (unsigned int index = 0u; index < input_count; index += 1u)
    {
        inputs[index] = check_file(words[index + 2u], &input_bytes[index]);
        read &= (inputs[index] != EMBED_NULL) ? 1u : 0u;
        largest = (input_bytes[index] > largest) ? input_bytes[index] : largest;
    }
    // a stored block costs 5 bytes in 65535, and the stream's header and trailer 6
    const unsigned long long capacity = largest + (largest / 8ULL) + 1024ULL;
    unsigned char *const out =
        (unsigned char *)platform_cell_taken(capacity, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned char *const copy =
        (unsigned char *)platform_cell_taken(capacity, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    check_line("the inputs read: inputs", input_count, read && (out != EMBED_NULL) && (copy != EMBED_NULL));
    if (read && (out != EMBED_NULL) && (copy != EMBED_NULL) && (input_count > CHECK_TEXT_INPUT))
    {
        check_vectors(inputs, input_bytes, input_count, words[1], out, copy, capacity);
        check_against(inputs[CHECK_TEXT_INPUT], input_bytes[CHECK_TEXT_INPUT], out, capacity, copy);
        check_refusals(inputs[CHECK_TEXT_INPUT], input_bytes[CHECK_TEXT_INPUT], out, capacity);
    }
    platform_cell_released(copy, platform_place_g_program_owner);
    platform_cell_released(out, platform_place_g_program_owner);
    for (unsigned int index = 0u; index < input_count; index += 1u)
    {
        // Explicit cast gives back the cell that check_file took, which the checks read as constant
        platform_cell_released((void *)(embed_word)inputs[index], platform_place_g_program_owner);
    }
    VerbaLinea *const line = platform_line_out();
    mmgr_line_put(line, "  deflate_zlib_check: ");
    mmgr_line_decimal(line, s_passed + s_failed, 1u);
    mmgr_line_put(line, " checks, ");
    mmgr_line_decimal(line, s_failed, 1u);
    mmgr_line_put(line, " failed\n");
    platform_line_out_ended();
    return (s_failed == 0u) ? 0 : 1;
}
