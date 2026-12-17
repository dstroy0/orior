// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// catalog.h: every job that the app can start, read from the tree at each request. The file catalog.c stores the jobs,
// catalog_lists.c takes their lists and texts, and catalog_read.c and catalog_jobs.c read them from the tree. The file
// catalog_scan.c reads what a file declares of itself
//
// Nothing here stores a list of sims, parts, programs, viewers or stages. The code reads each from the file that
// defines it. The sims come from the case in src/sims/run.sh, and the driver's parts from its own usage text. The
// viewers and the stage scripts come from where they are. A sim added to run.sh is a job at the next read of the
// catalog, and a job goes when its file goes
//
// A catalog stores its jobs, their params, steps and arguments, and every text they hold in the storage that its holder
// passes it. Thus the whole catalog and a run's one job each have a capacity of their own, and the code allocates
// nothing
#ifndef CATALOG_H
#define CATALOG_H
#include "cli_internal.h"
#include "embed_dispatch_layout.h"

typedef struct CliCatalogJobsMaxCfg CliCatalogJobsMaxCfg;
typedef struct CliCatalogTypeCfg CliCatalogTypeCfg;
typedef struct CliCatalogIdGroupCfg CliCatalogIdGroupCfg;
typedef struct CliCatalogTextProgramCfg CliCatalogTextProgramCfg;
typedef struct CliCatalogKeyTypeCfg CliCatalogKeyTypeCfg;
typedef struct CliCatalogFromCfg CliCatalogFromCfg;
typedef struct CliCatalogFromIndexCfg CliCatalogFromIndexCfg;
typedef struct CliCatalogIndexCfg CliCatalogIndexCfg;
typedef struct CliCatalogCellsCfg CliCatalogCellsCfg;
typedef struct CliCatalogKeyCfg CliCatalogKeyCfg;
typedef struct CliCatalogKeyValuesCfg CliCatalogKeyValuesCfg;
typedef struct CliCatalogCfg CliCatalogCfg;
typedef struct CliCatalogTextCfg CliCatalogTextCfg;
typedef struct CliCatalogChoiceCfg CliCatalogChoiceCfg;
typedef struct CliCatalogIdCfg CliCatalogIdCfg;
typedef struct CliCatalogRootCfg CliCatalogRootCfg;
typedef struct CliCatalogWordCfg CliCatalogWordCfg;
typedef struct CliCatalogTextValuesCfg CliCatalogTextValuesCfg;

// none: no text, no job
#define CLI_CATALOG_NONE 0xffffffffu

// how much of what a build does it prints as it runs. Where verbose, that is every command it runs, as it runs it. That
// is the first choice, and so the one that a build takes where the caller gives none. Where quiet, it is what its tools
// print of their own
#define CLI_TRACE "trace"
#define CLI_TRACE_VERBOSE "verbose"
#define CLI_TRACE_QUIET "quiet"

