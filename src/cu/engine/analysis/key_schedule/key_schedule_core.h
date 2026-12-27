// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef KEY_SCHEDULE_CORE_H
#define KEY_SCHEDULE_CORE_H

// the record layout of key_schedule, as one source that the host and the device both compile (engine_table.md item
// 11(a), the compiler on the device). It arranges each step for the device from its term, puts its register in the
// file, and puts each output in the record. The key_schedule_record_layout of the host runs it and builds the layout.
// The device runs it in one thread, because each step takes its place from what the steps before it freed. The lists
// that it works in belong to the caller, each as long as the program has steps

#include "../../engine_config.h"

#include "embed_types.h"

#if defined(__CUDACC__)
#define KEY_SCHEDULE_CORE __host__ __device__ static inline
#else
#define KEY_SCHEDULE_CORE static inline
#endif

// how a layout ends: every step arranged; a step errored, the one at `at`; the file past ENGINE_RECORD_LIMBS_MAX; or
// the record's bits past a 31-bit count
enum KeyScheduleCoreEnd
{
    KEY_SCHEDULE_CORE_OK = 0,
    KEY_SCHEDULE_CORE_STEP = 1,
    KEY_SCHEDULE_CORE_FILE = 2,
    KEY_SCHEDULE_CORE_OUTPUT = 3
};

// a run of free limbs in the file
struct KeyScheduleBlock
{
    unsigned int offset;
    unsigned int limbs;
};

// a layout:
//
// - the terms, outputs and table sizes of the key, the field offsets and member limbs that it reads, and whether the
//   code uses registers again
// - each step arranged
// - its lists, each as long as the steps. The firsts of the endings and the free blocks have one more.
// - the first word of each table, and past the last, the words of the tables
// - the limbs of the file and the bits of the record that it arranged
// - where it ended, and at what
struct KeyScheduleCoreLayout
{
    const EngineRecordTerm *terms;
    unsigned int step_count;
    const unsigned int *outputs;
    unsigned int output_count;
    const EngineRecordTable *tables;
    unsigned int table_count;
    const unsigned int *field_offset;
    unsigned int fields;
    const unsigned int *in_limbs;
    int reuse;
    DeviceRecordStep *steps;
    unsigned int *last_use;
    unsigned int *ending_first;
    unsigned int *ending;
    KeyScheduleBlock *freed;
    unsigned long long *table_offset;
    unsigned long long file_limbs;
    unsigned long long out_bits;
    unsigned int end;
    unsigned int at;
};

// The step indices that a term reads, by which the call frees a register after its last reader runs. A field, a
// constant and the number of the lane read no register. A table, an absolute and a wrap read one, and the rest read
// two.
KEY_SCHEDULE_CORE unsigned int key_schedule_core_refs(const EngineRecordTerm *term, unsigned int *refs)
{
    if ((term->operation == ENGINE_RECORD_PRODUCT) || (term->operation == ENGINE_RECORD_SUM) ||
        (term->operation == ENGINE_RECORD_DIFFERENCE) || (term->operation == ENGINE_RECORD_LADDER) ||
        (term->operation == ENGINE_RECORD_COMPARE) || (term->operation == ENGINE_RECORD_QUOTIENT) ||
        (term->operation == ENGINE_RECORD_REMAINDER) || (term->operation == ENGINE_RECORD_GCD) ||
        (term->operation == ENGINE_RECORD_EXACT_QUOTIENT) || (term->operation == ENGINE_RECORD_XOR) ||
        (term->operation == ENGINE_RECORD_AND))
    {
        refs[0] = term->left;
        refs[1] = term->right;
        return 2u;
    }
    if ((term->operation == ENGINE_RECORD_ABSOLUTE) || (term->operation == ENGINE_RECORD_TABLE) ||
        (term->operation == ENGINE_RECORD_WRAP))
    {
        refs[0] = term->left;
        return 1u;
    }
    return 0u;
}

// `limbs` taken from the first free block that fits them, else from the file's top; the blocks free are `*count` in
// offset order
KEY_SCHEDULE_CORE unsigned int key_schedule_core_alloc(KeyScheduleBlock *freed, unsigned int *count, unsigned int limbs,
                                                       unsigned int *top)
{
    for (unsigned int block = 0u; block < *count; block += 1u)
    {
        if (freed[block].limbs >= limbs)
        {
            const unsigned int offset = freed[block].offset;
            if (freed[block].limbs == limbs)
            {
                for (unsigned int after = block; (after + 1u) < *count; after += 1u)
                {
                    freed[after] = freed[after + 1u];
                }
                *count -= 1u;
            }
            else
            {
                freed[block].offset += limbs;
                freed[block].limbs -= limbs;
            }
            return offset;
        }
    }
    const unsigned int offset = *top;
    *top += limbs;
    return offset;
}

