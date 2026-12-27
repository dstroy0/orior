// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// forms_read.c: the calls of forms_read.h, with the steps that only they take
#include "forms_read.h"
#include "../../../../../../includes/compute/transpiler/transpiler_frame_relation/transpiler_frame_relation_calls.h"
#include "../../../../../../includes/compute/transpiler/transpiler_ladder/transpiler_ladder_calls.h"
#include "../../../../../../includes/compute/transpiler/transpiler_wide_relation/transpiler_wide_relation_calls.h"
#include "../../../../../../includes/file_defs/kernel_blob/assembled_blob.h"
#include "../../../../../../includes/file_defs/kernel_blob/kernel_blob.h"
#include "../../../../../../includes/file_defs/khw/khw_write/khw_write.h"
#include "../../../../../../includes/file_defs/krf/krf.h"
#include "../../../../../../includes/file_defs/ksc/ksc.h"
#include "../../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../../../../includes/file_defs/vendor_writer_run.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/text/parsers/line_read.h"
#include "../../../../../../includes/text/parsers/who.h"
#include "../../../vendor_bin_layouts/container_layout.h"
#include "../../../vendor_bin_layouts/nvidia/cubin_safe.h"
#include "../../../vendor_bin_layouts/nvidia/sass_machine.h"
#include "../gate/survivors.h"
#include "../order/scheduler.h"
#include "../query/answer_read.h"
#include "../teacher/run_channel.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "endian/endian.h"
#include "frame_relation.h"
#include "khw_learn_internal.h"
#include "memoria_operor/memoria_operor.h"
#include "part_fields.h"
#include "verba_scribo/verba_scribo.h"
#include "wide_relation.h"

static inline int forms_text_order(const char *left, const char *right, embed_word cap);
static int forms_operand_typed(const char *types, unsigned int operand, const char *type);
static void forms_relation_named(char *relation, KhwAnswered *answered);
static unsigned int forms_operand_type(const char *types, unsigned int operand);

// the answer of the host for `candidate` to the case of words `word`. For a predicate relation, it is as the guarded
// store reads it. It is the second word where the relation is true, and the fill word of the record where it is not
unsigned int khw_candidate_answer(const KhwCandidate *candidate, const unsigned int *word)
{
    const unsigned int read[2] = {(candidate->swapped != 0) ? word[1] : word[0],
                                  (candidate->swapped != 0) ? word[0] : word[1]};
    unsigned int answered = 0u;
    if (candidate->signed_read != 0)
    {
        answered = ladder_signed_answer(candidate->anchor, read);
    }
    else if (!ladder_answer(candidate->anchor, read, 2u, &answered))
    {
        answered = 0u;
    }
    if (ladder_predicate(candidate->anchor))
    {
        return (answered != 0u) ? word[1] : RUN_UNWRITTEN_WORD;
    }
    return answered;
}

// 1 where the instruction `low` and `high` holds `value` in some run of its bits, with `value` not 0. A number that a
// form writes is in the instruction, and a constant that it computes is not
int khw_encoding_matches(unsigned long long low, unsigned long long high, unsigned long long value)
{
    if ((value == 0ULL) || (value > 0xffffffffULL))
    {
        return 0;
    }
    unsigned int bits = 0u;
    for (unsigned long long rest = value; rest != 0ULL; rest >>= 1u)
    {
        bits += 1u;
    }
    for (unsigned int width = bits; width <= 32u; width += 1u)
    {
        for (unsigned int first = 0u; (first + width) <= 128u; first += 1u)
        {
            if (khw_run_read(low, high, first, first + width - 1u) == value)
            {
                return 1;
            }
        }
    }
    return 0;
}

// 1 where `question`, put plain, answered the second word on every case. The probe did not change the register that
// the kernel stores, as a form that writes a predicate does. The call then puts the question again with the store
// guarded
int khw_second_word_located(const RunQuestion *question)
{
    if (question->outcome != RUN_ANSWERED)
    {
        return 0;
    }
    for (unsigned int place = 0u; place < question->cases; place += 1u)
    {
        if (question->answered[place] != (unsigned long long)question->word[place][1])
        {
            return 0;
        }
    }
    return 1;
}

