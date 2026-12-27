// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// scheduler_check.c: the check of a round against P13 on the dry carrier of the run channel. The dry carrier writes
// each question in the order that the channel gives it, and answers none.
//
//   order      The scheduler puts first the question that settles the max entries. Two that settle as many keep
//              the order that the round gives them.
//
//   all        The scheduler puts every question of a round. A round past SCHEDULER_ROUND_MAX goes to more than
//              one process.
//
//   gated      A question that nothing carried answers nothing, and the round counts none answered.
//
//   halted     A carrier puts a panic on the line as it carries the first process of a round. Its ending ends that
//              process and answers the first question. The line blocks every question after it with its reason.
//              No second process starts, and the carrier runs once (overseer_carrier panic).
//
//   stopped    A decision on a panic stops the run. The channel refuses every question after it with that reason.
//              A clean refusal closes the line and stops nothing. The conference finds the instruction the cause,
//              and the carrier ended clean.
//
//   followed   One process carries two rounds. It answers a round, waits for the next, and ends as the channel
//              closes (overseer_carrier follow).
//
//   faulted    A process faults the part after it answered some questions. The channel lets go of those answers,
//              and a new process carries those questions again (overseer_carrier fault).
//
//   fault stop A process faults the part on an address after it answered some questions. The decision on the fault
//              stops the run. The channel lets go of those answers, and R stores none of them (overseer_carrier
//              fault_address).
//
//     scheduler_check <folder> [<overseer_carrier>]
//
// The dry channel appends every question to the run (qry_member.h). The check runs in a run of its own that QRY
// names, and reads the round back from it. The check runs the halted and faulted rounds where it has its carrier.
#include "../../../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../src/cu/transpiler/lstar/protocol/order/scheduler.h"
#include "../../../../../../../src/cu/transpiler/lstar/protocol/teacher/run_channel/run_channel.c"
#include "overseer_carrier.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

static unsigned int s_checks = 0u;
static unsigned int s_failed = 0u;

static void check_that(int passed, const char *what)
{
    s_checks += 1u;
    if (passed == 0)
    {
        s_failed += 1u;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  FAILED: ");
            mmgr_line_put(output_line, what);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
}

#define CHECK_QUESTIONS 300u
// the questions of the round that the faulted table splits
#define CHECK_SPLIT 20u
// the questions of the round that the faulting carrier carries
#define CHECK_FAULTED 8u
// the first question of the two rounds that the carrier that follows carries, each round CHECK_FAULTED questions
#define CHECK_FOLLOWED_AT 200u

// the records `name` of the run counted: each is one line
static unsigned int check_records_counted(const char *name)
{
    static unsigned char s_gathered[4096];
    const unsigned long long size = qry_member_gathered(name, s_gathered, EMBED_SIZEOF(s_gathered));
    unsigned int counted = 0u;
    for (unsigned long long at = 0ULL; (size != QRY_MEMBER_UNREAD) && (at < size); at += 1ULL)
    {
        counted += (s_gathered[at] == '\n') ? 1u : 0u;
    }
    return counted;
}

// The count of the records of `name` in the run, read from its start. A record with an empty blob counts too
static unsigned int check_named_counted(const char *name)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    unsigned long long at = 0ULL;
    const QryRecord *record = EMBED_NULL;
    unsigned int counted = 0u;
    while (qry_member_read(&at, &record))
    {
        counted +=
            ((record->name_length == length) &&
             (EMBED_CALL(memor.cmp, MemoriaCfg, .src = QRY_RECORD_NAME(record), .other = name, .bytes = length) == 0))
                ? 1u
                : 0u;
    }
    return counted;
}

