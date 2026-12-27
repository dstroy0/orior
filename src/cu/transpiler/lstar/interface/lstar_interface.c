// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// lstar_interface.c: a probe run through the interface. The probe starts through the platform's programs, and its
// output comes back through a pipe or a file. It runs to its end or its limit. The rule of its end is the system's
// (platform/windows/windows_probe.c, platform/posix/posix_probe.c).
#include "interface_internal.h"
#include "memoria_operor/memoria_operor.h"

// `read` bytes of the probe's output at `piece` stored in the answer, as many as its capacity holds past the `*total`
// before them, and counted whole
void interface_output_appended(InterfaceAnswer *answer, unsigned long long *total, const char *piece,
                               unsigned long long read)
{
    const unsigned long long capacity = (answer->output_capacity != 0ULL) ? (answer->output_capacity - 1ULL) : 0ULL;
    const unsigned long long room_left = (*total < capacity) ? (capacity - *total) : 0ULL;
    const unsigned long long copied = (room_left < read) ? room_left : read;
    if ((answer->output != EMBED_NULL) && (copied != 0ULL))
    {
        // a copy is at max one piece, which an embed_word represents
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = answer->output + *total, .src = piece, .bytes = (embed_word)copied);
    }
    *total += read;
}

// the answer's output ended by a zero byte inside its capacity, and its length whole
void interface_output_ended(InterfaceAnswer *answer, unsigned long long total)
{
    if ((answer->output != EMBED_NULL) && (answer->output_capacity != 0ULL))
    {
        const unsigned long long end =
            (total < (answer->output_capacity - 1ULL)) ? total : (answer->output_capacity - 1ULL);
        // the end is inside the capacity, which the caller's buffer allocates
        answer->output[(embed_word)end] = '\0';
    }
    answer->output_bytes = total;
}

unsigned long long interface_now(void)
{
    return platform_clock_ns() / INTERFACE_THOUSAND;
}

// what the pipe `pipe` holds now read into the answer: 1 once the pipe is at its end
static int interface_pipe_taken(unsigned long long pipe, InterfaceAnswer *answer, unsigned long long *total)
{
    char piece[INTERFACE_READ_BYTES];
    int ended = 0;
    unsigned long long got = platform_program_read_ready(pipe, piece, EMBED_SIZEOF(piece), &ended);
    while (got != 0ULL)
    {
        interface_output_appended(answer, total, piece, got);
        got = platform_program_read_ready(pipe, piece, EMBED_SIZEOF(piece), &ended);
    }
    return ended;
}

long interface_probe_begun(const InterfaceProbe *probe, InterfaceRunning *running, InterfaceAnswer *answer,
                           EngineError *error)
{
    running->started = 0;
    running->total = 0ULL;
    answer->ending = INTERFACE_ENDING_NOT_STARTED;
    answer->code = 0ULL;
    answer->fault = INTERFACE_FAULT_NONE;
    answer->output_bytes = 0ULL;
    answer->microseconds = 0ULL;
    if ((answer->output != EMBED_NULL) && (answer->output_capacity != 0ULL))
    {
        answer->output[0] = '\0';
    }
    if (!INTERFACE_CHECK((probe->command != EMBED_NULL) && (probe->command[0] != EMBED_NULL), probe, error,
                         ENGINE_ERROR_REQUEST))
    {
        return -1L;
    }
    char why[ENGINE_PATH_CAPACITY];
    VerbaLinea err_msg = mmgr_line_over(why, EMBED_SIZEOF(why));
    PlatformRefusal refusal = {0u, 0ULL};
    // the probe's command is the words of a program that it runs and writes to none of
    const PlatformStart start = {.words = probe->command,
                                 .output =
                                     (probe->output_path != EMBED_NULL) ? PLATFORM_OUTPUT_FILE : PLATFORM_OUTPUT_JOINED,
                                 .output_path = probe->output_path,
                                 .detached = 1,
                                 .found_on_path = 1,
                                 .fault_silent = 1,
                                 .err_msg = &err_msg,
                                 .refusal = &refusal};
    // Each end that a start makes is close-on-exec at its make on Linux, or on the list of the child on Windows. So
    // no start of another thread takes it, and two starts need no order
    running->began = interface_now();
    const int made = platform_program_started(&start, &running->program);
    if (!made)
    {
        const void *const named =
            (probe->output_path != EMBED_NULL) ? (const void *)probe->output_path : (const void *)probe;
        if (!INTERFACE_CHECK(refusal.stage != PLATFORM_REFUSED_ENDS, named, error, ENGINE_ERROR_RESOURCE))
        {
            return -1L;
        }
        answer->ending = INTERFACE_ENDING_NOT_STARTED;
        answer->code = refusal.code;
        return 0L;
    }
    running->drained = running->program.out == 0ULL;
    running->started = 1;
    return 0L;
}