int khw_answer_predicate_kept(unsigned long long low)
{
    const unsigned long long key = (1ULL << KHW_TURN_FIRST) - 1ULL;
    unsigned long long at = 0ULL;
    KhwAnswered kept;
    while (khw_form_kept_next(&at, &kept))
    {
        if (((kept.low ^ low) & key) != 0ULL)
        {
            continue;
        }
        for (unsigned int run = 0u; run < kept.runs; run += 1u)
        {
            if ((kept.type[run] == KHW_TYPE_PREDICATE) && (kept.anchor < (unsigned int)LADDER_ANCHOR_COUNT) &&
                (kept.place[run] == s_ladder_words[kept.anchor]))
            {
                return 1;
            }
        }
    }
    return 0;
}

// A plain read that answers the second word on every case reads a copy of the second word. A form that writes a
// predicate and no register answers the same. Thus the guarded read decides. The guarded read puts the seed with P0 in
// the predicate that it writes (khw_predicates_kept). Thus the form keeps the encoding that the guarded read put.
//
// Where the guarded read answers none, the copy stays only for a key that writes no predicate. For a key that writes a
// predicate at the place of its answer, the copy is the answer of a probe that wrote no register. Then no relation
// stays
int khw_relation_settled(KhwAnswered *form, int plain_answered, const KhwAnswered *guarded, int guarded_answered,
                         int writes_predicate)
{
    if (guarded_answered)
    {
        *form = *guarded;
        return 1;
    }
    if (writes_predicate)
    {
        form->anchor = (unsigned int)LADDER_ANCHOR_COUNT;
        return 0;
    }
    return plain_answered;
}

int khw_form_kept_answered(const KhwAnswered *kept, int answered, const KhwAnswered *asked)
{
    return answered && (!ladder_predicate(kept->anchor) || ladder_predicate(asked->anchor));
}

int khw_form_kept_left(const KhwAnswered *kept, int answered, const KhwAnswered *asked)
{
    return !answered || (asked->anchor != kept->anchor) || (asked->frame != kept->frame) ||
           (asked->wide != kept->wide) || (asked->low != kept->low) || (asked->high != kept->high);
}

// the line of `kept` that leaves the machine file, printed with the answer of the part. Where `answered` is 0, that is
// no relation. Else it is the relation and the encoding of `asked`
void khw_kept_left_printed(const KhwAnswered *kept, int answered, const KhwAnswered *asked)
{
    char relation[64];
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  registers: the machine file's ");
    mmgr_line_put(output_line, khw_relation_named(kept, 0, relation, EMBED_SIZEOF(relation)));
    mmgr_line_put(output_line, " at 0x");
    mmgr_line_hex(output_line, kept->low, 16u);
    mmgr_line_put(output_line, " 0x");
    mmgr_line_hex(output_line, kept->high, 16u);
    mmgr_line_put(output_line, answered ? " answers " : " answers no relation");
    if (answered)
    {
        mmgr_line_put(output_line, khw_relation_named(asked, 0, relation, EMBED_SIZEOF(relation)));
        mmgr_line_put(output_line, " at 0x");
        mmgr_line_hex(output_line, asked->low, 16u);
        mmgr_line_put(output_line, " 0x");
        mmgr_line_hex(output_line, asked->high, 16u);
    }
    mmgr_line_put(output_line, ", and its line leaves");
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
}

// `low` and `high` from `place`, added to `variants`, `*count` of them, where no variant of that place holds it
// already. Two places that are alike each keep their own, so that the first variant of each place is its own, as it
// is
void khw_variant_added(KhwVariant *variants, unsigned int *count, unsigned long long low, unsigned long long high,
                       unsigned int place)
{
    for (unsigned int at = 0u; at < *count; at += 1u)
    {
        if ((variants[at].place == place) && (variants[at].low == low) && (variants[at].high == high))
        {
            return;
        }
    }
    variants[*count].low = low;
    variants[*count].high = high;
    variants[*count].place = place;
    *count += 1u;
}

