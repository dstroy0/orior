// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// engine_record.cu: the error recorded for the caller, and the record layout on the device
#include "../../../includes/compute/tessera/tessera_job.h"
#include "../../../includes/platform/platform.h"
#include "engine_internal.h"
#include "memoria_operor/memoria_operor.h"

extern "C" void engine_percent_of(unsigned long long numerator, unsigned long long denominator,
                                  unsigned long long *percent, unsigned long long *tenth)
{
    const unsigned long long scaled = (numerator * 1000ULL * 2ULL + denominator) / (2ULL * denominator);
    *percent = scaled / 10ULL;
    *tenth = scaled % 10ULL;
}

extern "C" int engine_order_keys(const void *left, const void *right)
{
    const unsigned long long first = *(const unsigned long long *)left;
    const unsigned long long second = *(const unsigned long long *)right;
    return (first < second) ? -1 : ((first > second) ? 1 : 0);
}

extern "C" unsigned int engine_sort_unique(unsigned long long *keys, unsigned int count)
{
    if (count == 0u)
    {
        return 0u;
    }
    {
        // the room of the sort, on the temporary tier, which goes back as the sort ends
        void *const sort_room =
            platform_cell_taken((unsigned long long)(count) * (unsigned long long)(EMBED_SIZEOF(unsigned long long)),
                                platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = keys, .bytes = EMBED_SIZEOF(unsigned long long),
                         .scratch = sort_room, .count = count, .order = engine_order_keys);
        platform_cell_released(sort_room, platform_place_g_program_owner);
    }
    unsigned int unique_count = 1u;
    for (unsigned int position = 1u; position < count; position += 1u)
    {
        if (keys[position] != keys[unique_count - 1u])
        {
            keys[unique_count] = keys[position];
            unique_count += 1u;
        }
    }
    return unique_count;
}

extern "C" long engine_key_encode(const EngineStep *steps, unsigned int count, CycleKey **key, EngineError *error)
{
    if (error == EMBED_NULL)
    {
        return ENGINE_ERROR;
    }
    if (!ENGINE_CHECK(key != EMBED_NULL, &key, error, ENGINE_ERROR_REQUEST))
    {
        return ENGINE_ERROR;
    }
    *key = EMBED_NULL;
    EngineKey math;
    const KeymathEncodeRequest encode_request = {steps, count, &math, error};
    if (!ENGINE_CHECK(keymath_encode(&encode_request) != KEYMATH_ERROR, steps, error, ENGINE_ERROR_REQUEST))
    {
        return ENGINE_ERROR;
    }
    EngineKeyLayout layout;
    const long layout_status = key_schedule_layout(&math, &layout, error);
    keymath_key_release(&math);
    if (!ENGINE_CHECK(layout_status != KEY_SCHEDULE_ERROR, steps, error, ENGINE_ERROR_REQUEST))
    {
        return ENGINE_ERROR;
    }
    const long bits = cycle_key_load(&layout, key, error);
    key_schedule_release(&layout);
    return (bits == CYCLE_ERROR) ? ENGINE_ERROR : bits;
}

extern "C" void engine_key_release(CycleKey *key)
{
    cycle_key_release(key);
}

// The program put in order on the device (layout_device_agrees, codegen_device.h). The encode of keymath and the layout
// of key_schedule each run in one thread, the path that every program takes. The call checks the result against the
// layout of the host word for word. It gives 1 and the layout of the device in `layout` where the two agree. Else it
// gives 0 with the reason on stderr, and the layout of the host stays in `layout`
static int engine_record_layout_device(const EngineRecordRequest *request, EngineRecordLayout *layout)
{
    const LayoutRequest layout_request = {request->steps,        request->count,       request->field_bits,
                                          request->field_offset, request->fields,      request->members,
                                          request->in_limbs,     request->outputs,     request->output_count,
                                          request->tables,       request->table_count, request->reuse};
    char report_text[PLATFORM_ENVIRONMENT_BYTES];
    const char *const report =
        (platform_environment("CYCLE_RECORD_REPORT", report_text, EMBED_SIZEOF(report_text)) != 0ULL) ? report_text
                                                                                                      : EMBED_NULL;
    return layout_device_agrees(&layout_request, layout, (report != EMBED_NULL) && (report[0] == '1'));
}

