// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cycle_record_launch.cu: the resident program, the launch, the check against the interpreter, the latch
#include "../../../../../includes/platform/platform_device.h"
#include "cycle_record_internal.h"
#include "embed_types.h"

#include "../../../../../includes/base/error_frame/error_note.h"
#include "memoria_operor/memoria_operor.h"

// the kernels of a record program, one for each width and for a program with a division and one without
PLATFORM_DEVICE_KERNEL(cycle_record_64_divides_kernel, CycleRecordLaunch launch)
#if defined(__CUDACC__)
{
    cycle_record_lanes<64u, 1u>(launch);
}
#endif

PLATFORM_DEVICE_KERNEL(cycle_record_64_kernel, CycleRecordLaunch launch)
#if defined(__CUDACC__)
{
    cycle_record_lanes<64u, 0u>(launch);
}
#endif

PLATFORM_DEVICE_KERNEL(cycle_record_wide_divides_kernel, CycleRecordLaunch launch)
#if defined(__CUDACC__)
{
    cycle_record_lanes<ENGINE_RECORD_LIMBS_MAX, 1u>(launch);
}
#endif

PLATFORM_DEVICE_KERNEL(cycle_record_wide_kernel, CycleRecordLaunch launch)
#if defined(__CUDACC__)
{
    cycle_record_lanes<ENGINE_RECORD_LIMBS_MAX, 0u>(launch);
}
#endif

// the owner that the cells of a launch count to
#define CYCLE_LAUNCH_PLACE ((unsigned int)platform_place_g_engine_owner)

