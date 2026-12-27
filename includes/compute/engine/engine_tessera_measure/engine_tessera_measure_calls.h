// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// engine_tessera_measure_calls.h: the calls of tessera's measure into the system, which the platform gives in
// windows/windows_tessera_measure.c and posix/posix_tessera_measure.c. The daemon's measure includes it
#ifndef ENGINE_TESSERA_MEASURE_CALLS_H
#define ENGINE_TESSERA_MEASURE_CALLS_H

#ifdef __cplusplus
extern "C"
{
#endif

// the name of the library of NVML, as the system's loader finds it
#if defined(_WIN32)
#define TESSERA_NVML_LIBRARY "nvml.dll"
#else
#define TESSERA_NVML_LIBRARY "libnvidia-ml.so.1"
#endif

    // A process that the daemon watches by its pid. Windows holds a handle of it. Linux holds a descriptor of it where
    // the kernel gives one, and its start time from /proc in every case
    typedef struct TesseraProcess TesseraProcess;

    // The process of `pid` watched, or EMBED_NULL where the system does not let this process watch it
    TesseraProcess *tessera_process_open(unsigned long long pid);

    // 1 while the process lives, and 0 once it ended. A pid that a new process took counts as ended
    int tessera_process_lives(const TesseraProcess *process);

    // the watch let go. EMBED_NULL is no watch
    void tessera_process_release(TesseraProcess *process);

    // The counters of the device memory that each process uses, as the system counts it. Windows gives them through its
    // performance counters. Other systems give none, and NVML lists each process there
    typedef struct TesseraCounters TesseraCounters;

    // The counters opened, or EMBED_NULL where the system gives none or refuses them
    TesseraCounters *tessera_counters_open(void);

    // The bytes of the device of the adapter `luid` that the process `pid` uses, added into `used`. 1, or 0 where the
    // system could not read the counters
    int tessera_counters_read(TesseraCounters *counters, unsigned long long pid, unsigned long long luid,
                              unsigned long long *used);

    // the counters let go. EMBED_NULL is no counters
    void tessera_counters_close(TesseraCounters *counters);

#ifdef __cplusplus
}
#endif

#endif
