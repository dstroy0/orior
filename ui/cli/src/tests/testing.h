// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// testing.h: a tree's tests as the window lists them. The call finds a tree's Python tests as pytest and unittest find
// them, with no setup. It takes each file named `test_*.py`, `*_test.py` or `test*.py`, and in it each function whose
// name starts with `test`. Also each such method of a class whose name starts with `Test` and that sets no `__init__`,
// and each such method of a class that inherits a `TestCase`.
//
// The tree can give pytest its own rules, in `pytest.ini`, `pyproject.toml`'s `[tool.pytest.ini_options]`, `tox.ini` or
// `setup.cfg`. Then the call reads its `testpaths`, `python_files`, `python_classes` and `python_functions` in place of
// these. The call does not search the folders of environments, of a build's output and of caches. It also skips a file
// larger than 2 MiB, or one that is not UTF-8.
//
// A test has the name that pytest gives it, `path::Class::name`. A Rust test has the name that impero gives one, with
// its file first, `src/files.rs::listing::name` (testing.c, testing_found.c).
#ifndef TESTING_H
#define TESTING_H
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/machine/state.h"
#include "embed_dispatch_layout.h"

typedef struct CliTestingRulesTextCfg CliTestingRulesTextCfg;
typedef struct CliTestingRulesCfg CliTestingRulesCfg;
typedef struct CliTestingRulesRuleSizeCfg CliTestingRulesRuleSizeCfg;
typedef struct CliTestingSizeCfg CliTestingSizeCfg;
typedef struct CliTestingRulesRuleCfg CliTestingRulesRuleCfg;
typedef struct CliTestingRootCfg CliTestingRootCfg;
typedef struct CliTestingCfg CliTestingCfg;

// A test: its name as pytest gives it, its file in the tree, and its class where it has one, EMBED_NULL where it has
// none. Also its own name, and the line its name is on, counted from 0
typedef struct
{
    const char *id;
    const char *file;
    const char *class_name;
    const char *name;
    unsigned int line;
} CliTest;

// a test written as the window reads one, `{"id", "file", "class", "name", "line"}`
void cli_test_write(const CliTestingCfg *args);

// the max values one of pytest's rules has, and the bytes all of them take
#define CLI_TEST_VALUES 64u
#define CLI_TEST_RULES_TEXT 8192u

// One of pytest's rules: its values, each where it starts in the rules' text, ended by a 0
typedef struct
{
    unsigned int value[CLI_TEST_VALUES];
    unsigned int count;
} CliTestRule;

// The rules that a tree gives pytest, or pytest's own where it gives none: the folders that the call searches, none for
// every one. Also what a file's, a class's and a function's names start with or match
typedef struct
{
    CliTestRule paths;
    CliTestRule files;
    CliTestRule classes;
    CliTestRule functions;
    char text[CLI_TEST_RULES_TEXT];
    unsigned int used;
} CliTestRules;

// pytest's own rules, into `rules`
void cli_test_rules_own(const CliTestingRulesCfg *args);
// a value of one of them
const char *cli_test_rule_value(const CliTestingRulesRuleCfg *args);
// the rules of `size` bytes of a configuration file's text, read from its `section`, as `[pytest]`. 1, or 0 where it
// has no such section
int cli_test_rules_in(const CliTestingRulesCfg *args);
// the rules that the tree at `root` gives, from the first of its configuration files that contains them, as pytest
// reads them (testing.c)
void cli_test_rules_get(const CliTestingRulesCfg *args);

// whether `size` bytes of `name` match the glob `pattern`, with its `*` any run of characters and its `?` any one
int cli_test_glob(const CliTestingSizeCfg *args);
// whether they match one of the values of `rule`. A value with neither matches where the name starts with it
int cli_test_by_name(const CliTestingRulesRuleSizeCfg *args);

typedef struct
{
    void *context;
    const CliTest *test;
} CliTestEachCfg;

// A test found, passed on with its texts retained while the call lasts
typedef void (*CliTestEach)(const CliTestEachCfg *args);