// The compiled program run resident. The call arranges its block for this run and sends it to the device. It then
// launches the program, and launches it again from where its block records it, until every lane ends. The host reads
// the block back only between launches, when the seal of the block holds.
//
// Three faults error on the run. One is a device block whose seal does not match, written while no launch referenced
// it. The others are a launch that failed, and a launch that left the block anywhere but yielded or done. The copy of
// the host then stays sealed at the fault, with the module and the site of the error.
//
// The program runs on as many thread blocks as the device fits at once, or fewer where the lanes need fewer. A thread
// block takes the threads that the shared memory of its registers fits. Where the lanes are few, it takes their share
// of the processors of the device in whole warps. A launch of a few thousand lanes then reaches every processor, and
// not only a few thread blocks.
static int cycle_record_resident(const CycleRecord *record, CycleCompiledLaunch program, EngineError *error)
{
    const unsigned long long share = (program.count + record->processors - 1ULL) / record->processors;
    const unsigned long long warps = ((share + 31ULL) / 32ULL) * 32ULL;
    // at max record->threads, itself at max CYCLE_BLOCK
    const unsigned int threads = (unsigned int)((warps < record->threads) ? warps : record->threads);
    const unsigned long long needed = (program.count + threads - 1ULL) / threads;
    // the device's thread blocks at once are a small count, far under 2^31
    const unsigned int blocks = (unsigned int)((needed < record->resident) ? needed : record->resident);
    const unsigned long long register_bytes = threads * record->thread_bytes;
    EngineProgramBlock *const block = record->block;
    const unsigned long long ttl =
        1000ULL * cycle_environment_microseconds("CYCLE_RECORD_TTL", CYCLE_PROGRAM_TTL_MICROSECONDS);
    const unsigned long long wdt = 1000ULL * CYCLE_PROGRAM_WDT_MICROSECONDS;
    const EngineSignum signature = block->signature;
    const unsigned long long generation = block->generation + 1ULL;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = block, .bytes = EMBED_SIZEOF(EngineProgramBlock), .val = 0u);
    block->signature = signature;
    block->generation = generation;
    block->command = ENGINE_PROGRAM_RUN;
    block->grant_registers = record->registers;
    block->grant_threads = (unsigned long long)blocks * threads;
    block->grant_bytes = record->local_bytes * block->grant_threads;
    // the kernel's own shared memory, and its threads' registers at this launch's threads
    block->grant_shared = (record->shared_bytes - record->register_bytes) + register_bytes;
    block->state = ENGINE_PROGRAM_PLACED;
    block->span = record->file_limbs;
    block->ttl = ttl;
    block->wdt = wdt;
    block->lanes = program.count;
    // the block keeps a device address as a 64-bit word, as it keeps every word
    block->result = (unsigned long long)(embed_word)program.out;
    block->result_words = program.count * record->out_limbs;
    block->checksum = cycle_block_seal(block);
    program.hot = record->hot;
    // the block is 64-bit words throughout, and the program reads it as them at its device address
    program.block = (unsigned long long *)record->device_block;
    program.ttl = ttl;
    program.checkin_every = wdt / CYCLE_PROGRAM_CHECKINS_PER_WDT;
    program.places = record->places;
    EngineProgramBlock *const device_block = record->device_block;
    int ok = CYCLE_CHECK(tessera_job_crossed_into(device_block, block, EMBED_SIZEOF(EngineProgramBlock)) &&
                             tessera_job_cleared(record->hot, EMBED_SIZEOF(CycleHot)),
                         device_block, error, ENGINE_ERROR_RESOURCE);
    int running = ok;
    while (running != 0)
    {
        ok = CYCLE_CHECK(tessera_job_crossed_out(block, device_block, EMBED_SIZEOF(EngineProgramBlock)), device_block,
                         error, ENGINE_ERROR_RESOURCE) &&
             CYCLE_CHECK(block->checksum == cycle_block_seal(block), block, error, ENGINE_ERROR_LOGIC);
        if (ok == 0)
        {
            break;
        }
        block->launches += 1ULL;
        block->owner = block->launches;
        block->state = ENGINE_PROGRAM_RUNNING;
        program.launch_number = block->launches;
        // a launch's start and its thread blocks gone begin at 0, and the next lane runs on from the last launch's
        ok = CYCLE_CHECK(tessera_job_crossed_into(device_block, block, EMBED_SIZEOF(EngineProgramBlock)) &&
                             tessera_job_cleared(&record->hot->launch_start, 2u * EMBED_SIZEOF(unsigned long long)),
                         device_block, error, ENGINE_ERROR_RESOURCE);
        void *arguments[1] = {&program};
        // the kernel of the library of the program, which the driver of the platform launches. Explicit cast takes
        // the shared bytes of a block, at max the shared bytes of the device, which an unsigned int holds
        ok = ok && CYCLE_STATUS_CHECK(!platform_device_library_launched(record->kernel, blocks, threads,
                                                                        (unsigned int)register_bytes, arguments),
                                      program.out, error);
        ok = ok && CYCLE_STATUS_CHECK(!platform_device_waited(), program.out, error);
        unsigned int error_count = 0u;
        ok =
            ok && CYCLE_CHECK(tessera_job_crossed_out(&error_count, record->device_error, EMBED_SIZEOF(unsigned int)) &&
                                  tessera_job_crossed_out(block, device_block, EMBED_SIZEOF(EngineProgramBlock)),
                              device_block, error, ENGINE_ERROR_RESOURCE);
        const unsigned long long state = block->state;
        ok = ok && CYCLE_CHECK((state == ENGINE_PROGRAM_YIELDED) || (state == ENGINE_PROGRAM_DONE), block, error,
                               ENGINE_ERROR_LOGIC);
        block->error = error_count;
        block->runtime += block->exectime;
        if (ok == 0)
        {
            block->state = ENGINE_PROGRAM_FAULT;
            // an engine module and a site are small non-negative counts, which fit in a 64-bit word
            block->error_module = (unsigned long long)error->module;
            block->error_site = (unsigned long long)error->site;
        }
        block->checksum = cycle_block_seal(block);
        // the sealed block goes back to the device, where the next launch finds it. A fault stays sealed on the copy of
        // the host, whether the device can still take it or not
        const int sent = tessera_job_crossed_into(device_block, block, EMBED_SIZEOF(EngineProgramBlock));
        ok = ok && CYCLE_CHECK(sent != 0, device_block, error, ENGINE_ERROR_RESOURCE);
        running = (ok != 0) && (state == ENGINE_PROGRAM_YIELDED);
    }
    return ok;
}

