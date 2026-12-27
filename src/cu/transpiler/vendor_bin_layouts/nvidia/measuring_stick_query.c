// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// measuring_stick_query.c: the questions of the query, read as the own disassembler of the vendor reads them. The input
// is the object that the carrier popped out under --diff-output-against-vendor. The gate passed some questions that it
// must block before a series reaches the part. Such a question has a probe instruction that the vendor reads as one of
// these:
//   - an illegal instruction;
//   - a control transfer that the operation key of our gate could not see;
//   - an instruction that names a register at or past the count that its kernel allots;
//   - an instruction that writes a register that the code after the probe addresses memory through;
//   - an access to memory of its own.
//
// Our gate judges by operation key and by the fields that a form learned. It cannot know that a whole encoding is
// illegal while it did not learn the operation that the encoding probes. It also cannot know where a register sits in a
// form whose fields it did not query. The reader of the vendor prints both.
//
// A register past the count faults the part at once, with an out-of-range register warp exception. A run of them takes
// the display and the machine down. A probe that overwrites an address that the kernel stores through faults the part
// with an illegal address. So does a probe that reads or writes memory through registers that hold no address from the
// question. Nothing here runs on the part.
//
//     orior_measuring_stick_query <question list> <nvdisasm> <architecture> <report> <gated> [<refusals> [<read>]]
//
// Every name but that of the disassembler is a blob of the run, in the .qry that QRY names (qry_member.h). The blobs
// are the list, the code of each question, and the code that the carrier popped for it as `<answers stem>.code`.
// The list has one question to a line as `<code> <registers> <cases> <answers> <probe> [<launches> <case bytes>
// <record bytes>]` (run_channel.h).
// The popped code is the code of the question as the part would get it, after the safety word of the carrier.
//
// The tables of the vendor for the part print each raw run of encodings as the disassembler prints it (nvdisasm
// --binary <architecture>). The disassembler runs only to capture the known answers (measuring_stick_query.c). The
// tables give a line for each instruction, and no line for one that the vendor keeps silent. They stop at the first
// that the vendor calls illegal.
//
// Before the first reading, the program holds the tables to the known answers of the vendor for the part. It refuses
// to read where they do not hold. Everything that a run prints is a blob of the run.
//
// The program reads each distinct encoding of a probe instruction once. It reads them in as many runs as the host has
// processors, each on its own reader thread, with the frames and tails. The vendor stops at the first instruction that
// it calls illegal and names its address. The program then puts that probe to a NOP and reads the run again. A long run
// reads in two parts, to the stop and past it. This continues until every run
// reads clean, and a clean run gives the operation of every legal probe at once.
//
// A stop that names no address splits the run in two, down to the one probe that it stops at (frames.c,
// msq_range_read). For each probe that the vendor reads whole, the program checks every register that it names against
// the `<registers>` of the question, with RZ aside. A register read as a pair (.64, .WIDE) reaches its second word, and
// one of .128 its fourth. The program reads the code past each probe to its first EXIT with no guard, every distinct
// one together as one raw run. It finds the registers that its memory operands read an address from. The gate blocks a
// probe that writes one of them, and a probe with a memory operand of its own.
//
// The program also reads each distinct frame of a question once and whole. That is its code with its probe put to a
// NOP, or its whole code where it holds no probe. It puts each instruction of it that the vendor calls
// illegal to a NOP, and reads the frame again. The gate blocks each such instruction, and each that the vendor reads
// with a register at or past the `<registers>` of the question. The gate blocks a whole code where it blocks any
// instruction of it (cubin_safe.c). A frame that the vendor stops in at no instruction that it names blocks its
// questions by no encoding.
//
// The report, passed as `<report>`, lists every blocked question. `<gated>` is the feedback that the carrier reads
// (--gated), with a line `<low> <high>` for each blocked encoding. The carrier blocks every code that holds it from the
// part.
//
// `<refusals>`, where the caller gives it, is the feedback that the teacher reads before the carry of the round
// (run_channel.h). It has a line `<answers stem> <registers> <why>` for each refusal. `<registers>` is the count of
// registers that clears a refusal for a register past the count that its kernel allots, at max MSQ_ALLOTTED_MAX. It is
// 0 where no count clears it.
//
// The vendor names no operation, and nothing that it reports enters a form. The gated list is only the exact words not
// to query. A count that clears a refusal changes how the program puts a question, and not what the question requires.
//
// The exit is 1 where the gate blocks any question. It is 2 where the program did not reach a blob, a tool or the run.
// It is also 2 where it read a frame at no stop that the vendor named. In each case the round does not carry
#include "../../../../../includes/base/error_frame/error_note.h"
#include "../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../../../includes/platform/platform.h"
#include "../../../../../includes/text/parsers/line_read.h"
#include "../../lstar/interface/interface.h"
#include "measuring_stick_query/msq_internal.h"
#include "tables/read.h"

#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_atomic.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"

static unsigned long long msq_now(void);
static unsigned long long msq_printed_room(unsigned long long bytes);
static int msq_tables_printed(MsqReader *reader, const MsqBytes *runs, embed_word count);
static int msq_space(char c);
static embed_word msq_guard_length(const char *text, embed_word length);
static int msq_tables_read(void);
static int msq_vendor_reads(const MsqBytes *piece);

static QryShared *s_run = EMBED_NULL;

static const char *s_nvdisasm = EMBED_NULL;

static const char *s_architecture = EMBED_NULL;

// the time that the readings spent to give their runs to the streams of the writer, and the time that the vendor took
// over them. The cross sums each over every reader, as its account of where its time went
static embed_atomic_u64 s_streamed_nanoseconds;

static embed_atomic_u64 s_vendor_nanoseconds;

