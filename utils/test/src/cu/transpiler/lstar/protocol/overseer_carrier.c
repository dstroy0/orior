// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// overseer_carrier.c: a carrier for the checks of the overseer, the scheduler and the frame round. It reaches no part.
// It also stands in for the pop and the cross of the airlock. A `--gated <name>` after the mode of a carrier names the
// gated list that a carrier reads. This carrier does not read it.
//
// The modes of the carrier:
//
// - `refuse`: the carrier gives the answer of a part that refused the question and stayed whole. The answer has the
//   accounts that a refusal carries (cubin_run.c).
// - `hang`: the carrier outlasts its time and answers nothing.
// - `pop`: the pop pops nothing and ends clean.
// - `keyed`, with a round's list: the pop gives each question of its list the block of the gate's key rule as its
//   answer (OVERSEER_CARRIER_KEYED). Then it ends clean (overseer_check).
// - `reached`, with a round's list: the pop gives each question of its list the block of the gate's rule 6 as its
//   answer (OVERSEER_CARRIER_REACHED). Then it ends clean (overseer_check).
// - `panic`, with a round's list: the carrier gives one record of its start. It puts a panic on the line in place of
//   the answer of the first question. Then it ends with code 3, as a carrier that lost its mind. The check that gives
//   it a round holds that the channel carries nothing after it (scheduler_check).
// - `frame`, with a round's list: the carrier answers each question as a part answers a question of the frame. The
//   encoding at the probe place sets the answer (overseer_carrier.h, frame_round_check).
// - `frame_halt <starts>`, with a round's list: the first `starts` starts of the run each answer as `frame` does. Each
//   later start puts a panic on the line as `panic` does, and the line halts the run (halted_round_check).
// - `fault`, with a round's list: the first start answers the questions of its list before the question
//   OVERSEER_CARRIER_FAULT_AT, each case with the mark 1. That question gets the refusal of a launch that faulted the
//   part, put on the line as a panic. Then the carrier ends clean, as cubin_run ends after a fault. Each later start
//   answers every question of its list, each case with the mark 2 (scheduler_check).
// - `fault_address`, with a round's list: the carrier answers as `fault` does. The refusal of its fault reads the
//   cause as an address that the question reached. Thus the conference does not find a clean refusal, and its
//   decision stops the run (scheduler_check).
// - `follow`, with a round's list: the carrier gives one record of its start. It answers each question of the round,
//   each case with the mark 3, and passes QRY_ROUND_CARRIED. It then carries each later list of the run in the same
//   way. At QRY_ROUND_END, it gives one record of its end and ends clean (scheduler_check).
//
// Each mode with a round's list takes `--follow <list>` in place of `--list <list>`. Each mode but `follow` carries the
// one list and ends.
//
// The modes of the cross. The words of the cross start with the round's list:
//
// - `cross`: the cross gives an empty gated list.
// - `unread`: the cross ends as a cross that did not read.
// - `silent`: the cross gives nothing and ends clean (run_channel.h).
// - `registers`: the cross gives an empty gated list. It refuses each question of fewer than OVERSEER_CARRIER_CLEARING
//   registers, for a register past its count. Each refusal that it gives the teacher names that count.
// - `illegal`: the cross refuses each question for an instruction that no count clears.
// - `clear`: the cross gives an empty gated list and refuses nothing. It reads the probe of each question clear, as the
//   encoding OVERSEER_CARRIER_CLEAR_LOW and OVERSEER_CARRIER_CLEAR_HIGH, and gives each reading in its read list.
//
// A cross that refuses some questions ends as the cross does.
//
//     overseer_carrier refuse|hang [--gated <name>] <code> <registers> <cases> <answers> <probe>
//
//     overseer_carrier pop ... --list <list>
//
//     overseer_carrier panic [--gated <name>] --list <list>
//
//     overseer_carrier frame [--gated <name>] --list <list>
//
//     overseer_carrier frame_halt <starts> [--gated <name>] --list <list>
//
//     overseer_carrier fault [--gated <name>] --list <list>
//
//     overseer_carrier fault_address [--gated <name>] --list <list>
//
//     overseer_carrier keyed|reached --list <list>
//
//     overseer_carrier follow [--gated <name>] --follow <list>
//
//     overseer_carrier <list> cross|unread|silent|registers|illegal|clear <gated> [<refusals> [<read>]]
//
// The exit code is 0 where the carrier answered, popped, crossed or outlasted its time. It is 1 where the carrier
// could not give the answer. It is 2 where the words are none of these, or where the cross did not read. It is 3 where
// the carrier panicked as the words asked.
#if !defined(_POSIX_C_SOURCE) && !defined(_WIN32)
// nanosleep is POSIX, outside strict C11
#define _POSIX_C_SOURCE 200809L
#endif
#include "overseer_carrier.h"
#include "../../../../../../../includes/base/error_frame/error_note.h"
#include "../../../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../src/cu/transpiler/lstar/protocol/khw_learn/frame_relation.h"
#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"

