// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// input.c: the input. It holds a blob or a file read, the query key, and the verdict and launch rows put to the run.
// Also the input's lines and the cases of a launch. Last, what the carrier reports of an answer, a dry run or a call.
#include "../../../../../../includes/parsers/line_read.h"
#include "../../../../../../includes/parsers/who.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../lstar/protocol/table_text.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "cubin_run_internal.h"
#include "memoria_operor/memoria_operor.h"

SassMachine s_machine;
unsigned char s_pattern[CUBIN_RUN_BYTES];
unsigned char s_code[CUBIN_RUN_BYTES];
unsigned char s_container[CUBIN_RUN_BYTES];
unsigned int s_exits[CUBIN_RUN_EXITS];
unsigned int s_cases[CUBIN_RUN_THREADS_MAX][CUBIN_RUN_IN_WORDS];
unsigned int s_case_count;
unsigned int s_answers[CUBIN_RUN_THREADS_MAX][CUBIN_RUN_OUT_WORDS];

// The buffer of the run (qry_member.h). Every channel input that the carrier gets by name is a blob of it, the latest
// of that name. The carrier passes every answer, dry line and container that it gives to it. Only the writer of the
// run writes a file of the channel. The carrier carries nothing where it is NULL (main)
QryShared *s_run = NULL;

// the channel input `name` read whole into `bytes`, which has room for `room`: the latest blob of it in the run. The
// return is the bytes read, or 0 where the read failed or it does not fit
unsigned long long cubin_run_input(const char *name, unsigned char *bytes, unsigned long long room)
{
    const unsigned char *blob = NULL;
    unsigned long long size = 0ULL;
    if (!qry_member_blob(name, &blob, &size, NULL) || (size >= room))
    {
        return 0ULL;
    }
    // the blob fits `bytes`, whose count a size_t represents
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = bytes, .src = blob, .bytes = (size_t)size);
    return size;
}

// the code of a question, the blob of the record `code`, copied into s_code. The return is its bytes, or 0 where there
// is no record or the blob does not fit
unsigned long long cubin_run_code_read(const QryRecord *code)
{
    if ((code == NULL) || (code->blob_length >= sizeof(s_code)))
    {
        return 0ULL;
    }
    // the blob fits s_code, whose count a size_t represents
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_code, .src = QRY_RECORD_BLOB(code), .bytes = (size_t)code->blob_length);
    return code->blob_length;
}

// The latest record of `name` in the run, the code or the cases of a question carried alone. Its place goes into
// `place`. The place of a code is the key of its query. The return is NULL where the run holds none
const QryRecord *cubin_run_latest(const char *name, unsigned long long *place)
{
    const QryRecord *record = NULL;
    *place = 0ULL;
    return qry_member_latest(name, &record, place) ? record : NULL;
}

// The names of the code and the cases of each line of the list, at max CUBIN_RUN_LIST_MAX lines. Then the room of
// their sort, and the record and the place that each gets. The code of line n is at 2n, and its cases at 2n + 1
static QryNamed s_list_named[2u * CUBIN_RUN_LIST_MAX];
static QryNamed s_list_scratch[2u * CUBIN_RUN_LIST_MAX];
static const QryRecord *s_list_records[2u * CUBIN_RUN_LIST_MAX];
static unsigned long long s_list_places[2u * CUBIN_RUN_LIST_MAX];
static unsigned int s_list_lines = 0u;

// `name` put as the entry `at` of the names of the list: 1, or 0 where it is longer than a name that the run finds
static int cubin_run_list_named(unsigned int at, const char *name)
{
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    if (length > QRY_NAMED_MAX_LEN)
    {
        return 0;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_list_named[at], .bytes = sizeof(s_list_named[at]), .val = 0);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_list_named[at].name, .src = name, .bytes = length);
    s_list_named[at].at = at;
    return 1;
}

int cubin_run_list_read(const char *name)
{
    CubinRunLines list;
    s_list_lines = 0u;
    if (!cubin_run_lines_open(&list, name))
    {
        return 0;
    }
    char line[4u * CUBIN_RUN_LINE];
    int read = 1;
    while (read && cubin_run_line(&list, line, sizeof(line)))
    {
        CubinRunListLine parsed;
        if (!cubin_run_list_line(line, &parsed))
        {
            continue;
        }
        read = (s_list_lines < CUBIN_RUN_LIST_MAX) && cubin_run_list_named(2u * s_list_lines, parsed.code_path) &&
               cubin_run_list_named((2u * s_list_lines) + 1u, parsed.cases_path);
        s_list_lines += read ? 1u : 0u;
    }
    cubin_run_lines_close(&list);
    if (read)
    {
        (void)qry_member_latest_named(s_list_named, s_list_scratch, 2u * s_list_lines, 0ULL, s_list_records,
                                      s_list_places);
    }
    return read;
}

void cubin_run_list_inputs(unsigned int line, const QryRecord **code, unsigned long long *query_key,
                           const QryRecord **cases)
{
    const int listed = (line < s_list_lines);
    *code = listed ? s_list_records[2u * line] : NULL;
    *query_key = listed ? s_list_places[2u * line] : 0ULL;
    *cases = listed ? s_list_records[(2u * line) + 1u] : NULL;
}

int cubin_run_list_line(const char *line, CubinRunListLine *parsed)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = parsed, .bytes = sizeof(*parsed), .val = 0);
    const char *at = line;
    if (!line_word(&at, parsed->code_path, sizeof(parsed->code_path)) || !line_unsigned(&at, &parsed->registers) ||
        !line_word(&at, parsed->cases_path, sizeof(parsed->cases_path)) ||
        !line_word(&at, parsed->answers_path, sizeof(parsed->answers_path)) || !line_unsigned(&at, &parsed->place))
    {
        return 0;
    }
    // the launches follow where the list names them
    line_unsigned(&at, &parsed->launches);
    return 1;
}

