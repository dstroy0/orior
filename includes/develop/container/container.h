// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// container.h: orior's container, read. That is whether a process is under another in the system's tree, and the
// processes under one. Also how often a supervised process can die and start again (container.c). Last, the calls that
// the system gives for the container itself (command_line_base.h, the platform files)
#ifndef CONTAINER_H
#define CONTAINER_H
#include "../../base/system_calls/system_calls.h"
#include "embed_dispatch_layout.h"

typedef struct ContainerRootCfg ContainerRootCfg;
typedef struct ContainerRootIdCfg ContainerRootIdCfg;
typedef struct ContainerRestartsCfg ContainerRestartsCfg;
typedef struct ContainerCfg ContainerCfg;
typedef struct ContainerAtCfg ContainerAtCfg;
typedef struct ContainerRestartsAtCfg ContainerRestartsAtCfg;

// the max deaths a supervisor counts
#define RESTARTS_MAX 64u

// How often a supervised process can die and start again: at max `max` deaths in any span of `within` milliseconds, the
// deaths' moments stored oldest first. The call stops and reports one past that. A supervisor of Erlang's does the same
// to a child that fails faster than a new start can help
typedef struct
{
    unsigned int max;
    unsigned long long within;
    unsigned long long death[RESTARTS_MAX];
    unsigned int deaths;
} Restarts;

// the processes that the system lists, a cell counted to `owner`, with their count into `count`. While a list fills its
// cell, the call lists them again in a cell twice as large, up to PROCESSES_MAX. The cell, or EMBED_NULL with none
// counted where the cellblock could not meet it
Process *container_processes_alloc(const ContainerCfg *args);
// 1 where the process `id` is `root` or is under it in the tree `parents` gives, `count` of them
int container_under(const ContainerRootIdCfg *args);
// 1 where the process `id` is a process started outside the container, or is under one, in the tree `parents` gives,
// `count` of them. The call does not read `root`. The container leaves each such process out (programs.c)
int started_outside_under(const ContainerRootIdCfg *args);
// the processes under `root` in the tree `parents` gives, by child and parent, each once, children after their
// parents, into `found`: their count
unsigned int container_descendants(const ContainerRootCfg *args);
void container_restarts_init(const ContainerRestartsCfg *args);
// a death counted at the moment `at`, in milliseconds. 1 where the process can start again
int container_restarts_dy(const ContainerRestartsAtCfg *args);
// the deaths counted within the span ending at `at`
unsigned int container_restarts_count(const ContainerAtCfg *args);

struct ContainerRootCfg
{
    unsigned int root;
    const Process *parents;
    unsigned int count;
    unsigned int *found;
    unsigned int capacity;
};

struct ContainerRootIdCfg
{
    unsigned int root;
    unsigned int id;
    const Process *parents;
    unsigned int count;
};

struct ContainerRestartsCfg
{
    Restarts *restarts;
    unsigned int max;
    unsigned long long within;
};

struct ContainerCfg
{
    const CellOwner *owner;
    unsigned int *count_pointer;
};

struct ContainerAtCfg
{
    unsigned long long at;
    const Restarts *restarts_read;
};

struct ContainerRestartsAtCfg
{
    Restarts *restarts;
    unsigned long long at;
};

typedef struct
{
    Process *(*processes_alloc)(const ContainerCfg *args);
} ContainerNs;
EMBED_TABLE_LAYOUT(ContainerNs, processes_alloc);
EMBED_TABLE_STORAGE ContainerNs container_container EMBED_UNUSED = {
    .processes_alloc = container_processes_alloc,
};

typedef struct
{
    int (*under)(const ContainerRootIdCfg *args);
} ContainerRootIdNs;
EMBED_TABLE_LAYOUT(ContainerRootIdNs, under);
EMBED_TABLE_STORAGE ContainerRootIdNs container_root_id EMBED_UNUSED = {
    .under = container_under,
};

typedef struct
{
    unsigned int (*descendants)(const ContainerRootCfg *args);
} ContainerRootNs;
EMBED_TABLE_LAYOUT(ContainerRootNs, descendants);
EMBED_TABLE_STORAGE ContainerRootNs container_root EMBED_UNUSED = {
    .descendants = container_descendants,
};

typedef struct
{
    void (*restarts_init)(const ContainerRestartsCfg *args);
} ContainerRestartsNs;
EMBED_TABLE_LAYOUT(ContainerRestartsNs, restarts_init);
EMBED_TABLE_STORAGE ContainerRestartsNs container_restarts EMBED_UNUSED = {
    .restarts_init = container_restarts_init,
};

typedef struct
{
    int (*restarts_dy)(const ContainerRestartsAtCfg *args);
} ContainerRestartsAtNs;
EMBED_TABLE_LAYOUT(ContainerRestartsAtNs, restarts_dy);
EMBED_TABLE_STORAGE ContainerRestartsAtNs container_restarts_at EMBED_UNUSED = {
    .restarts_dy = container_restarts_dy,
};

typedef struct
{
    unsigned int (*restarts_count)(const ContainerAtCfg *args);
} ContainerAtNs;
EMBED_TABLE_LAYOUT(ContainerAtNs, restarts_count);
EMBED_TABLE_STORAGE ContainerAtNs container_at EMBED_UNUSED = {
    .restarts_count = container_restarts_count,
};

#endif
