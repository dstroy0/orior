// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// launch.c: the launch. It holds the host's clock and its turn given up, and the launch bounded and timed. Also the
// answers read, the container out, and a dry run written.
#include "../../../../../../includes/error_frame/error_note.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/platform/platform_device.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "cubin_run_internal.h"
#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"

CubinRunClocks s_clocks;

// the host's clock in nanoseconds, from a start of its own and only ever read against itself
unsigned long long cubin_run_host_now(void)
{
    return platform_clock_ns();
}

// the host's turn given up while the part runs, so that reading the stop event does not occupy the processor
static void cubin_run_host_yield(void)
{
    platform_paused(0ULL);
}

// 1 where the last launch broke rule 7 of cubin_safe. The process launches nothing after it, and leaves the memory that
// the launch holds where it is. A launch that the part did not give back can still use it
int s_launch_timed_out = 0;

// 1 where the last launch broke rule 8 of cubin_safe. The call reads it from the fault telemetry of the part, or the
// own word of the driver on the stop event. Then the part faulted, its context is corrupt, and the program answers the
// launch as refused
int s_launch_faulted = 0;

// the memory of the part that a launch takes, allotted once and kept at the largest size that a question of the
// process needs. It holds the cases, a word for each thread, and the room where each thread writes its answer
static void *s_in = NULL;

static size_t s_in_room = 0u;

static void *s_out = NULL;

static size_t s_out_room = 0u;

// the shared region of a question that names one, which every thread of its launch can reach. The carrier takes it and
// keeps it as it does the cases, and fills it with CUBIN_RUN_FILL before each answered launch
static void *s_shared = NULL;

static size_t s_shared_room = 0u;

unsigned long long cubin_run_cases_address(void)
{
    // the device pointer is the address that the kernel reads as its first parameter, and a uintptr_t holds it
    return (unsigned long long)(uintptr_t)s_in;
}

// The memory of the part at `*address`, `*room` bytes of it, grown to `needed`. The call gives it back and takes it
// again where it is smaller, and keeps it where it is not. The cell outlasts each question and grows across them,
// and the process alone holds its life: the persistent tier of the pool of the device. 0, or
// CUBIN_RUN_STATUS_OUT_OF_MEMORY where the pool refuses it
static CubinRunStatus cubin_run_room(void **address, size_t *room, size_t needed)
{
    if (*room >= needed)
    {
        return 0;
    }
    platform_device_given(*address, platform_place_g_program_owner);
    *address = NULL;
    *room = 0u;
    const int taken = platform_device_room_taken(needed, platform_place_g_program_owner, 0, address);
    *room = taken ? needed : 0u;
    return taken ? 0 : CUBIN_RUN_STATUS_OUT_OF_MEMORY;
}

