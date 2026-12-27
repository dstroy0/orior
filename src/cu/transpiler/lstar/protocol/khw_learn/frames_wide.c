// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// frames_wide.c: the calls of frames_wide.h, with the steps that only they take
#include "frames_wide.h"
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
#include "forms_read.h"
#include "frame_relation.h"
#include "khw_learn_internal.h"
#include "lines_written.h"
#include "memoria_operor/memoria_operor.h"
#include "runs_cases.h"
#include "verba_scribo/verba_scribo.h"
#include "wide_relation.h"

static int khw_wide_read(const RunQuestion *low, const RunQuestion *high, const RunQuestion *nothing_low,
                         const RunQuestion *nothing_high, int frame, KhwAnswered *form);

unsigned int khw_wide_frame_kept(unsigned int relation, unsigned long long *low, unsigned long long *high,
                                 unsigned int *first, unsigned int *last, unsigned int *place, unsigned int *type)
{
    if ((relation != (unsigned int)WIDE_LOAD) && (relation != (unsigned int)WIDE_STORE))
    {
        return 0u;
    }
    char named[64];
    {
        VerbaLinea buffer_line = mmgr_line_over(named, EMBED_SIZEOF(named));
        mmgr_line_put(&buffer_line, FRAME_READS);
        mmgr_line_put(&buffer_line, s_frame_text[(relation == (unsigned int)WIDE_LOAD) ? FRAME_LOAD : FRAME_STORE]);
        (void)mmgr_line_finish(&buffer_line);
    }
    return khw_frame_runs_kept(named, low, high, first, last, place, type);
}

// The call keeps the operation that the listing names apart from the kept form of its key. The seed holds every bit of
// the kept form except the qualifier bits. Those bits come from the listing (orior_sass_listing_seeds learns them). The
// seed and the kept form differ only in those bits, and the part answers each of the two
int khw_frame_qualified_seeded(unsigned long long *low, unsigned long long *high, unsigned long long qualifier_low,
                               unsigned long long qualifier_high)
{
    static const unsigned int s_frame[2] = {(unsigned int)FRAME_LOAD, (unsigned int)FRAME_STORE};
    const unsigned long long key = (1ULL << KHW_TURN_FIRST) - 1ULL;
    for (unsigned int at = 0u; (at < 2u) && ((qualifier_low | qualifier_high) != 0ULL); at += 1u)
    {
        char named[64];
        {
            VerbaLinea buffer_line = mmgr_line_over(named, EMBED_SIZEOF(named));
            mmgr_line_put(&buffer_line, FRAME_READS);
            mmgr_line_put(&buffer_line, s_frame_text[s_frame[at]]);
            (void)mmgr_line_finish(&buffer_line);
        }
        unsigned long long kept_low = 0ULL;
        unsigned long long kept_high = 0ULL;
        unsigned int first[KHW_RUNS];
        unsigned int last[KHW_RUNS];
        unsigned int place[KHW_RUNS];
        unsigned int type[KHW_RUNS];
        if ((khw_frame_runs_kept(named, &kept_low, &kept_high, first, last, place, type) == 0u) ||
            (((*low ^ kept_low) & key) != 0ULL))
        {
            continue;
        }
        const unsigned long long seeded_low = (kept_low & ~qualifier_low) | (*low & qualifier_low);
        const unsigned long long seeded_high = (kept_high & ~qualifier_high) | (*high & qualifier_high);
        if ((seeded_low == kept_low) && (seeded_high == kept_high))
        {
            return 0;
        }
        *low = seeded_low;
        *high = seeded_high;
        return 1;
    }
    return 0;
}

// the thread of the frame cases that the gate reads as its case `read`. The first half of the gate cases come from the
// first block, and the second half from the second. Thus the gate reads both blocks within its room
unsigned int khw_frame_thread(unsigned int read)
{
    const unsigned int half = GATE_CASES / 2u;
    return (read < half) ? read : (RUN_THREADS_A_BLOCK + (read - half));
}

