// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// khw_write_forms.c: the forms: a form of the machine file's text listed, the vendor's run, and the forms read
#include "../../../platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "khw_write.h"
#include "memoria_operor/memoria_operor.h"

// the order of the texts `left` and `right`, each read to its terminator or to `cap`: below 0 where `left`
// comes first, 0 where they are the same, above 0 where `right` does
static inline int forms_text_order(const char *left, const char *right, size_t cap)
{
    const size_t left_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = left, .cap = cap);
    const size_t right_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = right, .cap = cap);
    const size_t shorter = (left_length < right_length) ? left_length : right_length;
    const size_t reach = (shorter < cap) ? (shorter + 1u) : cap;
    const size_t differs =
        EMBED_CALL(cellul.diff, CatenaFinitaCfg, .src = left, .cap = reach, .other = right, .ci = EMBED_FALSE);
    if (differs >= reach)
    {
        return 0;
    }
    // a byte of a text read as unsigned, and its order as a signed count
    return (int)(unsigned char)left[differs] - (int)(unsigned char)right[differs];
}

// the opening of a form line at `*at`, `<operation> <types> 0x<low> 0x<high>`, into its parts, each into its room.
// `*at` moves past it. The result is 1, or 0 where the text does not open so
static int khw_form_line_read(const char **at, char *operation, size_t operation_room, char *types, size_t types_room,
                              unsigned long long *low, unsigned long long *high)
{
    return line_word(at, operation, operation_room) && line_word(at, types, types_room) && line_number(at, 1, low) &&
           line_number(at, 1, high);
}

// 1 where the text of the machine file, `size` bytes at `bytes`, names the encoding `low` and `high` as one of its
// forms. That is a line `form <operation> <types> 0x<low> 0x<high> ...`. These are the forms that write a word of the
// web, and that the rank of it is among
int khw_form_listed(const unsigned char *bytes, unsigned long long size, unsigned long long low,
                    unsigned long long high)
{
    unsigned long long at = 0ULL;
    char line[512];
    while (line_read(bytes, size, &at, line, sizeof(line)))
    {
        char operation[64];
        char types[256];
        unsigned long long listed_low = 0ULL;
        unsigned long long listed_high = 0ULL;
        const char *opening = line + 5;
        if ((EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "form ", .ci = EMBED_FALSE)) &&
            khw_form_line_read(&opening, operation, sizeof(operation), types, sizeof(types), &listed_low,
                               &listed_high) &&
            (listed_low == low) && (listed_high == high))
        {
            return 1;
        }
    }
    return 0;
}

// 1 where the printed operand at place `operand` of the types `<type><mark>,...` at `types` is of the type `type`
static int forms_operand_typed(const char *types, unsigned int operand, const char *type)
{
    const char *at = types;
    for (unsigned int place = 0u; (place < operand) && (*at != '\0'); place += 1u)
    {
        at += EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = ",");
        at += (*at == ',') ? 1 : 0;
    }
    return (*at != '\0') && EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                       .other = type, .ci = EMBED_FALSE);
}

// 1 where the printed operand at place `operand` of the types at `types` is a predicate
static int forms_operand_predicate(const char *types, unsigned int operand)
{
    return forms_operand_typed(types, operand, "predicate");
}

// The runs `<operand>:<first>-<last>:<place>;...` at `text`, each into `operand`, `first`, `last`, `place` and `tied`.
// Each has room for KHW_RUNS. The place - is KHW_PLACE_NONE. The place ! is a tied run, with KHW_PLACE_NONE and
// `tied` 1. The return is the count, or 0 where a run does not read
static unsigned int forms_runs_read(const char *text, unsigned int *operand, unsigned int *first, unsigned int *last,
                                    unsigned int *place, unsigned int *tied)
{
    unsigned int runs = 0u;
    const char *at = text;
    while (*at != '\0')
    {
        const char *walk = at;
        int whole = (runs < KHW_RUNS) && line_unsigned(&walk, &operand[runs]) && (*walk == ':');
        walk += whole ? 1 : 0;
        whole = whole && line_unsigned(&walk, &first[runs]) && (*walk == '-');
        walk += whole ? 1 : 0;
        whole = whole && line_unsigned(&walk, &last[runs]) && (*walk == ':');
        walk += whole ? 1 : 0;
        place[runs] = KHW_PLACE_NONE;
        tied[runs] = (whole && (*walk == '!')) ? 1u : 0u;
        whole = whole && ((*walk == '-') || (*walk == '!') || line_unsigned(&walk, &place[runs]));
        if (!whole)
        {
            return 0;
        }
        runs += 1u;
        const size_t length =
            EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = ";");
        at += length + ((at[length] == ';') ? 1u : 0u);
    }
    return runs;
}

