// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_runs.c: a run of a tree's tests, started with its Python's and cargo's processes over the machine's cores. The
// call reports what each process receives. The run ends once its processes do, with its coverage and its counts
// reported
#include "test_runs.h"
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/base/sort/sort.h"
#include "../../../../includes/develop/executables/executables.h"
#include "../../../../includes/develop/toolchains/toolchains.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../machine/cores.h"
#include "cargo_report.h"
#include "cargo_tests.h"

#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_dispatch_layout.h"
#include "embed_types.h"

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
    char report[PATH_MAX_LEN];
    char covered[PATH_MAX_LEN];
    char errors[PATH_MAX_LEN];
    char seen[PATH_MAX_LEN];
    unsigned int named;
    unsigned int named_count;
    char workspace[PATH_MAX_LEN];
    Thread thread;
    Thread error_thread;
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
    char root[PATH_MAX_LEN];
    char scratch[PATH_MAX_LEN];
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
    Thread terminator;
};

// whether the run under way stopped (test_runs.c)
static int cli_test_stop(void);
// the `length` bytes put in the run's texts, ended by a 0, `""` where they do not fit (test_runs.c)
static const char *cli_test_append(const CliTestRunsRunTextCtx *args);
// an outcome counted (test_runs.c)
static void cli_test_outcome_count(const CliTestRunsRunLengthCtx *args);
// what the run reports at its end, where it reports nothing yet (test_runs.c)
static void cli_test_message_set(const CliTestRunsRunTextCtx *args);
// a result that a process received, by its name: 1 where it is new, 0 where the process received it before. The code
// records its first outcome (test_runs.c)
static int cli_test_visit(const CliTestRunsRunLengthCtx *args);
// the outcome that a process received of a name, EMBED_NULL for none (test_runs.c)
static const char *cli_test_seen_outcome(const CliTestRunsRunLengthCtx *args);
// whether a process received any result (test_runs.c)
static int cli_test_seen_any(const CliTestRunsRunLengthCtx *args);

// a result reported, `{"type": "result", "run", "outcome": {...}}`, with its file EMBED_NULL and its line -1 where it
// has none (test_runs.c)
static void cli_test_result_emit(const CliTestRunsOutcomeCtx *args);
typedef struct
{
    CliTestWorker *worker;
    const char *text;
    unsigned long long size;
} CliWorkerTextSizeCfg;

// the lines that a process writes to its output, read until its end or the run's stop. The code stores each in its
// output file and passes it to `line` (test_runs.c)
static void cli_test_lines_read(const CliTestRunsWorkerLineCtx *args);
// its errors read whole into its errors file, on a thread of their own (test_runs.c)
static void cli_test_errors_start(const CliTestRunsWorkerLineCtx *args);
// that thread waited for (test_runs.c)
static void cli_test_errors_wait(const CliTestRunsWorkerLineCtx *args);
// a file of the run's folder read whole, EMBED_NULL where it is not there (test_runs.c)
static const char *cli_test_file_read(const CliTestRunsPathCtx *args);
// the text that cli_test_file_read gave, let go (test_runs.c)
static void cli_test_file_let_go(const CliTestRunsTextWorkerCtx *args);

// the cargo processes a run starts for the Rust tests `supplied`, `count` of them, each with a thread of its own: 1, or
// 0 with why given (test_runs.c)
static int cli_cargo_workers_start(const CliTestRunsRunInputCtx *args);

// whether `python` has pytest, asked in the tree at `root` (test_runs.c)
static int cli_test_has_pytest(const CliTestRunsPythonCtx *args);
// the shares that the Python tests given, `count` of them, spread over, at max `max`, into the run's order and shares.
// Each share takes whole files, the files of most tests first, each to the share that has the fewest so far
// (test_runs.c)
static void cli_test_shares(const CliTestRunsRunCountCtx *args);

// the Python processes a run starts, a share of `supplied` to each, with pytest where `pytest` and coverage where
// `cover`: 1, or 0 with why given (test_runs.c)
static int cli_python_workers_start(const CliTestRunsRunCtx *args);

// the outcomes of pytest's report in JUnit's form, each reported, with the cells that the report's tags and texts take
// (test_runs.c)
static void cli_test_report_emit(const CliTestRunsWorkerCtx *args);
// each failure block of unittest's output, between its rules of `=`, reported as a failed result
// (test_runs.c)
static void cli_test_unittest_failures_emit(const CliTestRunsTextWorkerCtx *args);
// where `needle` first comes in `length` bytes of `text`, `length` where it does not (test_runs.c)
static unsigned long long cli_report_find(const CliTestRunsTextLengthNeedleCtx *args);
// a whole text read as a 32-bit count, with a + before it as Rust takes one: 1, or 0 where it is none (test_runs.c)
static int cli_report_count(const CliTestRunsTextLengthCtx *args);
// whether `length` bytes of a path, with its backslashes read as slashes, end with `required` (test_runs.c)
static int cli_report_ends_with(const CliTestRunsLengthPathCtx *args);
// the next line of `size` bytes from `at`, with a "\r" before its "\n" taken off: 1 with its start and end, or 0 where
// no line remains (test_runs.c)
static int cli_report_line(const CliTestRunsTextSizeCtx *args);
// the last line of a text that is not blank, trimmed, as its start and size. Where `skip_rules`, the code passes over a
// line of `---`. Returns 1, or 0 where every line is blank (test_runs.c)
static int cli_report_last_line(const CliTestRunsTextCtx *args);
// a line that pytest prints in its verbose report when a test ends. It gives the test's name, its start and size in the
// line, and its outcome. Returns 1, or 0 where the line is no such line (test_runs.c)
static int cli_test_pytest_line(const CliTestRunsSizeCtx *args);
// a line that unittest prints so, `test_x (pkg.test_a.Case.test_x) ... ok`. The test's name as pytest gives it goes
// into `id`, sized for `capacity`, with its outcome. Returns 1, or 0 where the line is no such line (test_runs.c)
static int cli_test_unittest_line(const CliTestRunsSizeLineCtx *args);
// a pytest name as unittest takes it, `pkg/test_a.py::Case::test_x` as `pkg.test_a.Case.test_x`, put after the words
// (test_runs.c)
static void cli_test_dot(const CliTestRunsCtx *args);
// a unittest name, `pkg.test_a.Case.test_x`, as pytest names it, into `id`, sized for `capacity`: 1, or 0 where it has
// no class (test_runs.c)
static int cli_test_unittest_id(const CliTestRunsLengthCtx *args);

// the shim a run that records its coverage runs pytest under; and the coverage the run's Python processes wrote, put
// together and reported (test_runs.c)
static const char s_cli_test_shim[] =
    "\n"
    "import json, os, sys, threading\n"
    "out, root, words = sys.argv[1], os.path.normcase(os.path.abspath(sys.argv[2])), sys.argv[3:]\n"
    "ran = {}\n"
    "known = {}\n"
    "def ours(name):\n"
    "    if name not in known:\n"
    "        full = os.path.normcase(os.path.abspath(name))\n"
    "        known[name] = not name.startswith(\"<\") and os.path.isfile(name) and full.startswith(root + os.sep) and "
    "not any(part in full.split(os.sep) for part in (\"site-packages\", \".venv\", \"venv\", \"__pycache__\"))\n"
    "    return known[name]\n"
    "if hasattr(sys, \"monitoring\"):\n"
    "    watch = sys.monitoring\n"
    "    tool = watch.COVERAGE_ID\n"
    "    watch.use_tool_id(tool, \"orior\")\n"
    "    def seen(code, line):\n"
    "        if ours(code.co_filename):\n"
    "            ran.setdefault(code.co_filename, set()).add(line)\n"
    "        return watch.DISABLE\n"
    "    watch.register_callback(tool, watch.events.LINE, seen)\n"
    "    watch.set_events(tool, watch.events.LINE)\n"
    "else:\n"
    "    def trace(frame, event, arg):\n"
    "        if not ours(frame.f_code.co_filename):\n"
    "            return None\n"
    "        def lines(frame, event, arg):\n"
    "            if event == \"line\":\n"
    "                ran.setdefault(frame.f_code.co_filename, set()).add(frame.f_lineno)\n"
    "            return lines\n"
    "        return lines(frame, event, arg)\n"
    "    sys.settrace(trace)\n"
    "    threading.settrace(trace)\n"
    "import pytest\n"
    "code = pytest.main(words)\n"
    "if hasattr(sys, \"monitoring\"):\n"
    "    sys.monitoring.set_events(sys.monitoring.COVERAGE_ID, 0)\n"
    "else:\n"
    "    sys.settrace(None)\n"
    "found = {}\n"
    "for name, lines in ran.items():\n"
    "    could = set()\n"
    "    try:\n"
    "        with open(name, encoding=\"utf-8\") as handle:\n"
    "            codes = [compile(handle.read(), name, \"exec\")]\n"
    "        while codes:\n"
    "            one = codes.pop()\n"
    "            could.update(line for _, _, line in one.co_lines() if line)\n"
    "            codes.extend(inner for inner in one.co_consts if hasattr(inner, \"co_lines\"))\n"
    "    except Exception:\n"
    "        could = set(lines)\n"
    "    found[os.path.relpath(name, root)] = {\"ran\": sorted(lines), \"could\": sorted(could)}\n"
    "with open(out, \"w\", encoding=\"utf-8\") as handle:\n"
    "    json.dump(found, handle)\n"
    "sys.exit(code)\n";
static void cli_test_coverage_emit(const CliTestRunsRunTextCtx *args);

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
    Words *words;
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

// whether the run under way stopped, an atomic word (test_runs.c)
static embed_atomic_u32 s_cli_test_stopped;

static CliTestRun *s_runs[CLI_TEST_RUNS];
static Wake s_runs_wake = WAKE_INIT;
static CliTestRun *s_going;
static unsigned long long s_last;
static embed_atomic_u64 s_scratch;

// The jobs that read and write the places of the runs, the run that goes, the last number and each run's reports.
// They run one at a time, on a claim and job ring of their own
static JobRing s_tests_jobs = JOB_RING_INIT(s_tests_jobs);

// `run` with `context` run as one job of the tests ring
static void tests_run(void (*run)(void *context), void *context)
{
    job_ring_run(&s_tests_jobs, run, context);
}

static int cli_test_stop(void)
{
    const int stopped = (EMBED_ATOMIC_LOAD(&s_cli_test_stopped) != 0u);
    return stopped;
}

static const char *cli_test_append_run(const CliTestRunsRunTextCtx *args)
{
    const char *put = "";
    if (args->run->used + args->length + 1ULL <= CLI_TEST_TEXT)
    {
        char *const at = args->run->text + args->run->used;
        memor.cpy(&(MemoriaCfg){.dst = at, .src = args->text, .bytes = args->length});
        at[args->length] = '\0';
        args->run->used += args->length + 1ULL;
        put = at;
    }
    return put;
}

// One call of cli_test_append as a job of the tests: its arguments, and its result as the job ends
typedef struct
{
    const CliTestRunsRunTextCtx *args;
    const char *result;
} CliTestsJobTestAppend;

// the job of cli_test_append, run by the thread that holds the claim of the tests
static void cli_test_append_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliTestsJobTestAppend *const call = (CliTestsJobTestAppend *)context;
    call->result = cli_test_append_run(call->args);
}

static const char *cli_test_append(const CliTestRunsRunTextCtx *args)
{
    CliTestsJobTestAppend call = {args, ""};
    tests_run(cli_test_append_job, &call);
    return call.result;
}

static void cli_test_outcome_count_run(const CliTestRunsRunLengthCtx *args)
{
    args->run->passed +=
        (cellul.eq(&(CatenaFinitaCfg){.src = args->outcome, .other = "passed", .cap = POOL_BYTES})) ? 1ULL : 0ULL;
    args->run->failed +=
        (cellul.eq(&(CatenaFinitaCfg){.src = args->outcome, .other = "failed", .cap = POOL_BYTES})) ? 1ULL : 0ULL;
    args->run->skipped +=
        ((!cellul.eq(&(CatenaFinitaCfg){.src = args->outcome, .other = "passed", .cap = POOL_BYTES})) &&
         (!cellul.eq(&(CatenaFinitaCfg){.src = args->outcome, .other = "failed", .cap = POOL_BYTES})))
            ? 1ULL
            : 0ULL;
}

// One call of cli_test_outcome_count as a job of the tests: its arguments, and its result as the job ends
typedef struct
{
    const CliTestRunsRunLengthCtx *args;
} CliTestsJobTestOutcomeCount;

// the job of cli_test_outcome_count, run by the thread that holds the claim of the tests
static void cli_test_outcome_count_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliTestsJobTestOutcomeCount *const call = (const CliTestsJobTestOutcomeCount *)context;
    cli_test_outcome_count_run(call->args);
}

static void cli_test_outcome_count(const CliTestRunsRunLengthCtx *args)
{
    CliTestsJobTestOutcomeCount call = {args};
    tests_run(cli_test_outcome_count_job, &call);
}

static void cli_test_message_set_run(const CliTestRunsRunTextCtx *args)
{
    if (args->run->message[0] == '\0')
    {
        VerbaLinea line = {args->run->message, EMBED_SIZEOF(args->run->message), 0ULL};
        mmgr_line_put_n(&line, args->text, args->length);
        mmgr_line_finish(&line);
    }
}

// One call of cli_test_message_set as a job of the tests: its arguments, and its result as the job ends
typedef struct
{
    const CliTestRunsRunTextCtx *args;
} CliTestsJobTestMessageSet;

// the job of cli_test_message_set, run by the thread that holds the claim of the tests
static void cli_test_message_set_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliTestsJobTestMessageSet *const call = (const CliTestsJobTestMessageSet *)context;
    cli_test_message_set_run(call->args);
}

static void cli_test_message_set(const CliTestRunsRunTextCtx *args)
{
    CliTestsJobTestMessageSet call = {args};
    tests_run(cli_test_message_set_job, &call);
}

typedef struct
{
    const CliTestRun *run;
    unsigned int worker;
    const char *name;
    unsigned long long length;
    const char *root;
    unsigned int python_count;
    unsigned int rust_count;
    int cover;
    char *python;
    int *pytest;
    VerbaLinea *err_msg;
} TestRunsCtx;
// the place in the run's table where the call receives a process's name, or the empty place that it would take.
// CLI_TEST_SEEN_MAX where the table is full
EMBED_INLINE unsigned int test_seen_position(const TestRunsCtx *args)
{
    unsigned long long hash = 1469598103934665603ULL ^ args->worker;
    for (unsigned long long at = 0ULL; at < args->length; at += 1ULL)
    {
        hash = (hash ^ (unsigned char)args->name[at]) * 1099511628211ULL;
    }
    for (unsigned int probe = 0u; probe < CLI_TEST_SEEN_MAX; probe += 1u)
    {
        const unsigned int place = (unsigned int)((hash + probe) % CLI_TEST_SEEN_MAX);
        const unsigned long long name_at = args->run->seen_name[place];
        // a name stored is its process's number, the name, and a 0, from one past its place in the texts
        if ((name_at == 0ULL) || (((unsigned char)args->run->seen_text[name_at - 1ULL] == args->worker) &&
                                  EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = args->run->seen_text + name_at,
                                             .other_pointer = args->name, .size = args->length) &&
                                  (args->run->seen_text[name_at + args->length] == '\0')))
        {
            return place;
        }
    }
    return CLI_TEST_SEEN_MAX;
}

static int cli_test_visit_run(const CliTestRunsRunLengthCtx *args)
{
    const unsigned int place = EMBED_CALL(test_seen_position, TestRunsCtx, .run = args->run, .worker = args->worker_u32,
                                          .name = args->name, .length = args->length);
    int fresh = 0;
    if ((place < CLI_TEST_SEEN_MAX) && (args->run->seen_name[place] == 0ULL) &&
        (args->run->seen_used + args->length + 2ULL <= CLI_TEST_SEEN_TEXT_MAX))
    {
        args->run->seen_text[args->run->seen_used] = (char)args->worker_u32;
        memor.cpy(&(MemoriaCfg){
            .dst = args->run->seen_text + args->run->seen_used + 1ULL, .src = args->name, .bytes = args->length});
        args->run->seen_text[args->run->seen_used + 1ULL + args->length] = '\0';
        args->run->seen_name[place] = args->run->seen_used + 1ULL;
        args->run->seen_outcome[place] = args->outcome;
        args->run->seen_used += args->length + 2ULL;
        args->run->workers[args->worker_u32].seen_count += 1u;
        fresh = 1;
    }
    return fresh;
}

// One call of cli_test_visit as a job of the tests: its arguments, and its result as the job ends
typedef struct
{
    const CliTestRunsRunLengthCtx *args;
    int result;
} CliTestsJobTestVisit;

// the job of cli_test_visit, run by the thread that holds the claim of the tests
static void cli_test_visit_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliTestsJobTestVisit *const call = (CliTestsJobTestVisit *)context;
    call->result = cli_test_visit_run(call->args);
}

static int cli_test_visit(const CliTestRunsRunLengthCtx *args)
{
    CliTestsJobTestVisit call = {args, 0};
    tests_run(cli_test_visit_job, &call);
    return call.result;
}

static const char *cli_test_seen_outcome_run(const CliTestRunsRunLengthCtx *args)
{
    const unsigned int place = EMBED_CALL(test_seen_position, TestRunsCtx, .run = args->run, .worker = args->worker_u32,
                                          .name = args->name, .length = args->length);
    const char *const outcome = ((place < CLI_TEST_SEEN_MAX) && (args->run->seen_name[place] != 0ULL))
                                    ? args->run->seen_outcome[place]
                                    : EMBED_NULL;
    return outcome;
}

// One call of cli_test_seen_outcome as a job of the tests: its arguments, and its result as the job ends
typedef struct
{
    const CliTestRunsRunLengthCtx *args;
    const char *result;
} CliTestsJobTestSeenOutcome;

// the job of cli_test_seen_outcome, run by the thread that holds the claim of the tests
static void cli_test_seen_outcome_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliTestsJobTestSeenOutcome *const call = (CliTestsJobTestSeenOutcome *)context;
    call->result = cli_test_seen_outcome_run(call->args);
}

static const char *cli_test_seen_outcome(const CliTestRunsRunLengthCtx *args)
{
    CliTestsJobTestSeenOutcome call = {args, EMBED_NULL};
    tests_run(cli_test_seen_outcome_job, &call);
    return call.result;
}

static int cli_test_seen_any(const CliTestRunsRunLengthCtx *args)
{
    const int any = (args->run->workers[args->worker_u32].seen_count > 0u);
    return any;
}