#include "cellularum_laboro/cellularum_laboro.h"

#if defined(_WIN32)
#include <windows.h>
#else

#endif

// the seconds `hang` outlasts, past any time overseer_check gives a question
#define OVERSEER_CARRIER_HANG_SECONDS 5u
// the count of registers that clears a refusal the `registers` cross reports, R40 the register it reads
#define OVERSEER_CARRIER_CLEARING 41u

// the record that the carrier of `panic` gives at each start, and the panic that it puts on the line
#define OVERSEER_CARRIER_STARTED "carrier_started"
#define OVERSEER_CARRIER_PANIC                                                                                         \
    "carrier: the part faulted on the first question of the list, and the carrier lost its mind\n"

// the record that the carrier of `fault` gives as it faults. A start that finds it is a start after the fault
#define OVERSEER_CARRIER_FAULTED "carrier_faulted"
// the record that the carrier of `fault_address` gives as it faults
#define OVERSEER_CARRIER_FAULTED_ADDRESS "carrier_faulted_address"
// the record that the carrier of `frame_halt` gives at each start that answers its list
#define OVERSEER_CARRIER_FRAMED "carrier_framed"
// the record that the carrier of `follow` gives as it reads the end of its rounds
#define OVERSEER_CARRIER_ENDED "carrier_ended"

// the refusal and its accounts, as cubin_run reports them after a launch that faulted the part. Each account reads the
// cause as the question's own instruction
static const char s_faulted[] =
    "refused CUDA_ERROR_ILLEGAL_INSTRUCTION the part faulted\n"
    "proctor: the launch of question.bin, 32 bytes of code, 16 registers, 32 threads in 1 blocks over 1 cases, 0 "
    "launches timed after it, was refused, the part faulted: the driver's status CUDA_ERROR_ILLEGAL_INSTRUCTION (715); "
    "cause instruction\n"
    "listener: the part stamped 1 Xid critical errors against the launch, Xid 13; cause instruction\n";

// the refusal and its accounts, as cubin_run reports them after a launch that faulted the part on an address. The
// proctor reads the cause as an address, and the listener as the instruction
static const char s_faulted_address[] =
    "refused CUDA_ERROR_ILLEGAL_ADDRESS the part faulted\n"
    "proctor: the launch of question.bin, 32 bytes of code, 16 registers, 32 threads in 1 blocks over 1 cases, 0 "
    "launches timed after it, was refused, the part faulted: the driver's status CUDA_ERROR_ILLEGAL_ADDRESS (700); "
    "cause address\n"
    "listener: the part stamped 1 Xid critical errors against the launch, Xid 13; cause instruction\n";

// the refusal and its accounts, as the carrier reports them after a launch the part refused
static const char s_refused[] =
    "refused CUDA_ERROR_ILLEGAL_ADDRESS\n"
    "proctor: the launch of question.bin, 32 bytes of code, 16 registers, 32 threads in 1 blocks over 1 cases, 0 "
    "launches timed after it, was refused, the part left whole: the driver's status CUDA_ERROR_ILLEGAL_ADDRESS (700); "
    "cause address\n"
    "listener: the part stamped 1 Xid critical errors against the launch, Xid 31; cause address\n"
    "gate: the code read safe, its register fields bound by 16; the gated list loaded; the code contains no probe\n";