extern "C" long engine_record_encode(const EngineRecordRequest *request, CycleRecord **record, EngineError *error)
{
    if (error == EMBED_NULL)
    {
        return ENGINE_ERROR;
    }
    if (!ENGINE_CHECK((request != EMBED_NULL) && (record != EMBED_NULL), request, error, ENGINE_ERROR_REQUEST))
    {
        return ENGINE_ERROR;
    }
    *record = EMBED_NULL;
    EngineRecordKey math;
    const KeymathRecordRequest encode_request = {request->steps,
                                                 request->count,
                                                 request->field_bits,
                                                 request->fields,
                                                 request->members,
                                                 request->outputs,
                                                 request->output_count,
                                                 request->tables,
                                                 request->table_count,
                                                 &math,
                                                 error};
    if (!ENGINE_CHECK(keymath_record_encode(&encode_request) != KEYMATH_ERROR, request->steps, error,
                      ENGINE_ERROR_REQUEST))
    {
        return ENGINE_ERROR;
    }
    EngineRecordLayout layout;
    const KeyScheduleRecordRequest layout_request = {
        &math, request->field_offset, request->fields, request->in_limbs, request->reuse, &layout, error};
    const long layout_status = key_schedule_record_layout(&layout_request);
    keymath_record_release(&math);
    if (!ENGINE_CHECK(layout_status != KEY_SCHEDULE_ERROR, request->steps, error, ENGINE_ERROR_REQUEST))
    {
        return ENGINE_ERROR;
    }
    if (!ENGINE_CHECK(engine_record_layout_device(request, &layout) != 0, request->steps, error, ENGINE_ERROR_LOGIC))
    {
        key_schedule_record_release(&layout);
        return ENGINE_ERROR;
    }
    for (unsigned int output = 0u; (request->output_offset != EMBED_NULL) && (request->output_bits != EMBED_NULL) &&
                                   (output < request->output_count);
         output += 1u)
    {
        request->output_offset[output] = layout.step_table[request->outputs[output]].out_offset;
        request->output_bits[output] = layout.step_table[request->outputs[output]].out_bits;
    }
    const long bits = cycle_record_load(&layout, record, error);
    key_schedule_record_release(&layout);
    return (bits == CYCLE_ERROR) ? ENGINE_ERROR : bits;
}

extern "C" long engine_record_bytes(const EngineRecordRequest *request, EngineRecordBytes *bytes, EngineError *error)
{
    if (error == EMBED_NULL)
    {
        return ENGINE_ERROR;
    }
    if (!ENGINE_CHECK((request != EMBED_NULL) && (bytes != EMBED_NULL), request, error, ENGINE_ERROR_REQUEST))
    {
        return ENGINE_ERROR;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = bytes, .bytes = EMBED_SIZEOF(*bytes), .val = 0);
    // the encode and the layout of the host, as engine_record_encode runs them
    EngineRecordKey math;
    const KeymathRecordRequest encode_request = {request->steps,
                                                 request->count,
                                                 request->field_bits,
                                                 request->fields,
                                                 request->members,
                                                 request->outputs,
                                                 request->output_count,
                                                 request->tables,
                                                 request->table_count,
                                                 &math,
                                                 error};
    if (!ENGINE_CHECK(keymath_record_encode(&encode_request) != KEYMATH_ERROR, request->steps, error,
                      ENGINE_ERROR_REQUEST))
    {
        return ENGINE_ERROR;
    }
    const unsigned long long arena_capacity = math.arena_capacity;
    EngineRecordLayout layout;
    const KeyScheduleRecordRequest layout_request = {
        &math, request->field_offset, request->fields, request->in_limbs, request->reuse, &layout, error};
    const long layout_status = key_schedule_record_layout(&layout_request);
    keymath_record_release(&math);
    if (!ENGINE_CHECK(layout_status != KEY_SCHEDULE_ERROR, request->steps, error, ENGINE_ERROR_REQUEST))
    {
        return ENGINE_ERROR;
    }
    const LayoutRequest device_request = {request->steps,        request->count,       request->field_bits,
                                          request->field_offset, request->fields,      request->members,
                                          request->in_limbs,     request->outputs,     request->output_count,
                                          request->tables,       request->table_count, request->reuse};
    // the layout of the device, which gives its cells back before the record loads. Then the record, with the lane
    // that its load writes on the device beside it
    const unsigned long long arranged = layout_device_bytes(&device_request, arena_capacity);
    bytes->held = cycle_record_bytes(&layout);
    const unsigned long long loaded = cycle_record_load_bytes(&layout);
    bytes->encode = (arranged > loaded) ? arranged : loaded;
    bytes->out_limbs = layout.out_limbs;
    bytes->members = layout.members;
    for (unsigned int member = 0u; member < ENGINE_RECORD_MEMBERS_MAX; member += 1u)
    {
        bytes->in_limbs[member] = layout.in_limbs[member];
    }
    key_schedule_record_release(&layout);
    return 0L;
}

