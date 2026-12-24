// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// run_channel.c: the round carried: one question or many passed critical, carried by the carrier and answered
#include "../run_channel.h"
#include "../../../../../../../includes/file_defs/kqr/kqr_record.h"
#include "../../../../../../../includes/file_defs/ksc/ksc.h"
#include "../../../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../../../../../includes/parsers/line_read.h"
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../vendor_bin_layouts/nvidia/cubin_safe.h"
#include "../../../../vendor_bin_layouts/nvidia/sass_machine.h"
#include "../../../interface/interface.h"
#include "../../overseer/overseer.h"
#include "run_channel_internal.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"

static void run_channel_conference_called(const RunQuestion *question, const char *how, const unsigned char *output,
                                          unsigned long long output_size);
static void run_channel_halted(RunQuestion *const *questions, unsigned int first, unsigned int count);
static void run_channel_panic_written(unsigned int questions, unsigned long long round, const InterfaceAnswer *answer,
                                      unsigned int answered, const char *carrying);
static int run_channel_listed(const char *line, size_t length);
static int run_channel_write(const RunQuestion *question, const char *code_name, const char *cases_name);
static void run_channel_read(RunQuestion *question, const QryRecord *answer);
// The span of the lines of each question of `list`, a list of the airlock of `size` bytes, from `first` to `count`.
// A line of a question starts with its stem (RUN_AIRLOCK_ANSWERS, then the stem of its answers) and a space. The span
// of the question at `at` goes from s_spans_from[at] to s_spans_to[at], and holds lines of other questions where the
// list mixes them. A question with no line gets an empty span. The call walks the list once
static void run_channel_spans(const unsigned char *list, unsigned long long size, unsigned int first,
                              unsigned int count, int alone);
// The latest record of each question of the round from `first` to `count` that did not fault. Each record is at the
// place `from` or past it. It goes into s_round_records at the place of the question. Its name is `prefix`, then the
// name of its answers (run_channel_named). The call reads the run once (qry_member_latest_named)
static void run_channel_round_read(unsigned int first, unsigned int count, int alone, const char *prefix,
                                   unsigned long long from);
static void run_channel_dry_written(RunQuestion *question);
static int run_channel_recorded(RunQuestion *question);
static void run_channel_stored(const RunQuestion *question);
static void run_channel_list_line(unsigned int place, char *line);
static unsigned long long run_channel_round_passed(void);
static int run_channel_airlocked(unsigned int questions, char *refused, size_t room);
static void run_channel_named(unsigned int at, int alone, char *code_name, char *cases_name, char *answers_name);
static void run_channel_trace_line(const char *message);
static void run_channel_refused(RunQuestion *question, const char *message);
static void run_channel_started_refused(RunQuestion *question);
static void run_channel_ending_refused(RunQuestion *question, const InterfaceAnswer *answer);
static void run_channel_counted(char *text, size_t room, unsigned long long count);
static int run_channel_relisted(RunQuestion *const *questions, unsigned int first, unsigned int count, int alone);
static void run_channel_check_traced(const RunQuestion *question, const char *message);
static unsigned int run_channel_raised(RunQuestion *const *questions, unsigned int first, unsigned int count,
                                       int alone);
static int run_channel_checked(RunQuestion *const *questions, unsigned int first, unsigned int count, int alone,
                               char *refused, size_t room);
static void run_channel_output_passed(const InterfaceAnswer *answer);
static void run_channel_traced(RunQuestion *const *questions, unsigned int count, const char *how);
static int run_channel_carried(RunQuestion *question);
static unsigned int run_channel_carried_many(RunQuestion *const *questions, unsigned int count);
// The carrier that follows the rounds ends: the call passes QRY_ROUND_END and waits for its end. The wait is at max
// the limit of the last round that it carried. Then the call ends it, and passes its output to the run. Where no
// carrier follows, the call does nothing
static void run_channel_follower_ended(void);
// every carrier on standby ended: the record QRY_STANDBY_END, then the wait for each to end
static void run_channel_standbys_ended(void);
// the host's clock in nanoseconds, read only against itself
static unsigned long long run_channel_now(void);

static RunChannel s_channel;

// how many registers past the highest that its code names a container declares, at each count that the part answered
// (ksc.h). A table with no answer clears no refusal of a register past the count of a kernel
static KscReach s_registers_reach;

static char s_answer_line[RUN_ANSWER_MAX_LEN];

static char s_carrier_output[RUN_CARRIER_OUTPUT];

// the list of a round: the dry run's every question, passed whole once the channel closes, or a carried round's,
// passed before its carrier starts
static char s_channel_list[RUN_LIST_ROOM];

// the questions of the round that run_channel_carried_many carries, 1 at each question that faulted the part. The list
// of a round leaves out each of them, and no process carries it again
static unsigned char s_faulted[RUN_QUESTIONS_MAX];

static char s_carrier_text[RUN_CARRIER_ENDING + RUN_CARRIER_OUTPUT];

static char s_cases_text[RUN_CASES_TEXT];

// R, the record of the part (kqr.h), open where run_channel_record read it. Then the path that the program writes it
// back to, empty where the program does not write it back
static KqrRecord s_record;

static char s_record_path[1024];

static char s_airlock_output[RUN_CARRIER_OUTPUT];

// The span of the lines of each question of a list of the airlock, from its first line to the end of its last line
static unsigned long long s_spans_from[RUN_QUESTIONS_MAX];

static unsigned long long s_spans_to[RUN_QUESTIONS_MAX];

static const QryRecord *s_round_records[RUN_QUESTIONS_MAX];

// the longest wait for the output or the end of the carrier that follows, before the call reads the run again
#define RUN_FOLLOW_POLL_MICROSECONDS 1000ULL

static unsigned long long run_channel_now(void)
{
    // the nanoseconds of the calendar, at the step of its microseconds
    return platform_epoch_microseconds() * 1000ULL;
}

void run_channel_clocks(unsigned long long *airlock, unsigned long long *pop, unsigned long long *cross,
                        unsigned long long *carried)
{
    *airlock = s_channel.airlock_nanoseconds;
    *pop = s_channel.pop_nanoseconds;
    *cross = s_channel.cross_nanoseconds;
    *carried = s_channel.carried_nanoseconds;
}

// The carrier that follows the rounds of the channel (--follow). The first round that it carries starts it, and the
// channel holds it until the carrier ends or the channel ends it. Its answer gathers its output over every round.
// Its end has the limit of the last round that it carried. A process that carried that round alone had that limit for
// its start, its work and its end
static InterfaceRunning s_follower;
static InterfaceAnswer s_follower_answer;
static unsigned long long s_follower_limit;
// 1 once the carrier that follows holds its device and its job. A called carrier on standby holds them at its call. A
// new process holds them at its record QRY_CARRIER_OPENED. The channel starts no carrier on standby before it. Thus no
// carrier on standby holds the room of the part while the carrier that follows waits for it
static int s_follower_opened;

// The carriers on standby beside the carrier that follows (QRY_STANDBY_CALLED). Each starts with the words of the
// channel, and waits in the run for its call. Where the carrier that follows ends, the next round calls a carrier on
// standby in place of a new process. Its answer takes no output before its call. The serial names each carrier on
// standby that the channel started
#define RUN_STANDBY_COUNT 2u
#define RUN_STANDBY_SERIAL_MAX_LEN 24u
typedef struct
{
    InterfaceRunning running;
    InterfaceAnswer answer;
    char serial[RUN_STANDBY_SERIAL_MAX_LEN];
} RunStandby;
static RunStandby s_standby[RUN_STANDBY_COUNT];
static unsigned long long s_standby_serial;

// the longest wait for a carrier on standby to read QRY_STANDBY_END and end
#define RUN_STANDBY_END_MICROSECONDS 10000000ULL

// 1 where the name of `record` is `name`
static int run_channel_record_named(const QryRecord *record, const char *name)
{
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    return (record->name_length == length) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = QRY_RECORD_NAME(record), .other = name, .bytes = length) == 0);
}

static void run_channel_standbys_filled(const char *list_name);

// The wait for the carrier that follows: the call reads its output, and reads the run from the place `*at` on for the
// record QRY_ROUND_CARRIED. The wait stops at that record, at the end of the carrier, or after `limit_microseconds`.
// Where the carrier ended or outlasted the limit, the call reads its end into s_follower_answer. The return is the
// result of that read, else 0. `*carried` is 1 where the carrier passed the record.
//
// Where `list_name` is not NULL, the record QRY_CARRIER_OPENED of the carrier starts the carriers on standby that
// follow `list_name`
static long run_channel_follower_waited(unsigned long long *at, unsigned long long limit_microseconds, int *carried,
                                        const char *list_name)
{
    const unsigned long long began = run_channel_now();
    int ended = 0;
    int out_of_time = 0;
    while (!*carried && !ended && !out_of_time)
    {
        ended = interface_probe_polled(&s_follower, &s_follower_answer, RUN_FOLLOW_POLL_MICROSECONDS);
        const QryRecord *record = NULL;
        while (!*carried && qry_member_read(at, &record))
        {
            *carried = run_channel_record_named(record, QRY_ROUND_CARRIED);
            if (!s_follower_opened && run_channel_record_named(record, QRY_CARRIER_OPENED))
            {
                s_follower_opened = 1;
                if (list_name != NULL)
                {
                    run_channel_standbys_filled(list_name);
                }
            }
        }
        out_of_time = (limit_microseconds != 0ULL) && (((run_channel_now() - began) / 1000ULL) >= limit_microseconds);
    }
    if (*carried && !ended)
    {
        return 0L;
    }
    EngineError error = {0};
    return interface_probe_ended(&s_follower, &s_follower_answer, out_of_time && !*carried, &error);
}

// The words of a carrier that follows the list `list_name`, with the words of the channel. Where `serial` is not NULL,
// the carrier is on standby, and waits in the run from the place `place` on. `command` has room for RUN_CARRIER_WORDS
// and 6 more words
static void run_channel_follow_command(const char **command, const char *list_name, const char *serial,
                                       const char *place)
{
    unsigned int words = 1u;
    command[0] = s_channel.word[0];
    if (serial != NULL)
    {
        command[1] = "--standby";
        command[2] = serial;
        command[3] = place;
        words = 4u;
    }
    for (unsigned int at = 1u; at < s_channel.words; at += 1u)
    {
        command[words] = s_channel.word[at];
        words += 1u;
    }
    command[words] = "--follow";
    command[words + 1u] = list_name;
    command[words + 2u] = NULL;
}

// A carrier on standby started for each RunStandby that does not run. Each waits in the run from the place that the run
// holds as the first of them starts
static void run_channel_standbys_filled(const char *list_name)
{
    char place[RUN_STANDBY_SERIAL_MAX_LEN];
    place[0] = '\0';
    for (unsigned int slot = 0u; slot < RUN_STANDBY_COUNT; slot += 1u)
    {
        RunStandby *const standby = &s_standby[slot];
        if (standby->running.started)
        {
            continue;
        }
        if (place[0] == '\0')
        {
            VerbaLinea place_line = {place, sizeof(place), 0ULL};
            mmgr_line_decimal(&place_line, qry_member_settled(), 0u);
            (void)mmgr_line_finish(&place_line);
        }
        s_standby_serial += 1ULL;
        VerbaLinea serial_line = {standby->serial, sizeof(standby->serial), 0ULL};
        mmgr_line_decimal(&serial_line, s_standby_serial, 0u);
        (void)mmgr_line_finish(&serial_line);
        const char *command[RUN_CARRIER_WORDS + 6u];
        run_channel_follow_command(command, list_name, standby->serial, place);
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &standby->answer, .bytes = sizeof(standby->answer), .val = 0);
        const InterfaceProbe probe = {command, NULL, 0ULL};
        EngineError error = {0};
        (void)interface_probe_begun(&probe, &standby->running, &standby->answer, &error);
    }
}

// A carrier on standby called to follow the list in place of the carrier that ended. The call takes the first that
// still runs, and moves it into s_follower with its output into s_carrier_output. Then it passes QRY_STANDBY_CALLED
// with its serial. A carrier on standby that ended before its call gives its output, and the call lets it go. The
// return is 1 where the call called one
static int run_channel_standby_called(void)
{
    for (unsigned int slot = 0u; slot < RUN_STANDBY_COUNT; slot += 1u)
    {
        RunStandby *const standby = &s_standby[slot];
        if (!standby->running.started)
        {
            continue;
        }
        standby->answer.output = s_carrier_output;
        standby->answer.output_capacity = sizeof(s_carrier_output);
        s_carrier_output[0] = '\0';
        if (interface_probe_polled(&standby->running, &standby->answer, 0ULL))
        {
            EngineError error = {0};
            if (interface_probe_ended(&standby->running, &standby->answer, 0, &error) == 0L)
            {
                run_channel_output_passed(&standby->answer);
            }
            continue;
        }
        s_follower = standby->running;
        s_follower_answer = standby->answer;
        standby->running.started = 0;
        const size_t length =
            EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = standby->serial, .cap = PLATFORM_TEXT_TO_TERMINATOR);
        (void)qry_member_append(QRY_STANDBY_CALLED, standby->serial, length, QRY_ORDINARY);
        (void)qry_member_settled();
        return 1;
    }
    return 0;
}

static void run_channel_standbys_ended(void)
{
    int any = 0;
    for (unsigned int slot = 0u; slot < RUN_STANDBY_COUNT; slot += 1u)
    {
        any = any || s_standby[slot].running.started;
    }
    if (!any)
    {
        return;
    }
    // the end record, then the wait for each carrier on standby to read it and end, at max
    // RUN_STANDBY_END_MICROSECONDS each. A carrier on standby that outlasts the wait ends by force
    (void)qry_member_append(QRY_STANDBY_END, "", 0ULL, QRY_ORDINARY);
    (void)qry_member_settled();
    for (unsigned int slot = 0u; slot < RUN_STANDBY_COUNT; slot += 1u)
    {
        RunStandby *const standby = &s_standby[slot];
        if (!standby->running.started)
        {
            continue;
        }
        const unsigned long long began = run_channel_now();
        int ended = 0;
        int out_of_time = 0;
        while (!ended && !out_of_time)
        {
            ended = interface_probe_polled(&standby->running, &standby->answer, RUN_FOLLOW_POLL_MICROSECONDS);
            out_of_time = ((run_channel_now() - began) / 1000ULL) >= RUN_STANDBY_END_MICROSECONDS;
        }
        EngineError error = {0};
        (void)interface_probe_ended(&standby->running, &standby->answer, !ended, &error);
    }
}

