// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// kernel_arranged.c: the code of a kernel arranged for a question (kernel_arranged.h)
#include "kernel_arranged.h"
#include "../../../../../../includes/compute/transpiler/transpiler_frame_relation/transpiler_frame_relation_calls.h"
#include "../../../../../../includes/platform/platform.h"
#include "frames_wide.h"
#include "memoria_operor/memoria_operor.h"
#include "part_fields.h"
#include "runs_cases.h"

// the key of the load, the destination field of the load and the register field of the store
static unsigned long long s_load_key;
static unsigned int s_load_first;
static unsigned int s_load_bits;
static unsigned int s_store_first;
static unsigned int s_store_bits;

// The field of the instruction word that covers the run at place `place` of the first frame form of `relation` in the
// kept machine file, into `first` and `bits`. The encoding of the form goes into `low`. The result is 1, or 0 where
// the form, its run or the field does not read
static int khw_wide_field(unsigned int relation, unsigned int place, unsigned long long *low, unsigned int *first,
                          unsigned int *bits)
{
    char named[64];
    {
        VerbaLinea buffer_line = mmgr_line_over(named, EMBED_SIZEOF(named));
        mmgr_line_put(&buffer_line, FRAME_READS);
        mmgr_line_put(&buffer_line, s_frame_text[relation]);
        (void)mmgr_line_finish(&buffer_line);
    }
    unsigned long long high = 0ULL;
    unsigned int run_first = 0u;
    unsigned int run_last = 0u;
    char field[64];
    return khw_frame_run_kept(named, place, low, &high, &run_first, &run_last) &&
           khw_field_covering(run_first, run_last, field, EMBED_SIZEOF(field), first, bits);
}

// The destination field and the key of the load, and the register field of the store. The call reads them from the
// machine file and the .ksc. The result is 1, or 0 where one does not read
int khw_wide_fields_read(void)
{
    // the two fields stay read for the pass, as the machine file and the .ksc do
    static int s_wide_fields_read;
    unsigned long long store_low = 0ULL;
    s_wide_fields_read = s_wide_fields_read ||
                         (khw_wide_field((unsigned int)FRAME_LOAD, frame_place_destination((unsigned int)FRAME_LOAD),
                                         &s_load_key, &s_load_first, &s_load_bits) &&
                          khw_wide_field((unsigned int)FRAME_STORE, frame_place_register((unsigned int)FRAME_STORE),
                                         &store_low, &s_store_first, &s_store_bits));
    return s_wide_fields_read;
}

// the place of the first load of the kernel, or the probe place where no load comes before it. The first load
// is the first instruction with the key of the load
unsigned int khw_load_place(const KhwKernelCfg *args)
{
    const unsigned long long key = (1ULL << KHW_TURN_FIRST) - 1ULL;
    unsigned int place = 0u;
    while ((place < args->probe_place) &&
           (((EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &args->code_read[place * KHW_INSTRUCTION],
                         .width = MMGR_ENDIAN_64) ^
              s_load_key) &
             key) != 0ULL))
    {
        place += 1u;
    }
    return place;
}

// the destination of the load at `load` set to the low register of the pair
static void khw_load_low_written(unsigned char *load)
{
    unsigned long long low = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = load, .width = MMGR_ENDIAN_64);
    unsigned long long high = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = load + 8u, .width = MMGR_ENDIAN_64);
    khw_run_write(&low, &high, s_load_first, s_load_first + s_load_bits - 1u, WIDE_LOW_REGISTER);
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = load, .val = low, .width = MMGR_ENDIAN_64);
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = load + 8u, .val = high, .width = MMGR_ENDIAN_64);
}

void khw_free_arranged(const KhwKernelCfg *args)
{
    const unsigned int load = khw_load_place(args);
    // the first load and each place after it but the last move one on, and the first load stays in its place too
    EMBED_CALL(memor.move_up, MemoriaCfg, .dst = &args->code[(load + 1u) * KHW_INSTRUCTION],
               .src = &args->code[load * KHW_INSTRUCTION],
               .bytes = (embed_word)(args->places - 1u - load) * KHW_INSTRUCTION);
    khw_load_low_written(&args->code[(load + 1u) * KHW_INSTRUCTION]);
}

// The destination of the first load goes to the
// low register of the pair. The store after the probe stores the register of the half. The second load already writes
// the high register
void khw_wide_arranged(const KhwKernelCfg *args)
{
    if ((args->probe_place + 1u) >= args->places)
    {
        return;
    }
    const unsigned int load = khw_load_place(args);
    if (load < args->probe_place)
    {
        khw_load_low_written(&args->code[load * KHW_INSTRUCTION]);
    }
    unsigned char *const store = &args->code[(args->probe_place + 1u) * KHW_INSTRUCTION];
    unsigned long long low = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = store, .width = MMGR_ENDIAN_64);
    unsigned long long high = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = store + 8u, .width = MMGR_ENDIAN_64);
    khw_run_write(&low, &high, s_store_first, s_store_first + s_store_bits - 1u, wide_half_register(args->half));
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = store, .val = low, .width = MMGR_ENDIAN_64);
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = store + 8u, .val = high, .width = MMGR_ENDIAN_64);
}

