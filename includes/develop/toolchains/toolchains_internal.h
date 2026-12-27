// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// toolchains_internal.h: what toolchains_added.c and toolchains_chosen.c share. That is the files of orior's own folder
// that they cache, read and write. Also what the toolchains' check reaches inside toolchains.c and toolchains_path.c
#ifndef TOOLCHAINS_INTERNAL_H
#define TOOLCHAINS_INTERNAL_H
#include "../../base/pool/pool.h"
#include "embed_dispatch_layout.h"
#include "toolchains.h"

typedef struct ToolchainsToolchainsPathCtx ToolchainsToolchainsPathCtx;
typedef struct ToolchainsJsonCtx ToolchainsJsonCtx;
typedef struct ToolchainsIdCtx ToolchainsIdCtx;
typedef struct ToolchainsIdPathCtx ToolchainsIdPathCtx;
typedef struct ToolchainsShellCtx ToolchainsShellCtx;
typedef struct ToolchainsTextCtx ToolchainsTextCtx;
typedef struct ToolchainsToolchainsCtx ToolchainsToolchainsCtx;
typedef struct ToolchainsPatternCtx ToolchainsPatternCtx;
typedef struct ToolchainsACtx ToolchainsACtx;

// whether `name` matches `pattern`, whose * matches any run of characters, case aside on Windows (toolchains.c)
int toolchains_matches(const ToolchainsPatternCtx *args);
// the order of names as their numbers read, thus Python314 comes after Python39: below 0 where `a` comes first
// (toolchains.c)
int toolchains_natural(const ToolchainsACtx *args);
// the PATH that `shell` sets as a login shell, into `path`, sized for `size`: 1, or 0 where it sets none within the
// patience (toolchains_path.c)
int toolchains_path_of_shell(const ToolchainsShellCtx *args);
// whether the code read the login shell's PATH, or no call asks for it. The call gives 1 where the folders that a
// search reads stay the same from here on (toolchains_path.c)
int toolchains_shell_path_read(void);

// tool `id` from the cache toolchains_found.json, as its search found it against the PATH's `count` folders, into
// `found`: 1, or 0 where the cache does not hold it. It is also 0 where what the search reads changed since, or where
// its program no longer exists (toolchains_chosen.c)
int toolchains_found_cache(const ToolchainsIdCtx *args);
// a search's `found` put into the cache, where the search found it by what it reads. The code writes the cache at once,
// unless a check holds back the cache's write (toolchains_chosen.c)
void toolchains_found_append(const ToolchainsIdPathCtx *args);
// the start of a check of every tool, which holds back the cache's write (toolchains_chosen.c)
void toolchains_found_ref(void);
// the end of such a check. The code writes the cache once, as the last check ends (toolchains_chosen.c)
void toolchains_found_let(void);

// the file `name` in orior's own folder, into `path`: 1, or 0 with `path` empty where the program has no folder of its
// own
int toolchains_file(const ToolchainsToolchainsCtx *args);
// the file at `path`, read into the tree in a cell sized to it: its node. The cell has `nodes_more` nodes and
// `text_more` bytes over for what the caller puts in it, and buf_release releases it. The tree is an empty
// object where the file is not there or does not read
unsigned int toolchains_file_read(const ToolchainsJsonCtx *args);
// the node written to `path` as serde_json's pretty writer lays it out, with its keys in order where `sorted`, and its
// folder made: 1, or 0 with why given
int toolchains_file_save(const ToolchainsToolchainsPathCtx *args);
// a text trimmed of ASCII's spaces at each end, into `out`, sized for `capacity`
void toolchains_trim(const ToolchainsTextCtx *args);

// The PATH's folders taken for one call, in a cell that this source keeps. The call gives back the cell from before.
// The folders go into `folders_out`, and toolchains_find_release gives them back. The answer is their count
// (toolchains_find.c)
unsigned int toolchains_find_path(const char (**folders_out)[PATH_MAX_LEN]);
// the call's manifest, where `json` is not EMBED_NULL, given back, and the call's folders with it (toolchains_find.c)
void toolchains_find_release(const ToolchainsJsonCtx *args);

struct ToolchainsToolchainsPathCtx
{
    const char *path_read;
    const Json *json_read;
    unsigned int node;
    int sorted;
    VerbaLinea *err_msg;
};