static void cli_test_result_emit(const CliTestRunsOutcomeCtx *args)
{
    VerbaLinea out = {args->worker->event, EMBED_SIZEOF(args->worker->event), 0ULL};
    mmgr_line_put(&out, "{\"type\":\"result\",\"run\":");
    mmgr_line_decimal(&out, args->worker->run->number, 1u);
    mmgr_line_put(&out, ",\"outcome\":{\"id\":");
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = &out,
               .text_bytes = (const unsigned char *)args->id,
               .length = cellul.len(&(CatenaFinitaCfg){.src = args->id, .cap = POOL_BYTES}));
    mmgr_line_put(&out, ",\"outcome\":");
    EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = &out, .text = args->outcome,
               .length = cellul.len(&(CatenaFinitaCfg){.src = args->outcome, .cap = POOL_BYTES}));
    mmgr_line_put(&out, ",\"message\":");
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = &out,
               .text_bytes = (const unsigned char *)args->message, .length = args->message_size);
    mmgr_line_put(&out, ",\"file\":");
    if (args->file == EMBED_NULL)
    {
        mmgr_line_put(&out, "null");
    }
    else
    {
        EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = &out,
                   .text_bytes = (const unsigned char *)args->file,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = args->file, .cap = POOL_BYTES}));
    }
    mmgr_line_put(&out, ",\"line\":");
    if (args->line_i64 < 0LL)
    {
        mmgr_line_put(&out, "null");
    }
    else
    {
        mmgr_line_decimal(&out, (unsigned long long)args->line_i64, 1u);
    }
    mmgr_line_put(&out, ",\"seconds\":");
    EMBED_CALL(json_tree_out_value.json_double, JsonTreeOutValueCfg, .out = &out, .value_f64 = args->seconds);
    mmgr_line_put(&out, "}}");
    if (mmgr_line_ok(&out))
    {
        EMBED_CALL(args->worker->run->sink.emit, EachJsonSizeCfg, .context = args->worker->run->sink.context,
                   .json = out.out, .size = out.at);
    }
}

// the run no more the run that goes, as a job of the tests ring
static void test_unwent_job(void *context)
{
    // Explicit cast reads the context as the run
    const CliTestRun *const run = (const CliTestRun *)context;
    s_going = (s_going == run) ? EMBED_NULL : s_going;
}

// the run's place given back, as a job of the tests ring
static void test_placed_free_job(void *context)
{
    // Explicit cast reads the context as the run
    const CliTestRun *const run = (const CliTestRun *)context;
    s_runs[run->place] = EMBED_NULL;
}

// a run ended once each of its threads did. That is its coverage reported, its processes waited for, and its counts and
// what it reports reported. Also its folder taken away, and its place given back
static void test_end(void *context)
{
    CliTestRun *const run = (CliTestRun *)context;
    // each process's reader and the reader of its errors are jobs of the jobs' ring of threads.c, waited on their
    // tickets
    for (unsigned int at = 0u; at < run->worker_count; at += 1u)
    {
        EMBED_CALL(thread_internal.job_waited, ThreadCtx, .thread = &run->workers[at].thread);
        EMBED_CALL(thread_internal.job_waited, ThreadCtx, .thread = &run->workers[at].error_thread);
    }
    // No caller waits for the terminator, and its report works in cells, and so the report takes a pass of the pool.
    // Where the pool closed, the process ends, and the run reports nothing
    PlatformPoolPass pass;
    if (!platform_pool_pass_entered(&pass))
    {
        return;
    }
    EMBED_CALL(cli_test_runs_run_text_internal.test_coverage_emit, CliTestRunsRunTextCtx, .run = run);
    for (unsigned int at = 0u; at < run->worker_count; at += 1u)
    {
        CliTestWorker *const worker = &run->workers[at];
        if (worker->spawned.process != 0ULL)
        {
            (void)EMBED_CALL(spawned_internal.spawn_wait, SpawnedCtx, .spawned = &worker->spawned);
            EMBED_CALL(spawned_internal.spawn_close, SpawnedCtx, .spawned = &worker->spawned);
        }
    }
    const int stopped = (EMBED_ATOMIC_LOAD(&s_cli_test_stopped) != 0u);
    tests_run(test_unwent_job, run);
    char done[CLI_TEST_MESSAGE_MAX_LEN + 512u];
    VerbaLinea out = {done, EMBED_SIZEOF(done), 0ULL};
    mmgr_line_put(&out, "{\"type\":\"done\",\"run\":");
    mmgr_line_decimal(&out, run->number, 1u);
    mmgr_line_put(&out, ",\"passed\":");
    mmgr_line_decimal(&out, run->passed, 1u);
    mmgr_line_put(&out, ",\"failed\":");
    mmgr_line_decimal(&out, run->failed, 1u);
    mmgr_line_put(&out, ",\"skipped\":");
    mmgr_line_decimal(&out, run->skipped, 1u);
    mmgr_line_put(&out, ",\"seconds\":");
    EMBED_CALL(json_tree_out_value.json_double, JsonTreeOutValueCfg, .out = &out,
               .value_f64 = (double)(clock_milliseconds() - run->started) / 1000.0);
    mmgr_line_put(&out, ",\"message\":");
    const char *const message = stopped ? command_line_message("test-runs.stopped") : run->message;
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = &out,
               .text_bytes = (const unsigned char *)message,
               .length = cellul.len(&(CatenaFinitaCfg){.src = message, .cap = POOL_BYTES}));
    mmgr_line_ch(&out, '}');
    EMBED_CALL(run->sink.emit, EachJsonSizeCfg, .context = run->sink.context, .json = out.out, .size = out.at);
    if (run->scratch[0] != '\0')
    {
        (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = run->scratch);
    }
    tests_run(test_placed_free_job, run);
    platform_pool_pass_left(&pass);
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_runs_wake);
}

// the run that goes taken and made none, as a job of the tests ring
static void test_stopped_job(void *context)
{
    // Explicit cast reads the context as where the run goes
    const CliTestRun **const run = (const CliTestRun **)context;
    *run = s_going;
    s_going = EMBED_NULL;
}

void cli_test_runs_stop(void)
{
    EMBED_ATOMIC_STORE(&s_cli_test_stopped, 1u);
    // the run that goes taken in a job, and its processes ended after it
    const CliTestRun *run = EMBED_NULL;
    tests_run(test_stopped_job, &run);
    for (unsigned int at = 0u; (run != EMBED_NULL) && (at < run->worker_count); at += 1u)
    {
        if (run->workers[at].spawned.process != 0ULL)
        {
            EMBED_CALL(cols_internal.spawn_kill, ColsCtx, .spawned_read = &run->workers[at].spawned);
        }
    }
}

// a run's record holds the wake that its workers wait on. Thus the records stay fixed outside the pool, one for each
// run place. There they punch no hole in the persistent tier
static CliTestRun s_places[CLI_TEST_RUNS];

// the first free place of the runs taken into `context`, CLI_TEST_RUNS where every place runs, as a job of the tests
// ring
static void test_placed_job(void *context)
{
    // Explicit cast reads the context as where the place goes
    unsigned int *const at = (unsigned int *)context;
    *at = 0u;
    while ((*at < CLI_TEST_RUNS) && (s_runs[*at] != EMBED_NULL))
    {
        *at += 1u;
    }
    if (*at < CLI_TEST_RUNS)
    {
        s_runs[*at] = &s_places[*at];
    }
}

// the run given the next number and made the run that goes, as a job of the tests ring
static void test_going_job(void *context)
{
    // Explicit cast reads the context as the run
    CliTestRun *const run = (CliTestRun *)context;
    s_last += 1ULL;
    run->number = s_last;
    s_going = run;
}

// a place for a run taken once one is free, the run a cell given back as it ends, made empty, its number the next. The
// run, or EMBED_NULL where no capacity for it remains
static CliTestRun *test_run_alloc(void)
{
    CliTestRun *run = EMBED_NULL;
    unsigned int at = CLI_TEST_RUNS;
    while (at == CLI_TEST_RUNS)
    {
        const unsigned int wake_seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_runs_wake);
        tests_run(test_placed_job, &at);
        if (at == CLI_TEST_RUNS)
        {
            EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &s_runs_wake, .seen = wake_seen);
        }
    }
    run = &s_places[at];
    run->place = at;
    tests_run(test_going_job, run);
    EMBED_ATOMIC_STORE(&s_cli_test_stopped, 0u);
    run->passed = 0ULL;
    run->failed = 0ULL;
    run->skipped = 0ULL;
    run->message[0] = '\0';
    run->worker_count = 0u;
    run->named_count = 0u;
    run->shares = 0u;
    run->used = 0ULL;
    run->seen_used = 0ULL;
    run->scratch[0] = '\0';
    memor.set(&(MemoriaCfg){.dst = run->seen_name, .val = 0, .bytes = EMBED_SIZEOF(run->seen_name)});
    return run;
}

// what is wrong with the given tests before a run starts, reported. 1 where nothing is, with the Python into `python`
// where the caller gives Python's tests. Also whether it has pytest, into `pytest`
EMBED_INLINE int test_check(const TestRunsCtx *args)
{
    const char *root = args->root;
    char *python = args->python;
    int *pytest = args->pytest;
    VerbaLinea *err_msg = args->err_msg;
    if (args->cover && (args->rust_count > 0u))
    {
        mmgr_line_put(err_msg, command_line_message("test-runs.coverage-recorded-python-s"));
        return 0;
    }
    char cargo[PATH_MAX_LEN];
    if ((args->rust_count > 0u) && !EMBED_CALL(executables_tool.program, ExecutablesToolCfg, .tool = "rust",
                                               .name = "cargo", .path = cargo, .err_msg = err_msg))
    {
        return 0;
    }
    python[0] = '\0';
    if ((args->python_count > 0u) && !EMBED_CALL(cli_test_runs.test_python, CliTestRunsCfg, .python = python))
    {
        mmgr_line_put(err_msg, command_line_message("test-runs.no-python-found-run"));
        return 0;
    }
    *pytest = (python[0] != '\0') && EMBED_CALL(cli_test_runs_python_internal.test_has_pytest, CliTestRunsPythonCtx,
                                                .python = python, .root = root);
    if (args->cover && !*pytest)
    {
        mmgr_line_put(err_msg, command_line_message("test-runs.coverage-recorded-run-pytest"));
        return 0;
    }
    return 1;
}

int cli_test_runs_start(const CliTestRunsRootCfg *args)
{
    const char *root = args->root;
    const char *const *supplied = args->supplied;
    unsigned int count = args->count;
    CliJsonSink sink = args->sink;
    unsigned long long *number = args->number;
    static const char *s_rust[CLI_TEST_NAMED];
    static const char *s_python[CLI_TEST_NAMED];
    // the run records each path relative to the tree, and a window with no tree passes none
    if (root == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("root.no-folder-open"));
        return 0;
    }
    cli_test_runs_stop();
    if (count == 0u)
    {
        mmgr_line_put(args->err_msg, command_line_message("test-runs.no-test-given-run"));
        return 0;
    }
    unsigned int rust_count = 0u;
    unsigned int python_count = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (EMBED_CALL(cli_cargo_tests_id.cargo_is_rust, CliCargoTestsIdCfg, .id = supplied[at]) &&
            (rust_count < CLI_TEST_NAMED))
        {
            s_rust[rust_count] = supplied[at];
            rust_count += 1u;
        }
        else if (!EMBED_CALL(cli_cargo_tests_id.cargo_is_rust, CliCargoTestsIdCfg, .id = supplied[at]) &&
                 (python_count < CLI_TEST_NAMED))
        {
            s_python[python_count] = supplied[at];
            python_count += 1u;
        }
    }
    char python[PATH_MAX_LEN];
    int pytest = 0;
    if (!EMBED_CALL(test_check, TestRunsCtx, .root = root, .python_count = python_count, .rust_count = rust_count,
                    .cover = args->cover, .python = python, .pytest = &pytest, .err_msg = args->err_msg))
    {
        return 0;
    }
    CliTestRun *const run = test_run_alloc();
    if (run == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("test-runs.not-enough-memory-run"));
        return 0;
    }
    run->sink = sink;
    memor.cpy(&(MemoriaCfg){
        .dst = run->root, .src = root, .bytes = cellul.len(&(CatenaFinitaCfg){.src = root, .cap = POOL_BYTES}) + 1u});
    for (unsigned int at = 0u; at < python_count; at += 1u)
    {
        run->supplied[at] = EMBED_CALL(
            cli_test_runs_run_text_internal.test_append, CliTestRunsRunTextCtx, .run = run, .text = s_python[at],
            .length = cellul.len(&(CatenaFinitaCfg){.src = s_python[at], .cap = POOL_BYTES}));
    }
    if (python_count > 0u)
    {
        EMBED_CALL(cli_test_runs_run_count_internal.test_shares, CliTestRunsRunCountCtx, .run = run,
                   .count = python_count, .max = args->parallel ? cli_cores_for_work() : 1u);
    }
    const unsigned int cargo_runs =
        (rust_count > 0u) ? EMBED_CALL(cli_cargo_tests_input_table.cargo_targets_free, CliCargoTestsInputCfg,
                                       .root = root, .supplied = s_rust, .count = rust_count)
                          : 0u;
    const char *const python_runner = pytest ? "pytest" : "unittest";
    char started[512];
    VerbaLinea out = {started, EMBED_SIZEOF(started), 0ULL};
    mmgr_line_put(&out, "{\"type\":\"started\",\"run\":");
    mmgr_line_decimal(&out, run->number, 1u);
    mmgr_line_put(&out, ",\"given\":");
    mmgr_line_decimal(&out, python_count + rust_count, 1u);
    mmgr_line_put(&out, ",\"workers\":");
    mmgr_line_decimal(&out, run->shares + cargo_runs, 1u);
    // the runners: the Python one, cargo test, or the two joined by the catalog
    char runner[ERR_MSG_MAX_LEN];
    VerbaLinea runner_line = {runner, EMBED_SIZEOF(runner), 0ULL};
    if ((run->shares > 0u) && (cargo_runs > 0u))
    {
        command_line_message_put(&(MessageCfg){.id = "test-runs.two-runners",
                                               .out = &runner_line,
                                               .names = (const char *const[]){"first", "second"},
                                               .values = (const char *const[]){python_runner, "cargo test"},
                                               .count = 2u});
    }
    else
    {
        mmgr_line_put(&runner_line, (run->shares == 0u) ? "cargo test" : python_runner);
    }
    mmgr_line_put(&out, ",\"runner\":");
    // Explicit cast reads the text as its bytes, the same width and sign as the quote reads
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = &out,
               .text_bytes = (const unsigned char *)runner, .length = mmgr_line_finish(&runner_line));
    mmgr_line_ch(&out, '}');
    EMBED_CALL(sink.emit, EachJsonSizeCfg, .context = sink.context, .json = out.out, .size = out.at);
    char temporary[PATH_MAX_LEN];
    char name[96];
    VerbaLinea name_line = {name, EMBED_SIZEOF(name), 0ULL};
    mmgr_line_put(&name_line, "orior-tests-");
    mmgr_line_decimal(&name_line, process_own(), 1u);
    mmgr_line_ch(&name_line, '-');
    mmgr_line_decimal(&name_line, EMBED_ATOMIC_ADD_64(&s_scratch, 1ULL), 1u);
    mmgr_line_finish(&name_line);
    EMBED_CALL(folder_internal.temp_folder, FolderCtx, .folder_out = temporary);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = temporary, .relative = name, .joined = run->scratch);
    run->started = clock_milliseconds();
    int going = EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = run->scratch);
    if (!going)
    {
        command_line_message_put(&(MessageCfg){.id = "test-runs.cannot-make",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"scratch"},
                                               .values = (const char *const[]){run->scratch},
                                               .count = 1u});
        run->scratch[0] = '\0';
    }
    going = going && ((rust_count == 0u) ||
                      EMBED_CALL(cli_test_runs_run_input_internal.cargo_workers_start, CliTestRunsRunInputCtx,
                                 .run = run, .supplied = s_rust, .count = rust_count, .err_msg = args->err_msg));
    going = going && ((python_count == 0u) ||
                      EMBED_CALL(cli_test_runs_run_internal.python_workers_start, CliTestRunsRunCtx, .run = run,
                                 .python = python, .pytest = pytest, .cover = args->cover, .err_msg = args->err_msg));
    // the call stops a run that could not start each of its processes, and it ends as one that stopped
    if (!going)
    {
        cli_test_runs_stop();
    }
    run->terminator = (Thread){test_end, run};
    if (!EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = &run->terminator))
    {
        test_end(run);
    }
    *number = run->number;
    return going;
}

// The lines that pytest and unittest print in their verbose reports as each test ends, read. Also a
// test's name as unittest and as pytest give it

typedef struct
{
    const char *text;
    unsigned long long length;
    const char *part;
} TestLinesCtx;

// whether `length` bytes from `start` of `text` contain `part`
EMBED_INLINE int python_contains(const TestLinesCtx *args)
{
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = args->part, .cap = POOL_BYTES});
    for (unsigned long long at = 0ULL; at + size <= args->length; at += 1ULL)
    {
        if (memor.cmp(&(MemoriaCfg){.src = args->text + at, .other = args->part, .bytes = size}) == 0)
        {
            return 1;
        }
    }
    return 0;
}

static int cli_test_pytest_line(const CliTestRunsSizeCtx *args)
{
    unsigned long long size = args->size;
    unsigned long long *id = args->id_u64s;
    unsigned long long *id_size = args->id_size;
    const char **outcome = args->outcome_pointer;
    static const char *const s_words[6] = {" PASSED", " FAILED", " ERROR", " SKIPPED", " XFAIL", " XPASS"};
    static const char *const s_outcomes[6] = {"passed", "failed", "failed", "skipped", "skipped", "passed"};
    while ((size > 0ULL) &&
           (cellul.chr(&(CatenaFinitaCfg){.src = " \t\r\n\f\v", .cap = POOL_BYTES, .byte = args->line[size - 1ULL]}) !=
            EMBED_NULL))
    {
        size -= 1ULL;
    }
    for (unsigned int word_text = 0u; word_text < 6u; word_text += 1u)
    {
        const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = s_words[word_text], .cap = POOL_BYTES});
        unsigned long long at = 0ULL;
        while ((at + length <= size) &&
               (memor.cmp(&(MemoriaCfg){.src = args->line + at, .other = s_words[word_text], .bytes = length}) != 0))
        {
            at += 1ULL;
        }
        if (at + length > size)
        {
            continue;
        }
        unsigned long long start = 0ULL;
        unsigned long long end = at;
        while ((start < end) && (cellul.chr(&(CatenaFinitaCfg){
                                     .src = " \t", .cap = POOL_BYTES, .byte = args->line[start]}) != EMBED_NULL))
        {
            start += 1ULL;
        }
        while ((end > start) && (cellul.chr(&(CatenaFinitaCfg){
                                     .src = " \t", .cap = POOL_BYTES, .byte = args->line[end - 1ULL]}) != EMBED_NULL))
        {
            end -= 1ULL;
        }
        const unsigned long long after = at + length;
        const int ends = (after == size) || (args->line[after] == ' ') || (args->line[after] == '[');
        if (EMBED_CALL(python_contains, TestLinesCtx, .text = args->line + start, .length = end - start,
                       .part = "::") &&
            !EMBED_CALL(python_contains, TestLinesCtx, .text = args->line + start, .length = end - start,
                        .part = " ") &&
            ends)
        {
            *id = start;
            *id_size = end - start;
            *outcome = s_outcomes[word_text];
            return 1;
        }
    }
    return 0;
}

