// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// form_fields.c: the settings of the runs of a form, and its register and address fields. No call here asks a question
// or keeps state. The contracts are in khw_learn_internal.h and form_fields.h
#include "form_fields.h"
#include "../../../../../../includes/file_defs/khw/khw_write/khw_write.h"
#include "../../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "frames_wide.h"
#include "lines_written.h"
#include "part_fields.h"

int khw_run_immediate(const KhwAnswered *form, unsigned int run)
{
    char field[64] = "";
    unsigned int first = 0u;
    unsigned int bits = 0u;
    return khw_field_covering(form->first[run], form->last[run], field, EMBED_SIZEOF(field), &first, &bits) &&
           (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = field, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "immediate", .ci = EMBED_FALSE));
}

// The settings of the second stage for `run` of the wide frame form `form`, into `settings`. A run inside the immediate
// field takes its own value and the value WIDE_OFFSET_STEP past it. Thus each 64-bit access stays at an address that
// is a multiple of 8. A run that is a whole register field of khw_register_fields takes the low register of the pair
// and the zero register that the .ksc names. Every other run takes no setting, as the guard, the bit that negates it,
// and a bit of a field that holds no register. The return is the count, or 0 where the .ksc names no zero register
static unsigned int khw_wide_frame_settings(const KhwAnswered *form, unsigned int run, unsigned int *settings)
{
    if (khw_run_immediate(form, run))
    {
        // the run lies inside the immediate field of 32 bits. Thus its value fits in an unsigned int
        const unsigned int seeded =
            (unsigned int)khw_run_read(form->low, form->high, form->first[run], form->last[run]);
        settings[0] = seeded;
        settings[1] = seeded + WIDE_OFFSET_STEP;
        return 2u;
    }
    unsigned int first[KHW_RUNS];
    unsigned int bits[KHW_RUNS];
    const unsigned int fields = khw_register_fields(form, first, bits);
    int whole = 0;
    for (unsigned int field = 0u; field < fields; field += 1u)
    {
        whole = whole || ((form->first[run] == first[field]) && (form->last[run] == (first[field] + bits[field] - 1u)));
    }
    if (!whole)
    {
        return 0u;
    }
    const unsigned int zero = khw_fixed_register("zero");
    settings[0] = WIDE_LOW_REGISTER;
    settings[1] = zero;
    return (zero != KHW_FIXED_NONE) ? 2u : 0u;
}

// The settings that the call probes `run` of `form` with in `stage` of the register pass, into `settings`, which has
// room for KHW_SETTINGS. The return is the count, or 0 where the stage queries the run with nothing.
//
// The register fields of a ladder form take two settings in the first stage alone. They are the registers that the
// kernel leaves the words of the case in, and `run` names none of the fields. The register fields of a wide form take
// three settings in the first stage alone, and `run` names none of them.
//
// The runs of a frame form first take the index and record registers that the .ksc of the part names. Both hold
// addresses, so that the call reads no run as an address through a register that holds none. Then, with the address
// runs apart, a run inside the field that the .ksc names `immediate` takes 0 and KHW_OFFSET_WORD. Every other run takes
// 0 and the register that the kernel stores.
//
// A wide frame form takes its address from the kept form (khw_wide_address_read), and queries nothing in the first
// stage. In the second stage, each run apart from the address takes the settings of khw_wide_frame_settings
unsigned int khw_run_settings(const KhwAnswered *form, unsigned int stage, unsigned int run, unsigned int *settings)
{
    // a qualifier run is no operand, and the call queries no setting of it
    if ((run < form->runs) && (form->type[run] == KHW_TYPE_QUALIFIER))
    {
        return 0u;
    }
    if (khw_form_is_wide_frame(form))
    {
        return ((stage == 0u) || (form->type[run] == KHW_TYPE_ADDRESS)) ? 0u
                                                                        : khw_wide_frame_settings(form, run, settings);
    }
    // The register fields of a wide form take the two registers of the pair and the zero register, in the first stage
    // alone. The part refuses the high register in a field that holds a pair, and the zero register answers there. A
    // wide form queries nothing where the .ksc names no zero register
    if (khw_form_is_wide(form))
    {
        const unsigned int zero = khw_fixed_register("zero");
        settings[0] = WIDE_LOW_REGISTER;
        settings[1] = WIDE_HIGH_REGISTER;
        settings[2] = zero;
        return ((stage == 0u) && (zero != KHW_FIXED_NONE)) ? 3u : 0u;
    }
    // the call reads the runs of a predicate form from its own encoding, and queries no setting
    if ((form->frame == (unsigned int)FRAME_RELATION_COUNT) && ladder_predicate(form->anchor))
    {
        return 0u;
    }
    if (form->frame == (unsigned int)FRAME_RELATION_COUNT)
    {
        settings[0] = KHW_FIRST_REGISTER;
        settings[1] = KHW_SECOND_REGISTER;
        return (stage == 0u) ? 2u : 0u;
    }
    if ((stage == 0u) || (form->type[run] == KHW_TYPE_ADDRESS))
    {
        return 0u;
    }
    const int immediate = khw_run_immediate(form, run);
    settings[0] = KHW_FIRST_REGISTER;
    settings[1] = immediate ? KHW_OFFSET_WORD : KHW_SECOND_REGISTER;
    return 2u;
}

