// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// executables.h: the programs that a tree's builds make. The file gives the jobs that build them, and where the call
// finds each once the build makes it. Also how the call signs and runs it, and what the reader learns of it
// (executables.c and the executables_*.c beside it).
//
// The call reads the build scripts from the tree's folders five deep. It skips the folders that a build writes into or
// that a package manager fills, and those whose names start with a dot. A job's id is `executable/<script>:<name>`,
// with the script by its path in the tree. The call reads back the program that it made from the id and the build's
// lines.
#ifndef EXECUTABLES_H
#define EXECUTABLES_H
#include "../../../../includes/executables/executables_calls.h"
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../runs/runner.h"
#include "embed_dispatch_layout.h"

typedef struct
{
    int (*read)(const CliExecutablesVersionCfg *args);
} CliExecutablesVersionNs;
EMBED_TABLE_LAYOUT(CliExecutablesVersionNs, read);
EMBED_TABLE_STORAGE CliExecutablesVersionNs cli_executables_version EMBED_UNUSED = {
    .read = cli_executables_version_read,
};

typedef struct
{
    void (*cross_env)(const CliExecutablesTypeCfg *args);
} CliExecutablesTypeNs;
EMBED_TABLE_LAYOUT(CliExecutablesTypeNs, cross_env);
EMBED_TABLE_STORAGE CliExecutablesTypeNs cli_executables_type EMBED_UNUSED = {
    .cross_env = cli_executables_cross_env,
};

typedef struct
{
    int (*init)(const CliExecutablesPathCfg *args);
} CliExecutablesPathNs;
EMBED_TABLE_LAYOUT(CliExecutablesPathNs, init);
EMBED_TABLE_STORAGE CliExecutablesPathNs cli_executables_path EMBED_UNUSED = {
    .init = cli_executables_init,
};

typedef struct
{
    void (*built_advice)(const CliExecutablesRootCfg *args);
    void (*run_result_advice)(const CliExecutablesRootCfg *args);
    void (*advice)(const CliExecutablesRootCfg *args);
} CliExecutablesRootNs;
EMBED_TABLE_LAYOUT(CliExecutablesRootNs, built_advice, run_result_advice, advice);
EMBED_TABLE_STORAGE CliExecutablesRootNs cli_executables_root EMBED_UNUSED = {
    .built_advice = cli_executables_built_advice,
    .run_result_advice = cli_executables_run_result_advice,
    .advice = cli_executables_advice,
};

typedef struct
{
    void (*compare_build)(const CliExecutablesCfg *args);
    void (*signature_print)(const CliExecutablesCfg *args);
} CliExecutablesNs;
EMBED_TABLE_LAYOUT(CliExecutablesNs, compare_build, signature_print);
EMBED_TABLE_STORAGE CliExecutablesNs cli_executables_table EMBED_UNUSED = {
    .compare_build = cli_executables_compare_build,
    .signature_print = cli_executables_signature_print,
};

typedef struct
{
    int (*sign_steps)(const CliExecutablesErrMsgCfg *args);
} CliExecutablesErrMsgNs;
EMBED_TABLE_LAYOUT(CliExecutablesErrMsgNs, sign_steps);
EMBED_TABLE_STORAGE CliExecutablesErrMsgNs cli_executables_err_msg EMBED_UNUSED = {
    .sign_steps = cli_executables_sign_steps,
};

typedef struct
{
    void (*run_command)(const CliExecutablesValuesCfg *args);
} CliExecutablesValuesNs;
EMBED_TABLE_LAYOUT(CliExecutablesValuesNs, run_command);
EMBED_TABLE_STORAGE CliExecutablesValuesNs cli_executables_values EMBED_UNUSED = {
    .run_command = cli_executables_run_command,
};

#endif