static int cli_test_unittest_line(const CliTestRunsSizeLineCtx *args)
{
    const char **outcome = args->outcome_pointer;
    unsigned long long split = 0ULL;
    while ((split + 5ULL <= args->size) &&
           (memor.cmp(&(MemoriaCfg){.src = args->line + split, .other = " ... ", .bytes = 5u}) != 0))
    {
        split += 1ULL;
    }
    if (split + 5ULL > args->size)
    {
        return 0;
    }
    unsigned long long open = 0ULL;
    open = EMBED_CALL(text_at_size_first.to_pair, TextAtSizeFirstCfg, .text = args->line, .at = 0ULL, .size = split,
                      .first = ' ', .second = '(');
    if (open + 2ULL > split)
    {
        return 0;
    }
    const unsigned long long dotted_size =
        EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg, .text = args->line + open + 2ULL,
                   .at = split - open - 2ULL, .set = ")");
    unsigned long long tail = split + 5ULL;
    unsigned long long tail_size = args->size - tail;
    while ((tail_size > 0ULL) && (cellul.chr(&(CatenaFinitaCfg){
                                      .src = " \t\r\n", .cap = POOL_BYTES, .byte = args->line[tail]}) != EMBED_NULL))
    {
        tail += 1ULL;
        tail_size -= 1ULL;
    }
    while ((tail_size > 0ULL) &&
           (cellul.chr(&(CatenaFinitaCfg){
                .src = " \t\r\n", .cap = POOL_BYTES, .byte = args->line[tail + tail_size - 1ULL]}) != EMBED_NULL))
    {
        tail_size -= 1ULL;
    }
    const int ok =
        (tail_size == 2ULL) && (memor.cmp(&(MemoriaCfg){.src = args->line + tail, .other = "ok", .bytes = 2u}) == 0);
    const int failed = ((tail_size == 4ULL) &&
                        (memor.cmp(&(MemoriaCfg){.src = args->line + tail, .other = "FAIL", .bytes = 4u}) == 0)) ||
                       ((tail_size == 5ULL) &&
                        (memor.cmp(&(MemoriaCfg){.src = args->line + tail, .other = "ERROR", .bytes = 5u}) == 0));
    const int skipped =
        ((tail_size >= 7ULL) &&
         (memor.cmp(&(MemoriaCfg){.src = args->line + tail, .other = "skipped", .bytes = 7u}) == 0)) ||
        ((tail_size >= 16ULL) &&
         (memor.cmp(&(MemoriaCfg){.src = args->line + tail, .other = "expected failure", .bytes = 16u}) == 0));
    if (!ok && !failed && !skipped)
    {
        return 0;
    }
    if (ok)
    {
        *outcome = "passed";
    }
    else if (failed)
    {
        *outcome = "failed";
    }
    else
    {
        *outcome = "skipped";
    }
    return EMBED_CALL(cli_test_runs_length_internal.test_unittest_id, CliTestRunsLengthCtx,
                      .dotted = args->line + open + 2ULL, .length = dotted_size, .id_out = args->id_out,
                      .capacity = args->capacity);
}

static void cli_test_dot(const CliTestRunsCtx *args)
{
    char dotted[PATH_MAX_LEN * 2u];
    VerbaLinea line = {dotted, EMBED_SIZEOF(dotted), 0ULL};
    const char *const path =
        cellul.find(&(CatenaFinitaCfg){.src = args->id, .cap = POOL_BYTES, .other = "::", .other_cap = POOL_BYTES});
    unsigned long long module = (path != EMBED_NULL)
                                    ? (unsigned long long)(path - args->id)
                                    : cellul.len(&(CatenaFinitaCfg){.src = args->id, .cap = POOL_BYTES});
    while ((module >= 3ULL) &&
           (memor.cmp(&(MemoriaCfg){.src = args->id + module - 3ULL, .other = ".py", .bytes = 3u}) == 0))
    {
        module -= 3ULL;
    }
    for (unsigned long long at = 0ULL; at < module; at += 1ULL)
    {
        mmgr_line_ch(&line, ((args->id[at] == '/') || (args->id[at] == '\\')) ? '.' : args->id[at]);
    }
    for (const char *rest = path; rest != EMBED_NULL;)
    {
        rest += 2;
        const char *const next =
            cellul.find(&(CatenaFinitaCfg){.src = rest, .cap = POOL_BYTES, .other = "::", .other_cap = POOL_BYTES});
        mmgr_line_ch(&line, '.');
        mmgr_line_put_n(&line, rest,
                        (next != EMBED_NULL) ? (unsigned long long)(next - rest)
                                             : cellul.len(&(CatenaFinitaCfg){.src = rest, .cap = POOL_BYTES}));
        rest = next;
    }
    mmgr_line_finish(&line);
    EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = args->words,
               .word_text = dotted);
}

static int cli_test_unittest_id(const CliTestRunsLengthCtx *args)
{
    // the last part that starts with a capital is the class: the parts before it the module, those after it the name
    unsigned long long class_start = args->length;
    unsigned long long class_end = args->length;
    unsigned long long part = 0ULL;
    unsigned int parts = 0u;
    unsigned int class_part = 0u;
    int has_class = 0;
    while (part <= args->length)
    {
        const char *const dot =
            memor.chr(&(MemoriaCfg){.src = args->dotted + part, .val = '.', .bytes = args->length - part});
        const unsigned long long end = (dot != EMBED_NULL) ? (unsigned long long)(dot - args->dotted) : args->length;
        // Explicit cast reads the byte as its code point
        if ((end > part) && ascii.in(&(AsciiCfg){.type = MMGR_ASCII_UPPER, .byte = (embed_u8)args->dotted[part]}))
        {
            class_start = part;
            class_end = end;
            class_part = parts;
            has_class = 1;
        }
        parts += 1u;
        part = end + 1ULL;
    }
    if (!has_class || (class_part == 0u) || (class_part + 1u >= parts))
    {
        return 0;
    }
    VerbaLinea line = {args->id_out, args->capacity, 0ULL};
    for (unsigned long long at = 0ULL; at + 1ULL < class_start; at += 1ULL)
    {
        mmgr_line_ch(&line, (args->dotted[at] == '.') ? '/' : args->dotted[at]);
    }
    mmgr_line_put(&line, ".py::");
    mmgr_line_put_n(&line, args->dotted + class_start, class_end - class_start);
    mmgr_line_put(&line, "::");
    mmgr_line_put_n(&line, args->dotted + class_end + 1ULL, args->length - class_end - 1ULL);
    return mmgr_line_finish(&line) != 0ULL;
}

// What a process of a run writes. The call reads its output line by line as it comes, and stores each line
// in its output file. It reads its errors whole into its errors file, on a thread of their own

typedef struct
{
    CliTestWorker *worker;
    int fresh;
    void (*line)(const CliWorkerTextSizeCfg *args);
    int *fresh_pointer;
} TestReadCtx;

// the output read and not yet written, added to the process's output file. The first write makes the file anew
EMBED_INLINE void read_batch_write(const TestReadCtx *args)
{
    int fresh = args->fresh;
    (void)EMBED_CALL(path_bytes_internal.file_append, PathBytesCtx, .path = args->worker->seen,
                     .bytes = args->worker->batch, .size = args->worker->batch_size, .fresh = fresh);
    args->worker->batch_size = 0ULL;
}

// a line ended: passed on, and stored, with "\n" after it, in the output; a "\r" before its end taken off
EMBED_INLINE void read_line_on_end(const TestReadCtx *args)
{
    int *fresh = args->fresh_pointer;
    unsigned long long size = args->worker->line_size;
    size -= ((size > 0ULL) && (args->worker->line[size - 1ULL] == '\r')) ? 1ULL : 0ULL;
    EMBED_CALL(args->line, CliWorkerTextSizeCfg, .worker = args->worker, .text = args->worker->line, .size = size);
    if (args->worker->batch_size + size + 1ULL > EMBED_SIZEOF(args->worker->batch))
    {
        EMBED_CALL(read_batch_write, TestReadCtx, .worker = args->worker, .fresh = *fresh);
        *fresh = 0;
    }
    if (size + 1ULL <= EMBED_SIZEOF(args->worker->batch))
    {
        memor.cpy(&(MemoriaCfg){
            .dst = args->worker->batch + args->worker->batch_size, .src = args->worker->line, .bytes = size});
        args->worker->batch[args->worker->batch_size + size] = '\n';
        args->worker->batch_size += size + 1ULL;
    }
    args->worker->line_size = 0ULL;
}

static void cli_test_lines_read(const CliTestRunsWorkerLineCtx *args)
{
    CliTestWorker *worker = args->worker;
    void (*line)(const CliWorkerTextSizeCfg *) = args->line_callback;
    char piece[4096];
    int fresh = 1;
    int stopped = 0;
    worker->line_size = 0ULL;
    worker->batch_size = 0ULL;
    // The read blocks while the process runs, onto the reader's own stack with no pass of the pool. The work on each
    // piece takes a pass. Where the pool closed, the process ends, and the reader touches no cell again
    PlatformPoolPass pass;
    while (!stopped)
    {
        const unsigned long long count =
            EMBED_CALL(capacity_pipe_handle_internal.spawn_read, CapacityPipeHandleCtx,
                       .pipe_handle = worker->spawned.out, .piece = piece, .capacity = EMBED_SIZEOF(piece));
        if (count == 0ULL)
        {
            break;
        }
        if (!platform_pool_pass_entered(&pass))
        {
            return;
        }
        unsigned long long at = 0ULL;
        while ((at < count) && !stopped)
        {
            // the call passes on a line longer than the capacity in pieces of the capacity's length
            const int ends = (piece[at] == '\n') || (worker->line_size == EMBED_SIZEOF(worker->line));
            stopped = ends ? cli_test_stop() : stopped;
            if (ends && !stopped)
            {
                EMBED_CALL(read_line_on_end, TestReadCtx, .worker = worker, .line = line, .fresh_pointer = &fresh);
            }
            if ((piece[at] != '\n') && !stopped)
            {
                worker->line[worker->line_size] = piece[at];
                worker->line_size += 1ULL;
            }
            at += 1ULL;
        }
        platform_pool_pass_left(&pass);
    }
    if (!platform_pool_pass_entered(&pass))
    {
        return;
    }
    if ((worker->line_size > 0ULL) && !stopped && !cli_test_stop())
    {
        EMBED_CALL(read_line_on_end, TestReadCtx, .worker = worker, .line = line, .fresh_pointer = &fresh);
    }
    EMBED_CALL(read_batch_write, TestReadCtx, .worker = worker, .fresh = fresh);
    platform_pool_pass_left(&pass);
}

// A process's errors read whole into its errors file, then its count of the run's threads let go. The read blocks
// while the process runs, onto the reader's own stack with no pass of the pool. The write of each piece takes a pass.
// Where the pool closed, the process ends, and the reader writes nothing again
static void read_errors(void *context)
{
    const CliTestWorker *const worker = (const CliTestWorker *)context;
    char piece[4096];
    int fresh = 1;
    PlatformPoolPass pass;
    for (;;)
    {
        const unsigned long long count =
            EMBED_CALL(capacity_pipe_handle_internal.spawn_read, CapacityPipeHandleCtx,
                       .pipe_handle = worker->spawned.err, .piece = piece, .capacity = EMBED_SIZEOF(piece));
        if (count == 0ULL)
        {
            break;
        }
        if (!platform_pool_pass_entered(&pass))
        {
            return;
        }
        (void)EMBED_CALL(path_bytes_internal.file_append, PathBytesCtx, .path = worker->errors, .bytes = piece,
                         .size = count, .fresh = fresh);
        platform_pool_pass_left(&pass);
        fresh = 0;
    }
    if (!platform_pool_pass_entered(&pass))
    {
        return;
    }
    if (fresh)
    {
        (void)EMBED_CALL(path_bytes_internal.file_append, PathBytesCtx, .path = worker->errors, .bytes = "",
                         .size = 0ULL, .fresh = 1);
    }
    platform_pool_pass_left(&pass);
}

static void cli_test_errors_start(const CliTestRunsWorkerLineCtx *args)
{
    args->worker->error_thread = (Thread){read_errors, args->worker};
    if (!EMBED_CALL(thread_internal.job_start, ThreadCtx, .thread = &args->worker->error_thread))
    {
        read_errors(args->worker);
    }
}

static void cli_test_errors_wait(const CliTestRunsWorkerLineCtx *args)
{
    // A reader that ran here has a released ticket, and the wait returns at once
    EMBED_CALL(thread_internal.job_waited, ThreadCtx, .thread = &args->worker->error_thread);
}

static const char *cli_test_file_read(const CliTestRunsPathCtx *args)
{
    unsigned long long *size = args->size_pointer;
    *size = 0ULL;
    const unsigned char *const bytes = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = args->path,
                                                  .size_pointer = size, .owner = g_tests_owner);
    if ((bytes != EMBED_NULL) &&
        !EMBED_CALL(json_tree_size.utf8_valid, JsonTreeSizeCfg, .bytes = (const char *)bytes, .size = *size))
    {
        g_platform_guard->buf_release((void *)(embed_word)bytes, g_tests_owner);
        *size = 0ULL;
        return EMBED_NULL;
    }
    return (const char *)bytes;
}

static void cli_test_file_let_go(const CliTestRunsTextWorkerCtx *args)
{
    g_platform_guard->buf_release((void *)(embed_word)((const unsigned char *)args->text), g_tests_owner);
}

// What a Python process reports of its tests, read. That is pytest's report in JUnit's form, each test
// with how long it took. Also a failure's and a skip's message, and the line that its traceback last names. Last, the
// reading of a report's text that both forms share

// the max attributes a tag of the report contains, and the max bytes their values and a failure's text take
#define CLI_REPORT_ATTRIBUTES 32u
// The attributes of a tag: each name's start and size in the report, and its value, with its entities read, in the
// values. That is a cell of `capacity` bytes, taken larger as the call reads a longer tag, and given back with the
// report
typedef struct
{
    const char *name[CLI_REPORT_ATTRIBUTES];
    unsigned long long name_size[CLI_REPORT_ATTRIBUTES];
    unsigned long long value[CLI_REPORT_ATTRIBUTES];
    unsigned int count;
    char *values;
    unsigned long long capacity;
    unsigned long long used;
} CliReportTag;
#define CLI_REPORT_VALUES (1u << 18u)
#define CLI_REPORT_TEXT (1u << 22u)

static CliReportTag s_case;
static CliReportTag s_tag;

typedef struct
{
    const char *text;
    unsigned long long length;
    VerbaLinea *out;
    CliReportTag *tag;
    const CliReportTag *tag_read;
    const char *name;
    unsigned long long size;
    const char *required;
    long long *line;
    CliTestWorker *worker;
    const char *open;
    unsigned long long open_size;
    const char *body;
    unsigned long long body_size;
    const char *classname;
    char *required_out;
    char *id_out;
    const char *id;
    unsigned long long at;
    unsigned int type;
    long long own_line;
    double seconds;
} TestReportsCtx;

// the tags a case's outcome other than a pass is in, and the outcome each reports
static const char *const s_tags[3] = {"<failure", "<error", "<skipped"};
static const char *const s_outcomes[3] = {"failed", "failed", "skipped"};
// `length` bytes of an XML text with their entities read written into `out`
EMBED_INLINE void report_unescaped(const TestReportsCtx *args)
{
    static const char *const s_entities[7] = {"&#10;", "&#13;", "&quot;", "&apos;", "&lt;", "&gt;", "&amp;"};
    static const char s_characters[7] = {'\n', '\r', '"', '\'', '<', '>', '&'};
    unsigned long long at = 0ULL;
    while (at < args->length)
    {
        int read = 0;
        for (unsigned int entity = 0u; !read && (args->text[at] == '&') && (entity < 7u); entity += 1u)
        {
            const unsigned long long size =
                cellul.len(&(CatenaFinitaCfg){.src = s_entities[entity], .cap = POOL_BYTES});
            if ((at + size <= args->length) &&
                (memor.cmp(&(MemoriaCfg){.src = args->text + at, .other = s_entities[entity], .bytes = size}) == 0))
            {
                mmgr_line_ch(args->out, s_characters[entity]);
                at += size;
                read = 1;
            }
        }
        if (!read)
        {
            mmgr_line_ch(args->out, args->text[at]);
            at += 1ULL;
        }
    }
}

static unsigned long long cli_report_find(const CliTestRunsTextLengthNeedleCtx *args)
{
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = args->needle, .cap = POOL_BYTES});
    for (unsigned long long at = 0ULL; at + size <= args->length; at += 1ULL)
    {
        if (memor.cmp(&(MemoriaCfg){.src = args->text + at, .other = args->needle, .bytes = size}) == 0)
        {
            return at;
        }
    }
    return args->length;
}

// the attributes of an XML tag's text, `<name a="1" b="2">`, read into `tag`
static void report_attributes(const TestReportsCtx *args)
{
    const char *text = args->text;
    unsigned long long length = args->length;
    args->tag->count = 0u;
    args->tag->used = 0ULL;
    // each value takes its characters, an entity read to one, and a terminator for the `="` and `"` about it. Thus the
    // values fit in the bytes of the tag's text and one more
    const unsigned long long capacity = (length < CLI_REPORT_VALUES) ? (length + 1ULL) : CLI_REPORT_VALUES;
    if (args->tag->capacity < capacity)
    {
        g_platform_guard->buf_release(args->tag->values, g_test_report_owner);
        args->tag->values = g_platform_guard->temporary_buf_alloc(capacity, g_test_report_owner);
        args->tag->capacity = (args->tag->values != EMBED_NULL) ? capacity : 0ULL;
    }
    if (args->tag->values == EMBED_NULL)
    {
        return;
    }
    unsigned long long at = 0ULL;
    for (;;)
    {
        const unsigned long long equal =
            at + EMBED_CALL(cli_test_runs_text_length_needle_internal.report_find, CliTestRunsTextLengthNeedleCtx,
                            .text = text + at, .length = length - at, .needle = "=\"");
        if (equal >= length)
        {
            return;
        }
        const unsigned long long from = equal + 2ULL;
        const unsigned long long size =
            EMBED_CALL(cli_test_runs_text_length_needle_internal.report_find, CliTestRunsTextLengthNeedleCtx,
                       .text = text + from, .length = length - from, .needle = "\"");
        if (from + size >= length)
        {
            return;
        }
        unsigned long long name = equal;
        while ((name > at) && (cellul.chr(&(CatenaFinitaCfg){
                                   .src = " \t\r\n", .cap = POOL_BYTES, .byte = text[name - 1ULL]}) == EMBED_NULL))
        {
            name -= 1ULL;
        }
        VerbaLinea value = {args->tag->values + args->tag->used, args->tag->capacity - args->tag->used, 0ULL};
        EMBED_CALL(report_unescaped, TestReportsCtx, .text = text + from, .length = size, .out = &value);
        // a name given again takes the later value, as a map's insert does
        unsigned int index = 0u;
        while ((index < args->tag->count) &&
               !((args->tag->name_size[index] == equal - name) &&
                 (memor.cmp(
                      &(MemoriaCfg){.src = args->tag->name[index], .other = text + name, .bytes = equal - name}) == 0)))
        {
            index += 1u;
        }
        if ((mmgr_line_finish(&value) != 0ULL) && (index < CLI_REPORT_ATTRIBUTES))
        {
            args->tag->name[index] = text + name;
            args->tag->name_size[index] = equal - name;
            args->tag->value[index] = args->tag->used;
            args->tag->used += value.at + 1ULL;
            args->tag->count += (index == args->tag->count) ? 1u : 0u;
        }
        at = from + size + 1ULL;
    }
}