// `limbs` at `offset` given back, arranged in offset order and joined with every block it meets
KEY_SCHEDULE_CORE void key_schedule_core_free(KeyScheduleBlock *freed, unsigned int *count, unsigned int offset,
                                              unsigned int limbs)
{
    unsigned int at = 0u;
    while ((at < *count) && (freed[at].offset < offset))
    {
        at += 1u;
    }
    for (unsigned int after = *count; after > at; after -= 1u)
    {
        freed[after] = freed[after - 1u];
    }
    freed[at].offset = offset;
    freed[at].limbs = limbs;
    *count += 1u;
    for (unsigned int block = 0u; (block + 1u) < *count;)
    {
        if ((freed[block].offset + freed[block].limbs) == freed[block + 1u].offset)
        {
            freed[block].limbs += freed[block + 1u].limbs;
            for (unsigned int after = block + 1u; (after + 1u) < *count; after += 1u)
            {
                freed[after] = freed[after + 1u];
            }
            *count -= 1u;
        }
        else
        {
            block += 1u;
        }
    }
}

// The total limbs of the register file. With reuse, the call frees a register after its last reader runs, and a later
// step takes its place. Thus a long chain runs within ENGINE_RECORD_LIMBS_MAX. With no reuse, every step uses its own
// place, the layout that the program measured the proven programs against. 0 where the file passes
// ENGINE_RECORD_LIMBS_MAX
KEY_SCHEDULE_CORE int key_schedule_core_places(KeyScheduleCoreLayout *layout)
{
    const unsigned int steps = layout->step_count;
    if (layout->reuse == 0)
    {
        unsigned long long place = 0ULL;
        for (unsigned int step = 0u; step < steps; step += 1u)
        {
            // a place past ENGINE_RECORD_LIMBS_MAX errors on the layout below, and a place arranged is a 32-bit count
            layout->steps[step].place = (unsigned int)place;
            place += layout->steps[step].limbs;
        }
        layout->file_limbs = place;
        return place <= (unsigned long long)ENGINE_RECORD_LIMBS_MAX;
    }
    for (unsigned int step = 0u; step < steps; step += 1u)
    {
        layout->last_use[step] = step;
    }
    for (unsigned int step = 0u; step < steps; step += 1u)
    {
        unsigned int refs[2];
        const unsigned int count = key_schedule_core_refs(&layout->terms[step], refs);
        for (unsigned int ref = 0u; ref < count; ref += 1u)
        {
            layout->last_use[refs[ref]] = step;
        }
    }
    // each register waits under its last reader, and the call frees it as the step after that reader starts. The
    // registers that end under each step go in step order, a stable count of them by their last reader. The call frees
    // them at the same steps, in the same order, as a scan of every earlier step would free them
    for (unsigned int step = 0u; step <= steps; step += 1u)
    {
        layout->ending_first[step] = 0u;
    }
    for (unsigned int step = 0u; step < steps; step += 1u)
    {
        layout->ending_first[layout->last_use[step] + 1u] += 1u;
    }
    for (unsigned int step = 0u; step < steps; step += 1u)
    {
        layout->ending_first[step + 1u] += layout->ending_first[step];
    }
    for (unsigned int step = 0u; step < steps; step += 1u)
    {
        // the step arranged after those before it ending under the same reader, the reader's first counted up past it
        const unsigned int reader = layout->last_use[step];
        layout->ending[layout->ending_first[reader]] = step;
        layout->ending_first[reader] += 1u;
    }
    // each reader's first is now its next reader's first; moved back up one
    for (unsigned int step = steps; step > 0u; step -= 1u)
    {
        layout->ending_first[step] = layout->ending_first[step - 1u];
    }
    layout->ending_first[0] = 0u;
    unsigned int freed_count = 0u;
    unsigned int top = 0u;
    for (unsigned int step = 0u; step < steps; step += 1u)
    {
        if (step > 0u)
        {
            for (unsigned int ended = layout->ending_first[step - 1u]; ended < layout->ending_first[step]; ended += 1u)
            {
                const unsigned int earlier = layout->ending[ended];
                key_schedule_core_free(layout->freed, &freed_count, layout->steps[earlier].place,
                                       layout->steps[earlier].limbs);
            }
        }
        layout->steps[step].place =
            key_schedule_core_alloc(layout->freed, &freed_count, layout->steps[step].limbs, &top);
        if (top > (unsigned int)ENGINE_RECORD_LIMBS_MAX)
        {
            return 0;
        }
    }
    layout->file_limbs = top;
    return 1;
}

