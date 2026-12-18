// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_runs_internal.h: what the sources of a test run share. That is a run, and its processes, each read on a thread
// of its own. Also the results that each received, and what a run reports
#ifndef TEST_RUNS_INTERNAL_H
#define TEST_RUNS_INTERNAL_H
#include "../../../../includes/json_tree/json_tree.h"
#include "../../../../includes/toolchains/toolchains.h"
#include "cargo_tests.h"
#include "embed_dispatch_layout.h"
#include "test_runs.h"
#include "../../../../includes/command_line/cli_internal.h"

typedef struct CliTestRunsOutcomeCtx CliTestRunsOutcomeCtx;
typedef struct CliTestRunsRunCtx CliTestRunsRunCtx;
typedef struct CliTestRunsTextCtx CliTestRunsTextCtx;
typedef struct CliTestRunsTextSizeCtx CliTestRunsTextSizeCtx;
typedef struct CliTestRunsSizeCtx CliTestRunsSizeCtx;
typedef struct CliTestRunsRunLengthCtx CliTestRunsRunLengthCtx;
typedef struct CliTestRunsSizeLineCtx CliTestRunsSizeLineCtx;
typedef struct CliTestRunsRunInputCtx CliTestRunsRunInputCtx;
typedef struct CliTestRunsLengthCtx CliTestRunsLengthCtx;
typedef struct CliTestRunsTextLengthCtx CliTestRunsTextLengthCtx;
typedef struct CliTestRunsLengthPathCtx CliTestRunsLengthPathCtx;
typedef struct CliTestRunsTextLengthNeedleCtx CliTestRunsTextLengthNeedleCtx;
typedef struct CliTestRunsRunTextCtx CliTestRunsRunTextCtx;
typedef struct CliTestRunsWorkerCtx CliTestRunsWorkerCtx;
typedef struct CliTestRunsRunCountCtx CliTestRunsRunCountCtx;
typedef struct CliTestRunsTextWorkerCtx CliTestRunsTextWorkerCtx;
typedef struct CliTestRunsCtx CliTestRunsCtx;
typedef struct CliTestRunsPathCtx CliTestRunsPathCtx;
typedef struct CliTestRunsPythonCtx CliTestRunsPythonCtx;
typedef struct CliTestRunsWorkerLineCtx CliTestRunsWorkerLineCtx;

// the runs open at once, with a run under way and the one before it at its end. Also the max processes that a run
// starts, and the longest line of a process that the code reads whole. Also the max bytes that one thing a run reports
// takes, and the bytes of the names that a run gets. Also the max tests that a cargo run names, the results received,
// and the bytes of their names. Also the bytes of what a run reports at its end
#define CLI_TEST_RUNS 2u
#define CLI_TEST_WORKERS 64u
#define CLI_TEST_LINE (1u << 16u)
#define CLI_TEST_EVENT (1u << 16u)
#define CLI_TEST_TEXT (1u << 22u)
#define CLI_TEST_NAMED 16384u
#define CLI_TEST_SEEN_MAX (1u << 16u)
#define CLI_TEST_SEEN_TEXT_MAX (1u << 22u)
#define CLI_TEST_MESSAGE_MAX_LEN 4096u

// A test a cargo process runs by its name: its id, file, line, and the name the harness gives it
typedef struct
{
    const char *id;
    const char *file;
    unsigned int line;
    const char *full;
} CliTestNamed;

typedef struct CliTestRun CliTestRun;

// A process of a run: its run and its place in it, whether it is cargo's, and pytest's where it is Python's. Also the
// process, and the files in the run's folder that its report, coverage, errors and output go to. For cargo, also the
// tests that it runs by name, and the folder that the code writes their paths from. For Python, its share of the tests
// given, as their first place and count. Also its threads, whether the code reads its errors, and how many results it
// received. Also the line that the code reads now, the output read and not yet written, and what it reports while the
// code writes it
typedef struct
{
    CliTestRun *run;
    unsigned int index;
    int cargo;
    int pytest;
    PlatformProgram spawned;
    char report[CLI_PATH_MAX_LEN];
    char covered[CLI_PATH_MAX_LEN];
    char errors[CLI_PATH_MAX_LEN];
    char seen[CLI_PATH_MAX_LEN];
    unsigned int named;
    unsigned int named_count;
    char workspace[CLI_PATH_MAX_LEN];
    CliThread thread;
    CliThread error_thread;
    unsigned int seen_count;
    char line[CLI_TEST_LINE];
    unsigned long long line_size;
    char batch[CLI_TEST_LINE];
    unsigned long long batch_size;
    char event[CLI_TEST_EVENT];
} CliTestWorker;

