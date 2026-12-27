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
#include "../../base/system_calls/command_line_base.h"
#include "../catalog/catalog_calls.h"
#include "embed_dispatch_layout.h"

typedef struct CatalogJobsMaxCfg CatalogJobsMaxCfg;
typedef struct CatalogTypeCfg CatalogTypeCfg;
typedef struct CatalogIdGroupCfg CatalogIdGroupCfg;
typedef struct CatalogTextProgramCfg CatalogTextProgramCfg;
typedef struct CatalogKeyTypeCfg CatalogKeyTypeCfg;
typedef struct CatalogFromCfg CatalogFromCfg;
typedef struct CatalogFromIndexCfg CatalogFromIndexCfg;
typedef struct CatalogIndexCfg CatalogIndexCfg;
typedef struct CatalogCellsCfg CatalogCellsCfg;
typedef struct CatalogKeyCfg CatalogKeyCfg;
typedef struct CatalogKeyValuesCfg CatalogKeyValuesCfg;
typedef struct CatalogCfg CatalogCfg;
typedef struct CatalogTextCfg CatalogTextCfg;
typedef struct CatalogChoiceCfg CatalogChoiceCfg;
typedef struct CatalogIdCfg CatalogIdCfg;
typedef struct CatalogRootCfg CatalogRootCfg;
typedef struct CatalogWordCfg CatalogWordCfg;
typedef struct CatalogTextValuesCfg CatalogTextValuesCfg;

// none: no text, no job
#define CATALOG_NONE 0xffffffffu

// how much of what a build does it prints as it runs. Where verbose, that is every command it runs, as it runs it. That
// is the first choice, and so the one that a build takes where the caller gives none. Where quiet, it is what its tools
// print of their own
#define TRACE "trace"
#define TRACE_VERBOSE "verbose"
#define TRACE_QUIET "quiet"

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
    ARG_LIT,
    ARG_VALUE,
    ARG_FLAG,
    ARG_EACH,
    ARG_WORDS,
    ARG_ENV,
    ARG_AROUND,
    ARG_WHEN,
    ARG_SET,
    ARG_SET_WHEN,
    ARG_UNPATH,
    ARG_ONLY,
    ARG_INPUT,
    ARG_SET_FROM,
    ARG_FORMAT,
    ARG_FLAG_BUT,
    ARG_ENV_BUT,
    ARG_FOLDER,
    ARG_SOURCE_DATE,
    ARG_CROSS
};

// What a step runs: a bash script or a Python script by its path in the tree. Also a program that a build job writes
// under one of the build folders, by its name. Also the program `program` of the toolchain `tool`, and the program
// itself. Also the program that the job's build made, found once the steps before it end. That program runs with the
// PATH that a program opened on its own gets, where `system` asks for it
enum
{
    PROGRAM_BASH,
    PROGRAM_PYTHON,
    PROGRAM_BUILT,
    PROGRAM_TOOL,
    PROGRAM_ORIOR,
    PROGRAM_CREATED
};

