// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// vendor.c: the vendor's instruction set for the part the cross reads for. The tables print each run as the vendor's
// disassembler prints it, and the known answers that the disassembler gave hold the tables to the part.
#include "../../../../../../includes/error_frame/error_note.h"
#include "../../../../../../includes/platform/platform.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_atomic.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"
#include "msq_internal.h"

#include "../tables/read.h"

// the variants of each class of the tables that the known answers encode
#define MSQ_KNOWN_VARIANTS 4u

// the encodings of the known answers that the vendor reads as one frame
#define MSQ_KNOWN_FRAME 64u

// the bound of the text of an answer, and of a line that the tables print
#define MSQ_KNOWN_TEXT 240u

// the bytes of a line of the known answers: two encodings of 16 hex digits, two spaces, the answer and its end
#define MSQ_KNOWN_LINE (16u + 1u + 16u + 1u + MSQ_KNOWN_TEXT + 1u)

// the first ident of a reader of the capture. It is past the idents of the readers of the cross. Thus the trace names
// no blob twice
#define MSQ_KNOWN_READER 65536u

// the column where the vendor starts the operation of a line with no guard
#define MSQ_OPERATION_COLUMN 19u

// the instruction set of the vendor for the part, read once for each process. It is empty where the tables pass did
// not pull the tables of the part
static TablesSet s_tables;

static int s_tables_state;

// an encoding of the known answers, its low word and its high word in the order of the raw run
typedef struct
{
    unsigned long long low;
    unsigned long long high;
} MsqEncoding;

// What the cross reads from the line of an instruction: its guard and its operation. Then the highest register that it
// reaches, the registers that it writes, and whether it addresses memory or transfers control. Then the registers that
// address memory, and whether it is an EXIT with no guard
typedef struct
{
    char guard[16];
    char operation[48];
    int found;
    unsigned long long reached;
    MsqRegisters written;
    int memory;
    int control;
    MsqRegisters addressed;
    int ended;
} MsqFacts;

// the note of the cross that the tables of the part refuse it, for `why`. The encoding and the two lines follow
// where the caller gives them
static void msq_known_noted(const char *why, const MsqEncoding *encoding, const char *vendor, const char *tables)
{
    EngineNote engine_note;
    engine_note_begun(&engine_note);
    mmgr_line_put(&engine_note.line, "orior_measuring_stick_query: the tables of the part refuse the cross: ");
    mmgr_line_put(&engine_note.line, why);
    if (encoding != NULL)
    {
        mmgr_line_put(&engine_note.line, " at ");
        mmgr_line_hex(&engine_note.line, encoding->low, 16u);
        mmgr_line_ch(&engine_note.line, ' ');
        mmgr_line_hex(&engine_note.line, encoding->high, 16u);
    }
    if (vendor != NULL)
    {
        mmgr_line_put(&engine_note.line, ", the vendor `");
        mmgr_line_put(&engine_note.line, vendor);
        mmgr_line_put(&engine_note.line, "`, the tables `");
        mmgr_line_put(&engine_note.line, tables);
        mmgr_line_ch(&engine_note.line, '`');
    }
    mmgr_line_ch(&engine_note.line, '\n');
    engine_note_written(&engine_note);
}

// the path of the file `<part><suffix>` in the folder of the tables. The architecture names the part, with `SM86` the
// part `sm_86`. The return is 1, or 0 where the run gives no path for it
static int msq_tables_path(const char *suffix, char *path, size_t room)
{
    char part[32] = "";
    size_t length = 0u;
    for (const char *at = s_architecture; (*at != '\0') && (length < (sizeof(part) - 2u)); at += 1)
    {
        // Explicit cast reads the byte as its code point
        const char c = (char)EMBED_CALL(ascii.lower, AsciiCfg, .byte = (embed_u8)*at);
        // the part's name puts an underscore between its characters and its digits
        // Explicit cast reads the byte as its code point
        if ((length != 0u) && EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_NUM, .byte = (embed_u8)c) &&
            !EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_NUM, .byte = (embed_u8)part[length - 1u]))
        {
            part[length] = '_';
            length += 1u;
        }
        part[length] = c;
        length += 1u;
        part[length] = '\0';
    }
    char named[256];
    VerbaLinea buffer_line = mmgr_line_over(named, sizeof(named));
    mmgr_line_put(&buffer_line, "build/vendor/nvidia/tables/");
    mmgr_line_put(&buffer_line, part);
    mmgr_line_put(&buffer_line, suffix);
    // the name is a path from the top of the tree, and the run reads a file at the path under its top
    return (mmgr_line_finish(&buffer_line) != 0u) && qry_member_top_path(named, path, room);
}

