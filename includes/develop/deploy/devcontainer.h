// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// devcontainer.h: a tree's dev container, as its own devcontainer.json describes it, brought up with docker for a
// window to open the tree in. The file devcontainer.c finds the description and names the container, and
// devcontainer_plan.c reads its JSON. The file devcontainer_read.c reads it into a plan, and devcontainer_up.c writes
// docker's words and runs them.
//
// The code reads the description from `.devcontainer/devcontainer.json`, `.devcontainer.json`, or the first
// `.devcontainer/<name>/devcontainer.json`. It reads it as JSON with comments, and with a comma after the last item.
// Its image is `image`, or the one that `build.dockerfile` builds from `build.context` with `build.args` and
// `build.target`. The tree mounts at `workspaceFolder`, or at `/workspaces/<the tree's folder>` where it names none.
// The container runs with `containerEnv`, `mounts`, `runArgs` and `containerUser`. A command of orior's keeps it
// running, in place of the image's own.
//
// A description with `dockerComposeFile` brings up its `service` with docker compose, which mounts the tree as its
// files specify. The commands `onCreateCommand` and `postCreateCommand` run in the container once the code makes it,
// and `postStartCommand` each time it starts. The forms `${localWorkspaceFolder}`, `${localWorkspaceFolderBasename}`,
// `${containerWorkspaceFolder}`, `${containerWorkspaceFolderBasename}` and `${localEnv:NAME}` read as they do
// elsewhere.
//
// The code names the container for the tree, and finds it again by that name. Once brought up, it starts again as it is
#ifndef DEVCONTAINER_H
#define DEVCONTAINER_H
#include "../../program/command_line/command_line_base.h"
#include "embed_dispatch_layout.h"

typedef struct DevcontainerErrMsgCfg DevcontainerErrMsgCfg;
typedef struct DevcontainerPlanCfg DevcontainerPlanCfg;
typedef struct DevcontainerRootCfg DevcontainerRootCfg;
typedef struct DevcontainerTextCfg DevcontainerTextCfg;
typedef struct DevcontainerPlanContainerCfg DevcontainerPlanContainerCfg;
typedef struct DevcontainerPlanWordsCfg DevcontainerPlanWordsCfg;
typedef struct DevcontainerPlanWordsImageCfg DevcontainerPlanWordsImageCfg;
typedef struct DevcontainerCfg DevcontainerCfg;
typedef struct DevcontainerRootNameCfg DevcontainerRootNameCfg;
typedef struct DevcontainerPlanAtCfg DevcontainerPlanAtCfg;

// the max bytes a plan's texts take, the max entries of one of its lists, and the max commands it runs at a time
#define PLAN_TEXT (1u << 16u)

#define PLAN_LIST_MAX 256u

#define PLAN_COMMANDS_MAX 64u

// what the code builds a tree's dev container from: an image, a Dockerfile, or a compose project's service
enum
{
    SOURCE_IMAGE,
    SOURCE_BUILD,
    SOURCE_COMPOSE
};

// A list of a plan's texts, each the place in the plan's `text` it starts at
typedef struct
{
    unsigned int at[PLAN_LIST_MAX];
    unsigned int count;
} PlanList;

// One command the description runs in the container: a shell's line, its one word, where `line` is 1, else a program's
// words; `count` of the plan's `words` from `first`
typedef struct
{
    int line;
    unsigned int first;
    unsigned int count;
} PlanCommand;