// A run: whether its place is in use, its number, where it reports, its tree and own folder, and when it started. In
// jobs of the tests ring, its counts of passed, failed and skipped, and
// what it reports at its end. Also its processes, and the tests that its cargo processes run by name. Also the Python
// tests given, by their place in the order that the shares take them, and each share's first place and size. Also the
// texts that it stores, and the results received, each by its process and name, with its outcome
struct CliTestRun
{
    unsigned int place;
    unsigned long long number;
    CliJsonSink sink;
    char root[CLI_PATH_MAX_LEN];
    char scratch[CLI_PATH_MAX_LEN];
    unsigned long long started;
    unsigned long long passed;
    unsigned long long failed;
    unsigned long long skipped;
    char message[CLI_TEST_MESSAGE_MAX_LEN];
    CliTestWorker workers[CLI_TEST_WORKERS];
    unsigned int worker_count;
    CliTestNamed named[CLI_TEST_NAMED];
    unsigned int named_count;
    const char *supplied[CLI_TEST_NAMED];
    unsigned int order[CLI_TEST_NAMED];
    unsigned int share_from[CLI_TEST_WORKERS];
    unsigned int share_size[CLI_TEST_WORKERS];
    unsigned int shares;
    char text[CLI_TEST_TEXT];
    unsigned long long used;
    unsigned long long seen_name[CLI_TEST_SEEN_MAX];
    const char *seen_outcome[CLI_TEST_SEEN_MAX];
    char seen_text[CLI_TEST_SEEN_TEXT_MAX];
    unsigned long long seen_used;
    CliThread terminator;
};

// whether the run under way stopped, an atomic word (test_runs.c)
extern embed_atomic_u32 g_cli_test_stopped;

// whether the run under way stopped (test_runs.c)
int cli_test_stop(void);
// the `length` bytes put in the run's texts, ended by a 0, `""` where they do not fit (test_runs.c)
const char *cli_test_append(const CliTestRunsRunTextCtx *args);
// an outcome counted (test_runs.c)
void cli_test_outcome_count(const CliTestRunsRunLengthCtx *args);
// what the run reports at its end, where it reports nothing yet (test_runs.c)
void cli_test_message_set(const CliTestRunsRunTextCtx *args);
// a result that a process received, by its name: 1 where it is new, 0 where the process received it before. The code
// records its first outcome (test_runs.c)
int cli_test_visit(const CliTestRunsRunLengthCtx *args);
// the outcome that a process received of a name, NULL for none (test_runs.c)
const char *cli_test_seen_outcome(const CliTestRunsRunLengthCtx *args);
// whether a process received any result (test_runs.c)
int cli_test_seen_any(const CliTestRunsRunLengthCtx *args);

// a result reported, `{"type": "result", "run", "outcome": {...}}`, with its file NULL and its line -1 where it has
// none (test_runs.c)
void cli_test_result_emit(const CliTestRunsOutcomeCtx *args);
typedef struct
{
    CliTestWorker *worker;
    const char *text;
    unsigned long long size;
} CliWorkerTextSizeCfg;

// the lines that a process writes to its output, read until its end or the run's stop. The code stores each in its
// output file and passes it to `line` (test_read.c)
void cli_test_lines_read(const CliTestRunsWorkerLineCtx *args);
// its errors read whole into its errors file, on a thread of their own (test_read.c)
void cli_test_errors_start(const CliTestRunsWorkerLineCtx *args);
// that thread waited for (test_read.c)
void cli_test_errors_wait(const CliTestRunsWorkerLineCtx *args);
// a file of the run's folder read whole, NULL where it is not there (test_read.c)
const char *cli_test_file_read(const CliTestRunsPathCtx *args);
// the text that cli_test_file_read gave, let go (test_read.c)
void cli_test_file_let_go(const CliTestRunsTextWorkerCtx *args);

