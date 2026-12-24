// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// casmi_driver: the CASMI library and its ranking on the engine, each part one job on the device's tessera daemon.
// --ingest seals every member of a parquet file as a crystal of a set through the engine's ingest (src/ingest);
// --rank reads the parquet files and ranks each query molecule's structures (src/rank)
#include "../../../../../includes/platform/platform.h"
#include "../ingest/ingest.h"
#include "../rank/rank.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "sim.h"
#include "verba_scribo/verba_linea.h"

// The pool of the host, over the banks of MMgr. The ranker keeps the whole set in it, and the m/z and the intensities
// of the full train file take 6.4 GB of it
extern "C" unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 34u;
}

// The pool of the device. The sweeps, the match chunks and their sorts take their cells from it. The stack of each
// device thread takes 4.4 GB of an 8 GB device first, and the pool fits in what stays
extern "C" unsigned long long device_pool_bytes(void)
{
    return 1536ULL << 20u;
}

int program_main(int count, char **arguments)
{
    char capacity[SIM_LINE_CAPACITY];
    SimResults results;
    sim_open(&results, capacity);
    const int ingest =
        (count == 4) && (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = arguments[1], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                    .other = "--ingest", .ci = EMBED_FALSE));
    const int rank = ((count == 5) || (count == 6)) &&
                     (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = arguments[1], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                 .other = "--rank", .ci = EMBED_FALSE));
    if (!ingest && !rank)
    {
        mmgr_line_put(&results.line, "usage: casmi_driver --ingest FILE.parquet SET\n"
                                     "       casmi_driver --rank TRAIN.parquet CFG validate\n"
                                     "       casmi_driver --rank TRAIN.parquet CFG unseen\n"
                                     "       casmi_driver --rank TRAIN.parquet CFG sift\n"
                                     "       casmi_driver --rank TRAIN.parquet CFG overlap\n"
                                     "       casmi_driver --rank TRAIN.parquet CFG test TEST.parquet\n"
                                     "  --ingest: seal every member of the file, its footer and each leaf of each"
                                     " row group, as a crystal of the set SET\n"
                                     "  --rank: rank each query molecule's structures from the train file, CFG's"
                                     " envelope and query library; test ranks TEST.parquet's molecules against every"
                                     " spectrum of the train file and writes CFG's output.submission\n");
        sim_flush(&results);
        return 2;
    }
    // a stage that stops before its end is a failed check, and the driver exits with it
    if (ingest)
    {
        sim_check(&results, ingest_run(&results, count, arguments) != 0, "the ingest ran to its end");
    }
    else
    {
        sim_check(&results, rank_run(&results, count, arguments) != 0, "the ranking ran to its end");
    }
    return sim_close(&results, "casmi driver");
}