// The carrier that follows the list `list_name` started as a new process
static long run_channel_follower_begun(const char *list_name)
{
    const char *command[RUN_CARRIER_WORDS + 6u];
    run_channel_follow_command(command, list_name, NULL, NULL);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_follower_answer, .bytes = sizeof(s_follower_answer), .val = 0);
    s_follower_answer.output = s_carrier_output;
    s_follower_answer.output_capacity = sizeof(s_carrier_output);
    const InterfaceProbe probe = {command, NULL, 0ULL};
    EngineError error = {0};
    return interface_probe_begun(&probe, &s_follower, &s_follower_answer, &error);
}

// The carrier that follows the list `list_name` started as a new process. The carriers on standby end first, so that
// none holds the room of the part that the new process waits for. The new process holds its device and its job at its
// record QRY_CARRIER_OPENED
static long run_channel_follower_fresh(const char *list_name)
{
    run_channel_standbys_ended();
    s_follower_opened = 0;
    return run_channel_follower_begun(list_name);
}

// The round passed at the place `after`, carried by the carrier that follows the list `list_name`. Where none runs, the
// call calls a carrier on standby, else it starts a new process. Once the carrier that follows holds its device and
// its job, the call starts a carrier on standby for each RunStandby that does not run. A carrier on standby that ended
// before it carried the round leaves the round to a new process.
//
// The answer is how the carrier ended, and its output, where it ended. `*carried` is 1 where the carrier passed
// QRY_ROUND_CARRIED after the round, and `*running` is 1 where it still runs. The return is 0, or -1 where the
// interface itself failed
static long run_channel_followed(const char *list_name, unsigned long long after, unsigned long long limit_microseconds,
                                 InterfaceAnswer *answer, int *carried, int *running)
{
    *carried = 0;
    long ran = 0L;
    int called = 0;
    if (!s_follower.started)
    {
        called = run_channel_standby_called();
        s_follower_opened = called;
        ran = called ? 0L : run_channel_follower_fresh(list_name);
    }
    if ((ran == 0L) && s_follower_opened)
    {
        run_channel_standbys_filled(list_name);
    }
    s_follower_limit = limit_microseconds;
    unsigned long long at = after;
    if ((ran == 0L) && s_follower.started)
    {
        ran = run_channel_follower_waited(&at, limit_microseconds, carried, list_name);
    }
    if ((ran == 0L) && called && !*carried && !s_follower.started &&
        (s_follower_answer.ending == INTERFACE_ENDING_EXITED) && (s_follower_answer.code == QRY_STANDBY_UNCARRIED))
    {
        run_channel_output_passed(&s_follower_answer);
        ran = run_channel_follower_fresh(list_name);
        at = after;
        if ((ran == 0L) && s_follower.started)
        {
            ran = run_channel_follower_waited(&at, limit_microseconds, carried, list_name);
        }
    }
    *answer = s_follower_answer;
    *running = s_follower.started;
    return ran;
}

static void run_channel_follower_ended(void)
{
    if (!s_follower.started)
    {
        return;
    }
    // the end record, then the wait for the carrier to read it and end, at max the limit of the last round
    (void)qry_member_append(QRY_ROUND_END, "", 0ULL, QRY_ORDINARY);
    unsigned long long at = qry_member_settled();
    int carried = 0;
    const long ended = run_channel_follower_waited(&at, s_follower_limit, &carried, NULL);
    qry_member_rings_settled();
    if (ended == 0L)
    {
        run_channel_output_passed(&s_follower_answer);
    }
}

// `question` carried as run_channel_put carries it, R aside
static int run_channel_carried(RunQuestion *question)
{
    // a question alone goes in a process of its own. The carrier that follows the rounds ends first. The carriers on
    // standby end too, and none holds the room of the part that the process waits for
    run_channel_follower_ended();
    run_channel_standbys_ended();
    if (run_channel_panic_ruled())
    {
        RunQuestion *const one[1] = {question};
        run_channel_halted(one, 0u, 1u);
        return 0;
    }
    if (s_channel.open && s_channel.dry)
    {
        run_channel_dry_written(question);
        return 0;
    }
    if (!s_channel.open)
    {
        question->outcome = RUN_NO_CHANNEL;
        run_channel_refused(question, "the channel is not open");
        return 0;
    }
    if (run_channel_on_line() != 0ULL)
    {
        RunQuestion *const one[1] = {question};
        run_channel_halted(one, 0u, 1u);
        return 0;
    }
    char code_name[] = "question.bin";
    char cases_name[] = "cases.txt";
    char answers_name[] = "answers.txt";
    char registers[16];
    char place_text[16];
    char launches[16];
    char threads[16];
    char blocks[16];
    char shared[16];
    char line[RUN_LINE_MAX_LEN];
    run_channel_counted(place_text, sizeof(place_text), question->place);
    run_channel_counted(launches, sizeof(launches), question->launches);
    run_channel_counted(threads, sizeof(threads), question->threads);
    run_channel_counted(blocks, sizeof(blocks), question->blocks);
    run_channel_counted(shared, sizeof(shared), question->shared_bytes);
    if (!run_channel_write(question, code_name, cases_name))
    {
        question->outcome = RUN_NO_CHANNEL;
        run_channel_refused(question, "the question could not be passed to the run");
        return 0;
    }
    // the round, this one question, checked before the part, and fixed where a count of registers fixes it. Then the
    // call passes its line as critical before the carrier starts
    RunQuestion *const one[1] = {question};
    const int listed = run_channel_relisted(one, 0u, 1u, 1);
    const unsigned long long airlock_began = run_channel_now();
    const int checked = listed ? run_channel_checked(one, 0u, 1u, 1, question->refused, sizeof(question->refused)) : 1;
    s_channel.airlock_nanoseconds += run_channel_now() - airlock_began;
    if (!checked)
    {
        question->outcome = RUN_NO_CHANNEL;
        return 0;
    }
    // the count of registers that the check left the question, which the call passes to the carrier
    run_channel_list_line(0u, line);
    run_channel_counted(registers, sizeof(registers), question->registers);
    const unsigned long long after = listed ? run_channel_round_passed() : 0ULL;
    if (after == 0ULL)
    {
        question->outcome = RUN_NO_CHANNEL;
        run_channel_refused(question, "the round could not be put on disk, and it is not carried");
        return 0;
    }
    // the interface's command is a list of words it does not write to; the cast only meets its declared type
    const char *command[RUN_CARRIER_WORDS + 10u];
    unsigned int words = 0u;
    for (; words < s_channel.words; words += 1u)
    {
        command[words] = s_channel.word[words];
    }
    command[words] = code_name;
    command[words + 1u] = registers;
    command[words + 2u] = cases_name;
    command[words + 3u] = answers_name;
    command[words + 4u] = place_text;
    words += 5u;
    // an untimed question with no shape of its own goes to the carrier with the words that it always had. A timed one
    // also has its count of launches after. One with a shape has its count of launches, 0 where the question times no
    // launches, and its shape. One with a shared region also has its shared bytes after the shape
    const int shaped = (question->threads != 0u) || (question->blocks != 0u) || (question->shared_bytes != 0u);
    if ((question->launches != 0u) || shaped)
    {
        command[words] = launches;
        words += 1u;
    }
    if (shaped)
    {
        command[words] = threads;
        command[words + 1u] = blocks;
        words += 2u;
    }
    if (question->shared_bytes != 0u)
    {
        command[words] = shared;
        words += 1u;
    }
    command[words] = NULL;
    // the output of the carrier comes back through a pipe, and the call makes no file
    const InterfaceProbe probe = {command, NULL, s_channel.limit_microseconds};
    InterfaceAnswer answer = {0};
    answer.output = s_carrier_output;
    answer.output_capacity = sizeof(s_carrier_output);
    EngineError error = {0};
    // the lessons the run does not hold and what this process passed, moved into the run before the carrier reads
    // them. What it passed moves in again once it ends
    (void)overseer_lessons_passed(s_channel.buffer);
    qry_member_settled();
    const unsigned long long carrier_began = run_channel_now();
    const long ran = interface_probe_run(&probe, &answer, &error);
    s_channel.carried_nanoseconds += run_channel_now() - carrier_began;
    qry_member_rings_settled();
    run_channel_output_passed(&answer);
    // a panic on the line, the carrier's or its ending's: the teacher's account passed
    run_channel_panic_written(1u, after, &answer, 0u, line);
    if ((ran != 0L) || (answer.ending == INTERFACE_ENDING_NOT_STARTED))
    {
        question->outcome = RUN_NO_CHANNEL;
        run_channel_started_refused(question);
        return 0;
    }
    if ((answer.ending != INTERFACE_ENDING_EXITED) || (answer.code != 0ULL))
    {
        // a carrier that did not end clean wrote no answer worth a read, and its ending is the answer. Where it did not
        // end by itself, or a panic is on the line, it ended while it carried this question, which calls a conference
        question->outcome =
            (answer.ending == INTERFACE_ENDING_EXITED) ? (unsigned int)RUN_NO_CHANNEL : (unsigned int)RUN_NOTHING;
        run_channel_ending_refused(question, &answer);
        if ((answer.ending != INTERFACE_ENDING_EXITED) || (run_channel_on_line() != 0ULL))
        {
            run_channel_conference_called(question, question->refused, NULL, 0ULL);
        }
        return 0;
    }
    s_channel.carrier_clean = 1;
    // the answer that the carrier passed after the round, and none where the latest of the name is older
    const QryRecord *answered = NULL;
    unsigned long long answered_place = 0ULL;
    const int found = qry_member_latest(answers_name, &answered, &answered_place) && (answered_place >= after);
    run_channel_read(question, found ? answered : NULL);
    return question->outcome == RUN_ANSWERED;
}

// 1 at each opcode class that has a line in the faulted table of the part, at the bound of every class
static unsigned char s_class_faulted[RUN_CLASS_MASK + 1ULL];

// The opcode classes of the faulted table of the part into s_class_faulted. The table holds the faults of the runs
// before, and each fault of this run that the carrier added to it. Where the carrier gets no table, no class faulted
static void run_channel_classes_read(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_class_faulted, .bytes = sizeof(s_class_faulted), .val = 0);
    const unsigned char *table = NULL;
    unsigned long long size = 0ULL;
    if (!s_channel.faulted_given || !qry_member_file_blob(s_channel.faulted_table, &table, &size))
    {
        return;
    }
    // each line `<low> <high> <kind>`, the first word of the instruction first
    unsigned long long at = 0ULL;
    while (at < size)
    {
        const char *const line = (const char *)(table + at);
        const char *const end =
            (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = line, .bytes = (size_t)(size - at), .val = '\n');
        const size_t length = (end != NULL) ? (size_t)(end - line) : (size_t)(size - at);
        at += (unsigned long long)length + 1ULL;
        char word[40];
        const size_t copied = (length < (sizeof(word) - 1u)) ? length : (sizeof(word) - 1u);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = word, .src = line, .bytes = copied);
        word[copied] = '\0';
        const char *read = word;
        unsigned long long low = 0ULL;
        if (line_number(&read, 1, &low))
        {
            s_class_faulted[low & RUN_CLASS_MASK] = 1u;
        }
    }
}

// 1 where the probe of `question` has an opcode class that faulted the part before (run_channel_classes_read)
static int run_channel_class_faulted(const RunQuestion *question)
{
    if ((question->place == RUN_PLACE_NONE) ||
        ((((unsigned long long)question->place * 16ULL) + 16ULL) > question->code_size))
    {
        return 0;
    }
    unsigned long long low = 0ULL;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &low, .src = question->code + ((size_t)question->place * 16u),
               .bytes = sizeof(low));
    return s_class_faulted[low & RUN_CLASS_MASK] != 0u;
}

// The questions of `questions`, `count` of them and at max RUN_QUESTIONS_MAX, queried as run_channel_put_many queries
// them.
//
// A fault lets go of every answer of its process, and the next process carries those questions again. Thus the call
// carries the questions that probably do not fault as a round first, and that round keeps its answers. The questions
// whose probe has a faulted class go after them in a round of their own. A fault in that round lets go only of the
// answers of that round
static unsigned int run_channel_put_some(RunQuestion *const *questions, unsigned int count)
{
    // the questions R answers taken first, and only the rest carried, each stored in R once it comes back. The rest
    // that probably fault wait in s_faulting
    static RunQuestion *s_left[RUN_QUESTIONS_MAX];
    static RunQuestion *s_faulting[RUN_QUESTIONS_MAX];
    RunQuestion **const left = s_left;
    // a stopped run carries nothing and answers nothing from R. The call blocks every question with the reason of the
    // stop
    if (run_channel_panic_ruled())
    {
        run_channel_halted(questions, 0u, count);
        return 0u;
    }
    unsigned int recorded = 0u;
    unsigned int lefts = 0u;
    unsigned int faulting = 0u;
    run_channel_classes_read();
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        questions[at]->refused[0] = '\0';
        if (run_channel_recorded(questions[at]))
        {
            recorded += (questions[at]->outcome == RUN_ANSWERED) ? 1u : 0u;
            RunQuestion *const one[1] = {questions[at]};
            run_channel_traced(one, 1u, "from R");
            continue;
        }
        if (run_channel_class_faulted(questions[at]))
        {
            s_faulting[faulting] = questions[at];
            faulting += 1u;
            continue;
        }
        left[lefts] = questions[at];
        lefts += 1u;
    }
    unsigned int carried = (lefts != 0u) ? run_channel_carried_many(left, lefts) : 0u;
    carried += (faulting != 0u) ? run_channel_carried_many(s_faulting, faulting) : 0u;
    // the questions of the second round after those of the first, each stored and traced as the first
    for (unsigned int at = 0u; at < faulting; at += 1u)
    {
        left[lefts] = s_faulting[at];
        lefts += 1u;
    }
    for (unsigned int at = 0u; (at < lefts) && !s_channel.dry && !s_channel.stopped; at += 1u)
    {
        run_channel_stored(left[at]);
    }
    run_channel_traced(left, lefts, s_channel.dry ? "written dry" : "carried");
    return recorded + carried;
}

unsigned int run_channel_put_many(RunQuestion *const *questions, unsigned int count)
{
    unsigned int answered = 0u;
    for (unsigned int first = 0u; first < count; first += RUN_QUESTIONS_MAX)
    {
        const unsigned int some = ((count - first) < RUN_QUESTIONS_MAX) ? (count - first) : RUN_QUESTIONS_MAX;
        answered += run_channel_put_some(questions + first, some);
    }
    return answered;
}

