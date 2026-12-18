// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// compile_db_internal.h: what the sources of the compilation database share. The files of a look, the folders below a
// build, the words of a command line, and a JSON file in a tree
#ifndef COMPILE_DB_INTERNAL_H
#define COMPILE_DB_INTERNAL_H
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/json_tree/json_tree.h"
#include "../../../../includes/text/reply.h"
#include "compile_db.h"
#include "embed_dispatch_layout.h"

typedef struct CliCompileDbFoundCtx CliCompileDbFoundCtx;
typedef struct CliCompileDbTextCtx CliCompileDbTextCtx;
typedef struct CliCompileDbFoundTopCtx CliCompileDbFoundTopCtx;
typedef struct CliCompileDbTextLengthCtx CliCompileDbTextLengthCtx;
typedef struct CliCompileDbRootCtx CliCompileDbRootCtx;
typedef struct CliCompileDbIndexCtx CliCompileDbIndexCtx;
typedef struct CliCompileDbInputsCtx CliCompileDbInputsCtx;
typedef struct CliCompileDbPathCtx CliCompileDbPathCtx;
typedef struct CliCompileDbReplyCtx CliCompileDbReplyCtx;
typedef struct CliCompileDbPathStampedCtx CliCompileDbPathStampedCtx;
typedef struct CliCompileDbCtx CliCompileDbCtx;

// how deep below build/cmake and build/meson the search for a build goes, and the max files of a look. Also the max
// folders that a search below a build finds, and the files and folders of their capacities
#define CLI_COMPILE_DEPTH 6u
#define CLI_COMPILE_INPUTS 1024u
#define CLI_COMPILE_FOUND 1024u

// the cells the files a look reads, the folders a search finds and the folders a walk has still to look in are

// A file a look reads, and when it last changed, in milliseconds since 1970
typedef struct
{
    char path[CLI_PATH_MAX_LEN];
    unsigned long long time;
} CliStamped;

// What a look reads: the tree's own database, where it has one, or each build that impero configured. A cell at their
// max holds them, and buf_release gives it back
typedef struct
{
    int own;
    CliStamped *file;
    unsigned int count;
    unsigned int capacity;
} CliInputs;

// Folders a search below a build finds, in a cell at their max, released through buf_release
typedef struct
{
    char (*path)[CLI_PATH_MAX_LEN];
    unsigned int count;
    unsigned int capacity;
} CliFoundFolders;

// the cells of what a look read and of the folders that a search found, given back, each empty. Also the cell of the
// folders at their max, and a list with no capacity where the pool refuses it (compile_db.c)
void cli_compile_found_alloc(const CliCompileDbFoundTopCtx *args);

// the file at `path`, and when it last changed in `stamped`: 1, or 0 where it is not there. Each folder below `top`, at
// max CLI_COMPILE_DEPTH down, that ends in the `count` folders `tail`, in `found`. Each file below `top` with the name
// `name`, the same. The newest file of a CMake reply folder whose name starts `index-`, in `index`. 1, or 0 where the
// folder holds none (compile_db.c)
int cli_compile_stamp(const CliCompileDbPathStampedCtx *args);
void cli_compile_folders_by_name(const CliCompileDbFoundCtx *args);
void cli_compile_files_by_name(const CliCompileDbFoundTopCtx *args);
int cli_compile_newest_index(const CliCompileDbReplyCtx *args);

// whether a character is whitespace to the read of a command line. The words of a command line, a word in double
// quotes kept whole. The first goes into `first`, with room for CLI_PATH_MAX_LEN: 1, or 0 where it has none. Each
// word goes to `each` (compile_db.c)
int cli_compile_white(const CliCompileDbCtx *args);
int cli_compile_first_word(const CliCompileDbTextLengthCtx *args);
void cli_compile_words_each(const CliCompileDbTextCtx *args);

// the JSON file at `path`, as a tree in `json`. Its tokens take a cell of their count, which the read gives back as it
// ends. The return is its root, or CLI_JSON_NONE where the file is not there or is no JSON (compile_db.c)
unsigned int cli_compile_json_read(const CliCompileDbPathCtx *args);
// what a look at the tree at `root` reads into `inputs` (compile_db_look.c)
void cli_compile_inputs(const CliCompileDbInputsCtx *args);

