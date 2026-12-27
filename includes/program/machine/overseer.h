// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// overseer.h: the overseer, the telemetry gatherer of the window's main thread. Each process that the program starts
// for a language server or a script plugin, and each remote session, has a record here under its name. The modules that
// start and drive them report events, and the overseer holds the state that each event gives. Its tick reads each
// process's memory and processor time, and ends a process past the limits of its record with a notice.
//
// The window's dots read the states. A dot shows green and blinks while a record starts, and it shows solid green while
// the record is up. It shows yellow and blinks while the record stops or its link has errors. It shows red and blinks
// after an error, and it shows solid red where the record failed for good. No other module holds a state (overseer.c)
#ifndef OVERSEER_H
#define OVERSEER_H
#include "../../base/system_calls/command_line_base.h"
#include "embed_dispatch_layout.h"

#ifdef __cplusplus
extern "C"
{
#endif

    typedef struct OverseerCfg OverseerCfg;

// the values of a record's `role`: a language server, a script plugin's host, and a remote session
#define OVERSEER_SERVER 0u
#define OVERSEER_PLUGIN 1u
#define OVERSEER_REMOTE 2u

// the states, in the order of their weight, from `OVERSEER_NONE` to `OVERSEER_CRITICAL`
#define OVERSEER_NONE 0u
#define OVERSEER_STARTING 1u
#define OVERSEER_UP 2u
#define OVERSEER_STOPPING 3u
#define OVERSEER_ERROR 4u
#define OVERSEER_CRITICAL 5u

// The events and the state that each gives. `SPAWNED` and `CONNECTING` give `OVERSEER_STARTING`, and `SPAWNED`
// also records the pid. `READY` gives `OVERSEER_UP`, and `SHUTDOWN` and `LINK_ERROR` give `OVERSEER_STOPPING`.
// `ENDED` gives `OVERSEER_ERROR`, and `FAILED` and `LINK_LOST` give `OVERSEER_CRITICAL`. `STOPPED` removes the
// record. `ASKED` and `ANSWERED` start and end the time of an ask
#define OVERSEER_SPAWNED 0u
#define OVERSEER_CONNECTING 1u
#define OVERSEER_READY 2u
#define OVERSEER_SHUTDOWN 3u
#define OVERSEER_LINK_ERROR 4u
#define OVERSEER_ENDED 5u
#define OVERSEER_FAILED 6u
#define OVERSEER_LINK_LOST 7u
#define OVERSEER_STOPPED 8u
#define OVERSEER_ASKED 9u
#define OVERSEER_ANSWERED 10u

// the milliseconds between two ticks, half a blink, and the ticks that a processor share must stay past its limit
#define OVERSEER_TICK_MS 2000ULL
#define OVERSEER_BLINK_MS 500ULL
#define OVERSEER_CPU_TICKS 3u

    // One record as the window reads it. It has its name, its `role`, its state and its working set in bytes. Then it
    // has its percent of one processor over the last tick
    typedef struct
    {
        char name[NAME_MAX_LEN];
        unsigned int role;
        unsigned int state;
        unsigned long long working;
        unsigned int cpu_percent;
    } OverseerSeen;

    // the event `event` of the record `name`, its `role` given, with the process `pid` for `OVERSEER_SPAWNED`. The
    // event makes a record where none has the name, and `OVERSEER_STOPPED` removes it
    void overseer_report(const OverseerCfg *args);
    // the limits of the record `name`: `memory_bytes` of working set, `cpu_percent` of one processor, and `ask_ms` for
    // one ask, each 0 for none. `end` with `context` ends its process where it goes past one of them
    void overseer_limits(const OverseerCfg *args);
    // the tick at `now_ms`: each process read, each limit applied, and a telemetry line for each record where
    // `telemetry` is 1. 1 where a state changed since the last tick, else 0
    int overseer_tick(const OverseerCfg *args);
    // the records of the `role` given into `seen_out`, `max` at most, in the order of their names: their
    // count
    unsigned int overseer_seen(const OverseerCfg *args);
    // the heaviest state among the records of the `role` given, OVERSEER_NONE where it has none
    unsigned int overseer_worst(const OverseerCfg *args);
    // whether a dot of the state `state` shows at `now_ms`. A state that blinks shows for half of each blink
    int overseer_lit(const OverseerCfg *args);
    // the time of the next tick or the next half blink after `now_ms`, 0 where the overseer has no record; and whether
    // a record's state blinks
    unsigned long long overseer_due_ms(const OverseerCfg *args);
    int overseer_blinking(void);
    // every record given back as the program ends
    void overseer_end(void);
    // One event of the confinement of the process `name`, of `kind` such as "dropped", with `detail`, appended as a
    // line of confinement.jsonl in orior's own folder. The call holds no record. Each append, and the move of a full
    // file before it, runs as one job of the log's ring. A thread of any process's reader makes the call. Past
    // OVERSEER_LOG_MAX bytes the file becomes confinement.jsonl.1
    void overseer_logged(const OverseerCfg *args);

    struct OverseerCfg
    {
        const char *name;
        unsigned int role;
        unsigned int event;
        unsigned long long pid;
        unsigned long long memory_bytes;
        unsigned int cpu_percent;
        unsigned long long ask_ms;
        void (*end)(void *context);
        void *context;
        unsigned long long now_ms;
        int telemetry;
        unsigned int state;
        OverseerSeen *seen_out;
        unsigned int max;
        const char *kind;
        const char *detail;
    };

    typedef struct
    {
        void (*report)(const OverseerCfg *args);
        void (*limits)(const OverseerCfg *args);
        int (*tick)(const OverseerCfg *args);
        unsigned int (*seen)(const OverseerCfg *args);
        unsigned int (*worst)(const OverseerCfg *args);
        int (*lit)(const OverseerCfg *args);
        unsigned long long (*due_ms)(const OverseerCfg *args);
        void (*logged)(const OverseerCfg *args);
    } OverseerNs;
    EMBED_TABLE_LAYOUT(OverseerNs, report, limits, tick, seen, worst, lit, due_ms, logged);
    EMBED_TABLE_STORAGE OverseerNs process_overseer EMBED_UNUSED = {
        .report = overseer_report,
        .limits = overseer_limits,
        .tick = overseer_tick,
        .seen = overseer_seen,
        .worst = overseer_worst,
        .lit = overseer_lit,
        .due_ms = overseer_due_ms,
        .logged = overseer_logged,
    };

#ifdef __cplusplus
}
#endif

#endif
