// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../src/cu/engine/runtime/daemon/tessera.h"

#include "memoria_operor/memoria_operor.h"

typedef struct
{
    unsigned long long state;
} FrameTestStream;

static unsigned long long frame_test_next(FrameTestStream *stream)
{
    stream->state += 0x9E3779B97F4A7C15ULL;
    unsigned long long mixed = stream->state;
    mixed = (mixed ^ (mixed >> 30u)) * 0xBF58476D1CE4E5B9ULL;
    mixed = (mixed ^ (mixed >> 27u)) * 0x94D049BB133111EBULL;
    return mixed ^ (mixed >> 31u);
}

static const unsigned int s_frame_types[12] = {1u, 2u, 3u, 4u, 5u, 16u, 17u, 18u, 19u, 20u, 21u, 22u};

static void frame_test_fill(FrameTestStream *stream, TesseraFrame *frame)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = frame, .bytes = sizeof(*frame), .val = 0);
    frame->magic = TESSERA_MAGIC;
    frame->version = TESSERA_VERSION;
    // the remainder takes the draw below twelve before it indexes the table
    frame->type = s_frame_types[(unsigned int)(frame_test_next(stream) % 12ULL)];
    // the mask takes the draw to one bit
    frame->override_budget = (unsigned int)(frame_test_next(stream) & 1ULL);
    for (unsigned int byte = 0u; byte < TESSERA_DEVICE_BYTES; byte += 1u)
    {
        // one byte of the draw
        frame->device[byte] = (unsigned char)(frame_test_next(stream) & 0xFFULL);
    }
    for (unsigned int byte = 0u; byte < ENGINE_SIGNUM_BYTES; byte += 1u)
    {
        // one byte of the draw
        frame->signum.bytes[byte] = (unsigned char)(frame_test_next(stream) & 0xFFULL);
    }
    frame->declared = frame_test_next(stream);
    frame->grace_microseconds = frame_test_next(stream);
    frame->sweep_microseconds = frame_test_next(stream);
    frame->blank = 0ULL;
    frame->bytes = frame_test_next(stream);
    frame->measured = frame_test_next(stream);
    frame->identity = frame_test_next(stream);
    frame->luid = frame_test_next(stream);
}

static int frame_test_same(const TesseraFrame *left, const TesseraFrame *right)
{
    return (left->magic == right->magic) && (left->version == right->version) && (left->type == right->type) &&
           (left->override_budget == right->override_budget) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = left->device, .other = right->device,
                       .bytes = TESSERA_DEVICE_BYTES) == 0) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = left->signum.bytes, .other = right->signum.bytes,
                       .bytes = ENGINE_SIGNUM_BYTES) == 0) &&
           (left->declared == right->declared) && (left->grace_microseconds == right->grace_microseconds) &&
           (left->sweep_microseconds == right->sweep_microseconds) && (left->blank == right->blank) &&
           (left->bytes == right->bytes) && (left->measured == right->measured) &&
           (left->identity == right->identity) && (left->luid == right->luid);
}

static unsigned long long frame_test_round_trip(unsigned long long *failed)
{
    FrameTestStream stream = {1ULL};
    unsigned long long cases = 0ULL;
    for (unsigned int draw = 0u; draw < 100000u; draw += 1u)
    {
        TesseraFrame frame;
        frame_test_fill(&stream, &frame);
        unsigned char bytes[TESSERA_FRAME_BYTES];
        unsigned char again[TESSERA_FRAME_BYTES];
        TesseraFrame read;
        const int passed =
            tessera_frame_pack(&frame, bytes) && tessera_frame_unpack(bytes, &read) && frame_test_same(&frame, &read) &&
            tessera_frame_pack(&read, again) &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = bytes, .other = again, .bytes = TESSERA_FRAME_BYTES) == 0);
        *failed += passed ? 0ULL : 1ULL;
        cases += 1ULL;
    }
    return cases;
}

static unsigned long long frame_test_layout(unsigned long long *failed)
{
    TesseraFrame frame;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &frame, .bytes = sizeof(frame), .val = 0);
    frame.magic = TESSERA_MAGIC;
    frame.version = TESSERA_VERSION;
    frame.type = TESSERA_REQUEST_SUBMIT;
    frame.declared = 0x0807060504030201ULL;
    frame.luid = 0x1817161514131211ULL;
    frame.device[0] = 0xA5u;
    frame.signum.bytes[31] = 0x5Au;
    unsigned char bytes[TESSERA_FRAME_BYTES];
    const int packed = tessera_frame_pack(&frame, bytes);
    static const unsigned char s_magic[4] = {0x53u, 0x53u, 0x52u, 0x41u};
    unsigned long long cases = 0ULL;
    *failed +=
        (packed && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = bytes, .other = s_magic, .bytes = 4u) == 0)) ? 0ULL : 1ULL;
    cases += 1ULL;
    *failed += (packed && (bytes[4] == TESSERA_VERSION) && (bytes[8] == 1u) && (bytes[12] == 0u)) ? 0ULL : 1ULL;
    cases += 1ULL;
    *failed += (packed && (bytes[16] == 0xA5u) && (bytes[63] == 0x5Au)) ? 0ULL : 1ULL;
    cases += 1ULL;
    for (unsigned int byte = 0u; byte < 8u; byte += 1u)
    {
        *failed +=
            (packed && (bytes[64u + byte] == (byte + 1u)) && (bytes[120u + byte] == (byte + 0x11u))) ? 0ULL : 1ULL;
        cases += 1ULL;
    }
    return cases;
}

