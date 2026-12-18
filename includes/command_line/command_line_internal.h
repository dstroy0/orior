// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// command_line_internal.h: what the sources of the command line share. That is its output and its errors, a line each,
// and the terminal's width. Also a text cut to a width and broken into lines, and a word quoted as the runner's shell
// words read it. Also the tree's jobs read, a job found by a word, the values that its words give, and the codes that
// it exits with
#ifndef COMMAND_LINE_INTERNAL_H
#define COMMAND_LINE_INTERNAL_H
#include "../callback_cfg/callback_cfg.h"
#include "catalog.h"
#include "command_line.h"
#include "embed_dispatch_layout.h"

typedef struct CommandLineCatalogCtx CommandLineCatalogCtx;
typedef struct CommandLineTextCtx CommandLineTextCtx;
typedef struct CommandLineTextEachCtx CommandLineTextEachCtx;
typedef struct CommandLineCatalogAmongCtx CommandLineCatalogAmongCtx;
typedef struct CommandLineRootCtx CommandLineRootCtx;
typedef struct CommandLineWordsCtx CommandLineWordsCtx;
typedef struct CommandLineWordsCountCtx CommandLineWordsCountCtx;
typedef struct CommandLineTextSizeCtx CommandLineTextSizeCtx;
typedef struct CommandLineOutCtx CommandLineOutCtx;
typedef struct CommandLineWordsCountMenuCtx CommandLineWordsCountMenuCtx;
typedef struct CommandLineOutErrMsgCtx CommandLineOutErrMsgCtx;
typedef struct CommandLineWordCtx CommandLineWordCtx;
typedef struct CommandLineOutErrMsgShellCtx CommandLineOutErrMsgShellCtx;
typedef struct CommandLineCatalogJobCtx CommandLineCatalogJobCtx;
typedef struct CommandLineCatalogMenuCtx CommandLineCatalogMenuCtx;
typedef struct CommandLineCommandLineCtx CommandLineCommandLineCtx;
typedef struct CommandLineNamedCtx CommandLineNamedCtx;
typedef struct CommandLineSizeCtx CommandLineSizeCtx;

// the code that a run exits with where a step could not start or gave no code. Also the code for words that the program
// does not take
#define NO_CODE 1
#define WRONG 2

// the max jobs the catalog the command line reads contains
#define LINE_JOBS 4096u

// `size` bytes of `text` written as a line of the output, and of the errors; and the same of a text ended by a 0
// (command_line.c)
void command_line_out_line(const CommandLineTextSizeCtx *args);
void command_line_err_line(const CommandLineTextSizeCtx *args);
void command_line_out(const CommandLineCommandLineCtx *args);
void command_line_err(const CommandLineCommandLineCtx *args);
// the terminal's width, COLUMNS where it is 40 or more, else 100
unsigned int command_line_width(void);
// `size` bytes of `text` cut to `max` characters, written into `out`, with `...` at the end where the code cut it
// (command_line.c)
void command_line_cut(const CommandLineTextSizeCtx *args);
// a text broken into lines of at max `max` characters at whitespace, each led by `lead`, and each passed to `each`
// (command_line.c)
void command_line_wrap(const CommandLineTextCtx *args);
// a word written quoted so the runner's shell words give it back whole; and whether `text` contains `word`, case aside
// as ASCII has it
void command_line_quoted_word(const CommandLineOutCtx *args);
int command_line_contains_word(const CommandLineCommandLineCtx *args);
// the tree's jobs read into the catalog's cell, stored until the next read
Catalog *command_line_catalog(const CommandLineWordCtx *args);
// the job that a word names among the jobs of `catalog` at `among`, `among_count` of them, or among every one where
// `among` is NULL. The word names the job whose id it is. Else it names the only job whose id ends in it after a slash,
// or whose title it is. Returns its place, or CATALOG_NONE with why given
unsigned int command_line_job_by_name(const CommandLineCatalogAmongCtx *args);
// the values that a run's `count` words give the job at `job`: `key=value` for each, with both kept where a key comes
// twice. The words after `--` are the job's free words, quoted. Every param that no word gives takes its default.
// Returns 1, or 0 with why given
int command_line_job_values(const CommandLineCatalogCtx *args);
// what a stage job works on: the second part of its file's path, into `subject`, sized for NAME_MAX_LEN
void command_line_job_subject(const CommandLineCatalogJobCtx *args);

