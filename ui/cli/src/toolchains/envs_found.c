// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// envs_found.c: the environments a tree contains found, at any depth to CLI_ENVS_DEPTH, nearest the top first, each
// with the packages the files beside it require
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../editor/files_internal.h"
#include "../../../../includes/json_tree/json_tree.h"
#include "../../../../includes/text/text.h"
#include "envs_internal.h"

// A folder to look in, and how deep it is below the top
typedef struct
{
    char path[CLI_PATH_MAX_LEN];
    unsigned int depth;
} CliEnvFolder;
// An environment found: its type, its place in the tree, and where the call reads its requirements
typedef struct
{
    const char *type;
    char place[CLI_PATH_MAX_LEN];
    char requires_from[CLI_PATH_MAX_LEN];
} CliFoundEnv;
// The search: the folders to look in, and the folder whose folders the call reads now and its depth. Also what it
// found, the order that the call writes it in, and the names that an environment's folder requires
typedef struct
{
    CliEnvFolder *pending;
    unsigned int pending_count;
    unsigned int pending_capacity;
    const char *folder;
    unsigned int folder_depth;
    CliFoundEnv *found;
    unsigned int count;
    unsigned int found_capacity;
    unsigned int *order;
    CliRequired required;
} CliEnvSearch;
// how many folders below the top a search for environments goes, the max folders that it queues to look in, and the max
// environments found. Also the folders and the environments that the call takes their capacities with
#define CLI_ENVS_DEPTH 5u
#define CLI_ENVS_PENDING 4096u
#define CLI_ENVS_MAX 1024u

typedef struct
{
    CliEnvSearch *search;
    const char *type;
    const char *place;
    const char *requires_from;
    const CliFoundEnv *one;
    const CliFoundEnv *other;
    const char *folder;
    const char *name;
    const char *root;
} EnvsFoundCtx;