// one launch of a record program, compiled or on the interpreter, run to its end. A compiled program runs resident, and
// the call launches it again until it ends. With `nanoseconds` the call times it in whole nanoseconds on the monotonic
// clock of the host. The time runs from before the launch to the synchronization of the device after it
static int cycle_record_launch(const CycleRecord *record, const CycleRecordLaunch &launch, unsigned int blocks,
                               int compiled, unsigned long long *nanoseconds, EngineError *error)
{
    int ok = 1;
    const unsigned long long began = platform_clock_ns();
    if ((ok != 0) && (compiled != 0))
    {
        CycleCompiledLaunch program;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &program, .bytes = EMBED_SIZEOF(program), .val = 0u);
        for (unsigned int member = 0u; member < ENGINE_RECORD_MEMBERS_MAX; member += 1u)
        {
            program.in[member] = launch.in[member];
            program.bodies[member] = launch.bodies[member];
        }
        program.index = launch.index;
        program.tables = launch.tables;
        program.out = launch.out;
        program.error = launch.error;
        program.count = launch.count;
        ok = (record->host_program != EMBED_NULL) ? cycle_host_resident(record, program, error)
                                                  : cycle_record_resident(record, program, error);
    }
    else if ((ok != 0) && (record->file_limbs <= 64u) && (record->divides != 0u))
    {
        PLATFORM_DEVICE_LAUNCH(cycle_record_64_divides_kernel, blocks, CYCLE_BLOCK, 0u, launch);
    }
    else if ((ok != 0) && (record->file_limbs <= 64u))
    {
        PLATFORM_DEVICE_LAUNCH(cycle_record_64_kernel, blocks, CYCLE_BLOCK, 0u, launch);
    }
    else if ((ok != 0) && (record->divides != 0u))
    {
        PLATFORM_DEVICE_LAUNCH(cycle_record_wide_divides_kernel, blocks, CYCLE_BLOCK, 0u, launch);
    }
    else if (ok != 0)
    {
        PLATFORM_DEVICE_LAUNCH(cycle_record_wide_kernel, blocks, CYCLE_BLOCK, 0u, launch);
    }
    // the call reads and resets the own error of the launch, whichever way it launched
    const int launched = (platform_device_waited() ? 0 : 1);
    ok = ok && CYCLE_STATUS_CHECK(launched, launch.out, error);
    ok = ok && CYCLE_STATUS_CHECK(!platform_device_waited(), launch.out, error);
    if ((ok != 0) && (nanoseconds != EMBED_NULL))
    {
        // the clock is monotonic, and so its span is never negative
        *nanoseconds = platform_clock_ns() - began;
    }
    return ok;
}