// One launch of `function` over `arguments` under rule 7 of cubin_safe. It runs alone between the two fences of a
// bounded launch of the platform, which stamp the clock of the part (theory/crossing, Crossing/Fence.lean). The call
// reads the done word of the second fence with no wait on it. It reads until the part reaches it, the driver gives
// an error, or CUBIN_SAFE_LAUNCH_BOUND passes on the host clock. Its block latency in nanoseconds goes into
// `nanoseconds`.
//
// The return is 0, or the status that the driver gave. It is CUDA_ERROR_LAUNCH_TIMEOUT where the launch broke the
// rule, by the own timeout of the driver or by the bound
static CubinRunStatus cubin_run_bounded(void *function, void **arguments, const CubinRunShape *shape,
                                        unsigned long long *nanoseconds)
{
    *nanoseconds = 0ULL;
    if (s_launch_timed_out)
    {
        return CUBIN_SAFE_STATUS_LAUNCH_TIMEOUT;
    }
    // every fault already stamped thrown away first; only one the launch to come stamps then counts against it (rule 8)
    const unsigned long long drain_began = cubin_run_host_now();
    cubin_run_telemetry_drain();
    const unsigned long long launch_began = cubin_run_host_now();
    s_clocks.telemetry += launch_began - drain_began;
    PlatformDeviceBounded bounded;
    CubinRunStatus status =
        platform_device_bounded_launched(function, shape->blocks, shape->threads, 0u, arguments, &bounded)
            ? 0
            : ((bounded.status != 0) ? bounded.status : CUBIN_SAFE_STATUS_LAUNCH_FAILED);
    const unsigned long long began = cubin_run_host_now();
    unsigned long long waited = 0ULL;
    // The loop ends on its condition, and each early end clears its flag.
    int going = 1;
    while (going && (status == 0))
    {
        const int reached = platform_device_bounded_reached(&bounded);
        waited = cubin_run_host_now() - began;
        if (reached)
        {
            going = 0;
            continue;
        }
        // a stream with no work left answers 0 before the done word reaches the host, which the call reads again
        const CubinRunStatus answered = (bounded.status == 0) ? CUBIN_SAFE_STATUS_NOT_READY : bounded.status;
        if ((answered != CUBIN_SAFE_STATUS_NOT_READY) || (cubin_safe_launch(answered, waited) != CUBIN_SAFE))
        {
            status = answered;
            going = 0;
            continue;
        }
        cubin_run_host_yield();
    }
    // rule 8: the call reads the fault telemetry of the part, and the own word of the driver on the stop event with
    // it. A launch that faulted the part halts the process, and the program answers it as refused. The error of the
    // driver names it. Where only the stamp caught it, the name is a failed launch
    const unsigned long long faulted_began = cubin_run_host_now();
    s_clocks.launch += faulted_began - launch_began;
    const int faulted = cubin_run_telemetry_faulted(status);
    s_clocks.telemetry += cubin_run_host_now() - faulted_began;
    if (cubin_safe_fault(faulted, status) == CUBIN_SAFE_LAUNCH_FAULT)
    {
        s_launch_timed_out = 1;
        s_launch_faulted = 1;
        return (status != 0) ? status : CUBIN_SAFE_STATUS_LAUNCH_FAILED;
    }
    if (cubin_safe_launch(status, waited) != CUBIN_SAFE)
    {
        s_launch_timed_out = 1;
        return CUBIN_SAFE_STATUS_LAUNCH_TIMEOUT;
    }
    // the time between the stamps of the two fences bounds the run of the launch (stamps_bound)
    *nanoseconds = (status == 0) ? platform_device_bounded_nanoseconds() : 0ULL;
    return status;
}

// The least and the max block latency of the last timed question, the runs P6 reads (cubin_run_timed)
unsigned long long s_timed_least;

unsigned long long s_timed_max;

// the register count that the part reports for the last kernel that a launch loaded
// (platform_device_kernel_facts_read), or CUBIN_RUN_REGISTERS_UNREAD before the call reads it. The program reads the
// count from the part, and no question walks up to the boundary to find it
unsigned int s_part_registers = CUBIN_RUN_REGISTERS_UNREAD;

// `launches` launches of `function` over `arguments`, one at a time, each under rule 7 of cubin_safe. The call sums
// their block latencies into `nanoseconds`, and puts the least and the max of them into s_timed_least and
// s_timed_max. The return is 0, or the status that the driver gave the first launch that did not return clean. The
// call launches none after it. The timer belongs to the part and not to the host, and counts the same at any clock of
// the multiprocessors of the part
static CubinRunStatus cubin_run_timed(void *function, void **arguments, const CubinRunShape *shape,
                                      unsigned int launches, unsigned long long *nanoseconds)
{
    CubinRunStatus status = 0;
    *nanoseconds = 0ULL;
    s_timed_least = 0ULL;
    s_timed_max = 0ULL;
    for (unsigned int launch = 0u; (status == 0) && (launch < launches); launch += 1u)
    {
        unsigned long long latency = 0ULL;
        // the timer register read before and after the launch where one is open: the launch's cost is its
        // advance, in the clock's own count. Otherwise the time between the stamps of the fences
        unsigned int before = 0u;
        unsigned int after = 0u;
        const int clocked = cubin_run_clock_read(&before);
        status = cubin_run_bounded(function, arguments, shape, &latency);
        if ((status == 0) && clocked && cubin_run_clock_read(&after))
        {
            latency = (unsigned long long)(after - before);
        }
        if (status == 0)
        {
            *nanoseconds += latency;
            s_timed_least = ((launch == 0u) || (latency < s_timed_least)) ? latency : s_timed_least;
            s_timed_max = (latency > s_timed_max) ? latency : s_timed_max;
        }
    }
    return status;
}

