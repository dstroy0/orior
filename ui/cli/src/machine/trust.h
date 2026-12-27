// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// trust.h: whether a tree's own code runs as orior's tools read the tree (trust.c). A tree contains code of its own
// where a tool runs one of its files as it reads it:
//
// - `build.rs` beside a Cargo.toml, and a crate whose Cargo.toml makes it a procedural macro, which rust-analyzer
//   builds and runs as it reads the tree;
// - a Prettier or ESLint configuration written in JavaScript, which Prettier and ESLint run as they format or check a
//   file;
// - a hook git runs as it reads the tree's state, `core.fsmonitor` naming a program in the tree's `.git/config`.
//
// trust.json in orior's home keeps the user's answer by folder, and each tree takes the answer of the nearest folder
// over it. A tree with code of its own and no trust runs none of that code. The tool
// rust-analyzer starts with its build scripts, its procedural macros and its checks off. The checkers that the user
// names do not run. Prettier does not format where the configuration of the tree is JavaScript, and git runs no
// fsmonitor hook. The window never asks about a tree with no code of its own.
#ifndef TRUST_H
#define TRUST_H
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "embed_dispatch_layout.h"

typedef struct CliTrustFolderCfg CliTrustFolderCfg;
typedef struct CliTrustTreeCfg CliTrustTreeCfg;
typedef struct CliTrustTreeWordsCfg CliTrustTreeWordsCfg;
typedef struct CliTrustTreeCodeCfg CliTrustTreeCodeCfg;
typedef struct CliTrustTreeOutCfg CliTrustTreeOutCfg;
typedef struct CliTrustFolderInnerCfg CliTrustFolderInnerCfg;
typedef struct CliTrustCfg CliTrustCfg;

// The files of a tree that run as code, as paths of the tree, one after another, each with its zero after it. They lie
// in a cell of the temporary tier, the caller's for one call, which buf_release gives back. Also their count
typedef struct
{
    char *paths;
    unsigned long long size;
    unsigned int count;
} CliTrustCode;

// the user's answer for `tree`: the answer of the nearest folder that is the tree or holds it. 1 with the trust in
// `trusted`, or 0 where the file keeps no answer
int cli_trust_answer(const CliTrustTreeCfg *args);
// the answer `trusted_value` for `folder` in the file at `path`, the file of the home where `path` is EMBED_NULL. Any
// answer of the folder goes out first. 1, or 0 with why
int cli_trust_answer_set(const CliTrustFolderCfg *args);
// the files of `tree` that its tools run as code as they read it, in `code`. The call keeps them for ten seconds before
// it looks through the tree again. 1, or 0 with none in `code` where the cellblock has no room. Also their cell given
// back, which leaves `code` with none
int cli_trust_own_code(const CliTrustTreeCodeCfg *args);
// whether `tree` holds code of its own that the user does not trust, off until they do. Also whether Prettier is off
// there, where its configuration is JavaScript
int cli_trust_block(const CliTrustTreeWordsCfg *args);
int cli_trust_prettier_block(const CliTrustTreeWordsCfg *args);
// the words that start git in `tree`, in `words`, with room for 2. They tell git to run no fsmonitor hook, where the
// repository of the tree names one and the user does not trust the tree. The return is their count
unsigned int cli_trust_git_words(const CliTrustTreeWordsCfg *args);
// what the checks check. Whether git's `core.fsmonitor`, as `config` sets it, names a program to run, and not git's
// own monitor or none. Whether `inner` is `folder` or under it. The answer of `tree` by the file of answers at `path`,
// and the answer for `folder` in the file at `path`. The files of `tree` that its tools run as code, found now, in
// `code` as cli_trust_own_code gives them
int cli_trust_names_a_hook(const CliTrustCfg *args);
int cli_trust_under(const CliTrustFolderInnerCfg *args);
int cli_trust_answer_in(const CliTrustTreeCfg *args);
int cli_trust_looked_for(const CliTrustTreeCodeCfg *args);

struct CliTrustFolderCfg
{
    const char *folder;
    int trusted_value;
    VerbaLinea *err_msg;
    const char *path;
};

struct CliTrustTreeCfg
{
    const char *tree;
    int *trusted;
    const char *path;
};

struct CliTrustTreeWordsCfg
{
    const char *tree;
    const char **words;
};

struct CliTrustTreeCodeCfg
{
    const char *tree;
    CliTrustCode *code;
};

struct CliTrustTreeOutCfg
{
    const char *tree;
    VerbaLinea *out;
};

struct CliTrustFolderInnerCfg
{
    const char *folder;
    const char *inner;
};

struct CliTrustCfg
{
    const char *config;
};

typedef struct
{
    int (*answer_set)(const CliTrustFolderCfg *args);
} CliTrustFolderNs;
EMBED_TABLE_LAYOUT(CliTrustFolderNs, answer_set);
EMBED_TABLE_STORAGE CliTrustFolderNs cli_trust_folder EMBED_UNUSED = {
    .answer_set = cli_trust_answer_set,
};

typedef struct
{
    int (*answer)(const CliTrustTreeCfg *args);
    int (*answer_in)(const CliTrustTreeCfg *args);
} CliTrustTreeNs;
EMBED_TABLE_LAYOUT(CliTrustTreeNs, answer, answer_in);
EMBED_TABLE_STORAGE CliTrustTreeNs cli_trust_tree EMBED_UNUSED = {
    .answer = cli_trust_answer,
    .answer_in = cli_trust_answer_in,
};

typedef struct
{
    int (*own_code)(const CliTrustTreeCodeCfg *args);
    int (*looked_for)(const CliTrustTreeCodeCfg *args);
} CliTrustTreeCodeNs;
EMBED_TABLE_LAYOUT(CliTrustTreeCodeNs, own_code, looked_for);
EMBED_TABLE_STORAGE CliTrustTreeCodeNs cli_trust_tree_code EMBED_UNUSED = {
    .own_code = cli_trust_own_code,
    .looked_for = cli_trust_looked_for,
};

typedef struct
{
    int (*block)(const CliTrustTreeWordsCfg *args);
    int (*prettier_block)(const CliTrustTreeWordsCfg *args);
    unsigned int (*git_words)(const CliTrustTreeWordsCfg *args);
} CliTrustTreeWordsNs;
EMBED_TABLE_LAYOUT(CliTrustTreeWordsNs, block, prettier_block, git_words);
EMBED_TABLE_STORAGE CliTrustTreeWordsNs cli_trust_tree_words EMBED_UNUSED = {
    .block = cli_trust_block,
    .prettier_block = cli_trust_prettier_block,
    .git_words = cli_trust_git_words,
};

typedef struct
{
    int (*names_a_hook)(const CliTrustCfg *args);
} CliTrustNs;
EMBED_TABLE_LAYOUT(CliTrustNs, names_a_hook);
EMBED_TABLE_STORAGE CliTrustNs cli_trust_table EMBED_UNUSED = {
    .names_a_hook = cli_trust_names_a_hook,
};

typedef struct
{
    int (*under)(const CliTrustFolderInnerCfg *args);
} CliTrustFolderInnerNs;
EMBED_TABLE_LAYOUT(CliTrustFolderInnerNs, under);
EMBED_TABLE_STORAGE CliTrustFolderInnerNs cli_trust_folder_inner EMBED_UNUSED = {
    .under = cli_trust_under,
};

#endif