// CYCLE_RECORD_CHECK: the compiled program ran into the records of the request. The interpreter runs the same lanes
// into records of its own. The records and the errors of both runs must be the same word for word. The call puts the
// errors of the compiled run back for the run to read
static int cycle_record_check(const CycleRecord *record, CycleRecordLaunch launch, unsigned int blocks,
                              unsigned long long compiled_nanoseconds, int report, EngineError *error)
{
    const embed_word words = (embed_word)launch.count * record->out_limbs;
    // the records of both runs, ephemeral work that goes back before the check returns
    unsigned int *const compiled_records = (unsigned int *)platform_cell_taken(
        (unsigned long long)words * EMBED_SIZEOF(unsigned int), CYCLE_LAUNCH_PLACE, PLATFORM_TIER_TEMPORARY);
    unsigned int *const interpreted_records = (unsigned int *)platform_cell_taken(
        (unsigned long long)words * EMBED_SIZEOF(unsigned int), CYCLE_LAUNCH_PLACE, PLATFORM_TIER_TEMPORARY);
    unsigned int compiled_error = 0u;
    unsigned int interpreted_error = 0u;
    void *interpreted = EMBED_NULL;
    unsigned long long interpreted_nanoseconds = 0ULL;
    const unsigned long long bytes = (unsigned long long)words * EMBED_SIZEOF(unsigned int);
    // the records of the interpreter, a temporary cell of the pool of the device that goes back before the check
    // returns
    int ok = CYCLE_CHECK((compiled_records != EMBED_NULL) && (interpreted_records != EMBED_NULL), record, error,
                         ENGINE_ERROR_RESOURCE) &&
             CYCLE_CHECK(tessera_job_crossed_out(&compiled_error, record->device_error, EMBED_SIZEOF(unsigned int)) &&
                             tessera_job_crossed_out(compiled_records, launch.out, bytes) &&
                             tessera_job_cell_taken(bytes, CYCLE_LAUNCH_PLACE, &interpreted) &&
                             tessera_job_cleared(record->device_error, EMBED_SIZEOF(unsigned int)),
                         record->device_error, error, ENGINE_ERROR_RESOURCE);
    // Explicit cast reads the cell as the words of the records
    launch.out = (unsigned int *)interpreted;
    ok = ok &&
         cycle_record_launch(record, launch, blocks, 0, (report != 0) ? &interpreted_nanoseconds : EMBED_NULL, error);
    ok = ok &&
         CYCLE_CHECK(tessera_job_crossed_out(&interpreted_error, record->device_error, EMBED_SIZEOF(unsigned int)) &&
                         tessera_job_crossed_out(interpreted_records, interpreted, bytes) &&
                         tessera_job_crossed_into(record->device_error, &compiled_error, EMBED_SIZEOF(unsigned int)),
                     record->device_error, error, ENGINE_ERROR_RESOURCE);
    tessera_job_given(interpreted, CYCLE_LAUNCH_PLACE);
    embed_word differs = words;
    for (embed_word at = 0u; (ok != 0) && (differs == words) && (at < words); at += 1u)
    {
        differs = (compiled_records[at] != interpreted_records[at]) ? at : words;
    }
    const int same = (differs == words) && (compiled_error == interpreted_error);
    if ((ok != 0) && (report != 0))
    {
        EngineNote note;
        engine_note_begun(&note);
        mmgr_line_put(&note.line, "  cycle: ");
        mmgr_line_decimal(&note.line, launch.count, 1u);
        mmgr_line_put(&note.line, " lanes, compiled ");
        mmgr_line_decimal(&note.line, compiled_nanoseconds, 1u);
        mmgr_line_put(&note.line, " ns, interpreted ");
        mmgr_line_decimal(&note.line, interpreted_nanoseconds, 1u);
        mmgr_line_put(&note.line, " ns, errored ");
        mmgr_line_decimal(&note.line, compiled_error, 1u);
        mmgr_line_put(&note.line, " and ");
        mmgr_line_decimal(&note.line, interpreted_error, 1u);
        mmgr_line_put(&note.line, (same != 0) ? ", the same records\n" : ", records differ\n");
        engine_note_written(&note);
    }
    if ((ok != 0) && (same == 0) && (differs != words))
    {
        EngineNote note;
        engine_note_begun(&note);
        mmgr_line_put(&note.line, "  cycle: the compiled record program differs from the interpreter at lane ");
        mmgr_line_decimal(&note.line, differs / record->out_limbs, 1u);
        mmgr_line_put(&note.line, ", word ");
        mmgr_line_decimal(&note.line, differs % record->out_limbs, 1u);
        mmgr_line_put(&note.line, ": ");
        mmgr_line_hex(&note.line, compiled_records[differs], 8u);
        mmgr_line_put(&note.line, " against ");
        mmgr_line_hex(&note.line, interpreted_records[differs], 8u);
        mmgr_line_ch(&note.line, '\n');
        engine_note_written(&note);
    }
    platform_cell_released(interpreted_records, CYCLE_LAUNCH_PLACE);
    platform_cell_released(compiled_records, CYCLE_LAUNCH_PLACE);
    return ok && CYCLE_CHECK(same != 0, record->device_error, error, ENGINE_ERROR_LOGIC);
}