struct ToolchainsJsonCtx
{
    Json *json;
    const char *path_read;
    unsigned int nodes_more;
    unsigned long long text_more;
};

struct ToolchainsIdCtx
{
    const char *id;
    const char (*path_callback)[PATH_MAX_LEN];
    unsigned int count;
    Found *found;
};

struct ToolchainsIdPathCtx
{
    const char *id;
    const char (*path_callback)[PATH_MAX_LEN];
    unsigned int count;
    const Found *found_read;
};

struct ToolchainsShellCtx
{
    const char *shell;
    char *path;
    unsigned long long size;
};

struct ToolchainsTextCtx
{
    const char *text;
    char *out;
    unsigned long long capacity;
};

struct ToolchainsToolchainsCtx
{
    const char *name;
    char *path;
};

struct ToolchainsPatternCtx
{
    const char *pattern;
    const char *name;
};

struct ToolchainsACtx
{
    const char *a;
    const char *b;
};

typedef struct
{
    int (*matches)(const ToolchainsPatternCtx *args);
} ToolchainsPatternNs;
EMBED_TABLE_LAYOUT(ToolchainsPatternNs, matches);
EMBED_TABLE_STORAGE ToolchainsPatternNs toolchains_pattern_internal EMBED_UNUSED = {
    .matches = toolchains_matches,
};

typedef struct
{
    int (*natural)(const ToolchainsACtx *args);
} ToolchainsANs;
EMBED_TABLE_LAYOUT(ToolchainsANs, natural);
EMBED_TABLE_STORAGE ToolchainsANs toolchains_a_internal EMBED_UNUSED = {
    .natural = toolchains_natural,
};

typedef struct
{
    int (*path_of_shell)(const ToolchainsShellCtx *args);
} ToolchainsShellNs;
EMBED_TABLE_LAYOUT(ToolchainsShellNs, path_of_shell);
EMBED_TABLE_STORAGE ToolchainsShellNs toolchains_shell_internal EMBED_UNUSED = {
    .path_of_shell = toolchains_path_of_shell,
};

typedef struct
{
    int (*found_cache)(const ToolchainsIdCtx *args);
} ToolchainsIdNsTable;
EMBED_TABLE_LAYOUT(ToolchainsIdNsTable, found_cache);
EMBED_TABLE_STORAGE ToolchainsIdNsTable toolchains_id_internal EMBED_UNUSED = {
    .found_cache = toolchains_found_cache,
};

typedef struct
{
    void (*found_append)(const ToolchainsIdPathCtx *args);
} ToolchainsIdPathNsTable;
EMBED_TABLE_LAYOUT(ToolchainsIdPathNsTable, found_append);
EMBED_TABLE_STORAGE ToolchainsIdPathNsTable toolchains_id_path_internal EMBED_UNUSED = {
    .found_append = toolchains_found_append,
};

typedef struct
{
    int (*file)(const ToolchainsToolchainsCtx *args);
} ToolchainsNsTable;
EMBED_TABLE_LAYOUT(ToolchainsNsTable, file);
EMBED_TABLE_STORAGE ToolchainsNsTable toolchains_internal EMBED_UNUSED = {
    .file = toolchains_file,
};

typedef struct
{
    unsigned int (*file_read)(const ToolchainsJsonCtx *args);
    void (*find_release)(const ToolchainsJsonCtx *args);
} ToolchainsJsonNsTable;
EMBED_TABLE_LAYOUT(ToolchainsJsonNsTable, file_read, find_release);
EMBED_TABLE_STORAGE ToolchainsJsonNsTable toolchains_json_internal EMBED_UNUSED = {
    .file_read = toolchains_file_read,
    .find_release = toolchains_find_release,
};

typedef struct
{
    int (*file_save)(const ToolchainsToolchainsPathCtx *args);
} ToolchainsPathNs;
EMBED_TABLE_LAYOUT(ToolchainsPathNs, file_save);
EMBED_TABLE_STORAGE ToolchainsPathNs toolchains_path_internal EMBED_UNUSED = {
    .file_save = toolchains_file_save,
};

typedef struct
{
    void (*trim)(const ToolchainsTextCtx *args);
} ToolchainsTextNs;
EMBED_TABLE_LAYOUT(ToolchainsTextNs, trim);
EMBED_TABLE_STORAGE ToolchainsTextNs toolchains_text_internal EMBED_UNUSED = {
    .trim = toolchains_trim,
};

#endif