// the questions of `questions` carried as run_channel_put_many carries them, R aside
static unsigned int run_channel_carried_many(RunQuestion *const *questions, unsigned int count)
{
    unsigned int answered = 0u;
    if (!s_channel.open)
    {
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            questions[at]->outcome = RUN_NO_CHANNEL;
            run_channel_refused(questions[at], "the channel is not open");
        }
        return 0u;
    }
    char list_name[] = "questions.txt";
    // each process carries the questions from `first` on, and the next carries those after the first that it left
    // unanswered. The airlock reads the whole round once, before the first process. The gated list that it passes
    // covers every process after, each with questions that it read. Each question keeps its place in the round, and
    // thus its name on the gated list. A round has at max RUN_QUESTIONS_MAX questions (run_channel_put_some), and no
    // question of it faulted the part yet
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_faulted, .bytes = count, .val = 0);
    unsigned int first = 0u;
    int airlocked = 0;
    // The code and the cases of each question go into the run once in a round. The carrier reads the latest record of
    // each name, and the airlock changes only the line of a question on the list. Thus each process after the first
    // reads the records that the first process read
    int stored = 0;
    while (first < count)
    {
        // a panic on the line, or one ruled on inside this round. The call blocks the questions that remain, and starts
        // no process after
        if ((run_channel_on_line() != 0ULL) || run_channel_panic_ruled())
        {
            run_channel_halted(questions, first, count);
            return answered;
        }
        int written = 1;
        for (unsigned int at = first; written && (at < count); at += 1u)
        {
            if (s_faulted[at] != 0u)
            {
                continue;
            }
            char code_name[RUN_NAME_MAX_LEN];
            char cases_name[RUN_NAME_MAX_LEN];
            char answers_name[RUN_NAME_MAX_LEN];
            run_channel_named(at, 0, code_name, cases_name, answers_name);
            questions[at]->refused[0] = '\0';
            written = stored || run_channel_write(questions[at], code_name, cases_name);
        }
        stored = written;
        written = written && run_channel_relisted(questions, first, count, 0);
        // the round, checked before the part and fixed where a count of registers fixes it, where no process of it
        // passed the check yet. The call does not carry a question that does not pass
        if (written && !airlocked)
        {
            char refused[sizeof(questions[first]->refused)];
            const unsigned long long airlock_began = run_channel_now();
            const int checked = run_channel_checked(questions, first, count, 0, refused, sizeof(refused));
            s_channel.airlock_nanoseconds += run_channel_now() - airlock_began;
            if (!checked)
            {
                for (unsigned int at = first; at < count; at += 1u)
                {
                    questions[at]->outcome = RUN_NO_CHANNEL;
                    run_channel_refused(questions[at], refused);
                }
                return answered;
            }
            airlocked = 1;
        }
        // a dry channel: the round passed the airlock as a live round does, and nothing carries it
        if (s_channel.dry)
        {
            for (unsigned int at = first; at < count; at += 1u)
            {
                questions[at]->outcome = RUN_GATED;
                run_channel_refused(questions[at], "dry: written, carried by nothing");
            }
            s_channel.dry_written += count - first;
            return answered;
        }
        // the round passed critical, on disk before its carrier starts
        const unsigned long long after = written ? run_channel_round_passed() : 0ULL;
        if (after == 0ULL)
        {
            for (unsigned int at = first; at < count; at += 1u)
            {
                questions[at]->outcome = RUN_NO_CHANNEL;
                run_channel_refused(questions[at], "the round could not be put on disk, and it is not carried");
            }
            return answered;
        }
        // the carrier that follows carries the round, and stays for the next. The call gives it the limit of each
        // question for every question of the round, and its output comes back through a pipe
        InterfaceAnswer answer = {0};
        // the lessons the run does not hold and what this process passed, moved into the run before the carrier
        // reads them. What it passed moves in again once the round ends
        (void)overseer_lessons_passed(s_channel.buffer);
        qry_member_settled();
        const unsigned long long carrier_began = run_channel_now();
        int round_carried = 0;
        int running = 0;
        long ran = run_channel_followed(list_name, after, s_channel.limit_microseconds * (count - first), &answer,
                                        &round_carried, &running);
        s_channel.carried_nanoseconds += run_channel_now() - carrier_began;
        qry_member_rings_settled();
        // a panic on the line can leave the context of the carrier corrupt. The carrier that follows ends here. The
        // account of the panic then gives its ending
        if (running && ((run_channel_on_line() != 0ULL) || run_channel_panic_ruled()))
        {
            run_channel_follower_ended();
            answer = s_follower_answer;
        }
        else if (!running)
        {
            run_channel_output_passed(&answer);
        }
        // a round that the carrier passed QRY_ROUND_CARRIED after is clean, as one that it ended with code 0
        const int clean = round_carried || ((answer.ending == INTERFACE_ENDING_EXITED) && (answer.code == 0ULL));
        if ((ran != 0L) || (!round_carried && (answer.ending == INTERFACE_ENDING_NOT_STARTED)))
        {
            for (unsigned int at = first; at < count; at += 1u)
            {
                questions[at]->outcome = RUN_NO_CHANNEL;
                run_channel_started_refused(questions[at]);
            }
            return answered;
        }
        // every question the process answered, in order, up to the first it left unanswered: an answer is one the
        // carrier passed after the round. A question that faulted the part ends the read. The answers of the round
        // come from one walk of the run
        run_channel_round_read(first, count, 0, "", after);
        unsigned int at = first;
        const unsigned int answered_before = answered;
        unsigned int faulted = count;
        unsigned int read = 0u;
        // A fault sets `faulted` below `count`. Thus the walk ends with `at` one past the question that faulted
        for (; (at < count) && (faulted == count); at += 1u)
        {
            if (s_faulted[at] != 0u)
            {
                continue;
            }
            if (s_round_records[at] == NULL)
            {
                break;
            }
            s_channel.carrier_clean = clean;
            s_channel.context_lost = 0;
            read += 1u;
            run_channel_read(questions[at], s_round_records[at]);
            answered += (questions[at]->outcome == RUN_ANSWERED) ? 1u : 0u;
            faulted = (s_channel.context_lost != 0) ? at : count;
        }
        // a fault or a panic that the read of the answers found can leave the context of the carrier corrupt. The
        // carrier that follows ends here, and the next round starts a new one
        if (s_follower.started && ((faulted < count) || (run_channel_on_line() != 0ULL) || run_channel_panic_ruled()))
        {
            run_channel_follower_ended();
        }
        // where a process did not end clean, the first question that it left unanswered ended it, and its ending is
        // its answer. Where a process ended clean, a question that it left waited on a refusal before it, and the call
        // carries it again
        const unsigned int unanswered = at;
        if ((at < count) && !clean)
        {
            questions[at]->outcome =
                (answer.ending == INTERFACE_ENDING_EXITED) ? (unsigned int)RUN_NO_CHANNEL : (unsigned int)RUN_NOTHING;
            run_channel_ending_refused(questions[at], &answer);
            // a carrier that something ended, or one that left a panic on the line, ended while it carried this
            // question: a conference
            if ((answer.ending != INTERFACE_ENDING_EXITED) || (run_channel_on_line() != 0ULL))
            {
                run_channel_conference_called(questions[at], questions[at]->refused, NULL, 0ULL);
            }
            at += 1u;
        }
        // a panic on the line, or one ruled on as the call read the answers. The call passes the account of the
        // teacher where the line is open. The carrier carried the question that its ending answered.
        // Where it ended clean, it is the last that it answered, with its refusal. The call puts no question after it
        //
        // The context of the process can be corrupt before the panic shows. Thus the call lets go of each answer that
        // the process gave before the question that it carried. It blocks each with the reason of the halt. R stores
        // none of them, and a later run carries them again
        if ((run_channel_on_line() != 0ULL) || run_channel_panic_ruled())
        {
            const unsigned int carrying = (!clean || (unanswered == first)) ? unanswered : (unanswered - 1u);
            char line[RUN_LINE_MAX_LEN];
            run_channel_list_line(carrying - first, line);
            run_channel_panic_written(count - first, after, &answer, answered - answered_before, line);
            for (unsigned int before = first; before < carrying; before += 1u)
            {
                if ((s_faulted[before] == 0u) && (questions[before]->outcome == RUN_ANSWERED))
                {
                    answered -= 1u;
                    run_channel_halted(questions, before, before + 1u);
                }
            }
            run_channel_halted(questions, at, count);
            return answered;
        }
        // the part faulted or hung on a question, and a clean refusal closed the line. The context of the process can
        // be corrupt before the fault shows. Thus the call lets go of each answer that the process gave before the
        // fault, and the next process carries those questions again from `first`. The faulted question keeps its
        // refusal, and no process carries it again
        if (faulted < count)
        {
            s_faulted[faulted] = 1u;
            for (unsigned int before = first; before < faulted; before += 1u)
            {
                answered -= ((s_faulted[before] == 0u) && (questions[before]->outcome == RUN_ANSWERED)) ? 1u : 0u;
            }
            continue;
        }
        if ((read == 0u) && clean)
        {
            // a process that answered nothing and ended clean carried nothing, and the call does not carry the
            // questions after it again
            for (at = first; at < count; at += 1u)
            {
                if (s_faulted[at] != 0u)
                {
                    continue;
                }
                questions[at]->outcome = RUN_NO_CHANNEL;
                run_channel_refused(questions[at], "the carrier answered none of the questions");
            }
        }
        first = at;
    }
    return answered;
}

// The line. It holds a gate block on an unknown operation key read, and the conference that a fault or refusal
// calls. Also the line that a panic opens, ruled on and closed, the halt, and what the teacher reported.

// the order of the texts `left` and `right`, each read to its terminator or to `cap`: below 0 where `left`
// comes first, 0 where they are the same, above 0 where `right` does
static inline int line_text_order(const char *left, const char *right, size_t cap)
{
    const size_t left_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = left, .cap = cap);
    const size_t right_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = right, .cap = cap);
    const size_t shorter = (left_length < right_length) ? left_length : right_length;
    const size_t reach = (shorter < cap) ? (shorter + 1u) : cap;
    const size_t differs =
        EMBED_CALL(cellul.diff, CatenaFinitaCfg, .src = left, .cap = reach, .other = right, .ci = EMBED_FALSE);
    if (differs >= reach)
    {
        return 0;
    }
    // a byte of a text read as unsigned, and its order as a signed count
    return (int)(unsigned char)left[differs] - (int)(unsigned char)right[differs];
}

int run_channel_key_gated(const char *refused)
{
    return line_text_order(refused, RUN_GATE_KEY_RULE, (size_t)(sizeof(RUN_GATE_KEY_RULE) - 1u)) == 0;
}

// `message`, passed to the trace of the run. Where there is no run, the call reports it to none
static void run_channel_trace_line(const char *message)
{
    qry_member_append("trace", message,
                      EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = message, .cap = PLATFORM_TEXT_TO_TERMINATOR),
                      QRY_ORDINARY);
}

// `message` written as the refusal of `question`, cut at the room the refusal has
static void run_channel_refused(RunQuestion *question, const char *message)
{
    VerbaLinea refused = {question->refused, sizeof(question->refused), 0ULL};
    mmgr_line_put_max(&refused, message, sizeof(question->refused) - 1u);
    mmgr_line_finish(&refused);
}

// `the carrier <its first word> was not started`, the word cut at 96 bytes, written as the refusal of `question`
static void run_channel_started_refused(RunQuestion *question)
{
    VerbaLinea refused = {question->refused, sizeof(question->refused), 0ULL};
    mmgr_line_put(&refused, "the carrier ");
    mmgr_line_put_max(&refused, s_channel.word[0], 96ULL);
    mmgr_line_put(&refused, " was not started");
    mmgr_line_finish(&refused);
}

// how the carrier ended and its code, `the carrier <ending>, code <hex>`, written as the refusal of `question`
static void run_channel_ending_refused(RunQuestion *question, const InterfaceAnswer *answer)
{
    VerbaLinea refused = {question->refused, sizeof(question->refused), 0ULL};
    mmgr_line_put(&refused, "the carrier ");
    mmgr_line_put(&refused, interface_ending_name(answer->ending));
    mmgr_line_put(&refused, ", code ");
    mmgr_line_hex(&refused, answer->code, 0u);
    mmgr_line_finish(&refused);
}

// `count` in decimal written into `text`, which has room for `room`
static void run_channel_counted(char *text, size_t room, unsigned long long count)
{
    VerbaLinea counted = {text, room, 0ULL};
    mmgr_line_decimal(&counted, count, 0u);
    mmgr_line_finish(&counted);
}

// the panic the teacher passed its account of: it reports once for each
static unsigned long long s_panic_answered = 0ULL;

// the sequence of the panic whose decision (OverseerRuling) stopped the run, or 0 while no panic has a decision
static unsigned long long s_stopped_on = 0ULL;

int run_channel_panic_ruled(void)
{
    return s_stopped_on != 0ULL;
}

// The conference that a question that the part refused calls (QRY_CONFERENCE_CALL, overseer.h). It has the account of
// the teacher: the question as the program put it, and how it came back. It tells whether a panic is on the line. Then
// it has every account that the carrier reported after the refusal in its answer, `output` of `output_size` bytes, as
// the carrier reported it
static void run_channel_conference_called(const RunQuestion *question, const char *how, const unsigned char *output,
                                          unsigned long long output_size)
{
    KqrIdentity numbered;
    char identity[96];
    char name[160];
    run_channel_identity(question, &numbered);
    kqr_identity_text(&numbered, identity, sizeof(identity));
    VerbaLinea name_line = {name, sizeof(name), 0ULL};
    mmgr_line_put(&name_line, QRY_CONFERENCE_CALL);
    mmgr_line_ch(&name_line, '_');
    mmgr_line_put(&name_line, identity);
    mmgr_line_finish(&name_line);
    // a blob's name takes no space: each space of the identity an underscore
    for (const char *space =
             EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = ' ');
         space != NULL;
         space = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = space, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = ' '))
    {
        name[space - name] = '_';
    }
    const unsigned long long panic = qry_member_panicked();
    // the account and what the carrier reported after it, a record at max half a ring, what the carrier reported cut
    // to it
    static char s_conference[QRY_WRITER_RING_BYTES / 2ULL];
    VerbaLinea whole = {s_conference, sizeof(s_conference), 0ULL};
    mmgr_line_put(&whole, "teacher: the question of ");
    mmgr_line_decimal(&whole, question->code_size, 0u);
    mmgr_line_put(&whole, " bytes of code, ");
    mmgr_line_decimal(&whole, question->registers, 0u);
    mmgr_line_put(&whole, " registers, ");
    mmgr_line_decimal(&whole, question->threads, 0u);
    mmgr_line_put(&whole, " threads in ");
    mmgr_line_decimal(&whole, question->blocks, 0u);
    mmgr_line_put(&whole, " blocks, ");
    mmgr_line_decimal(&whole, question->launches, 0u);
    mmgr_line_put(&whole, " launches, over ");
    mmgr_line_decimal(&whole, question->cases, 0u);
    mmgr_line_put(&whole, " cases, ");
    mmgr_line_put_max(&whole, how, 256ULL);
    mmgr_line_put(&whole, "; ");
    mmgr_line_put(&whole, (panic != 0ULL) ? "a panic is on the line" : "the line is quiet");
    mmgr_line_ch(&whole, '\n');
    if (output_size != 0ULL)
    {
        const unsigned long long room = mmgr_line_ok(&whole) ? (whole.capacity - whole.at - 1ULL) : 0ULL;
        mmgr_line_put_n(&whole, (const char *)output, (output_size < room) ? output_size : room);
    }
    qry_member_append(name, whole.out, whole.at, QRY_ORDINARY);
}

