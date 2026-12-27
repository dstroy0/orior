// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// engine_tessera_run_calls.h: the part of tessera_run_internal.h that the platform and the shared headers under
// includes/ use. The engine includes it too
#ifndef ENGINE_TESSERA_RUN_CALLS_H
#define ENGINE_TESSERA_RUN_CALLS_H
#include "../../../base/ingest/ingest.h"
#include "../../../platform/platform.h"
#if defined(_WIN32)
#define NOMINMAX
#include <windows.h>
#else
#include "../../../platform/posix/posix_kernel.h"
#endif

#ifdef __cplusplus
extern "C"
{
#endif

#define RUN_RUNNING_MICROSECONDS 2000000ULL
#define RUN_SWEEP_MICROSECONDS 1000000ULL
// until a parent and its child greeted each other, each reads the other's record this often
#define RUN_GREETING_MICROSECONDS 20000ULL
// a keepalive unchanged this long sends the child to look for its parent ($TESSERA_RUN_SILENT_MS)
#define RUN_SILENT_MICROSECONDS 10000000ULL
// a parent that still locks its record and sent no keepalive this long gives no answer
// ($TESSERA_RUN_UNRESPONSIVE_MS)
#define RUN_UNRESPONSIVE_MICROSECONDS 60000000ULL
// the grace of a command asked to end, before the rest of it ends by force
#define RUN_GRACE_MICROSECONDS 10000000ULL
// how often the child reads a command asked to end for the rest of it
#define RUN_ENDING_MICROSECONDS 100000ULL
#define RUN_MILLION 1000000ULL
#define RUN_THOUSAND 1000ULL
// the exit of a child that ended its command for want of a parent, as timeout(1) exits when it ends one
#define RUN_ORPHANED 124
#define RUN_FAILED 125
#define RUN_NOT_STARTED 127
#define RUN_NICER 10
#define RUN_PROCESSORS 64u
// the words put before a watched command: the child tessera_run, --parent, the records' path and --
#define RUN_WATCH_WORDS 4
#define RUN_RECORD_CAPACITY 160u
#define RUN_STATE_CAPACITY 16u
#define RUN_ENTRY_CAPACITY 2048u
#define RUN_NUMBERS 4

    // the parent's side of a child tessera_run. Their records share one path, before .parent, .child and .log. The
    // parent locks .parent open for its whole life, .child is the child's, and .log holds the child's entries. Its
    // named_records is that path as the child names it. The parent records the pid it launched, then the pid the child
    // reports it has.
    //
    // Across the VM, a child in WSL, the child's record carries its command's processor time and the wall time of the
    // reading. Both are on the child's own clock, which no job here uses. The rate between two of its records is the
    // command's processors
    typedef struct
    {
        char records[ENGINE_PATH_CAPACITY];
        char named_records[ENGINE_PATH_CAPACITY];
        char program[ENGINE_PATH_CAPACITY];
        int open;
        int across;
        int bound;
        unsigned long long launched;
        unsigned long long child;
        unsigned long long keepalive;
        unsigned long long reported;
        unsigned long long reported_wall;
        unsigned long long rate;
        char state[RUN_STATE_CAPACITY];
#if defined(_WIN32)
        HANDLE record;
#else
    int record;
#endif
    } RunChannel;

    embed_word run_own_path(char *path, embed_word capacity);

    // the whole processors of the job, written to $TESSERA_RUN_PROCESSORS for the command and every process it
    // starts to read. The workers a command starts are the processors its job has
    int run_processors_named(unsigned long long processors);

    int run_record_make(RunChannel *channel, const char *path);

    void run_record_put(RunChannel *channel, const char *line, embed_word length);

    void run_record_close(RunChannel *channel);

    int run_parent_alive(const char *parent);

    // The calls of each system (platform/windows/windows_tessera_run.c, platform/posix/posix_tessera_run.c). The first
    // notes that the command runs unmeasured, where a read of its processor time fails. The second leaves the
    // interrupts of the terminal to the command, which ends, while this process waits for it
    void run_unmeasured_noted(void);

    void run_interrupts_passed(void);
#if (defined(_WIN32))

    int run_names_wsl(const char *program);

    int run_mounted_path(const char *path, char *mounted, embed_word capacity);

    int run_wsl_program(char *mounted, embed_word capacity);
#endif

#ifdef __cplusplus
}
#endif

#endif
