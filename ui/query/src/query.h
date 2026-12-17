// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// query.h: the query, that is the run's lifecycle and every loop of the protocol, each a command of `imp protocol`. The
// writer, the carrier, the cross and the teacher are C programs. The query builds them where their sources are newer,
// and runs them as processes, with the run a database they share. The query records which program runs after which and
// with what words. Every program it needs comes by role through QueryPrograms, which the command line gives over its
// toolchains.
#ifndef QUERY_H
#define QUERY_H
#include "../../cli/src/command_line/callback_cfg.h"
#include "embed_dispatch_layout.h"
#include "embed_types.h"

typedef struct QueryCfg QueryCfg;

#ifdef __cplusplus
extern "C"
{
#endif

// the longest path the query names, and the longest line it prints
#define QUERY_PATH_MAX_LEN 1024u

#define QUERY_LINE_MAX_LEN 4096u

    // A program by what it is for
    typedef enum
    {
        // the C compiler that builds the tree's C programs: cc or gcc, or clang
        QUERY_ROLE_C,
        // the C++ compiler that compiles the code generator's .cu files as C++
        QUERY_ROLE_CXX,
        // nvcc, the vendor's compiler, and nvdisasm and cuobjdump beside it
        QUERY_ROLE_NVCC,
        QUERY_ROLE_NVDISASM,
        QUERY_ROLE_CUOBJDUMP,
        // cl, the host compiler nvcc calls on Windows
        QUERY_ROLE_CL,
        // the tree's Python
        QUERY_ROLE_PYTHON,
        // nvidia-smi, which reports whether the part is free
        QUERY_ROLE_NVIDIA_SMI,
        // docker, which runs the harness's images; curl, which fetches the vendor's archives; tar, which unpacks them
        QUERY_ROLE_DOCKER,
        QUERY_ROLE_CURL,
        QUERY_ROLE_TAR,
        QUERY_ROLE_COUNT
    } QueryRole;

    typedef struct
    {
        void *context;
        QueryRole role;
        char *path;
        size_t capacity;
        VerbaLinea *err_msg;
    } QueryEachRolePathCapacityErrMsgCfg;

    // Where the code finds the query's programs. The program of a role goes into `path`, sized for `capacity`: 1, or 0
    // with why written into `err_msg`. That why says in words what to do where the code did not find the program. Also
    // the PATH that every program the query starts runs with
    typedef struct
    {
        int (*program)(const QueryEachRolePathCapacityErrMsgCfg *args);
        const char *(*run_path)(void *context);
        void *context;
    } QueryPrograms;

    // what a line printed goes to: `length` bytes of `text`, one line without its end
    typedef struct
    {
        void (*print)(const CliEachLineSizeCfg *args);
        void *context;
    } QuerySink;

    // Which of a run's files stay as the run leaves them: every one, none, or each confirmed
    typedef enum
    {
        QUERY_LEAVE_ALL,
        QUERY_LEAVE_NONE,
        QUERY_LEAVE_PROMPT
    } QueryLeave;

    // the answer for one file: this one left or not, or every one from here on
    typedef enum
    {
        QUERY_ANSWER_YES,
        QUERY_ANSWER_NO,
        QUERY_ANSWER_ALL,
        QUERY_ANSWER_NONE
    } QueryAnswer;

    // whoever answers for a file: whether the file at `path` stays as the run leaves it, its difference displayed
    typedef struct
    {
        QueryAnswer (*prompt)(const CliEachPathCfg *args);
        void *context;
    } QueryPrompter;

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