int program_main(int count, char **words)
{
    if ((count < 6) || (count > 8))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "orior_measuring_stick_query <question list> <nvdisasm> <architecture> "
                                             "<report> <gated> [<refusals>[<read>]]");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    const char *const list_name = words[1];
    s_nvdisasm = words[2];
    s_architecture = words[3];
    const char *const report_name = words[4];
    const char *const gated_name = words[5];
    const char *const gated_list_name = (count >= 7) ? words[6] : EMBED_NULL;
    const char *const read_name = (count == 8) ? words[7] : EMBED_NULL;
    s_run = qry_member_run();
    if (s_run == EMBED_NULL)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "orior_measuring_stick_query: no query writer runs: ");
            mmgr_line_put(&engine_note.line, QRY_ENVIRONMENT);
            mmgr_line_put(&engine_note.line, " names no .qry a writer has open");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    // The tables of the part print every run. They do so only where they give each known answer as the vendor does
    // (measuring_stick_query.c), and the call notes why where they do not
    if (!msq_tables_read())
    {
        return 2;
    }
    const unsigned char *list = EMBED_NULL;
    unsigned long long list_size = 0ULL;
    if (!qry_member_blob(list_name, &list, &list_size, EMBED_NULL))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "orior_measuring_stick_query: the run's buffer contains no ");
            mmgr_line_put(&engine_note.line, list_name);
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    // the program reads a question with a probe by its probe instruction, among those of every other question. It reads
    // one with no probe, the own question of the kernel, whole, once for each code
    embed_word question_count = 0u;
    MsqQuestion *const questions = msq_questions_read(list, list_size, &question_count);
    if (questions == EMBED_NULL)
    {
        return 2;
    }
    // the distinct probe encodings, whole codes, codes before and past a probe, and frames, each read once. The frame
    // of a slotted question is the code before its probe, a NOP, and the code past it, as the two searches find them
    MsqDistinct place_words;
    MsqDistinct whole_codes;
    MsqDistinct tails;
    MsqDistinct prefixes;
    MsqDistinct pieces;
    // each table of the query ends with this call: cells of the temporary tier
    embed_word *const piece_of = (embed_word *)platform_cell_cleared(
        question_count + 1u, EMBED_SIZEOF(embed_word), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (!msq_distinct_made(&place_words, question_count) || !msq_distinct_made(&whole_codes, question_count) ||
        !msq_distinct_made(&tails, question_count) || !msq_distinct_made(&prefixes, question_count) ||
        !msq_distinct_made(&pieces, question_count) || (piece_of == EMBED_NULL))
    {
        return 2;
    }
    for (embed_word place = 0u; place < question_count; place += 1u)
    {
        MsqQuestion *const question = &questions[place];
        if (question->placed)
        {
            const MsqBytes word = {question->word, 16ULL};
            msq_distinct_put(&place_words, &word, &question->word_index);
            const MsqBytes tail = {question->code.bytes + ((question->place + 1ULL) * 16ULL),
                                   question->code.size - ((question->place + 1ULL) * 16ULL)};
            msq_distinct_put(&tails, &tail, &question->tail_index);
            const MsqBytes prefix = {question->code.bytes, question->place * 16ULL};
            msq_distinct_put(&prefixes, &prefix, &question->prefix_index);
        }
        else
        {
            msq_distinct_put(&whole_codes, &question->code, &question->whole_index);
        }
    }
    if (!msq_distinct_sorted(&place_words) || !msq_distinct_sorted(&tails) || !msq_distinct_sorted(&prefixes) ||
        !msq_distinct_sorted(&whole_codes))
    {
        return 2;
    }
    // a frame is the pair of the distinct code before its probe and the distinct code past it
    for (embed_word place = 0u; place < question_count; place += 1u)
    {
        MsqQuestion *const question = &questions[place];
        if (question->placed)
        {
            question->piece_key[0] = question->prefix_index;
            question->piece_key[1] = question->tail_index;
            const MsqBytes key = {(const unsigned char *)question->piece_key, EMBED_SIZEOF(question->piece_key)};
            msq_distinct_put(&pieces, &key, &question->piece_index);
        }
    }
    if (!msq_distinct_sorted(&pieces))
    {
        return 2;
    }
    // the question a frame is first found by gives its bytes, the last one that the walk back from the end meets
    for (embed_word place = question_count; place > 0u; place -= 1u)
    {
        if (questions[place - 1u].placed)
        {
            piece_of[questions[place - 1u].piece_index] = place - 1u;
        }
    }
    // The reads of the distinct probe encodings, and every frame read whole. A question with no probe has its whole
    // code as its frame. A slotted one has the code before its probe, a NOP and the code past it. The code past a probe
    // is the same in every question of one kernel. The program reads the encodings, the frames and the tails together
    // as one accumulated run at one start of the vendor (msq_accumulated_read). It sets aside a piece that the vendor
    // stops at, and reads it alone
    MsqReading *const readings = (MsqReading *)platform_cell_cleared(
        place_words.count + 1u, EMBED_SIZEOF(MsqReading), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    MsqFrame *const whole_frames = (MsqFrame *)platform_cell_cleared(
        whole_codes.count + 1u, EMBED_SIZEOF(MsqFrame), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    MsqFrame *const piece_frames = (MsqFrame *)platform_cell_cleared(
        pieces.count + 1u, EMBED_SIZEOF(MsqFrame), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    MsqRegisters *const addressed = (MsqRegisters *)platform_cell_cleared(
        tails.count + 1u, EMBED_SIZEOF(MsqRegisters), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const embed_word frame_count = whole_codes.count + pieces.count;
    MsqBytes *const framed = (MsqBytes *)platform_cell_cleared(frame_count + 1u, EMBED_SIZEOF(MsqBytes),
                                                               platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    MsqFrame *const frame_read = (MsqFrame *)platform_cell_cleared(
        frame_count + 1u, EMBED_SIZEOF(MsqFrame), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned char **const piece_bytes = (unsigned char **)platform_cell_cleared(
        pieces.count + 1u, EMBED_SIZEOF(unsigned char *), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    // every take of the call met: the copies of the frames at the end need it, whatever else stops the run
    const int met = (readings != EMBED_NULL) && (whole_frames != EMBED_NULL) && (piece_frames != EMBED_NULL) &&
                    (addressed != EMBED_NULL) && (framed != EMBED_NULL) && (frame_read != EMBED_NULL) &&
                    (piece_bytes != EMBED_NULL);
    int whole = met;
    for (embed_word code = 0u; whole && (code < whole_codes.count); code += 1u)
    {
        framed[code] = whole_codes.items[code];
    }
    for (embed_word piece = 0u; whole && (piece < pieces.count); piece += 1u)
    {
        const MsqQuestion *const first = &questions[piece_of[piece]];
        const MsqBytes *const prefix = &prefixes.items[first->prefix_index];
        const MsqBytes *const tail = &tails.items[first->tail_index];
        // The prefix, the NOP and the tail, their sum counted first and taken once. The piece's bytes go back before
        // this call returns: a cell of the temporary tier. A code is at max a container's, which an embed_word counts
        const embed_word joined_size = (embed_word)prefix->size + EMBED_SIZEOF(s_nop) + (embed_word)tail->size;
        piece_bytes[piece] =
            (unsigned char *)platform_cell_taken(joined_size, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        whole = piece_bytes[piece] != EMBED_NULL;
        if (whole)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = piece_bytes[piece], .src = prefix->bytes,
                       .bytes = (embed_word)prefix->size);
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = piece_bytes[piece] + prefix->size, .src = s_nop,
                       .bytes = EMBED_SIZEOF(s_nop));
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = piece_bytes[piece] + prefix->size + EMBED_SIZEOF(s_nop),
                       .src = tail->bytes, .bytes = (embed_word)tail->size);
        }
        framed[whole_codes.count + piece].bytes = piece_bytes[piece];
        framed[whole_codes.count + piece].size = (unsigned long long)joined_size;
    }
    // every piece in one accumulated run, read at one start: the distinct probe encodings, then the frames, then the
    // distinct tails. The program sets aside a piece that the vendor stops at, and reads the run again without it until
    // it reads clean
    const embed_word piece_count = place_words.count + frame_count + tails.count;
    MsqPiece *const run_pieces = (MsqPiece *)platform_cell_cleared(
        piece_count + 1u, EMBED_SIZEOF(MsqPiece), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    embed_word *const aside = (embed_word *)platform_cell_cleared(
        piece_count + 1u, EMBED_SIZEOF(embed_word), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    whole = whole && (run_pieces != EMBED_NULL) && (aside != EMBED_NULL);
    embed_word placed = 0u;
    for (embed_word word = 0u; whole && (word < place_words.count); word += 1u)
    {
        run_pieces[placed] = (MsqPiece){MSQ_PIECE_WORD, word, place_words.items[word], 0ULL, MSQ_PIECE_READ};
        placed += 1u;
    }
    for (embed_word frame = 0u; whole && (frame < frame_count); frame += 1u)
    {
        run_pieces[placed] = (MsqPiece){MSQ_PIECE_FRAME, frame, framed[frame], 0ULL, MSQ_PIECE_READ};
        placed += 1u;
    }
    for (embed_word tail = 0u; whole && (tail < tails.count); tail += 1u)
    {
        run_pieces[placed] = (MsqPiece){MSQ_PIECE_TAIL, tail, tails.items[tail], 0ULL, MSQ_PIECE_READ};
        placed += 1u;
    }
    // the disassembler of the vendor stops at a piece with an instruction that its own instruction set reads as no
    // class. The program sets that piece aside before the run and reads it alone. Thus the run reads clean at one start
    for (embed_word piece = 0u; whole && msq_tables_read() && (piece < piece_count); piece += 1u)
    {
        run_pieces[piece].state = msq_vendor_reads(&run_pieces[piece].bytes) ? MSQ_PIECE_READ : MSQ_PIECE_UNREAD;
    }
    // the accumulated run's output room, the room for every piece that the run reads
    unsigned long long accumulated_bytes = 0ULL;
    for (embed_word piece = 0u; whole && (piece < piece_count); piece += 1u)
    {
        accumulated_bytes += (run_pieces[piece].state == MSQ_PIECE_READ) ? run_pieces[piece].bytes.size : 0ULL;
    }
    MsqReader reader;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &reader, .bytes = EMBED_SIZEOF(reader), .val = 0);
    reader.output_room = msq_printed_room(accumulated_bytes);
    // the output goes back before this call returns: a cell of the temporary tier
    reader.output = whole ? (char *)platform_cell_taken((embed_word)reader.output_room, platform_place_g_program_owner,
                                                        PLATFORM_TIER_TEMPORARY)
                          : EMBED_NULL;
    // the accumulated run's listing, which every reading and frame of it points into until the cross ends
    MsqListing accumulated;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &accumulated, .bytes = EMBED_SIZEOF(accumulated), .val = 0);
    whole =
        whole && (reader.output != EMBED_NULL) && msq_accumulated_read(&reader, run_pieces, piece_count, &accumulated);
    if (whole)
    {
        msq_pieces_cut(&accumulated, run_pieces, piece_count, readings, frame_read, addressed);
    }
    embed_word aside_count = 0u;
    unsigned long long largest_aside = 0ULL;
    for (embed_word piece = 0u; whole && (piece < piece_count); piece += 1u)
    {
        if (run_pieces[piece].state != MSQ_PIECE_READ)
        {
            aside[aside_count] = piece;
            aside_count += 1u;
            largest_aside =
                (run_pieces[piece].bytes.size > largest_aside) ? run_pieces[piece].bytes.size : largest_aside;
        }
    }
    // the pieces set aside, each read alone, on a reader thread for each up to the host's processors
    MsqPool pool;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &pool, .bytes = EMBED_SIZEOF(pool), .val = 0);
    pool.pieces = run_pieces;
    pool.aside = aside;
    pool.aside_count = aside_count;
    pool.output_room = msq_printed_room(largest_aside);
    pool.readings = readings;
    pool.frame_read = frame_read;
    pool.addressed = addressed;
    whole = whole && msq_pool_ran(&pool);
    const unsigned long long accumulated_calls = reader.calls;
    platform_cell_released(reader.output, platform_place_g_program_owner);
    platform_cell_released(run_pieces, platform_place_g_program_owner);
    platform_cell_released(aside, platform_place_g_program_owner);
    for (embed_word code = 0u; met && (code < whole_codes.count); code += 1u)
    {
        whole_frames[code] = frame_read[code];
    }
    // the bytes of each piece go back wherever the call took their list, and the call copies their frames where every
    // take met
    for (embed_word piece = 0u; (piece_bytes != EMBED_NULL) && (piece < pieces.count); piece += 1u)
    {
        if (met)
        {
            piece_frames[piece] = frame_read[whole_codes.count + piece];
        }
        platform_cell_released(piece_bytes[piece], platform_place_g_program_owner);
    }
    platform_cell_released(piece_bytes, platform_place_g_program_owner);
    platform_cell_released(framed, platform_place_g_program_owner);
    platform_cell_released(frame_read, platform_place_g_program_owner);
    if (!whole)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "orior_measuring_stick_query: a reading did not finish, or there was no "
                                             "memory: ");
            mmgr_line_put(&engine_note.line, (pool.why != EMBED_NULL) ? pool.why : "the work could not be queued");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    // the blocked questions, each with the reason, the gated list and the report passed to the run. The gate blocks a
    // question by its probe where the vendor reads the probe as below. It blocks it by its frame where the vendor calls
    // an instruction of it illegal. It also blocks it where the vendor reads an instruction with a register at or past
    // the count that its kernel allots. The gate blocks the encoding of each such instruction, and every code that
    // holds it. A frame that the vendor stopped in at no instruction that it named blocks its questions by no encoding,
    // and its round does not carry
    MsqVerdicts verdicts;
    platform_text_begun(&verdicts.gated, MSQ_VERDICT_TEXT_MAX, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    platform_text_begun(&verdicts.report, MSQ_VERDICT_TEXT_MAX, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    platform_text_begun(&verdicts.listed, MSQ_VERDICT_TEXT_MAX, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    platform_text_begun(&verdicts.read, MSQ_VERDICT_TEXT_MAX, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    embed_word gated_count = 0u;
    embed_word unread = 0u;
    msq_questions_judged(questions, question_count, piece_frames, whole_frames, readings, addressed, &verdicts,
                         &gated_count, &unread);
    const unsigned long long readings_count =
        accumulated_calls + EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &pool.calls);
    char head[256];
    VerbaLinea formed_line_1 = mmgr_line_over(head, EMBED_SIZEOF(head));
    mmgr_line_put(&formed_line_1, "questions read: ");
    mmgr_line_decimal(&formed_line_1, question_count, 1u);
    mmgr_line_put(&formed_line_1, " in ");
    mmgr_line_decimal(&formed_line_1, readings_count, 1u);
    mmgr_line_put(&formed_line_1, " readings; blocked from the part: ");
    mmgr_line_decimal(&formed_line_1, gated_count, 1u);
    mmgr_line_put(&formed_line_1, "\n");
    (void)mmgr_line_finish(&formed_line_1);
    const int head_length = (int)formed_line_1.at;
    // Each verdict text is movable: one copy of each, which its text holds until it ends. A text that passed its max
    // is no whole verdict, and the run files none of them
    const char *const gated_bytes = platform_text_bytes(&verdicts.gated);
    const char *const report_bytes = platform_text_bytes(&verdicts.report);
    const char *const listed_bytes = platform_text_bytes(&verdicts.listed);
    const char *const read_bytes = platform_text_bytes(&verdicts.read);
    const embed_word report_size = (embed_word)platform_text_size(&verdicts.report);
    // the head and the report, their sum counted first and taken once. The cell goes back before the call returns
    const embed_word whole_report_size = (embed_word)head_length + report_size;
    char *const whole_report =
        (char *)platform_cell_taken(whole_report_size, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const int verdicts_whole =
        (gated_bytes != EMBED_NULL) && (report_bytes != EMBED_NULL) && (listed_bytes != EMBED_NULL) &&
        (read_bytes != EMBED_NULL) && (whole_report != EMBED_NULL) && mmgr_line_ok(&verdicts.gated.line) &&
        mmgr_line_ok(&verdicts.report.line) && mmgr_line_ok(&verdicts.listed.line) && mmgr_line_ok(&verdicts.read.line);
    if (verdicts_whole)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = whole_report, .src = head, .bytes = (embed_word)head_length);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = whole_report + head_length, .src = report_bytes, .bytes = report_size);
        qry_member_append(gated_name, gated_bytes, platform_text_size(&verdicts.gated), QRY_ORDINARY);
        qry_member_append(report_name, whole_report, whole_report_size, QRY_ORDINARY);
        // the refusals that the teacher reads, passed even where there are none. Thus the teacher knows that the
        // program read this round
        if (gated_list_name != EMBED_NULL)
        {
            qry_member_append(gated_list_name, listed_bytes, platform_text_size(&verdicts.listed), QRY_ORDINARY);
        }
        // the probes read clear, passed even where there are none. Thus the teacher knows that the program read the
        // round
        if (read_name != EMBED_NULL)
        {
            qry_member_append(read_name, read_bytes, platform_text_size(&verdicts.read), QRY_ORDINARY);
        }
    }
    platform_cell_released(whole_report, platform_place_g_program_owner);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  questions read: ");
        mmgr_line_decimal(output_line, question_count, 1u);
        mmgr_line_put(output_line, " in ");
        mmgr_line_decimal(output_line, readings_count, 1u);
        mmgr_line_put(output_line, " readings; the vendor blocks ");
        mmgr_line_decimal(output_line, gated_count, 1u);
        mmgr_line_put(output_line, " from the part");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the readings: ");
        mmgr_line_decimal(output_line, place_words.count, 1u);
        mmgr_line_put(output_line, " distinct probe encodings, ");
        mmgr_line_decimal(output_line, frame_count, 1u);
        mmgr_line_put(output_line, " frames and ");
        mmgr_line_decimal(output_line, tails.count, 1u);
        mmgr_line_put(output_line, " tails in one accumulated run read at ");
        mmgr_line_decimal(output_line, accumulated_calls, 1u);
        mmgr_line_put(output_line, " starts, ");
        mmgr_line_decimal(output_line, aside_count, 1u);
        mmgr_line_put(output_line, " set aside and read alone; their streams ");
        mmgr_line_fixed(
            output_line,
            (double)((double)EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &s_streamed_nanoseconds) /
                     1000000000.0),
            2u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " s and the vendor ");
        mmgr_line_fixed(
            output_line,
            (double)((double)EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &s_vendor_nanoseconds) /
                     1000000000.0),
            2u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " s, each summed over the readers");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the gated list is ");
        mmgr_line_put(output_line, gated_name);
        mmgr_line_put(output_line, " and the report ");
        mmgr_line_put(output_line, report_name);
        mmgr_line_put(output_line, ", blobs of ");
        mmgr_line_put(output_line, qry_member_path());
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    if (verdicts_whole && (report_size != 0u))
    {
        VerbaLinea *const output_line = platform_line_out();
        (void)mmgr_line_put_n(output_line, report_bytes, report_size);
        platform_line_out_ended();
    }
    platform_text_ended(&verdicts.gated);
    platform_text_ended(&verdicts.report);
    platform_text_ended(&verdicts.listed);
    platform_text_ended(&verdicts.read);
    for (embed_word code = 0u; code < whole_codes.count; code += 1u)
    {
        msq_frame_free(&whole_frames[code]);
    }
    for (embed_word piece = 0u; piece < pieces.count; piece += 1u)
    {
        msq_frame_free(&piece_frames[piece]);
    }
    platform_cell_released(whole_frames, platform_place_g_program_owner);
    platform_cell_released(piece_frames, platform_place_g_program_owner);
    platform_cell_released(piece_of, platform_place_g_program_owner);
    msq_listing_free(&accumulated);
    msq_distinct_free(&place_words);
    msq_distinct_free(&whole_codes);
    msq_distinct_free(&tails);
    msq_distinct_free(&prefixes);
    msq_distinct_free(&pieces);
    if (!verdicts_whole)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "orior_measuring_stick_query: a text of the verdicts passed ");
            mmgr_line_decimal(&engine_note.line, MSQ_VERDICT_TEXT_MAX, 1u);
            mmgr_line_put(&engine_note.line, " bytes, or there was no memory to copy it, and the run filed none");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    // a frame that the vendor named no stop in is no question that it read, and the round does not carry
    if (unread != 0u)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "orior_measuring_stick_query: ");
            mmgr_line_decimal(&engine_note.line, unread, 1u);
            mmgr_line_put(&engine_note.line, " questions' codes the vendor stopped in at no instruction it named");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    return (gated_count != 0u) ? 1 : 0;
}