extern "C" long cycle_record_run(const CycleRecordRunRequest *request)
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL))
    {
        return CYCLE_ERROR;
    }
    EngineError *const error = request->error;
    if (!CYCLE_CHECK((request->record != EMBED_NULL) && (request->device_out != EMBED_NULL) && (request->count != 0ULL),
                     request, error, ENGINE_ERROR_REQUEST))
    {
        return CYCLE_ERROR;
    }
    const CycleRecord *const record = request->record;
    CycleRecordLaunch launch;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &launch, .bytes = EMBED_SIZEOF(launch), .val = 0u);
    for (unsigned int member = 0u; member < record->members; member += 1u)
    {
        // with no index, lane i reads record i of a member, or its one record where it has one
        if (!CYCLE_CHECK((request->device_in[member] != EMBED_NULL) && (request->bodies[member] != 0ULL) &&
                             ((request->device_index != EMBED_NULL) || (request->count <= request->bodies[member]) ||
                              (request->bodies[member] == 1ULL)),
                         &request->device_in[member], error, ENGINE_ERROR_REQUEST))
        {
            return CYCLE_ERROR;
        }
        launch.in[member] = request->device_in[member];
        launch.bodies[member] = request->bodies[member];
        launch.in_limbs[member] = record->in_limbs[member];
    }
    launch.steps = record->device_steps;
    launch.index = request->device_index;
    launch.tables = record->device_tables;
    launch.out = request->device_out;
    launch.error = record->device_error;
    launch.count = request->count;
    launch.step_count = record->steps;
    launch.members = record->members;
    launch.out_limbs = record->out_limbs;
    const unsigned long long needed = (request->count + CYCLE_BLOCK - 1ULL) / CYCLE_BLOCK;
    const unsigned int blocks = (unsigned int)((needed < CYCLE_RECORD_BLOCKS_MAX) ? needed : CYCLE_RECORD_BLOCKS_MAX);
    const int compiled = (record->compiled != 0u) ? 1 : 0;
    const int report = cycle_environment_set("CYCLE_RECORD_REPORT");
    const int check = (compiled != 0) && (cycle_environment_set("CYCLE_RECORD_CHECK") != 0);
    unsigned int error_count = 1u;
    PlatformDeviceFacts facts;
    unsigned long long nanoseconds = 0ULL;
    int ok = CYCLE_STATUS_CHECK(!platform_device_facts_read(&facts), &facts, error) &&
             CYCLE_CHECK(tessera_job_cleared(record->device_error, EMBED_SIZEOF(unsigned int)), record->device_error,
                         error, ENGINE_ERROR_RESOURCE);
    ok = ok && cycle_record_launch(record, launch, blocks, compiled, (report != 0) ? &nanoseconds : EMBED_NULL, error);
    ok = ok && ((check == 0) || cycle_record_check(record, launch, blocks, nanoseconds, report, error));
    if ((ok != 0) && (report != 0) && (check == 0))
    {
        EngineNote note;
        engine_note_begun(&note);
        mmgr_line_put(&note.line, "  cycle: ");
        mmgr_line_decimal(&note.line, request->count, 1u);
        mmgr_line_put(&note.line, (compiled != 0) ? " lanes compiled in " : " lanes interpreted in ");
        mmgr_line_decimal(&note.line, nanoseconds, 1u);
        mmgr_line_put(&note.line, " ns\n");
        engine_note_written(&note);
    }
    if ((ok != 0) && (report != 0) && (compiled != 0))
    {
        EngineNote note;
        engine_note_begun(&note);
        mmgr_line_put(&note.line, "  cycle: the program ran ");
        mmgr_line_decimal(&note.line, record->block->launches, 1u);
        mmgr_line_put(&note.line, " launches, ");
        mmgr_line_decimal(&note.line, record->block->checkin, 1u);
        mmgr_line_put(&note.line, " check-ins, ");
        mmgr_line_decimal(&note.line, record->block->runtime, 1u);
        mmgr_line_put(&note.line, " ns on the device, ");
        mmgr_line_decimal(&note.line, record->block->grant_threads, 1u);
        mmgr_line_put(&note.line, " threads\n");
        engine_note_written(&note);
    }
    // the reservation of the frame goes back whether the sweep succeeded or not
    const int returned = cycle_stack_return(PLATFORM_DEVICE_STACK_BYTES, request->device_out, error);
    ok = ok && returned &&
         CYCLE_CHECK(tessera_job_crossed_out(&error_count, record->device_error, EMBED_SIZEOF(unsigned int)),
                     record->device_error, error, ENGINE_ERROR_RESOURCE) &&
         CYCLE_CHECK(error_count == 0u, record->device_error, error, ENGINE_ERROR_REQUEST);
    return (ok != 0) ? (long)request->count : CYCLE_ERROR;
}

// 1 where a record's `bits` bits at `offset` are not all zero
#if defined(__CUDACC__)
__device__ static int cycle_latch_valid(const unsigned int *record, unsigned int offset, unsigned int bits)
{
    unsigned int set_bits = 0u;
    for (unsigned int bit = offset; bit < (offset + bits);)
    {
        const unsigned int shift = bit % 32u;
        const unsigned int left = offset + bits - bit;
        const unsigned int taken = (left < (32u - shift)) ? left : (32u - shift);
        const unsigned int mask = (taken == 32u) ? 0xFFFFFFFFu : (((1u << taken) - 1u) << shift);
        set_bits |= record[bit / 32u] & mask;
        bit += taken;
    }
    return (set_bits != 0u) ? 1 : 0;
}
#endif

// the latch over the records. Each thread scans its lanes from its lowest and stops at the first whose output is true.
// Each warp takes the least of its threads by a tree of shuffles. Each warp then sends its least to one atomic minimum
// over the device. Every thread of a warp reaches the shuffles, since the block is whole warps
PLATFORM_DEVICE_KERNEL(cycle_latch_kernel, const unsigned int *records, unsigned long long count,
                       unsigned int out_limbs, unsigned int offset, unsigned int bits, unsigned long long *first)