// How the code makes a step's argument list from the values given. Each type names the texts that it holds in turn:
//
// - LIT text: the text as it is
// - VALUE key: the value of a param, where the caller gives one
// - FLAG flag key: a flag and then the value of a param, where the caller gives one
// - EACH flag key: the flag before each value chosen of a param
// - WORDS key: the words of a param, split as a shell splits them. They come after `--` where the given text is not
//   empty and `separated` asks for the separator
// - ENV key: no argument. The value of a param, where the caller gives one, goes in the step's environment under the
//   param's key as the variable's name
// - AROUND before key after: the value of a param, where the caller gives one, between the two texts, as one word
// - WHEN key value: the words listed, where the param's value is the value named
// - SET variable value: no argument. The variable gets the value in the step's environment
// - SET_WHEN param value variable setting: no argument. The variable gets the setting where the param's value is the
//   value named
// - UNPATH name: no argument. The step's PATH loses the folders that hold the program named
// - ONLY key value: no argument. The step runs only where the param's value is the value named
// - INPUT key: no argument. The step runs only where the caller gives a value of the param
// - SET_FROM variable key: no argument. The value of a param, where the caller gives one, goes under the variable named
// - FORMAT text: the text with each {key} in it filled with that param's value, as one word
// - FLAG_BUT flag key but: a flag and then the value of a param, where the caller gives one other than the value named
// - ENV_BUT key but: no argument. The value of a param, where the caller gives one other than the value named, goes
//   under the param's key
// - FOLDER folder: no argument. The step runs in the folder named, a path in the tree, and not in its top folder
// - SOURCE_DATE: no argument. SOURCE_DATE_EPOCH gets the time of the commit that the tree is at, where the tree is in
//   git and the variable has no value
// - CROSS type: no argument. The C compiler and linker for the system and processor that the job's params choose go in
//   the step's environment, where they are another machine's. That is for a build of the type named
enum
{
    CLI_ARG_LIT,
    CLI_ARG_VALUE,
    CLI_ARG_FLAG,
    CLI_ARG_EACH,
    CLI_ARG_WORDS,
    CLI_ARG_ENV,
    CLI_ARG_AROUND,
    CLI_ARG_WHEN,
    CLI_ARG_SET,
    CLI_ARG_SET_WHEN,
    CLI_ARG_UNPATH,
    CLI_ARG_ONLY,
    CLI_ARG_INPUT,
    CLI_ARG_SET_FROM,
    CLI_ARG_FORMAT,
    CLI_ARG_FLAG_BUT,
    CLI_ARG_ENV_BUT,
    CLI_ARG_FOLDER,
    CLI_ARG_SOURCE_DATE,
    CLI_ARG_CROSS
};

// What a step runs: a bash script or a Python script by its path in the tree. Also a program that a build job writes
// under one of the build folders, by its name. Also the program `program` of the toolchain `tool`, and impero itself.
// Also the program that the job's build made, found once the steps before it end. That program runs with the PATH that
// a program opened on its own gets, where `system` asks for it
enum
{
    CLI_PROGRAM_BASH,
    CLI_PROGRAM_PYTHON,
    CLI_PROGRAM_BUILT,
    CLI_PROGRAM_TOOL,
    CLI_PROGRAM_ORIOR,
    CLI_PROGRAM_CREATED
};

// An argument: its type, its texts as its type names them, whether WORDS requires the separator, and the words WHEN
// lists, `words` of the list from `first`
typedef struct
{
    unsigned int type;
    unsigned int text[4];
    int separated;
    unsigned int first;
    unsigned int words;
} CliArg;

// A step: its program's type, and its texts: the script, the name or the toolchain, and the toolchain's program. Also
// whether a program that the build made runs with the system's PATH, and its arguments, `args` from `first`
typedef struct
{
    unsigned int program;
    unsigned int text;
    unsigned int tool_program;
    int system;
    unsigned int first;
    unsigned int args;
} CliStep;

// One input that a job takes: its key, and its type, the way that the app asks for it. That is one of `choices`,
// several of them, a file, a folder, a path to write, a word, or free words added to the end. Also its choices,
// `choices` of the list from `first`, its default, and whether the job needs it
typedef struct
{
    unsigned int key;
    const char *type;
    unsigned int first;
    unsigned int choices;
    unsigned int fallback;
    int required;
} CliParam;

// A job: its id, group, title, file and what it declares of itself, and its params and steps. Also what it writes for a
// reader to open: `"views"` where it writes pages, `"program"` where it builds one, else empty
typedef struct
{
    unsigned int id;
    const char *group;
    unsigned int title;
    unsigned int file;
    unsigned int about;
    unsigned int param_first;
    unsigned int params;
    const char *opens;
    unsigned int step_first;
    unsigned int steps;
} CliJob;

