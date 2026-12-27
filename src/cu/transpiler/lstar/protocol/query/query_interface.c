// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// query_interface.c: a walk of queries put from inside the interface, every ending recorded as the answer of the
// address that caused it
#include "query_interface.h"
#include "../../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"

#define QUERY_INTERFACE_CHECK(condition_, evacaddr_, error_, type_)                                                    \
    engine_error_check((condition_), (type_), ENGINE_MODULE_INTERFACE, (unsigned int)__LINE__,                         \
                       (const void *)(evacaddr_), (error_))

// one line is an address and two numbers, at max `16 + 1 + 10 + 1 + 10 + 1` characters. This fits every line of the
// max addresses that a probe gets
#define QUERY_INTERFACE_LINE 48ULL
static char s_query_interface_lines[(QUERY_INTERFACE_MAX * QUERY_INTERFACE_LINE) + 1ULL];

// `value` in hex written into `text`, which has room for 24
static void query_interface_hex(char *text, unsigned long long value)
{
    VerbaLinea line = {text, 24ULL, 0ULL};
    mmgr_line_hex(&line, value, 0u);
    mmgr_line_finish(&line);
}

// The lines that the probe of the walk passed to the run (QUERY_WALK_RECORD) after the place `began` of its schedule.
// The call reads them after the writer takes every ring. The call joins them into s_query_interface_lines in the order
// that the writer took them, and ends them with a zero byte
static void query_interface_lines_gathered(unsigned long long began)
{
    qry_member_rings_settled();
    VerbaLinea lines = {s_query_interface_lines, EMBED_SIZEOF(s_query_interface_lines), 0ULL};
    unsigned long long at = began;
    const QryRecord *record = EMBED_NULL;
    while (qry_member_read(&at, &record))
    {
        if ((record->name_length == (EMBED_SIZEOF(QUERY_WALK_RECORD) - 1u)) &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = QRY_RECORD_NAME(record), .other = QUERY_WALK_RECORD,
                        .bytes = EMBED_SIZEOF(QUERY_WALK_RECORD) - 1u) == 0))
        {
            mmgr_line_put_n(&lines, (const char *)QRY_RECORD_BLOB(record), record->blob_length);
        }
    }
    mmgr_line_finish(&lines);
}

int query_interface_run(const QueryWalk *walk, const QueryInterfaceDriver *driver, unsigned long long *probes,
                        EngineError *error)
{
    *probes = 0ULL;
    unsigned long long next = 0ULL;
    while (next < walk->count)
    {
        const unsigned long long left = walk->count - next;
        const unsigned long long given = (left < QUERY_INTERFACE_MAX) ? left : QUERY_INTERFACE_MAX;
        char qualifier[24];
        char from[24];
        char count[24];
        char stride[24];
        char turns[24];
        char word[24];
        query_interface_hex(qualifier, walk->qualifier);
        query_interface_hex(from, walk->from + (next * walk->stride));
        query_interface_hex(count, given);
        query_interface_hex(stride, walk->stride);
        query_interface_hex(turns, walk->turns);
        query_interface_hex(word, walk->word);
        // the interface's command is a list of words it does not write to; the cast only meets its declared type
        const char *const qualified[] = {walk->program, qualifier, from, count, stride, turns, word, EMBED_NULL};
        const char *const spanned[] = {walk->program, from, count, stride, EMBED_NULL};
        const InterfaceProbe probe = {(driver->takes_qualifier != 0) ? qualified : spanned, EMBED_NULL,
                                      walk->limit_microseconds};
        InterfaceAnswer answer = {0};
        // the place the run's schedule records before the probe starts: every line it passes is past it
        const unsigned long long began = qry_member_settled();
        if (interface_probe_run(&probe, &answer, error) != 0L)
        {
            return 0;
        }
        query_interface_lines_gathered(began);
        *probes += 1ULL;
        if (!QUERY_INTERFACE_CHECK(answer.ending != INTERFACE_ENDING_NOT_STARTED, walk, error, ENGINE_ERROR_RESOURCE))
        {
            return 0;
        }
        const unsigned long long read = driver->read(walk, s_query_interface_lines, next, given, driver->answers);
        next += read;
        if ((answer.ending == INTERFACE_ENDING_EXITED) && (answer.code == 0ULL))
        {
            // a probe that exited clean answered every address that it got, or it wrote something else
            if (!QUERY_INTERFACE_CHECK(read == given, walk, error, ENGINE_ERROR_LOGIC))
            {
                return 0;
            }
            continue;
        }
        // a probe that wrote a line for every address that it got, and then ended, answered them all. Its ending is
        // the answer of no address
        if (read == given)
        {
            continue;
        }
        // the probe ended at the address after its last line, and the ending is the answer of that address
        driver->ended(walk, next, answer.fault, driver->answers);
        next += 1ULL;
    }
    return 1;
}

// The lines that query_walk wrote, read into the queries that `answers` holds from `next` on. The return is how many
// it answered in order. A line out of order, past the addresses that it got, or not three numbers ends the read where
// it is
static unsigned long long query_interface_read(const QueryWalk *walk, const char *lines, unsigned long long next,
                                               unsigned long long given, void *answers)
{
    Query *const queries = (Query *)answers;
    unsigned long long read = 0ULL;
    const char *at = lines;
    // The loop ends on its condition, and each early end clears its flag.
    int going = 1;
    while (going && (read < given))
    {
        const char *end = EMBED_NULL;
        const unsigned long long address =
            EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = at, .end = &end, .base = 16);
        if (end == at)
        {
            going = 0;
            continue;
        }
        at = end;
        // a bit and a type are each one small number, stored at the width of the fields that contain them
        const unsigned int bit =
            (unsigned int)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = at, .end = &end, .base = 10);
        if (end == at)
        {
            going = 0;
            continue;
        }
        at = end;
        // as above
        const unsigned int type =
            (unsigned int)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = at, .end = &end, .base = 10);
        if ((end == at) || (address != (walk->from + ((next + read) * walk->stride))))
        {
            going = 0;
            continue;
        }
        at = end;
        Query *const answer = &queries[next + read];
        answer->address = address;
        answer->qualifier = walk->qualifier;
        answer->word = walk->word;
        answer->bit = bit;
        answer->type = type;
        answer->fault = 0u;
        read += 1ULL;
    }
    return read;
}

// the address `next` answered QUERY_ENDED, with the fault the interface named
static void query_interface_ended(const QueryWalk *walk, unsigned long long next, InterfaceFault fault, void *answers)
{
    Query *const ended = &((Query *)answers)[next];
    ended->address = walk->from + (next * walk->stride);
    ended->qualifier = walk->qualifier;
    ended->word = walk->word;
    ended->bit = 0u;
    ended->type = QUERY_ENDED;
    // an InterfaceFault is a small count, which the field represents
    ended->fault = (unsigned int)fault;
}

unsigned long long query_interface_walk(const QueryWalk *walk, Query *answers, EngineError *error)
{
    const QueryInterfaceDriver driver = {1, query_interface_read, query_interface_ended, answers};
    unsigned long long probes = 0ULL;
    return (query_interface_run(walk, &driver, &probes, error) != 0) ? probes : 0ULL;
}