// The bits `first` to `last` of the instruction, `low` and then `high`, take the same bits of `from_low` and
// `from_high`. Each bit is a step of the copy, because a run can go from the low word into the high word
static void forms_bits_taken(unsigned long long *low, unsigned long long *high, unsigned long long from_low,
                             unsigned long long from_high, unsigned int first, unsigned int last)
{
    for (unsigned int bit = first; (bit <= last) && (bit < 128u); bit += 1u)
    {
        unsigned long long *const word = (bit < 64u) ? low : high;
        const unsigned long long from = (bit < 64u) ? from_low : from_high;
        const unsigned long long bit_mask = 1ULL << (bit & 63u);
        *word = (*word & ~bit_mask) | (from & bit_mask);
    }
}

// the bit `bit` of the instruction `low` and then `high`
static unsigned int forms_bit_read(unsigned long long low, unsigned long long high, unsigned int bit)
{
    return (unsigned int)((((bit < 64u) ? low : high) >> (bit & 63u)) & 1ULL);
}

// The seed `low` and `high` of a guarded read, with the predicates of a form of the machine file. The machine file is
// `size` bytes at `bytes`. The key is the first `key_bits` bits of the instruction, fewer than 64. The form is the
// first with the operation key of the seed whose runs tie a bit to the predicate that it combines. Where no such form
// has the key, the form is the first with the key.
//
// The form writes a predicate at the place of the answer. That place is the last place of its runs. The form also
// combines a predicate that has no place. A tied run is no predicate run.
//
// P0 goes into each predicate run at the place of the answer. The bits of the form go into the combined predicate.
// Where a tied run is the bit past the combined predicate, that bit takes the bit of the form. The call turns it once
// for each other tied run where the seed and the form differ. Thus the combined predicate leaves the comparison as it
// is, under the operation of the seed.
//
// Each other bit stays as the seed has it, because another run can turn the comparison. A predicate run with no place
// that is not the combined predicate is such a run. The place of the not bit goes into `not_place`, or KHW_NOT_NONE
// where the form has none. The result is 1, or 0 where no form has the key, and the seed stays as it was
int khw_predicates_listed(const unsigned char *bytes, unsigned long long size, unsigned int key_bits,
                          unsigned long long *low, unsigned long long *high, unsigned int *not_place)
{
    const unsigned long long key = (1ULL << key_bits) - 1ULL;
    *not_place = KHW_NOT_NONE;
    for (unsigned int pass = 0u; pass < 2u; pass += 1u)
    {
        // the first pass takes only a form with a tied bit, and the second takes any form
        const unsigned int want_tied = 1u - pass;
        unsigned long long at = 0ULL;
        char line[512];
        while (line_read(bytes, size, &at, line, sizeof(line)))
        {
            char operation[64];
            char types[256];
            char runs[KHW_RUNS * 16u];
            unsigned long long listed_low = 0ULL;
            unsigned long long listed_high = 0ULL;
            const char *opening = line + 5;
            if (!EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "form ", .ci = EMBED_FALSE) ||
                !khw_form_line_read(&opening, operation, sizeof(operation), types, sizeof(types), &listed_low,
                                    &listed_high) ||
                (((listed_low ^ *low) & key) != 0ULL) || !line_word(&opening, runs, sizeof(runs)))
            {
                continue;
            }
            unsigned int operand[KHW_RUNS];
            unsigned int first[KHW_RUNS];
            unsigned int last[KHW_RUNS];
            unsigned int place[KHW_RUNS];
            unsigned int tied[KHW_RUNS];
            const unsigned int count = forms_runs_read(runs, operand, first, last, place, tied);
            unsigned int answer = 0u;
            for (unsigned int run = 0u; run < count; run += 1u)
            {
                answer = ((place[run] != KHW_PLACE_NONE) && (place[run] > answer)) ? place[run] : answer;
            }
            // The combined predicate is the first predicate run with no place that a tied run follows. That tied run is
            // the not bit. Where no tied run follows such a run, the combined predicate is the first of them
            int written = 0;
            unsigned int combined = count;
            unsigned int not_run = count;
            for (unsigned int run = 0u; run < count; run += 1u)
            {
                const int predicate = forms_operand_predicate(types, operand[run]) && (tied[run] == 0u);
                written = written || (predicate && (place[run] == answer));
                combined = (predicate && (place[run] == KHW_PLACE_NONE) && (combined == count)) ? run : combined;
                for (unsigned int next = 0u;
                     predicate && (place[run] == KHW_PLACE_NONE) && (not_run == count) && (next < count); next += 1u)
                {
                    const int follows = (tied[next] != 0u) && (first[next] == (last[run] + 1u));
                    not_run = follows ? next : not_run;
                    combined = follows ? run : combined;
                }
            }
            if (!written || (combined == count) || ((want_tied != 0u) && (not_run == count)))
            {
                continue;
            }
            // the not bit: the form's, turned once for each other tied bit where the seed and the form differ
            unsigned int not_bit = (not_run != count) ? forms_bit_read(listed_low, listed_high, first[not_run]) : 0u;
            for (unsigned int run = 0u; (not_run != count) && (run < count); run += 1u)
            {
                not_bit ^= ((tied[run] != 0u) && (run != not_run))
                               ? (forms_bit_read(*low, *high, first[run]) ^
                                  forms_bit_read(listed_low, listed_high, first[run]))
                               : 0u;
            }
            for (unsigned int run = 0u; run < count; run += 1u)
            {
                const int predicate = forms_operand_predicate(types, operand[run]) && (tied[run] == 0u);
                if (predicate && (place[run] == answer))
                {
                    forms_bits_taken(low, high, 0ULL, 0ULL, first[run], last[run]);
                }
                else if (predicate && (run == combined))
                {
                    forms_bits_taken(low, high, listed_low, listed_high, first[run], last[run]);
                }
            }
            if (not_run != count)
            {
                const unsigned long long set = (not_bit != 0u) ? ~0ULL : 0ULL;
                forms_bits_taken(low, high, set, set, first[not_run], first[not_run]);
                *not_place = first[not_run];
            }
            return 1;
        }
    }
    return 0;
}