// the cargo processes a run starts for the Rust tests `supplied`, `count` of them, each with a thread of its own: 1, or
// 0 with why given (cargo_run.c)
int cli_cargo_workers_start(const CliTestRunsRunInputCtx *args);

// whether `python` has pytest, asked in the tree at `root` (test_python.c)
int cli_test_has_pytest(const CliTestRunsPythonCtx *args);
// the shares that the Python tests given, `count` of them, spread over, at max `max`, into the run's order and shares.
// Each share takes whole files, the files of most tests first, each to the share that has the fewest so far
// (test_python.c)
void cli_test_shares(const CliTestRunsRunCountCtx *args);

// the Python processes a run starts, a share of `supplied` to each, with pytest where `pytest` and coverage where
// `cover`: 1, or 0 with why given (test_python.c)
int cli_python_workers_start(const CliTestRunsRunCtx *args);

// the outcomes of pytest's report in JUnit's form, each reported, with the cells that the report's tags and texts take
// (test_reports.c)
void cli_test_report_emit(const CliTestRunsWorkerCtx *args);
// each failure block of unittest's output, between its rules of `=`, reported as a failed result
// (test_unittest_report.c)
void cli_test_unittest_failures_emit(const CliTestRunsTextWorkerCtx *args);
// where `needle` first comes in `length` bytes of `text`, `length` where it does not (test_reports.c)
unsigned long long cli_report_find(const CliTestRunsTextLengthNeedleCtx *args);
// a whole text read as a 32-bit count, with a + before it as Rust takes one: 1, or 0 where it is none (test_reports.c)
int cli_report_count(const CliTestRunsTextLengthCtx *args);
// whether `length` bytes of a path, with its backslashes read as slashes, end with `required` (test_reports.c)
int cli_report_ends_with(const CliTestRunsLengthPathCtx *args);
// the next line of `size` bytes from `at`, with a "\r" before its "\n" taken off: 1 with its start and end, or 0 where
// no line remains (test_reports.c)
int cli_report_line(const CliTestRunsTextSizeCtx *args);
// the last line of a text that is not blank, trimmed, as its start and size. Where `skip_rules`, the code passes over a
// line of `---`. Returns 1, or 0 where every line is blank (test_reports.c)
int cli_report_last_line(const CliTestRunsTextCtx *args);
// a line that pytest prints in its verbose report when a test ends. It gives the test's name, its start and size in the
// line, and its outcome. Returns 1, or 0 where the line is no such line (test_lines.c)
int cli_test_pytest_line(const CliTestRunsSizeCtx *args);
// a line that unittest prints so, `test_x (pkg.test_a.Case.test_x) ... ok`. The test's name as pytest gives it goes
// into `id`, sized for `capacity`, with its outcome. Returns 1, or 0 where the line is no such line (test_lines.c)
int cli_test_unittest_line(const CliTestRunsSizeLineCtx *args);
// a pytest name as unittest takes it, `pkg/test_a.py::Case::test_x` as `pkg.test_a.Case.test_x`, put after the words
// (test_lines.c)
void cli_test_dot(const CliTestRunsCtx *args);
// a unittest name, `pkg.test_a.Case.test_x`, as pytest names it, into `id`, sized for `capacity`: 1, or 0 where it has
// no class (test_lines.c)
int cli_test_unittest_id(const CliTestRunsLengthCtx *args);

// the shim a run that records its coverage runs pytest under; and the coverage the run's Python processes wrote, put
// together and reported (test_coverage.c)
extern const char g_cli_test_shim[];
void cli_test_coverage_emit(const CliTestRunsRunTextCtx *args);

struct CliTestRunsOutcomeCtx
{
    const char *outcome;
    CliTestWorker *worker;
    const char *id;
    const char *message;
    unsigned long long message_size;
    const char *file;
    long long line_i64;
    double seconds;
};

struct CliTestRunsRunCtx
{
    CliTestRun *run;
    VerbaLinea *err_msg;
    const char *python;
    int pytest;
    int cover;
};