// The refusals of the cross `mode`, `registers` or `illegal`, over the list `list_name` of the run. The call gives them
// as `gated_list_name`, and an empty gated list as `gated_name`. The return is 1 where it refused some and 0 where it
// refused none. It is 2 where the call did not have the list or a blob
static int overseer_carrier_gated(const char *mode, const char *list_name, const char *gated_name,
                                  const char *gated_list_name)
{
    const unsigned char *list = EMBED_NULL;
    unsigned long long size = 0ULL;
    if (!qry_member_blob(list_name, &list, &size, EMBED_NULL) ||
        (qry_member_append(gated_name, "", 0ULL, QRY_ORDINARY) == 0ULL))
    {
        return 2;
    }
    const int illegal = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = mode, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                    .other = "illegal", .ci = EMBED_FALSE));
    char gated_text[4096];
    embed_word length = 0u;
    for (unsigned long long at = 0ULL; at < size;)
    {
        // Explicit cast reads the found place as the bytes of the list
        const unsigned char *const end = (const unsigned char *)EMBED_CALL(
            memor.chr, MemoriaCfg, .src = list + at, .bytes = (embed_word)(size - at), .val = '\n');
        const embed_word line_length = (end != EMBED_NULL) ? (embed_word)(end - (list + at)) : (embed_word)(size - at);
        char line[512];
        {
            VerbaLinea buffer_line = mmgr_line_over(line, EMBED_SIZEOF(line));
            mmgr_line_put_max(&buffer_line, (const char *)(list + at), (embed_word)((int)line_length));
            (void)mmgr_line_finish(&buffer_line);
        }
        at += (unsigned long long)line_length + 1ULL;
        char code[256];
        char cases[256];
        char answers[256];
        unsigned int registers = 0u;
        PlatformFields scanned;
        if ((!(platform_fields_text(&scanned, line) && platform_field_word(&scanned, code, 256u) &&
               platform_field_u32(&scanned, &registers) && platform_field_word(&scanned, cases, 256u) &&
               platform_field_word(&scanned, answers, 256u))) ||
            (!illegal && (registers >= OVERSEER_CARRIER_CLEARING)))
        {
            continue;
        }
        answers[EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = answers, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                           .other = ".")] = '\0';
        VerbaLinea formed_line_1;
        VerbaLinea formed_line_2;
        const int written =
            illegal ? (formed_line_1 = mmgr_line_over(gated_text + length, EMBED_SIZEOF(gated_text) - length),
                       mmgr_line_put(&formed_line_1, answers),
                       mmgr_line_put(&formed_line_1, " 0 the stand-in reads an illegal instruction\n"),
                       (void)mmgr_line_finish(&formed_line_1), (int)formed_line_1.at)
                    : (formed_line_2 = mmgr_line_over(gated_text + length, EMBED_SIZEOF(gated_text) - length),
                       mmgr_line_put(&formed_line_2, answers), mmgr_line_put(&formed_line_2, " "),
                       mmgr_line_decimal(&formed_line_2, OVERSEER_CARRIER_CLEARING, 1u),
                       mmgr_line_put(&formed_line_2, " the stand-in reads R40, past the "),
                       mmgr_line_decimal(&formed_line_2, registers, 1u),
                       mmgr_line_put(&formed_line_2, " registers its kernel allots\n"),
                       (void)mmgr_line_finish(&formed_line_2), (int)formed_line_2.at);
        // the line of a refusal fits the room of the refusals, and its length is not negative
        length +=
            ((written > 0) && ((embed_word)written < (EMBED_SIZEOF(gated_text) - length))) ? (embed_word)written : 0u;
    }
    if (qry_member_append(gated_list_name, gated_text, (unsigned long long)length, QRY_ORDINARY) == 0ULL)
    {
        return 2;
    }
    return (length != 0u) ? 1 : 0;
}

// The questions of the list `list_name` of the run, read by the `keyed` or `reached` pop or the `clear` cross. Where
// `read_name` is EMBED_NULL, the call is the pop. It gives the answers of each question the block `blocked` of
// `blocked_size` bytes. Else the call is the cross. It gives one line for each question in the read list `read_name`:
// the stem of its answers, an operation and the encoding that it reads clear.
//
// The return is 0 where the call gave each, and 1 where it did not have the list or could not give one
static int overseer_carrier_keyed(const char *list_name, const char *read_name, const char *blocked,
                                  embed_word blocked_size)
{
    const unsigned char *list = EMBED_NULL;
    unsigned long long size = 0ULL;
    if (!qry_member_blob(list_name, &list, &size, EMBED_NULL))
    {
        return 1;
    }
    char read_text[4096];
    VerbaLinea read_line = mmgr_line_over(read_text, EMBED_SIZEOF(read_text));
    for (unsigned long long at = 0ULL; at < size;)
    {
        // Explicit cast reads the found place as the bytes of the list
        const unsigned char *const end = (const unsigned char *)EMBED_CALL(
            memor.chr, MemoriaCfg, .src = list + at, .bytes = (embed_word)(size - at), .val = '\n');
        const embed_word line_length = (end != EMBED_NULL) ? (embed_word)(end - (list + at)) : (embed_word)(size - at);
        char line[512];
        {
            VerbaLinea buffer_line = mmgr_line_over(line, EMBED_SIZEOF(line));
            mmgr_line_put_max(&buffer_line, (const char *)(list + at), (embed_word)((int)line_length));
            (void)mmgr_line_finish(&buffer_line);
        }
        at += (unsigned long long)line_length + 1ULL;
        char code[256];
        char cases[256];
        char answers[256];
        unsigned int registers = 0u;
        PlatformFields scanned;
        if (!(platform_fields_text(&scanned, line) && platform_field_word(&scanned, code, 256u) &&
              platform_field_u32(&scanned, &registers) && platform_field_word(&scanned, cases, 256u) &&
              platform_field_word(&scanned, answers, 256u)))
        {
            continue;
        }
        if (read_name == EMBED_NULL)
        {
            if (qry_member_append(answers, blocked, blocked_size, QRY_ORDINARY) == 0ULL)
            {
                return 1;
            }
            continue;
        }
        answers[EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = answers, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                           .other = ".")] = '\0';
        mmgr_line_put(&read_line, answers);
        mmgr_line_put(&read_line, " IMAD ");
        mmgr_line_hex(&read_line, OVERSEER_CARRIER_CLEAR_LOW, 16u);
        mmgr_line_ch(&read_line, ' ');
        mmgr_line_hex(&read_line, OVERSEER_CARRIER_CLEAR_HIGH, 16u);
        mmgr_line_ch(&read_line, '\n');
    }
    return ((read_name == EMBED_NULL) ||
            (mmgr_line_ok(&read_line) && (qry_member_append(read_name, read_text, read_line.at, QRY_ORDINARY) != 0ULL)))
               ? 0
               : 1;
}