int khw_not_turned(unsigned int not_place, unsigned long long *low, unsigned long long *high)
{
    if (not_place >= KHW_NOT_NONE)
    {
        return 0;
    }
    unsigned long long *const word = (not_place < 64u) ? low : high;
    *word ^= 1ULL << (not_place & 63u);
    return 1;
}

// The runs of the next form of the machine file from `at` whose relation is `relation`, with its encoding into `low`
// and `high`. Each untied run goes into `first`, `last`, `place` and `type`, at max KHW_RUNS of them, and their count
// into `count`. The type is KHW_TYPE_ADDRESS for a run of an address operand, and KHW_TYPE_REGISTER for any other.
// `at` moves past the line of that form. The return is 1, or 0 where no form from `at` has that relation
static int forms_frame_runs(const unsigned char *bytes, unsigned long long size, unsigned long long *at,
                            const char *relation, unsigned long long *low, unsigned long long *high,
                            unsigned int *first, unsigned int *last, unsigned int *place, unsigned int *type,
                            unsigned int *count)
{
    char line[512];
    while (line_read(bytes, size, at, line, sizeof(line)))
    {
        char operation[64];
        char types[256];
        char runs[KHW_RUNS * 16u];
        char named[64];
        unsigned long long listed_low = 0ULL;
        unsigned long long listed_high = 0ULL;
        const char *opening = line + 5;
        if (!EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "form ", .ci = EMBED_FALSE) ||
            !khw_form_line_read(&opening, operation, sizeof(operation), types, sizeof(types), &listed_low,
                                &listed_high) ||
            !line_word(&opening, runs, sizeof(runs)) || !line_word(&opening, named, sizeof(named)) ||
            !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = named, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = relation,
                        .ci = EMBED_FALSE))
        {
            continue;
        }
        unsigned int operand[KHW_RUNS];
        unsigned int run_first[KHW_RUNS];
        unsigned int run_last[KHW_RUNS];
        unsigned int run_place[KHW_RUNS];
        unsigned int tied[KHW_RUNS];
        const unsigned int runs_read = forms_runs_read(runs, operand, run_first, run_last, run_place, tied);
        *count = 0u;
        for (unsigned int run = 0u; run < runs_read; run += 1u)
        {
            if (tied[run] == 0u)
            {
                first[*count] = run_first[run];
                last[*count] = run_last[run];
                place[*count] = run_place[run];
                type[*count] =
                    forms_operand_typed(types, operand[run], "address") ? KHW_TYPE_ADDRESS : KHW_TYPE_REGISTER;
                *count += 1u;
            }
        }
        *low = listed_low;
        *high = listed_high;
        return 1;
    }
    return 0;
}