// A catalog: its jobs, params, steps, arguments, lists of texts and texts in the storage passed to it. Each has how
// many it holds and how many it may hold. The field `full` is 1 where one did not fit. Also the count that the code
// takes its cell under, NULL where the caller passed its storage
typedef struct
{
    CliJob *job;
    unsigned int jobs;
    unsigned int jobs_max;
    CliParam *param;
    unsigned int params;
    unsigned int params_max;
    CliStep *step;
    unsigned int steps;
    unsigned int steps_max;
    CliArg *arg;
    unsigned int args;
    unsigned int args_max;
    unsigned int *list;
    unsigned int lists;
    unsigned int lists_max;
    char *text;
    unsigned int used;
    unsigned int text_max;
    int full;
    const CellOwner *cells;
} CliCatalog;

// The values that a job runs with, by param: each key, and its values, `count` of the list from `first`. All texts are
// in the storage passed to them
#define CLI_VALUES_KEYS 64u

#define CLI_VALUES_ITEMS 1024u

#define CLI_VALUES_TEXT (1u << 16u)

typedef struct
{
    char key[CLI_VALUES_KEYS][CLI_NAME_MAX_LEN];
    unsigned int first[CLI_VALUES_KEYS];
    unsigned int count[CLI_VALUES_KEYS];
    unsigned int keys;
    unsigned int item[CLI_VALUES_ITEMS];
    unsigned int items;
    char text[CLI_VALUES_TEXT];
    unsigned int used;
} CliValues;

// a catalog made empty, whose lists and texts the code takes at their max in one cell counted to `cells`. It holds
// `jobs_max` jobs at max (catalog.c)
void cli_catalog_alloc(const CliCatalogCellsCfg *args);
// a catalog emptied of its jobs, with its cell kept for the tree's jobs that the code reads into it again (catalog.c)
void cli_catalog_emptied(const CliCatalogCellsCfg *args);
// a catalog made empty over the storage passed it
void cli_catalog_begin(const CliCatalogJobsMaxCfg *args);
// a text stored in the catalog. Returns where it starts (catalog.c)
unsigned int cli_catalog_text(const CliCatalogTextProgramCfg *args);
// the text at a place, the empty text for none (catalog.c)
const char *cli_catalog_at(const CliCatalogTextCfg *args);
// a job begun with its id, group, title, file and about. Returns its place, or CLI_CATALOG_NONE where the catalog is
// full (catalog.c)
unsigned int cli_catalog_job(const CliCatalogIdGroupCfg *args);
// a param put on the last job (catalog.c)
void cli_catalog_param(const CliCatalogKeyTypeCfg *args);
// a choice put on the last param (catalog.c)
void cli_catalog_choice(const CliCatalogChoiceCfg *args);
// a step put on the last job (catalog.c)
void cli_catalog_step(const CliCatalogTextProgramCfg *args);
// an argument put on the last step, with its texts NULL past the last that it holds (catalog.c)
void cli_catalog_arg(const CliCatalogTypeCfg *args);
// a word put on the last argument's list (catalog.c)
void cli_catalog_word(const CliCatalogWordCfg *args);
// the params of a free-words input (catalog.c)
void cli_catalog_words(const CliCatalogChoiceCfg *args);
// the params of the build's trace, a choice of verbose or quiet, with verbose first (catalog.c)
void cli_catalog_trace(const CliCatalogChoiceCfg *args);
// the job of `id`, CLI_CATALOG_NONE where none is (catalog.c)
unsigned int cli_catalog_find(const CliCatalogIdCfg *args);
// the job at `index` of `from`, copied whole into `to`. Returns its place there, or CLI_CATALOG_NONE where it does not
// fit (catalog.c)
unsigned int cli_catalog_copy(const CliCatalogFromCfg *args);
// The capacity a job copied takes: its params, steps, args and list entries, and the bytes of its texts
typedef struct
{
    unsigned int params;
    unsigned int steps;
    unsigned int args;
    unsigned int lists;
    unsigned long long text;
} CliCatalogExtent;
// the capacity the job at `index` of `from` takes copied into a catalog of its own
void cli_catalog_job_extent(const CliCatalogFromIndexCfg *args);
// the values made empty (catalog.c)
void cli_values_begin(const CliCatalogKeyValuesCfg *args);
// the `value` put after the values of `key` (catalog.c)
void cli_values_append(const CliCatalogKeyValuesCfg *args);
// the values of `key`, with their count into `count`, NULL where it has none (catalog.c)
const unsigned int *cli_values_get(const CliCatalogKeyCfg *args);
// the first value of `key`, NULL where it has none (catalog.c)
const char *cli_values_first(const CliCatalogKeyCfg *args);
// the text of the values at the place that the caller gives (catalog.c)
const char *cli_values_at(const CliCatalogTextValuesCfg *args);