// the layout ended at `at` as `end`; 0, which the layout returns
KEY_SCHEDULE_CORE int key_schedule_core_error(KeyScheduleCoreLayout *layout, unsigned int end, unsigned int at)
{
    layout->end = end;
    layout->at = at;
    return 0;
}

// Each step, arranged for the device from its term, as key_schedule_record_layout arranges it. That is its limbs,
// operands and fields, the first word of each table, and the place of each register. Then the offset and bits of each
// output in the record. The return is 1 where the call meets it, else 0 with where it ended in `end` and `at`
KEY_SCHEDULE_CORE int key_schedule_core_record_layout(KeyScheduleCoreLayout *layout)
{
    layout->end = KEY_SCHEDULE_CORE_OK;
    layout->at = 0u;
    unsigned long long table_words = 0ULL;
    for (unsigned int table = 0u; table < layout->table_count; table += 1u)
    {
        layout->table_offset[table] = table_words;
        // index_bits is at max 32, and the entry count at max 2^32
        const unsigned long long entries = 1ULL << layout->tables[table].index_bits;
        table_words += entries * (unsigned long long)((layout->tables[table].out_bits + 31u) / 32u);
    }
    layout->table_offset[layout->table_count] = table_words;
    for (unsigned int step = 0u; step < layout->step_count; step += 1u)
    {
        const EngineRecordTerm *const term = &layout->terms[step];
        DeviceRecordStep *const device = &layout->steps[step];
        device->operation = (unsigned int)term->operation;
        device->left = term->left;
        device->right = term->right;
        device->limbs = (term->bits + 31u) / 32u;
        device->place = 0u;
        device->left_limbs = 0u;
        device->right_limbs = 0u;
        device->out_offset = 0u;
        device->out_bits = 0u;
        device->member = 0u;
        device->table_offset = 0u;
        device->index_bits = 0u;
        device->wrap_bits = 0u;
        if ((term->operation == ENGINE_RECORD_FIELD) || (term->operation == ENGINE_RECORD_FIELD_SIGNED))
        {
            if (!((layout->field_offset != EMBED_NULL) && (term->left < layout->fields) &&
                  (((unsigned long long)layout->field_offset[term->left] + term->bits) <=
                   (32ULL * (unsigned long long)layout->in_limbs[term->member]))))
            {
                return key_schedule_core_error(layout, KEY_SCHEDULE_CORE_STEP, step);
            }
            device->left = layout->field_offset[term->left];
            device->right = term->bits;
            device->member = term->member;
        }
        else if (term->operation == ENGINE_RECORD_CONSTANT)
        {
            device->left = (unsigned int)(term->constant & 0xFFFFFFFFULL);
            device->right = (unsigned int)(term->constant >> 32u);
        }
        else if (term->operation == ENGINE_RECORD_TABLE)
        {
            if (!((layout->tables != EMBED_NULL) && (term->right < layout->table_count) &&
                  (layout->table_offset[term->right] <= 0x7FFFFFFFULL)))
            {
                return key_schedule_core_error(layout, KEY_SCHEDULE_CORE_STEP, step);
            }
            device->left = term->left;
            device->index_bits = layout->tables[term->right].index_bits;
            device->table_offset = (unsigned int)layout->table_offset[term->right];
        }
        else if (term->operation == ENGINE_RECORD_WRAP)
        {
            // keymath took the width from the step's right, at least ENGINE_RECORD_WRAP_BITS_LEAST and an unsigned int
            device->left_limbs = layout->steps[term->left].limbs;
            device->right_limbs = layout->steps[term->right].limbs;
            device->wrap_bits = (unsigned int)term->constant;
        }
        else if (term->operation == ENGINE_RECORD_LANE)
        {
            // the lane's number reads no register, and the step carries no operand's limbs
            device->left_limbs = 0u;
            device->right_limbs = 0u;
        }
        else
        {
            device->left_limbs = layout->steps[term->left].limbs;
            device->right_limbs = layout->steps[term->right].limbs;
        }
    }
    if (key_schedule_core_places(layout) == 0)
    {
        return key_schedule_core_error(layout, KEY_SCHEDULE_CORE_FILE, 0u);
    }
    layout->out_bits = 0ULL;
    for (unsigned int output = 0u; output < layout->output_count; output += 1u)
    {
        DeviceRecordStep *const device = &layout->steps[layout->outputs[output]];
        // a 31-bit count below bounds the bits of the record, and an arranged offset is below them
        device->out_offset = (unsigned int)layout->out_bits;
        device->out_bits = layout->terms[layout->outputs[output]].bits + 1u;
        layout->out_bits += (unsigned long long)device->out_bits;
    }
    if (layout->out_bits > 0x7FFFFFFFULL)
    {
        return key_schedule_core_error(layout, KEY_SCHEDULE_CORE_OUTPUT, 0u);
    }
    return 1;
}

#endif