// the tests of one Python file, `size` bytes of its text, at `file` in the tree, each passed to `each` in the order of
// their lines (testing_found.c)
void cli_tests_in(const CliTestingRulesTextCfg *args);
// the Python tests of the tree at `root`, file by file in the order of their paths. Each goes to `each` as the search
// of the call finds it
void cli_tests_python_find(const CliTestingRootCfg *args);
// its Python tests, then its Rust tests as cargo_tests.h finds them, each passed to `each` as the search of the call
// finds it
void cli_tests_find(const CliTestingRootCfg *args);

struct CliTestingRulesTextCfg
{
    const CliTestRules *rules_read;
    const char *text;
    unsigned long long size;
    const char *file;
    CliTestEach each;
    void *context;
};

struct CliTestingRulesCfg
{
    CliTestRules *rules;
    const char *text;
    unsigned long long size;
    const char *section;
    const char *root;
};

struct CliTestingRulesRuleSizeCfg
{
    const CliTestRules *rules_read;
    const CliTestRule *rule;
    unsigned long long size;
    const char *name;
};

struct CliTestingSizeCfg
{
    unsigned long long size;
    const char *pattern;
    const char *name;
};

struct CliTestingRulesRuleCfg
{
    const CliTestRules *rules_read;
    const CliTestRule *rule;
    unsigned int at;
};

struct CliTestingRootCfg
{
    const char *root;
    CliTestEach each;
    void *context;
};

struct CliTestingCfg
{
    const CliTest *test;
    VerbaLinea *out;
};

typedef struct
{
    void (*test_write)(const CliTestingCfg *args);
} CliTestingNs;
EMBED_TABLE_LAYOUT(CliTestingNs, test_write);
EMBED_TABLE_STORAGE CliTestingNs cli_testing EMBED_UNUSED = {
    .test_write = cli_test_write,
};

typedef struct
{
    void (*test_rules_own)(const CliTestingRulesCfg *args);
    int (*test_rules_in)(const CliTestingRulesCfg *args);
    void (*test_rules_get)(const CliTestingRulesCfg *args);
} CliTestingRulesNs;
EMBED_TABLE_LAYOUT(CliTestingRulesNs, test_rules_own, test_rules_in, test_rules_get);
EMBED_TABLE_STORAGE CliTestingRulesNs cli_testing_rules EMBED_UNUSED = {
    .test_rules_own = cli_test_rules_own,
    .test_rules_in = cli_test_rules_in,
    .test_rules_get = cli_test_rules_get,
};

typedef struct
{
    const char *(*test_rule_value)(const CliTestingRulesRuleCfg *args);
} CliTestingRulesRuleNs;
EMBED_TABLE_LAYOUT(CliTestingRulesRuleNs, test_rule_value);
EMBED_TABLE_STORAGE CliTestingRulesRuleNs cli_testing_rules_rule EMBED_UNUSED = {
    .test_rule_value = cli_test_rule_value,
};

typedef struct
{
    int (*test_glob)(const CliTestingSizeCfg *args);
} CliTestingSizeNs;
EMBED_TABLE_LAYOUT(CliTestingSizeNs, test_glob);
EMBED_TABLE_STORAGE CliTestingSizeNs cli_testing_size EMBED_UNUSED = {
    .test_glob = cli_test_glob,
};

typedef struct
{
    int (*test_by_name)(const CliTestingRulesRuleSizeCfg *args);
} CliTestingRulesRuleSizeNs;
EMBED_TABLE_LAYOUT(CliTestingRulesRuleSizeNs, test_by_name);
EMBED_TABLE_STORAGE CliTestingRulesRuleSizeNs cli_testing_rules_rule_size EMBED_UNUSED = {
    .test_by_name = cli_test_by_name,
};

typedef struct
{
    void (*tests_in)(const CliTestingRulesTextCfg *args);
} CliTestingRulesTextNs;
EMBED_TABLE_LAYOUT(CliTestingRulesTextNs, tests_in);
EMBED_TABLE_STORAGE CliTestingRulesTextNs cli_testing_rules_text EMBED_UNUSED = {
    .tests_in = cli_tests_in,
};