int khw_frame_run_listed(const unsigned char *bytes, unsigned long long size, const char *relation, unsigned int place,
                         unsigned long long *low, unsigned long long *high, unsigned int *first, unsigned int *last)
{
    unsigned long long at = 0ULL;
    unsigned int run_first[KHW_RUNS];
    unsigned int run_last[KHW_RUNS];
    unsigned int run_place[KHW_RUNS];
    unsigned int run_type[KHW_RUNS];
    unsigned int count = 0u;
    unsigned long long listed_low = 0ULL;
    unsigned long long listed_high = 0ULL;
    while (forms_frame_runs(bytes, size, &at, relation, &listed_low, &listed_high, run_first, run_last, run_place,
                            run_type, &count))
    {
        for (unsigned int run = 0u; run < count; run += 1u)
        {
            if (run_place[run] == place)
            {
                *low = listed_low;
                *high = listed_high;
                *first = run_first[run];
                *last = run_last[run];
                return 1;
            }
        }
    }
    return 0;
}

unsigned int khw_frame_runs_listed(const unsigned char *bytes, unsigned long long size, const char *relation,
                                   unsigned long long *low, unsigned long long *high, unsigned int *first,
                                   unsigned int *last, unsigned int *place, unsigned int *type)
{
    unsigned long long at = 0ULL;
    unsigned int count = 0u;
    return forms_frame_runs(bytes, size, &at, relation, low, high, first, last, place, type, &count) ? count : 0u;
}

// The writer of the vendor, run through the interface in `mode` (vendor_writer_run.h). It gets the part, the file to
// write, the container layout, the table of the vendor and the answers file.
// Its output goes to the run as KHW_MACHINE_NAME. A clean run records what the mode left at the machine file
// (khw_machine_arranged). The result is 1 where it ended clean
int khw_vendor_run(const char *mode, const char *answers)
{
    const char *const command[] = {s_machine_writer, s_part, s_path, s_layout, s_mnemonics, answers, mode, NULL};
    const int clean = vendor_writer_run(command, KHW_MACHINE_NAME, "khw_write", mode);
    if (clean)
    {
        khw_machine_arranged(mode);
    }
    return clean;
}

// the relation `relation` of a form line named back into `answered`: its wide relation, its frame relation with the
// read after a dot, or its anchor. A form read in then writes the same relation out. `relation` is the line's own
// copy, and the call ends it at the dot of a frame read
static void forms_relation_named(char *relation, KhwAnswered *answered)
{
    answered->anchor = (unsigned int)LADDER_ANCHOR_COUNT;
    answered->frame = (unsigned int)FRAME_RELATION_COUNT;
    answered->wide = (unsigned int)WIDE_RELATION_COUNT;
    const size_t ladder_prefix =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = KHW_READS_LADDER, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const size_t frame_prefix =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = FRAME_READS, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const size_t wide_prefix =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = WIDE_READS, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    if (forms_text_order(relation, WIDE_READS, wide_prefix) == 0)
    {
        for (unsigned int each = 0u; each < (unsigned int)WIDE_RELATION_COUNT; each += 1u)
        {
            answered->wide =
                (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_wide_text[each], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = relation + wide_prefix, .ci = EMBED_FALSE))
                    ? each
                    : answered->wide;
        }
    }
    else if (forms_text_order(relation, FRAME_READS, frame_prefix) == 0)
    {
        // the dot reached through the relation itself, which the read writes
        const char *const dot_found = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = relation + frame_prefix,
                                                 .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '.');
        char *const dot = (dot_found != NULL) ? &relation[dot_found - relation] : NULL;
        answered->reading =
            (dot != NULL) ? EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = dot + 1, .end = NULL, .base = 16)
                          : 0ULL;
        if (dot != NULL)
        {
            *dot = '\0';
        }
        for (unsigned int each = 0u; each < (unsigned int)FRAME_RELATION_COUNT; each += 1u)
        {
            answered->frame =
                (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_frame_text[each], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = relation + frame_prefix, .ci = EMBED_FALSE))
                    ? each
                    : answered->frame;
        }
    }
    else
    {
        const char *const anchor_name =
            (forms_text_order(relation, KHW_READS_LADDER, ladder_prefix) == 0) ? (relation + ladder_prefix) : relation;
        for (unsigned int anchor = 0u; anchor < (unsigned int)LADDER_ANCHOR_COUNT; anchor += 1u)
        {
            if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_anchor_text[anchor], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                           .other = anchor_name, .ci = EMBED_FALSE))
            {
                answered->anchor = anchor;
                break;
            }
        }
    }
}