static int msq_encoding_order(const void *left, const void *right)
{
    const MsqEncoding *const one = (const MsqEncoding *)left;
    const MsqEncoding *const other = (const MsqEncoding *)right;
    if (one->high != other->high)
    {
        return (one->high < other->high) ? -1 : 1;
    }
    return (one->low < other->low) ? -1 : ((one->low > other->low) ? 1 : 0);
}

// The encodings of the known answers into `known`, which has room for MSQ_KNOWN_VARIANTS for each class of the tables.
// The tables give each its encoding (tables_known_answer_encoded). The call sorts them once and keeps each one time.
// The return is their count, or 0 where the system gives no memory for the sort
static size_t msq_known_built(MsqEncoding *known)
{
    size_t count = 0u;
    for (unsigned int place = 0u; place < s_tables.count; place += 1u)
    {
        for (unsigned int variant = 0u; variant < MSQ_KNOWN_VARIANTS; variant += 1u)
        {
            if (tables_known_answer_encoded(&s_tables, place, variant, &known[count].low, &known[count].high) != 0)
            {
                count += 1u;
            }
        }
    }
    if (count < 2u)
    {
        return count;
    }
    void *const spare = platform_cell_taken((unsigned long long)count * sizeof(MsqEncoding),
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (spare == NULL)
    {
        return 0u;
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = known, .bytes = sizeof(MsqEncoding), .scratch = spare,
                     .count = count, .order = msq_encoding_order);
    platform_cell_released(spare, platform_place_g_program_owner);
    size_t kept = 1u;
    for (size_t at = 1u; at < count; at += 1u)
    {
        if (msq_encoding_order(&known[at], &known[kept - 1u]) != 0)
        {
            known[kept] = known[at];
            kept += 1u;
        }
    }
    return kept;
}

// The value of the `digits` hex digits at `text` into `value`. The return is 1, or 0 where a byte is no hex digit
static int msq_hex_read(const char *text, size_t digits, unsigned long long *value)
{
    *value = 0ULL;
    for (size_t at = 0u; at < digits; at += 1u)
    {
        const char c = text[at];
        // Explicit cast reads the byte as its code point
        const int number = EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_NUM, .byte = (embed_u8)c);
        if (!number && ((c < 'a') || (c > 'f')))
        {
            return 0;
        }
        *value = (*value << 4u) | (unsigned long long)(number ? (c - '0') : (c - 'a' + 10));
    }
    return 1;
}

// One line of the known answers at `*at` of `text` of `size` bytes, read into `encoding` and `answer`. The call moves
// `*at` past it. The return is 1, 0 at the end of the text, and -1 where the line does not read or its answer passes
// MSQ_KNOWN_TEXT
static int msq_known_line(const unsigned char *text, size_t size, size_t *at, MsqEncoding *encoding, char *answer)
{
    if (*at >= size)
    {
        return 0;
    }
    const char *const line = (const char *)text + *at;
    const char *const end =
        (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = line, .bytes = size - *at, .val = '\n');
    // Explicit cast reads the distance to the end of the line as a count of bytes
    const size_t length = (end != NULL) ? (size_t)(end - line) : (size - *at);
    *at += length + 1u;
    const size_t answer_length = (length > 34u) ? (length - 34u) : 0u;
    if ((answer_length == 0u) || (answer_length >= MSQ_KNOWN_TEXT) || (line[16] != ' ') || (line[33] != ' ') ||
        !msq_hex_read(line, 16u, &encoding->low) || !msq_hex_read(line + 17, 16u, &encoding->high))
    {
        return -1;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = answer, .src = line + 34, .bytes = answer_length);
    answer[answer_length] = '\0';
    return 1;
}

