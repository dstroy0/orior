// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// zstd_libzstd_check.c: zstd_libzstd_encode writes the frames of libzstd 1.5.2 to 1.5.6 byte for byte (zstd_libzstd.c).
//
// The expected frames come from libzstd itself, which zstd_libzstd_vectors.py runs outside this tree, and none is in
// this source. Each input goes through levels -1 to 5, with a checksum and without. A level that libzstd searches by
// another strategy than double-fast must be an error, since the writer has no search for it. Some inputs are empty or
// tiny, and some are one repeated byte over several blocks. Others are random bytes, text, and image rows raw and under
// Predictor 2. The last are long runs of two bytes, and a repeat past the window of 2 MiB.
//
// A frame to match gives its bytes where it matches, and also where bytes follow it. A changed byte, a cut frame
// and a frame past the room for it each give their result. Settings out of libzstd's range give an error.
//
//     utils/test/includes/codecs/zstd/zstd_libzstd_check.sh <libzstd.so>
//
// With --pairs, the writer codes each decoded chunk again at level 3 with no checksum, and the result must equal its
// frame. A zarr store codes its chunks in that way:
//
//     zstd_libzstd_check --pairs <decoded> <frame> ...
#include "../../../../../includes/codecs/zstd/zstd.h"
#include "../../../../../includes/platform/platform.h"
#include "memoria_operor/memoria_operor.h"