int khw_form_line_answered(const char *line, KhwAnswered *answered)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = answered, .bytes = sizeof(*answered), .val = 0);
    char relation[256];
    const char *runs_at = line;
    // a working-set line leads with the phase and the read order. A vendor answers line leads with the relation. Each
    // form in it has its class, and reads in the order that the host put the words
    if (!line_unsigned(&runs_at, &answered->phase) || !line_signed(&runs_at, &answered->swapped) ||
        !line_word(&runs_at, relation, sizeof(relation)) || !line_signed(&runs_at, &answered->signed_read) ||
        !line_signed(&runs_at, &answered->signedness_queried) || !line_number(&runs_at, 1, &answered->low) ||
        !line_number(&runs_at, 1, &answered->high) || !line_unsigned(&runs_at, &answered->runs))
    {
        answered->phase = KHW_PHASE_CLASSIFIED;
        answered->swapped = 0;
        runs_at = line;
        if (!line_word(&runs_at, relation, sizeof(relation)) || !line_signed(&runs_at, &answered->signed_read) ||
            !line_signed(&runs_at, &answered->signedness_queried) || !line_number(&runs_at, 1, &answered->low) ||
            !line_number(&runs_at, 1, &answered->high) || !line_unsigned(&runs_at, &answered->runs))
        {
            return 0;
        }
    }
    forms_relation_named(relation, answered);
    return (answered->runs <= KHW_RUNS) && khw_runs_read(answered, runs_at);
}

// the type of the printed operand at place `operand` of the types at `types`, one of KHW_TYPE_*. A run past the printed
// operands is a guard or a flag, and reads as a register, as a working-set line writes it
static unsigned int forms_operand_type(const char *types, unsigned int operand)
{
    static const char *const s_type_words[] = {"predicate", "address", "immediate", "constant"};
    static const unsigned int s_types[] = {KHW_TYPE_PREDICATE, KHW_TYPE_ADDRESS, KHW_TYPE_IMMEDIATE, KHW_TYPE_CONSTANT};
    unsigned int type = KHW_TYPE_REGISTER;
    for (unsigned int each = 0u; each < (sizeof(s_types) / sizeof(s_types[0])); each += 1u)
    {
        type = forms_operand_typed(types, operand, s_type_words[each]) ? s_types[each] : type;
    }
    return type;
}

int khw_machine_form_answered(const char *line, KhwAnswered *answered)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = answered, .bytes = sizeof(*answered), .val = 0);
    if (!EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "form ",
                    .ci = EMBED_FALSE))
    {
        return 0;
    }
    char operation[64];
    char types[256];
    char runs[KHW_RUNS * 16u];
    char relation[256];
    const char *opening = line + 5;
    if (!khw_form_line_read(&opening, operation, sizeof(operation), types, sizeof(types), &answered->low,
                            &answered->high) ||
        !line_word(&opening, runs, sizeof(runs)) || !line_word(&opening, relation, sizeof(relation)) ||
        !line_signed(&opening, &answered->signed_read))
    {
        return 0;
    }
    unsigned int operand[KHW_RUNS];
    unsigned int tied[KHW_RUNS];
    answered->runs = forms_runs_read(runs, operand, answered->first, answered->last, answered->place, tied);
    for (unsigned int run = 0u; run < answered->runs; run += 1u)
    {
        answered->type[run] = (tied[run] != 0u) ? KHW_TYPE_TIED : forms_operand_type(types, operand[run]);
    }
    forms_relation_named(relation, answered);
    answered->phase = KHW_PHASE_CLASSIFIED;
    return answered->runs != 0u;
}

// The forms read from the latest blob of `name` in the run into s_named. It is one of two:
//   - the working set that the passes of the split keep. Each line is a form, with its phase and the read order of its
//     words ahead of the relation.
//   - the forms that the part answered for, a line without those. Each form of it has its class, and reads in order.
//
// The read takes the encoding of each form and the runs that its operands sit in. It reads past the relation and the
// signedness. The result is the count read, 0 where the run holds none
unsigned int khw_forms_read(const char *name)
{
    const unsigned char *bytes = NULL;
    unsigned long long size = 0ULL;
    if (!qry_member_blob(name, &bytes, &size, NULL))
    {
        return 0u;
    }
    char line[2048];
    unsigned int read = 0u;
    unsigned long long next = 0ULL;
    while ((read < KHW_FORMS) && line_read(bytes, size, &next, line, sizeof(line)))
    {
        if ((line[0] == '#') || (line[0] == '\n') || (line[0] == '\0'))
        {
            continue;
        }
        if (!khw_form_line_answered(line, &s_named[read]))
        {
            continue;
        }
        read += 1u;
    }
    return read;
}