// the whole catalog read from the tree at `root` into `catalog`, in the order that the engine's own steps run
// (catalog_jobs.c)
void cli_catalog_read(const CliCatalogRootCfg *args);
// the opening paragraph that a file gives of itself, into `out`. That is a Python module's docstring, or the comment
// lines that a script or a source file opens with, past its license lines (catalog_scan.c)
void cli_catalog_about(const CliCatalogCfg *args);
// the jobs of the programs that a tree's builds make, put after the catalog's (executables_jobs.c)
void cli_executables_jobs(const CliCatalogRootCfg *args);
// the jobs that deploy those programs, put after the catalog's (deploy_jobs.c)
void cli_deploy_jobs(const CliCatalogRootCfg *args);
// the jobs of the query, put after the catalog's (query_jobs.c)
void cli_query_jobs(const CliCatalogRootCfg *args);

struct CliCatalogJobsMaxCfg
{
    CliCatalog *catalog;
    unsigned int jobs_max;
    CliJob *jobs;
    CliParam *params;
    unsigned int params_max;
    CliStep *steps;
    unsigned int steps_max;
    CliArg *request;
    unsigned int args_max;
    unsigned int *lists;
    unsigned int lists_max;
    char *text_out;
    unsigned int text_max;
};

struct CliCatalogTypeCfg
{
    CliCatalog *catalog;
    unsigned int type_u32;
    const char *a;
    const char *b;
    const char *c;
    const char *d;
    int separated;
};

struct CliCatalogIdGroupCfg
{
    CliCatalog *catalog;
    const char *id;
    const char *group;
    const char *title;
    const char *file;
    const char *about;
    const char *opens;
};

struct CliCatalogTextProgramCfg
{
    CliCatalog *catalog;
    const char *text;
    unsigned int program;
    const char *tool_program;
    int system;
};

struct CliCatalogKeyTypeCfg
{
    CliCatalog *catalog;
    const char *key;
    const char *type;
    int required;
};

struct CliCatalogFromCfg
{
    const CliCatalog *from;
    unsigned int index;
    CliCatalog *to;
};

struct CliCatalogFromIndexCfg
{
    const CliCatalog *from;
    unsigned int index;
    CliCatalogExtent *extent;
};

struct CliCatalogIndexCfg
{
    const CliCatalog *catalog_read;
    unsigned int index;
    VerbaLinea *out;
};

struct CliCatalogCellsCfg
{
    CliCatalog *catalog;
    const CellOwner *cells;
    unsigned int jobs_max;
};

struct CliCatalogKeyCfg
{
    const char *key;
    const CliValues *values;
    unsigned int *count;
};

struct CliCatalogKeyValuesCfg
{
    const char *key;
    CliValues *values_out;
    const char *value;
};

struct CliCatalogCfg
{
    VerbaLinea *out;
    const char *path;
};

struct CliCatalogTextCfg
{
    const CliCatalog *catalog_read;
    unsigned int text_u32;
};

struct CliCatalogChoiceCfg
{
    CliCatalog *catalog;
    const char *choice;
};

struct CliCatalogIdCfg
{
    const CliCatalog *catalog_read;
    const char *id;
};