#define CHECK_INPUTS_MAX 32u
// a record's head in frames.bin: the input's index, the level, the checksum, double-fast or not, 2 bytes of 0, and
// the frame's bytes
#define CHECK_RECORD_HEAD 20ULL
// the input of the frame checks past the vectors: the text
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
    // The bytes last past this call until the caller gives them back. No call below the caller holds that life: the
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
                              unsigned long long against_bytes, ZstdLibzstdRecipe recipe)
{
    const ZstdLibzstdRequest request = {in, in_bytes, out, capacity, against, against_bytes, recipe};
    return zstd_libzstd_encode(&request);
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

// the first byte where two frames part, or the shorter's length
static unsigned long long check_parted(const unsigned char *left, unsigned long long left_bytes,
                                       const unsigned char *right, unsigned long long right_bytes)
{
    const unsigned long long shorter = (left_bytes < right_bytes) ? left_bytes : right_bytes;
    for (unsigned long long at = 0ULL; at < shorter; at += 1ULL)
    {
        if (left[at] != right[at])
        {
            return at;
        }
    }
    return shorter;
}

// Every frame of frames.bin written again, and each input's count of frames that match. A record of a level that
// libzstd searches otherwise holds no frame, and the writer must refuse it
static void check_vectors(const unsigned char *const *inputs, const unsigned long long *input_bytes,
                          unsigned int input_count, const char *frames_path, unsigned char *out,
                          unsigned char *expected, unsigned long long capacity)
{
    unsigned long long matched[CHECK_INPUTS_MAX];
    unsigned long long total[CHECK_INPUTS_MAX];
    unsigned long long refused = 0ULL;
    unsigned long long refusals = 0ULL;
    unsigned long long decoded_same = 0ULL;
    unsigned long long decoded_total = 0ULL;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = matched, .bytes = EMBED_SIZEOF(matched), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = total, .bytes = EMBED_SIZEOF(total), .val = 0);
    unsigned long long frames_bytes = 0ULL;
    unsigned int whole = (unsigned int)platform_file_size(frames_path, &frames_bytes);
    unsigned long long at = 0ULL;
    while (whole && (at < frames_bytes))
    {
        unsigned char head[CHECK_RECORD_HEAD];
        unsigned long long got = 0ULL;
        whole = ((frames_bytes - at) >= CHECK_RECORD_HEAD) &&
                platform_file_read_at(frames_path, at, head, CHECK_RECORD_HEAD, &got) && (got == CHECK_RECORD_HEAD);
        const unsigned long long length = whole ? check_word(&head[12], 8u) : 0ULL;
        const unsigned int index = (unsigned int)check_word(head, 4u);
        whole = whole && (length <= (frames_bytes - at - CHECK_RECORD_HEAD)) && (index < input_count) &&
                (length <= capacity) &&
                platform_file_read_at(frames_path, at + CHECK_RECORD_HEAD, expected, length, &got) && (got == length);
        if (!whole)
        {
            break;
        }
        const ZstdLibzstdRecipe recipe = {(int)(unsigned int)check_word(&head[4], 4u), head[8]};
        const long long written =
            check_encode(inputs[index], input_bytes[index], out, capacity, EMBED_NULL, 0ULL, recipe);
        if (head[9] == 0u)
        {
            refused += (written == ENGINE_BYTES_ERROR) ? 1ULL : 0ULL;
            refusals += 1ULL;
            at += CHECK_RECORD_HEAD + length;
            continue;
        }
        const unsigned int same =
            (written >= 0LL) && ((unsigned long long)written == length) && check_same(out, expected, length);
        // libzstd's frame read back by orior's own reader gives the input again
        const EngineBytesRequest decode = {expected, length, out, capacity};
        const long long decoded = zstd_decode(&decode);
        const unsigned int read_back = (decoded >= 0LL) && ((unsigned long long)decoded == input_bytes[index]) &&
                                       check_same(out, inputs[index], input_bytes[index]);
        decoded_same += read_back ? 1ULL : 0ULL;
        decoded_total += 1ULL;
        matched[index] += same ? 1ULL : 0ULL;
        total[index] += 1ULL;
        if (!same)
        {
            VerbaLinea *const line = platform_line_out();
            mmgr_line_put(line, "  differs: input ");
            mmgr_line_decimal(line, index, 1u);
            mmgr_line_put(line, " at level ");
            if (recipe.level < 0)
            {
                mmgr_line_ch(line, '-');
            }
            mmgr_line_decimal(line, (unsigned long long)((recipe.level < 0) ? -recipe.level : recipe.level), 1u);
            mmgr_line_put(line, ", checksum ");
            mmgr_line_decimal(line, recipe.checksum, 1u);
            mmgr_line_put(line, ": ");
            mmgr_line_decimal(line, (written >= 0LL) ? (unsigned long long)written : 0ULL, 1u);
            mmgr_line_put(line, " bytes against ");
            mmgr_line_decimal(line, length, 1u);
            mmgr_line_put(line, ", first difference at ");
            mmgr_line_decimal(
                line, check_parted(out, (written >= 0LL) ? (unsigned long long)written : 0ULL, expected, length), 1u);
            mmgr_line_ch(line, '\n');
            platform_line_out_ended();
        }
        at += CHECK_RECORD_HEAD + length;
    }
    check_line("frames.bin reads to its end, every record whole: bytes", frames_bytes, whole && (at == frames_bytes));
    for (unsigned int index = 0u; index < input_count; index += 1u)
    {
        check_line("every frame of libzstd written again byte for byte, input", index,
                   (total[index] != 0ULL) && (matched[index] == total[index]));
    }
    check_line("every frame of libzstd read back by zstd_decode gives its input: frames", decoded_total,
               (decoded_total != 0ULL) && (decoded_same == decoded_total));
    check_line("every level that libzstd searches by another strategy is an error: records", refusals,
               (refusals != 0ULL) && (refused == refusals));
}

// Each input through orior's own writer, which shares the bit writer, and read back by zstd_decode
static void check_own_frames(const unsigned char *const *inputs, const unsigned long long *input_bytes,
                             unsigned int input_count, unsigned char *out, unsigned char *back,
                             unsigned long long capacity)
{
    unsigned long long same = 0ULL;
    for (unsigned int index = 0u; index < input_count; index += 1u)
    {
        const EngineBytesRequest encode = {inputs[index], input_bytes[index], out, capacity};
        const long long written = zstd_encode(&encode);
        const EngineBytesRequest decode = {out, (written >= 0LL) ? (unsigned long long)written : 0ULL, back, capacity};
        const long long decoded = (written >= 0LL) ? zstd_decode(&decode) : ENGINE_BYTES_ERROR;
        same += ((decoded >= 0LL) && ((unsigned long long)decoded == input_bytes[index]) &&
                 check_same(back, inputs[index], input_bytes[index]))
                    ? 1ULL
                    : 0ULL;
    }
    check_line("every input through zstd_encode reads back by zstd_decode: inputs", input_count, same == input_count);
}