#if defined(__CUDACC__)
{
    const unsigned long long stride = (unsigned long long)gridDim.x * blockDim.x;
    unsigned long long found = CYCLE_LATCH_NONE;
    for (unsigned long long lane = ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x;
         (found == CYCLE_LATCH_NONE) && (lane < count); lane += stride)
    {
        found = (cycle_latch_valid(&records[lane * out_limbs], offset, bits) != 0) ? lane : CYCLE_LATCH_NONE;
    }
    for (unsigned int range = 16u; range > 0u; range /= 2u)
    {
        const unsigned long long other = __shfl_down_sync(0xFFFFFFFFu, found, range);
        found = (other < found) ? other : found;
    }
    if (((threadIdx.x % 32u) == 0u) && (found != CYCLE_LATCH_NONE))
    {
        atomicMin(first, found);
    }
}
#endif

extern "C" long cycle_record_latch(const CycleRecordLatchRequest *request)
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL))
    {
        return CYCLE_ERROR;
    }
    EngineError *const error = request->error;
    if (!CYCLE_CHECK((request->records != EMBED_NULL) && (request->first != EMBED_NULL) && (request->count != 0ULL) &&
                         (request->out_limbs != 0u) && (request->bits != 0u) &&
                         (((unsigned long long)request->offset + request->bits) <=
                          (32ULL * (unsigned long long)request->out_limbs)),
                     request, error, ENGINE_ERROR_REQUEST))
    {
        return CYCLE_ERROR;
    }
    void *cell = EMBED_NULL;
    unsigned long long first = CYCLE_LATCH_NONE;
    const unsigned long long needed = (request->count + CYCLE_BLOCK - 1ULL) / CYCLE_BLOCK;
    const unsigned int blocks = (unsigned int)((needed < CYCLE_RECORD_BLOCKS_MAX) ? needed : CYCLE_RECORD_BLOCKS_MAX);
    // the first lane, a temporary cell of the pool of the device that goes back before the latch returns
    int ok = CYCLE_CHECK(tessera_job_crossed_in(&first, EMBED_SIZEOF(first), CYCLE_LAUNCH_PLACE, &cell), request, error,
                         ENGINE_ERROR_RESOURCE);
    // Explicit cast reads the cell as the lane that it holds
    unsigned long long *const device_first = (unsigned long long *)cell;
    if (ok != 0)
    {
        PLATFORM_DEVICE_LAUNCH(cycle_latch_kernel, blocks, CYCLE_BLOCK, 0u, request->records, request->count,
                               request->out_limbs, request->offset, request->bits, device_first);
    }
    ok = ok && CYCLE_STATUS_CHECK(!platform_device_waited(), device_first, error) &&
         CYCLE_STATUS_CHECK(!platform_device_waited(), device_first, error) &&
         CYCLE_CHECK(tessera_job_crossed_out(&first, device_first, EMBED_SIZEOF(first)), device_first, error,
                     ENGINE_ERROR_RESOURCE);
    tessera_job_given(cell, CYCLE_LAUNCH_PLACE);
    if (ok == 0)
    {
        return CYCLE_ERROR;
    }
    *request->first = first;
    return (long)request->count;
}

// limb `limb` of a record's field at `offset`, `bits` wide: the field's bits 32 limb to 32 limb + 31, zero past the
// field. The call reads the limb after the first only where the field runs into it
#if defined(__CUDACC__)
__device__ static unsigned int cycle_sum_limb(const unsigned int *record, unsigned int offset, unsigned int bits,
                                              unsigned int limb)
{
    const unsigned int start = offset + (32u * limb);
    const unsigned int left = offset + bits - start;
    const unsigned int shift = start % 32u;
    unsigned long long window = record[start / 32u];
    if ((shift != 0u) && (left > (32u - shift)))
    {
        window |= (unsigned long long)record[(start / 32u) + 1u] << 32u;
    }
    const unsigned int value = (unsigned int)(window >> shift);
    return (left < 32u) ? (value & ((1u << left) - 1u)) : value;
}
#endif