struct CliTestRunsTextCtx
{
    const char *text;
    unsigned long long size;
    int skip_rules;
    unsigned long long *last;
    unsigned long long *last_size;
};

struct CliTestRunsTextSizeCtx
{
    const char *text;
    unsigned long long size;
    unsigned long long *at;
    unsigned long long *start;
    unsigned long long *end;
};

struct CliTestRunsSizeCtx
{
    unsigned long long size;
    const char *line;
    unsigned long long *id_u64s;
    unsigned long long *id_size;
    const char **outcome_pointer;
};

struct CliTestRunsRunLengthCtx
{
    CliTestRun *run;
    unsigned long long length;
    const char *outcome;
    unsigned int worker_u32;
    const char *name;
};

struct CliTestRunsSizeLineCtx
{
    unsigned long long size;
    const char *line;
    const char **outcome_pointer;
    char *id_out;
    unsigned long long capacity;
};

struct CliTestRunsRunInputCtx
{
    CliTestRun *run;
    const char *const *supplied;
    unsigned int count;
    VerbaLinea *err_msg;
};

struct CliTestRunsLengthCtx
{
    unsigned long long length;
    char *id_out;
    unsigned long long capacity;
    const char *dotted;
};

struct CliTestRunsTextLengthCtx
{
    const char *text;
    unsigned long long length;
    long long *value;
};

struct CliTestRunsLengthPathCtx
{
    unsigned long long length;
    const char *path;
    const char *required;
};

struct CliTestRunsTextLengthNeedleCtx
{
    const char *text;
    unsigned long long length;
    const char *needle;
};

struct CliTestRunsRunTextCtx
{
    CliTestRun *run;
    const char *text;
    unsigned long long length;
};

struct CliTestRunsWorkerCtx
{
    CliTestWorker *worker;
    unsigned long long size;
    const char *xml;
};

struct CliTestRunsRunCountCtx
{
    CliTestRun *run;
    unsigned int count;
    unsigned int max;
};

struct CliTestRunsTextWorkerCtx
{
    const char *text;
    CliTestWorker *worker;
    unsigned long long size;
};

struct CliTestRunsCtx
{
    const char *id;
    CliWords *words;
};

struct CliTestRunsPathCtx
{
    const char *path;
    unsigned long long *size_pointer;
};

struct CliTestRunsPythonCtx
{
    const char *python;
    const char *root;
};

struct CliTestRunsWorkerLineCtx
{
    CliTestWorker *worker;
    void (*line_callback)(const CliWorkerTextSizeCfg *args);
};

typedef struct
{
    const char *(*test_append)(const CliTestRunsRunTextCtx *args);
    void (*test_message_set)(const CliTestRunsRunTextCtx *args);
    void (*test_coverage_emit)(const CliTestRunsRunTextCtx *args);
} CliTestRunsRunTextNs;
EMBED_TABLE_LAYOUT(CliTestRunsRunTextNs, test_append, test_message_set, test_coverage_emit);
EMBED_TABLE_STORAGE CliTestRunsRunTextNs cli_test_runs_run_text_internal EMBED_UNUSED = {
    .test_append = cli_test_append,
    .test_message_set = cli_test_message_set,
    .test_coverage_emit = cli_test_coverage_emit,
};

typedef struct
{
    void (*test_outcome_count)(const CliTestRunsRunLengthCtx *args);
    int (*test_visit)(const CliTestRunsRunLengthCtx *args);
    const char *(*test_seen_outcome)(const CliTestRunsRunLengthCtx *args);
    int (*test_seen_any)(const CliTestRunsRunLengthCtx *args);
} CliTestRunsRunLengthNs;
EMBED_TABLE_LAYOUT(CliTestRunsRunLengthNs, test_outcome_count, test_visit, test_seen_outcome, test_seen_any);
EMBED_TABLE_STORAGE CliTestRunsRunLengthNs cli_test_runs_run_length_internal EMBED_UNUSED = {
    .test_outcome_count = cli_test_outcome_count,
    .test_visit = cli_test_visit,
    .test_seen_outcome = cli_test_seen_outcome,
    .test_seen_any = cli_test_seen_any,
};