// the tree's tests listed, each with its line, or as JSON with `--json`. Returns the code to exit with
// (command_line_jobs.c)
int command_line_tests_list(const CommandLineRootCtx *args);
// the tree's jobs listed, those that contain `word` where the call has one. Returns the code to exit with
// (command_line_jobs.c)
int command_line_jobs_list(const CommandLineWordCtx *args);
// a job displayed (command_line_jobs.c)
void command_line_job_show(const CommandLineRootCtx *args);
// a job run here, reported to the window where a terminal of the window's started this. Returns the code to exit with
// (command_line_jobs.c)
int command_line_job_run(const CommandLineRootCtx *args);

// the jobs of the menu's groups, with their places in the catalog into `list_entries`, sized for LINE_JOBS. Returns
// their count (command_line_menus.c)
unsigned int command_line_menu_jobs(const CommandLineCatalogMenuCtx *args);
// a menu's commands, and the jobs of a menu of jobs, listed as `imp <menu>` alone shows them. Its jobs come from the
// tree at `root`, NULL where there is none. Returns the code to exit with (command_line_menus.c)
int command_line_menu_lines(const CommandLineWordCtx *args);
// a job of a menu of jobs, displayed as the window shows it when a person chooses it. Returns the code to exit with
// (command_line_menus.c)
int command_line_menu_job(const CommandLineWordsCountMenuCtx *args);

// the keys of the bridge listed, those that contain `word` where the call has one, or the one that it names, displayed
// whole. Returns the code to exit with (command_line_bridge.c)
int command_line_bridge_words(const CommandLineWordCtx *args);

// the help, made from the menus, written into `out` (command_line_help.c)
void command_line_help(const CommandLineOutErrMsgShellCtx *args);
// the width that the code wraps the help's lines to
#define HELP_WIDTH 100ULL
// `text` broken at spaces into lines of at max `width` characters, each passed to `each`. Each line after the first
// gets `indent` more. A word wider than the width stands alone on its line (command_line_help.c)
void command_line_help_wrap(const CommandLineTextEachCtx *args);
// the keys of every command that has some, by menu (command_line_help.c)
void command_line_keys(void);
// the words that can follow the menu `menu` (command_line_help.c)
void command_line_next_words(const CommandLineNamedCtx *args);
// the completion script for `shell`, written into `out`: 1, or 0 with why given (command_line_help.c)
int command_line_completions(const CommandLineOutErrMsgShellCtx *args);

// a command the command line runs itself, in the terminal: the code to exit with (command_line_console.c)
int command_line_console(const CommandLineWordsCountCtx *args);
// a setting of the tree of commands, as the node's `args_text` takes it: its key is the chain `command`, and its words
// are its value. The code writes the value to orior's settings.json, and sends it as it is to the window open on the
// tree. The window takes it into what it draws with, and reads no file for it. With no words, it writes out the value
// that the settings hold now. Returns the code to exit with (command_line_console.c)
int command_line_console_setting(const CommandLineWordsCountCtx *args);
// `imp edit search [--case] [--word] [--regex] <text>`: every line in the tree's files that contains the text, as
// path:line:column: line. Returns the code to exit with, 1 where no line does, as grep exits (command_line_search.c)
int command_line_console_search(const CommandLineWordsCountCtx *args);
// a word that names a file of the tree, as path, path:line or path:line:column. The call writes the path in the tree,
// and what follows it, into `out`. Returns 1 where it names one, and 0 with why given where it names a file outside the
// tree. Returns -1 where it names no file (command_line_console.c)
int command_line_file_word(const CommandLineOutCtx *args);