// the sum over the records. Each thread takes `chunk` consecutive records. Limb by limb, it adds the limb of the field
// into 64 bits for as long as its records stay in one run. It then adds that total to the total of the run by one
// atomic add. The pass past the last limb counts the fields whose sign bit is 1. A run contains at max 2^32 records,
// and 2^32 limbs fit 64 bits
PLATFORM_DEVICE_KERNEL(cycle_sum_kernel, const unsigned int *records, unsigned long long count,
                       unsigned long long group, unsigned int out_limbs, unsigned int offset, unsigned int bits,
                       unsigned int field_limbs, unsigned long long chunk, unsigned long long *totals,
                       unsigned long long *negatives)
#if defined(__CUDACC__)
{
    const unsigned long long thread = ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x;
    const unsigned long long begin = thread * chunk;
    const unsigned long long end = ((begin + chunk) < count) ? (begin + chunk) : count;
    const unsigned int top = offset + bits - 1u;
    for (unsigned int limb = 0u; (begin < end) && (limb <= field_limbs); limb += 1u)
    {
        unsigned long long run = begin / group;
        unsigned long long total = 0ULL;
        for (unsigned long long lane = begin; lane < end; lane += 1ULL)
        {
            const unsigned long long here = lane / group;
            if (here != run)
            {
                atomicAdd((limb < field_limbs) ? &totals[(run * field_limbs) + limb] : &negatives[run], total);
                run = here;
                total = 0ULL;
            }
            const unsigned int *const record = &records[lane * out_limbs];
            total += (limb < field_limbs) ? cycle_sum_limb(record, offset, bits, limb)
                                          : ((record[top / 32u] >> (top % 32u)) & 1u);
        }
        atomicAdd((limb < field_limbs) ? &totals[(run * field_limbs) + limb] : &negatives[run], total);
    }
}
#endif

// `value` added into `sum` at limb `at`, modulo 2^(32 limbs)
static void cycle_sum_add(unsigned int *sum, unsigned int limbs, unsigned int at, unsigned long long value)
{
    unsigned long long carry = value;
    for (unsigned int limb = at; (limb < limbs) && (carry != 0ULL); limb += 1u)
    {
        const unsigned long long total = (unsigned long long)sum[limb] + (carry & 0xFFFFFFFFULL);
        sum[limb] = (unsigned int)total;
        carry = (carry >> 32u) + (total >> 32u);
    }
}

// `value` times 2^bits taken from `sum`, modulo 2^(32 limbs)
static void cycle_sum_subtract(unsigned int *sum, unsigned int limbs, unsigned int bits, unsigned long long value)
{
    const unsigned int at = bits / 32u;
    const unsigned int shift = bits % 32u;
    const unsigned int pieces[3] = {(unsigned int)(value << shift),
                                    (unsigned int)((shift == 0u) ? (value >> 32u) : (value >> (32u - shift))),
                                    (unsigned int)((shift == 0u) ? 0ULL : (value >> (64u - shift)))};
    unsigned long long borrow = 0ULL;
    for (unsigned int limb = at; limb < limbs; limb += 1u)
    {
        const unsigned long long piece = ((limb - at) < 3u) ? pieces[limb - at] : 0u;
        const unsigned long long taken = piece + borrow;
        borrow = ((unsigned long long)sum[limb] < taken) ? 1ULL : 0ULL;
        sum[limb] = (unsigned int)((unsigned long long)sum[limb] + (borrow << 32u) - taken);
    }
}

extern "C" unsigned long long cycle_record_run_bytes(unsigned int out_limbs, unsigned long long count)
{
    // the records of the interpreter, which only the check of a compiled program takes
    const int check =
        (cycle_environment_set("CYCLE_RECORD_CHECK") != 0) && (cycle_environment_set("CYCLE_RECORD_INTERPRET") == 0);
    return (check != 0) ? platform_cell_bytes(count * out_limbs * EMBED_SIZEOF(unsigned int)) : 0ULL;
}

extern "C" unsigned long long cycle_record_sum_bytes(const CycleRecordSumRequest *request)
{
    if (cycle_record_sum_valid(request) == 0)
    {
        return 0ULL;
    }
    // the totals of each limb of each run, and the negative count of each run
    const unsigned long long runs = request->count / request->group;
    const unsigned long long field_limbs = (request->bits + 31ULL) / 32ULL;
    return platform_cell_bytes(runs * field_limbs * EMBED_SIZEOF(unsigned long long)) +
           platform_cell_bytes(runs * EMBED_SIZEOF(unsigned long long));
}