unsigned int khw_register_fields(const KhwAnswered *form, unsigned int *first, unsigned int *bits)
{
    unsigned int listed_first[KHW_FIELDS];
    unsigned int listed_bits[KHW_FIELDS];
    const unsigned int listed = khw_fields_listed(listed_first, listed_bits, KHW_FIELDS);
    const unsigned int register_bits = khw_part_register_bits();
    const unsigned int zero = khw_fixed_register("zero");
    const int wide = khw_form_is_wide(form);
    const unsigned long long low_register = wide ? WIDE_LOW_REGISTER : KHW_FIRST_REGISTER;
    const unsigned long long high_register = wide ? WIDE_HIGH_REGISTER : KHW_SECOND_REGISTER;
    unsigned int count = 0u;
    for (unsigned int field = 0u; (register_bits != 0u) && (field < listed); field += 1u)
    {
        const unsigned int field_last = listed_first[field] + listed_bits[field] - 1u;
        const unsigned long long held = khw_run_read(form->low, form->high, listed_first[field], field_last);
        int holds_run = 0;
        for (unsigned int run = 0u; run < form->runs; run += 1u)
        {
            holds_run = holds_run || ((form->first[run] >= listed_first[field]) && (form->last[run] <= field_last));
        }
        int found = 0;
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            found = found || (first[at] == listed_first[field]);
        }
        const int registered = (held == low_register) || (held == high_register) ||
                               ((zero != KHW_FIXED_NONE) && (held == (unsigned long long)zero));
        if ((listed_bits[field] == register_bits) && holds_run && registered && !found && (count < KHW_RUNS))
        {
            first[count] = listed_first[field];
            bits[count] = listed_bits[field];
            count += 1u;
        }
    }
    return count;
}

int khw_form_free_held(const KhwAnswered *form)
{
    if ((form->frame != (unsigned int)FRAME_RELATION_COUNT) || !ladder_predicate(form->anchor))
    {
        return 0;
    }
    unsigned int first[KHW_FIELDS];
    unsigned int bits[KHW_FIELDS];
    const unsigned int fields = khw_fields_listed(first, bits, KHW_FIELDS);
    const unsigned int register_bits = khw_part_register_bits();
    int held = 0;
    for (unsigned int field = 0u; (register_bits != 0u) && (field < fields); field += 1u)
    {
        held = held ||
               ((bits[field] == register_bits) && (khw_run_read(form->low, form->high, first[field],
                                                                first[field] + bits[field] - 1u) == KHW_FREE_REGISTER));
    }
    return held;
}

int khw_wide_address_read(KhwAnswered *form)
{
    unsigned long long kept_low = 0ULL;
    unsigned long long kept_high = 0ULL;
    unsigned int first[KHW_RUNS];
    unsigned int last[KHW_RUNS];
    unsigned int place[KHW_RUNS];
    unsigned int type[KHW_RUNS];
    const unsigned int runs = khw_form_is_wide_frame(form)
                                  ? khw_wide_frame_kept(form->wide, &kept_low, &kept_high, first, last, place, type)
                                  : 0u;
    for (unsigned int run = 0u; run < runs; run += 1u)
    {
        if (type[run] != KHW_TYPE_ADDRESS)
        {
            continue;
        }
        char field[64];
        unsigned int field_first = 0u;
        unsigned int field_bits = 0u;
        const int fielded =
            khw_field_covering(first[run], last[run], field, EMBED_SIZEOF(field), &field_first, &field_bits);
        khw_field_placed(form, fielded ? field_first : first[run],
                         fielded ? (field_first + field_bits - 1u) : last[run], wide_frame_place_address(form->wide),
                         KHW_TYPE_ADDRESS);
        return 1;
    }
    return 0;
}

int khw_frame_address_listed(KhwAnswered *form, unsigned int first, unsigned int bits)
{
    if (((form->frame != (unsigned int)FRAME_LOAD) && (form->frame != (unsigned int)FRAME_STORE)) || (bits == 0u) ||
        khw_frame_addressed(form))
    {
        return 0;
    }
    const unsigned int last = first + bits - 1u;
    char field[64];
    unsigned int field_first = 0u;
    unsigned int field_bits = 0u;
    const int fielded = khw_field_covering(first, last, field, EMBED_SIZEOF(field), &field_first, &field_bits);
    khw_field_placed(form, fielded ? field_first : first, fielded ? (field_first + field_bits - 1u) : last,
                     frame_place_address(form->frame), KHW_TYPE_ADDRESS);
    return 1;
}

