// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// seeds_listed.c: the seeds of a listing (seeds_listed.h)
#include "seeds_listed.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/text/parsers/line_read.h"
#include "forms_chosen.h"
#include "frames_wide.h"
#include "part_fields.h"
#include "runs_cases.h"

// `low` and `high` added to the seeds `seed_low` and `seed_high`, `*count` of them, where neither the working set nor
// the seeds contain it already
static void khw_seed_added(const KhwSeedsCfg *args, KhwSeedTable *table, unsigned long long low,
                           unsigned long long high)
{
    if (khw_form_among(args->named, args->names, low, high) || (table->count == KHW_SEEDS_MAX))
    {
        return;
    }
    for (unsigned int at = 0u; at < table->count; at += 1u)
    {
        if ((table->low[at] == low) && (table->high[at] == high))
        {
            return;
        }
    }
    table->low[table->count] = low;
    table->high[table->count] = high;
    table->count += 1u;
}

// The seed `low` and `high` pointed at the kernel's own addresses through `memory`. A register field of the layout,
// `fields` of them from `field_first` to `field_last`, that holds a named bit is the field of that operand, whole. The
// call keeps such a field as the rewrite set it. Each other bit goes back to the listing's `listed_low` and
// `listed_high`, as the compiler wrote it. Where the call has no fields, each bit outside the named runs goes back.
//
// The address gets the register that the part answered as fixed, across the register field that holds the address
// run, else across the run. That is the index register for a load, which the kernel reads its case through, and the
// record register for a store. The offset run gets 0, inside the case and the record for every size. The return is 0
// with the seed as it was, where the part answered no such register or the address cannot hold it
static int khw_seed_memory_pointed(unsigned long long *low, unsigned long long *high, unsigned long long listed_low,
                                   unsigned long long listed_high, const KhwSeedMemory *memory,
                                   const unsigned int *field_first, const unsigned int *field_last, unsigned int fields)
{
    const unsigned int pair = khw_fixed_register((memory->access == 'L') ? "index" : "record");
    unsigned int address_first = memory->address_first;
    unsigned int address_last = memory->address_first + memory->address_bits - 1u;
    unsigned long long kept_low = memory->named_low;
    unsigned long long kept_high = memory->named_high;
    for (unsigned int at = 0u; at < fields; at += 1u)
    {
        if (khw_run_read(memory->named_low, memory->named_high, field_first[at], field_last[at]) != 0ULL)
        {
            khw_run_write(&kept_low, &kept_high, field_first[at], field_last[at], ~0ULL);
        }
        if ((field_first[at] <= memory->address_first) && (field_last[at] >= address_last))
        {
            address_first = field_first[at];
            address_last = field_last[at];
        }
    }
    const unsigned int address_bits = address_last - address_first + 1u;
    if ((memory->access == '\0') || (pair == KHW_FIXED_NONE) ||
        ((address_bits < 64u) && ((unsigned long long)pair >= (1ULL << address_bits))))
    {
        return 0;
    }
    *low = (*low & kept_low) | (listed_low & ~kept_low);
    *high = (*high & kept_high) | (listed_high & ~kept_high);
    khw_run_write(low, high, address_first, address_last, pair);
    if (memory->offset_bits != 0u)
    {
        khw_run_write(low, high, memory->offset_first, memory->offset_first + memory->offset_bits - 1u, 0ULL);
    }
    return 1;
}

// The address run of the memory seed `memory` put into each frame load or store of the working set. The form has the
// key of `listed_low` and holds no address (khw_frame_address_listed). The kernel sets no address in the record
// register of a load, or in the index register of a store. Thus the registers pass cannot read the address through
// both, and the address comes from the listing.
//
// A void form that gains its address goes back to turned, and the registers pass reads it again. The return is the
// count of forms that gained an address
static unsigned int khw_listed_addresses_put(const KhwSeedsCfg *args, const KhwSeedMemory *memory,
                                             unsigned long long listed_low)
{
    const unsigned long long key = (1ULL << KHW_TURN_FIRST) - 1ULL;
    const unsigned int frame = (memory->access == 'L') ? (unsigned int)FRAME_LOAD : (unsigned int)FRAME_STORE;
    unsigned int put = 0u;
    for (unsigned int at = 0u; (memory->access != '\0') && (at < args->names); at += 1u)
    {
        KhwAnswered *const form = &args->named[at];
        if ((form->frame != frame) || (((form->low ^ listed_low) & key) != 0ULL) ||
            !khw_frame_address_listed(form, memory->address_first, memory->address_bits))
        {
            continue;
        }
        form->phase = (form->phase == KHW_PHASE_VOID) ? KHW_PHASE_TURNED : form->phase;
        put += 1u;
    }
    return put;
}

