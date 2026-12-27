// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// qry_settled_check.c: the time that a member waits for the writer of the run, checked against qry_member.h
// (qry_member_settled)
//
// A member appends a record, then waits until the writer takes its ring. The writer pauses for 1 ms when it finds no
// record. The mean wait over many appends is at max QRY_SETTLED_CHECK_MEAN_NANOSECONDS (pause).
//
// Each record that the member waited for is in the run after the wait (taken).
//
//     qry_settled_check
//
// It runs in a query run (qry_run.sh).
#include "../../../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../../../../../includes/platform/platform.h"

#include "memoria_operor/memoria_operor.h"

// the appends that the check times, and the bound of the mean wait for the writer. The writer's pause is 1 ms, and the
// bound gives the system 3 ms more to wake it
#define QRY_SETTLED_CHECK_APPENDS 64u
#define QRY_SETTLED_CHECK_MEAN_NANOSECONDS 4000000ULL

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

int program_main(int count, char **words)
{
    (void)count;
    (void)words;
    if (qry_member_run() == EMBED_NULL)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "qry_settled_check: no run's writer runs\n");
        platform_line_out_ended();
        return 2;
    }
    // the first append and wait start the ring of this process, and the check does not time them
    (void)qry_member_append("settled_first", "first", 5ULL, QRY_ORDINARY);
    (void)qry_member_settled();
    unsigned long long waited = 0ULL;
    unsigned long long slowest = 0ULL;
    unsigned int taken = 0u;
    for (unsigned int at = 0u; at < QRY_SETTLED_CHECK_APPENDS; at += 1u)
    {
        const unsigned long long scheduled = qry_member_settled();
        const unsigned long long appended = qry_member_append("settled_record", &at, EMBED_SIZEOF(at), QRY_ORDINARY);
        const unsigned long long began = qry_member_clock();
        const unsigned long long after = qry_member_settled();
        const unsigned long long wait = qry_member_clock() - began;
        waited += wait;
        slowest = (wait > slowest) ? wait : slowest;
        const QryRecord *record = EMBED_NULL;
        taken +=
            ((appended != 0ULL) && (after > scheduled) && qry_member_latest("settled_record", &record, EMBED_NULL) &&
             (record->blob_length == EMBED_SIZEOF(at)) &&
             (EMBED_CALL(memor.cmp, MemoriaCfg, .src = QRY_RECORD_BLOB(record), .other = &at,
                         .bytes = EMBED_SIZEOF(at)) == 0))
                ? 1u
                : 0u;
    }
    const unsigned long long mean = waited / QRY_SETTLED_CHECK_APPENDS;
    check_that(taken == QRY_SETTLED_CHECK_APPENDS, "taken: each record that the member waited for is in the run");
    check_that(mean <= QRY_SETTLED_CHECK_MEAN_NANOSECONDS, "pause: the mean wait for the writer is at max 4 ms");
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "qry_settled_check: ");
        mmgr_line_decimal(output_line, QRY_SETTLED_CHECK_APPENDS, 1u);
        mmgr_line_put(output_line, " waits for the writer, mean ");
        mmgr_line_fixed(output_line, (double)mean / 1e6, 3u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " ms, slowest ");
        mmgr_line_fixed(output_line, (double)slowest / 1e6, 3u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " ms; ");
        mmgr_line_decimal(output_line, s_checks, 1u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, s_failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (s_failed == 0u) ? 0 : 1;
}