int khw_wide_frame_fields_read(KhwAnswered *form)
{
    unsigned int first[KHW_RUNS];
    unsigned int bits[KHW_RUNS];
    const unsigned int fields = khw_form_is_wide_frame(form) ? khw_register_fields(form, first, bits) : 0u;
    for (unsigned int field = 0u; field < fields; field += 1u)
    {
        khw_field_placed(form, first[field], first[field] + bits[field] - 1u, KHW_PLACE_NONE, KHW_TYPE_REGISTER);
    }
    return khw_form_is_wide_frame(form);
}

unsigned int khw_frame_fields_read(KhwAnswered *form)
{
    unsigned int first[KHW_RUNS];
    unsigned int bits[KHW_RUNS];
    const int framed = (form->frame != (unsigned int)FRAME_RELATION_COUNT);
    const unsigned int fields = framed ? khw_register_fields(form, first, bits) : 0u;
    unsigned int whole = 0u;
    for (unsigned int field = 0u; field < fields; field += 1u)
    {
        const unsigned int last = first[field] + bits[field] - 1u;
        // a field keeps its runs where one of them is no register run, as the address that the first stage read
        int registers = 1;
        for (unsigned int run = 0u; run < form->runs; run += 1u)
        {
            const int inside = (form->first[run] >= first[field]) && (form->last[run] <= last);
            registers = registers && !(inside && (form->type[run] != KHW_TYPE_REGISTER));
        }
        if (registers)
        {
            khw_field_placed(form, first[field], last, KHW_PLACE_NONE, KHW_TYPE_REGISTER);
            whole += 1u;
        }
    }
    return whole;
}

void khw_register_runs_whole(KhwAnswered *form)
{
    unsigned int first[KHW_RUNS];
    unsigned int bits[KHW_RUNS];
    const unsigned int fields = khw_register_fields(form, first, bits);
    for (unsigned int field = 0u; field < fields; field += 1u)
    {
        const unsigned int last = first[field] + bits[field] - 1u;
        unsigned int place = KHW_PLACE_NONE;
        int placed = 0;
        for (unsigned int run = 0u; run < form->runs; run += 1u)
        {
            const int inside = (form->first[run] >= first[field]) && (form->last[run] <= last) &&
                               (form->type[run] == KHW_TYPE_REGISTER) && (form->place[run] != KHW_PLACE_NONE);
            place = (inside && !placed) ? form->place[run] : place;
            placed = placed || inside;
        }
        if (placed)
        {
            khw_field_placed(form, first[field], last, place, KHW_TYPE_REGISTER);
        }
    }
}

// The fields come each once, KHW_RUNS at max. The call finds the narrowest field that covers each operand run
unsigned int khw_probe_fields(const KhwAnswered *probed_form, unsigned int *first, unsigned int *bits)
{
    unsigned int count = 0u;
    if ((probed_form == EMBED_NULL) || (khw_fixed_register("index") == KHW_FIXED_NONE) ||
        (khw_fixed_register("record") == KHW_FIXED_NONE))
    {
        return 0u;
    }
    for (unsigned int run = 0u; run < probed_form->runs; run += 1u)
    {
        char field[64];
        unsigned int field_first = 0u;
        unsigned int field_bits = 0u;
        if ((probed_form->place[run] == KHW_PLACE_NONE) ||
            !khw_field_covering(probed_form->first[run], probed_form->last[run], field, EMBED_SIZEOF(field),
                                &field_first, &field_bits))
        {
            continue;
        }
        int found = 0;
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            found = found || (first[at] == field_first);
        }
        if (!found && (count < KHW_RUNS))
        {
            first[count] = field_first;
            bits[count] = field_bits;
            count += 1u;
        }
    }
    return count;
}

// The turns show only the bits whose turn the reader of the vendor lets through. Thus the run of the special register
// can end before its field does
void khw_special_register_whole(KhwAnswered *form)
{
    if ((form->frame != (unsigned int)FRAME_LANE) && (form->frame != (unsigned int)FRAME_BLOCK))
    {
        return;
    }
    const unsigned int register_bits = khw_part_register_bits();
    const KhwAnswered read = *form;
    for (unsigned int run = 0u; run < read.runs; run += 1u)
    {
        char field[64];
        unsigned int first = 0u;
        unsigned int bits = 0u;
        if ((read.type[run] == KHW_TYPE_REGISTER) && (read.place[run] == KHW_PLACE_NONE) &&
            khw_field_covering(read.first[run], read.last[run], field, EMBED_SIZEOF(field), &first, &bits) &&
            (bits == register_bits))
        {
            khw_field_placed(form, first, first + bits - 1u, KHW_PLACE_NONE, KHW_TYPE_REGISTER);
        }
    }
}