// the nodes and bytes of the gathered entries, and the max projects, languages and flags of one compile group. Also
// the bytes of the database and of the flags of a compile group
#define CLI_GATHER_NODES_CAPACITY (1u << 18u)
#define CLI_GATHER_TEXT_CAPACITY (16ULL << 20u)
#define CLI_GATHER_PROJECTS 256u
#define CLI_GATHER_LANGUAGES 16u
#define CLI_GATHER_FLAGS 4096u
#define CLI_GATHER_FLAGS_CAPACITY (1ULL << 20u)

// The entries of a project: its folder, the time that its configuration last changed, and its entries in the tree
typedef struct
{
    char project[CLI_PATH_MAX_LEN];
    unsigned long long time;
    unsigned int entries;
} CliProject;

// A language's compiler as a CMake build gives it: its language, its path and its id
typedef struct
{
    char language[CLI_NAME_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    char id[CLI_NAME_MAX_LEN];
} CliCompilerOf;

// The gather: the tree of entries, in a cell of its own, the projects, and the flags of a compile group. Their text is
// a line that grows to them, each after another with its zero after it. The line starts and ends with one gather
typedef struct
{
    CliJson json;
    CliProject project[CLI_GATHER_PROJECTS];
    unsigned int projects;
    CliCompilerOf compiler[CLI_GATHER_LANGUAGES];
    unsigned int compilers;
    PlatformText flags_text;
    unsigned int flag[CLI_GATHER_FLAGS];
    unsigned int flags;
} CliGathering;

// the entries of the CMake build whose file API reply is `index`, in the gathered tree. The source folder of the
// project goes into `source`. The entries, or CLI_JSON_NONE where the reply does not read (compile_db_cmake.c)
unsigned int cli_compile_cmake_entries(const CliCompileDbIndexCtx *args);

// the database that `inputs` make, in `database`: the tree's own, read for its compilers, or the builds' together. A
// project with more than one configuration takes the last (compile_db_gather.c)
void cli_compile_gather(const CliCompileDbRootCtx *args);

struct CliCompileDbFoundCtx
{
    CliFoundFolders *found;
    const char *top;
    const char *const *tail;
    unsigned int count;
};

struct CliCompileDbTextCtx
{
    const char *text;
    unsigned long long length;
    void (*each)(const CliEachWordSizeCfg *args);
    void *context;
};

struct CliCompileDbFoundTopCtx
{
    CliFoundFolders *found;
    const char *top;
    const char *name;
};

struct CliCompileDbTextLengthCtx
{
    const char *text;
    unsigned long long length;
    char *first;
};

struct CliCompileDbRootCtx
{
    const char *root;
    const CliInputs *inputs_read;
    CliDatabase *database;
};

struct CliCompileDbIndexCtx
{
    const char *index_read;
    char *source;
    CliGathering *gather;
};

struct CliCompileDbInputsCtx
{
    CliInputs *inputs;
    const char *root;
};

struct CliCompileDbPathCtx
{
    const char *path;
    CliJson *json;
};

struct CliCompileDbReplyCtx
{
    const char *reply;
    char *index;
};

struct CliCompileDbPathStampedCtx
{
    const char *path;
    CliStamped *stamped;
};

struct CliCompileDbCtx
{
    char character;
};

typedef struct
{
    void (*compile_inputs)(const CliCompileDbInputsCtx *args);
} CliCompileDbInputsNs;
EMBED_TABLE_LAYOUT(CliCompileDbInputsNs, compile_inputs);
EMBED_TABLE_STORAGE CliCompileDbInputsNs cli_compile_db_inputs_internal EMBED_UNUSED = {
    .compile_inputs = cli_compile_inputs,
};

typedef struct
{
    void (*compile_found_alloc)(const CliCompileDbFoundTopCtx *args);
    void (*compile_files_by_name)(const CliCompileDbFoundTopCtx *args);
} CliCompileDbFoundTopNs;
EMBED_TABLE_LAYOUT(CliCompileDbFoundTopNs, compile_found_alloc, compile_files_by_name);
EMBED_TABLE_STORAGE CliCompileDbFoundTopNs cli_compile_db_found_top_internal EMBED_UNUSED = {
    .compile_found_alloc = cli_compile_found_alloc,
    .compile_files_by_name = cli_compile_files_by_name,
};

typedef struct
{
    int (*compile_stamp)(const CliCompileDbPathStampedCtx *args);
} CliCompileDbPathStampedNs;
EMBED_TABLE_LAYOUT(CliCompileDbPathStampedNs, compile_stamp);
EMBED_TABLE_STORAGE CliCompileDbPathStampedNs cli_compile_db_path_stamped_internal EMBED_UNUSED = {
    .compile_stamp = cli_compile_stamp,
};

typedef struct
{
    void (*compile_folders_by_name)(const CliCompileDbFoundCtx *args);
} CliCompileDbFoundNs;
EMBED_TABLE_LAYOUT(CliCompileDbFoundNs, compile_folders_by_name);
EMBED_TABLE_STORAGE CliCompileDbFoundNs cli_compile_db_found_internal EMBED_UNUSED = {
    .compile_folders_by_name = cli_compile_folders_by_name,
};

typedef struct
{
    int (*compile_newest_index)(const CliCompileDbReplyCtx *args);
} CliCompileDbReplyNs;
EMBED_TABLE_LAYOUT(CliCompileDbReplyNs, compile_newest_index);
EMBED_TABLE_STORAGE CliCompileDbReplyNs cli_compile_db_reply_internal EMBED_UNUSED = {
    .compile_newest_index = cli_compile_newest_index,
};

typedef struct
{
    int (*compile_white)(const CliCompileDbCtx *args);
} CliCompileDbNsTable;
EMBED_TABLE_LAYOUT(CliCompileDbNsTable, compile_white);
EMBED_TABLE_STORAGE CliCompileDbNsTable cli_compile_db_internal EMBED_UNUSED = {
    .compile_white = cli_compile_white,
};

typedef struct
{
    int (*compile_first_word)(const CliCompileDbTextLengthCtx *args);
} CliCompileDbTextLengthNs;
EMBED_TABLE_LAYOUT(CliCompileDbTextLengthNs, compile_first_word);
EMBED_TABLE_STORAGE CliCompileDbTextLengthNs cli_compile_db_text_length_internal EMBED_UNUSED = {
    .compile_first_word = cli_compile_first_word,
};

typedef struct
{
    void (*compile_words_each)(const CliCompileDbTextCtx *args);
} CliCompileDbTextNs;
EMBED_TABLE_LAYOUT(CliCompileDbTextNs, compile_words_each);
EMBED_TABLE_STORAGE CliCompileDbTextNs cli_compile_db_text_internal EMBED_UNUSED = {
    .compile_words_each = cli_compile_words_each,
};

typedef struct
{
    unsigned int (*compile_json_read)(const CliCompileDbPathCtx *args);
} CliCompileDbPathNs;
EMBED_TABLE_LAYOUT(CliCompileDbPathNs, compile_json_read);
EMBED_TABLE_STORAGE CliCompileDbPathNs cli_compile_db_path_internal EMBED_UNUSED = {
    .compile_json_read = cli_compile_json_read,
};

typedef struct
{
    unsigned int (*compile_cmake_entries)(const CliCompileDbIndexCtx *args);
} CliCompileDbIndexNs;
EMBED_TABLE_LAYOUT(CliCompileDbIndexNs, compile_cmake_entries);
EMBED_TABLE_STORAGE CliCompileDbIndexNs cli_compile_db_index_internal EMBED_UNUSED = {
    .compile_cmake_entries = cli_compile_cmake_entries,
};

typedef struct
{
    void (*compile_gather)(const CliCompileDbRootCtx *args);
} CliCompileDbRootNsTable;
EMBED_TABLE_LAYOUT(CliCompileDbRootNsTable, compile_gather);
EMBED_TABLE_STORAGE CliCompileDbRootNsTable cli_compile_db_root_internal EMBED_UNUSED = {
    .compile_gather = cli_compile_gather,
};

#endif