// a catalog made empty, whose lists and texts the code takes at their max in one cell counted to `cells`. It holds
// `jobs_max` jobs at max (catalog.c)
void catalog_alloc(const CatalogCellsCfg *args);
// a catalog emptied of its jobs, with its cell kept for the tree's jobs that the code reads into it again (catalog.c)
void command_line_catalog_emptied(const CatalogCellsCfg *args);
// a catalog made empty over the storage passed it
void catalog_begin(const CatalogJobsMaxCfg *args);
// a text stored in the catalog. Returns where it starts (catalog.c)
unsigned int command_line_catalog_text(const CatalogTextProgramCfg *args);
// the text at a place, the empty text for none (catalog.c)
const char *catalog_at(const CatalogTextCfg *args);
// a job begun with its id, group, title, file and about. Returns its place, or CATALOG_NONE where the catalog is
// full (catalog.c)
unsigned int catalog_job(const CatalogIdGroupCfg *args);
// a param put on the last job (catalog.c)
void catalog_param(const CatalogKeyTypeCfg *args);
// a choice put on the last param (catalog.c)
void catalog_choice(const CatalogChoiceCfg *args);
// a step put on the last job (catalog.c)
void catalog_step(const CatalogTextProgramCfg *args);
// an argument put on the last step, with its texts EMBED_NULL past the last that it holds (catalog.c)
void catalog_arg(const CatalogTypeCfg *args);
// a word put on the last argument's list (catalog.c)
void catalog_word(const CatalogWordCfg *args);
// the params of a free-words input (catalog.c)
void catalog_words(const CatalogChoiceCfg *args);
// the params of the build's trace, a choice of verbose or quiet, with verbose first (catalog.c)
void catalog_trace(const CatalogChoiceCfg *args);
// the job of `id`, CATALOG_NONE where none is (catalog.c)
unsigned int catalog_find(const CatalogIdCfg *args);
// the job at `index` of `from`, copied whole into `to`. Returns its place there, or CATALOG_NONE where it does not
// fit (catalog.c)
unsigned int catalog_copy(const CatalogFromCfg *args);
// The capacity a job copied takes: its params, steps, args and list entries, and the bytes of its texts
typedef struct
{
    unsigned int params;
    unsigned int steps;
    unsigned int args;
    unsigned int lists;
    unsigned long long text;
} CatalogExtent;
// the capacity the job at `index` of `from` takes copied into a catalog of its own
void catalog_job_extent(const CatalogFromIndexCfg *args);
// the values made empty (catalog.c)
void command_line_values_begin(const CatalogKeyValuesCfg *args);
// the `value` put after the values of `key` (catalog.c)
void command_line_values_append(const CatalogKeyValuesCfg *args);
// the values of `key`, with their count into `count`, EMBED_NULL where it has none (catalog.c)
const unsigned int *command_line_values_get(const CatalogKeyCfg *args);
// the first value of `key`, EMBED_NULL where it has none (catalog.c)
const char *command_line_values_first(const CatalogKeyCfg *args);
// the text of the values at the place that the caller gives (catalog.c)
const char *command_line_values_at(const CatalogTextValuesCfg *args);

// the whole catalog read from the tree at `root` into `catalog`, in the order that the engine's own steps run
// (catalog_jobs.c)
void command_line_catalog_read(const CatalogRootCfg *args);
// the opening paragraph that a file gives of itself, into `out`. That is a Python module's docstring, or the comment
// lines that a script or a source file opens with, past its license lines (catalog_scan.c)
void catalog_about(const CatalogCfg *args);
// the jobs of the programs that a tree's builds make, put after the catalog's (executables_jobs.c)
void command_line_executables_jobs(const CatalogRootCfg *args);
// the jobs that deploy those programs, put after the catalog's (deploy_jobs.c)
void command_line_deploy_jobs(const CatalogRootCfg *args);
// the jobs of the query, put after the catalog's (query_jobs.c)
void command_line_query_jobs(const CatalogRootCfg *args);

struct CatalogJobsMaxCfg
{
    Catalog *catalog;
    unsigned int jobs_max;
    CatalogJob *jobs;
    Param *params;
    unsigned int params_max;
    CatalogStep *steps;
    unsigned int steps_max;
    Arg *request;
    unsigned int args_max;
    unsigned int *lists;
    unsigned int lists_max;
    char *text_out;
    unsigned int text_max;
};

struct CatalogTypeCfg
{
    Catalog *catalog;
    unsigned int type_u32;
    const char *a;
    const char *b;
    const char *c;
    const char *d;
    int separated;
};

struct CatalogIdGroupCfg
{
    Catalog *catalog;
    const char *id;
    const char *group;
    const char *title;
    const char *file;
    const char *about;
    const char *opens;
};

struct CatalogTextProgramCfg
{
    Catalog *catalog;
    const char *text;
    unsigned int program;
    const char *tool_program;
    int system;
};

struct CatalogKeyTypeCfg
{
    Catalog *catalog;
    const char *key;
    const char *type;
    int required;
};

struct CatalogFromCfg
{
    const Catalog *from;
    unsigned int index;
    Catalog *to;
};