// The answers, read as the kernel wrote them into `written`. Before the launch, the room of `count` threads holds
// CUBIN_RUN_FILL_WORD. Every thread writes its answer one stride from the thread before it. The writes reach
// `(count - 1)` strides plus the words that one thread writes. The stride is that reach over the count, rounded up. The
// words that a thread writes are what the write of the last thread adds past the strides before it.
//
// That is true where the room that a thread leaves past what it writes is less than the count of threads. It must also
// be true that the last word that the last thread writes differs from the fill. The answer of each case goes into
// s_answers. It is the first two words that its thread wrote, with a word that it did not write read as 0
static void cubin_run_answers_read(const unsigned int *written, unsigned int count)
{
    unsigned long long reach = (unsigned long long)count * CUBIN_RUN_OUT_ROOM;
    while ((reach > 0ULL) && (written[reach - 1ULL] == CUBIN_RUN_FILL_WORD))
    {
        reach -= 1ULL;
    }
    const unsigned long long stride = (reach + count - 1ULL) / count;
    const unsigned long long words = (stride != 0ULL) ? (reach - ((unsigned long long)(count - 1u) * stride)) : 0ULL;
    for (unsigned int place = 0u; place < s_case_count; place += 1u)
    {
        for (unsigned int word = 0u; word < CUBIN_RUN_OUT_WORDS; word += 1u)
        {
            s_answers[place][word] = (word < words) ? written[((unsigned long long)place * stride) + word] : 0u;
        }
    }
}

// The container in s_container, loaded, with its kernel launched as `shape` specifies. Every thread gets a case: thread
// t takes case t of the cases, taken round. The answer of each case goes into s_answers as the kernel wrote it. Where
// `launches` is not 0, the call times that many launches after it into `nanoseconds`. The return is 0, or the status
// that the driver gave. The process holds its tessera job from its first question, and the launch goes to the part at
// once
CubinRunStatus cubin_run_launch(const char *kernel, const CubinRunShape *shape, unsigned int launches,
                                unsigned long long *nanoseconds)
{
    void *module = NULL;
    void *function = NULL;
    unsigned int count = shape->threads * shape->blocks;
    const size_t in_bytes = (size_t)count * sizeof(s_cases[0]);
    const size_t out_bytes = (size_t)count * CUBIN_RUN_OUT_ROOM * sizeof(unsigned int);
    // the cases given and the words written end with this call: cells of the temporary tier
    unsigned int (*const given)[CUBIN_RUN_IN_WORDS] =
        platform_cell_taken(in_bytes, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const written =
        platform_cell_taken(out_bytes, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if ((given == NULL) || (written == NULL))
    {
        platform_cell_released(given, platform_place_g_program_owner);
        platform_cell_released(written, platform_place_g_program_owner);
        return -1;
    }
    for (unsigned int thread = 0u; thread < count; thread += 1u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = given[thread], .src = s_cases[thread % s_case_count],
                   .bytes = sizeof(s_cases[0]));
    }
    const unsigned long long load_began = cubin_run_host_now();
    // the platform reaches the driver and the primary context of the part once for the process
    CubinRunStatus status = 0;
    if (!platform_device_library_loaded(s_container, &module) ||
        !platform_device_library_kernel(module, kernel, &function))
    {
        status = (platform_device_status_last() != 0) ? platform_device_status_last() : CUBIN_RUN_STATUS_UNKNOWN;
    }
    if (status == 0)
    {
        // the count of the registers that the kernel allots, as the part counts it, read from the loaded kernel
        // before any launch
        PlatformDeviceKernelFacts facts;
        s_part_registers =
            platform_device_kernel_facts_read(function, &facts) ? facts.registers : CUBIN_RUN_REGISTERS_UNREAD;
    }
    const unsigned long long memory_began = cubin_run_host_now();
    s_clocks.load += memory_began - load_began;
    status = (status == 0) ? cubin_run_room(&s_in, &s_in_room, in_bytes) : status;
    status = (status == 0) ? cubin_run_room(&s_out, &s_out_room, out_bytes) : status;
    status =
        ((status == 0) && !platform_device_crossed_into(s_in, given, in_bytes)) ? CUBIN_RUN_STATUS_UNKNOWN : status;
    platform_cell_released(given, platform_place_g_program_owner);
    status = ((status == 0) && !platform_device_filled(s_out, CUBIN_RUN_FILL, out_bytes)) ? CUBIN_RUN_STATUS_UNKNOWN
                                                                                          : status;
    // the shared region where the shape names one. A question with none gets 0 as the fourth parameter, and the cross
    // passes no access through it
    const size_t shared_bytes = (size_t)shape->shared;
    status = ((status == 0) && (shared_bytes != 0u)) ? cubin_run_room(&s_shared, &s_shared_room, shared_bytes) : status;
    status = ((status == 0) && (shared_bytes != 0u) && !platform_device_filled(s_shared, CUBIN_RUN_FILL, shared_bytes))
                 ? CUBIN_RUN_STATUS_UNKNOWN
                 : status;
    void *shared = (shared_bytes != 0u) ? s_shared : NULL;
    s_clocks.memory += cubin_run_host_now() - memory_began;
    void *arguments[] = {&s_in, &s_out, &count, &shared};
    unsigned long long answered_latency = 0ULL;
    status = (status == 0) ? cubin_run_bounded(function, arguments, shape, &answered_latency) : status;
    if (s_launch_timed_out)
    {
        platform_cell_released(written, platform_place_g_program_owner);
        *nanoseconds = 0ULL;
        return status;
    }
    const unsigned long long read_began = cubin_run_host_now();
    status =
        ((status == 0) && !platform_device_crossed_out(written, s_out, out_bytes)) ? CUBIN_RUN_STATUS_UNKNOWN : status;
    if (status == 0)
    {
        cubin_run_answers_read(written, count);
    }
    platform_cell_released(written, platform_place_g_program_owner);
    s_clocks.memory += cubin_run_host_now() - read_began;
    *nanoseconds = 0ULL;
    status = ((status == 0) && (launches != 0u)) ? cubin_run_timed(function, arguments, shape, launches, nanoseconds)
                                                 : status;
    if (s_launch_timed_out)
    {
        return status;
    }
    // the module of the question, given back, so that a process that carries many loads the code of one question at
    // a time. The call keeps the memory that its launch took for the next question
    const unsigned long long freed_began = cubin_run_host_now();
    platform_device_library_unloaded(module);
    s_clocks.memory += cubin_run_host_now() - freed_began;
    return status;
}

// 1 once a question first passed the gate and the fault telemetry opened beside the platform
int s_driver_opened = 0;

int cubin_run_driver_opened(int standby)
{
    if (s_driver_opened)
    {
        return 1;
    }
    PlatformDeviceFacts facts;
    if (!platform_device_facts_read(&facts))
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "the driver was not reached");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
        return 0;
    }
    // the process is one job on the tessera daemon from here to its end. The facts above took the device storage, and
    // the daemon counts it as located. A job that the daemon refuses stops the run, and the note gives why
    if (!cubin_run_job_admitted(standby))
    {
        return 0;
    }
    // the fault telemetry of the part, opened beside the platform, for rule 8 to read after each launch. Where it is
    // not there, a run goes on under rule 7 alone, and prints the warning
    cubin_run_telemetry_open();
    s_driver_opened = 1;
    // the teacher starts its carriers on standby after this record (QRY_CARRIER_OPENED)
    if (!standby)
    {
        (void)qry_member_append(QRY_CARRIER_OPENED, "", 0ULL, QRY_ORDINARY);
    }
    return 1;
}