// the value of the attribute `name` of a tag, EMBED_NULL where it has none
EMBED_INLINE const char *report_attribute(const TestReportsCtx *args)
{
    for (unsigned int at = 0u; at < args->tag_read->count; at += 1u)
    {
        if ((args->tag_read->name_size[at] == cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = POOL_BYTES})) &&
            (memor.cmp(&(MemoriaCfg){
                 .src = args->tag_read->name[at], .other = args->name, .bytes = args->tag_read->name_size[at]}) == 0))
        {
            return args->tag_read->values + args->tag_read->value[at];
        }
    }
    return EMBED_NULL;
}

static int cli_report_count(const CliTestRunsTextLengthCtx *args)
{
    unsigned long long length = args->length;
    long long *value = args->value;
    unsigned long long start = 0ULL;
    while ((start < length) && (cellul.chr(&(CatenaFinitaCfg){
                                    .src = " \t\r\n", .cap = POOL_BYTES, .byte = args->text[start]}) != EMBED_NULL))
    {
        start += 1ULL;
    }
    while ((length > start) &&
           (cellul.chr(&(CatenaFinitaCfg){.src = " \t\r\n", .cap = POOL_BYTES, .byte = args->text[length - 1ULL]}) !=
            EMBED_NULL))
    {
        length -= 1ULL;
    }
    start += ((start < length) && (args->text[start] == '+')) ? 1ULL : 0ULL;
    unsigned long long sum = 0ULL;
    for (unsigned long long at = start; at < length; at += 1ULL)
    {
        // Explicit cast reads the byte as its code point
        if (!(ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)args->text[at]})) || (sum > 429496729ULL))
        {
            return 0;
        }
        sum = (sum * 10ULL) + (unsigned long long)(args->text[at] - '0');
    }
    *value = (long long)sum;
    return (start < length) && (sum <= 4294967295ULL);
}

static int cli_report_ends_with(const CliTestRunsLengthPathCtx *args)
{
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = args->required, .cap = POOL_BYTES});
    if (args->length < size)
    {
        return 0;
    }
    for (unsigned long long at = 0ULL; at < size; at += 1ULL)
    {
        const char character = args->path[args->length - size + at];
        if (((character == '\\') ? '/' : character) != args->required[at])
        {
            return 0;
        }
    }
    return 1;
}

static int cli_report_line(const CliTestRunsTextSizeCtx *args)
{
    unsigned long long *at = args->at;
    unsigned long long *start = args->start;
    unsigned long long *end = args->end;
    if (*at >= args->size)
    {
        return 0;
    }
    *start = *at;
    const TextLine bounds =
        EMBED_CALL(platform_text_at.line_at, TextAtCfg, .text = args->text, .at = *at, .size = args->size);
    *end = bounds.stop;
    *at = bounds.next;
    *end -= bounds.stop - bounds.cut;
    return 1;
}

// the line of `required` a traceback in pytest's form last names, `path:line: ...`, from 0, into `line`: 1, or 0 where
// it names none
EMBED_INLINE int report_traceback_line(const TestReportsCtx *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    const char *required = args->required;
    long long *line = args->line;
    int found = 0;
    unsigned long long at = 0ULL;
    unsigned long long start = 0ULL;
    unsigned long long end = 0ULL;
    while (EMBED_CALL(cli_test_runs_text_size_internal.report_line, CliTestRunsTextSizeCtx, .text = text, .size = size,
                      .at = &at, .start = &start, .end = &end))
    {
        const unsigned long long place =
            start + EMBED_CALL(cli_test_runs_text_length_needle_internal.report_find, CliTestRunsTextLengthNeedleCtx,
                               .text = text + start, .length = end - start, .needle = ": ");
        if (place >= end)
        {
            continue;
        }
        unsigned long long colon = place;
        colon = (start + EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = text + start,
                                    .at = colon - start, .set = ":"));
        long long number = 0LL;
        if ((colon > start) &&
            EMBED_CALL(cli_test_runs_length_path_internal.report_ends_with, CliTestRunsLengthPathCtx,
                       .path = text + start, .length = colon - 1ULL - start, .required = required) &&
            EMBED_CALL(cli_test_runs_text_length_internal.report_count, CliTestRunsTextLengthCtx, .text = text + colon,
                       .length = place - colon, .value = &number))
        {
            *line = (number > 0LL) ? number - 1LL : 0LL;
            found = 1;
        }
    }
    return found;
}

static int cli_report_last_line(const CliTestRunsTextCtx *args)
{
    unsigned long long *last = args->last;
    unsigned long long *last_size = args->last_size;
    int found = 0;
    unsigned long long at = 0ULL;
    unsigned long long start = 0ULL;
    unsigned long long end = 0ULL;
    while (EMBED_CALL(cli_test_runs_text_size_internal.report_line, CliTestRunsTextSizeCtx, .text = args->text,
                      .size = args->size, .at = &at, .start = &start, .end = &end))
    {
        const int rule = args->skip_rules && (end - start >= 3ULL) &&
                         (memor.cmp(&(MemoriaCfg){.src = args->text + start, .other = "---", .bytes = 3u}) == 0);
        while ((start < end) &&
               (cellul.chr(&(CatenaFinitaCfg){.src = " \t\r\n\f\v", .cap = POOL_BYTES, .byte = args->text[start]}) !=
                EMBED_NULL))
        {
            start += 1ULL;
        }
        while ((end > start) &&
               (cellul.chr(&(CatenaFinitaCfg){
                    .src = " \t\r\n\f\v", .cap = POOL_BYTES, .byte = args->text[end - 1ULL]}) != EMBED_NULL))
        {
            end -= 1ULL;
        }
        if ((end > start) && !rule)
        {
            *last = start;
            *last_size = end - start;
            found = 1;
        }
    }
    return found;
}

// the test's file, `text`, with its separators as slashes, into `required_out`, sized for PATH_MAX_LEN. Also its id
// into `id_out`, sized for twice that. The id is the file, then its class past the module that the file makes, each dot
// as `::`, where `classname` names one. Then its `name`, with `::` between them
EMBED_INLINE void report_case_named(const TestReportsCtx *args)
{
    const char *const file = args->text;
    const char *const name = args->name;
    const char *const classname = args->classname;
    char *const required = args->required_out;
    char module[PATH_MAX_LEN];
    VerbaLinea requested_line = {required, PATH_MAX_LEN, 0ULL};
    VerbaLinea module_line = {module, EMBED_SIZEOF(module), 0ULL};
    embed_word file_size = cellul.len(&(CatenaFinitaCfg){.src = file, .cap = POOL_BYTES});
    for (embed_word at = 0u; at < file_size; at += 1u)
    {
        mmgr_line_ch(&requested_line, (file[at] == '\\') ? '/' : file[at]);
    }
    mmgr_line_finish(&requested_line);
    while ((file_size >= 3u) &&
           (memor.cmp(&(MemoriaCfg){.src = file + file_size - 3u, .other = ".py", .bytes = 3u}) == 0))
    {
        file_size -= 3u;
    }
    for (embed_word at = 0u; at < file_size; at += 1u)
    {
        mmgr_line_ch(&module_line, ((file[at] == '/') || (file[at] == '\\')) ? '.' : file[at]);
    }
    mmgr_line_finish(&module_line);
    const char *class_name = ((classname != EMBED_NULL) &&
                              EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = classname, .other_pointer = module,
                                         .size = cellul.len(&(CatenaFinitaCfg){.src = module, .cap = POOL_BYTES})))
                                 ? classname + cellul.len(&(CatenaFinitaCfg){.src = module, .cap = POOL_BYTES})
                                 : EMBED_NULL;
    if (class_name != EMBED_NULL)
    {
        class_name +=
            EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = class_name, .at = 0ULL,
                       .size = cellul.len(&(CatenaFinitaCfg){.src = class_name, .cap = POOL_BYTES}), .set = ".");
    }
    VerbaLinea id_line = {args->id_out, PATH_MAX_LEN * 2u, 0ULL};
    mmgr_line_put(&id_line, required);
    mmgr_line_put(&id_line, "::");
    const char *const class_part = (class_name != EMBED_NULL) ? class_name : "";
    EMBED_CALL(text_set_table.append_replace, TextSetCfg, .out = &id_line, .text = class_part, .set = ".",
               .with = "::");
    mmgr_line_put(&id_line, (class_part[0] != '\0') ? "::" : "");
    mmgr_line_put(&id_line, (name != EMBED_NULL) ? name : "");
    mmgr_line_finish(&id_line);
}

// the outcome `type` of s_outcomes, reported by `worker` for the test `id`, with its tag at `at` of the `body_size`
// bytes of `body`. That is the message that the tag gives, else the last line of its text. Also the line that the
// traceback gives in the test's file `required`, else `own_line`, and its `seconds`
EMBED_INLINE void report_outcome_emit(const TestReportsCtx *args)
{
    const unsigned long long at = args->at;
    const unsigned long long tag_end =
        at + EMBED_CALL(cli_test_runs_text_length_needle_internal.report_find, CliTestRunsTextLengthNeedleCtx,
                        .text = args->body + at, .length = args->body_size - at, .needle = ">");
    EMBED_CALL(report_attributes, TestReportsCtx, .text = args->body + at, .length = tag_end - at, .tag = &s_tag);
    const unsigned long long text_end =
        (tag_end < args->body_size) ? tag_end + EMBED_CALL(cli_test_runs_text_length_needle_internal.report_find,
                                                           CliTestRunsTextLengthNeedleCtx, .text = args->body + tag_end,
                                                           .length = args->body_size - tag_end, .needle = "</")
                                    : args->body_size;
    const unsigned long long text_start = (tag_end + 1ULL < text_end) ? tag_end + 1ULL : text_end;
    // the read text takes no more bytes than the bytes that it came in, with an entity read to one character
    const unsigned long long text_capacity =
        ((text_end - text_start) < CLI_REPORT_TEXT) ? ((text_end - text_start) + 1ULL) : CLI_REPORT_TEXT;
    char *const text_cell = g_platform_guard->temporary_buf_alloc(text_capacity, g_test_report_owner);
    char refused[1] = {'\0'};
    VerbaLinea text = (text_cell != EMBED_NULL) ? (VerbaLinea){text_cell, text_capacity, 0ULL}
                                                : (VerbaLinea){refused, EMBED_SIZEOF(refused), 0ULL};
    EMBED_CALL(report_unescaped, TestReportsCtx, .text = args->body + text_start, .length = text_end - text_start,
               .out = &text);
    long long line = args->own_line;
    if (!EMBED_CALL(report_traceback_line, TestReportsCtx, .text = text.out, .size = text.at,
                    .required = args->required, .line = &line))
    {
        line = args->own_line;
    }
    const char *const message = EMBED_CALL(report_attribute, TestReportsCtx, .tag_read = &s_tag, .name = "message");
    unsigned long long last = 0ULL;
    unsigned long long last_size = 0ULL;
    const int supplied = (message != EMBED_NULL) && (message[0] != '\0');
    const int found =
        !supplied && EMBED_CALL(cli_test_runs_text_internal.report_last_line, CliTestRunsTextCtx, .text = text.out,
                                .size = text.at, .skip_rules = 0, .last = &last, .last_size = &last_size);
    const char *const found_text = found ? text.out + last : "";
    const unsigned long long found_size = found ? last_size : 0ULL;
    EMBED_CALL(cli_test_runs_outcome_internal.test_result_emit, CliTestRunsOutcomeCtx, .worker = args->worker,
               .id = args->id, .outcome = s_outcomes[args->type], .message = supplied ? message : found_text,
               .message_size =
                   supplied ? cellul.len(&(CatenaFinitaCfg){.src = message, .cap = POOL_BYTES}) : found_size,
               .file = args->required, .line_i64 = line, .seconds = args->seconds);
    g_platform_guard->buf_release(text_cell, g_test_report_owner);
}

// one test case of the report, reported: its outcome, and the message and line of a failure, an error or a skip. Also
// how long it took. The call reports a test that passed for how long it took
EMBED_INLINE void report_case_emit(const TestReportsCtx *args)
{
    CliTestWorker *worker = args->worker;
    EMBED_CALL(report_attributes, TestReportsCtx, .text = args->open, .length = args->open_size, .tag = &s_case);
    const char *const file = EMBED_CALL(report_attribute, TestReportsCtx, .tag_read = &s_case, .name = "file");
    if (file == EMBED_NULL)
    {
        return;
    }
    char required[PATH_MAX_LEN];
    char id[PATH_MAX_LEN * 2u];
    EMBED_CALL(report_case_named, TestReportsCtx, .text = file,
               .name = EMBED_CALL(report_attribute, TestReportsCtx, .tag_read = &s_case, .name = "name"),
               .classname = EMBED_CALL(report_attribute, TestReportsCtx, .tag_read = &s_case, .name = "classname"),
               .required_out = required, .id_out = id);
    const char *const time = EMBED_CALL(report_attribute, TestReportsCtx, .tag_read = &s_case, .name = "time");
    const char *ended = EMBED_NULL;
    const double seconds = (time != EMBED_NULL) ? cellul.to_double(&(TransfiguroCfg){.src = time, .end = &ended}) : 0.0;
    long long own_line = -1LL;
    const char *const line_text = EMBED_CALL(report_attribute, TestReportsCtx, .tag_read = &s_case, .name = "line");
    if ((line_text == EMBED_NULL) ||
        !EMBED_CALL(cli_test_runs_text_length_internal.report_count, CliTestRunsTextLengthCtx, .text = line_text,
                    .length = cellul.len(&(CatenaFinitaCfg){.src = line_text, .cap = POOL_BYTES}), .value = &own_line))
    {
        own_line = -1LL;
    }
    const double reserved = ((ended != EMBED_NULL) && (*ended == '\0') && (ended != time)) ? seconds : 0.0;
    for (unsigned int tag = 0u; tag < 3u; tag += 1u)
    {
        const unsigned long long at =
            EMBED_CALL(cli_test_runs_text_length_needle_internal.report_find, CliTestRunsTextLengthNeedleCtx,
                       .text = args->body, .length = args->body_size, .needle = s_tags[tag]);
        if (at < args->body_size)
        {
            EMBED_CALL(report_outcome_emit, TestReportsCtx, .worker = worker, .id = id, .required = required,
                       .body = args->body, .body_size = args->body_size, .at = at, .type = tag, .own_line = own_line,
                       .seconds = reserved);
            return;
        }
    }
    EMBED_CALL(cli_test_runs_outcome_internal.test_result_emit, CliTestRunsOutcomeCtx, .worker = worker, .id = id,
               .outcome = "passed", .message = "", .message_size = 0ULL, .file = required, .line_i64 = own_line,
               .seconds = reserved);
}

static void cli_test_report_emit(const CliTestRunsWorkerCtx *args)
{
    unsigned long long rest = 0ULL;
    for (;;)
    {
        const unsigned long long start =
            rest + EMBED_CALL(cli_test_runs_text_length_needle_internal.report_find, CliTestRunsTextLengthNeedleCtx,
                              .text = args->xml + rest, .length = args->size - rest, .needle = "<testcase ");
        if (start >= args->size)
        {
            break;
        }
        const char *const at = args->xml + start;
        const unsigned long long length = args->size - start;
        const unsigned long long open_end =
            EMBED_CALL(cli_test_runs_text_length_needle_internal.report_find, CliTestRunsTextLengthNeedleCtx,
                       .text = at, .length = length, .needle = ">");
        const int lone = (open_end > 0ULL) && (open_end <= length) && (at[open_end - 1ULL] == '/');
        // a lone tag closes at its own end; any other where its closing tag ends, or at the text's end without one
        const unsigned long long closing =
            lone ? 0ULL
                 : EMBED_CALL(cli_test_runs_text_length_needle_internal.report_find, CliTestRunsTextLengthNeedleCtx,
                              .text = at, .length = length, .needle = "</testcase>");
        unsigned long long close;
        if (lone)
        {
            close = open_end + 1ULL;
        }
        else if (closing < length)
        {
            close = closing + 11ULL;
        }
        else
        {
            close = length;
        }
        const unsigned long long body = (open_end < close) ? open_end : close;
        EMBED_CALL(report_case_emit, TestReportsCtx, .worker = args->worker, .open = at, .open_size = open_end,
                   .body = at + body, .body_size = close - body);
        rest = start + ((close < length) ? close : length);
    }
    g_platform_guard->buf_release(s_case.values, g_test_report_owner);
    g_platform_guard->buf_release(s_tag.values, g_test_report_owner);
    s_case = (CliReportTag){0};
    s_tag = (CliReportTag){0};
}

// Unittest's report of its failures read, each with its last line and the line of its file its
// traceback last names

typedef struct
{
    CliTestWorker *worker;
    const char *block;
    unsigned long long size;
} TestUnittestReportCtx;