// The sequence of the panic on the line, or 0 while it is quiet. After a panic opens it, the run halts. The teacher
// puts no question until the decision of a conference closes it (qry_member.h, run_channel_line_ruled)
unsigned long long run_channel_on_line(void)
{
    return qry_member_panicked();
}

// The conference that a refusal calls, convened at once where the refusal put a panic on the line (overseer_convened).
// The line closes where every cause that the parties read is the own cause of the question. That is its instruction,
// an address that it reached, or a register that it named, whichever clause each names. R then blocks the question
// from the part for good. A launch that did not return, as any party reads it, or no cause read at all, leaves the
// line open.
//
// A clean refusal stops nothing, and the round goes on past it. In a clean refusal, the carrier ended clean. Each cause
// that a party reads is the own code of the question. That is its instruction, or a register that it named. The parties
// need not agree on the clause. The call then sets the mark that the process lost its context
// (run_channel_carried_many).
//
// Every other decision stops the run, and the program carries no question after its panic (run_channel_panic_ruled).
// The call traces the decision
void run_channel_line_ruled(const RunQuestion *question)
{
    const unsigned long long panic = run_channel_on_line();
    if (panic == 0ULL)
    {
        return;
    }
    KqrIdentity numbered;
    char identity[96];
    run_channel_identity(question, &numbered);
    kqr_identity_text(&numbered, identity, sizeof(identity));
    OverseerRuling ruling;
    char message[OVERSEER_RULING_MAX_LEN + 128u];
    VerbaLinea message_line = {message, sizeof(message), 0ULL};
    const int convened = overseer_convened(s_channel.buffer, identity, 0, &ruling);
    const int clean_refusal = convened && ruling.code_own && (s_channel.carrier_clean != 0);
    if (!clean_refusal)
    {
        s_stopped_on = panic;
    }
    if (!convened)
    {
        mmgr_line_put(&message_line, "the line stays open, and the run stops: the conference received no account");
    }
    else if (clean_refusal)
    {
        qry_member_line_closed(panic);
        s_channel.context_lost = 1;
        mmgr_line_put(&message_line, "the line closed on the ruling, a clean refusal, and the round goes on: ");
        mmgr_line_put(&message_line, ruling.text);
    }
    else if (ruling.own)
    {
        qry_member_line_closed(panic);
        mmgr_line_put(&message_line, "the line closed on the ruling, and the run stops: ");
        mmgr_line_put(&message_line, ruling.text);
    }
    else
    {
        mmgr_line_put(&message_line, "the line stays open on the ruling, and the run stops: ");
        mmgr_line_put(&message_line, ruling.text);
    }
    mmgr_line_finish(&message_line);
    run_channel_check_traced(question, message);
}

// the questions of `questions` from `first` to `count`, answered as blocked by the line. The program puts no question
// after a panic, while the line is open and after the decision on its panic
static void run_channel_halted(RunQuestion *const *questions, unsigned int first, unsigned int count)
{
    const unsigned long long on_line = run_channel_on_line();
    for (unsigned int at = first; at < count; at += 1u)
    {
        questions[at]->outcome = RUN_NO_CHANNEL;
        VerbaLinea refused = {questions[at]->refused, sizeof(questions[at]->refused), 0ULL};
        if (s_stopped_on != 0ULL)
        {
            mmgr_line_put(&refused, "the run stopped: the panic at sequence ");
            mmgr_line_decimal(&refused, s_stopped_on, 0u);
            mmgr_line_put(&refused, " was ruled on, and no question is carried after it");
        }
        else
        {
            mmgr_line_put(&refused, "the run is halted: a panic is on the line at sequence ");
            mmgr_line_decimal(&refused, on_line, 0u);
        }
        mmgr_line_finish(&refused);
    }
}

// The account of the teacher on the line, passed as a panic of the call once for each panic. It has the round that it
// passed the carrier, with its count of questions and its sequence. It has how the carrier ended, how many it answered
// before it, and the line of the question that it carried. It also says that the program puts no question after this
static void run_channel_panic_written(unsigned int questions, unsigned long long round, const InterfaceAnswer *answer,
                                      unsigned int answered, const char *carrying)
{
    const unsigned long long panic = run_channel_on_line();
    if ((panic == 0ULL) || (panic == s_panic_answered))
    {
        return;
    }
    s_panic_answered = panic;
    char message[RUN_CARRIER_ENDING + RUN_LINE_MAX_LEN + 256u];
    VerbaLinea line = {message, sizeof(message), 0ULL};
    mmgr_line_put(&line, "teacher: the round questions.txt of ");
    mmgr_line_decimal(&line, questions, 0u);
    mmgr_line_put(&line, " questions, passed at sequence ");
    mmgr_line_decimal(&line, round, 0u);
    mmgr_line_put(&line, "; the carrier ");
    mmgr_line_put(&line, interface_ending_name(answer->ending));
    mmgr_line_put(&line, ", code ");
    mmgr_line_hex(&line, answer->code, 0u);
    mmgr_line_put(&line, "; ");
    mmgr_line_decimal(&line, answered, 0u);
    mmgr_line_put(&line, " answered before it ended; the question it was carrying: ");
    mmgr_line_put_max(&line, carrying, RUN_LINE_MAX_LEN);
    if ((carrying[0] == '\0') ||
        (carrying[EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = carrying, .cap = PLATFORM_TEXT_TO_TERMINATOR) - 1u] !=
         '\n'))
    {
        mmgr_line_ch(&line, '\n');
    }
    mmgr_line_put(&line, "no question is put until a conference rules\n");
    if (mmgr_line_ok(&line))
    {
        qry_member_append(QRY_PANIC_CALL, message, line.at, QRY_PANIC);
    }
}

// The carrier. It holds the channel opened with the carrier's words, a line added to the list, and the list
// written. Also an answer read back, and a dry run's answer written.

int run_channel_open(const char *const *carrier, unsigned long long limit_microseconds)
{
    // a carrier that follows the rounds of the channel before ends with it, and so does each carrier on standby
    run_channel_follower_ended();
    run_channel_standbys_ended();
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_channel, .bytes = sizeof(s_channel), .val = 0);
    // the carrier's words, then the pop's after `--pop` and the cross's after `--cross`, each from 1 to
    // RUN_CARRIER_WORDS
    char (*part)[RUN_PATH_MAX_LEN] = s_channel.word;
    unsigned int *count = &s_channel.words;
    for (unsigned int at = 0u; carrier[at] != NULL; at += 1u)
    {
        if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = carrier[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "--pop", .ci = EMBED_FALSE)) ||
            (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = carrier[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "--cross", .ci = EMBED_FALSE)))
        {
            const int pop = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = carrier[at],
                                        .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "--pop", .ci = EMBED_FALSE));
            part = pop ? s_channel.pop : s_channel.cross;
            count = pop ? &s_channel.pop_words : &s_channel.cross_words;
            continue;
        }
        if (*count >= RUN_CARRIER_WORDS)
        {
            char message[128];
            VerbaLinea line = {message, sizeof(message), 0ULL};
            mmgr_line_put(&line, "run_channel: a carrier, its pop and its cross are each from 1 to ");
            mmgr_line_decimal(&line, RUN_CARRIER_WORDS, 0u);
            mmgr_line_put(&line, " words\n");
            mmgr_line_finish(&line);
            run_channel_trace_line(message);
            return 0;
        }
        VerbaLinea word = {part[*count], RUN_PATH_MAX_LEN, 0ULL};
        mmgr_line_put_max(&word, carrier[at], RUN_PATH_MAX_LEN - 1u);
        mmgr_line_finish(&word);
        *count += 1u;
    }
    const unsigned int words = s_channel.words;
    if ((words == 0u) || ((s_channel.pop_words == 0u) != (s_channel.cross_words == 0u)))
    {
        char message[128];
        VerbaLinea line = {message, sizeof(message), 0ULL};
        mmgr_line_put(&line, "run_channel: a carrier is from 1 to ");
        mmgr_line_decimal(&line, RUN_CARRIER_WORDS, 0u);
        mmgr_line_put(&line, " words, and an airlock both a pop and a cross\n");
        mmgr_line_finish(&line);
        run_channel_trace_line(message);
        return 0;
    }
    // the gated list the carrier reads, named after its `--gated`, and the faulted table after its `--faulted`
    for (unsigned int at = 0u; (at + 1u) < words; at += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_channel.word[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "--gated", .ci = EMBED_FALSE))
        {
            VerbaLinea gated_line = {s_channel.gated_list, sizeof(s_channel.gated_list), 0ULL};
            mmgr_line_put_max(&gated_line, s_channel.word[at + 1u], sizeof(s_channel.gated_list) - 1u);
            mmgr_line_finish(&gated_line);
            s_channel.gated_given = 1;
        }
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_channel.word[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "--faulted", .ci = EMBED_FALSE))
        {
            VerbaLinea faulted_line = {s_channel.faulted_table, sizeof(s_channel.faulted_table), 0ULL};
            mmgr_line_put_max(&faulted_line, s_channel.word[at + 1u], sizeof(s_channel.faulted_table) - 1u);
            mmgr_line_finish(&faulted_line);
            s_channel.faulted_given = 1;
        }
    }
    if ((s_channel.pop_words != 0u) && !s_channel.gated_given)
    {
        run_channel_trace_line(
            "run_channel: an airlock's carrier reads the cross's gated list, and this one is passed none (--gated)\n");
        return 0;
    }
    s_channel.buffer = qry_member_run();
    if (s_channel.buffer == NULL)
    {
        return 0;
    }
    s_channel.words = words;
    s_channel.limit_microseconds = limit_microseconds;
    s_channel.dry =
        (words >= 1u) && (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_channel.word[0],
                                     .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "dry", .ci = EMBED_FALSE));
    s_channel.stopped = 0;
    for (unsigned int at = 1u; at < words; at += 1u)
    {
        s_channel.stopped =
            s_channel.stopped || (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_channel.word[at],
                                             .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "--dry", .ci = EMBED_FALSE));
    }
    s_channel.open = 1;
    return 1;
}

// `length` bytes of a line added to the end of the channel's list: 1, or 0 where the list has no room for them
static int run_channel_listed(const char *line, size_t length)
{
    if ((s_channel.list_size + length) > sizeof(s_channel_list))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_channel_list + s_channel.list_size, .src = line, .bytes = length);
    s_channel.list_size += length;
    return 1;
}

// the code and cases of the question, passed as the blobs `code_name` and `cases_name`, with one line for each case as
// the carrier reads them. The return is 1, or 0 where the run dumped either
static int run_channel_write(const RunQuestion *question, const char *code_name, const char *cases_name)
{
    if (qry_member_append(code_name, question->code, question->code_size, QRY_ORDINARY) == 0)
    {
        return 0;
    }
    // the text has room for every case at its longest
    VerbaLinea cases = {s_cases_text, sizeof(s_cases_text), 0ULL};
    for (unsigned int place = 0u; place < question->cases; place += 1u)
    {
        for (unsigned int at = 0u; at < RUN_IN_WORDS; at += 1u)
        {
            if (at != 0u)
            {
                mmgr_line_ch(&cases, ' ');
            }
            mmgr_line_hex(&cases, question->word[place][at], 0u);
        }
        mmgr_line_ch(&cases, '\n');
    }
    return mmgr_line_ok(&cases) && (qry_member_append(cases_name, s_cases_text, cases.at, QRY_ORDINARY) != 0);
}

// The answers of the questions of a round, and the names that find them, at the place of each question in the round
static QryNamed s_round_named[RUN_QUESTIONS_MAX];
static QryNamed s_round_scratch[RUN_QUESTIONS_MAX];

static void run_channel_round_read(unsigned int first, unsigned int count, int alone, const char *prefix,
                                   unsigned long long from)
{
    unsigned int named = 0u;
    for (unsigned int at = first; at < count; at += 1u)
    {
        s_round_records[at] = NULL;
        if (!alone && (s_faulted[at] != 0u))
        {
            continue;
        }
        char code_name[RUN_NAME_MAX_LEN];
        char cases_name[RUN_NAME_MAX_LEN];
        char answers_name[RUN_NAME_MAX_LEN];
        run_channel_named(at, alone, code_name, cases_name, answers_name);
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_round_named[named], .bytes = sizeof(s_round_named[named]),
                   .val = 0);
        VerbaLinea name_line = mmgr_line_over(s_round_named[named].name, sizeof(s_round_named[named].name));
        mmgr_line_put(&name_line, prefix);
        mmgr_line_put(&name_line, answers_name);
        (void)mmgr_line_finish(&name_line);
        s_round_named[named].at = at;
        named += 1u;
    }
    (void)qry_member_latest_named(s_round_named, s_round_scratch, named, from, s_round_records, NULL);
}