static unsigned long long frame_test_error(unsigned long long *failed)
{
    FrameTestStream stream = {2ULL};
    unsigned long long cases = 0ULL;
    TesseraFrame frame;
    frame_test_fill(&stream, &frame);
    unsigned char bytes[TESSERA_FRAME_BYTES];
    const int packed = tessera_frame_pack(&frame, bytes);
    *failed += packed ? 0ULL : 1ULL;
    cases += 1ULL;
    for (unsigned int byte = 0u; byte < 16u; byte += 1u)
    {
        for (unsigned int bit = 0u; bit < 8u; bit += 1u)
        {
            unsigned char broken[TESSERA_FRAME_BYTES];
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = broken, .src = bytes, .bytes = TESSERA_FRAME_BYTES);
            // one bit of the head flipped
            broken[byte] = (unsigned char)(broken[byte] ^ (1u << bit));
            TesseraFrame read;
            const unsigned int type_after =
                (byte >= 8u) && (byte < 12u) ? (frame.type ^ ((1u << bit) << (8u * (byte - 8u)))) : frame.type;
            const int type_legal =
                ((type_after >= 1u) && (type_after <= 5u)) || ((type_after >= 16u) && (type_after <= 22u));
            const int override_legal = !((byte >= 12u) && (byte < 16u)) ||
                                       (((frame.override_budget ^ ((1u << bit) << (8u * (byte - 12u))))) <= 1u);
            const int expect = ((byte >= 8u) && (byte < 12u) && type_legal) || ((byte >= 12u) && override_legal);
            const int unpacked = tessera_frame_unpack(broken, &read);
            *failed += (unpacked == expect) ? 0ULL : 1ULL;
            cases += 1ULL;
        }
    }
    TesseraFrame wrong = frame;
    wrong.type = 6u;
    *failed += tessera_frame_pack(&wrong, bytes) ? 1ULL : 0ULL;
    cases += 1ULL;
    wrong = frame;
    wrong.override_budget = 2u;
    *failed += tessera_frame_pack(&wrong, bytes) ? 1ULL : 0ULL;
    cases += 1ULL;
    // Before version 3 the blank word was an idle time. A frame with any bit of it set does not pack, and its bytes
    // do not unpack
    wrong = frame;
    wrong.blank = 1ULL;
    *failed += tessera_frame_pack(&wrong, bytes) ? 1ULL : 0ULL;
    cases += 1ULL;
    unsigned char whole[TESSERA_FRAME_BYTES];
    *failed += tessera_frame_pack(&frame, whole) ? 0ULL : 1ULL;
    cases += 1ULL;
    for (unsigned int bit = 0u; bit < 64u; bit += 1u)
    {
        unsigned char broken[TESSERA_FRAME_BYTES];
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = broken, .src = whole, .bytes = TESSERA_FRAME_BYTES);
        // one bit of the blank word, which starts at byte 88
        broken[88u + (bit / 8u)] = (unsigned char)(broken[88u + (bit / 8u)] ^ (1u << (bit % 8u)));
        TesseraFrame read;
        *failed += tessera_frame_unpack(broken, &read) ? 1ULL : 0ULL;
        cases += 1ULL;
    }
    return cases;
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    unsigned long long failed_total = 0ULL;
    unsigned long long failed = 0ULL;
    unsigned long long cases = frame_test_round_trip(&failed);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  round trip, byte for byte       ");
        mmgr_line_decimal_columns(output_line, cases, 8u);
        mmgr_line_put(output_line, " cases, ");
        mmgr_line_decimal(output_line, failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    failed_total += failed;
    failed = 0ULL;
    cases = frame_test_layout(&failed);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  little-endian at fixed places   ");
        mmgr_line_decimal_columns(output_line, cases, 8u);
        mmgr_line_put(output_line, " cases, ");
        mmgr_line_decimal(output_line, failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    failed_total += failed;
    failed = 0ULL;
    cases = frame_test_error(&failed);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  a broken head errored           ");
        mmgr_line_decimal_columns(output_line, cases, 8u);
        mmgr_line_put(output_line, " cases, ");
        mmgr_line_decimal(output_line, failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    failed_total += failed;
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  tessera frame: ");
        mmgr_line_decimal(output_line, failed_total, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (failed_total == 0ULL) ? 0 : 1;
}
