// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cli_unity.h: what impero's Unity suites share: the memory pool started once, a clean folder for a test, and JSON
// parsed for a test to read (cli_unity.c)
#ifndef CLI_UNITY_H
#define CLI_UNITY_H

#include "includes/develop/editor/view.h"
#include "includes/program/command_line/command_line_base.h"
#include "includes/text/json_tree/json_tree.h"
#include "ui/cli/src/builds/builds.h"
#include "unity.h"

// the size of a NUL-terminated string, no longer than the pool
#define CLI_UNITY_LENGTH(text_) cellul.len(&(CatenaFinitaCfg){.src = (text_), .cap = POOL_BYTES})
// `size_` bytes at `text_` are exactly the string `requested_`
#define CLI_TEST_ASSERT_TEXT(requested_, text_, size_)                                                                 \
    do                                                                                                                 \
    {                                                                                                                  \
        TEST_ASSERT_EQUAL_UINT64(CLI_UNITY_LENGTH(requested_), (size_));                                               \
        if ((size_) > 0ULL)                                                                                            \
        {                                                                                                              \
            TEST_ASSERT_EQUAL_MEMORY((requested_), (text_), (size_));                                                  \
        }                                                                                                              \
    } while (0)
// the string `text_` contains the string `part_`. A failure names `text_`
#define CLI_TEST_ASSERT_CONTAINS(part_, text_)                                                                         \
    TEST_ASSERT_NOT_NULL_MESSAGE(                                                                                      \
        cellul.find(                                                                                                   \
            &(CatenaFinitaCfg){.src = (text_), .cap = POOL_BYTES, .other = (part_), .other_cap = POOL_BYTES}), \
        (text_))
// the string `text_` does not contain the string `part_`
#define CLI_TEST_ASSERT_NOT_CONTAINS(part_, text_)                                                                     \
    TEST_ASSERT_NULL(cellul.find(                                                                                      \
        &(CatenaFinitaCfg){.src = (text_), .cap = POOL_BYTES, .other = (part_), .other_cap = POOL_BYTES}))

// the memory pool started, once for the process: every suite's setUp calls it
void cli_unity_begun(void);

// one character of Unity's report onto the output line of the platform
void cli_unity_output_char(int character);
// the folder `name` under the working directory, deleted and created empty; its full path into `full`, PATH_MAX_LEN
// bytes
void cli_unity_folder(const char *name, char *full);
// the file `name` under the folder `root` written with the string `text`
void cli_unity_file(const char *root, const char *name, const char *text);
// each research paper of the tree given to `heard`, by its folder. A paper is a folder with a main.tex, at max three
// folders deep under theory/. The suite runs in build/cli_unit, two folders under the tree's top
void cli_unity_papers(void (*heard)(void *context, const char *folder), void *context);
// git run in `root` with `count` words, at max 6, the test failed unless it exits with 0
void cli_unity_git(const char *root, const char *const *words, unsigned int count);
// `size` bytes of JSON parsed into a tree the suite shares, in place of the last one. Returns the tree, its root in
// `*root`, JSON_NONE where the text is not JSON
const Json *cli_unity_parsed(const char *text, unsigned long long size, unsigned int *root);
// that tree's memory released, for a test that needs no cell allocated
void cli_unity_parsed_released(void);
// The temporary tier of the pool filled with cells of `owner`, so that the pool refuses the next temporary cell. Each
// cell is half the size of the last that the pool refused, down to one word. A case that fills the pool empties it
void cli_unity_pool_filled(const CellOwner *owner);
// each cell that cli_unity_pool_filled took given back
void cli_unity_pool_emptied(void);
// The frame of the view under `key`, built and read into the suite's own buffer, NULL for none. The next read
// replaces it
const ViewFrame *cli_unity_frame(const char *key);
// a string member of a node of that tree, the empty string where it has none
const char *cli_unity_member_text(unsigned int node, const char *name);
// The first item of the findings array `found` of that tree with the code `code` and a message that contains `part`,
// either NULL for any. Returns its node, JSON_NONE where none has them
unsigned int cli_unity_finding(unsigned int found, const char *code, const char *part);
// whether the completions contain the label `label`
int cli_unity_completes(const Completions *items, const char *label);
// what completes the build file at `path` of the tree at `root` at the end of its text `text`
const Completions *cli_unity_build_completed(const char *root, const char *path, const char *text);
// the address of the server `name`: 127.0.0.1 and `port`, or the variable ORIOR_<name>_ADDRESS read as host:port where
// it has a value; `host` NAME_MAX_LEN bytes
void cli_unity_server(const char *name, unsigned int port, char *host, unsigned int *at);
#endif
