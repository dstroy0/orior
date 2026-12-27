// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// frames.c: the pieces set aside from the accumulated run, each read alone by a pool of reader threads. Also each frame
// read against the vendor, and what the cross reports of an instruction read clear or blocked.
#include "../../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_atomic.h"
#include "memoria_operor/memoria_operor.h"
#include "msq_internal.h"

// the pool marked failed for `why`, the first reason given recorded as the pool's
static void msq_failed(MsqPool *pool, const char *why)
{
    if (!EMBED_CALL(embed_atomic_u32_load, EmbedAtomicU32LoadCfg, &pool->failed))
    {
        pool->why = why;
    }
    EMBED_CALL(embed_atomic_u32_store, EmbedAtomicU32StoreCfg, &pool->failed, 1);
}

// One piece set aside, read alone. A probe encoding that the vendor stopped at in the accumulated run is illegal by
// that stop, and the call reads it no more. The call reads alone one set aside unread, and its reading is the line at
// its start, or illegal where the vendor reports that. The call reads a frame whole (msq_frame_read). It reads the
// registers of a tail that address memory from what the vendor prints of the tail alone. The return is 1, or 0 where
// the vendor could not run or the system gave no memory
static int msq_piece_read(MsqReader *reader, MsqPool *pool, const MsqPiece *piece)
{
    if (piece->type == MSQ_PIECE_FRAME)
    {
        return msq_frame_read(reader, &piece->bytes, &pool->frame_read[piece->index]);
    }
    if ((piece->type == MSQ_PIECE_WORD) && (piece->state == MSQ_PIECE_STOPPED))
    {
        pool->readings[piece->index].type = MSQ_ILLEGAL;
        return 1;
    }
    const int status = msq_read(reader, &piece->bytes, 1u);
    if (status < 0)
    {
        return 0;
    }
    MsqListing listing;
    if (!msq_listing_read(reader->output, (embed_word)reader->output_size, &listing))
    {
        return 0;
    }
    if (piece->type == MSQ_PIECE_WORD)
    {
        // the reading points into the listing's text, which the cross retains until it ends
        pool->readings[piece->index] =
            (status == 0) ? msq_listing_at(&listing, 0ULL) : (MsqReading){MSQ_NONE, "", EMBED_NULL};
        pool->readings[piece->index].type =
            ((status != 0) && msq_illegal_found(reader->output, (embed_word)reader->output_size))
                ? MSQ_ILLEGAL
                : pool->readings[piece->index].type;
        listing.text = (status == 0) ? EMBED_NULL : listing.text;
        msq_listing_free(&listing);
        return 1;
    }
    msq_addresses(&listing, 0u, listing.count, &pool->addressed[piece->index]);
    msq_descriptors_encoded(msq_tables(), &piece->bytes, &pool->addressed[piece->index]);
    msq_listing_free(&listing);
    return 1;
}

// the work of a reader thread: the pieces set aside, taken one after another until none remains. The thread reads each
// under its own ident and stream
void msq_pool_worker(void *argument)
{
    MsqPool *const pool = (MsqPool *)argument;
    MsqReader reader;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &reader, .bytes = EMBED_SIZEOF(reader), .val = 0);
    reader.output_room = pool->output_room;
    // the output goes back before the worker returns: a cell of the temporary tier
    reader.output = (char *)platform_cell_taken((embed_word)reader.output_room, platform_place_g_program_owner,
                                                PLATFORM_TIER_TEMPORARY);
    if (reader.output == EMBED_NULL)
    {
        msq_failed(pool, "no memory for a reader's output");
        return;
    }
    reader.stream = EMBED_CALL(embed_atomic_u32_fetch_add, EmbedAtomicU32FetchAddCfg, &pool->readers, 1u) + 1u;
    reader.ident = reader.stream;
    reader.vendor = pool->vendor;
    while (!EMBED_CALL(embed_atomic_u32_load, EmbedAtomicU32LoadCfg, &pool->failed))
    {
        const embed_word taken =
            EMBED_CALL(embed_atomic_usize_fetch_add, EmbedAtomicUsizeFetchAddCfg, &pool->next, (embed_word)1u);
        if (taken >= pool->aside_count)
        {
            break;
        }
        if (!msq_piece_read(&reader, pool, &pool->pieces[pool->aside[taken]]))
        {
            msq_failed(pool, "a piece set aside did not read: the disassembler could not be run on it, its listing "
                             "did not read, or there was no memory");
        }
    }
    EMBED_CALL(embed_atomic_u64_fetch_add, EmbedAtomicU64FetchAddCfg, &pool->calls, reader.calls);
    platform_cell_released(reader.output, platform_place_g_program_owner);
}