// the facts of the instruction `raw`, its line as printed with its guard and without its end `;`
static void msq_facts_read(const char *raw, MsqFacts *facts)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = facts, .bytes = sizeof(*facts), .val = 0);
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = raw, .cap = MSQ_KNOWN_TEXT);
    const size_t guard = msq_guard_length(raw, length);
    const size_t guard_word =
        EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = raw,
                   .cap = (guard < sizeof(facts->guard)) ? guard : (sizeof(facts->guard) - 1u), .other = MSQ_SPACES);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = facts->guard, .src = raw, .bytes = guard_word);
    const char *const body = raw + guard;
    const size_t operation = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = body,
                                        .cap = sizeof(facts->operation) - 1u, .other = MSQ_SPACES ".");
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = facts->operation, .src = body, .bytes = operation);
    facts->found = msq_register_reached(body, 1u, &facts->reached);
    msq_registers_written(body, &facts->written);
    facts->memory = msq_memory(body);
    facts->control = msq_control_read(body);
    facts->ended = msq_addresses_added(raw, &facts->addressed);
}

// 1 where the cross reads the same facts from the two lines
static int msq_facts_same(const char *vendor, const char *tables)
{
    MsqFacts one;
    MsqFacts other;
    msq_facts_read(vendor, &one);
    msq_facts_read(tables, &other);
    return (EMBED_CALL(memor.cmp, MemoriaCfg, .src = one.guard, .other = other.guard, .bytes = sizeof(one.guard)) ==
            0) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = one.operation, .other = other.operation,
                       .bytes = sizeof(one.operation)) == 0) &&
           (one.found == other.found) && (one.reached == other.reached) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &one.written, .other = &other.written,
                       .bytes = sizeof(one.written)) == 0) &&
           (one.memory == other.memory) && (one.control == other.control) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &one.addressed, .other = &other.addressed,
                       .bytes = sizeof(one.addressed)) == 0) &&
           (one.ended == other.ended);
}

// 1 where the known answers in `text` of `size` bytes hold the `count` encodings at `known`, in the same order, and no
// other. Else 0
static int msq_known_covers(const unsigned char *text, size_t size, const MsqEncoding *known, size_t count)
{
    char answer[MSQ_KNOWN_TEXT];
    size_t at = 0u;
    size_t read = 0u;
    MsqEncoding encoding;
    int line = msq_known_line(text, size, &at, &encoding, answer);
    while (line > 0)
    {
        if ((read >= count) || (msq_encoding_order(&encoding, &known[read]) != 0))
        {
            return 0;
        }
        read += 1u;
        line = msq_known_line(text, size, &at, &encoding, answer);
    }
    return (line == 0) && (read == count);
}

// The answer of the vendor for the encoding at `offset` of the frame `frame`, the vendor's reading of it, put on
// `line`. It is `illegal` where the vendor stopped at it, the text of its line where the vendor printed one, and else
// `silent`. `*cursor` walks the lines of the frame's listing in their order. The return is 1, or 0 where the text
// passes MSQ_KNOWN_TEXT
static int msq_known_answer_put(VerbaLinea *line, const MsqFrame *frame, unsigned long long offset, size_t *cursor)
{
    for (size_t at = 0u; at < frame->illegal_count; at += 1u)
    {
        if (frame->illegal[at] == offset)
        {
            mmgr_line_put(line, "illegal");
            return 1;
        }
    }
    while ((*cursor < frame->listing.count) && (frame->listing.lines[*cursor].offset < offset))
    {
        *cursor += 1u;
    }
    if ((*cursor >= frame->listing.count) || (frame->listing.lines[*cursor].offset != offset))
    {
        mmgr_line_put(line, "silent");
        return 1;
    }
    const char *const raw = frame->listing.lines[*cursor].raw;
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = raw, .cap = MSQ_KNOWN_TEXT);
    if (length >= MSQ_KNOWN_TEXT)
    {
        return 0;
    }
    mmgr_line_put_n(line, raw, length);
    return 1;
}

