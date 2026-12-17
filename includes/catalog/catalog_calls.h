// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// catalog_calls.h: the part of catalog.h that the platform and the shared headers under includes/ use. The
// module of the command line includes it too
#ifndef CATALOG_CALLS_H
#define CATALOG_CALLS_H
#include "../system_calls/system_calls.h"
#include "embed_dispatch_layout.h"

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

#endif