// one failure of unittest's report, reported: its name as pytest gives it, and the last line of its traceback. Also the
// line of its file that the traceback last names. The rule under its head and the rule after it are the bounds of the
// traceback
EMBED_INLINE void report_failure_emit(const TestUnittestReportCtx *args)
{
    CliTestWorker *worker = args->worker;
    unsigned long long size = args->size;
    unsigned long long at = 0ULL;
    unsigned long long start = 0ULL;
    unsigned long long end = 0ULL;
    (void)EMBED_CALL(cli_test_runs_text_size_internal.report_line, CliTestRunsTextSizeCtx, .text = args->block,
                     .size = size, .at = &at, .start = &start, .end = &end);
    const unsigned long long open =
        EMBED_CALL(cli_test_runs_text_length_needle_internal.report_find, CliTestRunsTextLengthNeedleCtx,
                   .text = args->block, .length = end, .needle = " (");
    if (open >= end)
    {
        return;
    }
    unsigned long long dotted_end = end;
    if (dotted_end > (open + 2ULL))
    {
        dotted_end =
            (open + 2ULL) + EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg,
                                       .text = args->block + open + 2ULL, .at = dotted_end - (open + 2ULL), .set = ")");
    }
    char id[PATH_MAX_LEN * 2u];
    if (!EMBED_CALL(cli_test_runs_length_internal.test_unittest_id, CliTestRunsLengthCtx,
                    .dotted = args->block + open + 2ULL, .length = dotted_end - open - 2ULL, .id_out = id,
                    .capacity = EMBED_SIZEOF(id)))
    {
        return;
    }
    char required[PATH_MAX_LEN];
    const char *const path =
        cellul.find(&(CatenaFinitaCfg){.src = id, .cap = POOL_BYTES, .other = "::", .other_cap = POOL_BYTES});
    // The id's file is its part before "::", and the id holds twice the room of a path. A file past that room names
    // none of the tree, and the failure goes out with no place
    const embed_word part = (path != EMBED_NULL) ? (embed_word)(path - id)
                                                 : cellul.len(&(CatenaFinitaCfg){.src = id, .cap = EMBED_SIZEOF(id)});
    const int placed = part < EMBED_SIZEOF(required);
    memor.cpy(&(MemoriaCfg){.dst = required, .src = id, .bytes = placed ? part : 0u});
    required[placed ? part : 0u] = '\0';
    unsigned long long body = size;
    unsigned long long body_end = size;
    while (EMBED_CALL(cli_test_runs_text_size_internal.report_line, CliTestRunsTextSizeCtx, .text = args->block,
                      .size = size, .at = &at, .start = &start, .end = &end))
    {
        if ((end - start >= 3ULL) &&
            (memor.cmp(&(MemoriaCfg){.src = args->block + start, .other = "---", .bytes = 3u}) == 0))
        {
            body = at;
            break;
        }
    }
    at = body;
    while (EMBED_CALL(cli_test_runs_text_size_internal.report_line, CliTestRunsTextSizeCtx, .text = args->block,
                      .size = size, .at = &at, .start = &start, .end = &end))
    {
        if ((end - start >= 3ULL) &&
            (memor.cmp(&(MemoriaCfg){.src = args->block + start, .other = "---", .bytes = 3u}) == 0))
        {
            body_end = start;
            break;
        }
    }
    body = (body < body_end) ? body : body_end;
    long long line = -1LL;
    at = body;
    while (EMBED_CALL(cli_test_runs_text_size_internal.report_line, CliTestRunsTextSizeCtx, .text = args->block,
                      .size = body_end, .at = &at, .start = &start, .end = &end))
    {
        while ((start < end) && (cellul.chr(&(CatenaFinitaCfg){
                                     .src = " \t", .cap = POOL_BYTES, .byte = args->block[start]}) != EMBED_NULL))
        {
            start += 1ULL;
        }
        if ((end - start < 6ULL) ||
            (memor.cmp(&(MemoriaCfg){.src = args->block + start, .other = "File \"", .bytes = 6u}) != 0))
        {
            continue;
        }
        const unsigned long long quote =
            start + 6ULL +
            EMBED_CALL(cli_test_runs_text_length_needle_internal.report_find, CliTestRunsTextLengthNeedleCtx,
                       .text = args->block + start + 6ULL, .length = end - start - 6ULL, .needle = "\"");
        if (quote >= end)
        {
            continue;
        }
        unsigned long long number = quote + 1ULL;
        while ((number + 7ULL <= end) &&
               (memor.cmp(&(MemoriaCfg){.src = args->block + number, .other = ", line ", .bytes = 7u}) == 0))
        {
            number += 7ULL;
        }
        const unsigned long long number_end =
            number + EMBED_CALL(cli_test_runs_text_length_needle_internal.report_find, CliTestRunsTextLengthNeedleCtx,
                                .text = args->block + number, .length = end - number, .needle = ",");
        long long value = 0LL;
        if (placed &&
            EMBED_CALL(cli_test_runs_length_path_internal.report_ends_with, CliTestRunsLengthPathCtx,
                       .path = args->block + start + 6ULL, .length = quote - start - 6ULL, .required = required) &&
            EMBED_CALL(cli_test_runs_text_length_internal.report_count, CliTestRunsTextLengthCtx,
                       .text = args->block + number, .length = number_end - number, .value = &value))
        {
            line = (value > 0LL) ? value - 1LL : 0LL;
        }
    }
    unsigned long long last = 0ULL;
    unsigned long long last_size = 0ULL;
    const int found =
        EMBED_CALL(cli_test_runs_text_internal.report_last_line, CliTestRunsTextCtx, .text = args->block + body,
                   .size = body_end - body, .skip_rules = 1, .last = &last, .last_size = &last_size);
    EMBED_CALL(cli_test_runs_outcome_internal.test_result_emit, CliTestRunsOutcomeCtx, .worker = worker, .id = id,
               .outcome = "failed", .message = found ? args->block + body + last : "",
               .message_size = found ? last_size : 0ULL, .file = placed ? required : EMBED_NULL, .line_i64 = line,
               .seconds = 0.0);
}

static void cli_test_unittest_failures_emit(const CliTestRunsTextWorkerCtx *args)
{
    static const char s_rule[] = "\n======================================================================\n";
    const unsigned long long rule = EMBED_SIZEOF(s_rule) - 1ULL;
    unsigned long long at =
        EMBED_CALL(cli_test_runs_text_length_needle_internal.report_find, CliTestRunsTextLengthNeedleCtx,
                   .text = args->text, .length = args->size, .needle = s_rule);
    while (at < args->size)
    {
        const unsigned long long from = at + rule;
        const unsigned long long next =
            from + EMBED_CALL(cli_test_runs_text_length_needle_internal.report_find, CliTestRunsTextLengthNeedleCtx,
                              .text = args->text + from, .length = args->size - from, .needle = s_rule);
        EMBED_CALL(report_failure_emit, TestUnittestReportCtx, .worker = args->worker, .block = args->text + from,
                   .size = ((next < args->size) ? next : args->size) - from);
        at = next;
    }
}

// A run's coverage. That is the shim that pytest runs under, which marks each line of the tree's files
// that runs. It writes them with the lines that each file could run. Also what the run's processes wrote, put together
// by file and reported

// The counts that a coverage file's bytes give before the call reads it: its quotes, two to each key. Also its runs of
// digits, one to each marked line, and its bytes
typedef struct
{
    unsigned long long quotes;
    unsigned long long numbers;
    unsigned long long bytes;
} CliCoverCounts;
// A reading of one coverage file: its text, its size and where it is
typedef struct
{
    const char *text;
    unsigned long long size;
    unsigned long long at;
} CliCoverRead;
// the bytes that the call writes the reported coverage in

// A line marked: its file, whether it ran or could run, and the line, counted from 0
typedef struct
{
    unsigned int file;
    unsigned int could;
    unsigned int line;
} CliCoverLine;

// The coverage put together: the files by name and the marked lines. They are parts of one cell, sized by a count over
// the run's coverage files before the call reads them. The files count by their quotes, the lines by their numbers, and
// the names by their bytes
typedef struct
{
    void *capacity;
    unsigned long long *names;
    unsigned int files;
    unsigned int files_max;
    char *text;
    unsigned long long used;
    unsigned long long text_max;
    CliCoverLine *lines;
    unsigned int line_count;
    unsigned int lines_max;
    unsigned int *order;
} CliCover;

static CliCover s_capacity;
static CliCover *s_cover;

typedef struct
{
    const char *text;
    unsigned long long size;
    CliCoverCounts *counts;
    unsigned char **at;
    unsigned long long bytes;
    const CliCoverCounts *counts_read;
    CliCoverRead *read;
    VerbaLinea *out;
    const char *name;
    unsigned long long length;
    unsigned int file;
    unsigned int could;
    unsigned int from;
    unsigned int to;
    unsigned int line;
} TestCoverageCtx;
// the counts of `size` bytes of `text` added to `counts`
EMBED_INLINE void cover_count(const TestCoverageCtx *args)
{
    int in_digits = 0;
    for (unsigned long long at = 0ULL; at < args->size; at += 1ULL)
    {
        const char character = args->text[at];
        // Explicit cast reads the byte as its code point
        const int digit = ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)character});
        args->counts->quotes += (character == '"') ? 1ULL : 0ULL;
        args->counts->numbers += (digit && !in_digits) ? 1ULL : 0ULL;
        in_digits = digit;
    }
    args->counts->bytes += args->size;
}

// the next part of a cell, `bytes` long, taken from `*at`, its start aligned to a word's boundary: its start
EMBED_INLINE void *cover_part(const TestCoverageCtx *args)
{
    unsigned char **at = args->at;
    void *const part = *at;
    *at += (args->bytes + 7ULL) & ~7ULL;
    return part;
}

// the coverage's capacity taken for `counts` and its parts set into it: 1, or 0 with no capacity
EMBED_INLINE int cover_work_state_alloc(const TestCoverageCtx *args)
{
    const unsigned long long files = (args->counts_read->quotes / 2ULL) + 1ULL;
    const unsigned long long lines = args->counts_read->numbers + 1ULL;
    const unsigned long long bytes = (files * (EMBED_SIZEOF(unsigned long long) + EMBED_SIZEOF(unsigned int))) +
                                     (lines * EMBED_SIZEOF(CliCoverLine)) + args->counts_read->bytes + 1ULL +
                                     (4ULL * 8ULL);
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc(bytes, g_tests_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    unsigned char *at = cell;
    s_cover->capacity = cell;
    s_cover->names =
        EMBED_CALL(cover_part, TestCoverageCtx, .at = &at, .bytes = files * EMBED_SIZEOF(unsigned long long));
    s_cover->order = EMBED_CALL(cover_part, TestCoverageCtx, .at = &at, .bytes = files * EMBED_SIZEOF(unsigned int));
    // the counts are of files read whole into memory, which an unsigned int's worth of files and lines represents
    s_cover->files_max = (unsigned int)files;
    s_cover->lines = EMBED_CALL(cover_part, TestCoverageCtx, .at = &at, .bytes = lines * EMBED_SIZEOF(CliCoverLine));
    s_cover->lines_max = (unsigned int)lines;
    s_cover->text = EMBED_CALL(cover_part, TestCoverageCtx, .at = &at, .bytes = args->counts_read->bytes + 1ULL);
    s_cover->text_max = args->counts_read->bytes + 1ULL;
    return 1;
}

EMBED_INLINE void cover_white(const TestCoverageCtx *args)
{
    while ((args->read->at < args->read->size) &&
           (cellul.chr(&(CatenaFinitaCfg){
                .src = " \t\r\n", .cap = POOL_BYTES, .byte = args->read->text[args->read->at]}) != EMBED_NULL))
    {
        args->read->at += 1ULL;
    }
}

// a JSON string at the reading, read into `out` as its characters: 1, or 0 where it is none
static int cover_string(const TestCoverageCtx *args)
{
    cover_white(args);
    // Each call reads a string where the JSON holds one, and cover_read reads only whole JSON. Thus a quote is there
    if ((args->read->at >= args->read->size) || // GCOVR_EXCL_BR_WITHOUT_HIT: 2/4
        (args->read->text[args->read->at] != '"'))
    {
        // GCOVR_EXCL_START
        return 0;
        // GCOVR_EXCL_STOP
    }
    char quoted[PATH_MAX_LEN + 2u];
    const unsigned long long start = args->read->at;
    args->read->at += 1ULL;
    args->read->at = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = args->read->text,
                                .at = args->read->at, .size = args->read->size, .set = "\"\\");
    // a string of whole JSON closes with its quote before the text ends
    while ((args->read->at < args->read->size) && // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
           (args->read->text[args->read->at] == '\\'))
    {
        args->read->at = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = args->read->text,
                                    .at = args->read->at + 2ULL, .size = args->read->size, .set = "\"\\");
    }
    args->read->at += 1ULL;
    // the string read back from its JSON, through the tree's own reading of one string
    const unsigned long long length = args->read->at - start;
    // the string closed before the text's end
    if ((args->read->at > args->read->size) || (length > EMBED_SIZEOF(quoted))) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = quoted, .src = args->read->text + start, .bytes = length});
    JsonTreeJsonNode node[1];
    CfgJsonToken token[1];
    char characters[PATH_MAX_LEN + 2u];
    Json json;
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &json, .node_json_node_pointer = node,
               .nodes_max = 1u, .text_out = characters, .text_max = EMBED_SIZEOF(characters));
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea unread = {why, EMBED_SIZEOF(why), 0ULL};
    const unsigned int root =
        EMBED_CALL(json_tree_text_size_tokens.json_read, JsonTreeTextSizeTokensCfg, .json = &json, .text = quoted,
                   .size = length, .tokens = token, .tokens_max = 1u, .err_msg = &unread);
    unsigned long long size = 0ULL;
    const char *const value = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &json,
                                         .node = root, .length_pointer = &size);
    // The string is whole JSON. Its characters fit the copy, which holds the string with its quotes and escapes
    if (value == EMBED_NULL) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
    {
        // GCOVR_EXCL_START
        return 0;
        // GCOVR_EXCL_STOP
    }
    mmgr_line_put_n(args->out, value, size);
    return 1;
}

// the place of a file's name among those covered, put where it is new. The max files where no room remains
EMBED_INLINE unsigned int cover_file(const TestCoverageCtx *args)
{
    for (unsigned int at = 0u; at < s_cover->files; at += 1u)
    {
        if ((cellul.len(&(CatenaFinitaCfg){.src = s_cover->text + s_cover->names[at], .cap = POOL_BYTES}) ==
             args->length) &&
            (memor.cmp(&(MemoriaCfg){
                 .src = s_cover->text + s_cover->names[at], .other = args->name, .bytes = args->length}) == 0))
        {
            return at;
        }
    }
    // The count gives a file to each two quotes, and a name's bytes and its end to the bytes of its quoted string. Thus
    // room always remains
    if ((s_cover->files == s_cover->files_max) || // GCOVR_EXCL_BR_WITHOUT_HIT: 2/4
        (s_cover->used + args->length + 1ULL > s_cover->text_max))
    {
        // GCOVR_EXCL_START
        return s_cover->files_max;
        // GCOVR_EXCL_STOP
    }
    s_cover->names[s_cover->files] = s_cover->used;
    memor.cpy(&(MemoriaCfg){.dst = s_cover->text + s_cover->used, .src = args->name, .bytes = args->length});
    s_cover->text[s_cover->used + args->length] = '\0';
    s_cover->used += args->length + 1ULL;
    s_cover->files += 1u;
    return s_cover->files - 1u;
}

// a JSON value at the reading passed over
static void cover_skip(const TestCoverageCtx *args)
{
    cover_white(args);
    // each call passes over a value where whole JSON holds one
    if (args->read->at >= args->read->size) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
    {
        // GCOVR_EXCL_START
        return;
        // GCOVR_EXCL_STOP
    }
    const char first = args->read->text[args->read->at];
    if ((first == '[') || (first == '{'))
    {
        const char close = (first == '[') ? ']' : '}';
        args->read->at += 1ULL;
        cover_white(args);
        // whole JSON closes the value before the text ends
        while ((args->read->at < args->read->size) && // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
               (args->read->text[args->read->at] != close))
        {
            if (first == '{')
            {
                char key[PATH_MAX_LEN];
                VerbaLinea line = {key, EMBED_SIZEOF(key), 0ULL};
                (void)EMBED_CALL(cover_string, TestCoverageCtx, .read = args->read, .out = &line);
                cover_white(args);
                args->read->at += 1ULL;
            }
            cover_skip(args);
            cover_white(args);
            // a comma or the close follows each member before the text ends
            args->read->at += ((args->read->at < args->read->size) && // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
                               (args->read->text[args->read->at] == ','))
                                  ? 1ULL
                                  : 0ULL;
            cover_white(args);
        }
        args->read->at += 1ULL;
        return;
    }
    if (first == '"')
    {
        char ignored[PATH_MAX_LEN];
        VerbaLinea line = {ignored, EMBED_SIZEOF(ignored), 0ULL};
        (void)EMBED_CALL(cover_string, TestCoverageCtx, .read = args->read, .out = &line);
        return;
    }
    // a number or a word of whole JSON ends at a comma, a close or a space before the text ends
    while ((args->read->at < args->read->size) && // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
           (cellul.chr(&(CatenaFinitaCfg){
                .src = ",]} \t\r\n", .cap = POOL_BYTES, .byte = args->read->text[args->read->at]}) == EMBED_NULL))
    {
        args->read->at += 1ULL;
    }
}

// a file's lines that ran, or could run, at the reading. The call marks each whole number in it, and passes over any
// other value. A line counted from 1 goes marked from 0, cut to 32 bits as Rust's `as u32` cuts it
EMBED_INLINE void cover_lines(const TestCoverageCtx *args)
{
    cover_white(args);
    // a member's value is there in whole JSON
    if ((args->read->at >= args->read->size) || // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
        (args->read->text[args->read->at] != '['))
    {
        cover_skip(args);
        return;
    }
    args->read->at += 1ULL;
    cover_white(args);
    // whole JSON closes the list before the text ends
    while ((args->read->at < args->read->size) && // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
           (args->read->text[args->read->at] != ']'))
    {
        const unsigned long long start = args->read->at;
        cover_skip(args);
        unsigned long long value = 0ULL;
        const unsigned long long end =
            start + EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg, .text = args->read->text + start,
                               .at = args->read->at - start, .set = " \t\r\n");
        // cover_skip passes over at least one byte of a value of whole JSON
        const int whole = (end > start) && ((end - start) <= 19ULL) && // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
                          (EMBED_CALL(text_at_size_classes.end_class, TextAtSizeClassesCfg, .text = args->read->text,
                                      .at = start, .size = end, .classes = TEXT_DIGITS, .set = "") == end);
        value = whole ? EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = args->read->text, .at = start,
                                   .size = end, .end = EMBED_NULL)
                      : 0ULL;
        // The count gives a line to each run of digits, and cover_file always finds room. Thus both bounds hold
        if (whole && (args->file < s_cover->files_max) && // GCOVR_EXCL_BR_WITHOUT_HIT: 2/6
            (s_cover->line_count < s_cover->lines_max))
        {
            s_cover->lines[s_cover->line_count] =
                (CliCoverLine){args->file, args->could, (unsigned int)((value > 0ULL) ? value - 1ULL : 0ULL)};
            s_cover->line_count += 1u;
        }
        cover_white(args);
        // a comma or the close follows each number before the text ends
        args->read->at += ((args->read->at < args->read->size) && // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
                           (args->read->text[args->read->at] == ','))
                              ? 1ULL
                              : 0ULL;
        cover_white(args);
    }
    args->read->at += 1ULL;
}

// the object of `file` at `read`, its `ran` and `could` lists recorded and each other member passed over, read to past
// its close
EMBED_INLINE void cover_file_object(const TestCoverageCtx *args)
{
    CliCoverRead *const read = args->read;
    read->at += 1ULL;
    EMBED_CALL(cover_white, TestCoverageCtx, .read = read);
    // whole JSON closes the object before the text ends
    while ((read->at < read->size) && (read->text[read->at] != '}')) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
    {
        char key[16];
        VerbaLinea key_line = {key, EMBED_SIZEOF(key), 0ULL};
        (void)EMBED_CALL(cover_string, TestCoverageCtx, .read = read, .out = &key_line);
        mmgr_line_finish(&key_line);
        EMBED_CALL(cover_white, TestCoverageCtx, .read = read);
        read->at += 1ULL;
        const int run_result = (cellul.eq(&(CatenaFinitaCfg){.src = key, .other = "ran", .cap = POOL_BYTES}));
        const int could = (cellul.eq(&(CatenaFinitaCfg){.src = key, .other = "could", .cap = POOL_BYTES}));
        if (run_result || could)
        {
            EMBED_CALL(cover_lines, TestCoverageCtx, .read = read, .file = args->file, .could = could ? 1u : 0u);
        }
        else
        {
            EMBED_CALL(cover_skip, TestCoverageCtx, .read = read);
        }
        EMBED_CALL(cover_white, TestCoverageCtx, .read = read);
        // a comma or the close follows each member before the text ends
        read->at += ((read->at < read->size) && // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
                     (read->text[read->at] == ','))
                        ? 1ULL
                        : 0ULL;
        EMBED_CALL(cover_white, TestCoverageCtx, .read = read);
    }
    read->at += 1ULL;
}

