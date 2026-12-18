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
// --binary <architecture>). The disassembler runs only to capture the known answers (vendor.c). The tables give a line
// for each instruction, and no line for one that the vendor keeps silent. They stop at the first that the vendor calls
// illegal.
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
#include "../../../../../includes/error_frame/error_note.h"
#include "../../../../../includes/parsers/line_read.h"
#include "../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_atomic.h"
#include "measuring_stick_query/msq_internal.h"
#include "memoria_operor/memoria_operor.h"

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
    const char *const gated_list_name = (count >= 7) ? words[6] : NULL;
    const char *const read_name = (count == 8) ? words[7] : NULL;
    s_run = qry_member_run();
    if (s_run == NULL)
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
    // (vendor.c), and the call notes why where they do not
    if (!msq_tables_read())
    {
        return 2;
    }
    const unsigned char *list = NULL;
    unsigned long long list_size = 0ULL;
    if (!qry_member_blob(list_name, &list, &list_size, NULL))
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
    size_t question_count = 0u;
    MsqQuestion *const questions = msq_questions_read(list, list_size, &question_count);
    if (questions == NULL)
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
    size_t *const piece_of = (size_t *)platform_cell_cleared(question_count + 1u, sizeof(size_t),
                                                             platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (!msq_distinct_made(&place_words, question_count) || !msq_distinct_made(&whole_codes, question_count) ||
        !msq_distinct_made(&tails, question_count) || !msq_distinct_made(&prefixes, question_count) ||
        !msq_distinct_made(&pieces, question_count) || (piece_of == NULL))
    {
        return 2;
    }
    for (size_t place = 0u; place < question_count; place += 1u)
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
    for (size_t place = 0u; place < question_count; place += 1u)
    {
        MsqQuestion *const question = &questions[place];
        if (question->placed)
        {
            question->piece_key[0] = question->prefix_index;
            question->piece_key[1] = question->tail_index;
            const MsqBytes key = {(const unsigned char *)question->piece_key, sizeof(question->piece_key)};
            msq_distinct_put(&pieces, &key, &question->piece_index);
        }
    }
    if (!msq_distinct_sorted(&pieces))
    {
        return 2;
    }
    // the question a frame is first found by gives its bytes, the last one that the walk back from the end meets
    for (size_t place = question_count; place > 0u; place -= 1u)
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
    MsqReading *const readings = (MsqReading *)platform_cell_cleared(place_words.count + 1u, sizeof(MsqReading),
                                                                     platform_place_g_program_owner,
                                                                     PLATFORM_TIER_TEMPORARY);
    MsqFrame *const whole_frames = (MsqFrame *)platform_cell_cleared(
        whole_codes.count + 1u, sizeof(MsqFrame), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    MsqFrame *const piece_frames = (MsqFrame *)platform_cell_cleared(
        pieces.count + 1u, sizeof(MsqFrame), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    MsqRegisters *const addressed = (MsqRegisters *)platform_cell_cleared(tails.count + 1u, sizeof(MsqRegisters),
                                                                          platform_place_g_program_owner,
                                                                          PLATFORM_TIER_TEMPORARY);
    const size_t frame_count = whole_codes.count + pieces.count;
    MsqBytes *const framed = (MsqBytes *)platform_cell_cleared(frame_count + 1u, sizeof(MsqBytes),
                                                               platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    MsqFrame *const frame_read = (MsqFrame *)platform_cell_cleared(
        frame_count + 1u, sizeof(MsqFrame), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned char **const piece_bytes = (unsigned char **)platform_cell_cleared(
        pieces.count + 1u, sizeof(unsigned char *), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    // every take of the call met: the copies of the frames at the end need it, whatever else stops the run
    const int met = (readings != NULL) && (whole_frames != NULL) && (piece_frames != NULL) && (addressed != NULL) &&
                    (framed != NULL) && (frame_read != NULL) && (piece_bytes != NULL);
    int whole = met;
    for (size_t code = 0u; whole && (code < whole_codes.count); code += 1u)
    {
        framed[code] = whole_codes.items[code];
    }
    for (size_t piece = 0u; whole && (piece < pieces.count); piece += 1u)
    {
        const MsqQuestion *const first = &questions[piece_of[piece]];
        const MsqBytes *const prefix = &prefixes.items[first->prefix_index];
        const MsqBytes *const tail = &tails.items[first->tail_index];
        // The prefix, the NOP and the tail, their sum counted first and taken once. The piece's bytes go back before
        // this call returns: a cell of the temporary tier. A code is at max a container's, which a size_t counts
        const size_t joined_size = (size_t)prefix->size + sizeof(s_nop) + (size_t)tail->size;
        piece_bytes[piece] =
            (unsigned char *)platform_cell_taken(joined_size, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        whole = piece_bytes[piece] != NULL;
        if (whole)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = piece_bytes[piece], .src = prefix->bytes,
                       .bytes = (size_t)prefix->size);
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = piece_bytes[piece] + prefix->size, .src = s_nop,
                       .bytes = sizeof(s_nop));
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = piece_bytes[piece] + prefix->size + sizeof(s_nop),
                       .src = tail->bytes, .bytes = (size_t)tail->size);
        }
        framed[whole_codes.count + piece].bytes = piece_bytes[piece];
        framed[whole_codes.count + piece].size = (unsigned long long)joined_size;
    }
    // every piece in one accumulated run, read at one start: the distinct probe encodings, then the frames, then the
    // distinct tails. The program sets aside a piece that the vendor stops at, and reads the run again without it until
    // it reads clean
    const size_t piece_count = place_words.count + frame_count + tails.count;
    MsqPiece *const run_pieces = (MsqPiece *)platform_cell_cleared(
        piece_count + 1u, sizeof(MsqPiece), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    size_t *const aside = (size_t *)platform_cell_cleared(piece_count + 1u, sizeof(size_t),
                                                          platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    whole = whole && (run_pieces != NULL) && (aside != NULL);
    size_t placed = 0u;
    for (size_t word = 0u; whole && (word < place_words.count); word += 1u)
    {
        run_pieces[placed] = (MsqPiece){MSQ_PIECE_WORD, word, place_words.items[word], 0ULL, MSQ_PIECE_READ};
        placed += 1u;
    }
    for (size_t frame = 0u; whole && (frame < frame_count); frame += 1u)
    {
        run_pieces[placed] = (MsqPiece){MSQ_PIECE_FRAME, frame, framed[frame], 0ULL, MSQ_PIECE_READ};
        placed += 1u;
    }
    for (size_t tail = 0u; whole && (tail < tails.count); tail += 1u)
    {
        run_pieces[placed] = (MsqPiece){MSQ_PIECE_TAIL, tail, tails.items[tail], 0ULL, MSQ_PIECE_READ};
        placed += 1u;
    }
    // the disassembler of the vendor stops at a piece with an instruction that its own instruction set reads as no
    // class. The program sets that piece aside before the run and reads it alone. Thus the run reads clean at one start
    for (size_t piece = 0u; whole && msq_tables_read() && (piece < piece_count); piece += 1u)
    {
        run_pieces[piece].state = msq_vendor_reads(&run_pieces[piece].bytes) ? MSQ_PIECE_READ : MSQ_PIECE_UNREAD;
    }
    // the accumulated run's output room, the room for every piece that the run reads
    unsigned long long accumulated_bytes = 0ULL;
    for (size_t piece = 0u; whole && (piece < piece_count); piece += 1u)
    {
        accumulated_bytes += (run_pieces[piece].state == MSQ_PIECE_READ) ? run_pieces[piece].bytes.size : 0ULL;
    }
    MsqReader reader;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &reader, .bytes = sizeof(reader), .val = 0);
    reader.output_room = msq_printed_room(accumulated_bytes);
    // the output goes back before this call returns: a cell of the temporary tier
    reader.output = whole ? (char *)platform_cell_taken((size_t)reader.output_room, platform_place_g_program_owner,
                                                        PLATFORM_TIER_TEMPORARY)
                          : NULL;
    // the accumulated run's listing, which every reading and frame of it points into until the cross ends
    MsqListing accumulated;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &accumulated, .bytes = sizeof(accumulated), .val = 0);
    whole = whole && (reader.output != NULL) && msq_accumulated_read(&reader, run_pieces, piece_count, &accumulated);
    if (whole)
    {
        msq_pieces_cut(&accumulated, run_pieces, piece_count, readings, frame_read, addressed);
    }
    size_t aside_count = 0u;
    unsigned long long largest_aside = 0ULL;
    for (size_t piece = 0u; whole && (piece < piece_count); piece += 1u)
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
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &pool, .bytes = sizeof(pool), .val = 0);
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
    for (size_t code = 0u; met && (code < whole_codes.count); code += 1u)
    {
        whole_frames[code] = frame_read[code];
    }
    // the bytes of each piece go back wherever the call took their list, and the call copies their frames where every
    // take met
    for (size_t piece = 0u; (piece_bytes != NULL) && (piece < pieces.count); piece += 1u)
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
            mmgr_line_put(&engine_note.line, (pool.why != NULL) ? pool.why : "the work could not be queued");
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
    size_t gated_count = 0u;
    size_t unread = 0u;
    msq_questions_judged(questions, question_count, piece_frames, whole_frames, readings, addressed, &verdicts,
                         &gated_count, &unread);
    const unsigned long long readings_count =
        accumulated_calls + EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &pool.calls);
    char head[256];
    VerbaLinea formed_line_1 = mmgr_line_over(head, sizeof(head));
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
    const size_t report_size = (size_t)platform_text_size(&verdicts.report);
    // the head and the report, their sum counted first and taken once. The cell goes back before the call returns
    const size_t whole_report_size = (size_t)head_length + report_size;
    char *const whole_report =
        (char *)platform_cell_taken(whole_report_size, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const int verdicts_whole = (gated_bytes != NULL) && (report_bytes != NULL) && (listed_bytes != NULL) &&
                               (read_bytes != NULL) && (whole_report != NULL) && mmgr_line_ok(&verdicts.gated.line) &&
                               mmgr_line_ok(&verdicts.report.line) && mmgr_line_ok(&verdicts.listed.line) &&
                               mmgr_line_ok(&verdicts.read.line);
    if (verdicts_whole)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = whole_report, .src = head, .bytes = (size_t)head_length);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = whole_report + head_length, .src = report_bytes,
                   .bytes = report_size);
        qry_member_append(gated_name, gated_bytes, platform_text_size(&verdicts.gated), QRY_ORDINARY);
        qry_member_append(report_name, whole_report, whole_report_size, QRY_ORDINARY);
        // the refusals that the teacher reads, passed even where there are none. Thus the teacher knows that the
        // program read this round
        if (gated_list_name != NULL)
        {
            qry_member_append(gated_list_name, listed_bytes, platform_text_size(&verdicts.listed), QRY_ORDINARY);
        }
        // the probes read clear, passed even where there are none. Thus the teacher knows that the program read the
        // round
        if (read_name != NULL)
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
    for (size_t code = 0u; code < whole_codes.count; code += 1u)
    {
        msq_frame_free(&whole_frames[code]);
    }
    for (size_t piece = 0u; piece < pieces.count; piece += 1u)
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
