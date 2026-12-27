// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// frame_variants.c: the variants of the places of a kernel (frame_variants.h)
#include "frame_variants.h"
#include "../../../../../../includes/platform/platform.h"
#include "forms_chosen.h"
#include "frame_read.h"
#include "memoria_operor/memoria_operor.h"
#include "part_fields.h"
#include "runs_cases.h"

// what the call sets every variant of a place from. It has the fields that the .ksc of the part names: the guard, and
// the immediate that the operand of the constant bank lies in. Then the register of the record, and the immediates that
// the kept places hold, none of them 0
typedef struct
{
    int guarded;
    unsigned int guard_first;
    unsigned int guard_bits;
    unsigned long long every_predicate;
    int immediate;
    unsigned int immediate_first;
    unsigned int immediate_bits;
    unsigned int record;
    unsigned long long known_immediate[KHW_FRAME_IMMEDIATES];
    unsigned int known_immediates;
} KhwFrameFields;

// the variants of the place `place`, which holds `low` and `high`, added to `variants`:
//
// - the place as it is
// - with the field that holds each operand run of the own form of the probe place, `probed_form`, set to the register
//   that the kernel stores. The field of the first word of the relation goes to the register of the record.
// - with its guard at every predicate, where it holds another one
//
// Where the place belongs to the opening (`opening` not 0), each of those comes again in two more forms. One has the
// field that the .ksc names `immediate` set to 0, the first word of the constant bank, where the block size of the
// launch is. Thus a place that reads the bank writes it to the register that the record reads. The other has that
// field set to each immediate that a kept place holds. Thus a place that reads the bank reads what a kept place reads
// there, with the count that the launch passes the kernel among it.
//
// The places of the opening are the ones that read the bank of the launch, and the kernel runs without them. A kept
// place with its immediate at 0 writes a register that a place after the probe place reads, a number or an address.
// The part then faults on the address
static void khw_place_varied(const KhwAnswered *probed_form, const KhwFrameFields *fields, unsigned long long low,
                             unsigned long long high, unsigned int place, int opening, KhwVariant *variants,
                             unsigned int *count)
{
    const unsigned int first = *count;
    khw_variant_added(variants, count, low, high, place);
    for (unsigned int run = 0u; run < probed_form->runs; run += 1u)
    {
        const int first_word = (probed_form->place[run] == 0u);
        unsigned int field_first = 0u;
        unsigned int field_bits = 0u;
        char field[64];
        if ((probed_form->place[run] == KHW_PLACE_NONE) || (first_word && (fields->record == KHW_FIXED_NONE)) ||
            !khw_field_covering(probed_form->first[run], probed_form->last[run], field, EMBED_SIZEOF(field),
                                &field_first, &field_bits))
        {
            continue;
        }
        unsigned long long set_low = low;
        unsigned long long set_high = high;
        khw_run_write(&set_low, &set_high, field_first, field_first + field_bits - 1u,
                      first_word ? fields->record : KHW_SECOND_REGISTER);
        khw_variant_added(variants, count, set_low, set_high, place);
    }
    if (fields->guarded && (khw_run_read(low, high, fields->guard_first,
                                         fields->guard_first + fields->guard_bits - 1u) != fields->every_predicate))
    {
        unsigned long long set_low = low;
        unsigned long long set_high = high;
        khw_run_write(&set_low, &set_high, fields->guard_first, fields->guard_first + fields->guard_bits - 1u,
                      fields->every_predicate);
        khw_variant_added(variants, count, set_low, set_high, place);
    }
    const unsigned int last = *count;
    const unsigned int immediate_last = fields->immediate_first + fields->immediate_bits - 1u;
    for (unsigned int at = first; (opening != 0) && fields->immediate && (at < last); at += 1u)
    {
        const unsigned long long is =
            khw_run_read(variants[at].low, variants[at].high, fields->immediate_first, immediate_last);
        // 0 first, then each immediate a retained place contains; a variant that contains one already is that variant
        for (unsigned int each = 0u; (is != 0ULL) && (each <= fields->known_immediates); each += 1u)
        {
            const unsigned long long set = (each == 0u) ? 0ULL : fields->known_immediate[each - 1u];
            if (set == is)
            {
                continue;
            }
            unsigned long long set_low = variants[at].low;
            unsigned long long set_high = variants[at].high;
            khw_run_write(&set_low, &set_high, fields->immediate_first, immediate_last, set);
            khw_variant_added(variants, count, set_low, set_high, place);
        }
    }
}

