// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// carrier.c: the carrier. It holds the channel opened with the carrier's words, a line added to the list, and the list
// written. Also an answer read back, and a dry run's answer written.
#include "../../../../../../../includes/parsers/line_read.h"
#include "../../../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "run_channel_internal.h"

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
int run_channel_listed(const char *line, size_t length)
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
int run_channel_write(const RunQuestion *question, const char *code_name, const char *cases_name)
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
const QryRecord *s_round_records[RUN_QUESTIONS_MAX];

void run_channel_round_read(unsigned int first, unsigned int count, int alone, const char *prefix,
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
void run_channel_read(RunQuestion *question, const QryRecord *answer)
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
void run_channel_dry_written(RunQuestion *question)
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