// The vendor's listing. It holds a raw run read by the tables or by the disassembler, and the listing cut
// into lines. Also each line's guard, word and body, the line at an address, and the address the read stopped at.

// the digits of an offset as the listing writes it, which the span of an offset reads
_Alignas(8) static const char s_msq_hex_digits[] = "0123456789abcdef";

// the most digits of an offset that an unsigned long long holds
#define MSQ_OFFSET_DIGITS 16u

// the host's clock in nanoseconds, from a start of its own and only ever read against itself
static unsigned long long msq_now(void)
{
    return platform_clock_ns();
}

// the room for what the vendor prints of a raw run of `bytes`: MSQ_PRINTED_INSTRUCTION for each instruction, and
// MSQ_PRINTED_HEAD
static unsigned long long msq_printed_room(unsigned long long bytes)
{
    return ((bytes / 16ULL) * MSQ_PRINTED_INSTRUCTION) + MSQ_PRINTED_HEAD;
}

// `count` runs at `runs`, read by the disassembler of the vendor as one raw run. The call writes them into the stream
// of the reader of the .qry (qry_member_streamed). It points the disassembler at that stream, and runs it over it. It
// stores everything that it printed in the output of the reader.
//
// Only the writer of the run writes a file. The return is 0 where the disassembler ended clean, 1 where it did not,
// and -1 where it could not run
static int msq_vendor_printed(MsqReader *reader, const MsqBytes *runs, embed_word count)
{
    // The runs' sum counted first, then the raw run taken once at that sum and filled. The cell goes back once the
    // stream holds it: a cell of the temporary tier. A run is at max a container's code, which an embed_word counts
    embed_word raw_size = 0u;
    for (embed_word at = 0u; at < count; at += 1u)
    {
        raw_size += (embed_word)runs[at].size;
    }
    unsigned char *const raw =
        (unsigned char *)platform_cell_taken(raw_size, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const int joined = (raw != EMBED_NULL) || (raw_size == 0u);
    embed_word raw_at = 0u;
    for (embed_word at = 0u; joined && (at < count); at += 1u)
    {
        if (runs[at].size != 0ULL)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = raw + raw_at, .src = runs[at].bytes,
                       .bytes = (embed_word)runs[at].size);
        }
        raw_at += (embed_word)runs[at].size;
    }
    char stream_name[64];
    char stream_path[1400];
    {
        VerbaLinea buffer_line = mmgr_line_over(stream_name, EMBED_SIZEOF(stream_name));
        mmgr_line_put(&buffer_line, "msq_stream_");
        mmgr_line_decimal(&buffer_line, reader->stream, 1u);
        (void)mmgr_line_finish(&buffer_line);
    }
    const unsigned long long streamed_began = msq_now();
    const int streamed = joined && (qry_member_streamed(stream_name, raw, (unsigned long long)raw_size, stream_path,
                                                        EMBED_SIZEOF(stream_path)) != 0ULL);
    platform_cell_released(raw, platform_place_g_program_owner);
    EMBED_CALL(embed_atomic_u64_fetch_add, EmbedAtomicU64FetchAddCfg, &s_streamed_nanoseconds,
               msq_now() - streamed_began);
    if (!streamed)
    {
        return -1;
    }
    // the interface's command is a list of words it does not write to; the casts only meet its declared type
    const char *const command[] = {s_nvdisasm, "--binary", s_architecture, stream_path, EMBED_NULL};
    InterfaceAnswer answer;
    const unsigned long long vendor_began = msq_now();
    // the call reads again where the output ran past the room that it got, with the room grown to hold it
    for (unsigned int tried = 0u; tried < 2u; tried += 1u)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &answer, .bytes = EMBED_SIZEOF(answer), .val = 0);
        answer.output = reader->output;
        answer.output_capacity = reader->output_room;
        const InterfaceProbe probe = {command, EMBED_NULL, 0ULL};
        EngineError error;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
        if ((interface_probe_run(&probe, &answer, &error) != 0L) || (answer.ending == INTERFACE_ENDING_NOT_STARTED))
        {
            return -1;
        }
        if (answer.output_bytes < reader->output_room)
        {
            break;
        }
        // The answer gives the count of the output. The old cell goes back, and the call takes a new one at that count,
        // with the room of the terminator. The next read fills it, thus the old bytes need no copy
        const unsigned long long room = answer.output_bytes + 1ULL;
        platform_cell_released(reader->output, platform_place_g_program_owner);
        reader->output = (char *)platform_cell_taken(room, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        reader->output_room = (reader->output != EMBED_NULL) ? room : 0ULL;
        if (reader->output == EMBED_NULL)
        {
            return -1;
        }
    }
    EMBED_CALL(embed_atomic_u64_fetch_add, EmbedAtomicU64FetchAddCfg, &s_vendor_nanoseconds, msq_now() - vendor_began);
    reader->output_size =
        (answer.output_bytes < reader->output_room) ? answer.output_bytes : (reader->output_room - 1ULL);
    return ((answer.ending == INTERFACE_ENDING_EXITED) && (answer.code == 0ULL)) ? 0 : 1;
}