// The frame to match, against the text at level 3: whole, with bytes after it, changed, cut, and past the room given
static void check_against(const unsigned char *text, unsigned long long text_bytes, unsigned char *out,
                          unsigned long long capacity, unsigned char *copy)
{
    const ZstdLibzstdRecipe level_3 = {3, 0u};
    const long long length = check_encode(text, text_bytes, out, capacity, EMBED_NULL, 0ULL, level_3);
    if ((length < 16LL) || (((unsigned long long)length + 3ULL) > capacity))
    {
        check_line("the text writes a frame to match: bytes", (unsigned long long)length, 0);
        return;
    }
    const unsigned long long bytes = (unsigned long long)length;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = copy, .src = out, .bytes = bytes);
    copy[bytes] = 0xA5u;
    copy[bytes + 1ULL] = 0x5Au;
    copy[bytes + 2ULL] = 0x00u;
    check_line("a frame that matches, with no output, gives its bytes:", bytes,
               check_encode(text, text_bytes, EMBED_NULL, 0ULL, copy, bytes, level_3) == length);
    check_line("a frame that matches with bytes after it gives its own bytes:", bytes,
               check_encode(text, text_bytes, EMBED_NULL, 0ULL, copy, bytes + 3ULL, level_3) == length);
    check_line("a frame cut by a byte differs: bytes", bytes - 1ULL,
               check_encode(text, text_bytes, EMBED_NULL, 0ULL, copy, bytes - 1ULL, level_3) == ZSTD_LIBZSTD_DIFFERS);
    const unsigned long long places[3] = {2ULL, bytes / 2ULL, bytes - 1ULL};
    for (unsigned int place = 0u; place < 3u; place += 1u)
    {
        copy[places[place]] ^= 0x01u;
        check_line("a frame with a changed byte differs, at", places[place],
                   check_encode(text, text_bytes, EMBED_NULL, 0ULL, copy, bytes, level_3) == ZSTD_LIBZSTD_DIFFERS);
        copy[places[place]] ^= 0x01u;
    }
    const ZstdLibzstdRecipe level_4 = {4, 0u};
    check_line("another level's frame differs from level 3's: bytes", bytes,
               check_encode(text, text_bytes, EMBED_NULL, 0ULL, copy, bytes, level_4) == ZSTD_LIBZSTD_DIFFERS);
    const ZstdLibzstdRecipe summed = {3, 1u};
    check_line("the frame with a checksum differs from the one without: bytes", bytes,
               check_encode(text, text_bytes, EMBED_NULL, 0ULL, copy, bytes, summed) == ZSTD_LIBZSTD_DIFFERS);
    check_line("a frame past its room is an error: room", bytes - 1ULL,
               check_encode(text, text_bytes, out, bytes - 1ULL, EMBED_NULL, 0ULL, level_3) == ENGINE_BYTES_ERROR);
    check_line("a frame that just fits its room gives its bytes: room", bytes,
               check_encode(text, text_bytes, out, bytes, EMBED_NULL, 0ULL, level_3) == length);
}

