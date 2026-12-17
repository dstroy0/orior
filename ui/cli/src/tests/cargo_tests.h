// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cargo_tests.h: a tree's Rust tests, found as Cargo and the test harness find them, and run with cargo test.
//
// Each Cargo.toml of the tree that makes a package gives its targets: the library, each binary and each test. That is
// by its [lib], [[bin]] and [[test]] tables, and by the files that Cargo finds on its own. The code follows each
// target's modules from its first file, `mod name;` by `mod name;`. In each file, every function marked `#[test]`, or
// with an attribute whose path ends in `test` as `#[tokio::test]`, is a test. A test has a name as impero names a
// Python one, its file first, `src/files.rs::listing::name`. It runs by the name that the harness gives it,
// `files::listing::name`.
//
// A run gives each target its own cargo test, every target's at once, with the words that rust-analyzer gives an editor
// for a test. That is the package by its name, the target, and `--no-fail-fast`. Then the names of the tests asked of
// it, given to the harness with `--exact`, or none where the run asks for every test of it. Then `--show-output`, and
// `--include-ignored` where the run names each test.
//
// The code reads the harness's own report, and does not set RUSTC_BOOTSTRAP for its report in JSON. Cargo builds every
// crate again for it, and again for the next build without it. The code passes on each result as the harness prints it.
// As the process ends, it passes on each failure's message and the line it failed at, from the panic that it reports. A
// target whose build fails fails each of its tests with the compiler's first error (cargo_scan.c, cargo_targets.c,
// cargo_found.c, cargo_run.c, cargo_binary.c)
#ifndef CARGO_TESTS_H
#define CARGO_TESTS_H
#include "embed_dispatch_layout.h"
#include "testing.h"

typedef struct CliCargoTestsIdCfg CliCargoTestsIdCfg;
typedef struct CliCargoTestsInputCfg CliCargoTestsInputCfg;
typedef struct CliCargoTestsCfg CliCargoTestsCfg;

// the max tests found, and the bytes their texts take
#define CLI_CARGO_FOUND 16384u
#define CLI_CARGO_TEXT (1u << 22u)

// what a target is: the library, a binary, or a test
#define CLI_CARGO_LIB 0u
#define CLI_CARGO_BIN 1u
#define CLI_CARGO_TEST 2u

// A target of a package as Cargo builds it: its type, and its name, NULL for the library
typedef struct
{
    unsigned int type;
    const char *name;
} CliCargoTarget;

// A test as Cargo runs it: the test, its package's manifest in the tree, its package, and its target. Also its name as
// the harness gives it
typedef struct
{
    CliTest test;
    const char *manifest;
    const char *package;
    CliCargoTarget target;
    const char *full;
} CliCargoFound;

// the bytes of a piece of the tests' texts, past which a text longer takes a piece of its own size
#define CLI_CARGO_PIECE (64ULL << 10u)

// A piece of the tests' texts: the piece put before it, the bytes put in it and those it contains, and its bytes
typedef struct CliCargoPieceStruct
{
    struct CliCargoPieceStruct *next;
    unsigned long long used;
    unsigned long long capacity;
    char text[];
} CliCargoPiece;

// The Rust tests of a tree and the texts they take, with 1 in `full` where one did not fit. The tests are in a cell at
// their max, CLI_CARGO_FOUND at max. Their texts are in pieces that never move, the newest first, CLI_CARGO_TEXT bytes
// at max. Every cell is the temporary tier's, and the call that finds the tests gives each back as it ends
typedef struct
{
    CliCargoFound *found;
    unsigned int count;
    unsigned int capacity;
    CliCargoPiece *pieces;
    unsigned long long used;
    int full;
} CliCargoTests;

// whether `id`, a test's name or a file's path, is of Rust (cargo_found.c)
int cli_cargo_is_rust(const CliCargoTestsIdCfg *args);
// the Rust tests of the tree at `root` into `tests`, package by package in the order of their manifests' paths. The
// code gives back those that `tests` contained before
void cli_cargo_find(const CliCargoTestsCfg *args);
// how many cargo tests a run of `supplied`, `count` tests by their names or files by their paths, starts (cargo_run.c)
unsigned int cli_cargo_targets_free(const CliCargoTestsInputCfg *args);
// the program that runs the test `id`, and the name that the harness gives it, built as cargo test builds it. Also the
// package's folder for it to run in, for a debugger to start it. Each goes into a field sized for CLI_PATH_MAX_LEN: 1,
// or 0 with why given, as where the name or the program passes that room (cargo_binary.c)
int cli_cargo_binary(const CliCargoTestsIdCfg *args);

struct CliCargoTestsIdCfg
{
    const char *id;
    const char *root;
    char *program;
    char *full;
    char *package;
    VerbaLinea *err_msg;
};

struct CliCargoTestsInputCfg
{
    const char *root;
    const char *const *supplied;
    unsigned int count;
};

struct CliCargoTestsCfg
{
    const char *root;
    CliCargoTests *tests;
};

typedef struct
{
    int (*cargo_is_rust)(const CliCargoTestsIdCfg *args);
    int (*cargo_binary)(const CliCargoTestsIdCfg *args);
} CliCargoTestsIdNs;
EMBED_TABLE_LAYOUT(CliCargoTestsIdNs, cargo_is_rust, cargo_binary);
EMBED_TABLE_STORAGE CliCargoTestsIdNs cli_cargo_tests_id EMBED_UNUSED = {
    .cargo_is_rust = cli_cargo_is_rust,
    .cargo_binary = cli_cargo_binary,
};

typedef struct
{
    void (*cargo_find)(const CliCargoTestsCfg *args);
} CliCargoTestsNs;
EMBED_TABLE_LAYOUT(CliCargoTestsNs, cargo_find);
EMBED_TABLE_STORAGE CliCargoTestsNs cli_cargo_tests_table EMBED_UNUSED = {
    .cargo_find = cli_cargo_find,
};

typedef struct
{
    unsigned int (*cargo_targets_free)(const CliCargoTestsInputCfg *args);
} CliCargoTestsInputNs;
EMBED_TABLE_LAYOUT(CliCargoTestsInputNs, cargo_targets_free);
EMBED_TABLE_STORAGE CliCargoTestsInputNs cli_cargo_tests_input_table EMBED_UNUSED = {
    .cargo_targets_free = cli_cargo_targets_free,
};

#endif