extern "C" unsigned long long engine_record_sweep_bytes(const EngineRecordBytes *record,
                                                        const EngineRecordSweep *request)
{
    // the takes of engine_record_sweep, in its order: the records, each member that no member before it shares, and
    // the index. The run takes its own cells while the sweep keeps these
    unsigned long long bytes = platform_cell_bytes(request->count * record->out_limbs * EMBED_SIZEOF(unsigned int));
    for (unsigned int member = 0u; member < record->members; member += 1u)
    {
        int shared = 0;
        for (unsigned int earlier = 0u; earlier < member; earlier += 1u)
        {
            shared = shared || ((request->magnitudes[earlier] == request->magnitudes[member]) &&
                                (request->bodies[earlier] == request->bodies[member]) &&
                                (record->in_limbs[earlier] == record->in_limbs[member]));
        }
        bytes +=
            (shared != 0)
                ? 0ULL
                : platform_cell_bytes(request->bodies[member] * record->in_limbs[member] * EMBED_SIZEOF(unsigned int));
    }
    bytes += (request->index != EMBED_NULL)
                 ? platform_cell_bytes(request->count * record->members * EMBED_SIZEOF(unsigned int))
                 : 0ULL;
    return bytes + cycle_record_run_bytes(record->out_limbs, request->count);
}

extern "C" long engine_record_host(const EngineRecordRequest *request, const EngineRecordSweep *sweep)
{
    if ((sweep == EMBED_NULL) || (sweep->error == EMBED_NULL))
    {
        return ENGINE_ERROR;
    }
    EngineError *const error = sweep->error;
    if (!ENGINE_CHECK(request != EMBED_NULL, request, error, ENGINE_ERROR_REQUEST))
    {
        return ENGINE_ERROR;
    }
    EngineRecordKey math;
    const KeymathRecordRequest encode_request = {request->steps,
                                                 request->count,
                                                 request->field_bits,
                                                 request->fields,
                                                 request->members,
                                                 request->outputs,
                                                 request->output_count,
                                                 request->tables,
                                                 request->table_count,
                                                 &math,
                                                 error};
    if (!ENGINE_CHECK(keymath_record_encode(&encode_request) != KEYMATH_ERROR, request->steps, error,
                      ENGINE_ERROR_REQUEST))
    {
        return ENGINE_ERROR;
    }
    EngineRecordLayout layout;
    const KeyScheduleRecordRequest layout_request = {
        &math, request->field_offset, request->fields, request->in_limbs, request->reuse, &layout, error};
    const long layout_status = key_schedule_record_layout(&layout_request);
    keymath_record_release(&math);
    if (!ENGINE_CHECK(layout_status != KEY_SCHEDULE_ERROR, request->steps, error, ENGINE_ERROR_REQUEST))
    {
        return ENGINE_ERROR;
    }
    CycleRecordHostRequest run;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &run, .bytes = EMBED_SIZEOF(run), .val = 0);
    run.layout = &layout;
    for (unsigned int member = 0u; member < ENGINE_RECORD_MEMBERS_MAX; member += 1u)
    {
        run.in[member] = sweep->magnitudes[member];
        run.bodies[member] = sweep->bodies[member];
    }
    run.index = sweep->index;
    run.count = sweep->count;
    run.out = sweep->records;
    run.error = error;
    const long ran = cycle_record_run_host(&run);
    key_schedule_record_release(&layout);
    return (ran == CYCLE_ERROR) ? ENGINE_ERROR : ran;
}