// The blob `answer` that the carrier passed for a question, read into `question`. It is the outcome that its first line
// names, and the answer of each case where it answered. Where the question has a time, it is the time that the second
// line gives. That is its launches together, and the least and the max that one took.
//
// The caller finds the record at the place of the round or past it. A blob of the name from before the round counts as
// none. A timed question that the carrier gives no time for answered nothing worth a read
static void run_channel_read(RunQuestion *question, const QryRecord *answer)
{
    question->outcome = RUN_NOTHING;
    question->nanoseconds = 0ULL;
    question->least = 0ULL;
    question->max = 0ULL;
    question->clock_address = 0u;
    question->cases_address = 0ULL;
    const unsigned char *const bytes = (answer != NULL) ? QRY_RECORD_BLOB(answer) : NULL;
    const unsigned long long size = (answer != NULL) ? answer->blob_length : 0ULL;
    if (size == 0ULL)
    {
        // a question that the carrier ended the round before, after a launch that faulted the part or hung. No one
        // carried it, nothing stored it, and the call puts it again after the conference ruled
        question->outcome = RUN_NO_CHANNEL;
        VerbaLinea refused = {question->refused, sizeof(question->refused), 0ULL};
        mmgr_line_put(&refused, "the carrier wrote no answer: it ended the round before it");
        mmgr_line_finish(&refused);
        return;
    }
    // the first line, the answer. After it, in any order, come the lines that the carrier adds. They are the registers
    // that it read from the part, and the time that its launches took. The call reads that time wherever it is
    const unsigned char *const first_end =
        (const unsigned char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = bytes, .bytes = (size_t)size, .val = '\n');
    const size_t first_length = (first_end != NULL) ? (size_t)(first_end - bytes) : (size_t)size;
    const size_t copied = (first_length < (sizeof(s_answer_line) - 1u)) ? first_length : (sizeof(s_answer_line) - 1u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_answer_line, .src = bytes, .bytes = copied);
    s_answer_line[copied] = '\0';
    char timed_line[128] = "";
    unsigned long long line_at = (first_end != NULL) ? (unsigned long long)(first_end - bytes) + 1ULL : size;
    while (line_at < size)
    {
        char line[128];
        if (!line_read(bytes, size, &line_at, line, sizeof(line)))
        {
            break;
        }
        if (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "timed ", .ci = EMBED_FALSE))
        {
            VerbaLinea timed_text = {timed_line, sizeof(timed_line), 0ULL};
            mmgr_line_put_max(&timed_text, line, sizeof(timed_line) - 1u);
            mmgr_line_finish(&timed_text);
        }
        if (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "clock address ", .ci = EMBED_FALSE))
        {
            // the timer register's address, in hex as the carrier writes it
            question->clock_address =
                (unsigned int)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = line + 14, .end = NULL, .base = 16);
        }
        if (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "cases address ", .ci = EMBED_FALSE))
        {
            // the device address of the cases, in hex as the carrier writes it
            question->cases_address =
                EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = line + 14, .end = NULL, .base = 16);
        }
    }
    unsigned int launches = 0u;
    const char *timed_at = timed_line;
    int timed = line_characters(&timed_at, "timed ") && line_unsigned(&timed_at, &launches) &&
                line_number(&timed_at, 0, &question->nanoseconds);
    // the least launch and the max follow where the carrier timed them
    if (timed && line_number(&timed_at, 0, &question->least))
    {
        line_number(&timed_at, 0, &question->max);
    }
    timed = timed && (launches == question->launches);
    s_answer_line[EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = s_answer_line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = "\r\n")] = '\0';
    if (!EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = s_answer_line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                    .other = "answered", .ci = EMBED_FALSE))
    {
        question->outcome = (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = s_answer_line,
                                        .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "skipped", .ci = EMBED_FALSE))
                                ? (unsigned int)RUN_GATED
                                : (unsigned int)RUN_ILLEGAL;
        VerbaLinea refused = {question->refused, sizeof(question->refused), 0ULL};
        mmgr_line_put_max(&refused, s_answer_line, 120ULL);
        mmgr_line_finish(&refused);
        // a refusal calls a conference, the carrier's accounts after the refusal's line passed with the teacher's
        if (question->outcome == RUN_ILLEGAL)
        {
            char how[160];
            VerbaLinea how_line = {how, sizeof(how), 0ULL};
            mmgr_line_put(&how_line, "the part refused it, ");
            mmgr_line_put_max(&how_line, s_answer_line, 120ULL);
            mmgr_line_finish(&how_line);
            const unsigned long long output_at =
                (first_end != NULL) ? (unsigned long long)(first_end - bytes) + 1ULL : size;
            run_channel_conference_called(question, how, bytes + output_at, size - output_at);
            run_channel_line_ruled(question);
        }
        return;
    }
    const char *at = s_answer_line + 8u;
    for (unsigned int place = 0u; place < question->cases; place += 1u)
    {
        const char *after_word = NULL;
        question->answered[place] =
            EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = at, .end = &after_word, .base = 16);
        if (after_word == at)
        {
            VerbaLinea refused = {question->refused, sizeof(question->refused), 0ULL};
            mmgr_line_put(&refused, "the carrier answered ");
            mmgr_line_decimal(&refused, place, 0u);
            mmgr_line_put(&refused, " of ");
            mmgr_line_decimal(&refused, question->cases, 0u);
            mmgr_line_put(&refused, " cases");
            mmgr_line_finish(&refused);
            return;
        }
        at = after_word;
    }
    if ((question->launches != 0u) && !timed)
    {
        VerbaLinea refused = {question->refused, sizeof(question->refused), 0ULL};
        mmgr_line_put(&refused, "the carrier gave no time for ");
        mmgr_line_decimal(&refused, question->launches, 0u);
        mmgr_line_put(&refused, " launches");
        mmgr_line_finish(&refused);
        return;
    }
    question->outcome = RUN_ANSWERED;
}

// `question` passed as the next question of a dry run, with its line added to the list of the run, and read as gated.
// Nothing carries it, and nothing answers it
static void run_channel_dry_written(RunQuestion *question)
{
    char code_name[RUN_NAME_MAX_LEN];
    char cases_name[RUN_NAME_MAX_LEN];
    char answers_name[RUN_NAME_MAX_LEN];
    char line[RUN_LINE_MAX_LEN];
    s_channel.dry_written += 1u;
    run_channel_named(s_channel.dry_written, 0, code_name, cases_name, answers_name);
    const size_t line_length =
        run_channel_list_line_written(line, sizeof(line), code_name, cases_name, answers_name, question);
    const int written = run_channel_write(question, code_name, cases_name) && (line_length != 0u) &&
                        run_channel_listed(line, line_length);
    question->outcome = written ? (unsigned int)RUN_GATED : (unsigned int)RUN_NO_CHANNEL;
    VerbaLinea refused = {question->refused, sizeof(question->refused), 0ULL};
    mmgr_line_put(&refused, written ? "dry: written, carried by nothing" : "dry: the question could not be written");
    mmgr_line_finish(&refused);
}

void run_channel_close(void)
{
    // the carrier that follows the rounds ends first, so that what it passed is in the run before the lessons. Each
    // carrier on standby ends with it
    run_channel_follower_ended();
    run_channel_standbys_ended();
    // the lessons the run does not hold, passed whole, so that the run ends with every lesson that it taught
    if (s_channel.open && (s_channel.buffer != NULL) && !overseer_lessons_passed(s_channel.buffer))
    {
        run_channel_trace_line("run_channel: the lessons could not be passed to the run\n");
    }
    // the dry run's list, every question it wrote, passed whole
    if (s_channel.open && s_channel.dry && (s_channel.list_size != 0u) &&
        (qry_member_append("questions.txt", s_channel_list, s_channel.list_size, QRY_ORDINARY) == 0))
    {
        run_channel_trace_line("run_channel: the dry run's list could not be passed to the run\n");
    }
    // the call writes R back where it changed, and where the call read it whole
    if (s_record.changed && (s_record_path[0] != '\0') && !kqr_write(&s_record, s_record_path))
    {
        char message[RUN_PATH_MAX_LEN + 64u];
        VerbaLinea line = {message, sizeof(message), 0ULL};
        mmgr_line_put(&line, "record: ");
        mmgr_line_put(&line, s_record_path);
        mmgr_line_put(&line, " could not be written\n");
        mmgr_line_finish(&line);
        run_channel_trace_line(message);
    }
    kqr_free(&s_record);
    s_record_path[0] = '\0';
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_channel, .bytes = sizeof(s_channel), .val = 0);
}

const char *run_channel_carrier(void)
{
    return s_channel.open ? s_channel.word[0] : "none";
}

// The record. It holds a question's identity, the record's answer to it, and a question stored in the record.
// Also the registers past, the record written, a line of the list, and the round passed.

// 1 where the probe of `question` is a late operation. The carrier then gives it write barrier 0 (cubin_run_safe_word).
// The vendor's tables name the operation, as the carrier reads them. Without the tables, no probe is late
static int run_channel_probe_late(const RunQuestion *question)
{
    if ((question->place == RUN_PLACE_NONE) ||
        ((((unsigned long long)question->place * 16ULL) + 16ULL) > question->code_size))
    {
        return 0;
    }
    unsigned long long low = 0ULL;
    unsigned long long high = 0ULL;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &low, .src = question->code + ((size_t)question->place * 16u),
               .bytes = sizeof(low));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &high, .src = question->code + ((size_t)question->place * 16u) + 8u,
               .bytes = sizeof(high));
    const char *const operation = cubin_safe_mnemonic(low, high);
    return (operation != NULL) && (sass_operation_schedule_named(operation) == SASS_SCHEDULE_LATE);
}

// the identity of a question as R stores it: the hash of its code, its registers, and its shape and launches. Then its
// count of cases and the hash of its cases, into `identity`.
//
// The hash goes on over the write barrier of a late probe, as the carrier sets it. R then holds no answer that the part
// gave to a late probe with no barrier. The code of every other question hashes as the protocol sends it
void run_channel_identity(const RunQuestion *question, KqrIdentity *identity)
{
    unsigned long long code = 0xcbf29ce484222325ULL;
    for (unsigned long long at = 0ULL; at < question->code_size; at += 1ULL)
    {
        code = (code ^ question->code[at]) * 0x100000001b3ULL;
    }
    if (run_channel_probe_late(question))
    {
        code = (code ^ 0ULL) * 0x100000001b3ULL;
    }
    unsigned long long cases = 0xcbf29ce484222325ULL;
    const unsigned char *const words = (const unsigned char *)question->word;
    const size_t bytes = (size_t)question->cases * sizeof(question->word[0]);
    for (size_t at = 0u; at < bytes; at += 1u)
    {
        cases = (cases ^ words[at]) * 0x100000001b3ULL;
    }
    identity->code = code;
    identity->registers = question->registers;
    identity->threads = question->threads;
    identity->blocks = question->blocks;
    identity->launches = question->launches;
    identity->cases = question->cases;
    identity->cases_hash = cases;
}

// 1 where R holds an answer to the untimed question `question`, and the call then answers it from R, as R stores them.
// Answers come with the word of every case, and illegal comes as blocked from the part. A query that timed out or that
// R holds censored is no answer
static int run_channel_recorded(RunQuestion *question)
{
    static KqrQuery s_found;
    KqrIdentity identity;
    if ((question->launches != 0u) || !s_record.open)
    {
        return 0;
    }
    run_channel_identity(question, &identity);
    // a censored query is open, as a timed-out one is. The part never saw it. The cross reads it again, and the gate
    // reads it under its current rules. A block of the vendor stands only where the current cross reads it so. A
    // conference can admit one blocked for an unknown key
    if (!kqr_find(&s_record, &identity, &s_found) || (s_found.answer == KQR_TIMED_OUT) ||
        (s_found.answer == KQR_CENSORED))
    {
        return 0;
    }
    const int answers = (s_found.answer == KQR_ANSWERS);
    const int blocked = (s_found.answer == KQR_ILLEGAL);
    question->outcome = answers   ? (unsigned int)RUN_ANSWERED
                        : blocked ? (unsigned int)RUN_GATED
                                  : (unsigned int)RUN_NOTHING;
    run_channel_refused(question, s_found.refusal);
    for (unsigned int place = 0u; answers && (place < question->cases) && (place < s_found.words); place += 1u)
    {
        question->answered[place] = s_found.word[place];
    }
    question->cases_address = answers ? s_found.cases_address : 0ULL;
    return 1;
}

// What came back of the carried question `question`, stored in R: an untimed one as a query, and a timed one as a
// sample. It is answers, illegal, nothing, timed_out where its time ran out, or censored where the gate blocked it. The
// call stores nowhere a question that nothing carried
static void run_channel_stored(const RunQuestion *question)
{
    static KqrQuery s_stored;
    static KqrSample s_sample;
    unsigned int answer = KQR_ANSWER_COUNT;
    switch (question->outcome)
    {
    case RUN_ANSWERED:
        answer = KQR_ANSWERS;
        break;
    case RUN_ILLEGAL:
        answer = KQR_ILLEGAL;
        break;
    case RUN_GATED:
        answer = KQR_CENSORED;
        break;
    case RUN_NOTHING:
        answer = (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = question->refused, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = interface_ending_name(INTERFACE_ENDING_OUT_OF_TIME),
                             .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE) != NULL)
                     ? KQR_TIMED_OUT
                     : KQR_NOTHING;
        break;
    default:
        return;
    }
    if (!s_record.open)
    {
        return;
    }
    KqrIdentity identity;
    run_channel_identity(question, &identity);
    if (question->launches != 0u)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_sample, .bytes = sizeof(s_sample), .val = 0);
        s_sample.identity = identity;
        s_sample.answer = answer;
        s_sample.nanoseconds = question->nanoseconds;
        s_sample.launched = (question->max != 0ULL) ? 1 : 0;
        s_sample.least = question->least;
        s_sample.max = question->max;
        VerbaLinea refusal = {s_sample.refusal, sizeof(s_sample.refusal), 0ULL};
        mmgr_line_put_max(&refusal, question->refused, sizeof(s_sample.refusal) - 1u);
        mmgr_line_finish(&refusal);
        kqr_sample(&s_record, &s_sample);
        return;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_stored, .bytes = sizeof(s_stored), .val = 0);
    s_stored.identity = identity;
    s_stored.answer = answer;
    VerbaLinea refusal = {s_stored.refusal, sizeof(s_stored.refusal), 0ULL};
    mmgr_line_put_max(&refusal, question->refused, sizeof(s_stored.refusal) - 1u);
    mmgr_line_finish(&refusal);
    for (unsigned int place = 0u;
         (question->outcome == RUN_ANSWERED) && (place < question->cases) && (place < KQR_WORDS); place += 1u)
    {
        s_stored.word[place] = question->answered[place];
        s_stored.words += 1u;
    }
    s_stored.cases_address = (question->outcome == RUN_ANSWERED) ? question->cases_address : 0ULL;
    kqr_store(&s_record, &s_stored);
}

int run_channel_registers_past(const char *ksc)
{
    static KscFile s_file;
    static KscRow s_row;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_registers_reach, .val = 0, .bytes = sizeof(s_registers_reach));
    ksc_read(&s_file, ksc);
    KfileLinesWalk walk = {0};
    for (unsigned int line = 0u; line < s_file.lines; line += 1u)
    {
        if (ksc_row_read(kfile_lines_line(&s_file, &walk, line), "run", &s_row))
        {
            (void)ksc_reach_read(&s_row, &s_registers_reach);
        }
    }
    kfile_lines_walk_end(&walk);
    ksc_free(&s_file);
    return s_registers_reach.answered != 0u;
}

unsigned int run_channel_registers_reaching(unsigned int named)
{
    return ksc_reach_count(&s_registers_reach, named, 0u);
}