// The questions of the list `list_name` of the run. The call answers each as a part answers a question of the frame.
// It reads the instruction at the probe place of each code. Each case of the lane encoding answers the lane of its
// thread, and each case of the block encoding answers the block (overseer_carrier.h). Each case of every other encoding
// answers the fill word, as an exit leaves it. Thread t carries case t.
//
// The return is 0 where the call answered each question. It is 1 where it did not have a blob, or could not give an
// answer
static int overseer_carrier_framed(const char *list_name)
{
    static const unsigned int s_no_word[2] = {0u, 0u};
    static char s_answered_text[16u + (RUN_CASES_MAX * 17u)];
    const unsigned char *list = EMBED_NULL;
    unsigned long long size = 0ULL;
    if (!qry_member_blob(list_name, &list, &size, EMBED_NULL))
    {
        return 1;
    }
    for (unsigned long long at = 0ULL; at < size;)
    {
        // Explicit cast reads the found place as the bytes of the list
        const unsigned char *const end = (const unsigned char *)EMBED_CALL(
            memor.chr, MemoriaCfg, .src = list + at, .bytes = (embed_word)(size - at), .val = '\n');
        const embed_word line_length = (end != EMBED_NULL) ? (embed_word)(end - (list + at)) : (embed_word)(size - at);
        char line[512];
        {
            VerbaLinea buffer_line = mmgr_line_over(line, EMBED_SIZEOF(line));
            mmgr_line_put_max(&buffer_line, (const char *)(list + at), (embed_word)((int)line_length));
            (void)mmgr_line_finish(&buffer_line);
        }
        at += (unsigned long long)line_length + 1ULL;
        char code_name[256];
        char cases_name[256];
        char answers_name[256];
        unsigned int registers = 0u;
        unsigned int place = 0u;
        PlatformFields scanned;
        if (!(platform_fields_text(&scanned, line) && platform_field_word(&scanned, code_name, 256u) &&
              platform_field_u32(&scanned, &registers) && platform_field_word(&scanned, cases_name, 256u) &&
              platform_field_word(&scanned, answers_name, 256u) && platform_field_u32(&scanned, &place)))
        {
            continue;
        }
        const unsigned char *code = EMBED_NULL;
        unsigned long long code_size = 0ULL;
        const unsigned char *cases = EMBED_NULL;
        unsigned long long cases_size = 0ULL;
        if (!qry_member_blob(code_name, &code, &code_size, EMBED_NULL) ||
            !qry_member_blob(cases_name, &cases, &cases_size, EMBED_NULL) ||
            ((((unsigned long long)place + 1ULL) * 16ULL) > code_size))
        {
            return 1;
        }
        // the words of the instruction, the first byte lowest, as the teacher writes them
        const unsigned long long low =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &code[place * 16u], .width = MMGR_ENDIAN_64);
        const unsigned long long high =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &code[(place * 16u) + 8u], .width = MMGR_ENDIAN_64);
        const unsigned int relation =
            ((low == OVERSEER_CARRIER_LANE_LOW) && (high == OVERSEER_CARRIER_LANE_HIGH))     ? (unsigned int)FRAME_LANE
            : ((low == OVERSEER_CARRIER_BLOCK_LOW) && (high == OVERSEER_CARRIER_BLOCK_HIGH)) ? (unsigned int)FRAME_BLOCK
                                                                                             : (unsigned int)FRAME_EXIT;
        // the cases: one line each
        unsigned int case_count = 0u;
        for (unsigned long long case_at = 0ULL; case_at < cases_size;)
        {
            // Explicit cast reads the found place as the bytes of the cases
            const unsigned char *const case_end =
                (const unsigned char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = cases + case_at,
                                                  .bytes = (embed_word)(cases_size - case_at), .val = '\n');
            case_at = (case_end != EMBED_NULL) ? ((unsigned long long)(case_end - cases) + 1ULL) : cases_size;
            case_count += 1u;
        }
        VerbaLinea answered_line = mmgr_line_over(s_answered_text, EMBED_SIZEOF(s_answered_text));
        mmgr_line_put(&answered_line, "answered");
        for (unsigned int thread = 0u; (thread < case_count) && (thread < RUN_CASES_MAX); thread += 1u)
        {
            unsigned long long answer = 0ULL;
            (void)frame_answer(relation, thread, s_no_word, 0ULL, &answer);
            mmgr_line_ch(&answered_line, ' ');
            mmgr_line_hex(&answered_line, answer, 0u);
        }
        mmgr_line_ch(&answered_line, '\n');
        if (!mmgr_line_ok(&answered_line) ||
            (qry_member_append(answers_name, s_answered_text, answered_line.at, QRY_ORDINARY) == 0ULL))
        {
            return 1;
        }
    }
    return 0;
}

