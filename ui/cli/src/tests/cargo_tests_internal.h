// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cargo_tests_internal.h: what the cargo test sources share. That is one file's text, read as the search for tests
// reads it, and the capacity that the search stores what files contain in
#ifndef CARGO_TESTS_INTERNAL_H
#define CARGO_TESTS_INTERNAL_H
#include "../../../../includes/pool/pool.h"
#include "../../../../includes/json_tree/json_tree.h"
#include "cargo_tests.h"
#include "embed_dispatch_layout.h"

typedef struct CliCargoTestsACtx CliCargoTestsACtx;
typedef struct CliCargoTestsTextCtx CliCargoTestsTextCtx;
typedef struct CliCargoTestsTextSizeCtx CliCargoTestsTextSizeCtx;
typedef struct CliCargoTestsCtx CliCargoTestsCtx;

// what a token of Rust's text is to the search, by its leaf's roles. That is an attribute that marks a test, and the
// name that declares a function or a module. Also the brace that opens or closes a region, and the end of a statement
#define CLI_RUST_TEST 0u
#define CLI_RUST_FUNCTION 1u
#define CLI_RUST_MODULE 2u
#define CLI_RUST_OPEN 3u
#define CLI_RUST_CLOSE 4u
#define CLI_RUST_END 5u

// A token: its type, where its text starts in the file and its bytes, and the line it is on, counted from 0
typedef struct
{
    unsigned int type;
    unsigned long long start;
    unsigned int size;
    unsigned int line;
} CliRustToken;

// What one file contains for the search: a test, or a module that the file names with `mod name;`. That is where the
// modules written in the file that it is in start in the capacity's names, joined by `::`, and its name. Also the line
// that a test's name is on
typedef struct
{
    int test;
    unsigned long long inline_names;
    unsigned long long name;
    unsigned int line;
} CliRustItem;

// What the search reads into: one file's tokens, in a cell of their count. Also what the followed files contain, stored
// in turn as the search follows each file. The call lets it go once the search finishes it and the files that it names.
// Last, the bytes that their names take, each in a cell at their max
typedef struct
{
    CliRustToken *tokens;
    unsigned int token_count;
    unsigned long long token_capacity;
    CliRustItem *items;
    unsigned int item_count;
    unsigned long long item_capacity;
    char *names;
    unsigned long long name_used;
    unsigned long long name_capacity;
} CliCargoScan;

extern CliCargoScan g_cli_cargo_scan;

// A target and its first file, as a path from the package's folder
typedef struct
{
    unsigned int type;
    char name[CLI_NAME_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
} CliCargoFirst;

// the next line of `size` bytes from `at`, trimmed, as its start and length. 1, or 0 where none remains
// (cargo_targets.c)
int cli_cargo_line(const CliCargoTestsTextCtx *args);
// the name of the package that a Cargo.toml describes, into `name`, sized for CLI_NAME_MAX_LEN. 1, or 0 where it
// describes none
int cli_cargo_package_name(const CliCargoTestsCtx *args);
// `a` and `b` joined by `between`, into `out`, sized for `capacity`, with either left out where it is empty
void cli_cargo_join(const CliCargoTestsACtx *args);
// the targets of the package that a Cargo.toml in `folder` describes, `package` its name, each with its first file.
// That is the library, the binaries and the tests, as Cargo finds them. Their count into `count`
const CliCargoFirst *cli_cargo_targets(const CliCargoTestsTextSizeCtx *args);
// the targets cli_cargo_targets found given back, which their next finding does as well (cargo_targets.c)
void cli_cargo_firsts_free(void);

// the tokens of `size` bytes of Rust, read off the leaves that its grammar's walk saves, each with the line that it is
// on. The call counts them, then puts them into a cell of their count, and gives the cell of the file before back
// (cargo_scan.c)
void cli_cargo_tokens(const CliCargoTestsCtx *args);
// what the tokens contain, put after what the search contains. The count put
unsigned int cli_cargo_scan(const CliCargoTestsCtx *args);

struct CliCargoTestsACtx
{
    const char *a;
    const char *b;
    const char *between;
    char *out;
    unsigned long long capacity;
};

struct CliCargoTestsTextCtx
{
    const char *text;
    unsigned long long size;
    unsigned long long *at;
    const char **line;
    unsigned long long *length;
};

struct CliCargoTestsTextSizeCtx
{
    const char *text;
    unsigned long long size;
    const char *folder;
    const char *package;
    unsigned int *count;
};

struct CliCargoTestsCtx
{
    const char *text;
    unsigned long long size;
    char *name;
};

typedef struct
{
    int (*cargo_line)(const CliCargoTestsTextCtx *args);
} CliCargoTestsTextNs;
EMBED_TABLE_LAYOUT(CliCargoTestsTextNs, cargo_line);
EMBED_TABLE_STORAGE CliCargoTestsTextNs cli_cargo_tests_text_internal EMBED_UNUSED = {
    .cargo_line = cli_cargo_line,
};

typedef struct
{
    int (*cargo_package_name)(const CliCargoTestsCtx *args);
    void (*cargo_tokens)(const CliCargoTestsCtx *args);
    unsigned int (*cargo_scan)(const CliCargoTestsCtx *args);
} CliCargoTestsNsTable;
EMBED_TABLE_LAYOUT(CliCargoTestsNsTable, cargo_package_name, cargo_tokens, cargo_scan);
EMBED_TABLE_STORAGE CliCargoTestsNsTable cli_cargo_tests_internal EMBED_UNUSED = {
    .cargo_package_name = cli_cargo_package_name,
    .cargo_tokens = cli_cargo_tokens,
    .cargo_scan = cli_cargo_scan,
};

typedef struct
{
    void (*cargo_join)(const CliCargoTestsACtx *args);
} CliCargoTestsANs;
EMBED_TABLE_LAYOUT(CliCargoTestsANs, cargo_join);
EMBED_TABLE_STORAGE CliCargoTestsANs cli_cargo_tests_a_internal EMBED_UNUSED = {
    .cargo_join = cli_cargo_join,
};

typedef struct
{
    const CliCargoFirst *(*cargo_targets)(const CliCargoTestsTextSizeCtx *args);
} CliCargoTestsTextSizeNs;
EMBED_TABLE_LAYOUT(CliCargoTestsTextSizeNs, cargo_targets);
EMBED_TABLE_STORAGE CliCargoTestsTextSizeNs cli_cargo_tests_text_size_internal EMBED_UNUSED = {
    .cargo_targets = cli_cargo_targets,
};

#endif