// `count` runs at `runs`, read as one raw run. The tables print it where the reader is not the vendor's
// (msq_tables_printed), and else the disassembler of the vendor reads it. The output of the reader holds what they
// printed. The call hands that to the run as the trace of the cross. The return is 0 where the run reads clean, 1 where
// it stops at an illegal instruction, and -1 where no reading ends
int msq_read(MsqReader *reader, const MsqBytes *runs, embed_word count)
{
    reader->calls += 1ULL;
    const int status =
        reader->vendor ? msq_vendor_printed(reader, runs, count) : msq_tables_printed(reader, runs, count);
    if (status < 0)
    {
        return status;
    }
    // What the run printed, the cross's trace. A stream of the .qry holds it, and the record `@run_<reader>_<call>`
    // names that stream (qry_member_handed). Thus the records of the run hold no trace bytes
    if (qry_member_run() != EMBED_NULL)
    {
        char name[64];
        {
            VerbaLinea buffer_line = mmgr_line_over(name, EMBED_SIZEOF(name));
            mmgr_line_put(&buffer_line, "run_");
            mmgr_line_decimal(&buffer_line, reader->ident, 1u);
            mmgr_line_put(&buffer_line, "_");
            mmgr_line_decimal(&buffer_line, reader->calls, 1u);
            (void)mmgr_line_finish(&buffer_line);
        }
        (void)qry_member_handed(name, reader->output, reader->output_size);
    }
    return status;
}