// 1 where the run is dry. The program writes every question and checks it against the gate as always, and none
// reaches the driver
int s_dry = 0;

// against the vendor's own disassembler, which scaffolding compiles the same C through
unsigned int s_facets = 0u;

// The code as it would reach the part, `size` bytes of it, passed as the blob of the run named as `answers_path` with
// .code for its extension. It is the object of the --diff-output-against-vendor facet, for the cross to read against
// the own disassembler of the vendor. It is the code after the safety word, the code section of the container, passed
// whatever the verdict of the gate. The call also passes a question that the gate blocked
void cubin_run_code_out(const char *answers_path, const unsigned char *code, unsigned long long size)
{
    char path[CUBIN_RUN_LINE];
    const char *const dot = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = answers_path,
                                       .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '.');
    const int stem = (dot != NULL) ? (int)(dot - answers_path)
                                   : (int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = answers_path,
                                                     .cap = PLATFORM_TEXT_TO_TERMINATOR);
    {
        VerbaLinea buffer_line = mmgr_line_over(path, sizeof(path));
        mmgr_line_put_max(&buffer_line, answers_path, (size_t)(stem));
        mmgr_line_put(&buffer_line, ".code");
        (void)mmgr_line_finish(&buffer_line);
    }
    qry_member_append(path, code, size, QRY_ORDINARY);
}