int khw_seeds_listed(const KhwSeedsCfg *args, KhwSeeds *seeds)
{
    const unsigned char *bytes = EMBED_NULL;
    unsigned long long size = 0ULL;
    if (!qry_member_blob(args->name, &bytes, &size, EMBED_NULL))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  khw_write: the run contains no seeds ");
            mmgr_line_put(output_line, args->name);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 0;
    }
    seeds->plain.count = 0u;
    seeds->wide.count = 0u;
    seeds->wide_frame.count = 0u;
    seeds->listed_count = 0u;
    seeds->addresses_put = 0u;
    // The form of the kernel is the classified form at the position. Where there is none, it is the first classified
    // form with operand runs
    // the register fields of the layout of the instruction word. Each field is as wide as the last register that, as
    // the part answers, the code can name. The walk gives that answer in the .ksc (`register last`). Where the part
    // did not answer it, there are none, and the call uses the operand runs of the kernel. The turns found those runs
    // over two registers, and they reach only the bits that told the two apart
    static ContainerLayout s_container;
    const unsigned int register_bits = khw_part_register_bits();
    const int fields_read = (register_bits != 0u) && container_layout_read(&s_container, args->fields);
    const unsigned int zero = khw_fixed_register("zero");
    const KhwAnswered *kernel = EMBED_NULL;
    for (unsigned int at = 0u; at < args->names; at += 1u)
    {
        const KhwAnswered *const form = &args->named[at];
        if ((form->phase != KHW_PHASE_CLASSIFIED) || (form->runs == 0u))
        {
            continue;
        }
        if ((kernel == EMBED_NULL) || ((form->low == args->probe_low) && (form->high == args->probe_high)))
        {
            kernel = form;
        }
    }
    if (kernel == EMBED_NULL)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(
                output_line,
                "  khw_write: no classified form contains the probe place's registers, and no seed is queried");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 0;
    }
    // The seeds to query. Each seed of the listing goes in with the registers of the position in the register fields
    // that the form of the kernel covers. For each register field that the form does not cover, a copy goes in. The
    // copy has that field set to the zero register that the part answered (fixed zero, Open 6.2). Thus a source that
    // the form of the position does not hold adds nothing.
    //
    // The part decides which of these is a form. Where such a field holds no register, the reader of the vendor reads
    // the seed before the part
    char line[256];
    unsigned long long next = 0ULL;
    while ((seeds->plain.count < KHW_SEEDS_MAX) && line_read(bytes, size, &next, line, EMBED_SIZEOF(line)))
    {
        unsigned long long low = 0ULL;
        unsigned long long high = 0ULL;
        const char *cursor = line;
        if (!line_number(&cursor, 1, &low) || !line_number(&cursor, 1, &high))
        {
            continue;
        }
        const unsigned long long listed_low = low;
        const unsigned long long listed_high = high;
        const int table = khw_seed_table_marked(cursor);
        KhwSeedMemory memory;
        (void)khw_seed_memory_read(&cursor, &memory);
        seeds->addresses_put += khw_listed_addresses_put(args, &memory, listed_low);
        unsigned int open_first[KHW_RUNS];
        unsigned int open_last[KHW_RUNS];
        unsigned int opens = 0u;
        unsigned int field_first[KHW_RUNS];
        unsigned int field_last[KHW_RUNS];
        unsigned int fields = 0u;
        for (unsigned int at = 0u; fields_read && (at < s_container.rows); at += 1u)
        {
            const LayoutRow *const row = &s_container.row[at];
            if ((row->type != (unsigned int)LAYOUT_FIELD) || (row->width != register_bits))
            {
                continue;
            }
            // a field's first bit is below 128 and its width at max that: both fit an unsigned int
            const unsigned int first = (unsigned int)row->offset;
            const unsigned int last = first + row->width - 1u;
            if (fields < KHW_RUNS)
            {
                field_first[fields] = first;
                field_last[fields] = last;
                fields += 1u;
            }
            // a register field is one an operand run of the kernel's form lies within
            int operand = 0;
            for (unsigned int run = 0u; run < kernel->runs; run += 1u)
            {
                operand = operand || ((kernel->place[run] != KHW_PLACE_NONE) && (kernel->first[run] >= first) &&
                                      (kernel->last[run] <= last));
            }
            if (operand)
            {
                khw_run_write(&low, &high, first, last, khw_run_read(args->probe_low, args->probe_high, first, last));
            }
            else if (opens < KHW_RUNS)
            {
                open_first[opens] = first;
                open_last[opens] = last;
                opens += 1u;
            }
        }
        for (unsigned int run = 0u; !fields_read && (run < kernel->runs); run += 1u)
        {
            if (kernel->place[run] != KHW_PLACE_NONE)
            {
                khw_run_write(&low, &high, kernel->first[run], kernel->last[run],
                              khw_run_read(kernel->low, kernel->high, kernel->first[run], kernel->last[run]));
            }
        }
        // a load or a store reads and writes through the kernel's own addresses, and keeps the compiler's other bits
        unsigned long long pointed_low = low;
        unsigned long long pointed_high = high;
        (void)khw_seed_memory_pointed(&pointed_low, &pointed_high, listed_low, listed_high, &memory, field_first,
                                      field_last, fields);
        khw_seed_added(args, &seeds->plain, pointed_low, pointed_high);
        for (unsigned int at = 0u; (zero != KHW_FIXED_NONE) && (at < opens); at += 1u)
        {
            unsigned long long zeroed_low = low;
            unsigned long long zeroed_high = high;
            khw_run_write(&zeroed_low, &zeroed_high, open_first[at], open_last[at], zero);
            (void)khw_seed_memory_pointed(&zeroed_low, &zeroed_high, listed_low, listed_high, &memory, field_first,
                                          field_last, fields);
            khw_seed_added(args, &seeds->plain, zeroed_low, zeroed_high);
        }
        unsigned long long variant_low[KHW_WIDE_VARIANTS];
        unsigned long long variant_high[KHW_WIDE_VARIANTS];
        const unsigned int variants = (fields != 0u)
                                          ? khw_wide_seeded(kernel, field_first, field_last, fields, listed_low,
                                                            listed_high, zero, variant_low, variant_high)
                                          : 0u;
        for (unsigned int at = 0u; at < variants; at += 1u)
        {
            khw_seed_added(args, &seeds->wide, variant_low[at], variant_high[at]);
        }
        unsigned long long frame_low = listed_low;
        unsigned long long frame_high = listed_high;
        unsigned int frame_relation = WIDE_RELATION_COUNT;
        if (table || khw_wide_frame_seeded(&frame_low, &frame_high, &frame_relation))
        {
            khw_seed_added(args, &seeds->wide_frame, frame_low, frame_high);
        }
        unsigned long long qualified_low = listed_low;
        unsigned long long qualified_high = listed_high;
        int listed_already = 0;
        if (khw_frame_qualified_seeded(&qualified_low, &qualified_high, memory.qualifier_low, memory.qualifier_high))
        {
            for (unsigned int at = 0u; at < seeds->listed_count; at += 1u)
            {
                listed_already = listed_already || ((seeds->listed[at].low == qualified_low) &&
                                                    (seeds->listed[at].high == qualified_high));
            }
            listed_already = listed_already || khw_form_among(args->named, args->names, qualified_low, qualified_high);
            if (!listed_already && (seeds->listed_count < KHW_SEEDS_MAX))
            {
                seeds->listed[seeds->listed_count].low = qualified_low;
                seeds->listed[seeds->listed_count].high = qualified_high;
                seeds->listed[seeds->listed_count].qualifier_low = memory.qualifier_low;
                seeds->listed[seeds->listed_count].qualifier_high = memory.qualifier_high;
                seeds->listed[seeds->listed_count].address_first = memory.address_first;
                seeds->listed[seeds->listed_count].address_bits = memory.address_bits;
                seeds->listed_count += 1u;
            }
        }
    }
    return 1;
}