// the processors the system gives the program
unsigned int msq_processors(void)
{
    return platform_processors();
}

// The pieces that `pool` sets aside, read by a reader thread for each, up to the processors of the host. The call
// returns when each thread ends. The return is 1, or 0 where a thread did not start or a reader failed
int msq_pool_ran(MsqPool *pool)
{
    const unsigned int processors = msq_processors();
    const unsigned int threads = (pool->aside_count < processors) ? (unsigned int)pool->aside_count : processors;
    // Explicit cast reads the cleared cell as the workers of the readers
    PlatformWorker *const started =
        (PlatformWorker *)platform_cell_cleared((embed_word)threads + 1u, EMBED_SIZEOF(PlatformWorker),
                                                platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (started == EMBED_NULL)
    {
        msq_failed(pool, "no memory for the reader threads");
        return 0;
    }
    unsigned int readers = 0u;
    for (unsigned int thread = 0u; thread < threads; thread += 1u)
    {
        if (!platform_worker_started(&started[thread], msq_pool_worker, pool))
        {
            msq_failed(pool, "a reader thread could not be started");
            break;
        }
        readers += 1u;
    }
    for (unsigned int thread = 0u; thread < readers; thread += 1u)
    {
        platform_worker_joined(&started[thread]);
    }
    platform_cell_released(started, platform_place_g_program_owner);
    return !EMBED_CALL(embed_atomic_u32_load, EmbedAtomicU32LoadCfg, &pool->failed);
}

// The frame `frame`, read whole by the vendor, and read again with each instruction that it stops at put to a NOP. The
// call does so until it reads clean, or stops at no instruction that it names. The return is 1, or 0 where a reading
// could not run or the system gave no memory
int msq_frame_read(MsqReader *reader, const MsqBytes *frame, MsqFrame *read)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = read, .bytes = EMBED_SIZEOF(*read), .val = 0);
    const embed_word instructions = (embed_word)(frame->size / 16ULL);
    // the copy ends with this call, and the query gives the read back before its call returns: the temporary tier
    unsigned char *const copy = (unsigned char *)platform_cell_taken(
        (embed_word)frame->size + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    read->illegal = (unsigned long long *)platform_cell_taken((instructions + 1u) * EMBED_SIZEOF(unsigned long long),
                                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if ((copy == EMBED_NULL) || (read->illegal == EMBED_NULL))
    {
        platform_cell_released(copy, platform_place_g_program_owner);
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = copy, .src = frame->bytes, .bytes = (embed_word)frame->size);
    const MsqBytes run = {copy, frame->size};
    while (1)
    {
        const int status = msq_read(reader, &run, 1u);
        if (status < 0)
        {
            platform_cell_released(copy, platform_place_g_program_owner);
            return 0;
        }
        if (status == 0)
        {
            read->readable = msq_listing_read(reader->output, (embed_word)reader->output_size, &read->listing);
            platform_cell_released(copy, platform_place_g_program_owner);
            return read->readable;
        }
        unsigned long long address = 0ULL;
        int stepped = msq_stopped_at(reader->output, (embed_word)reader->output_size, &address) &&
                      ((address % 16ULL) == 0ULL) && ((address + 16ULL) <= frame->size);
        for (embed_word at = 0u; stepped && (at < read->illegal_count); at += 1u)
        {
            stepped = (read->illegal[at] != address);
        }
        if (!stepped)
        {
            platform_cell_released(copy, platform_place_g_program_owner);
            return 1;
        }
        read->illegal[read->illegal_count] = address;
        read->illegal_count += 1u;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = copy + address, .src = s_nop, .bytes = EMBED_SIZEOF(s_nop));
    }
}

void msq_frame_free(MsqFrame *read)
{
    platform_cell_released(read->illegal, platform_place_g_program_owner);
    msq_listing_free(&read->listing);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = read, .bytes = EMBED_SIZEOF(*read), .val = 0);
}