// The known answers of the `count` encodings at `known`, read by the vendor's disassembler into `text` of `room`
// bytes. A pool of readers reads them as frames of MSQ_KNOWN_FRAME encodings (msq_frame_read), and the call files
// them where `path` names. The return is the bytes of the text, or 0 where the vendor could not read them
static size_t msq_known_captured(const MsqEncoding *known, size_t count, char *text, size_t room, const char *path)
{
    const size_t frames = (count + MSQ_KNOWN_FRAME - 1u) / MSQ_KNOWN_FRAME;
    MsqPiece *const pieces = (MsqPiece *)platform_cell_cleared(frames, sizeof(MsqPiece), platform_place_g_program_owner,
                                                               PLATFORM_TIER_TEMPORARY);
    size_t *const aside = (size_t *)platform_cell_cleared(frames, sizeof(size_t), platform_place_g_program_owner,
                                                          PLATFORM_TIER_TEMPORARY);
    MsqFrame *const read = (MsqFrame *)platform_cell_cleared(frames, sizeof(MsqFrame), platform_place_g_program_owner,
                                                             PLATFORM_TIER_TEMPORARY);
    MsqPool pool;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &pool, .bytes = sizeof(pool), .val = 0);
    int whole = (pieces != NULL) && (aside != NULL) && (read != NULL);
    for (size_t frame = 0u; whole && (frame < frames); frame += 1u)
    {
        const size_t first = frame * MSQ_KNOWN_FRAME;
        const size_t encodings = ((count - first) < MSQ_KNOWN_FRAME) ? (count - first) : MSQ_KNOWN_FRAME;
        pieces[frame].type = MSQ_PIECE_FRAME;
        pieces[frame].index = frame;
        // Explicit cast reads the encodings as the raw run that they are, a low word then a high word each
        pieces[frame].bytes = (MsqBytes){(const unsigned char *)&known[first], encodings * sizeof(MsqEncoding)};
        pieces[frame].state = MSQ_PIECE_UNREAD;
        aside[frame] = frame;
    }
    if (whole)
    {
        pool.pieces = pieces;
        pool.aside = aside;
        pool.aside_count = frames;
        pool.output_room = msq_printed_room(MSQ_KNOWN_FRAME * sizeof(MsqEncoding));
        pool.vendor = 1;
        pool.frame_read = read;
        EMBED_CALL(embed_atomic_u32_store, EmbedAtomicU32StoreCfg, &pool.readers, MSQ_KNOWN_READER);
        whole = msq_pool_ran(&pool);
        if (!whole)
        {
            msq_known_noted((pool.why != NULL) ? pool.why : "the vendor could not read the known answers", NULL, NULL,
                            NULL);
        }
    }
    VerbaLinea line = mmgr_line_over(text, room);
    for (size_t frame = 0u; whole && (frame < frames); frame += 1u)
    {
        whole = read[frame].readable;
        if (!whole)
        {
            msq_known_noted("the vendor stopped in a frame of the known answers at no instruction that it named",
                            &known[frame * MSQ_KNOWN_FRAME], NULL, NULL);
        }
        size_t cursor = 0u;
        const size_t first = frame * MSQ_KNOWN_FRAME;
        for (size_t at = first; whole && (at < count) && (at < (first + MSQ_KNOWN_FRAME)); at += 1u)
        {
            mmgr_line_hex(&line, known[at].low, 16u);
            mmgr_line_ch(&line, ' ');
            mmgr_line_hex(&line, known[at].high, 16u);
            mmgr_line_ch(&line, ' ');
            whole = msq_known_answer_put(&line, &read[frame], (unsigned long long)(at - first) * sizeof(MsqEncoding),
                                         &cursor);
            mmgr_line_ch(&line, '\n');
            if (!whole)
            {
                msq_known_noted("a line of the vendor passes the bound of a known answer", &known[at], NULL, NULL);
            }
        }
    }
    for (size_t frame = 0u; (read != NULL) && (frame < frames); frame += 1u)
    {
        msq_frame_free(&read[frame]);
    }
    platform_cell_released(read, platform_place_g_program_owner);
    platform_cell_released(aside, platform_place_g_program_owner);
    platform_cell_released(pieces, platform_place_g_program_owner);
    const size_t size = mmgr_line_finish(&line);
    if (!whole || (size == 0u))
    {
        return 0u;
    }
    if (qry_member_written(path, text, size) == 0ULL)
    {
        msq_known_noted("the run did not file the known answers", NULL, NULL, NULL);
        return 0u;
    }
    return size;
}