// What a dry run would pass the part, a record for each question. It has the shape of the question, the verdict of the
// gate, its cases, and each place of its code. With the --query facet, the call writes every place. Without it, it
// writes only the places that differ from the first question of the run, read back as our reader reads them. The call
// stores the code of the first question as dry_base.bin, and writes every place of it. The record is a blob dry.txt of
// the run, a blob for each question, and the base, the blob dry_base.bin
void cubin_run_dry_written(unsigned long long code_size, unsigned int registers, unsigned int launches,
                           const CubinRunShape *shape, unsigned int verdict, unsigned long long at)
{
    const char *const path = "dry.txt";
    const char *const base_path = "dry_base.bin";
    VerbaLinea *const dry = &s_dry_line;
    mmgr_line_put(dry, "question: ");
    mmgr_line_decimal(dry, (unsigned long long)(code_size), 0u);
    mmgr_line_put(dry, " bytes of code, ");
    mmgr_line_decimal(dry, (unsigned long long)(registers), 0u);
    mmgr_line_put(dry, " registers, ");
    mmgr_line_decimal(dry, (unsigned long long)(shape->threads), 0u);
    mmgr_line_put(dry, " threads in ");
    mmgr_line_decimal(dry, (unsigned long long)(shape->blocks), 0u);
    mmgr_line_put(dry, " blocks, ");
    mmgr_line_decimal(dry, (unsigned long long)(shape->shared), 0u);
    mmgr_line_put(dry, " shared bytes, ");
    mmgr_line_decimal(dry, (unsigned long long)(launches), 0u);
    mmgr_line_put(dry, " launches, ");
    mmgr_line_decimal(dry, (unsigned long long)(s_case_count), 0u);
    mmgr_line_put(dry, " cases; the gate: ");
    mmgr_line_put(dry, cubin_safe_name(verdict));
    if (verdict != CUBIN_SAFE)
    {
        mmgr_line_put(dry, " at byte ");
        mmgr_line_decimal(dry, (unsigned long long)(at), 0u);
    }
    // the first two words of each case, the first 64 cases where a question contains more
    mmgr_line_put(dry, "\n  cases");
    for (unsigned int place = 0u; (place < s_case_count) && (place < 64u); place += 1u)
    {
        mmgr_line_put(dry, " ");
        mmgr_line_hex(dry, (unsigned long long)(s_cases[place][0]), 0u);
        mmgr_line_put(dry, ",");
        mmgr_line_hex(dry, (unsigned long long)(s_cases[place][1]), 0u);
    }
    mmgr_line_put(dry, (s_case_count > 64u) ? " ..." : "");
    mmgr_line_put(dry, "\n");
    // the base, read from the run once a process, or the code of this question where the run holds none
    static unsigned char s_base[CUBIN_RUN_BYTES];
    static unsigned long long s_base_size = 0ULL;
    static int s_base_read = 0;
    if (!s_base_read)
    {
        s_base_size = cubin_run_input(base_path, s_base, sizeof(s_base));
        s_base_read = 1;
    }
    // the question that makes the base writes every place, and each later question differs from it
    const unsigned long long base_size = s_base_size;
    if ((s_base_size == 0ULL) && (code_size != 0ULL) && (code_size <= sizeof(s_base)))
    {
        qry_member_append(base_path, s_code, code_size, QRY_ORDINARY);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_base, .src = s_code, .bytes = (size_t)code_size);
        s_base_size = code_size;
    }
    for (unsigned long long place = 0ULL; (place + 16ULL) <= code_size; place += 16ULL)
    {
        const int base_matches =
            ((place + 16ULL) <= base_size) &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &s_code[place], .other = &s_base[place], .bytes = 16u) == 0);
        if (base_matches && !(s_facets & CUBIN_FACET_QUERY))
        {
            continue;
        }
        const unsigned long long low =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &s_code[place], .width = MMGR_ENDIAN_64);
        const unsigned long long high =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &s_code[place + 8u], .width = MMGR_ENDIAN_64);
        char text[256];
        if (!sass_encoding_read(&s_machine, low, high, place, text, sizeof(text)))
        {
            VerbaLinea buffer_line = mmgr_line_over(text, sizeof(text));
            mmgr_line_put(&buffer_line, "no form");
            (void)mmgr_line_finish(&buffer_line);
        }
        mmgr_line_put(dry, "  ");
        mmgr_line_hex(dry, (unsigned long long)(place), 4u);
        mmgr_line_put(dry, "  ");
        mmgr_line_hex(dry, (unsigned long long)(low), 16u);
        mmgr_line_put(dry, " ");
        mmgr_line_hex(dry, (unsigned long long)(high), 16u);
        mmgr_line_put(dry, "  ");
        mmgr_line_put(dry, text);
        mmgr_line_put(dry, "\n");
    }
    cubin_run_member_written(dry, path, QRY_ORDINARY, 0);
}