void khw_guard_arranged(const KhwKernelCfg *args)
{
    static unsigned int s_guard_first;
    static unsigned int s_guard_bits;
    static int s_guard_read;
    if ((args->probe_place + 1u) >= args->places)
    {
        return;
    }
    if (!s_guard_read)
    {
        s_guard_read = khw_field_read("guard", &s_guard_first, &s_guard_bits) ? 1 : -1;
    }
    if (s_guard_read < 0)
    {
        return;
    }
    unsigned char *const store = &args->code[(args->probe_place + 1u) * KHW_INSTRUCTION];
    unsigned long long low = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = store, .width = MMGR_ENDIAN_64);
    unsigned long long high = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = store + 8u, .width = MMGR_ENDIAN_64);
    // P0, and the bit past the predicate's three, which negates the guard, clear
    khw_run_write(&low, &high, s_guard_first, s_guard_first + s_guard_bits, 0ULL);
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = store, .val = low, .width = MMGR_ENDIAN_64);
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = store + 8u, .val = high, .width = MMGR_ENDIAN_64);
}

// The call arranges the listing seed from the first frame form of the load or the store in the kept machine file. It
// does this where the seed has the key of that form. First, each field that a run of the form lies in comes from the
// form. A run that no field holds comes alone. Thus the seed reads and writes through the address and the offset of
// the kernel. Then the
// pair goes in:
//
// - The load writes the low register of the pair, and its first offset run holds word 2. An offset run counts words,
//   as the register pass reads it.
// - The store stores the low register of the pair, and its first offset run holds 0. Thus the store writes the
//   record's first two words (wide_recorded), at an offset that is a multiple of its size.
int khw_wide_frame_seeded(unsigned long long *low, unsigned long long *high, unsigned int *relation)
{
    static const unsigned int s_wide[2] = {(unsigned int)WIDE_LOAD, (unsigned int)WIDE_STORE};
    const unsigned long long key = (1ULL << KHW_TURN_FIRST) - 1ULL;
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        const unsigned int frame =
            (s_wide[at] == (unsigned int)WIDE_LOAD) ? (unsigned int)FRAME_LOAD : (unsigned int)FRAME_STORE;
        unsigned long long kept_low = 0ULL;
        unsigned long long kept_high = 0ULL;
        unsigned int first[KHW_RUNS];
        unsigned int last[KHW_RUNS];
        unsigned int place[KHW_RUNS];
        unsigned int type[KHW_RUNS];
        const unsigned int runs = khw_wide_frame_kept(s_wide[at], &kept_low, &kept_high, first, last, place, type);
        if ((runs == 0u) || (((*low ^ kept_low) & key) != 0ULL))
        {
            continue;
        }
        unsigned long long seeded_low = *low;
        unsigned long long seeded_high = *high;
        unsigned int field_first[KHW_RUNS];
        unsigned int field_bits[KHW_RUNS];
        int fielded[KHW_RUNS];
        for (unsigned int run = 0u; run < runs; run += 1u)
        {
            char field[64];
            fielded[run] = khw_field_covering(first[run], last[run], field, EMBED_SIZEOF(field), &field_first[run],
                                              &field_bits[run]);
            const unsigned int from = fielded[run] ? field_first[run] : first[run];
            const unsigned int to = fielded[run] ? (field_first[run] + field_bits[run] - 1u) : last[run];
            khw_run_write(&seeded_low, &seeded_high, from, to, khw_run_read(kept_low, kept_high, from, to));
        }
        const unsigned int pair_place =
            (frame == (unsigned int)FRAME_LOAD) ? frame_place_destination(frame) : frame_place_register(frame);
        int offset_written = 0;
        for (unsigned int run = 0u; run < runs; run += 1u)
        {
            if ((place[run] == pair_place) && fielded[run])
            {
                khw_run_write(&seeded_low, &seeded_high, field_first[run], field_first[run] + field_bits[run] - 1u,
                              WIDE_LOW_REGISTER);
            }
            else if (!offset_written && (place[run] == frame_place_number(frame)))
            {
                khw_run_write(&seeded_low, &seeded_high, first[run], last[run],
                              (frame == (unsigned int)FRAME_LOAD) ? WIDE_LOAD_WORD : 0ULL);
                offset_written = 1;
            }
        }
        *low = seeded_low;
        *high = seeded_high;
        *relation = s_wide[at];
        return 1;
    }
    return 0;
}

// `low` and `high`, stalled the longest, with the yield bit after the stall clear. That is the only schedule with which
// the gate lets through an instruction that no form encodes, and that the reader of the vendor takes. The call reads
// the stall field once, as the .ksc of the part gives it
void khw_frame_stalled(unsigned long long *low, unsigned long long *high)
{
    static int s_read = 0;
    static int s_given = 0;
    static unsigned int s_first = 0u;
    static unsigned int s_bits = 0u;
    if (s_read == 0)
    {
        s_given = khw_field_read("stall", &s_first, &s_bits);
        s_read = 1;
    }
    if (s_given == 0)
    {
        return;
    }
    khw_run_write(low, high, s_first, s_first + s_bits - 1u, (1ULL << s_bits) - 1ULL);
    khw_run_write(low, high, s_first + s_bits, s_first + s_bits, 0ULL);
}