// The known answers in `text` of `size` bytes, each against what the tables print for its encoding. The answer
// and the print are the same kind: a line, no line or a stop. The cross reads the same facts from two lines
// (msq_facts_same). The return is 1, or 0 with a note at the first answer that the tables do not give
static int msq_known_held(const unsigned char *text, size_t size)
{
    char answer[MSQ_KNOWN_TEXT];
    char printed[MSQ_KNOWN_TEXT];
    size_t at = 0u;
    MsqEncoding encoding;
    int line = msq_known_line(text, size, &at, &encoding, answer);
    while (line > 0)
    {
        const TablesPrinted kind =
            tables_encoding_printed(&s_tables, encoding.low, encoding.high, printed, sizeof(printed));
        const int illegal = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = answer, .cap = sizeof(answer),
                                       .other = "illegal", .ci = EMBED_FALSE);
        const int silent = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = answer, .cap = sizeof(answer),
                                      .other = "silent", .ci = EMBED_FALSE);
        const char *const given = (kind == TABLES_PRINTED_ILLEGAL)  ? "illegal"
                                  : (kind == TABLES_PRINTED_SILENT) ? "silent"
                                  : (kind == TABLES_PRINTED_PAST)   ? "past the bound of a line"
                                                                    : printed;
        const int same = illegal  ? (kind == TABLES_PRINTED_ILLEGAL)
                         : silent ? (kind == TABLES_PRINTED_SILENT)
                                  : ((kind == TABLES_PRINTED_TEXT) && msq_facts_same(answer, printed));
        if (!same)
        {
            msq_known_noted("the tables do not give the known answer of the vendor", &encoding, answer, given);
            return 0;
        }
        line = msq_known_line(text, size, &at, &encoding, answer);
    }
    if (line < 0)
    {
        msq_known_noted("a line of the known answers does not read", NULL, NULL, NULL);
        return 0;
    }
    return 1;
}

// The tables against the known answers. The tables give the encodings, MSQ_KNOWN_VARIANTS for each class. The
// answers are the vendor's, kept in `<part>_known.txt` beside the tables. Where that file is absent, or holds other
// encodings, the vendor's disassembler reads them again and the run files them. Every cell goes back before the
// return. The return is 1 where the tables give every answer, and else 0 with a note
static int msq_known_checked(void)
{
    char path[512];
    if (!msq_tables_path("_known.txt", path, sizeof(path)))
    {
        msq_known_noted("the run gives no path for the known answers", NULL, NULL, NULL);
        return 0;
    }
    const size_t bound = (size_t)s_tables.count * MSQ_KNOWN_VARIANTS;
    MsqEncoding *const known = (MsqEncoding *)platform_cell_taken(
        (unsigned long long)bound * sizeof(MsqEncoding), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const size_t count = (known != NULL) ? msq_known_built(known) : 0u;
    if (count == 0u)
    {
        platform_cell_released(known, platform_place_g_program_owner);
        msq_known_noted("the tables give no known answer, or the system gave no memory", NULL, NULL, NULL);
        return 0;
    }
    const unsigned char *filed = NULL;
    unsigned long long filed_size = 0ULL;
    int held = 0;
    if (qry_member_file_blob(path, &filed, &filed_size) && msq_known_covers(filed, (size_t)filed_size, known, count))
    {
        held = msq_known_held(filed, (size_t)filed_size);
    }
    else
    {
        const size_t room = count * MSQ_KNOWN_LINE;
        char *const text = (char *)platform_cell_taken(room, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        const size_t size = (text != NULL) ? msq_known_captured(known, count, text, room, path) : 0u;
        // Explicit cast reads the text as the bytes it is
        held = (size != 0u) && msq_known_held((const unsigned char *)text, size);
        platform_cell_released(text, platform_place_g_program_owner);
    }
    platform_cell_released(known, platform_place_g_program_owner);
    return held;
}

// The instruction set of the vendor for the part that the cross reads for. The call reads it from the run where the
// run holds it, and else from the tables that the tables pass pulled. Then it holds the tables to the known answers of
// the vendor (msq_known_checked). The return is 1 where the tables read and hold. It is 0 where the tables pass did not
// pull the tables, they do not read, or they do not hold
int msq_tables_read(void)
{
    if (s_tables_state != 0)
    {
        return s_tables_state > 0;
    }
    s_tables_state = -1;
    char path[512];
    const unsigned char *text = NULL;
    unsigned long long size = 0ULL;
    if (!msq_tables_path("_instructions.txt", path, sizeof(path)) || !qry_member_file_blob(path, &text, &size))
    {
        msq_known_noted("the tables pass did not pull them", NULL, NULL, NULL);
        return 0;
    }
    if (!tables_set_read(&s_tables, text, (size_t)size) || (s_tables.count == 0u))
    {
        msq_known_noted("they do not read", NULL, NULL, NULL);
        return 0;
    }
    s_tables_state = msq_known_checked() ? 1 : -1;
    return s_tables_state > 0;
}

// the instruction set of the part, which msq_tables_read reads
const struct TablesSetTag *msq_tables(void)
{
    return &s_tables;
}

// 1 where a class of the instruction set of the vendor reads every instruction of `piece`, where its opcode field holds
// the opcode of the class. Then the disassembler reads each, and stops at none
int msq_vendor_reads(const MsqBytes *piece)
{
    for (unsigned long long at = 0ULL; (at + 16ULL) <= piece->size; at += 16ULL)
    {
        unsigned long long low = 0ULL;
        unsigned long long high = 0ULL;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &low, .src = piece->bytes + at, .bytes = 8u);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &high, .src = piece->bytes + at + 8u, .bytes = 8u);
        if (tables_class_of(&s_tables, low, high) == NULL)
        {
            return 0;
        }
    }
    return 1;
}