// 1 where `c` is a space as the vendor's listing reads it. Explicit cast reads the byte as its code point
static int msq_space(char c)
{
    return EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_SPACE, .byte = (embed_u8)c);
}

// 1 where `c` is a character, a digit or `_`. Explicit cast reads the byte as its code point
int msq_word(char c)
{
    return EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_ALNUM, .byte = (embed_u8)c) || (c == '_');
}

// The bytes of the guard that opens the `length` bytes at `text`, with the spaces after it, or 0 where it opens with
// none. A guard is `@`, an optional `!`, an optional `U`, `P`, then digits or `T`, then space
static embed_word msq_guard_length(const char *text, embed_word length)
{
    if ((length == 0u) || (text[0] != '@'))
    {
        return 0u;
    }
    embed_word guard = 1u;
    guard += ((guard < length) && (text[guard] == '!')) ? 1u : 0u;
    guard += ((guard < length) && (text[guard] == 'U')) ? 1u : 0u;
    if ((guard >= length) || (text[guard] != 'P'))
    {
        return 0u;
    }
    guard += 1u;
    const embed_word first_mark = guard;
    guard += (guard < length) ? EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = &text[guard], .cap = length - guard,
                                           .other = "T0123456789")
                              : 0u;
    if ((guard == first_mark) || (guard >= length) || !msq_space(text[guard]))
    {
        return 0u;
    }
    return guard +
           EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = &text[guard], .cap = length - guard, .other = MSQ_SPACES);
}

void msq_listing_free(MsqListing *listing)
{
    // a view owns neither room nor text: its lines are another listing's
    if (listing->room != 0u)
    {
        platform_cell_released(listing->lines, platform_place_g_program_owner);
    }
    platform_cell_released(listing->text, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = listing, .bytes = EMBED_SIZEOF(*listing), .val = 0);
}