// one coverage file a process wrote, JSON whole and an object, each file it names recorded with the lines it marks
EMBED_INLINE void cover_read(const TestCoverageCtx *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    char tiny[1];
    VerbaLinea checked = {tiny, EMBED_SIZEOF(tiny), 0ULL};
    CliCoverRead read = {text, size, 0ULL};
    EMBED_CALL(cover_white, TestCoverageCtx, .read = &read);
    // Whole JSON holds a value past its spaces. The text's first byte decides whether it is an object
    if (!EMBED_CALL(json_tree_text.json_compact, JsonTreeTextCfg, .text = text, .size = size, .out = &checked) ||
        (read.at >= size) || (text[read.at] != '{')) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
    {
        return;
    }
    read.at += 1ULL;
    EMBED_CALL(cover_white, TestCoverageCtx, .read = &read);
    // whole JSON closes the object before the text ends
    while ((read.at < size) && (text[read.at] != '}')) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
    {
        char name[PATH_MAX_LEN];
        VerbaLinea line = {name, EMBED_SIZEOF(name), 0ULL};
        (void)EMBED_CALL(cover_string, TestCoverageCtx, .read = &read, .out = &line);
        for (unsigned long long at = 0ULL; at < line.at; at += 1ULL)
        {
            name[at] = (name[at] == '\\') ? '/' : name[at];
        }
        const unsigned int file = EMBED_CALL(cover_file, TestCoverageCtx, .name = name, .length = line.at);
        EMBED_CALL(cover_white, TestCoverageCtx, .read = &read);
        read.at += 1ULL;
        EMBED_CALL(cover_white, TestCoverageCtx, .read = &read);
        // a name's value follows it before the text ends
        if ((read.at < size) && (text[read.at] == '{')) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
        {
            EMBED_CALL(cover_file_object, TestCoverageCtx, .read = &read, .file = file);
        }
        else
        {
            EMBED_CALL(cover_skip, TestCoverageCtx, .read = &read);
        }
        EMBED_CALL(cover_white, TestCoverageCtx, .read = &read);
        // a comma or the close follows each member before the text ends
        read.at += ((read.at < size) && (text[read.at] == ',')) ? 1ULL : 0ULL; // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
        EMBED_CALL(cover_white, TestCoverageCtx, .read = &read);
    }
}

static int cover_line_order(const void *left, const void *right)
{
    const CliCoverLine *const one = (const CliCoverLine *)left;
    const CliCoverLine *const other = (const CliCoverLine *)right;
    if (one->file != other->file)
    {
        return (one->file < other->file) ? -1 : 1;
    }
    if (one->could != other->could)
    {
        return (one->could < other->could) ? -1 : 1;
    }
    if (one->line < other->line)
    {
        return -1;
    }
    if (one->line > other->line)
    {
        return 1;
    }
    return 0;
}

static int cover_file_order(const void *left, const void *right)
{
    return EMBED_CALL(text_size_one.order, TextSizeOneCfg,
                      .one = s_cover->text + s_cover->names[*(const unsigned int *)left],
                      .other_pointer = s_cover->text + s_cover->names[*(const unsigned int *)right]);
}

// whether a file's lines, from `from` to `to` in the lines marked, contain the line `line` as one that could run
EMBED_INLINE int cover_could(const TestCoverageCtx *args)
{
    for (unsigned int at = args->from; at < args->to; at += 1u)
    {
        // the lines from `from` are those that could run, which the sort puts after those that ran
        if ((s_cover->lines[at].could == 1u) && // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
            (s_cover->lines[at].line == args->line))
        {
            return 1;
        }
    }
    return 0;
}

// a file's lines written: those that ran, where it could run them, and those it could run that did not, in order
EMBED_INLINE void cover_file_write(const TestCoverageCtx *args)
{
    unsigned int could_from = args->from;
    while ((could_from < args->to) && (s_cover->lines[could_from].could == 0u))
    {
        could_from += 1u;
    }
    mmgr_line_put(args->out, ",\"ran\":[");
    int first = 1;
    for (unsigned int at = args->from; at < could_from; at += 1u)
    {
        const unsigned int line = s_cover->lines[at].line;
        const int again = (at > args->from) && (s_cover->lines[at - 1u].line == line);
        if (!again && ((could_from == args->to) ||
                       EMBED_CALL(cover_could, TestCoverageCtx, .from = could_from, .to = args->to, .line = line)))
        {
            mmgr_line_put(args->out, first ? "" : ",");
            mmgr_line_decimal(args->out, line, 1u);
            first = 0;
        }
    }
    mmgr_line_put(args->out, "],\"missed\":[");
    first = 1;
    for (unsigned int at = could_from; at < args->to; at += 1u)
    {
        const unsigned int line = s_cover->lines[at].line;
        int run_result = (at > could_from) && (s_cover->lines[at - 1u].line == line);
        unsigned int one = args->from;
        while (!run_result && (one < could_from))
        {
            run_result = (s_cover->lines[one].line == line);
            one += 1u;
        }
        if (!run_result)
        {
            mmgr_line_put(args->out, first ? "" : ",");
            mmgr_line_decimal(args->out, line, 1u);
            first = 0;
        }
    }
    mmgr_line_put(args->out, "]}");
}

static void cli_test_coverage_emit(const CliTestRunsRunTextCtx *args)
{
    s_cover = &s_capacity;
    // the files counted on one pass and read on the next, into a capacity the counts size
    CliCoverCounts counts = {0ULL, 0ULL, 0ULL};
    for (unsigned int at = 0u; at < args->run->worker_count; at += 1u)
    {
        const CliTestWorker *const worker = &args->run->workers[at];
        unsigned long long size = 0ULL;
        const char *const text = worker->cargo
                                     ? EMBED_NULL
                                     : EMBED_CALL(cli_test_runs_path_internal.test_file_read, CliTestRunsPathCtx,
                                                  .path = worker->covered, .size_pointer = &size);
        if (text != EMBED_NULL)
        {
            EMBED_CALL(cover_count, TestCoverageCtx, .text = text, .size = size, .counts = &counts);
        }
        EMBED_CALL(cli_test_runs_text_worker_internal.test_file_let_go, CliTestRunsTextWorkerCtx, .text = text,
                   .size = size);
    }
    if (!EMBED_CALL(cover_work_state_alloc, TestCoverageCtx, .counts_read = &counts))
    {
        s_cover = EMBED_NULL;
        return;
    }
    s_cover->files = 0u;
    s_cover->used = 0ULL;
    s_cover->line_count = 0u;
    for (unsigned int at = 0u; at < args->run->worker_count; at += 1u)
    {
        const CliTestWorker *const worker = &args->run->workers[at];
        unsigned long long size = 0ULL;
        const char *const text = worker->cargo
                                     ? EMBED_NULL
                                     : EMBED_CALL(cli_test_runs_path_internal.test_file_read, CliTestRunsPathCtx,
                                                  .path = worker->covered, .size_pointer = &size);
        if (text != EMBED_NULL)
        {
            EMBED_CALL(cover_read, TestCoverageCtx, .text = text, .size = size);
        }
        EMBED_CALL(cli_test_runs_text_worker_internal.test_file_let_go, CliTestRunsTextWorkerCtx, .text = text,
                   .size = size);
    }
    // a name's byte escapes to at max 6, a line's number takes at max 11 and its comma, and a file's words are few
    const unsigned long long out_capacity = (s_cover->used * 6ULL) + ((unsigned long long)s_cover->files * 64ULL) +
                                            ((unsigned long long)s_cover->line_count * 12ULL) + 64ULL;
    char *const out_cell =
        (s_cover->files > 0u) ? g_platform_guard->temporary_buf_alloc(out_capacity, g_tests_owner) : EMBED_NULL;
    VerbaLinea out = mmgr_line_over(out_cell, out_capacity);
    if (out_cell != EMBED_NULL)
    {
        EMBED_CALL(sort_records, SortRecordsCfg, .base = s_cover->lines, .count = s_cover->line_count,
                   .size = EMBED_SIZEOF(s_cover->lines[0]), .order = cover_line_order);
        for (unsigned int file = 0u; file < s_cover->files; file += 1u)
        {
            s_cover->order[file] = file;
        }
        EMBED_CALL(sort_records, SortRecordsCfg, .base = s_cover->order, .count = s_cover->files,
                   .size = EMBED_SIZEOF(s_cover->order[0]), .order = cover_file_order);
        mmgr_line_put(&out, "{\"type\":\"coverage\",\"run\":");
        mmgr_line_decimal(&out, args->run->number, 1u);
        mmgr_line_put(&out, ",\"files\":[");
        for (unsigned int at = 0u; at < s_cover->files; at += 1u)
        {
            const unsigned int file = s_cover->order[at];
            unsigned int from = 0u;
            while ((from < s_cover->line_count) && (s_cover->lines[from].file < file))
            {
                from += 1u;
            }
            unsigned int to = from;
            while ((to < s_cover->line_count) && (s_cover->lines[to].file == file))
            {
                to += 1u;
            }
            mmgr_line_put(&out, (at > 0u) ? ",{\"file\":" : "{\"file\":");
            const char *const name = s_cover->text + s_cover->names[file];
            EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = &out,
                       .text_bytes = (const unsigned char *)name,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES}));
            EMBED_CALL(cover_file_write, TestCoverageCtx, .out = &out, .from = from, .to = to);
        }
        mmgr_line_put(&out, "]}");
        // the capacity counts the most bytes that each part writes
        if (mmgr_line_ok(&out)) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
        {
            EMBED_CALL(args->run->sink.emit, EachJsonSizeCfg, .context = args->run->sink.context, .json = out.out,
                       .size = out.at);
        }
    }
    g_platform_guard->buf_release(out.out, g_tests_owner);
    g_platform_guard->buf_release(s_cover->capacity, g_tests_owner);
    s_cover->capacity = EMBED_NULL;
    s_cover = EMBED_NULL;
}

// A run's Python tests. That is the Python that they run with and whether it has pytest, and the shares
// that the code spreads the tests over. Also a process of pytest or unittest to each share, read on a thread of its own

// What one call of cli_test_python works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    TreeEnvironment environment;
    Found found;
} CliTestPythonCell;

// cli_test_python, working in `cell`
static int cli_test_python_with(const CliTestRunsCfg *args, CliTestPythonCell *cell)
{
    int found = EMBED_CALL(toolchains_table.environment, ToolchainsCfg, .environment_out = &cell->environment) &&
                cell->environment.has_python;
    if (found)
    {
        memor.cpy(&(MemoriaCfg){.dst = args->python, .src = cell->environment.python, .bytes = PATH_MAX_LEN});
    }
    Json json;
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &json, .node_json_node_pointer = EMBED_NULL,
               .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    const unsigned int manifest = found ? JSON_NONE
                                        : EMBED_CALL(toolchains_json_nodes_more.manifest, ToolchainsJsonNodesMoreCfg,
                                                     .json_out = &json, .nodes_more = 0u, .text_more = 0ULL);
    for (unsigned int index = 0u;
         !found && (EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = &json,
                               .array = manifest, .index = index) != JSON_NONE);
         index += 1u)
    {
        const unsigned int tool = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = &json,
                                             .array = manifest, .index = index);
        const char *const id = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &json,
                                          .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                             .json_read = &json, .object = tool, .name = "id"),
                                          .length_pointer = EMBED_NULL);
        if ((id == EMBED_NULL) || (!cellul.eq(&(CatenaFinitaCfg){.src = id, .other = "python", .cap = POOL_BYTES})))
        {
            continue;
        }
        unsigned int count = 0u;
        char (*const folders)[PATH_MAX_LEN] = toolchains_path_allocated(&count, g_tests_owner);
        EMBED_CALL(toolchains_json.find, ToolchainsJsonCfg, .json = &json, .tool = tool,
                   .path_callback = (const char (*)[PATH_MAX_LEN])folders, .count = count, .found = &cell->found);
        g_platform_guard->buf_release(folders, g_tests_owner);
        found = cell->found.has_program;
        if (found)
        {
            memor.cpy(&(MemoriaCfg){.dst = args->python, .src = cell->found.program, .bytes = PATH_MAX_LEN});
        }
        break;
    }
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    return found;
}

int cli_test_python(const CliTestRunsCfg *args)
{
    CliTestPythonCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_tests_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    const int done = cli_test_python_with(args, cell);
    g_platform_guard->buf_release(cell, g_tests_owner);
    return done;
}

// What one call of cli_test_has_pytest works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    char path[PATH_TEXT];
} CliTestHasPytestCell;

// cli_test_has_pytest, working in `cell`
static int cli_test_has_pytest_with(const CliTestRunsPythonCtx *args, CliTestHasPytestCell *cell)
{
    EMBED_CALL(toolchains_count_path.run_path, ToolchainsCountPathCfg, .path = cell->path,
               .size = EMBED_SIZEOF(cell->path));
    const PlatformSetting settings[1] = {{"PATH", cell->path}};
    const char *const words[4] = {args->python, "-c", "import pytest", EMBED_NULL};
    RunResult *const run_result = run_result_alloc();
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const int has = EMBED_CALL(words_internal.run, WordsCtx, .words = words, .folder = args->root, .settings = settings,
                               .count = 1u, .run_result = run_result, .err_msg = &err_msg) &&
                    (run_result->code == 0LL);
    EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
    return has;
}

static int cli_test_has_pytest(const CliTestRunsPythonCtx *args)
{
    CliTestHasPytestCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_tests_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    const int done = cli_test_has_pytest_with(args, cell);
    g_platform_guard->buf_release(cell, g_tests_owner);
    return done;
}

// The files of a run's supplied tests, tables in one cell of the temporary tier sized to the run's tests. That is the
// file that each test is of, and each file's first test and how many tests it has. Also the files in the order that the
// shares take them, and the share that each file goes to
typedef struct
{
    unsigned int *file_of;
    unsigned int *file_first;
    unsigned int *file_size;
    unsigned int *by_size;
    unsigned int *share_of;
} CliTestFiles;

// the tables a run's tests take: five counts of unsigned ints
#define CLI_TEST_TABLES 5ULL

typedef struct
{
    const char *id;
    CliTestWorker *worker;
    unsigned long long size;
    const char *outcome;
    const char *seen;
    unsigned long long seen_size;
    const char *errors;
    unsigned long long errors_size;
    const CliTestRun *run;
    const char *stem;
    unsigned int share;
    const char *extension;
    char *path;
    unsigned int count;
    unsigned int files;
    unsigned int file;
    unsigned int before;
    unsigned int shares;
    const unsigned int *sizes;
    CliTestRun *run_out;
    unsigned int positioned;
    const CliTestFiles *file_tables;
} TestPythonCtx;

// the length of the file part of a test's name, before its first `::`
EMBED_INLINE unsigned long long test_file_length(const TestPythonCtx *args)
{
    const char *const path =
        cellul.find(&(CatenaFinitaCfg){.src = args->id, .cap = POOL_BYTES, .other = "::", .other_cap = POOL_BYTES});
    return (path != EMBED_NULL) ? (unsigned long long)(path - args->id)
                                : cellul.len(&(CatenaFinitaCfg){.src = args->id, .cap = POOL_BYTES});
}

// the `count` supplied tests of `run`, grouped by the file that their names begin with, into the tables' file of each.
// Also each file's first and size, and the files in the order that their first tests come. How many files
EMBED_INLINE unsigned int test_files_grouped(const TestPythonCtx *args)
{
    unsigned int files = 0u;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const unsigned long long length = EMBED_CALL(test_file_length, TestPythonCtx, .id = args->run->supplied[at]);
        unsigned int file = 0u;
        while ((file < files) &&
               !((EMBED_CALL(test_file_length, TestPythonCtx,
                             .id = args->run->supplied[args->file_tables->file_first[file]]) == length) &&
                 EMBED_CALL(text_size_one.same, TextSizeOneCfg,
                            .one = args->run->supplied[args->file_tables->file_first[file]],
                            .other_pointer = args->run->supplied[at], .size = length)))
        {
            file += 1u;
        }
        if (file == files)
        {
            args->file_tables->file_first[files] = at;
            args->file_tables->file_size[files] = 0u;
            files += 1u;
        }
        args->file_tables->file_of[at] = file;
        args->file_tables->file_size[file] += 1u;
    }
    return files;
}

// whether the file `file` of `run`'s tests comes ahead of the file `before`. That is where it has more tests, or as
// many and a name that sorts ahead of the other's
EMBED_INLINE int test_file_ahead(const TestPythonCtx *args)
{
    const char *const before_name = args->run->supplied[args->file_tables->file_first[args->before]];
    const char *const name = args->run->supplied[args->file_tables->file_first[args->file]];
    const unsigned long long before_length = EMBED_CALL(test_file_length, TestPythonCtx, .id = before_name);
    const unsigned long long length = EMBED_CALL(test_file_length, TestPythonCtx, .id = name);
    const embed_iword named_after = memor.cmp(&(MemoriaCfg){
        .src = before_name, .other = name, .bytes = (embed_word)((before_length < length) ? before_length : length)});
    return (args->file_tables->file_size[args->before] < args->file_tables->file_size[args->file]) ||
           ((args->file_tables->file_size[args->before] == args->file_tables->file_size[args->file]) &&
            ((named_after > 0) || ((named_after == 0) && (before_length > length))));
}

// the `files` of `run`'s tests put into the tables' order by size, those with the max tests first and those with as
// many by name
EMBED_INLINE void test_files_sorted(const TestPythonCtx *args)
{
    for (unsigned int file = 0u; file < args->files; file += 1u)
    {
        unsigned int place = file;
        while ((place > 0u) &&
               EMBED_CALL(test_file_ahead, TestPythonCtx, .run = args->run, .file = file,
                          .before = args->file_tables->by_size[place - 1u], .file_tables = args->file_tables))
        {
            args->file_tables->by_size[place] = args->file_tables->by_size[place - 1u];
            place -= 1u;
        }
        args->file_tables->by_size[place] = file;
    }
}

// the tests of each of the `files` that the tables' shares give the share `share`, file after file in their order by
// size. The code lays them out in `run_out`'s order from `positioned`. The place after the last
EMBED_INLINE unsigned int test_share_positioned(const TestPythonCtx *args)
{
    unsigned int positioned = args->positioned;
    for (unsigned int at = 0u; at < args->files; at += 1u)
    {
        const unsigned int file = args->file_tables->by_size[at];
        for (unsigned int one = 0u; (args->file_tables->share_of[file] == args->share) && (one < args->count);
             one += 1u)
        {
            if (args->file_tables->file_of[one] == file)
            {
                args->run_out->order[positioned] = one;
                positioned += 1u;
            }
        }
    }
    return positioned;
}

// the `count` tests of `run_out`, laid out in its order share by share. That is each of the `shares` that `sizes` gives
// a test, and its first place and size. Its tests are those of the `files` that the tables' shares give it, file after
// file in their order by size
EMBED_INLINE void test_shares_positioned(const TestPythonCtx *args)
{
    CliTestRun *const run = args->run_out;
    run->shares = 0u;
    unsigned int positioned = 0u;
    for (unsigned int share = 0u; share < args->shares; share += 1u)
    {
        if (args->sizes[share] == 0u)
        {
            continue;
        }
        run->share_from[run->shares] = positioned;
        positioned = EMBED_CALL(test_share_positioned, TestPythonCtx, .run_out = run, .files = args->files,
                                .file_tables = args->file_tables, .share = share, .count = args->count,
                                .positioned = positioned);
        run->share_size[run->shares] = positioned - run->share_from[run->shares];
        run->shares += 1u;
    }
}

