// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// relation_registers.c: the relation: the fields queried
#include "../../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "khw_learn_internal.h"

// the aligned offset of the second word of a record. A load and a store answer it apart, and a number answers as
// itself
#define KHW_OFFSET_WORD 4u

// 1 where the run `run` of `form` lies inside the field that the .ksc of the part names `immediate`
static int khw_run_immediate(const KhwAnswered *form, unsigned int run)
{
    char field[64] = "";
    unsigned int first = 0u;
    unsigned int bits = 0u;
    return khw_field_covering(form->first[run], form->last[run], field, sizeof(field), &first, &bits) &&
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

// the probe place's own form: the classified ladder form whose encoding the kernel's probe place contains, or NULL
// where none is yet
static const KhwAnswered *khw_probe_form(void)
{
    const unsigned long long low =
        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &s_kernel_text[s_probe_place * KHW_INSTRUCTION],
                   .width = MMGR_ENDIAN_64);
    const unsigned long long high =
        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &s_kernel_text[s_probe_place * KHW_INSTRUCTION] + 8u,
                   .width = MMGR_ENDIAN_64);
    for (unsigned int at = 0u; at < s_names; at += 1u)
    {
        const KhwAnswered *const form = &s_named[at];
        if ((form->phase == KHW_PHASE_CLASSIFIED) && (form->runs != 0u) && (form->low == low) && (form->high == high) &&
            (form->frame == (unsigned int)FRAME_RELATION_COUNT))
        {
            return form;
        }
    }
    return NULL;
}