// Every instruction of the listing `printed` of `length` bytes, in the order printed. It is a comment of four or more
// hex digits that gives its offset, then space, then its text to the first `;` on its line. Its text
// past a guard, `@P0 `, `@!UPT `, is its body. The listing stores one copy of the text, with the text of each
// instruction ended in it where it ends. The return is 1, or 0 where the system gives no memory
int msq_listing_read(const char *printed, embed_word length, MsqListing *listing)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = listing, .bytes = EMBED_SIZEOF(*listing), .val = 0);
    // the caller reads the listing after this call returns, and frees it: cells of the persistent tier
    char *const text =
        (char *)platform_cell_taken(length + 1u, platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if (text == EMBED_NULL)
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = text, .src = printed, .bytes = length);
    text[length] = '\0';
    listing->text = text;
    // each instruction ends at a `;`, and so the `;` of the text, counted first, bound the lines taken once
    embed_word ends = 0u;
    for (const char *mark = text; mark < (text + length); mark += 1)
    {
        mark = (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = mark,
                                        .bytes = (embed_word)((text + length) - mark), .val = ';');
        if (mark == EMBED_NULL)
        {
            break;
        }
        ends += 1u;
    }
    if (ends != 0u)
    {
        listing->lines = (MsqLine *)platform_cell_taken(ends * EMBED_SIZEOF(MsqLine), platform_place_g_program_owner,
                                                        PLATFORM_TIER_PERSISTENT);
        if (listing->lines == EMBED_NULL)
        {
            platform_cell_released(text, platform_place_g_program_owner);
            listing->text = EMBED_NULL;
            return 0;
        }
        listing->room = ends;
    }
    embed_word at = 0u;
    while ((at + 1u) < length)
    {
        const char *const open =
            (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = text + at, .bytes = length - at, .val = '/');
        if (open == EMBED_NULL)
        {
            break;
        }
        embed_word walk = (embed_word)(open - text);
        at = walk + 1u;
        if (((walk + 1u) >= length) || (text[walk + 1u] != '*'))
        {
            continue;
        }
        walk += 2u;
        // the listing writes its offsets in lower case hex. Of more digits than an unsigned long long holds, the last
        // sixteen are the offset
        const embed_word digits = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = &text[walk], .cap = length - walk,
                                             .other = s_msq_hex_digits);
        const embed_word kept = (digits < MSQ_OFFSET_DIGITS) ? digits : MSQ_OFFSET_DIGITS;
        // the copy ends the digits, so that the conversion reads no byte after them
        char piece[MSQ_OFFSET_DIGITS + 1u];
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = piece, .src = &text[walk + (digits - kept)], .bytes = kept);
        piece[kept] = '\0';
        const unsigned long long offset =
            (kept != 0u) ? EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = piece, .end = EMBED_NULL, .base = 16u)
                         : 0ULL;
        walk += digits;
        if ((digits < 4u) || ((walk + 1u) >= length) || (text[walk] != '*') || (text[walk + 1u] != '/'))
        {
            continue;
        }
        walk += 2u;
        if ((walk >= length) || !msq_space(text[walk]))
        {
            continue;
        }
        walk += EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = &text[walk], .cap = length - walk, .other = MSQ_SPACES);
        // the text to the first `;` on its line
        const embed_word end = walk + EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &text[walk],
                                                 .cap = length - walk, .other = ";\n");
        if ((end >= length) || (text[end] != ';'))
        {
            continue;
        }
        at = end + 1u;
        // the text before the `;`, its spaces at the end struck off
        const embed_word last = end - EMBED_CALL(cellul.span_last, CatenaFinitaCfg, .src = &text[walk],
                                                 .cap = end - walk, .other = MSQ_SPACES);
        const embed_word body = walk + msq_guard_length(&text[walk], last - walk);
        // the line ends at its own `;`, which the count holds, and so it has its place
        MsqLine *const line = &listing->lines[listing->count];
        line->offset = offset;
        line->raw = text + walk;
        line->body = text + body;
        // the instruction's text ended in the copy where it ends, past which the walk has already read
        text[last] = '\0';
        listing->count += 1u;
    }
    return 1;
}

// the reading of the instruction at `offset` that the listing printed, the last printed there. It is its operation,
// the first word of its body before any `.`, and its body
MsqReading msq_listing_at(const MsqListing *listing, unsigned long long offset)
{
    MsqReading reading;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &reading, .bytes = EMBED_SIZEOF(reading), .val = 0);
    for (embed_word at = listing->count; at > 0u; at -= 1u)
    {
        const MsqLine *const line = &listing->lines[at - 1u];
        if (line->offset != offset)
        {
            continue;
        }
        reading.type = MSQ_READ;
        // the operation up to its space or its point, cut to the room
        const embed_word length = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = line->body,
                                             .cap = EMBED_SIZEOF(reading.operation) - 1u, .other = MSQ_SPACES ".");
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = reading.operation, .src = line->body, .bytes = length);
        reading.operation[length] = '\0';
        reading.body = line->body;
        break;
    }
    return reading;
}

// the address the vendor stopped at, read off `at address 0x<hex>`: 1, or 0 where it names none
int msq_stopped_at(const char *text, embed_word length, unsigned long long *address)
{
    static const char s_address_marker[] = "at address 0x";
    const embed_word marker_length = EMBED_SIZEOF(s_address_marker) - 1u;
    // each marker in the text, reached from the one before it. Explicit casts read each found byte as an offset into
    // the text
    for (const char *found = EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = text, .cap = length,
                                        .other = s_address_marker, .other_len = marker_length);
         found != EMBED_NULL; found = EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = found + 1,
                                                 .cap = length - ((embed_word)(found - text) + 1u),
                                                 .other = s_address_marker, .other_len = marker_length))
    {
        embed_word walk = (embed_word)(found - text) + marker_length;
        unsigned long long value = 0ULL;
        embed_word digits = 0u;
        // Explicit cast reads the byte as its code point. The listing writes its offsets in lower case hex
        while ((walk < length) &&
               (EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_NUM, .byte = (embed_u8)text[walk]) ||
                ((text[walk] >= 'a') && (text[walk] <= 'f'))))
        {
            value = (value << 4u) |
                    (unsigned long long)((text[walk] <= '9') ? (text[walk] - '0') : (text[walk] - 'a' + 10));
            digits += 1u;
            walk += 1u;
        }
        if (digits != 0u)
        {
            *address = value;
            return 1;
        }
    }
    return 0;
}

