// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// query.h: the query, that is the run's lifecycle and every loop of the protocol, each a command of `imp protocol`. The
// writer, the carrier, the cross and the teacher are C programs. The query builds them where their sources are newer,
// and runs them as processes, with the run a database they share. The query records which program runs after which and
// with what words. Every program it needs comes by role through QueryPrograms, which the command line gives over its
// toolchains.
#ifndef QUERY_H
#define QUERY_H
#include "../../../includes/system_calls/query_calls.h"
#include "../../../includes/bounds/bounds.h"
#include "../../../includes/callback_cfg/callback_cfg.h"
#include "embed_dispatch_layout.h"
#include "embed_types.h"

typedef struct QueryCfg QueryCfg;

#ifdef __cplusplus
extern "C"
{
#endif

    // One input a command takes: a choice among `choices`, a word, or free words
    typedef struct
    {
        const char *key;
        const char *type;
        const char *const *choices;
        unsigned int choice_count;
        int required;
    } QueryParam;

    // How the code makes a command's words from the values given, as the catalog makes a step's arguments. Either the
    // text as it stands (`first`), or the value of the param `first` where it has one. Or the flag `first` and then the
    // value of the param `second` where it has one. Or the flag `first` before each value chosen of the param `second`.
    // Or the words of the param `first`, split as a shell splits them. Or the word `third` where the value of the param
    // `first` is `second`
    typedef enum
    {
        QUERY_WORD_LITERAL,
        QUERY_WORD_VALUE,
        QUERY_WORD_FLAG,
        QUERY_WORD_EACH,
        QUERY_WORD_WORDS,
        QUERY_WORD_WHEN
    } QueryWordType;

    typedef struct
    {
        QueryWordType type;
        const char *first;
        const char *second;
        const char *third;
    } QueryWord;

    // One command of `imp protocol`
    typedef struct
    {
        const char *id;
        const char *title;
        const char *about;
        const QueryParam *params;
        unsigned int param_count;
        const QueryWord *words;
        unsigned int word_count;
    } QueryCommand;

    // the commands, each with its params and the words that run it: their count, the list at `commands`. The choices
    // that it offers are the languages and the parts that the bridge's folder under `root` contains whole
    unsigned int query_commands(const QueryCfg *args);

    // the role as a person reads it in a message
    const char *query_role_name(const QueryCfg *args);

    // the programs as the PATH alone gives them
    QueryPrograms query_on_path(void);

    // the person at the terminal
    QueryPrompter query_terminal(void);

    // The words `words`, `count` of them, run under the tree at `root`, with every program found through `programs`.
    // Each line goes out through `sink`. The call gives the code to exit with, or -1 with why the words could not run,
    // printed through `sink`
    int query_run(const QueryCfg *args);

    struct QueryCfg
    {
        const char *root;
        const QueryCommand **commands;
        QueryRole role;
        const QueryPrograms *programs;
        const char *const *words;
        unsigned int count;
        QuerySink sink;
    };

    typedef struct
    {
        unsigned int (*commands)(const QueryCfg *args);
        const char *(*role_name)(const QueryCfg *args);
        int (*run)(const QueryCfg *args);
    } QueryNs;
    EMBED_TABLE_LAYOUT(QueryNs, commands, role_name, run);
    EMBED_TABLE_STORAGE QueryNs query_table EMBED_UNUSED = {
        .commands = query_commands,
        .role_name = query_role_name,
        .run = query_run,
    };

#ifdef __cplusplus
}
#endif

#endif