// The questions of the list `list_name` of the run, carried as `frame_halt` carries them. The call counts the records
// OVERSEER_CARRIER_FRAMED in the run. Where they are fewer than `starts_text` gives, the call answers the list as
// `frame` does and passes one more record. Otherwise it puts a panic on the line in place of the first answer.
//
// The return is 0 where the call answered the list, and 3 where it panicked. It is 1 where it could not do either, and
// 2 where `starts_text` is not a count
static int overseer_carrier_frame_halted(const char *starts_text, const char *list_name)
{
    static unsigned char s_framed[4096];
    unsigned int starts = 0u;
    PlatformFields scanned;
    if (!(platform_fields_text(&scanned, starts_text) && platform_field_u32(&scanned, &starts)))
    {
        return 2;
    }
    const unsigned long long size = qry_member_gathered(OVERSEER_CARRIER_FRAMED, s_framed, EMBED_SIZEOF(s_framed));
    if (size == QRY_MEMBER_UNREAD)
    {
        return 1;
    }
    // each record is one line, and the call jumps from the end of one line to the end of the next
    unsigned int framed = 0u;
    for (unsigned long long at = 0ULL; at < size; framed += 1u)
    {
        // Explicit cast reads the found place as the bytes of the records
        const unsigned char *const end = (const unsigned char *)EMBED_CALL(
            memor.chr, MemoriaCfg, .src = s_framed + at, .bytes = (embed_word)(size - at), .val = '\n');
        at = (end != EMBED_NULL) ? ((unsigned long long)(end - s_framed) + 1ULL) : size;
    }
    if (framed < starts)
    {
        return ((overseer_carrier_framed(list_name) != 0) ||
                (qry_member_append(OVERSEER_CARRIER_FRAMED, "framed\n", 7ULL, QRY_ORDINARY) == 0ULL))
                   ? 1
                   : 0;
    }
    return (qry_member_append(QRY_PANIC_CALL, OVERSEER_CARRIER_PANIC, EMBED_SIZEOF(OVERSEER_CARRIER_PANIC) - 1u,
                              QRY_PANIC) == 0ULL)
               ? 1
               : 3;
}

// The answer of one question, its cases the blob `cases_name` of the run: `answered`, then `mark` for each case. The
// call passes it as the blob `answers_name`. The return is 0, or 1 where it did not have the cases or could not give
// the answer
static int overseer_carrier_answered(const char *cases_name, const char *answers_name, unsigned long long mark)
{
    static char s_answered_text[16u + (RUN_CASES_MAX * 17u)];
    const unsigned char *cases = EMBED_NULL;
    unsigned long long cases_size = 0ULL;
    if (!qry_member_blob(cases_name, &cases, &cases_size, EMBED_NULL))
    {
        return 1;
    }
    // the cases: one line each
    unsigned int case_count = 0u;
    for (unsigned long long case_at = 0ULL; case_at < cases_size;)
    {
        // Explicit cast reads the found place as the bytes of the cases
        const unsigned char *const case_end = (const unsigned char *)EMBED_CALL(
            memor.chr, MemoriaCfg, .src = cases + case_at, .bytes = (embed_word)(cases_size - case_at), .val = '\n');
        case_at = (case_end != EMBED_NULL) ? ((unsigned long long)(case_end - cases) + 1ULL) : cases_size;
        case_count += 1u;
    }
    VerbaLinea answered_line = mmgr_line_over(s_answered_text, EMBED_SIZEOF(s_answered_text));
    mmgr_line_put(&answered_line, "answered");
    for (unsigned int thread = 0u; (thread < case_count) && (thread < RUN_CASES_MAX); thread += 1u)
    {
        mmgr_line_ch(&answered_line, ' ');
        mmgr_line_hex(&answered_line, mark, 0u);
    }
    mmgr_line_ch(&answered_line, '\n');
    return (!mmgr_line_ok(&answered_line) ||
            (qry_member_append(answers_name, s_answered_text, answered_line.at, QRY_ORDINARY) == 0ULL))
               ? 1
               : 0;
}