// The vendor's instruction set for the part the cross reads for. The tables print each run as the vendor's
// disassembler prints it, and the known answers that the disassembler gave hold the tables to the part.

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
    if (encoding != EMBED_NULL)
    {
        mmgr_line_put(&engine_note.line, " at ");
        mmgr_line_hex(&engine_note.line, encoding->low, 16u);
        mmgr_line_ch(&engine_note.line, ' ');
        mmgr_line_hex(&engine_note.line, encoding->high, 16u);
    }
    if (vendor != EMBED_NULL)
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
static int msq_tables_path(const char *suffix, char *path, embed_word room)
{
    char part[32] = "";
    embed_word length = 0u;
    for (const char *at = s_architecture; (*at != '\0') && (length < (EMBED_SIZEOF(part) - 2u)); at += 1)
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
    VerbaLinea buffer_line = mmgr_line_over(named, EMBED_SIZEOF(named));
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
static embed_word msq_known_built(MsqEncoding *known)
{
    embed_word count = 0u;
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
    void *const spare = platform_cell_taken((unsigned long long)count * EMBED_SIZEOF(MsqEncoding),
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (spare == EMBED_NULL)
    {
        return 0u;
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = known, .bytes = EMBED_SIZEOF(MsqEncoding), .scratch = spare,
                     .count = count, .order = msq_encoding_order);
    platform_cell_released(spare, platform_place_g_program_owner);
    embed_word kept = 1u;
    for (embed_word at = 1u; at < count; at += 1u)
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
static int msq_hex_read(const char *text, embed_word digits, unsigned long long *value)
{
    *value = 0ULL;
    for (embed_word at = 0u; at < digits; at += 1u)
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
static int msq_known_line(const unsigned char *text, embed_word size, embed_word *at, MsqEncoding *encoding,
                          char *answer)
{
    if (*at >= size)
    {
        return 0;
    }
    const char *const line = (const char *)text + *at;
    const char *const end =
        (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = line, .bytes = size - *at, .val = '\n');
    // Explicit cast reads the distance to the end of the line as a count of bytes
    const embed_word length = (end != EMBED_NULL) ? (embed_word)(end - line) : (size - *at);
    *at += length + 1u;
    const embed_word answer_length = (length > 34u) ? (length - 34u) : 0u;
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
    EMBED_CALL(memor.set, MemoriaCfg, .dst = facts, .bytes = EMBED_SIZEOF(*facts), .val = 0);
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = raw, .cap = MSQ_KNOWN_TEXT);
    const embed_word guard = msq_guard_length(raw, length);
    const embed_word guard_word = EMBED_CALL(
        cellul.span_not, CatenaFinitaCfg, .src = raw,
        .cap = (guard < EMBED_SIZEOF(facts->guard)) ? guard : (EMBED_SIZEOF(facts->guard) - 1u), .other = MSQ_SPACES);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = facts->guard, .src = raw, .bytes = guard_word);
    const char *const body = raw + guard;
    const embed_word operation = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = body,
                                            .cap = EMBED_SIZEOF(facts->operation) - 1u, .other = MSQ_SPACES ".");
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
    return (EMBED_CALL(memor.cmp, MemoriaCfg, .src = one.guard, .other = other.guard,
                       .bytes = EMBED_SIZEOF(one.guard)) == 0) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = one.operation, .other = other.operation,
                       .bytes = EMBED_SIZEOF(one.operation)) == 0) &&
           (one.found == other.found) && (one.reached == other.reached) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &one.written, .other = &other.written,
                       .bytes = EMBED_SIZEOF(one.written)) == 0) &&
           (one.memory == other.memory) && (one.control == other.control) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &one.addressed, .other = &other.addressed,
                       .bytes = EMBED_SIZEOF(one.addressed)) == 0) &&
           (one.ended == other.ended);
}