static void cli_test_shares(const CliTestRunsRunCountCtx *args)
{
    CliTestRun *const run = args->run;
    run->shares = 0u;
    // the tables in one cell of the call, each sized to the tests, given back once the code lays out the shares
    const unsigned long long counted = (args->count != 0u) ? args->count : 1u;
    unsigned int *const cells =
        g_platform_guard->temporary_buf_alloc(CLI_TEST_TABLES * counted * EMBED_SIZEOF(unsigned int), g_tests_owner);
    if (cells == EMBED_NULL)
    {
        return;
    }
    const CliTestFiles tables = {cells, cells + counted, cells + (2ULL * counted), cells + (3ULL * counted),
                                 cells + (4ULL * counted)};
    const unsigned int files =
        EMBED_CALL(test_files_grouped, TestPythonCtx, .run = run, .count = args->count, .file_tables = &tables);
    EMBED_CALL(test_files_sorted, TestPythonCtx, .run = run, .files = files, .file_tables = &tables);
    const unsigned int max_shares = (files > 1u) ? files : 1u;
    unsigned int shares = (args->max < 1u) ? 1u : args->max;
    shares = (shares > max_shares) ? max_shares : shares;
    shares = (shares > CLI_TEST_WORKERS) ? CLI_TEST_WORKERS : shares;
    unsigned int sizes[CLI_TEST_WORKERS];
    memor.set(&(MemoriaCfg){.dst = sizes, .val = 0, .bytes = EMBED_SIZEOF(sizes)});
    for (unsigned int at = 0u; at < files; at += 1u)
    {
        const unsigned int file = tables.by_size[at];
        unsigned int min = 0u;
        for (unsigned int share = 1u; share < shares; share += 1u)
        {
            min = (sizes[share] < sizes[min]) ? share : min;
        }
        tables.share_of[file] = min;
        sizes[min] += tables.file_size[file];
    }
    EMBED_CALL(test_shares_positioned, TestPythonCtx, .run_out = run, .count = args->count, .files = files,
               .shares = shares, .file_tables = &tables, .sizes = sizes);
    g_platform_guard->buf_release(cells, g_tests_owner);
}

// a result received of a Python process: counted where it is new, and reported
EMBED_INLINE void python_result_visit(const TestPythonCtx *args)
{
    CliTestWorker *worker = args->worker;
    const char *id = args->id;
    const char *outcome = args->outcome;
    char named[PATH_MAX_LEN * 2u];
    VerbaLinea line = {named, EMBED_SIZEOF(named), 0ULL};
    mmgr_line_put_n(&line, id, args->size);
    mmgr_line_finish(&line);
    if (EMBED_CALL(cli_test_runs_run_length_internal.test_visit, CliTestRunsRunLengthCtx, .run = worker->run,
                   .worker_u32 = worker->index, .name = id, .length = args->size, .outcome = outcome))
    {
        EMBED_CALL(cli_test_runs_run_length_internal.test_outcome_count, CliTestRunsRunLengthCtx, .run = worker->run,
                   .outcome = outcome);
    }
    EMBED_CALL(cli_test_runs_outcome_internal.test_result_emit, CliTestRunsOutcomeCtx, .worker = worker, .id = named,
               .outcome = outcome, .message = "", .message_size = 0ULL, .file = EMBED_NULL, .line_i64 = -1LL,
               .seconds = 0.0);
}

// a line of pytest's verbose report received
static void python_line(const CliWorkerTextSizeCfg *args)
{
    CliTestWorker *worker = args->worker;
    unsigned long long size = args->size;
    unsigned long long id = 0ULL;
    unsigned long long id_size = 0ULL;
    const char *outcome = EMBED_NULL;
    if (worker->pytest &&
        EMBED_CALL(cli_test_runs_size_internal.test_pytest_line, CliTestRunsSizeCtx, .line = args->text, .size = size,
                   .id_u64s = &id, .id_size = &id_size, .outcome_pointer = &outcome))
    {
        EMBED_CALL(python_result_visit, TestPythonCtx, .worker = worker, .id = args->text + id, .size = id_size,
                   .outcome = outcome);
    }
}

// the last three lines that a process wrote that are not blank, of its output then its errors, joined by "\n". The code
// gives them as why it ran no test
EMBED_INLINE void python_tail_message(const TestPythonCtx *args)
{
    const char *starts[3];
    unsigned long long sizes[3];
    unsigned int line_count = 0u;
    const char *const texts[2] = {args->seen, args->errors};
    const unsigned long long text_sizes[2] = {args->seen_size, args->errors_size};
    for (unsigned int which = 0u; which < 2u; which += 1u)
    {
        unsigned long long at = 0ULL;
        while (at < text_sizes[which])
        {
            const char *const text = texts[which];
            const TextLine bounds =
                EMBED_CALL(platform_text_at.line_at, TextAtCfg, .text = text, .at = at, .size = text_sizes[which]);
            const unsigned long long end = bounds.cut;
            const unsigned long long start = at;
            at = bounds.next;
            unsigned long long character = start;
            while ((character < end) &&
                   (cellul.chr(&(CatenaFinitaCfg){.src = " \t\r\n\f\v", .cap = POOL_BYTES, .byte = text[character]}) !=
                    EMBED_NULL))
            {
                character += 1ULL;
            }
            if (character < end)
            {
                starts[line_count % 3u] = text + start;
                sizes[line_count % 3u] = end - start;
                line_count += 1u;
            }
        }
    }
    char message_buf[CLI_TEST_MESSAGE_MAX_LEN];
    VerbaLinea line = {message_buf, EMBED_SIZEOF(message_buf), 0ULL};
    for (unsigned int one = (line_count > 3u) ? line_count - 3u : 0u; one < line_count; one += 1u)
    {
        mmgr_line_put(&line, (line.at > 0ULL) ? "\n" : "");
        mmgr_line_put_n(&line, starts[one % 3u], sizes[one % 3u]);
    }
    EMBED_CALL(cli_test_runs_run_text_internal.test_message_set, CliTestRunsRunTextCtx, .run = args->worker->run,
               .text = message_buf, .length = mmgr_line_ok(&line) ? line.at : EMBED_SIZEOF(message_buf));
}

// a Python process read until it ends. The code reports each result as the process prints it, then unittest's report of
// its errors. Or it reads pytest's report in JUnit's form, and reports each failure's message and line
static void python_worker(void *context)
{
    CliTestWorker *const worker = (CliTestWorker *)context;
    EMBED_CALL(cli_test_runs_worker_line_internal.test_lines_read, CliTestRunsWorkerLineCtx, .worker = worker,
               .line_callback = python_line);
    EMBED_CALL(cli_test_runs_worker_line_internal.test_errors_wait, CliTestRunsWorkerLineCtx, .worker = worker);
    // the report of the worker reads its files into cells, and so it takes a pass of the pool. Where the pool closed,
    // the process ends, and the worker reports nothing
    PlatformPoolPass pass;
    if (!platform_pool_pass_entered(&pass))
    {
        return;
    }
    unsigned long long errors_size = 0ULL;
    const char *const errors = EMBED_CALL(cli_test_runs_path_internal.test_file_read, CliTestRunsPathCtx,
                                          .path = worker->errors, .size_pointer = &errors_size);
    if (!worker->pytest && (errors != EMBED_NULL))
    {
        unsigned long long at = 0ULL;
        while (at < errors_size)
        {
            const TextLine bounds =
                EMBED_CALL(platform_text_at.line_at, TextAtCfg, .text = errors, .at = at, .size = errors_size);
            unsigned long long end = bounds.stop;
            const unsigned long long start = at;
            at = bounds.next;
            end -= bounds.stop - bounds.cut;
            char id[PATH_MAX_LEN * 2u];
            const char *outcome = EMBED_NULL;
            if (EMBED_CALL(cli_test_runs_size_line_internal.test_unittest_line, CliTestRunsSizeLineCtx,
                           .line = errors + start, .size = end - start, .id_out = id, .capacity = EMBED_SIZEOF(id),
                           .outcome_pointer = &outcome))
            {
                EMBED_CALL(python_result_visit, TestPythonCtx, .worker = worker, .id = id,
                           .size = cellul.len(&(CatenaFinitaCfg){.src = id, .cap = POOL_BYTES}), .outcome = outcome);
            }
        }
        EMBED_CALL(cli_test_runs_text_worker_internal.test_unittest_failures_emit, CliTestRunsTextWorkerCtx,
                   .worker = worker, .text = errors, .size = errors_size);
    }
    else if (worker->pytest)
    {
        unsigned long long report_size = 0ULL;
        const char *const report = EMBED_CALL(cli_test_runs_path_internal.test_file_read, CliTestRunsPathCtx,
                                              .path = worker->report, .size_pointer = &report_size);
        if (report != EMBED_NULL)
        {
            EMBED_CALL(cli_test_runs_worker_internal.test_report_emit, CliTestRunsWorkerCtx, .worker = worker,
                       .xml = report, .size = report_size);
        }
        EMBED_CALL(cli_test_runs_text_worker_internal.test_file_let_go, CliTestRunsTextWorkerCtx, .text = report,
                   .size = report_size);
    }
    if (!EMBED_CALL(cli_test_runs_run_length_internal.test_seen_any, CliTestRunsRunLengthCtx, .run = worker->run,
                    .worker_u32 = worker->index) &&
        !cli_test_stop())
    {
        unsigned long long seen_size = 0ULL;
        const char *const seen = EMBED_CALL(cli_test_runs_path_internal.test_file_read, CliTestRunsPathCtx,
                                            .path = worker->seen, .size_pointer = &seen_size);
        EMBED_CALL(python_tail_message, TestPythonCtx, .worker = worker, .seen = (seen != EMBED_NULL) ? seen : "",
                   .seen_size = (seen != EMBED_NULL) ? seen_size : 0ULL, .errors = (errors != EMBED_NULL) ? errors : "",
                   .errors_size = (errors != EMBED_NULL) ? errors_size : 0ULL);
        EMBED_CALL(cli_test_runs_text_worker_internal.test_file_let_go, CliTestRunsTextWorkerCtx, .text = seen,
                   .size = seen_size);
    }
    EMBED_CALL(cli_test_runs_text_worker_internal.test_file_let_go, CliTestRunsTextWorkerCtx, .text = errors,
               .size = errors_size);
    platform_pool_pass_left(&pass);
}

// a file of the run's folder named for a share into `path`, sized for PATH_MAX_LEN
EMBED_INLINE void python_file(const TestPythonCtx *args)
{
    char name[64];
    VerbaLinea line = {name, EMBED_SIZEOF(name), 0ULL};
    mmgr_line_put(&line, args->stem);
    mmgr_line_decimal(&line, args->share, 1u);
    mmgr_line_put(&line, args->extension);
    mmgr_line_finish(&line);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->run->scratch, .relative = name, .joined = args->path);
}

// What one call of cli_python_workers_start works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    Words words;
    char path[PATH_TEXT];
} CliPythonWorkersStartCell;

// cli_python_workers_start, working in `cell`
static int cli_python_workers_start_with(const CliTestRunsRunCtx *args, CliPythonWorkersStartCell *cell)
{
    CliTestRun *run = args->run;
    int pytest = args->pytest;
    EMBED_CALL(toolchains_count_path.run_path, ToolchainsCountPathCfg, .path = cell->path,
               .size = EMBED_SIZEOF(cell->path));
    const PlatformSetting settings[2] = {{"PATH", cell->path}, {"PYTHONIOENCODING", "utf-8"}};
    for (unsigned int share = 0u; share < run->shares; share += 1u)
    {
        if (run->worker_count == CLI_TEST_WORKERS)
        {
            mmgr_line_put(args->err_msg, command_line_message("cargo-run.no-more-processes-run"));
            return 0;
        }
        CliTestWorker *const worker = &run->workers[run->worker_count];
        EMBED_CALL(python_file, TestPythonCtx, .run = run, .stem = "report-", .share = share, .extension = ".xml",
                   .path = worker->report);
        EMBED_CALL(python_file, TestPythonCtx, .run = run, .stem = "coverage-", .share = share, .extension = ".json",
                   .path = worker->covered);
        EMBED_CALL(python_file, TestPythonCtx, .run = run, .stem = "python-", .share = share, .extension = ".err",
                   .path = worker->errors);
        EMBED_CALL(python_file, TestPythonCtx, .run = run, .stem = "python-", .share = share, .extension = ".out",
                   .path = worker->seen);
        cell->words.count = 0u;
        cell->words.used = 0u;
        cell->words.full = 0;
        EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = &cell->words,
                   .word_text = args->python);
        if (pytest)
        {
            char junit[PATH_MAX_LEN + 16u];
            memor.cpy(
                &(MemoriaCfg){.dst = junit,
                              .src = "--junitxml=",
                              .bytes = cellul.len(&(CatenaFinitaCfg){.src = "--junitxml=", .cap = POOL_BYTES}) + 1u});
            memor.cpy(
                &(MemoriaCfg){.dst = junit + 11,
                              .src = worker->report,
                              .bytes = cellul.len(&(CatenaFinitaCfg){.src = worker->report, .cap = POOL_BYTES}) + 1u});
            const char *const head[4] = {"-c", s_cli_test_shim, worker->covered, run->root};
            const char *const module[2] = {"-m", "pytest"};
            for (unsigned int at = 0u; at < (args->cover ? 4u : 2u); at += 1u)
            {
                EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = &cell->words,
                           .word_text = args->cover ? head[at] : module[at]);
            }
            // the process starts in the run's root, and the code binds pytest to it as its rootdir. Thus the ids that
            // its lines and its report give are the ids that the run got. That holds though a folder above contains a
            // configuration of its own
            const char *const words[8] = {
                "-v", "-p", "no:cacheprovider", "--tb=short", "-o", "junit_family=xunit1", "--rootdir=.", junit};
            for (unsigned int at = 0u; at < 8u; at += 1u)
            {
                EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = &cell->words,
                           .word_text = words[at]);
            }
        }
        else
        {
            const char *const words[3] = {"-m", "unittest", "-v"};
            for (unsigned int at = 0u; at < 3u; at += 1u)
            {
                EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = &cell->words,
                           .word_text = words[at]);
            }
        }
        for (unsigned int at = 0u; at < run->share_size[share]; at += 1u)
        {
            const char *const id = run->supplied[run->order[run->share_from[share] + at]];
            if (pytest)
            {
                EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = &cell->words,
                           .word_text = id);
            }
            else
            {
                EMBED_CALL(cli_test_runs_internal.test_dot, CliTestRunsCtx, .words = &cell->words, .id = id);
            }
        }
        worker->run = run;
        worker->index = run->worker_count;
        worker->cargo = 0;
        worker->pytest = pytest;
        worker->seen_count = 0u;
        worker->named = run->share_from[share];
        worker->named_count = run->share_size[share];
        const int started =
            EMBED_CALL(words_err_msg_internal.spawn_as, WordsErrMsgCtx, .priority = PLATFORM_PRIORITY_GUEST,
                       .spawned = &worker->spawned, .words = cell->words.word_text, .folder = run->root,
                       .settings = settings, .count = 2u, .detached = 1, .err_msg = args->err_msg);
        run->worker_count += started ? 1u : 0u;
        if (!started)
        {
            return 0;
        }
        EMBED_CALL(cli_test_runs_worker_line_internal.test_errors_start, CliTestRunsWorkerLineCtx, .worker = worker);
        worker->thread = (Thread){python_worker, worker, PLATFORM_PRIORITY_WORK, {0}, 0u};
        if (!EMBED_CALL(thread_internal.job_start, ThreadCtx, .thread = &worker->thread))
        {
            python_worker(worker);
        }
    }
    return 1;
}

static int cli_python_workers_start(const CliTestRunsRunCtx *args)
{
    CliPythonWorkersStartCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_tests_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    const int done = cli_python_workers_start_with(args, cell);
    g_platform_guard->buf_release(cell, g_tests_owner);
    return done;
}

// A run's Rust tests. That is the targets that the given tests reach, and a cargo test started for each on
// a thread of its own. The code reads the harness's report: each result as the harness prints it, and each failure's
// message and place. Also the first error of a build that failed

// A target that the given tests reach: its first test found, and how many tests it has. Also the tests of it that the
// run asks for, by their places among those found, and whether the run named each one
typedef struct
{
    unsigned int first;
    unsigned int total;
    unsigned int first_at;
    unsigned int count;
    int named;
} CliCargoGroup;
// the longest list of names that a run gives the harness, in characters. Past it a target runs whole, and the code
// reports only the results that the run asked for
#define CLI_CARGO_NAMES_MAX 16000ULL

static CliCargoTests s_tests;
// the run's targets, the tests asked for in their targets' order, and each test's target. That is one take of the run
// sized to the tests found, kept until the run's workers start
static char *s_run_cell;
static CliCargoGroup *s_groups;
static unsigned int *s_order;

// the run's take sized to the tests found: the targets, the order and each test's target after
EMBED_INLINE void run_cell_take(void)
{
    const unsigned long long found = s_tests.count;
    s_run_cell = g_platform_guard->temporary_buf_alloc(
        found * (EMBED_SIZEOF(CliCargoGroup) + (2ULL * EMBED_SIZEOF(unsigned int))), g_cargo_owner);
    s_groups = (CliCargoGroup *)s_run_cell;
    s_order = (unsigned int *)(s_run_cell + (found * EMBED_SIZEOF(CliCargoGroup)));
}

// the run's take given back
EMBED_INLINE void run_cell_release(void)
{
    g_platform_guard->buf_release(s_run_cell, g_cargo_owner);
    s_run_cell = EMBED_NULL;
    s_groups = EMBED_NULL;
    s_order = EMBED_NULL;
}

typedef struct
{
    const CliCargoFound *one;
    const CliCargoFound *other;
    const char *const *supplied;
    unsigned int count;
    const char *text;
    const char *root;
    const CliTestWorker *worker;
    const char *path;
    char *out;
    CliTestWorker *worker_out;
    const char *errors;
    unsigned long long size;
    Words *words;
    const CliCargoTarget *target;
    CliTestRun *run;
    const CliCargoGroup *group;
    const char *cargo;
    VerbaLinea *err_msg;
} CargoRunCtx;
// whether two tests found are of one target of one manifest
EMBED_INLINE int run_same_target(const CargoRunCtx *args)
{
    const CliCargoFound *other = args->other;
    return (cellul.eq(&(CatenaFinitaCfg){.src = args->one->manifest, .other = other->manifest, .cap = POOL_BYTES})) &&
           (args->one->target.type == other->target.type) &&
           ((args->one->target.name == EMBED_NULL) ||
            (cellul.eq(
                &(CatenaFinitaCfg){.src = args->one->target.name, .other = other->target.name, .cap = POOL_BYTES})));
}

// whether `supplied`, `count` of them, contains `text`
EMBED_INLINE int run_free(const CargoRunCtx *args)
{
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->supplied[at], .other = args->text, .cap = POOL_BYTES}))
        {
            return 1;
        }
    }
    return 0;
}