// the order of the texts `left` and `right`, each read to its terminator or to `cap`: below 0 where `left`
// comes first, 0 where they are the same, above 0 where `right` does
static inline int forms_text_order(const char *left, const char *right, embed_word cap)
{
    const embed_word left_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = left, .cap = cap);
    const embed_word right_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = right, .cap = cap);
    const embed_word shorter = (left_length < right_length) ? left_length : right_length;
    const embed_word reach = (shorter < cap) ? (shorter + 1u) : cap;
    const embed_word differs =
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
int khw_form_line_read(const char **at, char *operation, embed_word operation_room, char *types, embed_word types_room,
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
    while (line_read(bytes, size, &at, line, EMBED_SIZEOF(line)))
    {
        char operation[64];
        char types[256];
        unsigned long long listed_low = 0ULL;
        unsigned long long listed_high = 0ULL;
        const char *opening = line + 5;
        if ((EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "form ", .ci = EMBED_FALSE)) &&
            khw_form_line_read(&opening, operation, EMBED_SIZEOF(operation), types, EMBED_SIZEOF(types), &listed_low,
                               &listed_high) &&
            (listed_low == low) && (listed_high == high))
        {
            return 1;
        }
    }
    return 0;
}

int khw_form_listed_text(const unsigned char *bytes, unsigned long long size, unsigned long long low,
                         unsigned long long high, char *text, embed_word room)
{
    unsigned long long at = 0ULL;
    char line[512];
    while (line_read(bytes, size, &at, line, EMBED_SIZEOF(line)))
    {
        char operation[64];
        char types[256];
        char word[256];
        unsigned long long listed_low = 0ULL;
        unsigned long long listed_high = 0ULL;
        const char *opening = line + 5;
        if ((EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "form ", .ci = EMBED_FALSE)) &&
            khw_form_line_read(&opening, operation, EMBED_SIZEOF(operation), types, EMBED_SIZEOF(types), &listed_low,
                               &listed_high) &&
            (listed_low == low) && (listed_high == high))
        {
            // the runs, the relation and the sign of its words come before the text
            if (!line_word(&opening, word, EMBED_SIZEOF(word)) || !line_word(&opening, word, EMBED_SIZEOF(word)) ||
                !line_word(&opening, word, EMBED_SIZEOF(word)))
            {
                return 0;
            }
            opening += EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = opening, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                  .other = " ");
            VerbaLinea text_line = mmgr_line_over(text, room);
            mmgr_line_put(&text_line, opening);
            const int whole = mmgr_line_ok(&text_line) && (*opening != '\0');
            (void)mmgr_line_finish(&text_line);
            return whole;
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
int khw_forms_operand_predicate(const char *types, unsigned int operand)
{
    return forms_operand_typed(types, operand, "predicate");
}

// The runs `<operand>:<first>-<last>:<place>;...` at `text`, each into `operand`, `first`, `last`, `place` and `tied`.
// Each has room for KHW_RUNS. The place - is KHW_PLACE_NONE. The place ! is a tied run, with KHW_PLACE_NONE and
// `tied` 1. The return is the count, or 0 where a run does not read
unsigned int khw_forms_runs_read(const char *text, unsigned int *operand, unsigned int *first, unsigned int *last,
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
        const embed_word length =
            EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = ";");
        at += length + ((at[length] == ';') ? 1u : 0u);
    }
    return runs;
}