int run_channel_record(const char *path, const char *member, const char *mode)
{
    char error[1280];
    s_record_path[0] = '\0';
    if (!kqr_read(&s_record, path, member, error, sizeof(error)))
    {
        char message[sizeof(error) + 16u];
        VerbaLinea line = {message, sizeof(message), 0ULL};
        mmgr_line_put(&line, "record: ");
        mmgr_line_put(&line, error);
        mmgr_line_ch(&line, '\n');
        mmgr_line_finish(&line);
        run_channel_trace_line(message);
        return 0;
    }
    VerbaLinea record_path = {s_record_path, sizeof(s_record_path), 0ULL};
    mmgr_line_put(&record_path, path);
    mmgr_line_finish(&record_path);
    // R, a view of the table of queries of the run, written as its rows build it. With no run, the call writes it as
    // stored
    kqr_tabled(&s_record, qry_member_run(), path);
    kqr_mark(&s_record, KQR_CYCLE_RECORD, mode);
    // the vendor's tables of the part `member`, which name a probe's operation (run_channel_probe_late). Where the
    // tables step did not pull them, no probe reads as late, and the carrier gives none a barrier
    (void)cubin_safe_tables_read(member);
    return 1;
}

// the line of the list of the channel for its `place`th question, into `line`, which has room for RUN_LINE_MAX_LEN,
// with its end kept. It is empty where the list holds no such line
static void run_channel_list_line(unsigned int place, char *line)
{
    size_t at = 0u;
    for (unsigned int seen = 0u; (seen < place) && (at < s_channel.list_size); seen += 1u)
    {
        const char *const end = (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = s_channel_list + at,
                                                         .bytes = s_channel.list_size - at, .val = '\n');
        at = (end != NULL) ? ((size_t)(end - s_channel_list) + 1u) : s_channel.list_size;
    }
    const char *const end = (at < s_channel.list_size)
                                ? (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = s_channel_list + at,
                                                           .bytes = s_channel.list_size - at, .val = '\n')
                                : NULL;
    size_t length = (at >= s_channel.list_size) ? 0u
                    : (end != NULL)             ? ((size_t)(end - (s_channel_list + at)) + 1u)
                                                : (s_channel.list_size - at);
    length = (length < (RUN_LINE_MAX_LEN - 1u)) ? length : (RUN_LINE_MAX_LEN - 1u);
    if (length != 0u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = line, .src = s_channel_list + at, .bytes = length);
    }
    line[length] = '\0';
}

// The round that goes to the carrier next, the list of the channel, added as critical as questions.txt. It is on disk
// before the carrier starts, so that a launch that faults the part leaves the record of what the carrier got. The
// return is the place after the list in the schedule of the run. Every answer of the round lies at it or past it.
// It is 0 where the call could not put the list on disk, and then the round does not go to the carrier.
//
// The place comes from the list itself and not from the count of the schedule. A carrier that follows can answer
// before this thread reads that count, and the count then lies past its answers
static unsigned long long run_channel_round_passed(void)
{
    const QryRecord *list = NULL;
    unsigned long long place = 0ULL;
    return (qry_member_append("questions.txt", s_channel_list, s_channel.list_size, QRY_CRITICAL) &&
            qry_member_latest("questions.txt", &list, &place))
               ? (place + 1ULL)
               : 0ULL;
}

// The airlock. It holds the cross run over the list and passed or gated, and the questions named and
// relisted. Also the check traced, and a register refusal put again with the count raised.

// The words `command`, ended by NULL, run as a process with `limit_microseconds`. What it printed goes back as the
// returned blob. The return is the code that it exited with, or -1 where it did not start or did not exit by itself
static long long run_channel_airlock_ran(const char *const *command, unsigned long long limit_microseconds,
                                         const char *member)
{
    // the interface's command is a list of words it does not write to; the cast only meets its declared type
    const InterfaceProbe probe = {command, NULL, limit_microseconds};
    InterfaceAnswer answer = {0};
    answer.output = s_airlock_output;
    answer.output_capacity = sizeof(s_airlock_output);
    EngineError error = {0};
    // the lessons the run does not hold and what this process passed, moved into the run before the airlock reads
    // them. What it passed moves in again once it ends
    (void)overseer_lessons_passed(s_channel.buffer);
    qry_member_settled();
    const long ran = interface_probe_run(&probe, &answer, &error);
    qry_member_rings_settled();
    const unsigned long long copied =
        (answer.output_bytes < sizeof(s_airlock_output)) ? answer.output_bytes : sizeof(s_airlock_output);
    // what the pop and the cross printed, the airlock's trace (qry_member.h)
    if (s_channel.buffer != NULL)
    {
        qry_member_append(member, s_airlock_output, copied, QRY_ORDINARY);
    }
    if ((ran != 0L) || (answer.ending != INTERFACE_ENDING_EXITED))
    {
        return -1LL;
    }
    // an exit code is far below what a long long counts
    return (long long)answer.code;
}

// The airlock that the round on the list of the channel, `questions` of them, passes before the part. The call passes
// the list as RUN_AIRLOCK_LIST, with the answers of each question named RUN_AIRLOCK_ANSWERS before its own name. Thus
// what the pop passes is apart from the own answers of the round. The pop runs over it, and gives the code of
// each question as the part would get it. The cross runs over the codes, and gives the gated list that the
// carrier reads (--gated).
//
// The return is 1 where the pop and the cross ran, and the cross read the round (exit 0, or 1 where it gated some).
// The call must also pass the gated list after the list. Else the return is 0, and the round does not go to the
// carrier
static int run_channel_airlock_passed(unsigned int questions)
{
    // the list renamed, a record at max as long as the list's room
    static char s_renamed[RUN_LIST_ROOM];
    if ((s_channel.list_size + ((size_t)questions * sizeof(RUN_AIRLOCK_ANSWERS))) > sizeof(s_renamed))
    {
        return 0;
    }
    char *const renamed = s_renamed;
    size_t length = 0u;
    for (size_t at = 0u; at < s_channel.list_size;)
    {
        const char *const line = s_channel_list + at;
        const char *const end = (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = line,
                                                         .bytes = s_channel.list_size - at, .val = '\n');
        const size_t line_length = (end != NULL) ? (size_t)(end - line) : (s_channel.list_size - at);
        at += line_length + 1u;
        // a line is `<code> <registers> <cases> <answers> <probe> <launches> <case bytes> <record bytes>`: the answers
        // are its fourth word
        size_t fourth = 0u;
        // each of the first three spaces, reached from the one before it
        for (unsigned int spaces = 0u; (fourth < line_length) && (spaces < 3u); spaces += 1u)
        {
            const char *const space = (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = line + fourth,
                                                               .bytes = line_length - fourth, .val = ' ');
            fourth = (space != NULL) ? ((size_t)(space - line) + 1u) : line_length;
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = renamed + length, .src = line, .bytes = fourth);
        length += fourth;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = renamed + length, .src = RUN_AIRLOCK_ANSWERS,
                   .bytes = sizeof(RUN_AIRLOCK_ANSWERS) - 1u);
        length += sizeof(RUN_AIRLOCK_ANSWERS) - 1u;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = renamed + length, .src = line + fourth, .bytes = line_length - fourth);
        length += line_length - fourth;
        renamed[length] = '\n';
        length += 1u;
    }
    const unsigned long long passed = qry_member_append(RUN_AIRLOCK_LIST, renamed, length, QRY_ORDINARY);
    // the sequence of the list, after the call moves it into the run. The gated list and the refusals that the cross
    // passes come after it
    const unsigned long long began = (passed != 0ULL) ? qry_member_settled() : 0ULL;
    s_channel.airlock_began = began;
    if (began == 0ULL)
    {
        return 0;
    }
    const unsigned long long limit = s_channel.limit_microseconds * ((questions != 0u) ? questions : 1u);
    char list_option[] = "--list";
    char list_name[] = RUN_AIRLOCK_LIST;
    const char *command[RUN_CARRIER_WORDS + 4u];
    unsigned int words = 0u;
    for (; words < s_channel.pop_words; words += 1u)
    {
        command[words] = s_channel.pop[words];
    }
    command[words] = list_option;
    command[words + 1u] = list_name;
    command[words + 2u] = NULL;
    const unsigned long long pop_began = run_channel_now();
    const long long popped = run_channel_airlock_ran(command, limit, "airlock_pop.txt");
    s_channel.pop_nanoseconds += run_channel_now() - pop_began;
    if (popped != 0LL)
    {
        return 0;
    }
    // the cross's words, the list after its first, and after its last the refusals it passes the teacher and the probe
    // places it read clear
    char gated_name[] = RUN_AIRLOCK_GATED;
    char read_name[] = RUN_AIRLOCK_READ;
    command[0] = s_channel.cross[0];
    command[1] = list_name;
    for (words = 1u; words < s_channel.cross_words; words += 1u)
    {
        command[words + 1u] = s_channel.cross[words];
    }
    command[words + 1u] = gated_name;
    command[words + 2u] = read_name;
    command[words + 3u] = NULL;
    const unsigned long long cross_began = run_channel_now();
    const long long crossed = run_channel_airlock_ran(command, limit, "airlock_cross.txt");
    s_channel.cross_nanoseconds += run_channel_now() - cross_began;
    if ((crossed != 0LL) && (crossed != 1LL))
    {
        return 0;
    }
    const unsigned char *gated = NULL;
    unsigned long long gated_size = 0ULL;
    unsigned long long gated_sequence = 0ULL;
    return qry_member_blob(s_channel.gated_list, &gated, &gated_size, &gated_sequence) && (gated_sequence >= began);
}

// 1 where the round on the list of the channel, `questions` of them, can go to the carrier. That is so where:
//
// - it passed the airlock
// - the channel has none, and its carrier gets the gated list of a cross that read the whole pass before it
// - the channel is dry with no airlock at all, where nothing reaches the part, and there is nothing to block from it
//
// Else the return is 0, and the call reports `why` into `refused`, which has room for `room`. Nothing that the vendor
// did not read goes to the part
static int run_channel_airlocked(unsigned int questions, char *refused, size_t room)
{
    if (s_channel.pop_words != 0u)
    {
        if (run_channel_airlock_passed(questions))
        {
            return 1;
        }
        VerbaLinea refusal_line = {refused, room, 0ULL};
        mmgr_line_put(&refusal_line, "the airlock: the cross did not read this round, and nothing goes to the part");
        mmgr_line_finish(&refusal_line);
        return 0;
    }
    if (s_channel.gated_given || s_channel.dry)
    {
        return 1;
    }
    VerbaLinea refusal_line = {refused, room, 0ULL};
    mmgr_line_put(&refusal_line,
                  "the airlock: the channel has none, its carrier no gated list, and nothing goes to the part");
    mmgr_line_finish(&refusal_line);
    return 0;
}

// the names of the blobs of the question at `at` of a round. Where `alone` is 1, they are the names of a question
// carried alone. Each goes into its own room of RUN_NAME_MAX_LEN
static void run_channel_named(unsigned int at, int alone, char *code_name, char *cases_name, char *answers_name)
{
    static const char *const s_stems[3] = {"question", "cases", "answers"};
    static const char *const s_endings[3] = {".bin", ".txt", ".txt"};
    char *const names[3] = {code_name, cases_name, answers_name};
    for (unsigned int name = 0u; name < 3u; name += 1u)
    {
        VerbaLinea line = {names[name], RUN_NAME_MAX_LEN, 0ULL};
        mmgr_line_put(&line, s_stems[name]);
        if (!alone)
        {
            mmgr_line_decimal(&line, at, 0u);
        }
        mmgr_line_put(&line, s_endings[name]);
        mmgr_line_finish(&line);
    }
}

// The line of the question `question` on the channel's list, `<code> <registers> <cases> <answers> <probe> <launches>
// <case bytes> <record bytes> <shared bytes> <threads> <blocks> <composed places>`, written into `line`, which has room
// for `room`: its length, or 0 where it did not fit. The carrier reads no word past the launches. The cross reads the
// rest
size_t run_channel_list_line_written(char *line, size_t room, const char *code_name, const char *cases_name,
                                     const char *answers_name, const RunQuestion *question)
{
    VerbaLinea written = {line, room, 0ULL};
    mmgr_line_put(&written, code_name);
    mmgr_line_ch(&written, ' ');
    mmgr_line_decimal(&written, question->registers, 0u);
    mmgr_line_ch(&written, ' ');
    mmgr_line_put(&written, cases_name);
    mmgr_line_ch(&written, ' ');
    mmgr_line_put(&written, answers_name);
    mmgr_line_ch(&written, ' ');
    mmgr_line_decimal(&written, question->place, 0u);
    mmgr_line_ch(&written, ' ');
    mmgr_line_decimal(&written, question->launches, 0u);
    mmgr_line_ch(&written, ' ');
    mmgr_line_decimal(&written, RUN_CASE_BYTES, 0u);
    mmgr_line_ch(&written, ' ');
    mmgr_line_decimal(&written, RUN_RECORD_BYTES, 0u);
    mmgr_line_ch(&written, ' ');
    mmgr_line_decimal(&written, question->shared_bytes, 0u);
    mmgr_line_ch(&written, ' ');
    mmgr_line_decimal(&written, question->threads, 0u);
    mmgr_line_ch(&written, ' ');
    mmgr_line_decimal(&written, question->blocks, 0u);
    mmgr_line_ch(&written, ' ');
    mmgr_line_decimal(&written, question->composed_places, 0u);
    mmgr_line_ch(&written, '\n');
    return (size_t)mmgr_line_finish(&written);
}

// The questions of `questions` from `first` to `count`, put on the list of the channel again, one line each. Their
// blobs are as the call passed them, named as run_channel_named names them. In a round, the list leaves out each
// question that faulted the part (s_faulted). The return is 1, or 0 where there was no memory for the list
static int run_channel_relisted(RunQuestion *const *questions, unsigned int first, unsigned int count, int alone)
{
    s_channel.list_size = 0u;
    int listed = 1;
    for (unsigned int at = first; listed && (at < count); at += 1u)
    {
        if (!alone && (s_faulted[at] != 0u))
        {
            continue;
        }
        char code_name[RUN_NAME_MAX_LEN];
        char cases_name[RUN_NAME_MAX_LEN];
        char answers_name[RUN_NAME_MAX_LEN];
        char line[RUN_LINE_MAX_LEN];
        run_channel_named(at, alone, code_name, cases_name, answers_name);
        const size_t line_length =
            run_channel_list_line_written(line, sizeof(line), code_name, cases_name, answers_name, questions[at]);
        listed = (line_length != 0u) && run_channel_listed(line, line_length);
    }
    return listed;
}