// the verdict of the gate on the query `query_key`, `verdict`, and the byte `at` that it blocked at. It is a row of the
// table of verdicts of the run: put or blocked, and carried where the part is there to carry it
void cubin_run_verdict_row(unsigned long long query_key, unsigned int verdict, unsigned long long at, int dry)
{
    const char *const reason = cubin_safe_name(verdict);
    const int gated = (verdict != CUBIN_SAFE);
    unsigned long long row[2u + 6] = {
        0ULL,
        0ULL,
        query_key,
        verdict,
        gated ? 1ULL : 0ULL,
        gated ? at : 0ULL,
        table_text(reason, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = reason, .cap = PLATFORM_TEXT_TO_TERMINATOR)),
        dry ? 0ULL : 1ULL};
    who_words(WHO_HERE, row);
    qry_member_append(CUBIN_RUN_VERDICTS, row, sizeof(row), QRY_ORDINARY);
}

// a launch of the query `query_key`, its outcome `outcome`, and what the carrier reported of it, `message`, empty where
// it answered. It is a row of the table of launches of the run, with the count and times of its timed launches
void cubin_run_launch_row(unsigned long long query_key, unsigned int outcome, unsigned int launches,
                          unsigned long long nanoseconds, unsigned long long least, unsigned long long max,
                          const char *message)
{
    unsigned long long row[2u + 7] = {0ULL,
                                      0ULL,
                                      query_key,
                                      outcome,
                                      launches,
                                      nanoseconds,
                                      least,
                                      max,
                                      table_text(message, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = message,
                                                                     .cap = PLATFORM_TEXT_TO_TERMINATOR))};
    who_words(WHO_HERE, row);
    qry_member_append(CUBIN_RUN_LAUNCHES, row, sizeof(row), QRY_ORDINARY);
}

// the lines of the input `name` opened: 1, or 0 where it is not there
int cubin_run_lines_open(CubinRunLines *lines, const char *name)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = lines, .bytes = sizeof(*lines), .val = 0);
    return qry_member_blob(name, &lines->bytes, &lines->size, NULL);
}

// the next line into `line`, which has room for `room`, as much of it as fits and its end retained: 1, or 0 past the
// last
int cubin_run_line(CubinRunLines *lines, char *line, size_t room)
{
    if (lines->at >= lines->size)
    {
        return 0;
    }
    const unsigned char *const start = lines->bytes + lines->at;
    const unsigned char *const end = (const unsigned char *)EMBED_CALL(
        memor.chr, MemoriaCfg, .src = start, .bytes = (size_t)(lines->size - lines->at), .val = '\n');
    const size_t length = (end != NULL) ? ((size_t)(end - start) + 1u) : (size_t)(lines->size - lines->at);
    const size_t copied = (length < (room - 1u)) ? length : (room - 1u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = line, .src = start, .bytes = copied);
    line[copied] = '\0';
    lines->at += length;
    return 1;
}

void cubin_run_lines_close(CubinRunLines *lines)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = lines, .bytes = sizeof(*lines), .val = 0);
}

// the cases of a question, the blob of the record `cases`, read into s_cases. The return is 1, or 0 where there is no
// record, or it contains no case or more than a launch's threads
int cubin_run_cases_read(const QryRecord *cases)
{
    if (cases == NULL)
    {
        return 0;
    }
    CubinRunLines lines = {QRY_RECORD_BLOB(cases), cases->blob_length, 0ULL};
    char line[CUBIN_RUN_LINE];
    unsigned int count = 0u;
    int fits = 1;
    while (fits && cubin_run_line(&lines, line, sizeof(line)))
    {
        unsigned int words[CUBIN_RUN_IN_WORDS] = {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u};
        const char *at = line;
        unsigned int read = 0u;
        unsigned long long word = 0ULL;
        while ((read < CUBIN_RUN_IN_WORDS) && line_number(&at, 1, &word) && (word <= 0xffffffffULL))
        {
            // the test above bounds the word inside 32 bits
            words[read] = (unsigned int)word;
            read += 1u;
        }
        if (read == 0u)
        {
            continue;
        }
        fits = (count < CUBIN_RUN_THREADS_MAX);
        if (fits)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_cases[count], .src = words, .bytes = sizeof(words));
            count += 1u;
        }
    }
    cubin_run_lines_close(&lines);
    s_case_count = count;
    return fits && (count != 0u);
}

// the rooms that the answer of the carrier, its dry record and its call gather in, each at max what a record holds
static char s_answer_bytes[QRY_WRITER_RING_BYTES / 2ULL];
static char s_dry_bytes[QRY_WRITER_RING_BYTES / 2ULL];
static char s_call_bytes[QRY_WRITER_RING_BYTES / 2ULL];
VerbaLinea s_answers_line = {.out = s_answer_bytes, .capacity = sizeof(s_answer_bytes)};
VerbaLinea s_dry_line = {.out = s_dry_bytes, .capacity = sizeof(s_dry_bytes)};
VerbaLinea s_call_line = {.out = s_call_bytes, .capacity = sizeof(s_call_bytes)};

// What `line` holds, given whole as `name`: passed to the run at `priority`, a blob of its own after any of the name
// before it. The return is `carried` where the call gave it, and 2 where it did not. Either way, the call lets go what
// it wrote
int cubin_run_member_written(VerbaLinea *line, const char *name, unsigned int priority, int carried)
{
    const int given = mmgr_line_ok(line) && (qry_member_append(name, line->out, line->at, priority) != 0);
    line->at = 0ULL;
    return given ? carried : 2;
}