// The questions of the list `list_name` of the run, carried as `fault` carries them. A start that does not find the
// record `faulted_name` in the run gives the mark 1 to each question before OVERSEER_CARRIER_FAULT_AT. It gives that
// question the refusal `refusal` of `refusal_size` bytes as a panic, passes `faulted_name`, and stops. A start that
// finds the record answers each question of its list with the mark 2.
//
// The return is 0 where the call answered as it must. It is 1 where it did not have a blob, or could not give an
// answer
static int overseer_carrier_faulting(const char *list_name, const char *refusal, unsigned long long refusal_size,
                                     const char *faulted_name)
{
    const unsigned char *list = EMBED_NULL;
    unsigned long long size = 0ULL;
    const unsigned char *faulted = EMBED_NULL;
    unsigned long long faulted_size = 0ULL;
    if (!qry_member_blob(list_name, &list, &size, EMBED_NULL) ||
        (qry_member_append(OVERSEER_CARRIER_STARTED, "started\n", 8ULL, QRY_ORDINARY) == 0ULL))
    {
        return 1;
    }
    const int after_fault = qry_member_blob(faulted_name, &faulted, &faulted_size, EMBED_NULL);
    const unsigned long long mark = after_fault ? OVERSEER_CARRIER_MARK_AFTER : OVERSEER_CARRIER_MARK_BEFORE;
    unsigned int question = 0u;
    for (unsigned long long at = 0ULL; at < size; question += 1u)
    {
        // Explicit cast reads the found place as the bytes of the list
        const unsigned char *const end = (const unsigned char *)EMBED_CALL(
            memor.chr, MemoriaCfg, .src = list + at, .bytes = (embed_word)(size - at), .val = '\n');
        const embed_word line_length = (end != EMBED_NULL) ? (embed_word)(end - (list + at)) : (embed_word)(size - at);
        char line[512];
        {
            VerbaLinea buffer_line = mmgr_line_over(line, EMBED_SIZEOF(line));
            mmgr_line_put_max(&buffer_line, (const char *)(list + at), (embed_word)((int)line_length));
            (void)mmgr_line_finish(&buffer_line);
        }
        at += (unsigned long long)line_length + 1ULL;
        char code_name[256];
        char cases_name[256];
        char answers_name[256];
        unsigned int registers = 0u;
        PlatformFields scanned;
        if (!(platform_fields_text(&scanned, line) && platform_field_word(&scanned, code_name, 256u) &&
              platform_field_u32(&scanned, &registers) && platform_field_word(&scanned, cases_name, 256u) &&
              platform_field_word(&scanned, answers_name, 256u)))
        {
            continue;
        }
        if (!after_fault && (question == OVERSEER_CARRIER_FAULT_AT))
        {
            return ((qry_member_append(answers_name, refusal, refusal_size, QRY_PANIC) == 0ULL) ||
                    (qry_member_append(faulted_name, "faulted\n", 8ULL, QRY_ORDINARY) == 0ULL))
                       ? 1
                       : 0;
        }
        if (overseer_carrier_answered(cases_name, answers_name, mark) != 0)
        {
            return 1;
        }
    }
    return 0;
}

// 1 where the name of `record` is `name`
static int overseer_carrier_named(const QryRecord *record, const char *name)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    return (record->name_length == length) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = QRY_RECORD_NAME(record), .other = name, .bytes = length) == 0);
}

// The rounds of the list `list_name` of the run, carried as `follow` carries them. The call gives one record of its
// start. It answers each question of a round with the mark OVERSEER_CARRIER_MARK_FOLLOWED, and then passes
// QRY_ROUND_CARRIED. The next record of the list is the next round. At QRY_ROUND_END, the call gives one record of its
// end and stops.
//
// The return is 0 where the call answered each round and read the end. It is 1 where it did not have a blob, or could
// not give an answer
static int overseer_carrier_following(const char *list_name)
{
    QryShared *const run = qry_member_run();
    const QryRecord *list = EMBED_NULL;
    unsigned long long place = 0ULL;
    if ((run == EMBED_NULL) || !qry_member_latest(list_name, &list, &place) ||
        (qry_member_append(OVERSEER_CARRIER_STARTED, "started\n", 8ULL, QRY_ORDINARY) == 0ULL))
    {
        return 1;
    }
    unsigned long long at = place + 1ULL;
    while (list != EMBED_NULL)
    {
        const unsigned char *const bytes = QRY_RECORD_BLOB(list);
        const unsigned long long size = list->blob_length;
        for (unsigned long long line_at = 0ULL; line_at < size;)
        {
            // Explicit cast reads the found place as the bytes of the list
            const unsigned char *const end = (const unsigned char *)EMBED_CALL(
                memor.chr, MemoriaCfg, .src = bytes + line_at, .bytes = (embed_word)(size - line_at), .val = '\n');
            const embed_word line_length =
                (end != EMBED_NULL) ? (embed_word)(end - (bytes + line_at)) : (embed_word)(size - line_at);
            char line[512];
            {
                VerbaLinea buffer_line = mmgr_line_over(line, EMBED_SIZEOF(line));
                mmgr_line_put_max(&buffer_line, (const char *)(bytes + line_at), (embed_word)((int)line_length));
                (void)mmgr_line_finish(&buffer_line);
            }
            line_at += (unsigned long long)line_length + 1ULL;
            char code_name[256];
            char cases_name[256];
            char answers_name[256];
            unsigned int registers = 0u;
            PlatformFields scanned;
            if (platform_fields_text(&scanned, line) && platform_field_word(&scanned, code_name, 256u) &&
                platform_field_u32(&scanned, &registers) && platform_field_word(&scanned, cases_name, 256u) &&
                platform_field_word(&scanned, answers_name, 256u) &&
                (overseer_carrier_answered(cases_name, answers_name, OVERSEER_CARRIER_MARK_FOLLOWED) != 0))
            {
                return 1;
            }
        }
        if (qry_member_append(QRY_ROUND_CARRIED, "carried\n", 8ULL, QRY_ORDINARY) == 0ULL)
        {
            return 1;
        }
        // the wait for the next round or the end, a read of the run each millisecond
        list = EMBED_NULL;
        int ended = 0;
        while ((list == EMBED_NULL) && !ended && qry_member_viewed_writing(run))
        {
            const QryRecord *record = EMBED_NULL;
            if (!qry_member_read(&at, &record))
            {
                platform_paused(1ULL);
                continue;
            }
            list = overseer_carrier_named(record, list_name) ? record : EMBED_NULL;
            ended = overseer_carrier_named(record, QRY_ROUND_END);
        }
        if (ended)
        {
            return (qry_member_append(OVERSEER_CARRIER_ENDED, "ended\n", 6ULL, QRY_ORDINARY) == 0ULL) ? 1 : 0;
        }
    }
    return 0;
}