// the targets that the given tests reach: their count. Each has its given tests, whether the run gives all of its
// tests, and whether the run named each one
static unsigned int run_group(const CargoRunCtx *args)
{
    const char *root = args->root;
    unsigned int count = args->count;
    EMBED_CALL(cli_cargo_tests_table.cargo_find, CliCargoTestsCfg, .root = root, .tests = &s_tests);
    run_cell_take();
    if (s_run_cell == EMBED_NULL)
    {
        return 0u;
    }
    unsigned int groups = 0u;
    unsigned int *const group_of = s_order + s_tests.count;
    for (unsigned int at = 0u; at < s_tests.count; at += 1u)
    {
        unsigned int group = 0u;
        while ((group < groups) &&
               !EMBED_CALL(run_same_target, CargoRunCtx, .one = &s_tests.found[s_groups[group].first],
                           .other = &s_tests.found[at]))
        {
            group += 1u;
        }
        if (group == groups)
        {
            s_groups[groups] = (CliCargoGroup){at, 0u, 0u, 0u, 1};
            groups += 1u;
        }
        group_of[at] = group;
        s_groups[group].total += 1u;
    }
    unsigned int positioned = 0u;
    unsigned int group_count = 0u;
    for (unsigned int group = 0u; group < groups; group += 1u)
    {
        CliCargoGroup made = s_groups[group];
        made.first_at = positioned;
        for (unsigned int at = 0u; at < s_tests.count; at += 1u)
        {
            const CliCargoFound *const one = &s_tests.found[at];
            const int by_file =
                EMBED_CALL(run_free, CargoRunCtx, .supplied = args->supplied, .count = count, .text = one->test.file);
            if ((group_of[at] == group) &&
                (EMBED_CALL(run_free, CargoRunCtx, .supplied = args->supplied, .count = count, .text = one->test.id) ||
                 by_file))
            {
                s_order[positioned] = at;
                positioned += 1u;
                made.named = made.named && !by_file;
            }
        }
        made.count = positioned - made.first_at;
        if (made.count > 0u)
        {
            s_groups[group_count] = made;
            group_count += 1u;
        }
    }
    return group_count;
}

unsigned int cli_cargo_targets_free(const CliCargoTestsInputCfg *args)
{
    const unsigned int groups =
        EMBED_CALL(run_group, CargoRunCtx, .root = args->root, .supplied = args->supplied, .count = args->count);
    run_cell_release();
    return groups;
}

// a path that a panic or an error writes, as a path of the tree into `out`, sized for PATH_MAX_LEN. Where the path
// is not whole, it is from the workspace's folder
EMBED_INLINE void run_tree_path(const CargoRunCtx *args)
{
    const char *path = args->path;
    char full[PATH_MAX_LEN];
    // a drive with no separator after it is no root
    const unsigned long long top = EMBED_CALL(path_internal.top, CommandLinePathCtx, .path = path);
    const int whole = (top != 0ULL) && (top != 2ULL);
    if (whole)
    {
        memor.cpy(&(MemoriaCfg){
            .dst = full, .src = path, .bytes = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = POOL_BYTES}) + 1u});
    }
    else
    {
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->worker->workspace, .relative = path,
                   .joined = full);
    }
    EMBED_CALL(path_root_internal.relative, PathRootCtx, .root = args->worker->run->root, .path = full,
               .relative_out = args->out);
}

// a line of the harness's own received: the test's name and its outcome, reported where a test of the target is of that
// name
static void run_line(const CliWorkerTextSizeCfg *args)
{
    CliTestWorker *worker = args->worker;
    unsigned long long size = args->size;
    unsigned long long name = 0ULL;
    unsigned long long name_size = 0ULL;
    const char *outcome = EMBED_NULL;
    if (!EMBED_CALL(cli_cargo_report_line.cargo_result_line, CliCargoReportLineCfg, .line_text = args->text,
                    .size = size, .name = &name, .name_size = &name_size, .outcome = &outcome))
    {
        return;
    }
    CliTestRun *const run = worker->run;
    for (unsigned int at = worker->named; at < worker->named + worker->named_count; at += 1u)
    {
        const CliTestNamed *const test = &run->named[at];
        if ((cellul.len(&(CatenaFinitaCfg){.src = test->full, .cap = POOL_BYTES}) != name_size) ||
            (memor.cmp(&(MemoriaCfg){.src = test->full, .other = args->text + name, .bytes = name_size}) != 0))
        {
            continue;
        }
        if (EMBED_CALL(cli_test_runs_run_length_internal.test_visit, CliTestRunsRunLengthCtx, .run = run,
                       .worker_u32 = worker->index, .name = args->text + name, .length = name_size, .outcome = outcome))
        {
            EMBED_CALL(cli_test_runs_run_length_internal.test_outcome_count, CliTestRunsRunLengthCtx, .run = run,
                       .outcome = outcome);
        }
        EMBED_CALL(cli_test_runs_outcome_internal.test_result_emit, CliTestRunsOutcomeCtx, .worker = worker,
                   .id = test->id, .outcome = outcome, .message = "", .message_size = 0ULL, .file = EMBED_NULL,
                   .line_i64 = -1LL, .seconds = 0.0);
        return;
    }
}

// a failure the harness reported reported where its test is one of the target's received as failed, at the place it
// panicked
static void run_failure_emit(const EachNameMessagePathLineCfg *args)
{
    const char *name = args->name;
    const char *message = args->message;
    unsigned long long message_size = args->message_size;
    const char *path = args->path;
    long long line = args->line;
    CliTestWorker *const worker = (CliTestWorker *)args->context;
    CliTestRun *const run = worker->run;
    const char *const seen_outcome =
        EMBED_CALL(cli_test_runs_run_length_internal.test_seen_outcome, CliTestRunsRunLengthCtx, .run = run,
                   .worker_u32 = worker->index, .name = name, .length = args->name_size);
    for (unsigned int at = worker->named;
         (seen_outcome != EMBED_NULL) &&
         (cellul.eq(&(CatenaFinitaCfg){.src = seen_outcome, .other = "failed", .cap = POOL_BYTES})) &&
         (at < worker->named + worker->named_count);
         at += 1u)
    {
        const CliTestNamed *const test = &run->named[at];
        if ((cellul.len(&(CatenaFinitaCfg){.src = test->full, .cap = POOL_BYTES}) != args->name_size) ||
            (memor.cmp(&(MemoriaCfg){.src = test->full, .other = name, .bytes = args->name_size}) != 0))
        {
            continue;
        }
        char file[PATH_MAX_LEN];
        const char *reported = test->file;
        long long reported_line = (long long)test->line;
        if (path != EMBED_NULL)
        {
            EMBED_CALL(run_tree_path, CargoRunCtx, .worker = worker, .path = path, .out = file);
            reported = file;
            // a line of a panic counts from 1, and the report counts from 0
            reported_line = (line > 0LL) ? line - 1LL : 0LL;
        }
        EMBED_CALL(cli_test_runs_outcome_internal.test_result_emit, CliTestRunsOutcomeCtx, .worker = worker,
                   .id = test->id, .outcome = "failed", .message = message, .message_size = message_size,
                   .file = reported, .line_i64 = reported_line, .seconds = 0.0);
        return;
    }
}

// a target that ran no test reports why: its build's first error fails each test given it
EMBED_INLINE void run_build_fail(const CargoRunCtx *args)
{
    CliTestWorker *worker = args->worker_out;
    unsigned long long size = args->size;
    char message[8192];
    char path[PATH_MAX_LEN];
    long long line = -1LL;
    unsigned long long length = 0ULL;
    if (!EMBED_CALL(cli_cargo_report_size.cargo_build_error, CliCargoReportSizeCfg, .output = args->errors,
                    .size = size, .error = message, .capacity = EMBED_SIZEOF(message), .length = &length, .path = path,
                    .line = &line))
    {
        path[0] = '\0';
        line = -1LL;
        EMBED_CALL(cli_cargo_report_size_text.cargo_last_line, CliCargoReportSizeTextCfg, .text = args->errors,
                   .size = size, .none = command_line_message("cargo-run.no-tests"), .out_out = message,
                   .capacity = EMBED_SIZEOF(message), .length = &length);
    }
    char file[PATH_MAX_LEN];
    if (path[0] != '\0')
    {
        EMBED_CALL(run_tree_path, CargoRunCtx, .worker = worker, .path = path, .out = file);
    }
    CliTestRun *const run = worker->run;
    for (unsigned int at = worker->named; at < worker->named + worker->named_count; at += 1u)
    {
        EMBED_CALL(cli_test_runs_run_length_internal.test_outcome_count, CliTestRunsRunLengthCtx, .run = run,
                   .outcome = "failed");
        const long long line_from_zero = (line > 0LL) ? line - 1LL : 0LL;
        EMBED_CALL(cli_test_runs_outcome_internal.test_result_emit, CliTestRunsOutcomeCtx, .worker = worker,
                   .id = run->named[at].id, .outcome = "failed", .message = message, .message_size = length,
                   .file = (path[0] != '\0') ? file : EMBED_NULL, .line_i64 = (path[0] != '\0') ? line_from_zero : -1LL,
                   .seconds = 0.0);
    }
    EMBED_CALL(cli_test_runs_run_text_internal.test_message_set, CliTestRunsRunTextCtx, .run = run, .text = message,
               .length = length);
}

// a cargo process read until it ends. The code reports each result as the harness prints it, and each failure as the
// process ends. It reports a build that failed for each test given the target
static void run_worker(void *context)
{
    CliTestWorker *const worker = (CliTestWorker *)context;
    EMBED_CALL(cli_test_runs_worker_line_internal.test_lines_read, CliTestRunsWorkerLineCtx, .worker = worker,
               .line_callback = run_line);
    EMBED_CALL(cli_test_runs_worker_line_internal.test_errors_wait, CliTestRunsWorkerLineCtx, .worker = worker);
    // the report of the worker reads its files into cells, and so it takes a pass of the pool. Where the pool closed,
    // the process ends, and the worker reports nothing
    PlatformPoolPass pass;
    if (!platform_pool_pass_entered(&pass))
    {
        return;
    }
    unsigned long long errors_size = 0ULL;
    unsigned long long seen_size = 0ULL;
    const char *const errors = EMBED_CALL(cli_test_runs_path_internal.test_file_read, CliTestRunsPathCtx,
                                          .path = worker->errors, .size_pointer = &errors_size);
    const char *const seen = EMBED_CALL(cli_test_runs_path_internal.test_file_read, CliTestRunsPathCtx,
                                        .path = worker->seen, .size_pointer = &seen_size);
    EMBED_CALL(cli_cargo_report_size_out.cargo_failures_each, CliCargoReportSizeOutCfg,
               .out = (seen != EMBED_NULL) ? seen : "", .size = seen_size, .each = run_failure_emit, .context = worker);
    if (!EMBED_CALL(cli_test_runs_run_length_internal.test_seen_any, CliTestRunsRunLengthCtx, .run = worker->run,
                    .worker_u32 = worker->index) &&
        !cli_test_stop())
    {
        EMBED_CALL(run_build_fail, CargoRunCtx, .worker_out = worker, .errors = (errors != EMBED_NULL) ? errors : "",
                   .size = errors_size);
    }
    EMBED_CALL(cli_test_runs_text_worker_internal.test_file_let_go, CliTestRunsTextWorkerCtx, .text = errors,
               .size = errors_size);
    EMBED_CALL(cli_test_runs_text_worker_internal.test_file_let_go, CliTestRunsTextWorkerCtx, .text = seen,
               .size = seen_size);
    platform_pool_pass_left(&pass);
}

// the words that request from Cargo a target alone, put after the words
EMBED_INLINE void run_target_words(const CargoRunCtx *args)
{
    Words *words = args->words;
    const char *const program_word = (args->target->type == CLI_CARGO_BIN) ? "--bin" : "--test";
    EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = words,
               .word_text = (args->target->type == CLI_CARGO_LIB) ? "--lib" : program_word);
    if (args->target->type != CLI_CARGO_LIB)
    {
        EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = words,
                   .word_text = args->target->name);
    }
}

// What one call of run_target_start works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    Words words;
    char path[PATH_TEXT];
} CliRunTargetStartCell;

// run_target_start, working in `cell`
EMBED_INLINE int run_target_start_with(const CargoRunCtx *args, CliRunTargetStartCell *cell)
{
    CliTestRun *run = args->run;
    const char *cargo = args->cargo;
    VerbaLinea *err_msg = args->err_msg;
    if (run->worker_count == CLI_TEST_WORKERS)
    {
        mmgr_line_put(err_msg, command_line_message("cargo-run.no-more-processes-run"));
        return 0;
    }
    // A worker reports only the tests that the run names for it. A target whose tests pass the run's room would run
    // tests that no one hears from, and so it does not start
    if (run->named_count + args->group->count > CLI_TEST_NAMED)
    {
        mmgr_line_put(err_msg, command_line_message("cargo-run.run-no-room-tests"));
        return 0;
    }
    CliTestWorker *const worker = &run->workers[run->worker_count];
    const CliCargoFound *const first = &s_tests.found[s_order[args->group->first_at]];
    char package[PATH_MAX_LEN];
    char folder[PATH_MAX_LEN];
    char manifest[PATH_MAX_LEN];
    const embed_word folder_size = cellul.len(&(CatenaFinitaCfg){.src = first->manifest, .cap = POOL_BYTES}) - 10u;
    VerbaLinea folder_line = {folder, EMBED_SIZEOF(folder), 0ULL};
    mmgr_line_put_n(&folder_line, first->manifest, folder_size);
    mmgr_line_finish(&folder_line);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = run->root, .relative = folder, .joined = package);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = run->root, .relative = first->manifest, .joined = manifest);
    EMBED_CALL(cli_cargo_report.cargo_workspace_get, CliCargoReportCfg, .root = run->root, .package = package,
               .workspace = worker->workspace);
    cell->words.count = 0u;
    cell->words.used = 0u;
    cell->words.full = 0;
    const char *const head[3] = {cargo, "test", "--package"};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = &cell->words,
                   .word_text = head[at]);
    }
    EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = &cell->words,
               .word_text = first->package);
    EMBED_CALL(run_target_words, CargoRunCtx, .words = &cell->words, .target = &first->target);
    const char *const middle[5] = {"--no-fail-fast", "--color", "never", "--manifest-path", manifest};
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = &cell->words,
                   .word_text = middle[at]);
    }
    EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = &cell->words,
               .word_text = "--");
    worker->named = run->named_count;
    unsigned long long names = 0ULL;
    for (unsigned int at = 0u; at < args->group->count; at += 1u)
    {
        const CliCargoFound *const one = &s_tests.found[s_order[args->group->first_at + at]];
        run->named[run->named_count] = (CliTestNamed){
            EMBED_CALL(cli_test_runs_run_text_internal.test_append, CliTestRunsRunTextCtx, .run = run,
                       .text = one->test.id,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = one->test.id, .cap = POOL_BYTES})),
            EMBED_CALL(cli_test_runs_run_text_internal.test_append, CliTestRunsRunTextCtx, .run = run,
                       .text = one->test.file,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = one->test.file, .cap = POOL_BYTES})),
            one->test.line,
            EMBED_CALL(cli_test_runs_run_text_internal.test_append, CliTestRunsRunTextCtx, .run = run,
                       .text = one->full,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = one->full, .cap = POOL_BYTES}))};
        run->named_count += 1u;
        names += cellul.len(&(CatenaFinitaCfg){.src = one->full, .cap = POOL_BYTES});
    }
    worker->named_count = run->named_count - worker->named;
    if ((args->group->count != args->group->total) && (names < CLI_CARGO_NAMES_MAX))
    {
        for (unsigned int at = worker->named; at < run->named_count; at += 1u)
        {
            EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = &cell->words,
                       .word_text = run->named[at].full);
        }
        EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = &cell->words,
                   .word_text = "--exact");
    }
    const char *const tail[3] = {"--show-output", "--color", "never"};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = &cell->words,
                   .word_text = tail[at]);
    }
    if (args->group->named)
    {
        EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = &cell->words,
                   .word_text = "--include-ignored");
    }
    EMBED_CALL(toolchains_count_path.run_path, ToolchainsCountPathCfg, .path = cell->path,
               .size = EMBED_SIZEOF(cell->path));
    const PlatformSetting settings[2] = {{"PATH", cell->path}, {"CARGO_TERM_COLOR", "never"}};
    worker->run = run;
    worker->index = run->worker_count;
    worker->cargo = 1;
    worker->pytest = 0;
    worker->seen_count = 0u;
    char name[64];
    VerbaLinea name_line = {name, EMBED_SIZEOF(name), 0ULL};
    mmgr_line_put(&name_line, "cargo-");
    mmgr_line_decimal(&name_line, worker->index, 1u);
    const unsigned long long stem = name_line.at;
    mmgr_line_put(&name_line, ".err");
    mmgr_line_finish(&name_line);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = run->scratch, .relative = name, .joined = worker->errors);
    name_line.at = stem;
    mmgr_line_put(&name_line, ".out");
    mmgr_line_finish(&name_line);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = run->scratch, .relative = name, .joined = worker->seen);
    const int started = EMBED_CALL(words_err_msg_internal.spawn_as, WordsErrMsgCtx, .priority = PLATFORM_PRIORITY_GUEST,
                                   .spawned = &worker->spawned, .words = cell->words.word_text, .folder = package,
                                   .settings = settings, .count = 2u, .detached = 1, .err_msg = err_msg);
    run->worker_count += started ? 1u : 0u;
    if (!started)
    {
        return 0;
    }
    EMBED_CALL(cli_test_runs_worker_line_internal.test_errors_start, CliTestRunsWorkerLineCtx, .worker = worker);
    worker->thread = (Thread){run_worker, worker, PLATFORM_PRIORITY_WORK, {0}, 0u};
    if (!EMBED_CALL(thread_internal.job_start, ThreadCtx, .thread = &worker->thread))
    {
        run_worker(worker);
    }
    return 1;
}

// the cargo test of one target started for its given tests, with the words that rust-analyzer gives an editor. A thread
// of its own reads it: 1, or 0 with why given
EMBED_INLINE int run_target_start(const CargoRunCtx *args)
{
    CliRunTargetStartCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_cargo_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    const int done = run_target_start_with(args, cell);
    g_platform_guard->buf_release(cell, g_cargo_owner);
    return done;
}

static int cli_cargo_workers_start(const CliTestRunsRunInputCtx *args)
{
    char cargo[PATH_MAX_LEN];
    if (!EMBED_CALL(executables_tool.program, ExecutablesToolCfg, .tool = "rust", .name = "cargo", .path = cargo,
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    const unsigned int groups =
        EMBED_CALL(run_group, CargoRunCtx, .root = args->run->root, .supplied = args->supplied, .count = args->count);
    int started = 1;
    unsigned int group = 0u;
    while (started && (group < groups))
    {
        started = EMBED_CALL(run_target_start, CargoRunCtx, .run = args->run, .group = &s_groups[group], .cargo = cargo,
                             .err_msg = args->err_msg);
        group += 1u;
    }
    // each worker took its tests' names into the run. The tests found and the run's take go back once every worker
    // starts
    run_cell_release();
    CliCargoPiece *piece = s_tests.pieces;
    while (piece != EMBED_NULL)
    {
        CliCargoPiece *const next = piece->next;
        g_platform_guard->buf_release(piece, g_cargo_owner);
        piece = next;
    }
    g_platform_guard->buf_release(s_tests.found, g_cargo_owner);
    s_tests = (CliCargoTests){EMBED_NULL, 0u, 0u, EMBED_NULL, 0ULL, 0};
    return started;
}