// The `count` runs at `runs` printed by the tables into the output of `reader`, as the vendor's disassembler prints
// them as one raw run. Each instruction is a line: its offset in a comment, spaces to the column of its operation, its
// text and ` ;`. A silent one prints no line. The print stops at the first illegal one, with the text of the vendor's
// stop and its address in place of the lines. The return is 0 where the run reads clean, 1 where it stops, and -1
// where a run is not whole instructions or the output has no room
int msq_tables_printed(MsqReader *reader, const MsqBytes *runs, size_t count)
{
    static const char s_spaces[] = "                   ";
    const unsigned long long began = msq_now();
    VerbaLinea line = mmgr_line_over(reader->output, (size_t)reader->output_room);
    unsigned long long offset = 0ULL;
    int status = 0;
    for (size_t run = 0u; (status == 0) && (run < count); run += 1u)
    {
        status = ((runs[run].size % 16ULL) == 0ULL) ? 0 : -1;
        for (unsigned long long at = 0ULL; (status == 0) && (at < runs[run].size); at += 16ULL)
        {
            unsigned long long low = 0ULL;
            unsigned long long high = 0ULL;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &low, .src = runs[run].bytes + at, .bytes = 8u);
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &high, .src = runs[run].bytes + at + 8u, .bytes = 8u);
            char text[MSQ_KNOWN_TEXT];
            const TablesPrinted printed = tables_encoding_printed(&s_tables, low, high, text, sizeof(text));
            if (printed == TABLES_PRINTED_PAST)
            {
                status = -1;
            }
            else if (printed == TABLES_PRINTED_ILLEGAL)
            {
                // the stop replaces the listing, as the vendor prints no line of a run that it stops in
                line = mmgr_line_over(reader->output, (size_t)reader->output_room);
                mmgr_line_put(&line, "Illegal instruction found at address 0x");
                mmgr_line_hex(&line, offset, 8u);
                mmgr_line_ch(&line, '\n');
                status = 1;
            }
            else if (printed == TABLES_PRINTED_TEXT)
            {
                const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = sizeof(text));
                // the vendor puts a guard before the column of the operation, with a space at the least
                const size_t guard = msq_guard_length(text, length);
                mmgr_line_put(&line, "        /*");
                mmgr_line_hex(&line, offset, 4u);
                mmgr_line_put(&line, "*/");
                mmgr_line_put_n(&line, s_spaces, (guard < MSQ_OPERATION_COLUMN) ? (MSQ_OPERATION_COLUMN - guard) : 1u);
                mmgr_line_put_n(&line, text, length);
                mmgr_line_put(&line, " ;\n");
            }
            offset += 16ULL;
        }
    }
    const size_t size = mmgr_line_finish(&line);
    EMBED_CALL(embed_atomic_u64_fetch_add, EmbedAtomicU64FetchAddCfg, &s_vendor_nanoseconds, msq_now() - began);
    if ((status < 0) || ((size == 0u) && !mmgr_line_ok(&line)))
    {
        return -1;
    }
    reader->output_size = size;
    return status;
}