// The bytes of the `word` bytes at `text` before its first `.`, and all of them where it has none
static embed_word msq_word_stem(const char *text, embed_word word)
{
    const char *const dot = (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = text, .bytes = word, .val = '.');
    // a dot that the search finds lies within the word
    return (dot != EMBED_NULL) ? (embed_word)(dot - text) : word;
}

// 1 where the instruction `body` is a control transfer or a wait (s_control) other than the EXIT that a kernel ends in.
// The call tells by its first word, short of its modifiers
int msq_control_read(const char *body)
{
    embed_word start = 0u;
    const embed_word word = msq_first_word(body, &start);
    const embed_word length = msq_word_stem(body + start, word);
    if ((length == 4u) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = body + start, .other = "EXIT", .bytes = 4u) == 0))
    {
        return 0;
    }
    for (embed_word at = 0u; at < (EMBED_SIZEOF(s_control) / EMBED_SIZEOF(s_control[0])); at += 1u)
    {
        if ((EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_control[at], .cap = PLATFORM_TEXT_TO_TERMINATOR) ==
             length) &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = body + start, .other = s_control[at], .bytes = length) == 0))
        {
            return 1;
        }
    }
    return 0;
}

// one instruction of `question` that the cross read clear, with its text `body` and its sixteen bytes at `encoding`.
// The call adds it to the probes and instructions read clear that the teacher reads: `<stem> <operation> <low>
// <high>`. The operation is the first word of the instruction, short of its modifiers
void msq_clear_reported(MsqVerdicts *verdicts, const MsqQuestion *question, const char *body,
                        const unsigned char *encoding)
{
    embed_word start = 0u;
    const embed_word word = msq_first_word(body, &start);
    const embed_word length = msq_word_stem(body + start, word);
    unsigned long long low = 0ULL;
    unsigned long long high = 0ULL;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &low, .src = encoding, .bytes = 8u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &high, .src = encoding + 8u, .bytes = 8u);
    char clear[400];
    VerbaLinea formed_line_1 = mmgr_line_over(clear, EMBED_SIZEOF(clear));
    mmgr_line_put(&formed_line_1, question->stem);
    mmgr_line_put(&formed_line_1, " ");
    mmgr_line_put_max(&formed_line_1, body + start, (embed_word)((int)length));
    mmgr_line_put(&formed_line_1, " ");
    mmgr_line_hex(&formed_line_1, low, 16u);
    mmgr_line_put(&formed_line_1, " ");
    mmgr_line_hex(&formed_line_1, high, 16u);
    mmgr_line_put(&formed_line_1, "\n");
    (void)mmgr_line_finish(&formed_line_1);
    const int written = (int)formed_line_1.at;
    // a write past the text's max fills it, and the run refuses to file a full text
    (void)mmgr_line_put_n(&verdicts->read.line, clear, (embed_word)written);
}

// the count of registers that clears a refusal of a register past the count, with `reached` the highest register that
// it reaches. It is one past it, or 0 where that is past MSQ_ALLOTTED_MAX
unsigned int msq_clearing(unsigned long long reached)
{
    // a count at max MSQ_ALLOTTED_MAX fits an unsigned int
    return (reached < MSQ_ALLOTTED_MAX) ? (unsigned int)(reached + 1ULL) : 0u;
}

