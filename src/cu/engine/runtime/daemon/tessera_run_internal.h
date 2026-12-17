// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// What the tessera_run_*.c pieces share: its includes, types and the functions one piece calls in another
#ifndef TESSERA_RUN_INTERNAL_H
#define TESSERA_RUN_INTERNAL_H

#if !defined(_WIN32)
// fork, exec, the affinity mask, the pid descriptor, waitid, flock, gmtime_r and the clock are outside strict C11
#endif
#include "../../../../../includes/codecs/obsignatio/obsignatio.h"
#include "../../../../../includes/engine_tessera_run/engine_tessera_run_calls.h"
#include "../../../../../includes/platform/platform.h"
#include "tessera.h"

#if defined(_WIN32)
#define NOMINMAX
#include <windows.h>
#else
#include "../../../../../includes/platform/posix/posix_kernel.h"
#endif

#if defined(_WIN32)
#define RUN_SEPARATOR '\\'
#else
#define RUN_SEPARATOR '/'
#endif

typedef struct
{
    unsigned long long processors;
    const char *name;
    const char *parent;
    int child;
    int command;
} RunRequest;

unsigned long long run_now(void);

void run_pause(unsigned long long microseconds);

unsigned long long run_self_pid(void);

int run_arguments(int count, char **arguments, RunRequest *request);

int run_signum(const RunRequest *request, char **arguments, int count, EngineSignum *signum, EngineError *error);

int run_path_joined(const char *first, const char *second, char *path, size_t capacity);

unsigned long long run_limit(const char *name, unsigned long long fallback);

int run_record_read(const char *path, char state[RUN_STATE_CAPACITY], unsigned long long numbers[RUN_NUMBERS]);

void run_log(const char *records, const char *entry);

int run_start(PlatformProgram *child, char *const *words, int count, unsigned long long mask, RunChannel *channel);

int run_ended(const PlatformProgram *child, unsigned long long microseconds);

int run_finish(PlatformProgram *child);

int run_cpu(const PlatformProgram *child, unsigned long long *microseconds);

unsigned long long run_end_command(PlatformProgram *child, unsigned long long grace);

void run_record_launched(RunChannel *channel, unsigned long long pid);

char **run_channel_open(RunChannel *channel, const RunRequest *request, char *const *words, int count,
                        const EngineSignum *signum, int *started_count);

void run_channel_close(RunChannel *channel);

void run_wait(const PlatformProgram *child, RunChannel *channel, const TesseraClient *client, TesseraTicket *ticket,
              EngineError *error);

int run_child(const RunRequest *request, char **arguments, int count, unsigned long long mask, const char *label);

#endif