struct CatalogFromIndexCfg
{
    const Catalog *from;
    unsigned int index;
    CatalogExtent *extent;
};

struct CatalogIndexCfg
{
    const Catalog *catalog_read;
    unsigned int index;
    VerbaLinea *out;
};

struct CatalogCellsCfg
{
    Catalog *catalog;
    const CellOwner *cells;
    unsigned int jobs_max;
};

struct CatalogKeyCfg
{
    const char *key;
    const Values *values;
    unsigned int *count;
};

struct CatalogKeyValuesCfg
{
    const char *key;
    Values *values_out;
    const char *value;
};

struct CatalogCfg
{
    VerbaLinea *out;
    const char *path;
};

struct CatalogTextCfg
{
    const Catalog *catalog_read;
    unsigned int text_u32;
};

struct CatalogChoiceCfg
{
    Catalog *catalog;
    const char *choice;
};

struct CatalogIdCfg
{
    const Catalog *catalog_read;
    const char *id;
};

struct CatalogRootCfg
{
    Catalog *catalog;
    const char *root;
};

struct CatalogWordCfg
{
    Catalog *catalog;
    const char *word_text;
};

struct CatalogTextValuesCfg
{
    unsigned int text_u32;
    const Values *values;
};

typedef struct
{
    void (*take)(const CatalogCellsCfg *args);
    void (*emptied)(const CatalogCellsCfg *args);
} CatalogCellsNs;
EMBED_TABLE_LAYOUT(CatalogCellsNs, take, emptied);
EMBED_TABLE_STORAGE CatalogCellsNs catalog_cells EMBED_UNUSED = {
    .take = catalog_alloc,
    .emptied = command_line_catalog_emptied,
};

typedef struct
{
    void (*choice)(const CatalogChoiceCfg *args);
    void (*words)(const CatalogChoiceCfg *args);
    void (*trace)(const CatalogChoiceCfg *args);
} CatalogChoiceNs;
EMBED_TABLE_LAYOUT(CatalogChoiceNs, choice, words, trace);
EMBED_TABLE_STORAGE CatalogChoiceNs catalog_choice_table EMBED_UNUSED = {
    .choice = catalog_choice,
    .words = catalog_words,
    .trace = catalog_trace,
};

typedef struct
{
    void (*begin)(const CatalogJobsMaxCfg *args);
} CatalogJobsMaxNs;
EMBED_TABLE_LAYOUT(CatalogJobsMaxNs, begin);
EMBED_TABLE_STORAGE CatalogJobsMaxNs catalog_jobs_max EMBED_UNUSED = {
    .begin = catalog_begin,
};

typedef struct
{
    unsigned int (*text)(const CatalogTextProgramCfg *args);
    void (*step)(const CatalogTextProgramCfg *args);
} CatalogTextProgramNs;
EMBED_TABLE_LAYOUT(CatalogTextProgramNs, text, step);
EMBED_TABLE_STORAGE CatalogTextProgramNs catalog_text_program EMBED_UNUSED = {
    .text = command_line_catalog_text,
    .step = catalog_step,
};

typedef struct
{
    const char *(*at)(const CatalogTextCfg *args);
} CatalogTextNsTable;
EMBED_TABLE_LAYOUT(CatalogTextNsTable, at);
EMBED_TABLE_STORAGE CatalogTextNsTable catalog_text_table EMBED_UNUSED = {
    .at = catalog_at,
};

typedef struct
{
    unsigned int (*job)(const CatalogIdGroupCfg *args);
} CatalogIdGroupNs;
EMBED_TABLE_LAYOUT(CatalogIdGroupNs, job);
EMBED_TABLE_STORAGE CatalogIdGroupNs catalog_id_group EMBED_UNUSED = {
    .job = catalog_job,
};

typedef struct
{
    void (*param)(const CatalogKeyTypeCfg *args);
} CatalogKeyTypeNs;
EMBED_TABLE_LAYOUT(CatalogKeyTypeNs, param);
EMBED_TABLE_STORAGE CatalogKeyTypeNs catalog_key_type EMBED_UNUSED = {
    .param = catalog_param,
};