// The fields of the instruction word, as the .ksc of the part gives them, that hold the operand runs of the probe-place
// form. They are the register fields where the call looks for the address of a frame form, each once, into `first` and
// `bits`, KHW_RUNS of each. The return is the count. It is 0 where the probe-place form has no class yet, or the .ksc
// names no index or record register to probe with
unsigned int khw_probe_fields(unsigned int *first, unsigned int *bits)
{
    const KhwAnswered *const probed_form = khw_probe_form();
    unsigned int count = 0u;
    if ((probed_form == NULL) || (khw_fixed_register("index") == KHW_FIXED_NONE) ||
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
            !khw_field_covering(probed_form->first[run], probed_form->last[run], field, sizeof(field), &field_first,
                                &field_bits))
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

// The register fields of a ladder form, read from the carried round. Its questions are at `at` in s_pool and after, two
// for each field of khw_register_fields. The field goes whole to the first register, then to the second. The call
// reads each at the case of the stage. The call keeps a field that carries a register of an operand. For such a field,
// the part answered its two register questions as two different words with one answer, in one case.
//
// A field can answer one as the form writes its result, and another as the form reads a word. Its place comes from
// which of the two it is. A run of the turns in no register field leaves the form, as the guard, the bit that negates
// it and a flag. The return is the operand fields kept, each with its place in the tuple of the relation, and the phase
// becomes classified
void khw_ladder_registers_read(KhwAnswered *ladder_form, unsigned int at, const KhwStaged *stage)
{
    unsigned int field_first[KHW_RUNS];
    unsigned int field_bits[KHW_RUNS];
    const unsigned int fields = khw_register_fields(ladder_form, field_first, field_bits);
    const KhwCandidate form = {ladder_form->anchor, ladder_form->swapped, ladder_form->signed_read};
    const unsigned int first_twice[2] = {stage->word[0][0], stage->word[0][0]};
    const unsigned int second_twice[2] = {stage->word[0][1], stage->word[0][1]};
    const unsigned long long answer = khw_candidate_answer(&form, stage->word[0]);
    const unsigned long long first_twice_answer = khw_candidate_answer(&form, first_twice);
    const unsigned long long second_twice_answer = khw_candidate_answer(&form, second_twice);
    ladder_form->runs = 0u;
    for (unsigned int field = 0u; field < fields; field += 1u)
    {
        const RunQuestion *const first_question = &s_pool[at + (2u * field)];
        const RunQuestion *const second_question = &s_pool[at + (2u * field) + 1u];
        const int first_answered = (first_question->outcome == RUN_ANSWERED);
        const int second_answered = (second_question->outcome == RUN_ANSWERED);
        const unsigned long long first_answer = first_question->answered[stage->read_at];
        const unsigned long long second_answer = second_question->answered[stage->read_at];
        if (first_answered && second_answered && (first_answer != second_answer) && (ladder_form->runs < KHW_RUNS))
        {
            unsigned int place = KHW_PLACE_NONE;
            // the run that leaves the answer at the word that the own register of the kernel still holds wrote
            // nothing. That is where this form writes its result, the place of the answer, past the words
            if ((first_answer == (unsigned long long)stage->word[0][1]) ||
                (second_answer == (unsigned long long)stage->word[0][1]))
            {
                place = s_ladder_words[ladder_form->anchor];
            }
            // a run that answers the case at the first register, and the second word twice at the second, reads the
            // first word from the host. The reverse is also true. The host put the words of the relation swapped where
            // the form reads them so
            else if ((first_answer == answer) && (second_answer == second_twice_answer))
            {
                place = (ladder_form->swapped != 0) ? 1u : 0u;
            }
            else if ((second_answer == answer) && (first_answer == first_twice_answer))
            {
                place = (ladder_form->swapped != 0) ? 0u : 1u;
            }
            ladder_form->first[ladder_form->runs] = field_first[field];
            ladder_form->last[ladder_form->runs] = field_first[field] + field_bits[field] - 1u;
            ladder_form->place[ladder_form->runs] = place;
            ladder_form->type[ladder_form->runs] = KHW_TYPE_REGISTER;
            ladder_form->runs += 1u;
        }
    }
    ladder_form->phase = KHW_PHASE_CLASSIFIED;
}

unsigned int khw_register_fields(const KhwAnswered *form, unsigned int *first, unsigned int *bits)
{
    unsigned int listed_first[KHW_FIELDS];
    unsigned int listed_bits[KHW_FIELDS];
    const unsigned int listed = khw_fields_listed(listed_first, listed_bits, KHW_FIELDS);
    const unsigned int register_bits = khw_register_bits(s_ksc_path);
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

// The register fields of a wide form, read from the carried round. Its questions are at `at` in s_pool and after,
// three for each field of khw_register_fields. The field goes whole to the low register of the pair, to the high
// register, then to the zero register. The call reads each in the low word at the case of the stage. The call keeps a
// field where two of its questions answer apart. Its place comes from what they answer:
//
// - The answer at the low register, and the answer where a source reads the second word twice at the high register.
//   It is the place of the first word.
// - The answer where a source reads the first word twice at the low register, and the answer at the high register. It
//   is the place of the second word.
// - The answer at the low register, and the first word at the zero register. The form writes nothing, and the low
//   register keeps the first word. It is the place of the answer.
// - The answer at the low register for `product_add`. It is the pair that the form adds.
//
// Any other field that answers apart is an operand with no place. A run of the turns in no register field leaves the
// form. The phase becomes classified, or void where a place of the tuple holds no field
void khw_wide_registers_read(KhwAnswered *wide_form, unsigned int at, const KhwStaged *stage)
{
    unsigned int field_first[KHW_RUNS];
    unsigned int field_bits[KHW_RUNS];
    unsigned int settings[KHW_SETTINGS];
    const unsigned int fields = khw_register_fields(wide_form, field_first, field_bits);
    const unsigned int probes = khw_run_settings(wide_form, 0u, 0u, settings);
    const unsigned int relation = wide_form->wide;
    const unsigned long long expected = stage->expected;
    const unsigned long long nothing = (unsigned long long)stage->word[0][0];
    unsigned long long first_twice = 0ULL;
    unsigned long long second_twice = 0ULL;
    (void)wide_read_as(relation, stage->word[0], stage->word[0][1], stage->word[0][1], &first_twice);
    (void)wide_read_as(relation, stage->word[0], stage->word[0][0], stage->word[0][0], &second_twice);
    const unsigned long long first_read = (unsigned long long)wide_half(first_twice, WIDE_LOW);
    const unsigned long long second_read = (unsigned long long)wide_half(second_twice, WIDE_LOW);
    wide_form->runs = 0u;
    for (unsigned int field = 0u; (probes == 3u) && (field < fields); field += 1u)
    {
        const RunQuestion *const low_question = &s_pool[at + (probes * field)];
        const RunQuestion *const high_question = &s_pool[at + (probes * field) + 1u];
        const RunQuestion *const zero_question = &s_pool[at + (probes * field) + 2u];
        const int by_low_read = (low_question->outcome == RUN_ANSWERED);
        const int by_high_read = (high_question->outcome == RUN_ANSWERED);
        const int by_zero_read = (zero_question->outcome == RUN_ANSWERED);
        const unsigned long long by_low = low_question->answered[stage->read_at];
        const unsigned long long by_high = high_question->answered[stage->read_at];
        const unsigned long long by_zero = zero_question->answered[stage->read_at];
        const int apart = (by_low_read && by_high_read && (by_low != by_high)) ||
                          (by_low_read && by_zero_read && (by_low != by_zero)) ||
                          (by_high_read && by_zero_read && (by_high != by_zero));
        if (!apart || (wide_form->runs == KHW_RUNS))
        {
            continue;
        }
        const int low_expected = by_low_read && (by_low == expected);
        const unsigned int place = (low_expected && by_high_read && (by_high == first_read)) ? WIDE_PLACE_FIRST
                                   : (by_low_read && by_high_read && (by_high == expected) && (by_low == second_read))
                                       ? WIDE_PLACE_SECOND
                                   : (low_expected && by_zero_read && (by_zero == nothing)) ? WIDE_PLACE_ANSWER
                                   : (low_expected && (relation == WIDE_PRODUCT_ADD))       ? WIDE_PLACE_ADDED
                                                                                            : KHW_PLACE_NONE;
        wide_form->first[wide_form->runs] = field_first[field];
        wide_form->last[wide_form->runs] = field_first[field] + field_bits[field] - 1u;
        wide_form->place[wide_form->runs] = place;
        wide_form->type[wide_form->runs] = KHW_TYPE_REGISTER;
        wide_form->runs += 1u;
    }
    wide_form->phase = khw_places_whole(wide_form->place, wide_form->runs, wide_last_place(relation))
                           ? KHW_PHASE_CLASSIFIED
                           : KHW_PHASE_VOID;
}

// The bits `first` to `last` of `form` as one run at the tuple place `place`, of the type `type`. The runs that the
// turns found inside those bits give way to it, and the runs keep the order of their first bits
static void khw_field_placed(KhwAnswered *form, unsigned int first, unsigned int last, unsigned int place,
                             unsigned int type)
{
    KhwAnswered copy = *form;
    copy.runs = 0u;
    int placed = 0;
    for (unsigned int run = 0u; run < form->runs; run += 1u)
    {
        if (!placed && (form->first[run] > first) && (copy.runs < KHW_RUNS))
        {
            copy.first[copy.runs] = first;
            copy.last[copy.runs] = last;
            copy.place[copy.runs] = place;
            copy.type[copy.runs] = type;
            copy.runs += 1u;
            placed = 1;
        }
        if (((form->first[run] >= first) && (form->last[run] <= last)) || (copy.runs == KHW_RUNS))
        {
            continue;
        }
        copy.first[copy.runs] = form->first[run];
        copy.last[copy.runs] = form->last[run];
        copy.place[copy.runs] = form->place[run];
        copy.type[copy.runs] = form->type[run];
        copy.runs += 1u;
    }
    if (!placed && (copy.runs < KHW_RUNS))
    {
        copy.first[copy.runs] = first;
        copy.last[copy.runs] = last;
        copy.place[copy.runs] = place;
        copy.type[copy.runs] = type;
        copy.runs += 1u;
    }
    *form = copy;
}

// The address of a frame form, read from the round of the first stage. There are two questions for each field of the
// form of the probe place (khw_probe_fields). The field goes whole to the index register, then to the record register,
// and the call reads each at the case of the stage.
//
// A field is the address where the two answer apart and one of them answers the relation. A load reads the word of the
// case through the index register, and the own word of the record through the record register. A store writes the
// record through the record register, and the case through the index register.
//
// The address of a load is a place of its tuple. The address of a store is an operand of the form with no place,
// because the record is where a store writes. The runs that the turns found inside such a field give way to one run,
// the field, marked as an address (khw_field_placed). Every other run stays for the second stage. The turns alone
// cannot find an address field, because each turned bit of it reads through a register that holds no address
void khw_frame_addresses_read(KhwAnswered *form, unsigned int at, const KhwStaged *stage)
{
    const unsigned long long expected = stage->expected;
    unsigned int first[KHW_RUNS];
    unsigned int bits[KHW_RUNS];
    const unsigned int fields = khw_probe_fields(first, bits);
    for (unsigned int field = 0u; field < fields; field += 1u)
    {
        const RunQuestion *const by_index = &s_pool[at + (2u * field)];
        const RunQuestion *const by_record = &s_pool[at + (2u * field) + 1u];
        const int answered = (by_index->outcome == RUN_ANSWERED) && (by_record->outcome == RUN_ANSWERED);
        const unsigned long long from_index = by_index->answered[stage->read_at];
        const unsigned long long from_record = by_record->answered[stage->read_at];
        if (!answered || (from_index == from_record) || ((from_index != expected) && (from_record != expected)))
        {
            continue;
        }
        khw_field_placed(form, first[field], first[field] + bits[field] - 1u, frame_place_address(form->frame),
                         KHW_TYPE_ADDRESS);
    }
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
        const int fielded = khw_field_covering(first[run], last[run], field, sizeof(field), &field_first, &field_bits);
        khw_field_placed(form, fielded ? field_first : first[run],
                         fielded ? (field_first + field_bits - 1u) : last[run], wide_frame_place_address(form->wide),
                         KHW_TYPE_ADDRESS);
        return 1;
    }
    return 0;
}

int khw_frame_addressed(const KhwAnswered *form)
{
    for (unsigned int run = 0u; run < form->runs; run += 1u)
    {
        if (form->type[run] == KHW_TYPE_ADDRESS)
        {
            return 1;
        }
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
    const int fielded = khw_field_covering(first, last, field, sizeof(field), &field_first, &field_bits);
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

// 1 where a run of `form` is at every place of the tuple of its relation, except the guard of exit. An exit with no
// guard holds no run. A frame form with no run at a place answered no relation that it holds a field of
static int khw_frame_whole(const KhwAnswered *form)
{
    const unsigned int places[4] = {frame_place_destination(form->frame), frame_place_address(form->frame),
                                    frame_place_number(form->frame), frame_place_register(form->frame)};
    for (unsigned int each = 0u; each < 4u; each += 1u)
    {
        int found = (places[each] == FRAME_PLACE_NONE);
        for (unsigned int run = 0u; (run < form->runs) && !found; run += 1u)
        {
            found = (form->place[run] == places[each]);
        }
        if (!found)
        {
            return 0;
        }
    }
    return 1;
}

// The register-runs of a frame form, read from the round of the second stage. The settings of each run
// (khw_run_settings) come in their order, and the call reads each at the case of the stage. The call keeps an address
// run as the first stage marked it. Where the probe place writes nothing, the answer is the second word of the case,
// `nothing`. The answer of the relation is `expected`. The call types each other run as follows:
//
// - A run inside the immediate field is a number where the relation is number and the answers are the settings.
// - A run inside the immediate field is the offset where the relation holds a number place and the two settings answer
//   apart. For a parameter, it is the offset of the operand of the constant bank.
// - Any other run is the destination where 0 leaves `nothing` and the register that the kernel stores answers the
//   relation.
// - Such a run is the guard where the relation is exit, or where the run lies inside the field that the .ksc names the
//   guard. P0 is false at the probe place, and PT is every lane. The guard of exit is a place of its tuple, and the
//   guard of each other relation is a predicate with no place.
// - A run is the register that a store stores where the relation is store and that register answers the relation.
// - A run is an operand with no place where the two settings answer apart. The call keeps its bits as the probe saw
//   them.
//
// The call keeps each run with its type. The phase becomes classified, or void where a place of the tuple holds no
// run
void khw_frame_registers_read(KhwAnswered *form, unsigned int at, const KhwStaged *stage)
{
    const unsigned int runs = form->runs;
    const unsigned long long nothing = (unsigned long long)stage->word[0][1];
    const unsigned long long expected = stage->expected;
    unsigned int first_at = at;
    KhwAnswered copy = *form;
    copy.runs = 0u;
    for (unsigned int run = 0u; run < runs; run += 1u)
    {
        unsigned int place = form->place[run];
        unsigned int type = form->type[run];
        unsigned int settings[KHW_SETTINGS];
        const unsigned int probes = khw_run_settings(form, 1u, run, settings);
        if (probes != 0u)
        {
            int answered[KHW_SETTINGS];
            unsigned long long answer[KHW_SETTINGS];
            for (unsigned int setting = 0u; setting < probes; setting += 1u)
            {
                const RunQuestion *const question = &s_pool[first_at + setting];
                answered[setting] = (question->outcome == RUN_ANSWERED);
                answer[setting] = question->answered[stage->read_at];
            }
            first_at += probes;
            const int both = answered[0] && answered[1]; // NOSONAR
            const int immediate = (settings[1] == KHW_OFFSET_WORD);
            place = KHW_PLACE_NONE;
            type = KHW_TYPE_REGISTER;
            if (immediate && (form->frame == FRAME_NUMBER) && both && (answer[0] == 0ULL) &&
                (answer[1] == KHW_OFFSET_WORD))
            {
                place = frame_place_number(form->frame);
                type = KHW_TYPE_IMMEDIATE;
            }
            else if (immediate && (form->frame != FRAME_NUMBER) &&
                     (frame_place_number(form->frame) != FRAME_PLACE_NONE) && both && (answer[0] != answer[1]))
            {
                // a parameter's place is the offset of the constant bank's operand it reads, the operand retained whole
                place = frame_place_number(form->frame);
                type = (form->frame == FRAME_PARAMETER) ? KHW_TYPE_CONSTANT : KHW_TYPE_IMMEDIATE;
            }
            else if (immediate && (form->frame == FRAME_DIM) && both && (answer[0] != answer[1]))
            {
                // the operand of the constant bank. Its offset, read from the bank, answers the block size at 0 and
                // the next word of the bank past it. It is a run that the form holds and that no parameter takes
                type = KHW_TYPE_CONSTANT;
            }
            else if (!immediate && both && (answer[0] == nothing) && (answer[1] == expected))
            {
                // a run inside the field that the .ksc names the guard also answers so. P0 is false at the probe place,
                // and PT is every lane. It is the guard: the place of exit where the relation is exit, and a predicate
                // with no place elsewhere. It is never the destination
                unsigned int guard_first = 0u;
                unsigned int guard_bits = 0u;
                const int in_guard = khw_field_read("guard", &guard_first, &guard_bits) &&
                                     (form->first[run] >= guard_first) &&
                                     (form->last[run] < (guard_first + guard_bits));
                place = (form->frame == FRAME_EXIT) ? frame_place_guard(form->frame)
                        : in_guard                  ? KHW_PLACE_NONE
                                                    : frame_place_destination(form->frame);
                type = ((form->frame == FRAME_EXIT) || in_guard) ? KHW_TYPE_PREDICATE : KHW_TYPE_REGISTER;
            }
            else if (!immediate && (form->frame == FRAME_STORE) && both && (answer[1] == expected) &&
                     (answer[0] != answer[1]))
            {
                place = frame_place_register(form->frame);
            }
            else if (immediate || !(both && (answer[0] != answer[1])))
            {
                continue;
            }
            // an operand with no place that reaches into the field that the .ksc names the guard is a predicate. The
            // vendor writes it before the operation, and writes the predicate of every lane as nothing. The bit past
            // the field marks a predicate that reads the other way
            unsigned int guard_first = 0u;
            unsigned int guard_bits = 0u;
            type = ((place == KHW_PLACE_NONE) && khw_field_read("guard", &guard_first, &guard_bits) &&
                    (form->first[run] <= (guard_first + guard_bits - 1u)) && (form->last[run] >= guard_first))
                       ? KHW_TYPE_PREDICATE
                       : type;
        }
        if (copy.runs < KHW_RUNS)
        {
            copy.first[copy.runs] = form->first[run];
            copy.last[copy.runs] = form->last[run];
            copy.place[copy.runs] = place;
            copy.type[copy.runs] = type;
            copy.runs += 1u;
        }
    }
    *form = copy;
    form->phase = khw_frame_whole(form) ? KHW_PHASE_CLASSIFIED : KHW_PHASE_VOID;
}

// 1 where a run of the wide frame form `form` is at every place of the tuple of its relation. The places are the
// address, the offset, the destination and the register, each where the relation has it
static int khw_wide_frame_whole(const KhwAnswered *form)
{
    const unsigned int places[4] = {wide_frame_place_address(form->wide), wide_frame_place_offset(form->wide),
                                    wide_frame_place_destination(form->wide), wide_frame_place_register(form->wide)};
    for (unsigned int each = 0u; each < 4u; each += 1u)
    {
        int found = (places[each] == WIDE_PLACE_NONE);
        for (unsigned int run = 0u; (run < form->runs) && !found; run += 1u)
        {
            found = (form->place[run] == places[each]);
        }
        if (!found)
        {
            return 0;
        }
    }
    return 1;
}

// The register-runs of a wide frame form, read from the round of the second stage. The settings of each run
// (khw_run_settings) come in their order, and the call reads each at the case of the stage. Each question answers the
// record of its own cases (khw_stage_expected). The call keeps the address run as khw_wide_address_read marked it, and
// drops a run whose two settings answer the same. It types each other run as follows:
//
// - A run inside the immediate field is the offset. For the parameter, it is the offset of the operand of the constant
//   bank.
// - A run inside the field that the .ksc names the guard is a predicate with no place.
// - A run is the pair where the low register of the pair answers the record and the zero register does not. That is
//   the register that the store stores, or the destination of the load and the parameter.
// - Any other run with settings is an operand with no place.
// - Any other run with no setting leaves the form, as a run of the turns in no register field leaves a wide form.
//
// The phase becomes classified, or void where a place of the tuple holds no run
void khw_wide_frame_registers_read(KhwAnswered *form, unsigned int at, const KhwStaged *stage)
{
    const unsigned int pair_place = (form->wide == (unsigned int)WIDE_STORE) ? wide_frame_place_register(form->wide)
                                                                             : wide_frame_place_destination(form->wide);
    unsigned int guard_first = 0u;
    unsigned int guard_bits = 0u;
    const int guarded = khw_field_read("guard", &guard_first, &guard_bits);
    unsigned int first_at = at;
    KhwAnswered copy = *form;
    copy.runs = 0u;
    for (unsigned int run = 0u; run < form->runs; run += 1u)
    {
        unsigned int place = form->place[run];
        unsigned int type = form->type[run];
        unsigned int settings[KHW_SETTINGS];
        const unsigned int probes = khw_run_settings(form, 1u, run, settings);
        const int in_guard =
            guarded && (form->first[run] >= guard_first) && (form->last[run] < (guard_first + guard_bits));
        if ((probes == 0u) && (type != KHW_TYPE_ADDRESS))
        {
            if (!in_guard)
            {
                continue;
            }
            place = KHW_PLACE_NONE;
            type = KHW_TYPE_PREDICATE;
        }
        if (probes != 0u)
        {
            const RunQuestion *const by_low = &s_pool[first_at];
            const RunQuestion *const by_zero = &s_pool[first_at + 1u];
            first_at += probes;
            const unsigned long long low_answer = by_low->answered[stage->read_at];
            const unsigned long long zero_answer = by_zero->answered[stage->read_at];
            if ((by_low->outcome != RUN_ANSWERED) || (by_zero->outcome != RUN_ANSWERED) || (low_answer == zero_answer))
            {
                continue;
            }
            const int paired = (low_answer == khw_stage_expected(stage, by_low)) &&
                               (zero_answer != khw_stage_expected(stage, by_zero));
            place = khw_run_immediate(form, run) ? wide_frame_place_offset(form->wide)
                    : (!in_guard && paired)      ? pair_place
                                                 : KHW_PLACE_NONE;
            type = khw_run_immediate(form, run)
                       ? ((form->wide == (unsigned int)WIDE_PARAMETER) ? KHW_TYPE_CONSTANT : KHW_TYPE_IMMEDIATE)
                   : in_guard ? KHW_TYPE_PREDICATE
                              : KHW_TYPE_REGISTER;
        }
        if (copy.runs < KHW_RUNS)
        {
            copy.first[copy.runs] = form->first[run];
            copy.last[copy.runs] = form->last[run];
            copy.place[copy.runs] = place;
            copy.type[copy.runs] = type;
            copy.runs += 1u;
        }
    }
    *form = copy;
    form->phase = khw_wide_frame_whole(form) ? KHW_PHASE_CLASSIFIED : KHW_PHASE_VOID;
}

// the register-runs of `form`, read from the round that `stage_number` carried, as the type of its relation reads them.
// For a ladder form, they come in the first stage. For a frame form, the addresses come in the first stage and the rest
// in the second