// The gate reads each case of each wide relation against the 64-bit answer of the host, the low word in `low` and the
// high word in `high`. A relation fails a case where either half does not leave the record of the host
// (wide_recorded). The host reads the parameter at the cases' address of each half. The survivors are the conjunction
// over every case.
//
// Where `frame` is 0, a relation of the frame fails every case, because the wide frame round reads it. Where `frame`
// is 1, a product fails every case. Also a relation fails every case where both halves of nothing (`nothing_low` and
// `nothing_high`) leave its record on every case
static int khw_wide_read(const RunQuestion *low, const RunQuestion *high, const RunQuestion *nothing_low,
                         const RunQuestion *nothing_high, int frame, KhwAnswered *form)
{
    static unsigned char s_fails[GATE_CANDIDATES][GATE_CASES];
    form->anchor = (unsigned int)LADDER_ANCHOR_COUNT;
    form->frame = (unsigned int)FRAME_RELATION_COUNT;
    form->wide = (unsigned int)WIDE_RELATION_COUNT;
    form->swapped = 0;
    form->signed_read = 0;
    form->signedness_queried = 0;
    form->survivors = 0u;
    const unsigned int cases = (low->cases < GATE_CASES) ? low->cases : GATE_CASES;
    if ((cases == 0u) || (high->cases != low->cases))
    {
        return 0;
    }
    const RunQuestion *const half_question[2] = {low, high};
    const RunQuestion *const half_nothing[2] = {nothing_low, nothing_high};
    const int nothing_read = (nothing_low != EMBED_NULL) && (nothing_high != EMBED_NULL) &&
                             (nothing_low->cases >= cases) && (nothing_high->cases >= cases);
    for (unsigned int relation = 0u; relation < (unsigned int)WIDE_RELATION_COUNT; relation += 1u)
    {
        int as_nothing = nothing_read;
        for (unsigned int place = 0u; place < cases; place += 1u)
        {
            unsigned char fails = (wide_frame(relation) != (frame != 0)) ? 1u : 0u;
            for (unsigned int half = WIDE_LOW; half <= WIDE_HIGH; half += 1u)
            {
                const RunQuestion *const question = half_question[half];
                unsigned long long host = 0ULL;
                (void)wide_answer(relation, low->word[place], question->cases_address, &host);
                const unsigned long long recorded = wide_recorded(relation, low->word[place], host, half);
                const AnswerBracket bracket = {1, recorded, recorded};
                fails |= ((EMBED_CALL(memor.cmp, MemoriaCfg, .src = question->word[place], .other = low->word[place],
                                      .bytes = WIDE_CASE_WORDS * EMBED_SIZEOF(low->word[place][0])) != 0) ||
                          (answer_read(&bracket, question->outcome, question->answered[place]) != ANSWER_ALIKE))
                             ? 1u
                             : 0u;
                as_nothing = as_nothing && (half_nothing[half]->outcome == RUN_ANSWERED) &&
                             (half_nothing[half]->answered[place] == recorded);
            }
            s_fails[relation][place] = fails;
        }
        for (unsigned int place = 0u; as_nothing && (place < cases); place += 1u)
        {
            s_fails[relation][place] = 1u;
        }
    }
    unsigned char survives[GATE_CANDIDATES];
    form->survivors = gate_survivors(s_fails, (unsigned int)WIDE_RELATION_COUNT, cases, survives);
    for (unsigned int relation = 0u; relation < (unsigned int)WIDE_RELATION_COUNT; relation += 1u)
    {
        if (survives[relation] != 0u)
        {
            form->wide = relation;
            return 1;
        }
    }
    return 0;
}

int khw_wide_of(const RunQuestion *low, const RunQuestion *high, KhwAnswered *form)
{
    return khw_wide_read(low, high, EMBED_NULL, EMBED_NULL, 0, form);
}

int khw_wide_frame_of(const RunQuestion *low, const RunQuestion *high, const RunQuestion *nothing_low,
                      const RunQuestion *nothing_high, KhwAnswered *form)
{
    return khw_wide_read(low, high, nothing_low, nothing_high, 1, form);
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

// 1 where a run of `form` is at every place of the tuple of its relation, except the guard of exit. An exit with no
// guard holds no run. A frame form with no run at a place answered no relation that it holds a field of
int khw_frame_whole(const KhwAnswered *form)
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

// 1 where a run of the wide frame form `form` is at every place of the tuple of its relation. The places are the
// address, the offset, the destination and the register, each where the relation has it
int khw_wide_frame_whole(const KhwAnswered *form)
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

// the bits that the number of a register takes. They come from the last register that, as the part answers, the code
// of a question can name. The register walk stores it in the .ksc at `ksc` as `run answers <last> register last`
// (orior_klq_identity). The return is the bits of that number, or 0 where the part did not answer it
unsigned int khw_register_bits(const char *ksc)
{
    unsigned long long last = 0ULL;
    unsigned int bits = 0u;
    if (khw_run_answer(ksc, "register last", &last))
    {
        for (bits = 0u; (bits < 64u) && ((last >> bits) != 0ULL); bits += 1u)
        {
            // the count of bits is the loop's own, and the body has nothing to do
        }
    }
    return bits;
}

unsigned int khw_wide_seeded(const KhwAnswered *kernel, const unsigned int *field_first, const unsigned int *field_last,
                             unsigned int fields, unsigned long long low, unsigned long long high, unsigned int zero,
                             unsigned long long *variant_low, unsigned long long *variant_high)
{
    unsigned int open_first[KHW_RUNS];
    unsigned int open_last[KHW_RUNS];
    unsigned int opens = 0u;
    for (unsigned int field = 0u; field < fields; field += 1u)
    {
        // the place of the tuple that a run of the form of the kernel holds in this field, or none
        unsigned int place = KHW_PLACE_NONE;
        for (unsigned int run = 0u; run < kernel->runs; run += 1u)
        {
            place = ((kernel->place[run] != KHW_PLACE_NONE) && (kernel->first[run] >= field_first[field]) &&
                     (kernel->last[run] <= field_last[field]))
                        ? kernel->place[run]
                        : place;
        }
        const unsigned int registered = wide_place_register(place);
        if (registered != WIDE_REGISTER_OPEN)
        {
            khw_run_write(&low, &high, field_first[field], field_last[field], registered);
        }
        else if (opens < KHW_RUNS)
        {
            open_first[opens] = field_first[field];
            open_last[opens] = field_last[field];
            opens += 1u;
        }
    }
    unsigned int variants = 0u;
    variant_low[variants] = low;
    variant_high[variants] = high;
    variants += 1u;
    for (unsigned int at = 0u; at < opens; at += 1u)
    {
        if (zero != KHW_FIXED_NONE)
        {
            variant_low[variants] = low;
            variant_high[variants] = high;
            khw_run_write(&variant_low[variants], &variant_high[variants], open_first[at], open_last[at], zero);
            variants += 1u;
        }
        variant_low[variants] = low;
        variant_high[variants] = high;
        khw_run_write(&variant_low[variants], &variant_high[variants], open_first[at], open_last[at],
                      WIDE_LOW_REGISTER);
        variants += 1u;
    }
    return variants;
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
    while (khw_forms_frame_runs(bytes, size, &at, relation, &listed_low, &listed_high, run_first, run_last, run_place,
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
    return khw_forms_frame_runs(bytes, size, &at, relation, low, high, first, last, place, type, &count) ? count : 0u;
}