// 1 where the known answers in `text` of `size` bytes hold the `count` encodings at `known`, in the same order, and no
// other. Else 0
static int msq_known_covers(const unsigned char *text, embed_word size, const MsqEncoding *known, embed_word count)
{
    char answer[MSQ_KNOWN_TEXT];
    embed_word at = 0u;
    embed_word read = 0u;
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
static int msq_known_answer_put(VerbaLinea *line, const MsqFrame *frame, unsigned long long offset, embed_word *cursor)
{
    for (embed_word at = 0u; at < frame->illegal_count; at += 1u)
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
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = raw, .cap = MSQ_KNOWN_TEXT);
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
static embed_word msq_known_captured(const MsqEncoding *known, embed_word count, char *text, embed_word room,
                                     const char *path)
{
    const embed_word frames = (count + MSQ_KNOWN_FRAME - 1u) / MSQ_KNOWN_FRAME;
    MsqPiece *const pieces = (MsqPiece *)platform_cell_cleared(frames, EMBED_SIZEOF(MsqPiece),
                                                               platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    embed_word *const aside = (embed_word *)platform_cell_cleared(
        frames, EMBED_SIZEOF(embed_word), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    MsqFrame *const read = (MsqFrame *)platform_cell_cleared(frames, EMBED_SIZEOF(MsqFrame),
                                                             platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    MsqPool pool;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &pool, .bytes = EMBED_SIZEOF(pool), .val = 0);
    int whole = (pieces != EMBED_NULL) && (aside != EMBED_NULL) && (read != EMBED_NULL);
    for (embed_word frame = 0u; whole && (frame < frames); frame += 1u)
    {
        const embed_word first = frame * MSQ_KNOWN_FRAME;
        const embed_word encodings = ((count - first) < MSQ_KNOWN_FRAME) ? (count - first) : MSQ_KNOWN_FRAME;
        pieces[frame].type = MSQ_PIECE_FRAME;
        pieces[frame].index = frame;
        // Explicit cast reads the encodings as the raw run that they are, a low word then a high word each
        pieces[frame].bytes = (MsqBytes){(const unsigned char *)&known[first], encodings * EMBED_SIZEOF(MsqEncoding)};
        pieces[frame].state = MSQ_PIECE_UNREAD;
        aside[frame] = frame;
    }
    if (whole)
    {
        pool.pieces = pieces;
        pool.aside = aside;
        pool.aside_count = frames;
        pool.output_room = msq_printed_room(MSQ_KNOWN_FRAME * EMBED_SIZEOF(MsqEncoding));
        pool.vendor = 1;
        pool.frame_read = read;
        EMBED_CALL(embed_atomic_u32_store, EmbedAtomicU32StoreCfg, &pool.readers, MSQ_KNOWN_READER);
        whole = msq_pool_ran(&pool);
        if (!whole)
        {
            msq_known_noted((pool.why != EMBED_NULL) ? pool.why : "the vendor could not read the known answers",
                            EMBED_NULL, EMBED_NULL, EMBED_NULL);
        }
    }
    VerbaLinea line = mmgr_line_over(text, room);
    for (embed_word frame = 0u; whole && (frame < frames); frame += 1u)
    {
        whole = read[frame].readable;
        if (!whole)
        {
            msq_known_noted("the vendor stopped in a frame of the known answers at no instruction that it named",
                            &known[frame * MSQ_KNOWN_FRAME], EMBED_NULL, EMBED_NULL);
        }
        embed_word cursor = 0u;
        const embed_word first = frame * MSQ_KNOWN_FRAME;
        for (embed_word at = first; whole && (at < count) && (at < (first + MSQ_KNOWN_FRAME)); at += 1u)
        {
            mmgr_line_hex(&line, known[at].low, 16u);
            mmgr_line_ch(&line, ' ');
            mmgr_line_hex(&line, known[at].high, 16u);
            mmgr_line_ch(&line, ' ');
            whole = msq_known_answer_put(&line, &read[frame],
                                         (unsigned long long)(at - first) * EMBED_SIZEOF(MsqEncoding), &cursor);
            mmgr_line_ch(&line, '\n');
            if (!whole)
            {
                msq_known_noted("a line of the vendor passes the bound of a known answer", &known[at], EMBED_NULL,
                                EMBED_NULL);
            }
        }
    }
    for (embed_word frame = 0u; (read != EMBED_NULL) && (frame < frames); frame += 1u)
    {
        msq_frame_free(&read[frame]);
    }
    platform_cell_released(read, platform_place_g_program_owner);
    platform_cell_released(aside, platform_place_g_program_owner);
    platform_cell_released(pieces, platform_place_g_program_owner);
    const embed_word size = mmgr_line_finish(&line);
    if (!whole || (size == 0u))
    {
        return 0u;
    }
    if (qry_member_written(path, text, size) == 0ULL)
    {
        msq_known_noted("the run did not file the known answers", EMBED_NULL, EMBED_NULL, EMBED_NULL);
        return 0u;
    }
    return size;
}

// The known answers in `text` of `size` bytes, each against what the tables print for its encoding. The answer
// and the print are the same kind: a line, no line or a stop. The cross reads the same facts from two lines
// (msq_facts_same). The return is 1, or 0 with a note at the first answer that the tables do not give
static int msq_known_held(const unsigned char *text, embed_word size)
{
    char answer[MSQ_KNOWN_TEXT];
    char printed[MSQ_KNOWN_TEXT];
    embed_word at = 0u;
    MsqEncoding encoding;
    int line = msq_known_line(text, size, &at, &encoding, answer);
    while (line > 0)
    {
        const TablesPrinted kind =
            tables_encoding_printed(&s_tables, encoding.low, encoding.high, printed, EMBED_SIZEOF(printed));
        const int illegal = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = answer, .cap = EMBED_SIZEOF(answer),
                                       .other = "illegal", .ci = EMBED_FALSE);
        const int silent = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = answer, .cap = EMBED_SIZEOF(answer),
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
        msq_known_noted("a line of the known answers does not read", EMBED_NULL, EMBED_NULL, EMBED_NULL);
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
    if (!msq_tables_path("_known.txt", path, EMBED_SIZEOF(path)))
    {
        msq_known_noted("the run gives no path for the known answers", EMBED_NULL, EMBED_NULL, EMBED_NULL);
        return 0;
    }
    const embed_word bound = (embed_word)s_tables.count * MSQ_KNOWN_VARIANTS;
    MsqEncoding *const known = (MsqEncoding *)platform_cell_taken(
        (unsigned long long)bound * EMBED_SIZEOF(MsqEncoding), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const embed_word count = (known != EMBED_NULL) ? msq_known_built(known) : 0u;
    if (count == 0u)
    {
        platform_cell_released(known, platform_place_g_program_owner);
        msq_known_noted("the tables give no known answer, or the system gave no memory", EMBED_NULL, EMBED_NULL,
                        EMBED_NULL);
        return 0;
    }
    const unsigned char *filed = EMBED_NULL;
    unsigned long long filed_size = 0ULL;
    int held = 0;
    if (qry_member_file_blob(path, &filed, &filed_size) &&
        msq_known_covers(filed, (embed_word)filed_size, known, count))
    {
        held = msq_known_held(filed, (embed_word)filed_size);
    }
    else
    {
        const embed_word room = count * MSQ_KNOWN_LINE;
        char *const text = (char *)platform_cell_taken(room, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        const embed_word size = (text != EMBED_NULL) ? msq_known_captured(known, count, text, room, path) : 0u;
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
static int msq_tables_read(void)
{
    if (s_tables_state != 0)
    {
        return s_tables_state > 0;
    }
    s_tables_state = -1;
    char path[512];
    const unsigned char *text = EMBED_NULL;
    unsigned long long size = 0ULL;
    if (!msq_tables_path("_instructions.txt", path, EMBED_SIZEOF(path)) || !qry_member_file_blob(path, &text, &size))
    {
        msq_known_noted("the tables pass did not pull them", EMBED_NULL, EMBED_NULL, EMBED_NULL);
        return 0;
    }
    if (!tables_set_read(&s_tables, text, (embed_word)size) || (s_tables.count == 0u))
    {
        msq_known_noted("they do not read", EMBED_NULL, EMBED_NULL, EMBED_NULL);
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
static int msq_vendor_reads(const MsqBytes *piece)
{
    for (unsigned long long at = 0ULL; (at + 16ULL) <= piece->size; at += 16ULL)
    {
        unsigned long long low = 0ULL;
        unsigned long long high = 0ULL;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &low, .src = piece->bytes + at, .bytes = 8u);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &high, .src = piece->bytes + at + 8u, .bytes = 8u);
        if (tables_class_of(&s_tables, low, high) == EMBED_NULL)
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
static int msq_tables_printed(MsqReader *reader, const MsqBytes *runs, embed_word count)
{
    static const char s_spaces[] = "                   ";
    const unsigned long long began = msq_now();
    VerbaLinea line = mmgr_line_over(reader->output, (embed_word)reader->output_room);
    unsigned long long offset = 0ULL;
    int status = 0;
    for (embed_word run = 0u; (status == 0) && (run < count); run += 1u)
    {
        status = ((runs[run].size % 16ULL) == 0ULL) ? 0 : -1;
        for (unsigned long long at = 0ULL; (status == 0) && (at < runs[run].size); at += 16ULL)
        {
            unsigned long long low = 0ULL;
            unsigned long long high = 0ULL;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &low, .src = runs[run].bytes + at, .bytes = 8u);
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &high, .src = runs[run].bytes + at + 8u, .bytes = 8u);
            char text[MSQ_KNOWN_TEXT];
            const TablesPrinted printed = tables_encoding_printed(&s_tables, low, high, text, EMBED_SIZEOF(text));
            if (printed == TABLES_PRINTED_PAST)
            {
                status = -1;
            }
            else if (printed == TABLES_PRINTED_ILLEGAL)
            {
                // the stop replaces the listing, as the vendor prints no line of a run that it stops in
                line = mmgr_line_over(reader->output, (embed_word)reader->output_room);
                mmgr_line_put(&line, "Illegal instruction found at address 0x");
                mmgr_line_hex(&line, offset, 8u);
                mmgr_line_ch(&line, '\n');
                status = 1;
            }
            else if (printed == TABLES_PRINTED_TEXT)
            {
                const embed_word length =
                    EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = EMBED_SIZEOF(text));
                // the vendor puts a guard before the column of the operation, with a space at the least
                const embed_word guard = msq_guard_length(text, length);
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
    const embed_word size = mmgr_line_finish(&line);
    EMBED_CALL(embed_atomic_u64_fetch_add, EmbedAtomicU64FetchAddCfg, &s_vendor_nanoseconds, msq_now() - began);
    if ((status < 0) || ((size == 0u) && !mmgr_line_ok(&line)))
    {
        return -1;
    }
    reader->output_size = size;
    return status;
}
