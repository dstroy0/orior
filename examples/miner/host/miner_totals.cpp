// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// miner_totals.cpp: the counters that outlive one run, and the report of the run
#include "miner_internal.h"

/** @brief Where the lifetime counters live between runs. */
#define MINER_TOTALS_PATH "miner_totals.txt"

/** @brief The nanoseconds of a second, and the seconds between two reports. */
#define MINER_SECOND_NS 1.0e9
#define MINER_REPORT_SECONDS 2.0

/** @brief The hashes of one anchor survivor at the mean: 2^32. */
#define MINER_ANCHOR_HASHES 4294967296.0

/**
 * @brief Reads the lifetime counters. An absent file is a first run, and not an error.
 *
 * @return What previous runs accumulated, or zeros.
 * @note One line of numbers, and no other content. Thus a person can read and check the file by eye. A miner that
 *       reports totals that nobody can verify reports nothing.
 */
static LifetimeTotals totals_read(void)
{
    LifetimeTotals held = {};
    PlatformFile *const handle = platform_file_open(MINER_TOTALS_PATH, "r");
    if (handle == EMBED_NULL)
    {
        return held;
    }
    PlatformFields scanned;
    if (!(platform_fields_file(&scanned, handle) && platform_field_u64(&scanned, (unsigned long long *)&held.hashes) &&
          platform_field_u64(&scanned, (unsigned long long *)&held.anchors) &&
          platform_field_u64(&scanned, (unsigned long long *)&held.submitted) &&
          platform_field_u64(&scanned, (unsigned long long *)&held.accepted) &&
          platform_field_u64(&scanned, (unsigned long long *)&held.rejected) &&
          platform_field_double(&scanned, &held.seconds) &&
          platform_field_u64(&scanned, (unsigned long long *)&held.runs)))
    {
        // A truncated file, or a file with a bad form, starts over. It does not carry half a total forward
        held = {};
    }
    platform_file_close(handle);
    return held;
}

/** @brief Writes the lifetime counters. */
static void totals_written(const LifetimeTotals &held)
{
    PlatformFile *const handle = platform_file_open(MINER_TOTALS_PATH, "w");
    if (handle == EMBED_NULL)
    {
        return;
    }
    VerbaLinea *const line = platform_file_line(handle);
    // Explicit casts give each count its type of the line
    mmgr_line_decimal(line, (unsigned long long)held.hashes, 1u);
    mmgr_line_put(line, " ");
    mmgr_line_decimal(line, (unsigned long long)held.anchors, 1u);
    mmgr_line_put(line, " ");
    mmgr_line_decimal(line, (unsigned long long)held.submitted, 1u);
    mmgr_line_put(line, " ");
    mmgr_line_decimal(line, (unsigned long long)held.accepted, 1u);
    mmgr_line_put(line, " ");
    mmgr_line_decimal(line, (unsigned long long)held.rejected, 1u);
    mmgr_line_put(line, " ");
    mmgr_line_fixed(line, held.seconds, 3u, 0u, EMBED_FALSE);
    mmgr_line_put(line, " ");
    mmgr_line_decimal(line, (unsigned long long)held.runs, 1u);
    mmgr_line_put(line, "\n");
    platform_file_close(handle);
}

/** @brief The totals of the earlier runs, shown. */
static void totals_shown(const LifetimeTotals &held)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "lifetime: ");
    mmgr_line_fixed(output_line, held.seconds / 3600.0, 1u, 0u, EMBED_FALSE);
    mmgr_line_put(output_line, " hours, ");
    // Explicit casts carry the counts to the numbers and the types of the line
    mmgr_line_fixed(output_line, (double)held.hashes / 1.0e12, 2u, 0u, EMBED_FALSE);
    mmgr_line_put(output_line, " TH, ");
    mmgr_line_decimal(output_line, (unsigned long long)held.anchors, 1u);
    mmgr_line_put(output_line, " anchors, ");
    mmgr_line_decimal(output_line, (unsigned long long)held.accepted, 1u);
    mmgr_line_put(output_line, "/");
    mmgr_line_decimal(output_line, (unsigned long long)held.submitted, 1u);
    mmgr_line_put(output_line, " shares over ");
    mmgr_line_decimal(output_line, (unsigned long long)held.runs, 1u);
    mmgr_line_put(output_line, " runs\n");
    platform_line_out_ended();
}

void miner_run_begun(MinerRun *run)
{
    *run = {};
    run->next_submit_id = 100u;
    run->started = platform_clock_ns();
    run->last_report = run->started;
    run->lifetime = totals_read();
    if (run->lifetime.runs > 0u)
    {
        totals_shown(run->lifetime);
    }
    // The count rises here, and every periodic save carries it forward. An increment of a copy would let the next
    // report write back the old value, and the run count would never rise
    run->lifetime.runs += 1u;
    totals_written(run->lifetime);
}