extern "C" long engine_record_sweep(const EngineRecordSweep *request)
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL))
    {
        return ENGINE_ERROR;
    }
    EngineError *const error = request->error;
    const unsigned int members = cycle_record_members(request->record);
    const embed_word index_words = (request->index != EMBED_NULL) ? (embed_word)request->count * members : 0u;
    const embed_word out_words = (embed_word)request->count * cycle_record_out_limbs(request->record);
    CycleRecordRunRequest run;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &run, .bytes = EMBED_SIZEOF(run), .val = 0);
    run.error = error;
    // The members and the index cross in, and the records are a room. Each is a cell of the job, given back after the
    // records cross out
    TesseraJobCells cells;
    tessera_job_cells_begun(&cells, platform_place_g_engine_owner);
    void *cell = EMBED_NULL;
    int ok = ENGINE_CHECK((members != 0u) && (out_words != 0u) && (request->sweep_microseconds != EMBED_NULL), request,
                          error, ENGINE_ERROR_REQUEST) &&
             ENGINE_CHECK(tessera_job_cells_room(&cells, out_words * EMBED_SIZEOF(unsigned int), &cell), request, error,
                          ENGINE_ERROR_RESOURCE);
    // Explicit casts read each cell as the words that it holds
    unsigned int *const device_out = (unsigned int *)cell;
    for (unsigned int member = 0u; ok && (member < members); member += 1u)
    {
        const unsigned int in_limbs = cycle_record_in_limbs(request->record, member);
        unsigned int shared = member;
        for (unsigned int earlier = 0u; earlier < member; earlier += 1u)
        {
            const int same = (request->magnitudes[earlier] == request->magnitudes[member]) &&
                             (request->bodies[earlier] == request->bodies[member]) &&
                             (cycle_record_in_limbs(request->record, earlier) == in_limbs);
            shared = ((shared == member) && (same != 0)) ? earlier : shared;
        }
        const embed_word in_words = (embed_word)request->bodies[member] * in_limbs;
        ok = (shared != member) ||
             (ENGINE_CHECK(in_words != 0u, &request->bodies[member], error, ENGINE_ERROR_REQUEST) &&
              ENGINE_CHECK(tessera_job_cells_in(&cells, request->magnitudes[member],
                                                in_words * EMBED_SIZEOF(unsigned int), &cell),
                           &request->magnitudes[member], error, ENGINE_ERROR_RESOURCE));
        run.device_in[member] = (shared != member) ? run.device_in[shared] : (const unsigned int *)cell;
        run.bodies[member] = request->bodies[member];
    }
    if (ok && (index_words != 0u))
    {
        ok = ENGINE_CHECK(tessera_job_cells_in(&cells, request->index, index_words * EMBED_SIZEOF(unsigned int), &cell),
                          request->index, error, ENGINE_ERROR_RESOURCE);
        run.device_index = (ok != 0) ? (const unsigned int *)cell : EMBED_NULL;
    }
    const unsigned long long started = engine_clock_microseconds();
    run.record = request->record;
    run.count = request->count;
    run.device_out = device_out;
    ok = ok && (cycle_record_run(&run) == (long)request->count);
    *request->sweep_microseconds = engine_clock_microseconds() - started;
    ok = ok &&
         ENGINE_CHECK(tessera_job_crossed_out(request->records, device_out, out_words * EMBED_SIZEOF(unsigned int)),
                      request->records, error, ENGINE_ERROR_RESOURCE);
    tessera_job_cells_given(&cells);
    return (ok != 0) ? (long)request->count : ENGINE_ERROR;
}
