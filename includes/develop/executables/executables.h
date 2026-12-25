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
#include "../../base/callback_cfg/callback_cfg.h"
#include "../runner/runner.h"
#include "embed_dispatch_layout.h"
#include "executables_calls.h"

typedef struct
{
    int (*read)(const ExecutablesVersionCfg *args);
} ExecutablesVersionNs;
EMBED_TABLE_LAYOUT(ExecutablesVersionNs, read);
EMBED_TABLE_STORAGE ExecutablesVersionNs executables_version EMBED_UNUSED = {
    .read = executables_version_read,
};

typedef struct
{
    void (*cross_env)(const ExecutablesTypeCfg *args);
} ExecutablesTypeNs;
EMBED_TABLE_LAYOUT(ExecutablesTypeNs, cross_env);
EMBED_TABLE_STORAGE ExecutablesTypeNs executables_type EMBED_UNUSED = {
    .cross_env = executables_cross_env,
};

typedef struct
{
    int (*init)(const ExecutablesPathCfg *args);
} ExecutablesPathNs;
EMBED_TABLE_LAYOUT(ExecutablesPathNs, init);
EMBED_TABLE_STORAGE ExecutablesPathNs executables_path EMBED_UNUSED = {
    .init = executables_init,
};

typedef struct
{
    void (*built_advice)(const ExecutablesRootCfg *args);
    void (*run_result_advice)(const ExecutablesRootCfg *args);
    void (*advice)(const ExecutablesRootCfg *args);
} ExecutablesRootNs;
EMBED_TABLE_LAYOUT(ExecutablesRootNs, built_advice, run_result_advice, advice);
EMBED_TABLE_STORAGE ExecutablesRootNs executables_root EMBED_UNUSED = {
    .built_advice = executables_built_advice,
    .run_result_advice = executables_run_result_advice,
    .advice = executables_advice,
};

typedef struct
{
    void (*compare_build)(const ExecutablesCfg *args);
    void (*signature_print)(const ExecutablesCfg *args);
} ExecutablesNs;
EMBED_TABLE_LAYOUT(ExecutablesNs, compare_build, signature_print);
EMBED_TABLE_STORAGE ExecutablesNs executables_table EMBED_UNUSED = {
    .compare_build = executables_compare_build,
    .signature_print = executables_signature_print,
};

typedef struct
{
    int (*sign_steps)(const ExecutablesErrMsgCfg *args);
} ExecutablesErrMsgNs;
EMBED_TABLE_LAYOUT(ExecutablesErrMsgNs, sign_steps);
EMBED_TABLE_STORAGE ExecutablesErrMsgNs executables_err_msg EMBED_UNUSED = {
    .sign_steps = executables_sign_steps,
};

typedef struct
{
    void (*run_command)(const ExecutablesValuesCfg *args);
} ExecutablesValuesNs;
EMBED_TABLE_LAYOUT(ExecutablesValuesNs, run_command);
EMBED_TABLE_STORAGE ExecutablesValuesNs executables_values EMBED_UNUSED = {
    .run_command = executables_run_command,
};

#endif