// the commands of `imp file` and `imp run` that work on plugins and toolchains. Each returns the code to exit with
// (command_line_tools.c, command_line_toolchains.c)
int plugins_list(void);
int command_line_new_plugin(const CommandLineWordsCountCtx *args);
int command_line_toolchains_words(const CommandLineWordsCountCtx *args);
// the words of the command line that are programs of their own: `write-raised`, `tessera-raised`, `deploy`,
// `libraries` and `sea`, where `first` is one. Returns 1 with the code to exit with into `code`, or 0 where it is none
// of them (command_line_programs.c)
int command_line_line_program(const CommandLineWordsCtx *args);
// the toolchain that `add` describes, added: its name, then each flag and its value. Returns 1 with a report of the
// addition into `out`, or 0 with why given (command_line_tools.c)
int command_line_toolchain_add(const CommandLineOutErrMsgCtx *args);
// the commands of `imp file` and `imp run` that work on files and repositories. Each returns the code to exit with
// (command_line_files.c, command_line_clone.c)
int command_line_run_file_words(const CommandLineWordsCountCtx *args);
int command_line_clone_words(const CommandLineWordsCountCtx *args);
int command_line_validate_files(const CommandLineWordsCountCtx *args);
int command_line_format_files(const CommandLineWordsCountCtx *args);

struct CommandLineCatalogCtx
{
    const Catalog *catalog;
    VerbaLinea *err_msg;
    unsigned int job;
    const char *const *words;
    unsigned int count;
    Values *values;
};

struct CommandLineTextCtx
{
    const char *text;
    unsigned long long size;
    unsigned long long max;
    const char *lead;
    void (*each)(const EachLineSizeCfg *args);
    void *context;
};

struct CommandLineTextEachCtx
{
    const char *text;
    void (*each)(const EachLineSizeCfg *args);
    void *context;
    unsigned long long width;
    unsigned long long indent;
};

struct CommandLineCatalogAmongCtx
{
    const Catalog *catalog;
    const unsigned int *among;
    unsigned int among_count;
    const char *name;
    VerbaLinea *err_msg;
};

struct CommandLineRootCtx
{
    const char *root;
    const Catalog *catalog;
    unsigned int job;
    const char *const *words;
    unsigned int count;
};

struct CommandLineWordsCtx
{
    const char *const *words;
    unsigned int count;
    const char *named;
    const char *first;
    int *code;
};

struct CommandLineWordsCountCtx
{
    const char *const *words;
    unsigned int count;
    const char *named;
    const char *command;
    const char *args_text;
};

struct CommandLineTextSizeCtx
{
    const char *text;
    unsigned long long size;
    unsigned long long max;
    VerbaLinea *out;
};

struct CommandLineOutCtx
{
    VerbaLinea *out;
    const char *word_text;
    VerbaLinea *err_msg;
    const char *named;
};

struct CommandLineWordsCountMenuCtx
{
    const char *const *words;
    unsigned int count;
    unsigned int menu;
    const char *named;
};

struct CommandLineOutErrMsgCtx
{
    VerbaLinea *out;
    VerbaLinea *err_msg;
    const char *const *words;
    unsigned int count;
};

struct CommandLineWordCtx
{
    const char *word_text;
    const char *root;
    unsigned int menu;
};

struct CommandLineOutErrMsgShellCtx
{
    VerbaLinea *out;
    VerbaLinea *err_msg;
    const char *shell;
};

struct CommandLineCatalogJobCtx
{
    const Catalog *catalog;
    unsigned int job;
    char *subject;
};

struct CommandLineCatalogMenuCtx
{
    const Catalog *catalog;
    unsigned int menu;
    unsigned int *list_entries;
};

struct CommandLineCommandLineCtx
{
    const char *text;
    const char *word_text;
};

struct CommandLineNamedCtx
{
    const char *named;
    const char *menu_word;
};

struct CommandLineSizeCtx
{
    unsigned long long size;
    const char *body;
};

typedef struct
{
    void (*out_line)(const CommandLineTextSizeCtx *args);
    void (*err_line)(const CommandLineTextSizeCtx *args);
    void (*cut)(const CommandLineTextSizeCtx *args);
} CommandLineTextSizeNs;
EMBED_TABLE_LAYOUT(CommandLineTextSizeNs, out_line, err_line, cut);
EMBED_TABLE_STORAGE CommandLineTextSizeNs command_line_text_size_internal EMBED_UNUSED = {
    .out_line = command_line_out_line,
    .err_line = command_line_err_line,
    .cut = command_line_cut,
};