// The trace that the teacher writes of the check before the part (qry_member.h, the record `teacher`). It is `message`
// of the question `question`, a line passed to the trace of the run after its identity, as run_channel_traced passes
// one. Thus a branch that the learner took traces back to the check that put its question
static void run_channel_check_traced(const RunQuestion *question, const char *message)
{
    const unsigned int priority = (run_channel_on_line() != 0ULL) ? QRY_PANIC : QRY_ORDINARY;
    if (s_channel.buffer == NULL)
    {
        return;
    }
    KqrIdentity numbered;
    char identity[96];
    char line[1024];
    run_channel_identity(question, &numbered);
    kqr_identity_text(&numbered, identity, sizeof(identity));
    VerbaLinea written = {line, sizeof(line), 0ULL};
    mmgr_line_put(&written, "teacher: ");
    mmgr_line_put(&written, identity);
    mmgr_line_put(&written, " checked: ");
    mmgr_line_put_max(&written, message, sizeof(line) - 128u);
    mmgr_line_ch(&written, '\n');
    if (mmgr_line_ok(&written))
    {
        qry_member_append("trace", line, written.at, priority);
    }
}

static void run_channel_spans(const unsigned char *list, unsigned long long size, unsigned int first,
                              unsigned int count, int alone)
{
    // the stem of a line before the place of its question: the airlock's mark, then the stem of the answers
    char code_name[RUN_NAME_MAX_LEN];
    char cases_name[RUN_NAME_MAX_LEN];
    char answers_name[RUN_NAME_MAX_LEN];
    char stem[RUN_NAME_MAX_LEN + sizeof(RUN_AIRLOCK_ANSWERS)];
    run_channel_named(0u, 1, code_name, cases_name, answers_name);
    VerbaLinea stem_line = {stem, sizeof(stem), 0ULL};
    mmgr_line_put(&stem_line, RUN_AIRLOCK_ANSWERS);
    mmgr_line_put_max(&stem_line, answers_name,
                      EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = answers_name,
                                 .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "."));
    const size_t stem_length = (size_t)mmgr_line_finish(&stem_line);
    for (unsigned int at = first; at < count; at += 1u)
    {
        s_spans_from[at] = 0ULL;
        s_spans_to[at] = 0ULL;
    }
    for (unsigned long long walk = 0ULL; walk < size;)
    {
        const char *const line = (const char *)(list + walk);
        const char *const end =
            (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = line, .bytes = (size_t)(size - walk), .val = '\n');
        const size_t length = (end != NULL) ? (size_t)(end - line) : (size_t)(size - walk);
        const unsigned long long begun = walk;
        walk += (unsigned long long)length + 1ULL;
        if ((length <= stem_length) ||
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = line, .other = stem, .bytes = stem_length) != 0))
        {
            continue;
        }
        // the place of the question: none after the stem of a question alone, its decimal place after any other
        unsigned long long place = first;
        const char *after = line + stem_length;
        if (!alone)
        {
            char digits[24];
            const size_t digits_length =
                (length - stem_length < (sizeof(digits) - 1u)) ? (length - stem_length) : (sizeof(digits) - 1u);
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = digits, .src = after, .bytes = digits_length);
            digits[digits_length] = '\0';
            const char *digits_end = NULL;
            place = EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = digits, .end = &digits_end, .base = 10);
            after += (digits_end != NULL) ? (size_t)(digits_end - digits) : 0u;
            if ((digits_end == digits) || (place < first) || (place >= count))
            {
                continue;
            }
        }
        if ((after >= (line + length)) || (*after != ' '))
        {
            continue;
        }
        // the test above bounds the place below count, an unsigned int
        const unsigned int at = (unsigned int)place;
        s_spans_from[at] = (s_spans_to[at] == 0ULL) ? begun : s_spans_from[at];
        s_spans_to[at] = (walk < size) ? walk : size;
    }
}

// The refusals that the cross of the airlock passed for the round that it read last. The call reads each question of
// `questions` from `first` to `count` from them, by the stem of its answers, and traces every refusal of a question. A
// question can have no shape of its own, so that the carrier sizes its blocks. Its only refusals can be for registers
// past the count that its kernel allots. Such a question gets the count that clears every refusal of it, where that
// count is past its own, and the call traces that. The return is the count of questions that got a count
static unsigned int run_channel_raised(RunQuestion *const *questions, unsigned int first, unsigned int count, int alone)
{
    const unsigned char *gated_list = NULL;
    unsigned long long size = 0ULL;
    unsigned long long sequence = 0ULL;
    if (!qry_member_blob(RUN_AIRLOCK_GATED, &gated_list, &size, &sequence) || (sequence < s_channel.airlock_began))
    {
        return 0u;
    }
    // the lines of each question, found in one walk of the list
    run_channel_spans(gated_list, size, first, count, alone);
    unsigned int raised = 0u;
    for (unsigned int at = first; at < count; at += 1u)
    {
        char code_name[RUN_NAME_MAX_LEN];
        char cases_name[RUN_NAME_MAX_LEN];
        char answers_name[RUN_NAME_MAX_LEN];
        char stem[RUN_NAME_MAX_LEN + sizeof(RUN_AIRLOCK_ANSWERS)];
        run_channel_named(at, alone, code_name, cases_name, answers_name);
        VerbaLinea stem_line = {stem, sizeof(stem), 0ULL};
        mmgr_line_put(&stem_line, RUN_AIRLOCK_ANSWERS);
        mmgr_line_put_max(&stem_line, answers_name,
                          EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = answers_name,
                                     .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "."));
        const size_t stem_length = (size_t)mmgr_line_finish(&stem_line);
        unsigned int clearing = 0u;
        int gated = 0;
        int cleared = 1;
        for (unsigned long long walk = s_spans_from[at]; walk < s_spans_to[at];)
        {
            const char *const line = (const char *)(gated_list + walk);
            const char *const end = (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = line,
                                                             .bytes = (size_t)(size - walk), .val = '\n');
            const size_t length = (end != NULL) ? (size_t)(end - line) : (size_t)(size - walk);
            walk += (unsigned long long)length + 1ULL;
            if ((length <= stem_length) ||
                (EMBED_CALL(memor.cmp, MemoriaCfg, .src = line, .other = stem, .bytes = stem_length) != 0) ||
                (line[stem_length] != ' '))
            {
                continue;
            }
            // a refusal's line: the stem, the count that clears it, and why
            char text[RUN_LINE_MAX_LEN + 512u];
            VerbaLinea text_line = {text, sizeof(text), 0ULL};
            mmgr_line_put_max(&text_line, line + stem_length + 1u, length - stem_length - 1u);
            mmgr_line_finish(&text_line);
            const char *after = NULL;
            const unsigned long long count_read =
                EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = text, .end = &after, .base = 10);
            const char *const why = after + EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = after,
                                                       .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " ");
            char message[RUN_LINE_MAX_LEN + 640u];
            VerbaLinea message_line = {message, sizeof(message), 0ULL};
            mmgr_line_put(&message_line, "gated, ");
            mmgr_line_put(&message_line, why);
            mmgr_line_finish(&message_line);
            run_channel_check_traced(questions[at], message);
            gated = 1;
            // a count of registers is at max what a kernel allots a thread, which an unsigned int represents
            cleared = cleared && (count_read != 0ULL) && (count_read <= 0xffffffffULL);
            clearing = (cleared && ((unsigned int)count_read > clearing)) ? (unsigned int)count_read : clearing;
        }
        const int shaped = (questions[at]->threads != 0u) || (questions[at]->blocks != 0u);
        if (!gated)
        {
            continue;
        }
        if (!cleared)
        {
            run_channel_check_traced(questions[at], "still refused: no count of registers clears it");
            continue;
        }
        if (s_registers_reach.answered == 0u)
        {
            run_channel_check_traced(questions[at],
                                     "still refused: the part has not answered how far a container's code reaches");
            continue;
        }
        // The cross clears a refusal with a count one past the register that it read. The put again takes the least
        // count that the part answered and whose code reaches that register
        const unsigned int reaching = ksc_reach_count(&s_registers_reach, clearing - 1u, 0u);
        if ((reaching == 0u) || (reaching > RUN_REGISTERS_MAX))
        {
            run_channel_check_traced(questions[at], "still refused: no count of registers a kernel allots reaches it");
            continue;
        }
        clearing = reaching;
        if (shaped)
        {
            run_channel_check_traced(
                questions[at], "still refused: a question of a shape of its own is not put again with more registers");
            continue;
        }
        if (clearing <= questions[at]->registers)
        {
            run_channel_check_traced(questions[at], "still refused: the count that clears it is no more than its own");
            continue;
        }
        char message[160];
        VerbaLinea message_line = {message, sizeof(message), 0ULL};
        mmgr_line_put(&message_line, "put again with ");
        mmgr_line_decimal(&message_line, clearing, 0u);
        mmgr_line_put(&message_line, " registers in place of ");
        mmgr_line_decimal(&message_line, questions[at]->registers, 0u);
        mmgr_line_put(&message_line, ", every refusal of it a register past its count");
        mmgr_line_finish(&message_line);
        run_channel_check_traced(questions[at], message);
        questions[at]->registers = clearing;
        raised += 1u;
    }
    return raised;
}

// The admission: a gated question's conference of cross, gate and record, the round checked, the carrier's
// output passed, one question traced and queried

// One question of the round as its admission reads it. That is the stem of its answers, the gate's verdict, and 1 in
// `gated` where the gate blocked it for its key unknown. It is 1 in `reached` where the gate blocked a question of the
// reach under rule 6. Then the count of its instructions that the cross read clear, and its identity, which is empty
// where no party calls its conference
typedef struct
{
    char stem[RUN_NAME_MAX_LEN + sizeof(RUN_AIRLOCK_ANSWERS)];
    char verdict[160];
    char identity[96];
    KqrIdentity numbered;
    unsigned int clear;
    int gated;
    int reached;
} RunAdmission;

// The question `at` of `questions` read into `admission`, against the read list `read` of `size` bytes. The call reads
// the pop's answer and the clear readings of the cross. It writes the identity where the gate calls its conference
static void run_channel_admission_read(RunQuestion *const *questions, unsigned int at, int alone,
                                       const unsigned char *read, unsigned long long size, RunAdmission *admission)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = admission, .bytes = sizeof(*admission), .val = 0);
    char code_name[RUN_NAME_MAX_LEN];
    char cases_name[RUN_NAME_MAX_LEN];
    char answers_name[RUN_NAME_MAX_LEN];
    run_channel_named(at, alone, code_name, cases_name, answers_name);
    VerbaLinea stem_line = {admission->stem, sizeof(admission->stem), 0ULL};
    mmgr_line_put(&stem_line, RUN_AIRLOCK_ANSWERS);
    mmgr_line_put_max(&stem_line, answers_name,
                      EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = answers_name,
                                 .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "."));
    mmgr_line_finish(&stem_line);
    // the pop's answer, the gate's verdict with the part taken out: its first line
    const QryRecord *const popped = s_round_records[at];
    if (popped == NULL)
    {
        return;
    }
    const unsigned char *const answer = QRY_RECORD_BLOB(popped);
    const unsigned long long answer_size = popped->blob_length;
    char *const verdict = admission->verdict;
    VerbaLinea verdict_line = {verdict, sizeof(admission->verdict), 0ULL};
    mmgr_line_put_max(&verdict_line, (const char *)answer, (answer_size < 159ULL) ? answer_size : 159ULL);
    mmgr_line_finish(&verdict_line);
    verdict[EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = verdict, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "\r\n")] = '\0';
    admission->gated = run_channel_key_gated(verdict);
    admission->reached = (questions[at]->reach != 0u) &&
                         EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = verdict, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                    .other = RUN_GATE_REGISTER_RULE, .ci = EMBED_FALSE);
    if (!admission->gated && !admission->reached)
    {
        return;
    }
    // the clear readings of the question by the cross, the lines of the read list that start with its stem. They are
    // of its probe place, or of every instruction of a question read whole, each `<operation> <low> <high>`
    const size_t stem_length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = admission->stem, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    for (unsigned long long walk = s_spans_from[at]; walk < s_spans_to[at];)
    {
        const char *const line = (const char *)(read + walk);
        const char *const end =
            (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = line, .bytes = (size_t)(size - walk), .val = '\n');
        const size_t length = (end != NULL) ? (size_t)(end - line) : (size_t)(size - walk);
        walk += (unsigned long long)length + 1ULL;
        admission->clear +=
            ((length > stem_length) &&
             (EMBED_CALL(memor.cmp, MemoriaCfg, .src = line, .other = admission->stem, .bytes = stem_length) == 0) &&
             (line[stem_length] == ' '))
                ? 1u
                : 0u;
    }
    if (admission->clear != 0u)
    {
        run_channel_identity(questions[at], &admission->numbered);
        kqr_identity_text(&admission->numbered, admission->identity, sizeof(admission->identity));
    }
}

// The conference of the question `at` convened for each encoding that the cross read clear, the lines of the read list
// `read` of `size` bytes that start with `stem`. The call counts each lesson taught that the run did not block in
// `taught`. The verdict of the last conference goes in `ruling`. The return is the count of encodings admitted
static unsigned int run_channel_encodings_ruled(const unsigned char *read, unsigned long long size, unsigned int at,
                                                const char *stem, const char *identity, OverseerRuling *ruling,
                                                unsigned int *taught)
{
    const size_t stem_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = stem, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    unsigned int ruled = 0u;
    for (unsigned long long walk = s_spans_from[at]; walk < s_spans_to[at];)
    {
        const char *const line = (const char *)(read + walk);
        const char *const end =
            (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = line, .bytes = (size_t)(size - walk), .val = '\n');
        const size_t length = (end != NULL) ? (size_t)(end - line) : (size_t)(size - walk);
        walk += (unsigned long long)length + 1ULL;
        if ((length <= stem_length) ||
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = line, .other = stem, .bytes = stem_length) != 0) ||
            (line[stem_length] != ' '))
        {
            continue;
        }
        char operation[64];
        unsigned long long low = 0ULL;
        unsigned long long high = 0ULL;
        char text[400];
        VerbaLinea text_line = {text, sizeof(text), 0ULL};
        mmgr_line_put_max(&text_line, line + stem_length + 1u, length - stem_length - 1u);
        mmgr_line_finish(&text_line);
        const char *cursor = text;
        if (!line_word(&cursor, operation, sizeof(operation)) || !line_number(&cursor, 1, &low) ||
            !line_number(&cursor, 1, &high))
        {
            continue;
        }
        char encoding[48];
        VerbaLinea encoding_line = {encoding, sizeof(encoding), 0ULL};
        mmgr_line_hex(&encoding_line, low, 16u);
        mmgr_line_ch(&encoding_line, ' ');
        mmgr_line_hex(&encoding_line, high, 16u);
        mmgr_line_finish(&encoding_line);
        ruled += overseer_admission(s_channel.buffer, identity, encoding, ruling) ? 1u : 0u;
        *taught += ruling->taught ? 1u : 0u;
    }
    return ruled;
}