// The number of each question on the list of the last round that the channel passed, read off the code of each in the
// run. The numbers go into `written`, at max `room` of them. The return is the count read
static unsigned int check_listed(unsigned int *written, unsigned int room)
{
    unsigned int written_count = 0u;
    const unsigned char *list = EMBED_NULL;
    unsigned long long list_size = 0ULL;
    const int listed = qry_member_blob("questions.txt", &list, &list_size, EMBED_NULL);
    check_that(listed, "the dry channel passed its list to the run's buffer");
    unsigned long long at_line = 0ULL;
    while (listed && (at_line < list_size) && (written_count < room))
    {
        const unsigned char *const line_end = (const unsigned char *)EMBED_CALL(
            memor.chr, MemoriaCfg, .src = list + at_line, .bytes = (embed_word)(list_size - at_line), .val = '\n');
        const embed_word line_length =
            (line_end != EMBED_NULL) ? (embed_word)(line_end - (list + at_line)) : (embed_word)(list_size - at_line);
        char line[256];
        const embed_word copied = (line_length < (EMBED_SIZEOF(line) - 1u)) ? line_length : (EMBED_SIZEOF(line) - 1u);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = line, .src = list + at_line, .bytes = copied);
        line[copied] = '\0';
        at_line += (unsigned long long)line_length + 1ULL;
        char code_name[256];
        const unsigned char *code = EMBED_NULL;
        unsigned long long code_size = 0ULL;
        PlatformFields scanned;
        if (((platform_fields_text(&scanned, line) && platform_field_word(&scanned, code_name, 256u))) &&
            qry_member_blob(code_name, &code, &code_size, EMBED_NULL) && (code_size >= 2ULL))
        {
            written[written_count] = (unsigned int)code[0] | ((unsigned int)code[1] << 8u);
            written_count += 1u;
        }
    }
    return written_count;
}