struct CliCatalogRootCfg
{
    CliCatalog *catalog;
    const char *root;
};

struct CliCatalogWordCfg
{
    CliCatalog *catalog;
    const char *word_text;
};

struct CliCatalogTextValuesCfg
{
    unsigned int text_u32;
    const CliValues *values;
};

typedef struct
{
    void (*take)(const CliCatalogCellsCfg *args);
    void (*emptied)(const CliCatalogCellsCfg *args);
} CliCatalogCellsNs;
EMBED_TABLE_LAYOUT(CliCatalogCellsNs, take, emptied);
EMBED_TABLE_STORAGE CliCatalogCellsNs cli_catalog_cells EMBED_UNUSED = {
    .take = cli_catalog_alloc,
    .emptied = cli_catalog_emptied,
};

typedef struct
{
    void (*choice)(const CliCatalogChoiceCfg *args);
    void (*words)(const CliCatalogChoiceCfg *args);
    void (*trace)(const CliCatalogChoiceCfg *args);
} CliCatalogChoiceNs;
EMBED_TABLE_LAYOUT(CliCatalogChoiceNs, choice, words, trace);
EMBED_TABLE_STORAGE CliCatalogChoiceNs cli_catalog_choice_table EMBED_UNUSED = {
    .choice = cli_catalog_choice,
    .words = cli_catalog_words,
    .trace = cli_catalog_trace,
};

typedef struct
{
    void (*begin)(const CliCatalogJobsMaxCfg *args);
} CliCatalogJobsMaxNs;
EMBED_TABLE_LAYOUT(CliCatalogJobsMaxNs, begin);
EMBED_TABLE_STORAGE CliCatalogJobsMaxNs cli_catalog_jobs_max EMBED_UNUSED = {
    .begin = cli_catalog_begin,
};

typedef struct
{
    unsigned int (*text)(const CliCatalogTextProgramCfg *args);
    void (*step)(const CliCatalogTextProgramCfg *args);
} CliCatalogTextProgramNs;
EMBED_TABLE_LAYOUT(CliCatalogTextProgramNs, text, step);
EMBED_TABLE_STORAGE CliCatalogTextProgramNs cli_catalog_text_program EMBED_UNUSED = {
    .text = cli_catalog_text,
    .step = cli_catalog_step,
};

typedef struct
{
    const char *(*at)(const CliCatalogTextCfg *args);
} CliCatalogTextNsTable;
EMBED_TABLE_LAYOUT(CliCatalogTextNsTable, at);
EMBED_TABLE_STORAGE CliCatalogTextNsTable cli_catalog_text_table EMBED_UNUSED = {
    .at = cli_catalog_at,
};

typedef struct
{
    unsigned int (*job)(const CliCatalogIdGroupCfg *args);
} CliCatalogIdGroupNs;
EMBED_TABLE_LAYOUT(CliCatalogIdGroupNs, job);
EMBED_TABLE_STORAGE CliCatalogIdGroupNs cli_catalog_id_group EMBED_UNUSED = {
    .job = cli_catalog_job,
};

typedef struct
{
    void (*param)(const CliCatalogKeyTypeCfg *args);
} CliCatalogKeyTypeNs;
EMBED_TABLE_LAYOUT(CliCatalogKeyTypeNs, param);
EMBED_TABLE_STORAGE CliCatalogKeyTypeNs cli_catalog_key_type EMBED_UNUSED = {
    .param = cli_catalog_param,
};

typedef struct
{
    void (*arg)(const CliCatalogTypeCfg *args);
} CliCatalogTypeNs;
EMBED_TABLE_LAYOUT(CliCatalogTypeNs, arg);
EMBED_TABLE_STORAGE CliCatalogTypeNs cli_catalog_type EMBED_UNUSED = {
    .arg = cli_catalog_arg,
};