/**
 * @brief The line of the report. The next report overwrites it.
 *
 * @param[in] run     The run [BORROWS].
 * @param[in] total   The lifetime counters with this run added [BORROWS].
 * @param[in] elapsed The seconds since the start of the run.
 * @param[in] window  The seconds since the last report, above 0.
 * @note The window rate says whether the device is healthy now. A lifetime average takes many minutes to recover after
 *       another program shares the device for a few minutes. Thus it hides a fault that just began.
 * @note The anchor count is a live correctness check. A survivor is a one in 2^32 event. Thus the ratio of seen to
 *       expected stays near one while the digests are right, and it walks off where a kernel change breaks one.
 */
static void report_shown(const MinerRun *run, const LifetimeTotals &total, double elapsed, double window)
{
    // Explicit casts carry the counts to the numbers and the types of the line
    const embed_u64 hashes = total.hashes - run->lifetime.hashes;
    const double window_rate = (double)(hashes - run->last_hashes) / window;
    const double rate = (elapsed > 0.0) ? ((double)hashes / elapsed) : 0.0;
    const double anchors_due = (double)total.hashes / MINER_ANCHOR_HASHES;
    const double anchor_ratio = (anchors_due > 0.0) ? ((double)total.anchors / anchors_due) : 0.0;

    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "\r[");
    mmgr_line_fixed(output_line, elapsed, 0u, 0u, EMBED_FALSE);
    mmgr_line_put(output_line, "s] now ");
    mmgr_line_fixed(output_line, window_rate / 1.0e6, 0u, 0u, EMBED_FALSE);
    mmgr_line_put(output_line, "  run ");
    mmgr_line_fixed(output_line, rate / 1.0e6, 0u, 0u, EMBED_FALSE);
    mmgr_line_put(output_line, " MH/s  h ");
    mmgr_line_decimal(output_line, (unsigned long long)hashes, 1u);
    mmgr_line_put(output_line, "  anc ");
    mmgr_line_decimal(output_line, (unsigned long long)(total.anchors - run->lifetime.anchors), 1u);
    mmgr_line_put(output_line, " (");
    mmgr_line_fixed(output_line, anchor_ratio, 2u, 0u, EMBED_FALSE);
    mmgr_line_put(output_line, "x due)  sh ");
    mmgr_line_decimal(output_line, (unsigned long long)run->accepted, 1u);
    mmgr_line_put(output_line, "/");
    mmgr_line_decimal(output_line, (unsigned long long)run->submitted, 1u);
    mmgr_line_put(output_line, "  | life ");
    mmgr_line_fixed(output_line, total.seconds / 3600.0, 1u, 0u, EMBED_FALSE);
    mmgr_line_put(output_line, "h  ");
    mmgr_line_fixed(output_line, (double)total.hashes / 1.0e12, 2u, 0u, EMBED_FALSE);
    mmgr_line_put(output_line, " TH  anc ");
    mmgr_line_decimal(output_line, (unsigned long long)total.anchors, 1u);
    mmgr_line_put(output_line, "  sh ");
    mmgr_line_decimal(output_line, (unsigned long long)total.accepted, 1u);
    mmgr_line_put(output_line, "/");
    mmgr_line_decimal(output_line, (unsigned long long)total.submitted, 1u);
    mmgr_line_put(output_line, " -");
    mmgr_line_decimal(output_line, (unsigned long long)total.rejected, 1u);
    mmgr_line_put(output_line, "   ");
    platform_line_out_ended();
    platform_line_flushed();
}

void miner_run_reported(MinerRun *run)
{
    const unsigned long long now = platform_clock_ns();
    // Explicit casts carry the nanoseconds to seconds
    const double window = (double)(now - run->last_report) / MINER_SECOND_NS;
    if (window < MINER_REPORT_SECONDS)
    {
        return;
    }
    const double elapsed = (double)(now - run->started) / MINER_SECOND_NS;
    const embed_u64 hashes = miner_counter_read(&g_miner.counters.hashes_done);

    LifetimeTotals total = run->lifetime;
    total.hashes += hashes;
    total.anchors += miner_counter_read(&g_miner.counters.anchor_survivors);
    total.submitted += run->submitted;
    total.accepted += run->accepted;
    total.rejected += run->rejected;
    total.seconds += elapsed;
    report_shown(run, total, elapsed, window);

    // Each report saves the totals. A kill ends a miner far more often than a request to stop, and totals that survive
    // only a clean shutdown do not survive
    totals_written(total);
    run->last_hashes = hashes;
    run->last_report = now;
}