static void check_refusals(const unsigned char *text, unsigned long long text_bytes, unsigned char *out,
                           unsigned long long capacity)
{
    const ZstdLibzstdRecipe outside[4] = {{3, 2u}, {-131073, 0u}, {19, 0u}, {3, 4294967295u}};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        check_line("settings out of range, or a search the writer lacks, are an error, case", at,
                   check_encode(text, text_bytes, out, capacity, EMBED_NULL, 0ULL, outside[at]) == ENGINE_BYTES_ERROR);
    }
    const ZstdLibzstdRecipe level_3 = {3, 0u};
    check_line("no output and no frame to match is an error: bytes", text_bytes,
               check_encode(text, text_bytes, EMBED_NULL, 0ULL, EMBED_NULL, 0ULL, level_3) == ENGINE_BYTES_ERROR);
    check_line("no input with bytes to read is an error: bytes", text_bytes,
               check_encode(EMBED_NULL, text_bytes, out, capacity, EMBED_NULL, 0ULL, level_3) == ENGINE_BYTES_ERROR);
    check_line("no request is an error: bytes", 0ULL, zstd_libzstd_encode(EMBED_NULL) == ENGINE_BYTES_ERROR);
}

// Each decoded chunk coded again at level 3 with no checksum, against its frame, one pair at a time
static int check_pairs(int count, char **words)
{
    unsigned long long same = 0ULL;
    unsigned long long pairs = 0ULL;
    for (int at = 2; (at + 1) < count; at += 2)
    {
        unsigned long long decoded_bytes = 0ULL;
        unsigned long long frame_bytes = 0ULL;
        unsigned char *const decoded = check_file(words[at], &decoded_bytes);
        unsigned char *const frame = check_file(words[at + 1], &frame_bytes);
        const ZstdLibzstdRecipe level_3 = {3, 0u};
        const long long written =
            ((decoded != EMBED_NULL) && (frame != EMBED_NULL))
                ? check_encode(decoded, decoded_bytes, EMBED_NULL, 0ULL, frame, frame_bytes, level_3)
                : ENGINE_BYTES_ERROR;
        const int matched = (written >= 0LL) && ((unsigned long long)written == frame_bytes);
        same += matched ? 1ULL : 0ULL;
        pairs += 1ULL;
        if (!matched)
        {
            VerbaLinea *const line = platform_line_out();
            mmgr_line_put(line, "  differs: ");
            mmgr_line_put(line, words[at + 1]);
            mmgr_line_ch(line, '\n');
            platform_line_out_ended();
        }
        platform_cell_released(frame, platform_place_g_program_owner);
        platform_cell_released(decoded, platform_place_g_program_owner);
    }
    check_line("every frame written again byte for byte at level 3: pairs", pairs, (pairs != 0ULL) && (same == pairs));
    return (s_failed == 0u) ? 0 : 1;
}

int program_main(int count, char **words)
{
    if ((count >= 4) && check_same((const unsigned char *)words[1], (const unsigned char *)"--pairs", 8ULL))
    {
        return check_pairs(count, words);
    }
    if ((count < 3) || ((unsigned int)(count - 2) > CHECK_INPUTS_MAX))
    {
        VerbaLinea *const out = platform_line_out();
        mmgr_line_put(out, "usage: zstd_libzstd_check <frames.bin> <in_0> <in_1> ...\n"
                           "       zstd_libzstd_check --pairs <decoded> <frame> ...\n");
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
    // a raw block costs 3 bytes in 131072, and the frame's header and checksum 22
    const unsigned long long capacity = largest + (largest / 8ULL) + 1024ULL;
    unsigned char *const out =
        (unsigned char *)platform_cell_taken(capacity, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned char *const copy =
        (unsigned char *)platform_cell_taken(capacity, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    check_line("the inputs read: inputs", input_count, read && (out != EMBED_NULL) && (copy != EMBED_NULL));
    if (read && (out != EMBED_NULL) && (copy != EMBED_NULL) && (input_count > CHECK_TEXT_INPUT))
    {
        check_vectors(inputs, input_bytes, input_count, words[1], out, copy, capacity);
        check_own_frames(inputs, input_bytes, input_count, out, copy, capacity);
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
    mmgr_line_put(line, "  zstd_libzstd_check: ");
    mmgr_line_decimal(line, s_passed + s_failed, 1u);
    mmgr_line_put(line, " checks, ");
    mmgr_line_decimal(line, s_failed, 1u);
    mmgr_line_put(line, " failed\n");
    platform_line_out_ended();
    return (s_failed == 0u) ? 0 : 1;
}