typedef struct
{
    void (*out)(const CommandLineCommandLineCtx *args);
    void (*err)(const CommandLineCommandLineCtx *args);
    int (*contains_word)(const CommandLineCommandLineCtx *args);
} CommandLineNsTable;
EMBED_TABLE_LAYOUT(CommandLineNsTable, out, err, contains_word);
EMBED_TABLE_STORAGE CommandLineNsTable command_line_internal EMBED_UNUSED = {
    .out = command_line_out,
    .err = command_line_err,
    .contains_word = command_line_contains_word,
};

typedef struct
{
    void (*wrap)(const CommandLineTextCtx *args);
} CommandLineTextNs;
EMBED_TABLE_LAYOUT(CommandLineTextNs, wrap);
EMBED_TABLE_STORAGE CommandLineTextNs command_line_text_internal EMBED_UNUSED = {
    .wrap = command_line_wrap,
};

typedef struct
{
    void (*quoted_word)(const CommandLineOutCtx *args);
    int (*file_word)(const CommandLineOutCtx *args);
} CommandLineOutNs;
EMBED_TABLE_LAYOUT(CommandLineOutNs, quoted_word, file_word);
EMBED_TABLE_STORAGE CommandLineOutNs command_line_out_internal EMBED_UNUSED = {
    .quoted_word = command_line_quoted_word,
    .file_word = command_line_file_word,
};

typedef struct
{
    Catalog *(*catalog)(const CommandLineWordCtx *args);
    int (*jobs_list)(const CommandLineWordCtx *args);
    int (*menu_lines)(const CommandLineWordCtx *args);
    int (*bridge_words)(const CommandLineWordCtx *args);
} CommandLineWordNs;
EMBED_TABLE_LAYOUT(CommandLineWordNs, catalog, jobs_list, menu_lines, bridge_words);
EMBED_TABLE_STORAGE CommandLineWordNs command_line_word_internal EMBED_UNUSED = {
    .catalog = command_line_catalog,
    .jobs_list = command_line_jobs_list,
    .menu_lines = command_line_menu_lines,
    .bridge_words = command_line_bridge_words,
};

typedef struct
{
    unsigned int (*job_by_name)(const CommandLineCatalogAmongCtx *args);
} CommandLineCatalogAmongNs;
EMBED_TABLE_LAYOUT(CommandLineCatalogAmongNs, job_by_name);
EMBED_TABLE_STORAGE CommandLineCatalogAmongNs command_line_catalog_among_internal EMBED_UNUSED = {
    .job_by_name = command_line_job_by_name,
};

typedef struct
{
    int (*job_values)(const CommandLineCatalogCtx *args);
} CommandLineCatalogNs;
EMBED_TABLE_LAYOUT(CommandLineCatalogNs, job_values);
EMBED_TABLE_STORAGE CommandLineCatalogNs command_line_catalog_internal EMBED_UNUSED = {
    .job_values = command_line_job_values,
};

typedef struct
{
    void (*job_subject)(const CommandLineCatalogJobCtx *args);
} CommandLineCatalogJobNs;
EMBED_TABLE_LAYOUT(CommandLineCatalogJobNs, job_subject);
EMBED_TABLE_STORAGE CommandLineCatalogJobNs command_line_catalog_job_internal EMBED_UNUSED = {
    .job_subject = command_line_job_subject,
};

typedef struct
{
    int (*tests_list)(const CommandLineRootCtx *args);
    void (*job_show)(const CommandLineRootCtx *args);
    int (*job_run)(const CommandLineRootCtx *args);
} CommandLineRootNs;
EMBED_TABLE_LAYOUT(CommandLineRootNs, tests_list, job_show, job_run);
EMBED_TABLE_STORAGE CommandLineRootNs command_line_root_internal EMBED_UNUSED = {
    .tests_list = command_line_tests_list,
    .job_show = command_line_job_show,
    .job_run = command_line_job_run,
};