typedef struct
{
    void (*test_result_emit)(const CliTestRunsOutcomeCtx *args);
} CliTestRunsOutcomeNs;
EMBED_TABLE_LAYOUT(CliTestRunsOutcomeNs, test_result_emit);
EMBED_TABLE_STORAGE CliTestRunsOutcomeNs cli_test_runs_outcome_internal EMBED_UNUSED = {
    .test_result_emit = cli_test_result_emit,
};

typedef struct
{
    void (*test_lines_read)(const CliTestRunsWorkerLineCtx *args);
    void (*test_errors_start)(const CliTestRunsWorkerLineCtx *args);
    void (*test_errors_wait)(const CliTestRunsWorkerLineCtx *args);
} CliTestRunsWorkerLineNs;
EMBED_TABLE_LAYOUT(CliTestRunsWorkerLineNs, test_lines_read, test_errors_start, test_errors_wait);
EMBED_TABLE_STORAGE CliTestRunsWorkerLineNs cli_test_runs_worker_line_internal EMBED_UNUSED = {
    .test_lines_read = cli_test_lines_read,
    .test_errors_start = cli_test_errors_start,
    .test_errors_wait = cli_test_errors_wait,
};

typedef struct
{
    const char *(*test_file_read)(const CliTestRunsPathCtx *args);
} CliTestRunsPathNs;
EMBED_TABLE_LAYOUT(CliTestRunsPathNs, test_file_read);
EMBED_TABLE_STORAGE CliTestRunsPathNs cli_test_runs_path_internal EMBED_UNUSED = {
    .test_file_read = cli_test_file_read,
};

typedef struct
{
    void (*test_file_let_go)(const CliTestRunsTextWorkerCtx *args);
    void (*test_unittest_failures_emit)(const CliTestRunsTextWorkerCtx *args);
} CliTestRunsTextWorkerNs;
EMBED_TABLE_LAYOUT(CliTestRunsTextWorkerNs, test_file_let_go, test_unittest_failures_emit);
EMBED_TABLE_STORAGE CliTestRunsTextWorkerNs cli_test_runs_text_worker_internal EMBED_UNUSED = {
    .test_file_let_go = cli_test_file_let_go,
    .test_unittest_failures_emit = cli_test_unittest_failures_emit,
};

typedef struct
{
    int (*cargo_workers_start)(const CliTestRunsRunInputCtx *args);
} CliTestRunsRunInputNs;
EMBED_TABLE_LAYOUT(CliTestRunsRunInputNs, cargo_workers_start);
EMBED_TABLE_STORAGE CliTestRunsRunInputNs cli_test_runs_run_input_internal EMBED_UNUSED = {
    .cargo_workers_start = cli_cargo_workers_start,
};

typedef struct
{
    int (*test_has_pytest)(const CliTestRunsPythonCtx *args);
} CliTestRunsPythonNsTable;
EMBED_TABLE_LAYOUT(CliTestRunsPythonNsTable, test_has_pytest);
EMBED_TABLE_STORAGE CliTestRunsPythonNsTable cli_test_runs_python_internal EMBED_UNUSED = {
    .test_has_pytest = cli_test_has_pytest,
};

typedef struct
{
    void (*test_shares)(const CliTestRunsRunCountCtx *args);
} CliTestRunsRunCountNs;
EMBED_TABLE_LAYOUT(CliTestRunsRunCountNs, test_shares);
EMBED_TABLE_STORAGE CliTestRunsRunCountNs cli_test_runs_run_count_internal EMBED_UNUSED = {
    .test_shares = cli_test_shares,
};

typedef struct
{
    int (*python_workers_start)(const CliTestRunsRunCtx *args);
} CliTestRunsRunNs;
EMBED_TABLE_LAYOUT(CliTestRunsRunNs, python_workers_start);
EMBED_TABLE_STORAGE CliTestRunsRunNs cli_test_runs_run_internal EMBED_UNUSED = {
    .python_workers_start = cli_python_workers_start,
};

