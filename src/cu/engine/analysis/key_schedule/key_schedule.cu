// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#include "key_schedule.h"
#include "key_schedule_core.h"

#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"

#define KEY_SCHEDULE_CHECK(condition_, evacaddr_, error_, type_)                                                       \
    engine_error_check((condition_), (type_), ENGINE_MODULE_KEY_SCHEDULE, (unsigned int)__LINE__,                      \
                       (const void *)(evacaddr_), (error_))

// the owner that the cells of the key schedule count to
#define KEY_SCHEDULE_PLACE ((unsigned int)platform_place_g_engine_owner)

// the weights of a row are fewer than this
#define KEY_SCHEDULE_ROW_WEIGHTS (1ULL << 30u)

// the most that the layout stores as a count of bits or of planes
#define KEY_SCHEDULE_COUNT_MAX 0x7FFFFFFFULL

static const unsigned int KEY_SCHEDULE_SWEEP_AXES[ENGINE_AXES] = {0u, 2u, 1u};

static unsigned long long key_schedule_count_growth_bits(unsigned long long count)
{
    unsigned long long less = count - 1ULL;
    unsigned long long bits = 0ULL;
    while (less != 0ULL)
    {
        bits += 1ULL;
        less >>= 1u;
    }
    return bits;
}

extern "C" long key_schedule_layout(const EngineKey *key, EngineKeyLayout *layout, EngineError *error)
{
    if (error == EMBED_NULL)
    {
        return KEY_SCHEDULE_ERROR;
    }
    if (!KEY_SCHEDULE_CHECK((key != EMBED_NULL) && (layout != EMBED_NULL), key, error, ENGINE_ERROR_REQUEST) ||
        !KEY_SCHEDULE_CHECK((key->terms != 0u) && (key->term != EMBED_NULL) && (key->limbs != EMBED_NULL), key, error,
                            ENGINE_ERROR_REQUEST))
    {
        return KEY_SCHEDULE_ERROR;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = layout, .bytes = EMBED_SIZEOF(*layout), .val = 0u);
    const unsigned int count = key->terms;
    // The table of terms is a resource of the layout, and the weights gather in ephemeral work before they join it.
    // The layout lasts past this call until key_schedule_release. No call below the caller holds that life: the
    // persistent tier
    DeviceTerm *const terms = (DeviceTerm *)platform_cell_taken((unsigned long long)count * EMBED_SIZEOF(DeviceTerm),
                                                                KEY_SCHEDULE_PLACE, PLATFORM_TIER_PERSISTENT);
    if (!KEY_SCHEDULE_CHECK(terms != EMBED_NULL, layout, error, ENGINE_ERROR_RESOURCE))
    {
        return KEY_SCHEDULE_ERROR;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = terms, .bytes = (embed_word)count * EMBED_SIZEOF(DeviceTerm), .val = 0u);
    layout->term_table = terms;
    // the weights of every row of every term, counted before the layout takes its one cell
    unsigned long long weight_count = 0ULL;
    for (unsigned int index = 0u; index < count; index += 1u)
    {
        for (unsigned int axis = 0u; axis < ENGINE_AXES; axis += 1u)
        {
            const EngineKeyRow *const row = &key->term[index].row[axis];
            // The check bounds each factor before the product, and each growth before the sum of the bits. No word
            // of the two overflows
            if (!KEY_SCHEDULE_CHECK((row->taps < KEY_SCHEDULE_ROW_WEIGHTS) && (row->limbs < KEY_SCHEDULE_ROW_WEIGHTS) &&
                                        ((row->taps * row->limbs) < KEY_SCHEDULE_ROW_WEIGHTS) &&
                                        (row->growth_bits <= KEY_SCHEDULE_COUNT_MAX),
                                    row, error, ENGINE_ERROR_REQUEST))
            {
                key_schedule_release(layout);
                return KEY_SCHEDULE_ERROR;
            }
            weight_count += row->limbs * row->taps;
        }
    }
    layout->weights = (unsigned int *)platform_cell_taken((weight_count + 1ULL) * EMBED_SIZEOF(unsigned int),
                                                          KEY_SCHEDULE_PLACE, PLATFORM_TIER_PERSISTENT);
    if (!KEY_SCHEDULE_CHECK(layout->weights != EMBED_NULL, layout, error, ENGINE_ERROR_RESOURCE))
    {
        key_schedule_release(layout);
        return KEY_SCHEDULE_ERROR;
    }
    unsigned long long weight_at = 0ULL;
    unsigned long long widest = 0ULL;
    unsigned int columns = 0u;
    unsigned long long planes = 0ULL;
    unsigned long long range[3] = {0ULL, 0ULL, 0ULL};
    for (unsigned int index = 0u; index < count; index += 1u)
    {
        const EngineKeyTerm *const term = &key->term[index];
        DeviceTerm *const device = &terms[index];
        device->negative = term->negative;
        unsigned long long bits = 16ULL;
        unsigned int in_limbs = 1u;
        unsigned int in_plane = ENGINE_FROM_ATOM;
        for (unsigned int sweep = 0u; sweep < ENGINE_AXES; sweep += 1u)
        {
            const unsigned int axis = KEY_SCHEDULE_SWEEP_AXES[sweep];
            const EngineKeyRow *const row = &term->row[axis];
            bits += row->growth_bits;
            DeviceSweep *const out = &device->sweep[sweep];
            out->axis = axis;
            out->taps = (unsigned int)row->taps;
            out->row_limbs = (unsigned int)row->limbs;
            out->in_limbs = in_limbs;
            out->out_limbs = (unsigned int)((bits + 31ULL) / 32ULL);
            out->in_plane = in_plane;
            out->out_plane = ENGINE_FROM_ATOM;
            out->weights = weight_at;
            const unsigned long long added = row->limbs * row->taps;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = layout->weights + weight_at, .src = &key->limbs[row->first],
                       .bytes = (embed_word)(added * EMBED_SIZEOF(unsigned int)));
            weight_at += added;
            const unsigned int used = out->row_limbs + out->in_limbs + 2u;
            columns = (used > columns) ? used : columns;
            const unsigned long long half = (unsigned long long)(out->taps / 2u);
            range[out->axis] = (half > range[out->axis]) ? half : range[out->axis];
            if (sweep < (ENGINE_AXES - 1u))
            {
                // the check after the loop refuses a count of planes past an unsigned int
                out->out_plane = (unsigned int)planes;
                planes += out->out_limbs;
            }
            in_limbs = out->out_limbs;
            in_plane = out->out_plane;
        }
        if (!KEY_SCHEDULE_CHECK(term->shift <= KEY_SCHEDULE_COUNT_MAX, &term->shift, error, ENGINE_ERROR_REQUEST))
        {
            key_schedule_release(layout);
            return KEY_SCHEDULE_ERROR;
        }
        device->shift = (unsigned int)term->shift;
        widest = ((bits + term->shift) > widest) ? (bits + term->shift) : widest;
    }
    const unsigned long long lane_bits = widest + key_schedule_count_growth_bits((unsigned long long)count) + 1ULL;
    if (!KEY_SCHEDULE_CHECK((lane_bits <= KEY_SCHEDULE_COUNT_MAX) && (planes <= KEY_SCHEDULE_COUNT_MAX), key, error,
                            ENGINE_ERROR_REQUEST))
    {
        key_schedule_release(layout);
        return KEY_SCHEDULE_ERROR;
    }
    layout->weight_count = weight_count;
    layout->terms = count;
    layout->bits = (unsigned int)lane_bits;
    layout->columns = columns;
    layout->planes = (unsigned int)planes;
    for (unsigned int axis = 0u; axis < 3u; axis += 1u)
    {
        layout->range[axis] = range[axis];
    }
    return (long)lane_bits;
}