typedef struct
{
    unsigned int (*menu_jobs)(const CommandLineCatalogMenuCtx *args);
} CommandLineCatalogMenuNs;
EMBED_TABLE_LAYOUT(CommandLineCatalogMenuNs, menu_jobs);
EMBED_TABLE_STORAGE CommandLineCatalogMenuNs command_line_catalog_menu_internal EMBED_UNUSED = {
    .menu_jobs = command_line_menu_jobs,
};

typedef struct
{
    int (*menu_job)(const CommandLineWordsCountMenuCtx *args);
} CommandLineWordsCountMenuNs;
EMBED_TABLE_LAYOUT(CommandLineWordsCountMenuNs, menu_job);
EMBED_TABLE_STORAGE CommandLineWordsCountMenuNs command_line_words_count_menu_internal EMBED_UNUSED = {
    .menu_job = command_line_menu_job,
};

typedef struct
{
    void (*help)(const CommandLineOutErrMsgShellCtx *args);
    int (*completions)(const CommandLineOutErrMsgShellCtx *args);
} CommandLineOutErrMsgShellNs;
EMBED_TABLE_LAYOUT(CommandLineOutErrMsgShellNs, help, completions);
EMBED_TABLE_STORAGE CommandLineOutErrMsgShellNs command_line_out_err_msg_shell_internal EMBED_UNUSED = {
    .help = command_line_help,
    .completions = command_line_completions,
};

typedef struct
{
    void (*help_wrap)(const CommandLineTextEachCtx *args);
} CommandLineTextEachNs;
EMBED_TABLE_LAYOUT(CommandLineTextEachNs, help_wrap);
EMBED_TABLE_STORAGE CommandLineTextEachNs command_line_text_each_internal EMBED_UNUSED = {
    .help_wrap = command_line_help_wrap,
};

typedef struct
{
    void (*next_words)(const CommandLineNamedCtx *args);
} CommandLineNamedNsTable;
EMBED_TABLE_LAYOUT(CommandLineNamedNsTable, next_words);
EMBED_TABLE_STORAGE CommandLineNamedNsTable command_line_named_internal EMBED_UNUSED = {
    .next_words = command_line_next_words,
};

typedef struct
{
    int (*console)(const CommandLineWordsCountCtx *args);
    int (*console_setting)(const CommandLineWordsCountCtx *args);
    int (*console_search)(const CommandLineWordsCountCtx *args);
    int (*new_plugin)(const CommandLineWordsCountCtx *args);
    int (*toolchains_words)(const CommandLineWordsCountCtx *args);
    int (*run_file_words)(const CommandLineWordsCountCtx *args);
    int (*clone_words)(const CommandLineWordsCountCtx *args);
    int (*validate_files)(const CommandLineWordsCountCtx *args);
    int (*format_files)(const CommandLineWordsCountCtx *args);
} CommandLineWordsCountNs;
EMBED_TABLE_LAYOUT(CommandLineWordsCountNs, console, console_setting, console_search, new_plugin, toolchains_words,
                   run_file_words, clone_words, validate_files, format_files);
EMBED_TABLE_STORAGE CommandLineWordsCountNs command_line_words_count_internal EMBED_UNUSED = {
    .console = command_line_console,
    .console_setting = command_line_console_setting,
    .console_search = command_line_console_search,
    .new_plugin = command_line_new_plugin,
    .toolchains_words = command_line_toolchains_words,
    .run_file_words = command_line_run_file_words,
    .clone_words = command_line_clone_words,
    .validate_files = command_line_validate_files,
    .format_files = command_line_format_files,
};

typedef struct
{
    int (*line_program)(const CommandLineWordsCtx *args);
} CommandLineWordsNs;
EMBED_TABLE_LAYOUT(CommandLineWordsNs, line_program);
EMBED_TABLE_STORAGE CommandLineWordsNs command_line_words_internal EMBED_UNUSED = {
    .line_program = command_line_line_program,
};

typedef struct
{
    int (*toolchain_add)(const CommandLineOutErrMsgCtx *args);
} CommandLineOutErrMsgNs;
EMBED_TABLE_LAYOUT(CommandLineOutErrMsgNs, toolchain_add);
EMBED_TABLE_STORAGE CommandLineOutErrMsgNs command_line_out_err_msg_internal EMBED_UNUSED = {
    .toolchain_add = command_line_toolchain_add,
};

#endif