typedef struct
{
    void (*tests_python_find)(const CliTestingRootCfg *args);
    void (*tests_find)(const CliTestingRootCfg *args);
} CliTestingRootNs;
EMBED_TABLE_LAYOUT(CliTestingRootNs, tests_python_find, tests_find);
EMBED_TABLE_STORAGE CliTestingRootNs cli_testing_root EMBED_UNUSED = {
    .tests_python_find = cli_tests_python_find,
    .tests_find = cli_tests_find,
};

// The tests pane as the window lists it (tests_pane.c). It holds the tree's tests by file, in rows. Each test has its
// last outcome as a run reports it on a thread of the run's own. Also the current run, the summary of the last, and the
// coverage of the last run that recorded it. The pane does not add a test that a run reports and that the finder did
// not list.
//
// a test's outcomes, in the order that picks the worst of a file's tests: running, failed, passed, skipped, not run
#define CLI_TESTS_NONE 0u
#define CLI_TESTS_RUNNING 1u
#define CLI_TESTS_FAILED 2u
#define CLI_TESTS_PASSED 3u
#define CLI_TESTS_SKIPPED 4u
// the rows: a file, a test, a failed test's message, the coverage's head and a file's coverage
#define CLI_TESTS_ROW_FILE 0u
#define CLI_TESTS_ROW_TEST 1u
#define CLI_TESTS_ROW_MESSAGE 2u
#define CLI_TESTS_ROW_COVER_HEAD 3u
#define CLI_TESTS_ROW_COVER 4u
// the pane's actions: Run All, Run Failed, Coverage, Stop and the Parallel choice
#define CLI_TESTS_RUN 1u
#define CLI_TESTS_RUN_FAILED 2u
#define CLI_TESTS_COVER 3u
#define CLI_TESTS_STOP 4u
#define CLI_TESTS_PARALLEL 5u
// the max bytes of a summary with its end, and of a row's text with its end
#define CLI_TESTS_SUMMARY 320u
#define CLI_TESTS_ROW_TEXT ERR_MSG_MAX_LEN

// A row of the pane: its type, and the file's path in the tree. Also its name and the name's bytes. The name is a
// file's own, a test's label, a message's first line, or a coverage row's path. Then a file row's folder, the bytes of
// `path` before the name. Then the outcome, a file's worst or a test's own.
//
// Then a file row's counts of passed, failed and skipped tests. A coverage row has its lines that ran in `passed`, and
// those it missed in `failed`. Then whether a file row's tests show, and a test row's time in milliseconds, 0 where it
// did not run. Then the line that a press opens at: a failed test's where it failed, else where its text is. For a
// coverage row, that is its first missed line. Last, the row's own bytes that take a copy of its path and name
typedef struct
{
    unsigned int type;
    const char *path;
    const char *name;
    unsigned long long name_length;
    unsigned long long folder_length;
    unsigned int outcome;
    unsigned int passed;
    unsigned int failed;
    unsigned int skipped;
    int open;
    unsigned int milliseconds;
    unsigned long long line;
    char path_copied[CLI_TESTS_ROW_TEXT];
    char name_copied[CLI_TESTS_ROW_TEXT];
} CliTestsRow;

typedef struct CliTestsPaneCfg CliTestsPaneCfg;