// A tree's dev container, as its description specifies. Each text is the place in `text` where it starts. That is the
// description's file, the tree, the container's and the compose project's name, and the tree's folder in the container.
// The field `source` says what the container comes from. That is the `image`, or the `dockerfile` built from `context`
// with `args`, key and value in turn, and the `target` where `targeted` is 1. Or it is the compose `files` and their
// `service`, with `services` the ones brought up beside it.
//
// The field `env` contains name and value in turn, and `user` is the container's user where `has_user` is 1
typedef struct
{
    char text[PLAN_TEXT];
    unsigned int used;
    unsigned int file;
    unsigned int root;
    unsigned int name;
    unsigned int folder;
    unsigned int source;
    unsigned int image;
    unsigned int dockerfile;
    unsigned int context;
    PlanList args;
    int targeted;
    unsigned int target;
    PlanList files;
    unsigned int service;
    PlanList services;
    PlanList env;
    PlanList mounts;
    PlanList run_args;
    int has_user;
    unsigned int user;
    PlanList words;
    PlanCommand on_create[PLAN_COMMANDS_MAX];
    unsigned int on_creates;
    PlanCommand on_start[PLAN_COMMANDS_MAX];
    unsigned int on_starts;
} Plan;

// JSON with comments, and with a comma after the last item, as VS Code's files write it, made plain JSON into `plain`.
// The code takes out each comment outside a string, and each comma before a closing bracket
void deploy_plain_json(const DevcontainerTextCfg *args);
// the tree's description of its dev container into `file`, sized for PATH_MAX_LEN: 1, or 0 where it has none
int devcontainer_find(const DevcontainerCfg *args);
// the container's name for the tree at `root` into `name`, sized for PATH_MAX_LEN: the tree's folder as docker
// takes names, and a mark of its whole path
void devcontainer_name(const DevcontainerRootNameCfg *args);
// the tree's dev container as its description specifies into `plan`: 1, or 0 with why given
int devcontainer_plan(const DevcontainerRootCfg *args);
// the plan's text that starts at `at`
const char *deploy_plan_text(const DevcontainerPlanAtCfg *args);

// the address a window opens the tree at in the container named `container`, into `address`, sized for
// PATH_MAX_LEN
void deploy_plan_address(const DevcontainerPlanContainerCfg *args);
// the words of `docker build` for an image the description builds, and the image's name into `image`, sized for
// PATH_MAX_LEN: 1, or 0 where it builds none
int deploy_plan_build_words(const DevcontainerPlanWordsCfg *args);
// the words of `docker run` that make the container from `image`
void deploy_plan_run_words(const DevcontainerPlanWordsImageCfg *args);
// the words of `docker compose` that name the description's files and its project: 1, or 0 where it has none
int deploy_plan_compose_words(const DevcontainerPlanWordsCfg *args);
// the words of `docker exec` that run one of the description's commands in `container`
void deploy_plan_exec_words(const DevcontainerPlanCfg *args);
// the tree's dev container brought up: 1, or 0 with why given. The code starts it where it exists but does not run, and
// makes it where it does not exist. It runs its commands as the description specifies, and prints each docker line to
// `sink`. The address where a window opens the tree goes into `address`, sized for PATH_MAX_LEN
int devcontainer_up(const DevcontainerErrMsgCfg *args);

struct DevcontainerErrMsgCfg
{
    VerbaLinea *err_msg;
    const Plan *plan;
    char *address;
    QuerySink sink;
};

struct DevcontainerPlanCfg
{
    const Plan *plan;
    const char *container;
    Words *words;
    const PlanCommand *command;
};

struct DevcontainerRootCfg
{
    const char *root;
    Plan *plan_out;
    VerbaLinea *err_msg;
};

struct DevcontainerTextCfg
{
    const char *text;
    unsigned long long size;
    VerbaLinea *plain;
};

struct DevcontainerPlanContainerCfg
{
    const Plan *plan;
    const char *container;
    char *address;
};

struct DevcontainerPlanWordsCfg
{
    const Plan *plan;
    Words *words;
    char *image;
};

struct DevcontainerPlanWordsImageCfg
{
    const Plan *plan;
    Words *words;
    const char *image_read;
};

struct DevcontainerCfg
{
    const char *root;
    char *file;
};

struct DevcontainerRootNameCfg
{
    const char *root;
    char *name;
};

struct DevcontainerPlanAtCfg
{
    const Plan *plan;
    unsigned int at;
};

