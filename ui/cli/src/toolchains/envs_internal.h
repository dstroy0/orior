// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// envs_internal.h: what the environments' modules share: the names a folder requires, read and written (envs.c)
#ifndef ENVS_INTERNAL_H
#define ENVS_INTERNAL_H
#include "embed_dispatch_layout.h"
#include "envs.h"

typedef struct CliEnvsCtx CliEnvsCtx;
typedef struct CliEnvsOutCtx CliEnvsOutCtx;

// the max names that one folder requires, and their bytes. The call takes the names' and the bytes' capacities at these
#define CLI_ENVS_NAMES 1024u
#define CLI_ENVS_TEXT (1u << 20u)

// A name required: where it starts in the text, and its bytes
typedef struct
{
    unsigned int start;
    unsigned int length;
} CliRequiredName;

// The names a folder requires and their texts, each in a cell at their max, released through buf_release
typedef struct
{
    CliRequiredName *name;
    unsigned int count;
    unsigned int capacity;
    char *text;
    unsigned int used;
    unsigned int text_capacity;
} CliRequired;

// the cells of `required` taken on the temporary tier, for CLI_ENVS_NAMES names and CLI_ENVS_TEXT bytes. Empty where
// the tier refuses them
void cli_required_alloc(const CliEnvsCtx *args);
// the names that a folder's files require, read into `required`. The names that it contained before go
void cli_required_in(const CliEnvsCtx *args);

struct CliEnvsCtx
{
    CliRequired *required;
    const char *folder;
};

struct CliEnvsOutCtx
{
    const CliRequired *required_read;
    VerbaLinea *out;
};

typedef struct
{
    void (*required_alloc)(const CliEnvsCtx *args);
    void (*required_in)(const CliEnvsCtx *args);
} CliEnvsNsTable;
EMBED_TABLE_LAYOUT(CliEnvsNsTable, required_alloc, required_in);
EMBED_TABLE_STORAGE CliEnvsNsTable cli_envs_internal EMBED_UNUSED = {
    .required_alloc = cli_required_alloc,
    .required_in = cli_required_in,
};

#endif