// what wakes the window as a run reports, `woken`, from the run's thread. Also the Parallel choice read back from the
// saved `entries`, on where the store holds none
void cli_tests_pane_begin(const CliTestsPaneCfg *args);
// the tree's tests at `root` read anew, none where `root` is EMBED_NULL, with every outcome forgotten. Not while a run
// goes on
void cli_tests_pane_read(const CliTestsPaneCfg *args);
// whether the call read the tests
int cli_tests_pane_loaded(const CliTestsPaneCfg *args);
// how many rows there are; the row `at` into `row`: 1, or 0 past the last; and the file row `at` closed or opened
unsigned int cli_tests_pane_rows(const CliTestsPaneCfg *args);
int cli_tests_pane_row(const CliTestsPaneCfg *args);
void cli_tests_pane_toggle(const CliTestsPaneCfg *args);
// every test of the tree at `root` run, with the tests read anew first, and coverage recorded where `cover`. Where
// `failed`, the tests whose last outcome failed run again. They spread over the cores where the Parallel choice is on.
// 1, or 0 with why posted as a notice
int cli_tests_pane_run(const CliTestsPaneCfg *args);
// the current run stopped
void cli_tests_pane_stop(const CliTestsPaneCfg *args);
// whether a run goes on
int cli_tests_pane_running(const CliTestsPaneCfg *args);
// whether any test's last outcome failed
int cli_tests_pane_any_failed(const CliTestsPaneCfg *args);
// what a run reports, as test_runs.h passes it. A run's start marks as running the tests it got. A result sets its
// test's outcome, time and message. The coverage lists the files' lines. The end counts the run, and leaves no test
// running. The run's thread pushes each report on a ring, and wakes the window
void cli_tests_pane_event(const EachJsonSizeCfg *args);
// the reports that came, read into the rows on the window's thread: 1 where any came
int cli_tests_pane_changed(const CliTestsPaneCfg *args);
// whether there is a summary, of a run that goes on or that ended
int cli_tests_pane_said(const CliTestsPaneCfg *args);
// the summary into `text`, sized CLI_TESTS_SUMMARY. While a run goes on, it is the runner, its processes and the
// finished tests. After one, it is its counts and seconds, or why no test ran. The call returns the written bytes, 0
// where no run went. It sets `failed_out` where the run's end counted a failure
unsigned long long cli_tests_pane_summary(const CliTestsPaneCfg *args);
// whether a run spreads its files over the cores, and the choice set `on` or off and saved in orior's folder
int cli_tests_pane_parallel(const CliTestsPaneCfg *args);
void cli_tests_pane_parallel_set(const CliTestsPaneCfg *args);
struct CliTestsPaneCfg
{
    void (*woken)(void);
    const StateEntries *entries;
    const char *root;
    unsigned int at;
    CliTestsRow *row;
    int failed;
    int cover;
    char *text;
    int *failed_out;
    int on;
};

typedef struct
{
    void (*begin)(const CliTestsPaneCfg *args);
    void (*read)(const CliTestsPaneCfg *args);
    int (*loaded)(const CliTestsPaneCfg *args);
    unsigned int (*rows)(const CliTestsPaneCfg *args);
    int (*row)(const CliTestsPaneCfg *args);
    void (*toggle)(const CliTestsPaneCfg *args);
    int (*run)(const CliTestsPaneCfg *args);
    void (*stop)(const CliTestsPaneCfg *args);
    int (*running)(const CliTestsPaneCfg *args);
    int (*any_failed)(const CliTestsPaneCfg *args);
    int (*changed)(const CliTestsPaneCfg *args);
    int (*said)(const CliTestsPaneCfg *args);
    unsigned long long (*summary)(const CliTestsPaneCfg *args);
    int (*parallel)(const CliTestsPaneCfg *args);
    void (*parallel_set)(const CliTestsPaneCfg *args);
} CliTestsPaneNs;
EMBED_TABLE_LAYOUT(CliTestsPaneNs, begin, read, loaded, rows, row, toggle, run, stop, running, any_failed, changed,
                   said, summary, parallel, parallel_set);
EMBED_TABLE_STORAGE CliTestsPaneNs cli_tests_pane EMBED_UNUSED = {
    .begin = cli_tests_pane_begin,
    .read = cli_tests_pane_read,
    .loaded = cli_tests_pane_loaded,
    .rows = cli_tests_pane_rows,
    .row = cli_tests_pane_row,
    .toggle = cli_tests_pane_toggle,
    .run = cli_tests_pane_run,
    .stop = cli_tests_pane_stop,
    .running = cli_tests_pane_running,
    .any_failed = cli_tests_pane_any_failed,
    .changed = cli_tests_pane_changed,
    .said = cli_tests_pane_said,
    .summary = cli_tests_pane_summary,
    .parallel = cli_tests_pane_parallel,
    .parallel_set = cli_tests_pane_parallel_set,
};

#endif