typedef struct
{
    void (*word_text)(const CliCatalogWordCfg *args);
} CliCatalogWordNs;
EMBED_TABLE_LAYOUT(CliCatalogWordNs, word_text);
EMBED_TABLE_STORAGE CliCatalogWordNs cli_catalog_word_table EMBED_UNUSED = {
    .word_text = cli_catalog_word,
};

typedef struct
{
    unsigned int (*find)(const CliCatalogIdCfg *args);
} CliCatalogIdNs;
EMBED_TABLE_LAYOUT(CliCatalogIdNs, find);
EMBED_TABLE_STORAGE CliCatalogIdNs cli_catalog_id EMBED_UNUSED = {
    .find = cli_catalog_find,
};

typedef struct
{
    unsigned int (*copy)(const CliCatalogFromCfg *args);
} CliCatalogFromNs;
EMBED_TABLE_LAYOUT(CliCatalogFromNs, copy);
EMBED_TABLE_STORAGE CliCatalogFromNs cli_catalog_from EMBED_UNUSED = {
    .copy = cli_catalog_copy,
};

typedef struct
{
    void (*job_extent)(const CliCatalogFromIndexCfg *args);
} CliCatalogFromIndexNs;
EMBED_TABLE_LAYOUT(CliCatalogFromIndexNs, job_extent);
EMBED_TABLE_STORAGE CliCatalogFromIndexNs cli_catalog_from_index EMBED_UNUSED = {
    .job_extent = cli_catalog_job_extent,
};

typedef struct
{
    void (*values_begin)(const CliCatalogKeyValuesCfg *args);
    void (*values_append)(const CliCatalogKeyValuesCfg *args);
} CliCatalogKeyValuesNs;
EMBED_TABLE_LAYOUT(CliCatalogKeyValuesNs, values_begin, values_append);
EMBED_TABLE_STORAGE CliCatalogKeyValuesNs cli_catalog_key_values EMBED_UNUSED = {
    .values_begin = cli_values_begin,
    .values_append = cli_values_append,
};

typedef struct
{
    const unsigned int *(*values_get)(const CliCatalogKeyCfg *args);
    const char *(*values_first)(const CliCatalogKeyCfg *args);
} CliCatalogKeyNs;
EMBED_TABLE_LAYOUT(CliCatalogKeyNs, values_get, values_first);
EMBED_TABLE_STORAGE CliCatalogKeyNs cli_catalog_key EMBED_UNUSED = {
    .values_get = cli_values_get,
    .values_first = cli_values_first,
};

typedef struct
{
    const char *(*values_at)(const CliCatalogTextValuesCfg *args);
} CliCatalogTextValuesNs;
EMBED_TABLE_LAYOUT(CliCatalogTextValuesNs, values_at);
EMBED_TABLE_STORAGE CliCatalogTextValuesNs cli_catalog_text_values EMBED_UNUSED = {
    .values_at = cli_values_at,
};

typedef struct
{
    void (*read)(const CliCatalogRootCfg *args);
    void (*executables_jobs)(const CliCatalogRootCfg *args);
    void (*deploy_jobs)(const CliCatalogRootCfg *args);
    void (*query_jobs)(const CliCatalogRootCfg *args);
} CliCatalogRootNs;
EMBED_TABLE_LAYOUT(CliCatalogRootNs, read, executables_jobs, deploy_jobs, query_jobs);
EMBED_TABLE_STORAGE CliCatalogRootNs cli_catalog_root EMBED_UNUSED = {
    .read = cli_catalog_read,
    .executables_jobs = cli_executables_jobs,
    .deploy_jobs = cli_deploy_jobs,
    .query_jobs = cli_query_jobs,
};

typedef struct
{
    void (*about)(const CliCatalogCfg *args);
} CliCatalogNs;
EMBED_TABLE_LAYOUT(CliCatalogNs, about);
EMBED_TABLE_STORAGE CliCatalogNs cli_catalog_table EMBED_UNUSED = {
    .about = cli_catalog_about,
};

#endif