extern "C" void key_schedule_release(EngineKeyLayout *layout)
{
    platform_cell_released(layout->term_table, KEY_SCHEDULE_PLACE);
    platform_cell_released(layout->weights, KEY_SCHEDULE_PLACE);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = layout, .bytes = EMBED_SIZEOF(*layout), .val = 0u);
}

// one ephemeral cell of `count` elements of `bytes` each, all zero, or EMBED_NULL where the pool cannot meet it
static void *key_schedule_work(unsigned long long count, unsigned long long bytes)
{
    void *const work = platform_cell_taken(count * bytes, KEY_SCHEDULE_PLACE, PLATFORM_TIER_TEMPORARY);
    if (work != EMBED_NULL)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = work, .bytes = (embed_word)(count * bytes), .val = 0u);
    }
    return work;
}

// The record layout. Its core is key_schedule_core_record_layout of key_schedule_core.h, which the device runs as well.
// The core arranges each step for the device, places it, and places each output in the record. The layout then comes
// from them and from the tables of the key
extern "C" long key_schedule_record_layout(const KeyScheduleRecordRequest *request)
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL))
    {
        return KEY_SCHEDULE_ERROR;
    }
    EngineError *const error = request->error;
    if (!KEY_SCHEDULE_CHECK((request->key != EMBED_NULL) && (request->layout != EMBED_NULL) &&
                                (request->in_limbs != EMBED_NULL),
                            request, error, ENGINE_ERROR_REQUEST) ||
        !KEY_SCHEDULE_CHECK((request->key->steps != 0u) && (request->key->term != EMBED_NULL) &&
                                (request->key->output != EMBED_NULL) && (request->key->members != 0u) &&
                                (request->key->members <= ENGINE_RECORD_MEMBERS_MAX),
                            request->key, error, ENGINE_ERROR_REQUEST))
    {
        return KEY_SCHEDULE_ERROR;
    }
    for (unsigned int member = 0u; member < request->key->members; member += 1u)
    {
        if (!KEY_SCHEDULE_CHECK(request->in_limbs[member] != 0u, &request->in_limbs[member], error,
                                ENGINE_ERROR_REQUEST))
        {
            return KEY_SCHEDULE_ERROR;
        }
    }
    const EngineRecordKey *const key = request->key;
    EngineRecordLayout *const layout = request->layout;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = layout, .bytes = EMBED_SIZEOF(*layout), .val = 0u);
    const unsigned long long count = key->steps;
    // The table of steps is a resource of the layout, and the rest is the ephemeral work of the core. The layout
    // lasts past this call until key_schedule_record_release. No call below the caller holds that life: the persistent
    // tier
    DeviceRecordStep *const steps = (DeviceRecordStep *)platform_cell_taken(
        count * EMBED_SIZEOF(DeviceRecordStep), KEY_SCHEDULE_PLACE, PLATFORM_TIER_PERSISTENT);
    unsigned int *const last_use = (unsigned int *)key_schedule_work(count, EMBED_SIZEOF(unsigned int));
    unsigned int *const ending_first = (unsigned int *)key_schedule_work(count + 1ULL, EMBED_SIZEOF(unsigned int));
    unsigned int *const ending = (unsigned int *)key_schedule_work(count, EMBED_SIZEOF(unsigned int));
    KeyScheduleBlock *const freed = (KeyScheduleBlock *)key_schedule_work(count + 1ULL, EMBED_SIZEOF(KeyScheduleBlock));
    unsigned long long *const table_offset = (unsigned long long *)key_schedule_work(
        (unsigned long long)key->tables + 1ULL, EMBED_SIZEOF(unsigned long long));
    int ok = KEY_SCHEDULE_CHECK((steps != EMBED_NULL) && (last_use != EMBED_NULL) && (ending_first != EMBED_NULL) &&
                                    (ending != EMBED_NULL) && (freed != EMBED_NULL) && (table_offset != EMBED_NULL),
                                layout, error, ENGINE_ERROR_RESOURCE);
    if (ok)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = steps, .bytes = (embed_word)(count * EMBED_SIZEOF(DeviceRecordStep)),
                   .val = 0u);
    }
    KeyScheduleCoreLayout core_layout{};
    core_layout.terms = key->term;
    core_layout.step_count = key->steps;
    core_layout.outputs = key->output;
    core_layout.output_count = key->outputs;
    core_layout.tables = key->table;
    core_layout.table_count = key->tables;
    core_layout.field_offset = request->field_offset;
    core_layout.fields = request->fields;
    core_layout.in_limbs = request->in_limbs;
    core_layout.reuse = request->reuse;
    core_layout.steps = steps;
    core_layout.last_use = last_use;
    core_layout.ending_first = ending_first;
    core_layout.ending = ending;
    core_layout.freed = freed;
    core_layout.table_offset = table_offset;
    if (ok && (key_schedule_core_record_layout(&core_layout) == 0))
    {
        // the step, the key or the outputs the layout ended at
        const void *const evacaddr = (core_layout.end == KEY_SCHEDULE_CORE_STEP)
                                         ? (const void *)&key->term[core_layout.at]
                                     : (core_layout.end == KEY_SCHEDULE_CORE_FILE) ? (const void *)key
                                                                                   : (const void *)key->output;
        ok = KEY_SCHEDULE_CHECK(0, evacaddr, error, ENGINE_ERROR_REQUEST);
    }
    const unsigned long long table_words = (ok != 0) ? table_offset[key->tables] : 0ULL;
    platform_cell_released(table_offset, KEY_SCHEDULE_PLACE);
    platform_cell_released(freed, KEY_SCHEDULE_PLACE);
    platform_cell_released(ending, KEY_SCHEDULE_PLACE);
    platform_cell_released(ending_first, KEY_SCHEDULE_PLACE);
    platform_cell_released(last_use, KEY_SCHEDULE_PLACE);
    layout->step_table = steps;
    if (!ok)
    {
        key_schedule_record_release(layout);
        return KEY_SCHEDULE_ERROR;
    }
    if (table_words != 0ULL)
    {
        // the layout keeps the tables until key_schedule_record_release: the persistent tier
        layout->table_values = (unsigned int *)platform_cell_taken(
            (key->table_word_count + 1ULL) * EMBED_SIZEOF(unsigned int), KEY_SCHEDULE_PLACE, PLATFORM_TIER_PERSISTENT);
        if (!KEY_SCHEDULE_CHECK(layout->table_values != EMBED_NULL, layout, error, ENGINE_ERROR_RESOURCE))
        {
            key_schedule_record_release(layout);
            return KEY_SCHEDULE_ERROR;
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = layout->table_values, .src = key->table_values,
                   .bytes = (embed_word)key->table_word_count * EMBED_SIZEOF(unsigned int));
        layout->table_word_count = key->table_word_count;
    }
    layout->steps = key->steps;
    layout->members = key->members;
    // the file is at max ENGINE_RECORD_LIMBS_MAX limbs and the record's bits a 31-bit count, as the layout stores them
    layout->file_limbs = (unsigned int)core_layout.file_limbs;
    for (unsigned int member = 0u; member < key->members; member += 1u)
    {
        layout->in_limbs[member] = request->in_limbs[member];
    }
    layout->out_bits = (unsigned int)core_layout.out_bits;
    layout->out_limbs = (unsigned int)((core_layout.out_bits + 31ULL) / 32ULL);
    return (long)layout->file_limbs;
}

extern "C" void key_schedule_record_release(EngineRecordLayout *layout)
{
    platform_cell_released(layout->step_table, KEY_SCHEDULE_PLACE);
    platform_cell_released(layout->table_values, KEY_SCHEDULE_PLACE);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = layout, .bytes = EMBED_SIZEOF(*layout), .val = 0u);
}
