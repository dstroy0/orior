// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// airlock.c: the airlock. It holds the cross run over the list and passed or gated, and the questions named and
// relisted. Also the check traced, and a register refusal put again with the count raised.
#include "../../../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "run_channel_internal.h"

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
int run_channel_airlocked(unsigned int questions, char *refused, size_t room)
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
void run_channel_named(unsigned int at, int alone, char *code_name, char *cases_name, char *answers_name)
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
int run_channel_relisted(RunQuestion *const *questions, unsigned int first, unsigned int count, int alone)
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
void run_channel_check_traced(const RunQuestion *question, const char *message)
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

// The span of the lines of each question of a list of the airlock, from its first line to the end of its last line
unsigned long long s_spans_from[RUN_QUESTIONS_MAX];
unsigned long long s_spans_to[RUN_QUESTIONS_MAX];

void run_channel_spans(const unsigned char *list, unsigned long long size, unsigned int first, unsigned int count,
                       int alone)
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
unsigned int run_channel_raised(RunQuestion *const *questions, unsigned int first, unsigned int count, int alone)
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