// the immediates that the kept places hold, read from the field that the .ksc names `immediate` into `fields`. Each is
// not 0, and apart from those before it. The call does not read the place where a question goes, or the unreached
// places. At max KHW_FRAME_IMMEDIATES
static void khw_known_immediates_read(const KhwFrameVariantsCfg *args, KhwFrameFields *fields)
{
    fields->known_immediates = 0u;
    for (unsigned int place = 0u; fields->immediate && (place < args->kernel_places); place += 1u)
    {
        const unsigned long long low =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &args->kernel_text[place * KHW_INSTRUCTION],
                       .width = MMGR_ENDIAN_64);
        const unsigned long long high =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &args->kernel_text[place * KHW_INSTRUCTION] + 8u,
                       .width = MMGR_ENDIAN_64);
        const unsigned long long value_read =
            khw_run_read(low, high, fields->immediate_first, fields->immediate_first + fields->immediate_bits - 1u);
        int known = (value_read == 0ULL) || (place == args->probe_place) ||
                    ((low == args->unreached_low) && (high == args->unreached_high));
        for (unsigned int at = 0u; at < fields->known_immediates; at += 1u)
        {
            known = known || (fields->known_immediate[at] == value_read);
        }
        if (!known && (fields->known_immediates < KHW_FRAME_IMMEDIATES))
        {
            fields->known_immediate[fields->known_immediates] = value_read;
            fields->known_immediates += 1u;
        }
    }
}

// The variants of `variants` from `first` to `last`, read from the carried round at their places in `pooled_at`, into
// `read`. Each variant that answers a frame relation goes into `read`, in its order. The call does not read a variant
// of the place `retained_place`, or one that the round did not take. It does not read a variant that the working set
// holds already. It reads the other variants of the place, each an encoding of its own. The return is the count read
unsigned int khw_frame_variants_read(const KhwFrameVariantsCfg *args, const RunQuestion *pool, unsigned int first,
                                     unsigned int last, const KhwVariant *variants, const unsigned int *pooled_at,
                                     unsigned int retained_place, KhwFrameRead *read)
{
    unsigned int count = 0u;
    for (unsigned int at = first; (at < last) && (count < KHW_FRAME_ROUND_QUESTIONS); at += 1u)
    {
        if ((variants[at].place == retained_place) || (pooled_at[at] >= SCHEDULER_ROUND_MAX) ||
            khw_form_among(args->named_read, args->names, variants[at].low, variants[at].high))
        {
            continue;
        }
        KhwFrameRead *const entry = &read[count];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &entry->form, .bytes = EMBED_SIZEOF(entry->form), .val = 0);
        entry->form.low = variants[at].low;
        entry->form.high = variants[at].high;
        if (!khw_frame_of(&pool[pooled_at[at]], &entry->form))
        {
            continue;
        }
        entry->variant = at;
        count += 1u;
    }
    return count;
}

unsigned int khw_frame_variants_listed(const KhwFrameVariantsCfg *args, KhwVariant *variants)
{
    unsigned int count = 0u;
    KhwFrameFields fields;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &fields, .bytes = EMBED_SIZEOF(fields), .val = 0);
    fields.guarded = khw_field_read("guard", &fields.guard_first, &fields.guard_bits);
    fields.every_predicate = fields.guarded ? ((1ULL << fields.guard_bits) - 1ULL) : 0ULL;
    fields.immediate = khw_field_read("immediate", &fields.immediate_first, &fields.immediate_bits);
    fields.record = khw_fixed_register("record");
    khw_known_immediates_read(args, &fields);
    for (unsigned int place = 0u; place < args->kernel_places; place += 1u)
    {
        const unsigned long long low =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &args->kernel_text[place * KHW_INSTRUCTION],
                       .width = MMGR_ENDIAN_64);
        const unsigned long long high =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &args->kernel_text[place * KHW_INSTRUCTION] + 8u,
                       .width = MMGR_ENDIAN_64);
        if ((place == args->probe_place) || ((low == args->unreached_low) && (high == args->unreached_high)))
        {
            continue;
        }
        khw_place_varied(args->probed_read, &fields, low, high, place, 0, variants, &count);
    }
    for (unsigned int place = 0u; place < args->opening_places; place += 1u)
    {
        const unsigned long long low =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &args->opening_text[place * KHW_INSTRUCTION],
                       .width = MMGR_ENDIAN_64);
        const unsigned long long high =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &args->opening_text[place * KHW_INSTRUCTION] + 8u,
                       .width = MMGR_ENDIAN_64);
        khw_place_varied(args->probed_read, &fields, low, high, args->kernel_places + place, 1, variants, &count);
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the frame round: ");
        mmgr_line_decimal(output_line, count, 1u);
        mmgr_line_put(output_line, " variants of ");
        mmgr_line_decimal(output_line, args->kernel_places, 1u);
        mmgr_line_put(output_line, " retained places and ");
        mmgr_line_decimal(output_line, args->opening_places, 1u);
        mmgr_line_put(output_line, " opening ones, the probe place at ");
        mmgr_line_decimal(output_line, args->probe_place, 1u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return count;
}