// 1 where the words end with the list of a round, `--list <list>` or `--follow <list>`, after a mode in words[1]
static int overseer_carrier_listed(int count, char **words, const char *mode)
{
    return (count >= 4) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[1], .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = mode,
                      .ci = EMBED_FALSE) &&
           (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[count - 2], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "--list", .ci = EMBED_FALSE) ||
            EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[count - 2], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "--follow", .ci = EMBED_FALSE));
}

// The wait of a carrier on standby (`--standby <serial> <place>`) for its call, as orior_cubin_run waits. The call
// reads the run from <place> on. The record QRY_STANDBY_CALLED with the text <serial> calls it, and the return is 1.
// The record QRY_STANDBY_END, or a writer that stops, ends it, and the return is 0
static int overseer_carrier_standby_called(const char *serial, const char *place_text)
{
    QryShared *const run = qry_member_run();
    const embed_word length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = serial, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    unsigned long long at =
        EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = place_text, .end = EMBED_NULL, .base = 10);
    while ((run != EMBED_NULL) && qry_member_viewed_writing(run))
    {
        const QryRecord *record = EMBED_NULL;
        if (!qry_member_read(&at, &record))
        {
            platform_paused(1ULL);
            continue;
        }
        if (overseer_carrier_named(record, QRY_STANDBY_CALLED) && (record->blob_length == length) &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = QRY_RECORD_BLOB(record), .other = serial, .bytes = length) == 0))
        {
            return 1;
        }
        if (overseer_carrier_named(record, QRY_STANDBY_END))
        {
            return 0;
        }
    }
    return 0;
}