extern "C" unsigned long long cycle_record_latch_bytes(void)
{
    // the first lane
    return platform_cell_bytes(EMBED_SIZEOF(unsigned long long));
}

extern "C" long cycle_record_sum(const CycleRecordSumRequest *request)
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL))
    {
        return CYCLE_ERROR;
    }
    EngineError *const error = request->error;
    if (!CYCLE_CHECK(cycle_record_sum_valid(request) != 0, request, error, ENGINE_ERROR_REQUEST))
    {
        return CYCLE_ERROR;
    }
    const unsigned long long runs = request->count / request->group;
    const unsigned int field_limbs = (request->bits + 31u) / 32u;
    const unsigned long long max = CYCLE_RECORD_BLOCKS_MAX * CYCLE_BLOCK;
    const unsigned long long chunk = (request->count + max - 1ULL) / max;
    const unsigned long long threads = (request->count + chunk - 1ULL) / chunk;
    const unsigned int blocks = (unsigned int)((threads + CYCLE_BLOCK - 1ULL) / CYCLE_BLOCK);
    const embed_word total_bytes = (embed_word)(runs * field_limbs) * EMBED_SIZEOF(unsigned long long);
    const embed_word negative_bytes = (embed_word)runs * EMBED_SIZEOF(unsigned long long);
    // the totals of the device, read back as ephemeral work that goes back before the sum returns
    unsigned long long *const totals =
        (unsigned long long *)platform_cell_taken(total_bytes, CYCLE_LAUNCH_PLACE, PLATFORM_TIER_TEMPORARY);
    unsigned long long *const negatives =
        (unsigned long long *)platform_cell_taken(negative_bytes, CYCLE_LAUNCH_PLACE, PLATFORM_TIER_TEMPORARY);
    void *totals_cell = EMBED_NULL;
    void *negatives_cell = EMBED_NULL;
    // the cells of the device, every byte 0, newest last: the negatives go back first
    int ok = CYCLE_CHECK((totals != EMBED_NULL) && (negatives != EMBED_NULL), request, error, ENGINE_ERROR_RESOURCE) &&
             CYCLE_CHECK(tessera_job_cell_taken(total_bytes, CYCLE_LAUNCH_PLACE, &totals_cell) &&
                             tessera_job_cell_taken(negative_bytes, CYCLE_LAUNCH_PLACE, &negatives_cell),
                         request, error, ENGINE_ERROR_RESOURCE);
    // Explicit casts read the cells as the totals and the counts that they hold
    unsigned long long *const device_totals = (unsigned long long *)totals_cell;
    unsigned long long *const device_negatives = (unsigned long long *)negatives_cell;
    if (ok != 0)
    {
        PLATFORM_DEVICE_LAUNCH(cycle_sum_kernel, blocks, CYCLE_BLOCK, 0u, request->records, request->count,
                               request->group, request->out_limbs, request->offset, request->bits, field_limbs, chunk,
                               device_totals, device_negatives);
    }
    ok = ok && CYCLE_STATUS_CHECK(!platform_device_waited(), device_totals, error) &&
         CYCLE_STATUS_CHECK(!platform_device_waited(), device_totals, error) &&
         CYCLE_CHECK(tessera_job_crossed_out(totals, device_totals, total_bytes) &&
                         tessera_job_crossed_out(negatives, device_negatives, negative_bytes),
                     device_totals, error, ENGINE_ERROR_RESOURCE);
    tessera_job_given(negatives_cell, CYCLE_LAUNCH_PLACE);
    tessera_job_given(totals_cell, CYCLE_LAUNCH_PLACE);
    for (unsigned long long run = 0ULL; (ok != 0) && (run < runs); run += 1ULL)
    {
        unsigned int *const sum = &request->sums[run * request->sum_limbs];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = sum, .bytes = request->sum_limbs * EMBED_SIZEOF(unsigned int),
                   .val = 0u);
        for (unsigned int limb = 0u; limb < field_limbs; limb += 1u)
        {
            cycle_sum_add(sum, request->sum_limbs, limb, totals[(run * field_limbs) + limb]);
        }
        cycle_sum_subtract(sum, request->sum_limbs, request->bits, negatives[run]);
    }
    platform_cell_released(negatives, CYCLE_LAUNCH_PLACE);
    platform_cell_released(totals, CYCLE_LAUNCH_PLACE);
    return (ok != 0) ? (long)request->count : CYCLE_ERROR;
}