// One refusal of `question`. The call adds the encoding at `encoding` to the gated list, EMBED_NULL where there is none
// to block. It adds the refusal and `why` to the report, and to what it reports. It adds them to the refusals that the
// teacher reads with `clearing`, the count of registers that clears it, 0 where none does
void msq_gate_reported(MsqVerdicts *verdicts, const MsqQuestion *question, const unsigned char *encoding,
                       const char *why, unsigned int clearing)
{
    char where[48] = "(no encoding)";
    if (encoding != EMBED_NULL)
    {
        unsigned long long low = 0ULL;
        unsigned long long high = 0ULL;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &low, .src = encoding, .bytes = 8u);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &high, .src = encoding + 8u, .bytes = 8u);
        char line[48];
        VerbaLinea formed_line_2 = mmgr_line_over(line, EMBED_SIZEOF(line));
        mmgr_line_hex(&formed_line_2, low, 16u);
        mmgr_line_put(&formed_line_2, " ");
        mmgr_line_hex(&formed_line_2, high, 16u);
        mmgr_line_put(&formed_line_2, "\n");
        (void)mmgr_line_finish(&formed_line_2);
        const int length = (int)formed_line_2.at;
        // a write past the text's max fills it, and the run refuses to file a full text
        (void)mmgr_line_put_n(&verdicts->gated.line, line, (embed_word)length);
        {
            VerbaLinea buffer_line = mmgr_line_over(where, EMBED_SIZEOF(where));
            mmgr_line_hex(&buffer_line, low, 16u);
            mmgr_line_put(&buffer_line, " ");
            mmgr_line_hex(&buffer_line, high, 16u);
            (void)mmgr_line_finish(&buffer_line);
        }
    }
    char report_line[640];
    VerbaLinea formed_line_3 = mmgr_line_over(report_line, EMBED_SIZEOF(report_line));
    mmgr_line_put(&formed_line_3, "  ");
    mmgr_line_put(&formed_line_3, question->stem);
    mmgr_line_put(&formed_line_3, "  ");
    mmgr_line_put(&formed_line_3, why);
    mmgr_line_put(&formed_line_3, "  [");
    mmgr_line_put(&formed_line_3, where);
    mmgr_line_put(&formed_line_3, "]\n");
    (void)mmgr_line_finish(&formed_line_3);
    int length = (int)formed_line_3.at;
    // a write past a text's max fills it, and the run refuses to file a full text
    (void)mmgr_line_put_n(&verdicts->report.line, report_line, (embed_word)length);
    VerbaLinea formed_line_4 = mmgr_line_over(report_line, EMBED_SIZEOF(report_line));
    mmgr_line_put(&formed_line_4, "    ");
    mmgr_line_put(&formed_line_4, question->stem);
    mmgr_line_put(&formed_line_4, "  ");
    mmgr_line_put(&formed_line_4, why);
    mmgr_line_put(&formed_line_4, "\n");
    (void)mmgr_line_finish(&formed_line_4);
    length = (int)formed_line_4.at;
    (void)mmgr_line_put_n(&verdicts->report.line, report_line, (embed_word)length);
    VerbaLinea formed_line_5 = mmgr_line_over(report_line, EMBED_SIZEOF(report_line));
    mmgr_line_put(&formed_line_5, question->stem);
    mmgr_line_put(&formed_line_5, " ");
    mmgr_line_decimal(&formed_line_5, clearing, 1u);
    mmgr_line_put(&formed_line_5, " ");
    mmgr_line_put(&formed_line_5, why);
    mmgr_line_put(&formed_line_5, "\n");
    (void)mmgr_line_finish(&formed_line_5);
    length = (int)formed_line_5.at;
    (void)mmgr_line_put_n(&verdicts->listed.line, report_line, (embed_word)length);
}

// the stem of `name`: past its last `/` or `\`, short of its last `.`
void msq_stem(const char *name, char *stem, embed_word room)
{
    const char *const forward =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '/');
    const char *const back =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '\\');
    const char *const slash = ((forward != EMBED_NULL) && ((back == EMBED_NULL) || (forward > back))) ? forward : back;
    const char *const base = (slash != EMBED_NULL) ? (slash + 1) : name;
    const char *const dot =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = base, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '.');
    const embed_word length =
        (dot != EMBED_NULL) ? (embed_word)(dot - base)
                            : EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = base, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    {
        VerbaLinea buffer_line = mmgr_line_over(stem, room);
        mmgr_line_put_max(&buffer_line, base, (embed_word)((int)length));
        (void)mmgr_line_finish(&buffer_line);
    }
}

// `name` short of its last `.`, the extension past it put in its place
void msq_extension_put(const char *name, const char *extension, char *put, embed_word room)
{
    const char *const forward =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '/');
    const char *const back =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '\\');
    const char *const slash = ((forward != EMBED_NULL) && ((back == EMBED_NULL) || (forward > back))) ? forward : back;
    const char *const dot =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '.');
    const embed_word length =
        ((dot != EMBED_NULL) && ((slash == EMBED_NULL) || (dot > slash)))
            ? (embed_word)(dot - name)
            : EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    {
        VerbaLinea buffer_line = mmgr_line_over(put, room);
        mmgr_line_put_max(&buffer_line, name, (embed_word)((int)length));
        mmgr_line_put(&buffer_line, extension);
        (void)mmgr_line_finish(&buffer_line);
    }
}