int program_main(int count, char **words)
{
    // a carrier on standby waits for its call, then carries as the words after the standby's own words say
    if ((count >= 5) && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[1], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                   .other = "--standby", .ci = EMBED_FALSE))
    {
        if (!overseer_carrier_standby_called(words[2], words[3]))
        {
            return QRY_STANDBY_UNCARRIED;
        }
        words[3] = words[0];
        words += 3;
        count -= 3;
    }
    else if (qry_member_run() != EMBED_NULL)
    {
        // a carrier that is not on standby holds what it needs from its start, and passes QRY_CARRIER_OPENED as
        // orior_cubin_run does
        (void)qry_member_append(QRY_CARRIER_OPENED, "", 0ULL, QRY_ORDINARY);
    }
    if (overseer_carrier_listed(count, words, "follow"))
    {
        return overseer_carrier_following(words[count - 1]);
    }
    // each mode below carries one list and ends. With --follow, its end ends the round as a carrier that ended does
    if (overseer_carrier_listed(count, words, "fault"))
    {
        // the fault carrier gates nothing, and it does not read the gated list before the round's list
        return overseer_carrier_faulting(words[count - 1], s_faulted, EMBED_SIZEOF(s_faulted) - 1u,
                                         OVERSEER_CARRIER_FAULTED);
    }
    if (overseer_carrier_listed(count, words, "fault_address"))
    {
        // the carrier gates nothing, and it does not read the gated list before the round's list
        return overseer_carrier_faulting(words[count - 1], s_faulted_address, EMBED_SIZEOF(s_faulted_address) - 1u,
                                         OVERSEER_CARRIER_FAULTED_ADDRESS);
    }
    if (overseer_carrier_listed(count, words, "frame"))
    {
        // the frame carrier gates nothing, and it does not read the gated list before the round's list
        return overseer_carrier_framed(words[count - 1]);
    }
    if (overseer_carrier_listed(count, words, "frame_halt") && (count >= 5))
    {
        // the carrier gates nothing, and it does not read the gated list before the round's list
        return overseer_carrier_frame_halted(words[2], words[count - 1]);
    }
    if (overseer_carrier_listed(count, words, "keyed"))
    {
        return overseer_carrier_keyed(words[count - 1], EMBED_NULL, OVERSEER_CARRIER_KEYED,
                                      EMBED_SIZEOF(OVERSEER_CARRIER_KEYED) - 1u);
    }
    if (overseer_carrier_listed(count, words, "reached"))
    {
        return overseer_carrier_keyed(words[count - 1], EMBED_NULL, OVERSEER_CARRIER_REACHED,
                                      EMBED_SIZEOF(OVERSEER_CARRIER_REACHED) - 1u);
    }
    if ((count >= 2) && (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[1], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                    .other = "pop", .ci = EMBED_FALSE)))
    {
        return 0;
    }
    if ((count >= 2) && (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[1], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                    .other = "panic", .ci = EMBED_FALSE)))
    {
        // the carrier does not read the gated list or the round's list. The panic answers the first question, what
        // it is
        QryShared *const run = qry_member_run();
        if ((run == EMBED_NULL) ||
            (qry_member_append(OVERSEER_CARRIER_STARTED, "started\n", 8ULL, QRY_ORDINARY) == 0ULL) ||
            (qry_member_append(QRY_PANIC_CALL, OVERSEER_CARRIER_PANIC, EMBED_SIZEOF(OVERSEER_CARRIER_PANIC) - 1u,
                               QRY_PANIC) == 0ULL))
        {
            {
                EngineNote engine_note;
                engine_note_begun(&engine_note);
                mmgr_line_put(&engine_note.line, "overseer_carrier: the panic could not be passed to the run");
                mmgr_line_ch(&engine_note.line, '\n');
                engine_note_written(&engine_note);
            }
            return 1;
        }
        return 3;
    }
    // the words of the cross: the list, the mode and the gated list. After them come the refusals and the read list
    // that the airlock names. This cross does not read those two
    if ((count >= 4) && (count <= 6) &&
        ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[2], .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "cross",
                     .ci = EMBED_FALSE)) ||
         (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[2], .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "unread",
                     .ci = EMBED_FALSE)) ||
         (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[2], .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "silent",
                     .ci = EMBED_FALSE)) ||
         (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[2], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                     .other = "registers", .ci = EMBED_FALSE)) ||
         (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[2], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                     .other = "illegal", .ci = EMBED_FALSE)) ||
         (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[2], .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "clear",
                     .ci = EMBED_FALSE))))
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[2], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "unread", .ci = EMBED_FALSE))
        {
            return 2;
        }
        QryShared *const run = qry_member_run();
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[2], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "clear", .ci = EMBED_FALSE))
        {
            // the empty gated list and no refusals before the read list
            return ((run == EMBED_NULL) || (count < 6) ||
                    (qry_member_append(words[3], "", 0ULL, QRY_ORDINARY) == 0ULL) ||
                    (qry_member_append(words[4], "", 0ULL, QRY_ORDINARY) == 0ULL) ||
                    (overseer_carrier_keyed(words[1], words[5], EMBED_NULL, 0u) != 0))
                       ? 2
                       : 0;
        }
        if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[2], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "registers", .ci = EMBED_FALSE)) ||
            (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[2], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "illegal", .ci = EMBED_FALSE)))
        {
            return ((run == EMBED_NULL) || (count < 5))
                       ? 2
                       : overseer_carrier_gated(words[2], words[1], words[3], words[4]);
        }
        if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[2], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "cross", .ci = EMBED_FALSE)) &&
            ((run == EMBED_NULL) || (qry_member_append(words[3], "", 0ULL, QRY_ORDINARY) == 0ULL)))
        {
            return 2;
        }
        return 0;
    }
    const int gated_mode =
        (count >= 4) && (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[2], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                    .other = "--gated", .ci = EMBED_FALSE));
    const int first = gated_mode ? 4 : 2;
    if (((count - first) != 5) ||
        ((!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[1], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                      .other = "refuse", .ci = EMBED_FALSE)) &&
         (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[1], .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "hang",
                      .ci = EMBED_FALSE))))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line,
                          "overseer_carrier refuse|hang [--gated <name>] <code> <registers> <cases> <answers> <probe>");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[1], .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "hang",
                   .ci = EMBED_FALSE))
    {
        platform_paused((unsigned long long)OVERSEER_CARRIER_HANG_SECONDS * 1000ULL);
        return 0;
    }
    QryShared *const run = qry_member_run();
    if ((run == EMBED_NULL) ||
        (qry_member_append(words[first + 3], s_refused, EMBED_SIZEOF(s_refused) - 1u, QRY_ORDINARY) == 0ULL))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "overseer_carrier: the answer could not be passed to the run");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 1;
    }
    return 0;
}