int program_main(int count, char **words)
{
    if ((count != 2) && (count != 3))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "scheduler_check <folder> [<overseer_carrier>]");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 2;
    }
    // the run the check runs in
    (void)words;
    check_that(qry_member_run() != EMBED_NULL, "the check runs in a run");
    // the airlock lets a round through only where the carrier reads a gated list (run_channel_checked). The dry
    // carrier reads none. The check names a list, and thus the round passes the airlock as a live round does
    const char *const carrier[] = {"dry", "--gated", "gated.txt", EMBED_NULL};
    check_that(run_channel_open(carrier, 1000000ULL) == 1, "the dry channel opens");
    RunQuestion *const pool = (RunQuestion *)platform_cell_cleared(
        CHECK_QUESTIONS, EMBED_SIZEOF(RunQuestion), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (pool == EMBED_NULL)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  no room for the questions");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 2;
    }
    static unsigned char s_code[CHECK_QUESTIONS][16];
    static unsigned int s_case_word[CHECK_QUESTIONS][RUN_IN_WORDS];
    static unsigned long long s_case_answered[CHECK_QUESTIONS];
    RunQuestion *question[CHECK_QUESTIONS];
    unsigned int settles[CHECK_QUESTIONS];
    // the code of each question holds its own number. Thus the order on the list shows when the channel put each
    for (unsigned int at = 0u; at < CHECK_QUESTIONS; at += 1u)
    {
        s_code[at][0] = (unsigned char)(at & 0xffu);
        s_code[at][1] = (unsigned char)(at >> 8u);
        pool[at].code = s_code[at];
        pool[at].code_size = 16ULL;
        pool[at].registers = 8u;
        pool[at].cases = 1u;
        pool[at].word = &s_case_word[at];
        pool[at].answered = &s_case_answered[at];
        question[at] = &pool[at];
        // every seventh question settles three entries, the rest one
        settles[at] = ((at % 7u) == 0u) ? 3u : 1u;
    }
    const unsigned int answered = scheduler_round(question, settles, CHECK_QUESTIONS);
    run_channel_close();
    check_that(answered == 0u, "a round nothing carried answers nothing");
    unsigned int gated = 0u;
    for (unsigned int at = 0u; at < CHECK_QUESTIONS; at += 1u)
    {
        gated += (pool[at].outcome == RUN_GATED) ? 1u : 0u;
    }
    check_that(gated == CHECK_QUESTIONS, "every question of the round is put, and reads gated");

    // the order the dry channel passed them in, read back off each question's code in the run
    unsigned int written[CHECK_QUESTIONS];
    const unsigned int written_count = check_listed(written, CHECK_QUESTIONS);
    check_that(written_count == CHECK_QUESTIONS, "the dry channel passed every question of the round");
    // in each process, the questions that settle three come first, in the order of the round, then the rest
    int ordered = 1;
    for (unsigned int first = 0u; first < written_count; first += SCHEDULER_ROUND_MAX)
    {
        const unsigned int last =
            ((first + SCHEDULER_ROUND_MAX) < written_count) ? (first + SCHEDULER_ROUND_MAX) : written_count;
        for (unsigned int at = first + 1u; at < last; at += 1u)
        {
            const unsigned int before = written[at - 1u];
            const unsigned int now = written[at];
            const unsigned int before_weight = ((before % 7u) == 0u) ? 3u : 1u;
            const unsigned int now_weight = ((now % 7u) == 0u) ? 3u : 1u;
            ordered = ordered && ((before_weight > now_weight) || ((before_weight == now_weight) && (before < now)));
        }
    }
    check_that(ordered, "the max settling first, and the order passed between equals");

    // the faulted table splits a round. The probe of question 5 and that of question 12 have an opcode class that the
    // table names. The two go in a round of their own after the others, and that round is the last that the channel
    // lists
    {
        char table[RUN_PATH_MAX_LEN];
        VerbaLinea table_line = mmgr_line_over(table, EMBED_SIZEOF(table));
        mmgr_line_put(&table_line, words[1]);
        mmgr_line_put(&table_line, ".faulted.txt");
        (void)mmgr_line_finish(&table_line);
        static const char s_faulted_lines[] = "0000000000000005 0000000000000000 instruction\n"
                                              "000000000000000c 0000000000000000 exception\n";
        check_that(qry_member_filed(table, s_faulted_lines, EMBED_SIZEOF(s_faulted_lines) - 1u) != 0ULL,
                   "the faulted table of the check goes into the run");
        const char *const faulting_table[] = {"dry", "--gated", "gated.txt", "--faulted", table, EMBED_NULL};
        check_that(run_channel_open(faulting_table, 1000000ULL) == 1, "the channel with a faulted table opens");
        unsigned int settled_once[CHECK_SPLIT];
        for (unsigned int at = 0u; at < CHECK_SPLIT; at += 1u)
        {
            settled_once[at] = 1u;
        }
        (void)scheduler_round(question, settled_once, CHECK_SPLIT);
        run_channel_close();
        unsigned int last_round[CHECK_SPLIT];
        const unsigned int last_count = check_listed(last_round, CHECK_SPLIT);
        check_that((last_count == 2u) && (last_round[0] == 5u) && (last_round[1] == 12u),
                   "the questions of a faulted class go last, in a round of their own");
        unsigned int split_gated = 0u;
        for (unsigned int at = 0u; at < CHECK_SPLIT; at += 1u)
        {
            split_gated += (pool[at].outcome == RUN_GATED) ? 1u : 0u;
        }
        check_that(split_gated == CHECK_SPLIT, "each question of the split round is put once, and reads gated");
    }

    // the halt inside a round: the check's carrier puts a panic on the line as it carries the round's first process
    // and ends with it. The questions from the third on are the round, so that the conferences of the first two stay
    // for the stop below
    if (count == 3)
    {
        const char *const panicking[] = {words[2], "panic", "--gated", "gated.txt", EMBED_NULL};
        check_that(run_channel_open(panicking, 1000000ULL) == 1, "the panicking carrier's channel opens");
        const unsigned int starts_before = check_records_counted("carrier_started");
        const unsigned int carried = scheduler_round(question + 2, settles + 2, CHECK_QUESTIONS - 2u);
        run_channel_close();
        check_that((carried == 0u) && (run_channel_on_line() != 0ULL),
                   "a carrier that panics on its first question answers nothing, and its panic is on the line");
        // the scheduler puts first the question that settles the max. The ending of the carrier is its answer. The
        // line blocks every other question of the round
        unsigned int ended = 0u;
        unsigned int halted = 0u;
        for (unsigned int at = 2u; at < CHECK_QUESTIONS; at += 1u)
        {
            const int no_channel = pool[at].outcome == RUN_NO_CHANNEL;
            ended +=
                (no_channel && (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = pool[at].refused,
                                           .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "the carrier exited",
                                           .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE) != EMBED_NULL))
                    ? 1u
                    : 0u;
            halted +=
                (no_channel && (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = pool[at].refused,
                                           .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "a panic is on the line",
                                           .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE) != EMBED_NULL))
                    ? 1u
                    : 0u;
        }
        check_that(ended == 1u, "the carrier's ending is the answer of the one question it was carrying");
        check_that(halted == CHECK_QUESTIONS - 3u,
                   "every other question of the round is blocked with the line's reason");
        check_that(check_records_counted("carrier_started") == starts_before + 1u,
                   "the carrier ran once: no second process starts after the panic");
        check_that(!run_channel_panic_ruled(), "the halt is the line's, not a ruling's: nothing has stopped the run");
    }

    // the stop: a decision on a panic stops the run. The channel refuses every question of the round after it with the
    // reason of the stop, on the dry channel as on a live one
    check_that(run_channel_open(carrier, 1000000ULL) == 1, "the dry channel opens again");
    check_that(!run_channel_panic_ruled(), "the run is not stopped before a panic");
    // a clean refusal: the carrier ended clean, and every account the conference receives reads the cause as the
    // question's own instruction. The line closes and the run goes on
    qry_member_append("panic.txt", (const unsigned char *)"refused", 7ULL, QRY_PANIC);
    check_that(qry_member_panicked() != 0ULL, "a refusal's panic opens the line");
    KqrIdentity numbered;
    char identity[96];
    char conference[160];
    run_channel_identity(question[0], &numbered);
    kqr_identity_text(&numbered, identity, EMBED_SIZEOF(identity));
    {
        VerbaLinea buffer_line = mmgr_line_over(conference, EMBED_SIZEOF(conference));
        mmgr_line_put(&buffer_line, QRY_CONFERENCE_CALL);
        mmgr_line_put(&buffer_line, "_");
        mmgr_line_put(&buffer_line, identity);
        (void)mmgr_line_finish(&buffer_line);
    }
    // each space, reached from the one before it, written as an underscore
    for (embed_word space = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = conference,
                                       .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " ");
         conference[space] != '\0'; space += EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &conference[space],
                                                        .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " "))
    {
        conference[space] = '_';
    }
    const char *const account = "carrier: the part refused the launch as an illegal instruction; cause instruction\n";
    qry_member_append(conference, (const unsigned char *)account,
                      EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = account, .cap = PLATFORM_TEXT_TO_TERMINATOR),
                      QRY_PANIC);
    s_channel.carrier_clean = 1;
    run_channel_line_ruled(question[0]);
    check_that(!run_channel_panic_ruled() && (qry_member_panicked() == 0ULL),
               "a clean refusal ruled the instruction's own closes the line and stops nothing");
    // a clean refusal with no consensus on the clause: the proctor reads the instruction and the listener reads a
    // register. Each cause is the question's own code. Thus the line closes and the run goes on
    qry_member_append("panic.txt", (const unsigned char *)"refused", 7ULL, QRY_PANIC);
    const char *const proctor = "proctor: the part refused the launch as an illegal instruction; cause instruction\n";
    const char *const listener = "listener: the part read a register past the count declared; cause register\n";
    qry_member_append(conference, (const unsigned char *)proctor,
                      EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = proctor, .cap = PLATFORM_TEXT_TO_TERMINATOR),
                      QRY_PANIC);
    qry_member_append(conference, (const unsigned char *)listener,
                      EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = listener, .cap = PLATFORM_TEXT_TO_TERMINATOR),
                      QRY_PANIC);
    s_channel.carrier_clean = 1;
    run_channel_line_ruled(question[0]);
    check_that(!run_channel_panic_ruled() && (qry_member_panicked() == 0ULL),
               "a clean refusal read as the instruction and as a register closes the line and stops nothing");
    // a fault inside a round: the check's carrier answers the round's first questions, then faults the part on the
    // question OVERSEER_CARRIER_FAULT_AT of its list. The context of that process can be corrupt before its fault
    // shows. Thus the channel lets go of each answer that the process gave before the fault, and a new process carries
    // those questions again. The faulted question keeps its refusal, and a process after it carries the rest
    if (count == 3)
    {
        // the carrier that follows its list: one process carries two rounds. It answers a round and waits for the
        // next, and the close of the channel ends it
        run_channel_close();
        const char *const following[] = {words[2], "follow", "--gated", "gated.txt", EMBED_NULL};
        check_that(run_channel_open(following, 1000000ULL) == 1, "the following carrier's channel opens");
        const unsigned int follow_starts = check_records_counted("carrier_started");
        const unsigned int follow_ends = check_records_counted("carrier_ended");
        unsigned int settled_once[CHECK_FAULTED];
        for (unsigned int at = 0u; at < CHECK_FAULTED; at += 1u)
        {
            settled_once[at] = 1u;
        }
        RunQuestion *const *const followed = question + CHECK_FOLLOWED_AT;
        const unsigned int first_carried = scheduler_round(followed, settled_once, CHECK_FAULTED);
        const unsigned int second_carried = scheduler_round(followed + CHECK_FAULTED, settled_once, CHECK_FAULTED);
        check_that((first_carried == CHECK_FAULTED) && (second_carried == CHECK_FAULTED),
                   "the carrier that follows answers each question of both rounds");
        unsigned int marked = 0u;
        for (unsigned int at = 0u; at < (2u * CHECK_FAULTED); at += 1u)
        {
            marked += ((followed[at]->outcome == RUN_ANSWERED) &&
                       (followed[at]->answered[0] == OVERSEER_CARRIER_MARK_FOLLOWED))
                          ? 1u
                          : 0u;
        }
        check_that(marked == (2u * CHECK_FAULTED),
                   "each answer of both rounds is the answer of the carrier that follows");
        check_that(check_records_counted("carrier_started") == (follow_starts + 1u), "one process carries both rounds");
        check_that(check_records_counted("carrier_ended") == follow_ends, "the process waits between the rounds");
        run_channel_close();
        check_that(check_records_counted("carrier_ended") == (follow_ends + 1u),
                   "the close of the channel ends the process that follows");
        run_channel_close();
        const char *const faulting[] = {words[2], "fault", "--gated", "gated.txt", EMBED_NULL};
        check_that(run_channel_open(faulting, 1000000ULL) == 1, "the faulting carrier's channel opens");
        unsigned int even[CHECK_FAULTED];
        for (unsigned int at = 0u; at < CHECK_FAULTED; at += 1u)
        {
            even[at] = 1u;
        }
        const unsigned int called_before = check_named_counted(QRY_STANDBY_CALLED);
        const unsigned int standby_ends = check_named_counted(QRY_STANDBY_END);
        const unsigned int carried = scheduler_round(question + 2, even, CHECK_FAULTED);
        check_that(check_named_counted(QRY_STANDBY_CALLED) == (called_before + 1u),
                   "the process after the fault is a carrier on standby, called by the channel");
        run_channel_close();
        check_that(check_named_counted(QRY_STANDBY_END) == (standby_ends + 1u),
                   "the close of the channel ends each carrier on standby");
        check_that(!run_channel_panic_ruled() && (run_channel_on_line() == 0ULL),
                   "a fault ruled the question's own instruction closes the line, and the run goes on");
        unsigned int fresh = 0u;
        for (unsigned int at = 0u; at < CHECK_FAULTED; at += 1u)
        {
            const RunQuestion *const faulted = &pool[2u + at];
            fresh += ((at != OVERSEER_CARRIER_FAULT_AT) && (faulted->outcome == RUN_ANSWERED) &&
                      (faulted->answered[0] == OVERSEER_CARRIER_MARK_AFTER))
                         ? 1u
                         : 0u;
        }
        check_that(fresh == (CHECK_FAULTED - 1u),
                   "every question but the faulted one carries the answer of a process after the fault");
        check_that(carried == (CHECK_FAULTED - 1u), "the round counts each question answered once");
        check_that(pool[2u + OVERSEER_CARRIER_FAULT_AT].outcome == RUN_ILLEGAL,
                   "the faulted question keeps the part's refusal");
        // a fault that stops the run: the accounts read the cause as an address and as the instruction. The
        // conference does not find a clean refusal, and its decision stops the run. The context of the process can be
        // corrupt before its fault shows. Thus the channel lets go of each answer that the process gave before the
        // fault. R stores none of them, and a later run carries them again
        run_channel_close();
        const char *const stopping[] = {words[2], "fault_address", "--gated", "gated.txt", EMBED_NULL};
        check_that(run_channel_open(stopping, 1000000ULL) == 1, "the carrier that faults on an address opens");
        RunQuestion *const *const stopped_round = question + 2u + CHECK_FAULTED;
        const unsigned int answered_before_stop = scheduler_round(stopped_round, even, CHECK_FAULTED);
        run_channel_close();
        check_that(run_channel_panic_ruled(), "a fault on an address stops the run");
        unsigned int let_go = 0u;
        for (unsigned int at = 0u; at < OVERSEER_CARRIER_FAULT_AT; at += 1u)
        {
            const RunQuestion *const before_fault = stopped_round[at];
            let_go += ((before_fault->outcome == RUN_NO_CHANNEL) &&
                       (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = before_fault->refused,
                                   .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "stopped",
                                   .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE) != EMBED_NULL))
                          ? 1u
                          : 0u;
        }
        check_that(let_go == OVERSEER_CARRIER_FAULT_AT,
                   "each answer that the process gave before the fault that stopped the run is let go");
        check_that(answered_before_stop == 0u, "the round that the fault stopped counts no question answered");
        check_that(stopped_round[OVERSEER_CARRIER_FAULT_AT]->outcome == RUN_ILLEGAL,
                   "the question that stopped the run keeps the part's refusal");
        check_that(run_channel_open(carrier, 1000000ULL) == 1, "the dry channel opens after the stop");
    }
    // a panic no conference received an account of, on a question of its own: the line stays open and the run stops
    qry_member_append("panic.txt", (const unsigned char *)"faulted", 7ULL, QRY_PANIC);
    check_that(qry_member_panicked() != 0ULL, "a panic opens the line");
    s_channel.carrier_clean = 0;
    run_channel_line_ruled(question[1]);
    check_that(run_channel_panic_ruled(), "a ruling on a panic stops the run");
    const unsigned int after = scheduler_round(question, settles, CHECK_QUESTIONS);
    run_channel_close();
    unsigned int stopped = 0u;
    for (unsigned int at = 0u; at < CHECK_QUESTIONS; at += 1u)
    {
        stopped += ((pool[at].outcome == RUN_NO_CHANNEL) &&
                    (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = pool[at].refused,
                                .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "stopped",
                                .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE) != EMBED_NULL))
                       ? 1u
                       : 0u;
    }
    check_that((after == 0u) && (stopped == CHECK_QUESTIONS),
               "every question after the stop is refused with the stop's reason");
    platform_cell_released(pool, platform_place_g_program_owner);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "scheduler_check: ");
        mmgr_line_decimal(output_line, s_checks, 1u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, s_failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (s_failed == 0u) ? 0 : 1;
}
