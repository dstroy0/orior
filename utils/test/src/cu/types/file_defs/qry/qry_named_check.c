// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// qry_named_check.c: the latest record of each of many names, read in one walk of the run, checked against
// qry_member.h (qry_member_latest_named)
//
// Each name gets the latest record of the name and its place, as qry_member_latest gives them (latest).
//
// A name that the run does not hold gets no record. The count of names found leaves it out (absent).
//
// Two entries of one name each get the same record (repeated).
//
// The call finds no record before the place `from`, though the run holds it (from).
//
// A name past QRY_NAMED_MAX_LEN gets no record (long).
//
//     qry_named_check
//
// It runs in a query run (qry_run.sh).
#include "../../../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../../../../../includes/platform/platform.h"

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

// the names of a read and the room that their sort takes, at the bound of the check
#define NAMED_CHECK_MAX 8u

static QryNamed s_named[NAMED_CHECK_MAX];
static QryNamed s_scratch[NAMED_CHECK_MAX];
static const QryRecord *s_records[NAMED_CHECK_MAX];
static unsigned long long s_places[NAMED_CHECK_MAX];

// `name` put as the entry `at` of the read, for the record place `at`
static void named_put(unsigned int at, const char *name)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_named[at], .bytes = EMBED_SIZEOF(s_named[at]), .val = 0);
    VerbaLinea line = mmgr_line_over(s_named[at].name, EMBED_SIZEOF(s_named[at].name));
    mmgr_line_put(&line, name);
    (void)mmgr_line_finish(&line);
    s_named[at].at = at;
}

// `text` appended as the record `name`
static void appended(const char *name, const char *text)
{
    qry_member_append(name, text,
                      EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR),
                      QRY_ORDINARY);
}

// 1 where `record` holds the blob `text`
static int holds(const QryRecord *record, const char *text)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    return (record != EMBED_NULL) && (record->blob_length == length) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = QRY_RECORD_BLOB(record), .other = text, .bytes = length) == 0);
}

int program_main(int count, char **words)
{
    (void)count;
    (void)words;
    if (qry_member_run() == EMBED_NULL)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "qry_named_check: no run's writer runs\n");
        platform_line_out_ended();
        return 2;
    }
    appended("named_a0", "old");
    appended("named_b1", "one");
    appended("named_a0", "new");
    appended("named_c2", "two");
    const unsigned long long from = qry_member_settled();
    appended("named_c2", "later");
    appended("named_d3", "three");
    // latest, absent and repeated, read from the start of the run
    named_put(0u, "named_c2");
    named_put(1u, "named_a0");
    named_put(2u, "named_zz");
    named_put(3u, "named_b1");
    named_put(4u, "named_a0");
    const unsigned int found = qry_member_latest_named(s_named, s_scratch, 5u, 0ULL, s_records, s_places);
    check_that(found == 4u, "latest: four of the five names are found");
    check_that(holds(s_records[0], "later"), "latest: a name written twice gets its later record");
    check_that(holds(s_records[1], "new") && holds(s_records[4], "new"),
               "repeated: two entries of one name each get its latest record");
    check_that(s_records[2] == EMBED_NULL, "absent: a name that the run does not hold gets no record");
    check_that(holds(s_records[3], "one"), "latest: a name written once gets its record");
    const QryRecord *latest = EMBED_NULL;
    unsigned long long place = 0ULL;
    check_that(qry_member_latest("named_b1", &latest, &place) && (latest == s_records[3]) && (place == s_places[3]),
               "latest: the record and its place are those that qry_member_latest gives");
    // from: the call finds no record before the place
    named_put(0u, "named_b1");
    named_put(1u, "named_c2");
    named_put(2u, "named_d3");
    const unsigned int after = qry_member_latest_named(s_named, s_scratch, 3u, from, s_records, s_places);
    check_that(after == 2u, "from: two of the three names have a record at the place or past it");
    check_that(s_records[0] == EMBED_NULL, "from: a record before the place is not found");
    check_that(holds(s_records[1], "later") && (s_places[1] >= from), "from: a record past the place is found");
    check_that(holds(s_records[2], "three"), "from: the latest record of the run is found");
    // long: a name past the bound
    char long_name[QRY_NAMED_MAX_LEN + 8u];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = long_name, .bytes = EMBED_SIZEOF(long_name) - 1u, .val = 'n');
    long_name[EMBED_SIZEOF(long_name) - 1u] = '\0';
    appended(long_name, "long");
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_named[0], .bytes = EMBED_SIZEOF(s_named[0]), .val = 0);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_named[0].name, .src = long_name,
               .bytes = EMBED_SIZEOF(s_named[0].name) - 1u);
    s_named[0].at = 0u;
    check_that((qry_member_latest_named(s_named, s_scratch, 1u, 0ULL, s_records, s_places) == 0u) &&
                   (s_records[0] == EMBED_NULL),
               "long: a record whose name is past the bound is not found by the bound's first part");
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "qry_named_check: ");
        mmgr_line_decimal(output_line, s_checks, 1u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, s_failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (s_failed == 0u) ? 0 : 1;
}