// The bits `first` to `last` of the instruction, `low` and then `high`, take the same bits of `from_low` and
// `from_high`. Each bit is a step of the copy, because a run can go from the low word into the high word
void khw_forms_bits_taken(unsigned long long *low, unsigned long long *high, unsigned long long from_low,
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
unsigned int khw_forms_bit_read(unsigned long long low, unsigned long long high, unsigned int bit)
{
    return (unsigned int)((((bit < 64u) ? low : high) >> (bit & 63u)) & 1ULL);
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
int khw_forms_frame_runs(const unsigned char *bytes, unsigned long long size, unsigned long long *at,
                         const char *relation, unsigned long long *low, unsigned long long *high, unsigned int *first,
                         unsigned int *last, unsigned int *place, unsigned int *type, unsigned int *count)
{
    char line[512];
    while (line_read(bytes, size, at, line, EMBED_SIZEOF(line)))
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
            !khw_form_line_read(&opening, operation, EMBED_SIZEOF(operation), types, EMBED_SIZEOF(types), &listed_low,
                                &listed_high) ||
            !line_word(&opening, runs, EMBED_SIZEOF(runs)) || !line_word(&opening, named, EMBED_SIZEOF(named)) ||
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
        const unsigned int runs_read = khw_forms_runs_read(runs, operand, run_first, run_last, run_place, tied);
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

// the relation `relation` of a form line named back into `answered`: its wide relation, its frame relation with the
// read after a dot, or its anchor. A form read in then writes the same relation out. `relation` is the line's own
// copy, and the call ends it at the dot of a frame read
static void forms_relation_named(char *relation, KhwAnswered *answered)
{
    answered->anchor = (unsigned int)LADDER_ANCHOR_COUNT;
    answered->frame = (unsigned int)FRAME_RELATION_COUNT;
    answered->wide = (unsigned int)WIDE_RELATION_COUNT;
    const embed_word ladder_prefix =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = KHW_READS_LADDER, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const embed_word frame_prefix =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = FRAME_READS, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const embed_word wide_prefix =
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
        char *const dot = (dot_found != EMBED_NULL) ? &relation[dot_found - relation] : EMBED_NULL;
        answered->reading = (dot != EMBED_NULL) ? EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = dot + 1,
                                                             .end = EMBED_NULL, .base = 16)
                                                : 0ULL;
        if (dot != EMBED_NULL)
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
    EMBED_CALL(memor.set, MemoriaCfg, .dst = answered, .bytes = EMBED_SIZEOF(*answered), .val = 0);
    char relation[256];
    const char *runs_at = line;
    // a working-set line leads with the phase and the read order. A vendor answers line leads with the relation. Each
    // form in it has its class, and reads in the order that the host put the words
    if (!line_unsigned(&runs_at, &answered->phase) || !line_signed(&runs_at, &answered->swapped) ||
        !line_word(&runs_at, relation, EMBED_SIZEOF(relation)) || !line_signed(&runs_at, &answered->signed_read) ||
        !line_signed(&runs_at, &answered->signedness_queried) || !line_number(&runs_at, 1, &answered->low) ||
        !line_number(&runs_at, 1, &answered->high) || !line_unsigned(&runs_at, &answered->runs))
    {
        answered->phase = KHW_PHASE_CLASSIFIED;
        answered->swapped = 0;
        runs_at = line;
        if (!line_word(&runs_at, relation, EMBED_SIZEOF(relation)) || !line_signed(&runs_at, &answered->signed_read) ||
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
    for (unsigned int each = 0u; each < (EMBED_SIZEOF(s_types) / EMBED_SIZEOF(s_types[0])); each += 1u)
    {
        type = forms_operand_typed(types, operand, s_type_words[each]) ? s_types[each] : type;
    }
    return type;
}

// The type of the run `run` of `answered`, which prints no operand. A run at a place is the guard of an exit, and a run
// inside the guard field of the .ksc is the guard. Any other run of more than one bit is a qualifier. A run of one bit
// is a flag, which keeps the type of a register
static unsigned int forms_unprinted_type(const KhwAnswered *answered, unsigned int run)
{
    unsigned int guard_first = 0u;
    unsigned int guard_bits = 0u;
    const int guard = khw_field_read("guard", &guard_first, &guard_bits) && (answered->first[run] >= guard_first) &&
                      (answered->first[run] < (guard_first + guard_bits));
    if ((answered->place[run] != KHW_PLACE_NONE) || (guard && (answered->first[run] != answered->last[run])))
    {
        return KHW_TYPE_PREDICATE;
    }
    return (answered->first[run] != answered->last[run]) ? KHW_TYPE_QUALIFIER : KHW_TYPE_REGISTER;
}

int khw_machine_form_answered(const char *line, KhwAnswered *answered)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = answered, .bytes = EMBED_SIZEOF(*answered), .val = 0);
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
    if (!khw_form_line_read(&opening, operation, EMBED_SIZEOF(operation), types, EMBED_SIZEOF(types), &answered->low,
                            &answered->high) ||
        !line_word(&opening, runs, EMBED_SIZEOF(runs)) || !line_word(&opening, relation, EMBED_SIZEOF(relation)) ||
        !line_signed(&opening, &answered->signed_read))
    {
        return 0;
    }
    unsigned int operand[KHW_RUNS];
    unsigned int tied[KHW_RUNS];
    answered->runs = khw_forms_runs_read(runs, operand, answered->first, answered->last, answered->place, tied);
    for (unsigned int run = 0u; run < answered->runs; run += 1u)
    {
        answered->type[run] = (tied[run] != 0u)                         ? KHW_TYPE_TIED
                              : (operand[run] == SASS_MACHINE_OPERANDS) ? forms_unprinted_type(answered, run)
                                                                        : forms_operand_type(types, operand[run]);
    }
    forms_relation_named(relation, answered);
    // The writer of the vendor names the sign of a ladder form only where the part answered it. The stored line keeps
    // that answer in its sign or in the name of its operation
    answered->signedness_queried =
        (answered->anchor < (unsigned int)LADDER_ANCHOR_COUNT) &&
        ((answered->signed_read != 0) ||
         (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = operation, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                     .other = ".U32", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE) != EMBED_NULL));
    answered->phase = KHW_PHASE_CLASSIFIED;
    return answered->runs != 0u;
}

// the order of the texts `left` and `right`, each read to its terminator or to `cap`: below 0 where `left`
// comes first, 0 where they are the same, above 0 where `right` does
int khw_written_text_order(const char *left, const char *right, embed_word cap)
{
    const embed_word left_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = left, .cap = cap);
    const embed_word right_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = right, .cap = cap);
    const embed_word shorter = (left_length < right_length) ? left_length : right_length;
    const embed_word reach = (shorter < cap) ? (shorter + 1u) : cap;
    const embed_word differs =
        EMBED_CALL(cellul.diff, CatenaFinitaCfg, .src = left, .cap = reach, .other = right, .ci = EMBED_FALSE);
    if (differs >= reach)
    {
        return 0;
    }
    // a byte of a text read as unsigned, and its order as a signed count
    return (int)(unsigned char)left[differs] - (int)(unsigned char)right[differs];
}