typedef struct
{
    void (*arg)(const CatalogTypeCfg *args);
} CatalogTypeNs;
EMBED_TABLE_LAYOUT(CatalogTypeNs, arg);
EMBED_TABLE_STORAGE CatalogTypeNs command_line_catalog_type EMBED_UNUSED = {
    .arg = catalog_arg,
};

typedef struct
{
    void (*word_text)(const CatalogWordCfg *args);
} CatalogWordNs;
EMBED_TABLE_LAYOUT(CatalogWordNs, word_text);
EMBED_TABLE_STORAGE CatalogWordNs catalog_word_table EMBED_UNUSED = {
    .word_text = catalog_word,
};

typedef struct
{
    unsigned int (*find)(const CatalogIdCfg *args);
} CatalogIdNs;
EMBED_TABLE_LAYOUT(CatalogIdNs, find);
EMBED_TABLE_STORAGE CatalogIdNs catalog_id EMBED_UNUSED = {
    .find = catalog_find,
};

typedef struct
{
    unsigned int (*copy)(const CatalogFromCfg *args);
} CatalogFromNs;
EMBED_TABLE_LAYOUT(CatalogFromNs, copy);
EMBED_TABLE_STORAGE CatalogFromNs catalog_from EMBED_UNUSED = {
    .copy = catalog_copy,
};

typedef struct
{
    void (*job_extent)(const CatalogFromIndexCfg *args);
} CatalogFromIndexNs;
EMBED_TABLE_LAYOUT(CatalogFromIndexNs, job_extent);
EMBED_TABLE_STORAGE CatalogFromIndexNs catalog_from_index EMBED_UNUSED = {
    .job_extent = catalog_job_extent,
};

typedef struct
{
    void (*values_begin)(const CatalogKeyValuesCfg *args);
    void (*values_append)(const CatalogKeyValuesCfg *args);
} CatalogKeyValuesNs;
EMBED_TABLE_LAYOUT(CatalogKeyValuesNs, values_begin, values_append);
EMBED_TABLE_STORAGE CatalogKeyValuesNs catalog_key_values EMBED_UNUSED = {
    .values_begin = command_line_values_begin,
    .values_append = command_line_values_append,
};

typedef struct
{
    const unsigned int *(*values_get)(const CatalogKeyCfg *args);
    const char *(*values_first)(const CatalogKeyCfg *args);
} CatalogKeyNs;
EMBED_TABLE_LAYOUT(CatalogKeyNs, values_get, values_first);
EMBED_TABLE_STORAGE CatalogKeyNs catalog_key EMBED_UNUSED = {
    .values_get = command_line_values_get,
    .values_first = command_line_values_first,
};

typedef struct
{
    const char *(*values_at)(const CatalogTextValuesCfg *args);
} CatalogTextValuesNs;
EMBED_TABLE_LAYOUT(CatalogTextValuesNs, values_at);
EMBED_TABLE_STORAGE CatalogTextValuesNs catalog_text_values EMBED_UNUSED = {
    .values_at = command_line_values_at,
};

typedef struct
{
    void (*read)(const CatalogRootCfg *args);
    void (*executables_jobs)(const CatalogRootCfg *args);
    void (*deploy_jobs)(const CatalogRootCfg *args);
    void (*query_jobs)(const CatalogRootCfg *args);
} CatalogRootNs;
EMBED_TABLE_LAYOUT(CatalogRootNs, read, executables_jobs, deploy_jobs, query_jobs);
EMBED_TABLE_STORAGE CatalogRootNs catalog_root EMBED_UNUSED = {
    .read = command_line_catalog_read,
    .executables_jobs = command_line_executables_jobs,
    .deploy_jobs = command_line_deploy_jobs,
    .query_jobs = command_line_query_jobs,
};

typedef struct
{
    void (*about)(const CatalogCfg *args);
} CatalogNs;
EMBED_TABLE_LAYOUT(CatalogNs, about);
EMBED_TABLE_STORAGE CatalogNs catalog_table EMBED_UNUSED = {
    .about = catalog_about,
};

#endif