typedef struct
{
    void (*plain_json)(const DevcontainerTextCfg *args);
} DevcontainerTextNs;
EMBED_TABLE_LAYOUT(DevcontainerTextNs, plain_json);
EMBED_TABLE_STORAGE DevcontainerTextNs devcontainer_text EMBED_UNUSED = {
    .plain_json = deploy_plain_json,
};

typedef struct
{
    int (*find)(const DevcontainerCfg *args);
} DevcontainerNs;
EMBED_TABLE_LAYOUT(DevcontainerNs, find);
EMBED_TABLE_STORAGE DevcontainerNs devcontainer_table EMBED_UNUSED = {
    .find = devcontainer_find,
};

typedef struct
{
    void (*name)(const DevcontainerRootNameCfg *args);
} DevcontainerRootNameNs;
EMBED_TABLE_LAYOUT(DevcontainerRootNameNs, name);
EMBED_TABLE_STORAGE DevcontainerRootNameNs devcontainer_root_name EMBED_UNUSED = {
    .name = devcontainer_name,
};

typedef struct
{
    int (*plan)(const DevcontainerRootCfg *args);
} DevcontainerRootNs;
EMBED_TABLE_LAYOUT(DevcontainerRootNs, plan);
EMBED_TABLE_STORAGE DevcontainerRootNs devcontainer_root EMBED_UNUSED = {
    .plan = devcontainer_plan,
};

typedef struct
{
    const char *(*plan_text)(const DevcontainerPlanAtCfg *args);
} DevcontainerPlanAtNs;
EMBED_TABLE_LAYOUT(DevcontainerPlanAtNs, plan_text);
EMBED_TABLE_STORAGE DevcontainerPlanAtNs devcontainer_plan_at EMBED_UNUSED = {
    .plan_text = deploy_plan_text,
};

typedef struct
{
    void (*plan_address)(const DevcontainerPlanContainerCfg *args);
} DevcontainerPlanContainerNs;
EMBED_TABLE_LAYOUT(DevcontainerPlanContainerNs, plan_address);
EMBED_TABLE_STORAGE DevcontainerPlanContainerNs devcontainer_plan_container EMBED_UNUSED = {
    .plan_address = deploy_plan_address,
};

typedef struct
{
    int (*plan_build_words)(const DevcontainerPlanWordsCfg *args);
    int (*plan_compose_words)(const DevcontainerPlanWordsCfg *args);
} DevcontainerPlanWordsNs;
EMBED_TABLE_LAYOUT(DevcontainerPlanWordsNs, plan_build_words, plan_compose_words);
EMBED_TABLE_STORAGE DevcontainerPlanWordsNs devcontainer_plan_words EMBED_UNUSED = {
    .plan_build_words = deploy_plan_build_words,
    .plan_compose_words = deploy_plan_compose_words,
};

typedef struct
{
    void (*plan_run_words)(const DevcontainerPlanWordsImageCfg *args);
} DevcontainerPlanWordsImageNs;
EMBED_TABLE_LAYOUT(DevcontainerPlanWordsImageNs, plan_run_words);
EMBED_TABLE_STORAGE DevcontainerPlanWordsImageNs devcontainer_plan_words_image EMBED_UNUSED = {
    .plan_run_words = deploy_plan_run_words,
};

typedef struct
{
    void (*plan_exec_words)(const DevcontainerPlanCfg *args);
} DevcontainerPlanNs;
EMBED_TABLE_LAYOUT(DevcontainerPlanNs, plan_exec_words);
EMBED_TABLE_STORAGE DevcontainerPlanNs devcontainer_plan_table EMBED_UNUSED = {
    .plan_exec_words = deploy_plan_exec_words,
};

typedef struct
{
    int (*up)(const DevcontainerErrMsgCfg *args);
} DevcontainerErrMsgNs;
EMBED_TABLE_LAYOUT(DevcontainerErrMsgNs, up);
EMBED_TABLE_STORAGE DevcontainerErrMsgNs devcontainer_err_msg EMBED_UNUSED = {
    .up = devcontainer_up,
};

#endif
