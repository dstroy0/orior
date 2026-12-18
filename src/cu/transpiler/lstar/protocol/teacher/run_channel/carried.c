// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// carried.c: the round carried: one question or many passed critical, carried by the carrier and answered
#include "../../../../../../../includes/parsers/line_read.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "run_channel_internal.h"

// the longest wait for the output or the end of the carrier that follows, before the call reads the run again
#define RUN_FOLLOW_POLL_MICROSECONDS 1000ULL

unsigned long long run_channel_now(void)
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

void run_channel_standbys_ended(void)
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

void run_channel_follower_ended(void)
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
int run_channel_carried(RunQuestion *question)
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
unsigned int run_channel_carried_many(RunQuestion *const *questions, unsigned int count)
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