// the relation that `form` answered, as the answers and the working set write it, into `written` of `room` bytes. It
// is `wide.<relation>`, `ladder.<anchor>` or `frame.<relation>`. Where `with_reading` is not 0, the read of the frame
// comes after a dot. A form with no relation of the three names the empty text. The text
const char *khw_relation_named(const KhwAnswered *answered, int with_reading, char *written, embed_word room)
{
    if (khw_form_is_wide(answered))
    {
        VerbaLinea buffer_line = mmgr_line_over(written, room);
        mmgr_line_put(&buffer_line, WIDE_READS);
        mmgr_line_put(&buffer_line, s_wide_text[answered->wide]);
        (void)mmgr_line_finish(&buffer_line);
    }
    else if ((answered->frame >= (unsigned int)FRAME_RELATION_COUNT) &&
             (answered->anchor >= (unsigned int)LADDER_ANCHOR_COUNT))
    {
        VerbaLinea buffer_line = mmgr_line_over(written, room);
        (void)mmgr_line_finish(&buffer_line);
    }
    else if (answered->frame >= (unsigned int)FRAME_RELATION_COUNT)
    {
        VerbaLinea buffer_line = mmgr_line_over(written, room);
        mmgr_line_put(&buffer_line, KHW_READS_LADDER);
        mmgr_line_put(&buffer_line, s_anchor_text[answered->anchor]);
        (void)mmgr_line_finish(&buffer_line);
    }
    else if (with_reading != 0)
    {
        VerbaLinea buffer_line = mmgr_line_over(written, room);
        mmgr_line_put(&buffer_line, FRAME_READS);
        mmgr_line_put(&buffer_line, s_frame_text[answered->frame]);
        mmgr_line_put(&buffer_line, ".");
        mmgr_line_hex(&buffer_line, answered->reading, 1u);
        (void)mmgr_line_finish(&buffer_line);
    }
    else
    {
        VerbaLinea buffer_line = mmgr_line_over(written, room);
        mmgr_line_put(&buffer_line, FRAME_READS);
        mmgr_line_put(&buffer_line, s_frame_text[answered->frame]);
        (void)mmgr_line_finish(&buffer_line);
    }
    return written;
}

unsigned int khw_forms_read(const char *name, KhwAnswered *forms)
{
    const unsigned char *bytes = EMBED_NULL;
    unsigned long long size = 0ULL;
    if (!qry_member_blob(name, &bytes, &size, EMBED_NULL))
    {
        return 0u;
    }
    char line[2048];
    unsigned int read = 0u;
    unsigned long long next = 0ULL;
    while ((read < KHW_FORMS) && line_read(bytes, size, &next, line, EMBED_SIZEOF(line)))
    {
        if ((line[0] == '#') || (line[0] == '\n') || (line[0] == '\0'))
        {
            continue;
        }
        if (!khw_form_line_answered(line, &forms[read]))
        {
            continue;
        }
        read += 1u;
    }
    return read;
}