int interface_probe_polled(InterfaceRunning *running, InterfaceAnswer *answer, unsigned long long microseconds)
{
    if (!running->started)
    {
        return 1;
    }
    const int ended = platform_program_ended_within(&running->program, microseconds);
    running->drained = running->drained || interface_pipe_taken(running->program.out, answer, &running->total);
    return ended;
}

long interface_probe_ended(InterfaceRunning *running, InterfaceAnswer *answer, int out_of_time, EngineError *error)
{
    if (!running->started)
    {
        return 0L;
    }
    if (out_of_time)
    {
        platform_program_group_killed(&running->program);
    }
    PlatformEnding ending = {0, 0ULL};
    const int waited = platform_program_ending(&running->program, &ending);
    answer->microseconds = interface_now() - running->began;
    // every process that the probe started and left ends with it
    platform_program_group_killed(&running->program);
    // The loop reads the rest of the pipe to its end, once every process with its write end ended. The loop leaves a
    // process outside the job or the group that still holds it after INTERFACE_DRAIN_MILLISECONDS, with the read so far
    // kept
    if (running->program.out != 0ULL)
    {
        const unsigned long long drained_from = interface_now();
        while (!running->drained &&
               ((interface_now() - drained_from) < (INTERFACE_DRAIN_MILLISECONDS * INTERFACE_THOUSAND)))
        {
            running->drained = interface_pipe_taken(running->program.out, answer, &running->total);
            if (!running->drained)
            {
                platform_paused((unsigned int)(INTERFACE_POLL_MICROSECONDS / INTERFACE_THOUSAND));
            }
        }
        interface_output_ended(answer, running->total);
    }
    platform_program_closed(&running->program);
    running->started = 0;
    if (!INTERFACE_CHECK(waited, running, error, ENGINE_ERROR_RESOURCE))
    {
        return -1L;
    }
    interface_ending_read(&ending, answer);
    if (out_of_time)
    {
        answer->ending = INTERFACE_ENDING_OUT_OF_TIME;
        answer->fault = INTERFACE_FAULT_NONE;
    }
    return 0L;
}

// The probe started (interface_probe_begun), then run to its end or its limit, with the pipe read as the probe writes
// it. The return is 0 where a wait read the end of the probe. It is also 0 where the probe did not start. It is -1
// where the system made no output file or pipe, or no wait read the end of the probe
static long interface_probe_start(const InterfaceProbe *probe, InterfaceAnswer *answer, EngineError *error)
{
    InterfaceRunning running;
    if (interface_probe_begun(probe, &running, answer, error) != 0L)
    {
        return -1L;
    }
    if (!running.started)
    {
        return 0L;
    }
    int out_of_time = 0;
    while (!out_of_time && !interface_probe_polled(&running, answer, INTERFACE_POLL_MICROSECONDS))
    {
        out_of_time =
            (probe->limit_microseconds != 0ULL) && ((interface_now() - running.began) >= probe->limit_microseconds);
    }
    return interface_probe_ended(&running, answer, out_of_time, error);
}

// the probe's output file read back: its length whole, and as much of it as the answer's capacity holds. 0, or -1 where
// no read took the file whole
static long interface_output_file_read(const InterfaceProbe *probe, InterfaceAnswer *answer, EngineError *error)
{
    PlatformFile *const file = platform_file_open(probe->output_path, "rb");
    if (!INTERFACE_CHECK(file != EMBED_NULL, probe->output_path, error, ENGINE_ERROR_RESOURCE))
    {
        return -1L;
    }
    char piece[INTERFACE_READ_BYTES];
    unsigned long long total = 0ULL;
    embed_word got = platform_file_read_items(piece, 1u, EMBED_SIZEOF(piece), file);
    while (got != 0u)
    {
        interface_output_appended(answer, &total, piece, got);
        got = platform_file_read_items(piece, 1u, EMBED_SIZEOF(piece), file);
    }
    const int whole = !platform_file_failed(file);
    platform_file_close(file);
    interface_output_ended(answer, total);
    return INTERFACE_CHECK(whole, probe->output_path, error, ENGINE_ERROR_RESOURCE) ? 0L : -1L;
}

long interface_probe_run(const InterfaceProbe *probe, InterfaceAnswer *answer, EngineError *error)
{
    if (interface_probe_start(probe, answer, error) != 0L)
    {
        return -1L;
    }
    // output that came through the pipe is in the answer already
    return (probe->output_path != EMBED_NULL) ? interface_output_file_read(probe, answer, error) : 0L;
}