// The conference of the question `question` of the reach, blocked under rule 6, convened once. The learner passes its
// account first: the highest register that the question names, and the count that it declares. The call counts a
// lesson taught that the run did not block in `taught`, and the verdict goes in `ruling`. The return is 1 where the
// conference admitted it
static unsigned int run_channel_reach_ruled(const RunQuestion *question, const char *identity, OverseerRuling *ruling,
                                            unsigned int *taught)
{
    char account[160];
    VerbaLinea account_line = {account, sizeof(account), 0ULL};
    mmgr_line_put(&account_line, "asks how far a container's code reaches: names R");
    mmgr_line_decimal(&account_line, question->reach - 1u, 0u);
    mmgr_line_put(&account_line, ", declaring ");
    mmgr_line_decimal(&account_line, question->registers, 0u);
    mmgr_line_put(&account_line, "; admit");
    mmgr_line_finish(&account_line);
    overseer_account(s_channel.buffer, identity, "learner", account);
    char reach[48];
    VerbaLinea reach_line = {reach, sizeof(reach), 0ULL};
    mmgr_line_hex(&reach_line, question->reach - 1u, 16u);
    mmgr_line_ch(&reach_line, ' ');
    mmgr_line_hex(&reach_line, question->registers, 16u);
    mmgr_line_finish(&reach_line);
    const unsigned int ruled = overseer_reach_admission(s_channel.buffer, identity, reach, ruling) ? 1u : 0u;
    *taught += ruling->taught ? 1u : 0u;
    return ruled;
}

// The conferences that the gate calls for the round that the airlock read last. Each is for a question of `questions`,
// from `first` to `count`, where the pop gave a block under the key rule (RUN_GATE_KEY_RULE) as its answer. It is also
// for a question of the reach that the pop blocked under rule 6 (RUN_GATE_REGISTER_RULE). The call reads it against
// what the cross read clear (RUN_AIRLOCK_READ), by the stem of its answers. That is its probe place, or every
// instruction of a question read whole.
//
// Where the cross read any of it clear, the call passes the accounts: of the cross, of the gate and of the record. It
// convenes the conference for each encoding (overseer_admission). For a question of the reach, the learner passes its
// account too, and the conference convenes once (overseer_reach_admission).
//
// Each admission is a lesson that the carrier loads (--lessons), and the question goes in as the round goes to the
// carrier. Every other stays blocked. The call traces each. The return is the count of lessons taught that the run did
// not block.
//
// The conferences of the round come from one read of the run before the first account
static unsigned int run_channel_admitted(RunQuestion *const *questions, unsigned int first, unsigned int count,
                                         int alone)
{
    const unsigned char *read = NULL;
    unsigned long long size = 0ULL;
    unsigned long long sequence = 0ULL;
    if ((count <= first) || !qry_member_blob(RUN_AIRLOCK_READ, &read, &size, &sequence) ||
        (sequence < s_channel.airlock_began))
    {
        return 0u;
    }
    // the pop's answers of the round, each passed after the airlock began, from one walk of the run. Then the lines of
    // each question on the read list, from one walk of the list
    run_channel_round_read(first, count, alone, RUN_AIRLOCK_ANSWERS, s_channel.airlock_began);
    run_channel_spans(read, size, first, count, alone);
    // Each question of the round read once, in one cell at the count of the round. The call gives the cell back before
    // it returns, and it goes on the temporary tier
    RunAdmission *const admissions =
        (RunAdmission *)platform_cell_taken((unsigned long long)(count - first) * sizeof(RunAdmission),
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (admissions == NULL)
    {
        return 0u;
    }
    for (unsigned int at = first; at < count; at += 1u)
    {
        run_channel_admission_read(questions, at, alone, read, size, &admissions[at - first]);
    }
    (void)overseer_conferences_gathered(admissions[0].identity, sizeof(RunAdmission), count - first);
    unsigned int admitted = 0u;
    for (unsigned int at = first; at < count; at += 1u)
    {
        const RunAdmission *const admission = &admissions[at - first];
        if (!admission->gated && !admission->reached)
        {
            continue;
        }
        if (admission->clear == 0u)
        {
            run_channel_check_traced(questions[at],
                                     admission->reached
                                         ? "still blocked: the gate blocks its registers where the part did not "
                                           "answer the reach, and the cross read nothing of it clear"
                                         : "still blocked: the gate blocks its key unknown, and the cross read "
                                           "nothing of it clear");
            continue;
        }
        const char *const verdict = admission->verdict;
        const char *const identity = admission->identity;
        const KqrIdentity numbered = admission->numbered;
        const unsigned int clear = admission->clear;
        // the accounts: the cross's reading, the gate's block, and what the record contains of the identity. The record
        // blocks an answer of the part. It admits a censored query, as the part never saw it, and the cross read it
        // clear now (run_channel_recorded)
        char account[512];
        VerbaLinea account_line = {account, sizeof(account), 0ULL};
        mmgr_line_put(&account_line, "reads ");
        mmgr_line_decimal(&account_line, clear, 0u);
        mmgr_line_put(&account_line, admission->reached
                                         ? " instruction(s) of it clear, each legal, no register past the count it "
                                           "declares; admit"
                                         : " instruction(s) of it clear, each legal, no control transfer, wait, memory "
                                           "access or register past the count; admit");
        mmgr_line_finish(&account_line);
        overseer_account(s_channel.buffer, identity, "cross", account);
        account_line.at = 0ULL;
        mmgr_line_put(&account_line, "contains it,");
        mmgr_line_put(&account_line, verdict);
        mmgr_line_put(&account_line, "; gray");
        mmgr_line_finish(&account_line);
        overseer_account(s_channel.buffer, identity, "gate", account);
        static KqrQuery s_recorded;
        account_line.at = 0ULL;
        if (!s_record.open || !kqr_find(&s_record, &numbered, &s_recorded))
        {
            mmgr_line_put(&account_line, "contains no answer of it; admit");
        }
        else if (s_recorded.answer == KQR_CENSORED)
        {
            // R gives a censored query as open, as run_channel_recorded reads it
            mmgr_line_put(&account_line, "contains it censored, the part never saw it: ");
            mmgr_line_put(&account_line, s_recorded.refusal);
            mmgr_line_put(&account_line, "; admit");
        }
        else if (s_recorded.answer == KQR_ANSWERS)
        {
            mmgr_line_put(&account_line, "contains the part's answer to it; block");
        }
        else
        {
            mmgr_line_put(&account_line, "contains it ");
            mmgr_line_put(&account_line, kqr_answer_name(s_recorded.answer));
            mmgr_line_put(&account_line, ": ");
            mmgr_line_put(&account_line, s_recorded.refusal);
            mmgr_line_put(&account_line, "; block");
        }
        mmgr_line_finish(&account_line);
        overseer_account(s_channel.buffer, identity, "record", account);
        // The conference convened once for a question of the reach. Else it convenes for each encoding read clear. The
        // overseer teaches a lesson for each admission that the run did not block
        unsigned int taught = 0u;
        OverseerRuling ruling;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &ruling, .bytes = sizeof(ruling), .val = 0);
        const unsigned int ruled =
            admission->reached
                ? run_channel_reach_ruled(questions[at], identity, &ruling, &taught)
                : run_channel_encodings_ruled(read, size, at, admission->stem, identity, &ruling, &taught);
        admitted += taught;
        char message[OVERSEER_RULING_MAX_LEN + 128u];
        VerbaLinea message_line = {message, sizeof(message), 0ULL};
        if (ruled != 0u)
        {
            mmgr_line_put(&message_line, "admitted by its conference: ");
            mmgr_line_decimal(&message_line, ruled, 0u);
            mmgr_line_put(&message_line, admission->reached ? " reach, " : " encoding(s), ");
            mmgr_line_decimal(&message_line, taught, 0u);
            mmgr_line_put(&message_line, " lesson(s) new; ");
            mmgr_line_put(&message_line, ruling.text);
        }
        else
        {
            mmgr_line_put(&message_line, "still blocked: ");
            mmgr_line_put(&message_line, (ruling.accounts != 0u) ? ruling.text : "no account of it was received");
        }
        mmgr_line_finish(&message_line);
        run_channel_check_traced(questions[at], message);
    }
    overseer_conferences_dropped();
    platform_cell_released(admissions, platform_place_g_program_owner);
    return admitted;
}

// The round on the list of the channel, the questions of `questions` from `first` to `count`. The call checks it
// before the part, and fixes it where a count of registers fixes it. First it goes through the airlock. Then each
// question that its cross refuses only for registers past the count that its kernel allots gets the count that clears
// it. The call lists the round again and reads it again, until no question gets a count. It traces every refusal and
// every count given (run_channel_raised).
//
// The reads again end, because a count only rises, and at max to what a kernel allots a thread. The return is 1 where
// the round can go to the carrier. It is 0 with the reason in `refused`, which has room for `room`
static int run_channel_checked(RunQuestion *const *questions, unsigned int first, unsigned int count, int alone,
                               char *refused, size_t room)
{
    for (;;)
    {
        if (!run_channel_airlocked(count - first, refused, room))
        {
            return 0;
        }
        // The conferences that the gate calls, before the registers of the round rise. The conference admits each
        // question that the gate blocks for an unknown key or a reach, where the cross read it clear. Else it stays
        // blocked. The call reads a round that taught a lesson again, so that the pop puts what the carrier will
        const unsigned int taught =
            (s_channel.pop_words != 0u) ? run_channel_admitted(questions, first, count, alone) : 0u;
        if ((s_channel.pop_words == 0u) ||
            ((run_channel_raised(questions, first, count, alone) == 0u) && (taught == 0u)))
        {
            return 1;
        }
        if (!run_channel_relisted(questions, first, count, alone))
        {
            VerbaLinea refused_line = {refused, room, 0ULL};
            mmgr_line_put(&refused_line, "the round could not be listed again after the check, and it is not carried");
            mmgr_line_finish(&refused_line);
            return 0;
        }
    }
}

// How the carrier ended and what it wrote, passed as carrier.txt: a line that names its ending, then its output. It is
// a panic where the carrier did not end clean, because the carrier lost its mind. Its ending is the record of it
static void run_channel_output_passed(const InterfaceAnswer *answer)
{
    const int clean = (answer->ending == INTERFACE_ENDING_EXITED) && (answer->code == 0ULL);
    const unsigned long long copied = (answer->output_bytes < (sizeof(s_carrier_output) - 1u))
                                          ? answer->output_bytes
                                          : (sizeof(s_carrier_output) - 1u);
    VerbaLinea ending_line = {s_carrier_text, RUN_CARRIER_ENDING, 0ULL};
    mmgr_line_put(&ending_line, "the carrier ");
    mmgr_line_put(&ending_line, interface_ending_name(answer->ending));
    mmgr_line_put(&ending_line, ", code ");
    mmgr_line_hex(&ending_line, answer->code, 0u);
    mmgr_line_put(&ending_line, ", ");
    mmgr_line_decimal(&ending_line, answer->output_bytes, 0u);
    mmgr_line_put(&ending_line, " bytes of output");
    mmgr_line_put(&ending_line, (copied < answer->output_bytes) ? ", the first of them retained" : "");
    mmgr_line_ch(&ending_line, '\n');
    // the line fits RUN_CARRIER_ENDING, and the output retained fits the rest
    const unsigned long long line = mmgr_line_finish(&ending_line);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_carrier_text + line, .src = s_carrier_output, .bytes = copied);
    qry_member_append("carrier.txt", s_carrier_text, line + copied, clean ? QRY_ORDINARY : QRY_PANIC);
}

// The trace of the teacher, the path `teacher` (qry_member.h): a line for each question of `questions`, `count` of
// them, passed to the trace of the run. Each line has its identity, `how` the program answered it, and what came of it.
// Where the program did not answer it, the line has the reason. Where a panic is on the line, the lines belong to a
// panic, and always reach the run
static void run_channel_traced(RunQuestion *const *questions, unsigned int count, const char *how)
{
    static const char *const s_outcomes[] = {"answered", "nothing", "illegal", "no channel", "gated"};
    const unsigned int priority = (run_channel_on_line() != 0ULL) ? QRY_PANIC : QRY_ORDINARY;
    if ((s_channel.buffer == NULL) || (count == 0u))
    {
        return;
    }
    // a line is at max its identity, `how`, an outcome and a refusal. The call passes the trace when the room that
    // remains could not take one more
    const unsigned long long line_max = 96ULL + 64ULL + sizeof(questions[0]->refused) + 256ULL;
    static char s_trace_bytes[RUN_TRACE_ROOM];
    VerbaLinea text = {s_trace_bytes, sizeof(s_trace_bytes), 0ULL};
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if ((text.capacity - text.at) <= line_max)
        {
            qry_member_append("trace", text.out, text.at, priority);
            text.at = 0ULL;
        }
        KqrIdentity numbered;
        char identity[96];
        run_channel_identity(questions[at], &numbered);
        kqr_identity_text(&numbered, identity, sizeof(identity));
        const unsigned int outcome = questions[at]->outcome;
        mmgr_line_put(&text, "teacher: ");
        mmgr_line_put(&text, identity);
        mmgr_line_ch(&text, ' ');
        mmgr_line_put_max(&text, how, 64ULL);
        mmgr_line_put(&text, ": ");
        mmgr_line_put(&text, (outcome < (sizeof(s_outcomes) / sizeof(s_outcomes[0]))) ? s_outcomes[outcome] : "?");
        if (questions[at]->refused[0] != '\0')
        {
            mmgr_line_put(&text, ", ");
            mmgr_line_put_max(&text, questions[at]->refused, sizeof(questions[at]->refused));
        }
        mmgr_line_ch(&text, '\n');
    }
    qry_member_append("trace", text.out, text.at, priority);
}

int run_channel_put(RunQuestion *question)
{
    question->refused[0] = '\0';
    RunQuestion *const one[1] = {question};
    // a run whose panic a conference decided carries nothing, and answers nothing from R
    if (run_channel_panic_ruled())
    {
        run_channel_halted(one, 0u, 1u);
        return 0;
    }
    if (run_channel_recorded(question))
    {
        run_channel_traced(one, 1u, "from R");
        return question->outcome == RUN_ANSWERED;
    }
    const int answered = run_channel_carried(question);
    if (!s_channel.dry && !s_channel.stopped)
    {
        run_channel_stored(question);
    }
    run_channel_traced(one, 1u, s_channel.dry ? "written dry" : "carried");
    return answered;
}