typedef struct
{
    void (*test_report_emit)(const CliTestRunsWorkerCtx *args);
} CliTestRunsWorkerNs;
EMBED_TABLE_LAYOUT(CliTestRunsWorkerNs, test_report_emit);
EMBED_TABLE_STORAGE CliTestRunsWorkerNs cli_test_runs_worker_internal EMBED_UNUSED = {
    .test_report_emit = cli_test_report_emit,
};

typedef struct
{
    unsigned long long (*report_find)(const CliTestRunsTextLengthNeedleCtx *args);
} CliTestRunsTextLengthNeedleNs;
EMBED_TABLE_LAYOUT(CliTestRunsTextLengthNeedleNs, report_find);
EMBED_TABLE_STORAGE CliTestRunsTextLengthNeedleNs cli_test_runs_text_length_needle_internal EMBED_UNUSED = {
    .report_find = cli_report_find,
};

typedef struct
{
    int (*report_count)(const CliTestRunsTextLengthCtx *args);
} CliTestRunsTextLengthNs;
EMBED_TABLE_LAYOUT(CliTestRunsTextLengthNs, report_count);
EMBED_TABLE_STORAGE CliTestRunsTextLengthNs cli_test_runs_text_length_internal EMBED_UNUSED = {
    .report_count = cli_report_count,
};

typedef struct
{
    int (*report_ends_with)(const CliTestRunsLengthPathCtx *args);
} CliTestRunsLengthPathNs;
EMBED_TABLE_LAYOUT(CliTestRunsLengthPathNs, report_ends_with);
EMBED_TABLE_STORAGE CliTestRunsLengthPathNs cli_test_runs_length_path_internal EMBED_UNUSED = {
    .report_ends_with = cli_report_ends_with,
};

typedef struct
{
    int (*report_line)(const CliTestRunsTextSizeCtx *args);
} CliTestRunsTextSizeNs;
EMBED_TABLE_LAYOUT(CliTestRunsTextSizeNs, report_line);
EMBED_TABLE_STORAGE CliTestRunsTextSizeNs cli_test_runs_text_size_internal EMBED_UNUSED = {
    .report_line = cli_report_line,
};

typedef struct
{
    int (*report_last_line)(const CliTestRunsTextCtx *args);
} CliTestRunsTextNs;
EMBED_TABLE_LAYOUT(CliTestRunsTextNs, report_last_line);
EMBED_TABLE_STORAGE CliTestRunsTextNs cli_test_runs_text_internal EMBED_UNUSED = {
    .report_last_line = cli_report_last_line,
};

typedef struct
{
    int (*test_pytest_line)(const CliTestRunsSizeCtx *args);
} CliTestRunsSizeNs;
EMBED_TABLE_LAYOUT(CliTestRunsSizeNs, test_pytest_line);
EMBED_TABLE_STORAGE CliTestRunsSizeNs cli_test_runs_size_internal EMBED_UNUSED = {
    .test_pytest_line = cli_test_pytest_line,
};

typedef struct
{
    int (*test_unittest_line)(const CliTestRunsSizeLineCtx *args);
} CliTestRunsSizeLineNs;
EMBED_TABLE_LAYOUT(CliTestRunsSizeLineNs, test_unittest_line);
EMBED_TABLE_STORAGE CliTestRunsSizeLineNs cli_test_runs_size_line_internal EMBED_UNUSED = {
    .test_unittest_line = cli_test_unittest_line,
};

typedef struct
{
    void (*test_dot)(const CliTestRunsCtx *args);
} CliTestRunsNsTable;
EMBED_TABLE_LAYOUT(CliTestRunsNsTable, test_dot);
EMBED_TABLE_STORAGE CliTestRunsNsTable cli_test_runs_internal EMBED_UNUSED = {
    .test_dot = cli_test_dot,
};

typedef struct
{
    int (*test_unittest_id)(const CliTestRunsLengthCtx *args);
} CliTestRunsLengthNs;
EMBED_TABLE_LAYOUT(CliTestRunsLengthNs, test_unittest_id);
EMBED_TABLE_STORAGE CliTestRunsLengthNs cli_test_runs_length_internal EMBED_UNUSED = {
    .test_unittest_id = cli_test_unittest_id,
};

#endif
