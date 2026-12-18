// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_runs.h: a run of a tree's Python tests: with pytest where the tree's Python has it, and with unittest where it
// does not. The unittest runner runs the tests of its `TestCase`s. Its Rust tests run with cargo test in the same run,
// as cargo_tests.h runs them. The call spreads the files of a run over the machine's cores, a process of pytest to each
// share. The files of the most tests go first, each to the share that has the fewest so far. Each test's result passes
// on as its process prints it, and each failure's message and line as its process ends, from pytest's report.
//
// A run that records its coverage runs pytest under orior's own shim. The shim marks each line of the tree's files that
// runs, by `sys.monitoring` where Python has it and `sys.settrace` where it does not. It writes them with the lines
// that each file could run, for the run to put together (test_runs.c, test_read.c, test_python.c, test_lines.c,
// test_reports.c, test_coverage.c)
#ifndef TEST_RUNS_H
#define TEST_RUNS_H
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/command_line/cli_internal.h"
#include "embed_dispatch_layout.h"

typedef struct CliTestRunsRootCfg CliTestRunsRootCfg;
typedef struct CliTestRunsCfg CliTestRunsCfg;

// What a run reports as it goes, written as JSON, `{"type": "started" | "result" | "coverage" | "done", "run", ...}`.
// That it started, with how many tests or files, over how many processes, and with which runner. Each result,
// `{"id", "outcome", "message", "file", "line", "seconds"}`, and the coverage, `{"file", "ran", "missed"}` by file. Its
// end, with its counts. The call passes each to `emit` with its context, on a thread of the run's own
typedef struct
{
    void (*emit)(const CliEachJsonSizeCfg *args);
    void *context;
} CliJsonSink;

// the Python a tree's tests run with, its environment's or the toolchains' own, into `python`, sized for
// CLI_PATH_MAX_LEN: 1, or 0 where there is none
int cli_test_python(const CliTestRunsCfg *args);

// `count` tests by their names or files by their paths, `supplied`, run in the tree at `root`. The call first stops any
// run in progress. It spreads them over the machine's cores where `parallel`, and records coverage where `cover`. The
// run's number goes into `run`. 1, or 0 with why given, as where no tree is open. What it finds comes by `sink`
int cli_test_runs_start(const CliTestRunsRootCfg *args);
// the run in progress stopped, where one is
void cli_test_runs_stop(void);

struct CliTestRunsRootCfg
{
    const char *root;
    const char *const *supplied;
    unsigned int count;
    int parallel;
    int cover;
    CliJsonSink sink;
    unsigned long long *number;
    VerbaLinea *err_msg;
};

struct CliTestRunsCfg
{
    char *python;
};

typedef struct
{
    int (*test_python)(const CliTestRunsCfg *args);
} CliTestRunsNs;
EMBED_TABLE_LAYOUT(CliTestRunsNs, test_python);
EMBED_TABLE_STORAGE CliTestRunsNs cli_test_runs EMBED_UNUSED = {
    .test_python = cli_test_python,
};

typedef struct
{
    int (*start)(const CliTestRunsRootCfg *args);
} CliTestRunsRootNs;
EMBED_TABLE_LAYOUT(CliTestRunsRootNs, start);
EMBED_TABLE_STORAGE CliTestRunsRootNs cli_test_runs_root EMBED_UNUSED = {
    .start = cli_test_runs_start,
};

#endif
