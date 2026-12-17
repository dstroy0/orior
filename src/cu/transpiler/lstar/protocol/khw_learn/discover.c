// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// discover.c: the discover: the kernel read line by line, a form queried, the register bits, the seeds queried their
// relation, and the working set widened
#include "../../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "khw_learn_internal.h"
#include "memoria_operor/memoria_operor.h"

unsigned int s_kernel_probe_place;

// The kernel that the writer of the vendor reads from the container. The call gets it through the interface, and reads
// it where the writer appends it in the run (orior_khw_machine_write, kernel mode; kernel_blob.h). The call reads the
// run to its end before the writer runs. Thus it reads the kernel that the writer appends after.
//
// The call puts the places that the kernel holds into s_kernel_places, from the place where the least opening starts.
// It puts the places before that one into s_opening_places, and the registers that a thread uses into s_registers. It
// puts the encoding of each kept place into s_kernel_text. The place of the position among the kept places goes into
// s_kernel_probe_place, where the head names one from the opening on. Where the head names none, s_kernel_places goes
// there. The return is 1, or 0 where the run holds no kernel that this call reads
int khw_kernel_read(void)
{
    if (qry_member_run() == NULL)
    {
        return 0;
    }
    const unsigned long long before = qry_member_rings_settled();
    if (!khw_vendor_run("kernel", KERNEL_BLOB_NAME))
    {
        return 0;
    }
    qry_member_rings_settled();
    const unsigned char *kernel = NULL;
    unsigned long long kernel_size = 0ULL;
    unsigned long long place = 0ULL;
    KernelBlobHead head;
    if (!qry_member_blob(KERNEL_BLOB_NAME, &kernel, &kernel_size, &place) || (place < before) ||
        (kernel_size < sizeof(head)))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &head, .src = kernel, .bytes = sizeof(head));
    if ((head.places == 0u) || (head.places > KHW_PLACES) || (head.registers == 0u) || (head.from >= head.places) ||
        ((kernel_size - sizeof(head)) < ((unsigned long long)head.places * KHW_INSTRUCTION)))
    {
        return 0;
    }
    const unsigned char *const code = kernel + sizeof(head);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_opening_text, .src = code, .bytes = (size_t)head.from * KHW_INSTRUCTION);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_kernel_text, .src = code + ((size_t)head.from * KHW_INSTRUCTION),
               .bytes = (size_t)(head.places - head.from) * KHW_INSTRUCTION);
    s_registers = head.registers;
    s_kernel_places = head.places - head.from;
    s_opening_places = head.from;
    s_kernel_probe_place =
        ((head.place != KERNEL_BLOB_PLACE_NONE) && (head.place >= head.from) && (head.place < head.places))
            ? (head.place - head.from)
            : s_kernel_places;
    return 1;
}

// the forms the part answered for, each with the relation it answered
KhwAnswered s_named[KHW_FORMS];

unsigned int s_names;

// 1 where `low` and `high` is already one of the forms the part answered for
int khw_named_already(unsigned long long low, unsigned long long high)
{
    for (unsigned int at = 0u; at < s_names; at += 1u)
    {
        if ((s_named[at].low == low) && (s_named[at].high == high))
        {
            return 1;
        }
    }
    return 0;
}

// The call queries the relation and the fields of `low` and `high`. Where the part answers a relation, the call records
// the encoding among the forms that the part answered for. It does so whether the table of the vendor names it or not.
// What the part answered belongs to the protocol, and only the file that the program writes at the end takes a name
// (P14). The return is 1 where the call recorded it
int khw_form_queried(unsigned long long low, unsigned long long high)
{
    if (khw_named_already(low, high) || (s_names == KHW_FORMS))
    {
        return 0;
    }
    KhwAnswered form;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &form, .bytes = sizeof(form), .val = 0);
    if (!khw_relation_queried(low, high, &form))
    {
        return 0;
    }
    khw_fields_queried(&form);
    s_named[s_names] = form;
    s_names += 1u;
    char relation[64];
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "    ");
        mmgr_line_put_columns(output_line, khw_relation_named(&form, 1, relation, sizeof(relation)), 14u);
        mmgr_line_put(output_line, " ");
        mmgr_line_hex(output_line, low, 16u);
        mmgr_line_put(output_line, " ");
        mmgr_line_hex(output_line, high, 16u);
        mmgr_line_put(output_line, "  ");
        mmgr_line_decimal(output_line, form.runs, 1u);
        mmgr_line_put(output_line, " runs, ");
        mmgr_line_decimal(output_line, form.survivors, 1u);
        mmgr_line_put(output_line, " surviving");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return 1;
}

int khw_run_answer(const char *ksc, const char *question, unsigned long long *value)
{
    static KscFile s_file;
    static KscRow s_row;
    int answered = 0;
    ksc_read(&s_file, ksc);
    KfileLinesWalk walk = {0};
    for (unsigned int line = 0u; line < s_file.lines; line += 1u)
    {
        const char *const text = kfile_lines_line(&s_file, &walk, line);
        if ((text != NULL) && ksc_row_read(text, "run", &s_row) &&
            (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_row.answer, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "answers", .ci = EMBED_FALSE)) &&
            (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = s_row.question, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = question, .ci = EMBED_FALSE)))
        {
            *value = s_row.value;
            answered = 1;
        }
    }
    kfile_lines_walk_end(&walk);
    ksc_free(&s_file);
    return answered;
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

// the max seeds a discover pass queries, the listing's and their variants together
#define KHW_SEEDS_MAX 4096u

// `low` and `high` added to the seeds `seed_low` and `seed_high`, `*count` of them, where neither the working set nor
// the seeds contain it already
static void khw_seed_added(unsigned long long *seed_low, unsigned long long *seed_high, unsigned int *count,
                           unsigned long long low, unsigned long long high)
{
    if (khw_named_already(low, high) || (*count == KHW_SEEDS_MAX))
    {
        return;
    }
    for (unsigned int at = 0u; at < *count; at += 1u)
    {
        if ((seed_low[at] == low) && (seed_high[at] == high))
        {
            return;
        }
    }
    seed_low[*count] = low;
    seed_high[*count] = high;
    *count += 1u;
}

// The runs of a memory seed. The reader of the listing (orior_sass_listing_seeds) writes them after the two words of
// the seed: `<L|S> <address first> <address bits> <offset first> <offset bits> <named low> <named high>`. The reader
// learned them from the text of the compiler's listing against its encodings. An offset of 0 bits is no run. `access`
// is '\0' where the line carries none.
//
// The two qualifier masks `<qualifier low> <qualifier high>` can come after. They hold the bits that tell apart the
// operations that the listing names under the key of the seed. Each is 0 where the line carries none
typedef struct
{
    char access;
    unsigned int address_first;
    unsigned int address_bits;
    unsigned int offset_first;
    unsigned int offset_bits;
    unsigned long long named_low;
    unsigned long long named_high;
    unsigned long long qualifier_low;
    unsigned long long qualifier_high;
} KhwSeedMemory;

// The runs at `*cursor` into `memory`. The return is 1, or 0 with `access` '\0' where the line carries none or a run
// lies past the two words
static int khw_seed_memory_read(const char **cursor, KhwSeedMemory *memory)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = memory, .bytes = sizeof(*memory), .val = 0);
    char access[2];
    KhwSeedMemory read;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &read, .bytes = sizeof(read), .val = 0);
    if (!line_word(cursor, access, sizeof(access)) || ((access[0] != 'L') && (access[0] != 'S')) ||
        !line_unsigned(cursor, &read.address_first) || !line_unsigned(cursor, &read.address_bits) ||
        !line_unsigned(cursor, &read.offset_first) || !line_unsigned(cursor, &read.offset_bits) ||
        !line_number(cursor, 1, &read.named_low) || !line_number(cursor, 1, &read.named_high))
    {
        return 0;
    }
    if ((read.address_bits == 0u) || (read.address_bits > 64u) || (read.address_first > 128u - read.address_bits) ||
        (read.offset_bits > 64u) || (read.offset_first > 128u - read.offset_bits))
    {
        return 0;
    }
    // the qualifier masks are both there or both 0
    if (!line_number(cursor, 1, &read.qualifier_low) || !line_number(cursor, 1, &read.qualifier_high))
    {
        read.qualifier_low = 0ULL;
        read.qualifier_high = 0ULL;
    }
    read.access = access[0];
    *memory = read;
    return 1;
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

// The guarded read of `question`, put at `low` and `high`, settled into `related`. A candidate whose plain read
// answered is at `plain_place` in `related`. A candidate whose plain read answered none has `plain_place` at `count`,
// and a guarded answer goes into a new place at `*found`. Where the key writes a predicate (`writes_predicate`), a
// copy that the guarded read does not replace keeps no relation (khw_relation_settled). The return is 1 where the
// guarded read answered
static int khw_guarded_settled(const RunQuestion *question, unsigned long long low, unsigned long long high,
                               unsigned int plain_place, unsigned int count, int writes_predicate, KhwAnswered *related,
                               unsigned int *found)
{
    KhwAnswered guarded;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &guarded, .bytes = sizeof(guarded), .val = 0);
    guarded.low = low;
    guarded.high = high;
    const int guarded_answered = khw_relation_of(question, &guarded, 1);
    if (plain_place < count)
    {
        (void)khw_relation_settled(&related[plain_place], 1, &guarded, guarded_answered, writes_predicate);
    }
    else if (guarded_answered)
    {
        related[*found] = guarded;
        *found += 1u;
    }
    return guarded_answered;
}

// The forms of the round that answered a relation, carried into `related`. The round has the `count` questions of the
// pool in their order, each put at the position with the encoding that `lows` and `highs` give.
//
// The call reads a frame candidate, where `frame` marks it, for its frame relation, and every other candidate against
// the register relations. A candidate can leave the second word as it was on every case, as a form that writes a
// predicate does. A copy of the second word answers the same. Such a candidate goes again in a round of its own, where
// P0 guards the store and the call reads it against the predicate relations. Then khw_relation_settled keeps one of
// the two reads. The return is the count related.
//
// In that round, the candidate writes P0 and combines PT. Its form in the machine file gives the bits of the two
// predicates (khw_predicates_kept). A candidate that answers no predicate relation there goes into one more guarded
// round, with the not bit of its form turned
static unsigned int khw_round_related(const unsigned long long *lows, const unsigned long long *highs, const int *frame,
                                      unsigned int count, KhwAnswered *related)
{
    // the place in `related` of the plain read of each candidate that goes again, or `count` where it read none
    static unsigned int s_again_related[SCHEDULER_ROUND_MAX];
    // the encoding of each candidate that goes again, with the predicates of its form in the machine file
    static unsigned long long s_again_low[SCHEDULER_ROUND_MAX];
    static unsigned long long s_again_high[SCHEDULER_ROUND_MAX];
    // the place of the not bit of each candidate that goes again, KHW_NOT_NONE where its form has none
    static unsigned int s_again_not[SCHEDULER_ROUND_MAX];
    // 1 for each candidate that goes again whose key writes a predicate in the machine file (khw_answer_predicate_kept)
    static unsigned char s_again_predicate[SCHEDULER_ROUND_MAX];
    // the place in the guarded round of each candidate that goes again with its not bit turned
    static unsigned int s_turned_again[SCHEDULER_ROUND_MAX];
    unsigned int found = 0u;
    unsigned int again = 0u;
    unsigned int again_none = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        KhwAnswered form;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &form, .bytes = sizeof(form), .val = 0);
        form.low = lows[at];
        form.high = highs[at];
        const int framed = (frame != NULL) && (frame[at] != 0);
        const int answered = framed ? khw_frame_of(&s_pool[at], &form) : khw_relation_of(&s_pool[at], &form, 0);
        if (answered)
        {
            related[found] = form;
            found += 1u;
        }
        if (!framed && khw_second_word_located(&s_pool[at]))
        {
            s_again_related[again] = answered ? (found - 1u) : count;
            s_again_low[again] = lows[at];
            s_again_high[again] = highs[at];
            (void)khw_predicates_kept(KHW_TURN_FIRST, &s_again_low[again], &s_again_high[again], &s_again_not[again]);
            s_again_predicate[again] = khw_answer_predicate_kept(lows[at]) ? 1u : 0u;
            again += 1u;
            again_none += answered ? 0u : 1u;
        }
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  round: ");
        mmgr_line_decimal(output_line, found, 1u);
        mmgr_line_put(output_line, " answered a relation, ");
        mmgr_line_decimal(output_line, count - found, 1u);
        mmgr_line_put(output_line, " answered none, ");
        mmgr_line_decimal(output_line, again_none, 1u);
        mmgr_line_put(output_line, " of those left the second word located");
        mmgr_line_put(output_line, (again_none != 0u) ? " and are put again with the store guarded by P0" : "");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    if (again == 0u)
    {
        return found;
    }
    // The round before took rows for each of these, at least the union's cases for each. The guarded round has room for
    // them all
    khw_round_emptied();
    khw_store_guarded(1);
    for (unsigned int at = 0u; at < again; at += 1u)
    {
        khw_pooled(s_probe_place, s_again_low[at], s_again_high[at], s_union_word, s_union_cases);
    }
    khw_store_guarded(0);
    khw_round_carried();
    unsigned int predicates = 0u;
    unsigned int turned = 0u;
    for (unsigned int at = 0u; at < again; at += 1u)
    {
        const int guarded_answered =
            khw_guarded_settled(&s_pool[at], s_again_low[at], s_again_high[at], s_again_related[at], count,
                                s_again_predicate[at] != 0u, related, &found);
        predicates += guarded_answered ? 1u : 0u;
        // a guarded read that answers none goes again with the not bit of its form turned
        if (!guarded_answered && khw_not_turned(s_again_not[at], &s_again_low[at], &s_again_high[at]))
        {
            s_turned_again[turned] = at;
            turned += 1u;
        }
    }
    unsigned int turned_answered = 0u;
    if (turned != 0u)
    {
        khw_round_emptied();
        khw_store_guarded(1);
        for (unsigned int place = 0u; place < turned; place += 1u)
        {
            const unsigned int at = s_turned_again[place];
            khw_pooled(s_probe_place, s_again_low[at], s_again_high[at], s_union_word, s_union_cases);
        }
        khw_store_guarded(0);
        khw_round_carried();
        for (unsigned int place = 0u; place < turned; place += 1u)
        {
            const unsigned int at = s_turned_again[place];
            turned_answered +=
                khw_guarded_settled(&s_pool[place], s_again_low[at], s_again_high[at], s_again_related[at], count,
                                    s_again_predicate[at] != 0u, related, &found)
                    ? 1u
                    : 0u;
        }
    }
    // A copy that no guarded read replaced, of a key that writes a predicate, keeps no relation. It leaves the related
    // forms, and the forms after it keep their order
    unsigned int settled = 0u;
    for (unsigned int at = 0u; at < found; at += 1u)
    {
        if ((related[at].anchor != (unsigned int)LADDER_ANCHOR_COUNT) ||
            (related[at].frame != (unsigned int)FRAME_RELATION_COUNT))
        {
            related[settled] = related[at];
            settled += 1u;
        }
    }
    found = settled;
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  round: ");
        mmgr_line_decimal(output_line, predicates + turned_answered, 1u);
        mmgr_line_put(output_line, " of the ");
        mmgr_line_decimal(output_line, again, 1u);
        mmgr_line_put(output_line, " put again answered a predicate relation, ");
        mmgr_line_decimal(output_line, turned_answered, 1u);
        mmgr_line_put(output_line, " of the ");
        mmgr_line_decimal(output_line, turned, 1u);
        mmgr_line_put(output_line, " put with the not bit turned");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return found;
}

// the line of a seed `form` that entered the working set
static void khw_seed_entered_printed(const KhwAnswered *form)
{
    char relation[64];
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "    seed ");
    mmgr_line_put_columns(output_line, khw_relation_named(form, 1, relation, sizeof(relation)), 14u);
    mmgr_line_put(output_line, " ");
    mmgr_line_hex(output_line, form->low, 16u);
    mmgr_line_put(output_line, " ");
    mmgr_line_hex(output_line, form->high, 16u);
    mmgr_line_put(output_line, "  discovered, its turns retained for a cross-check");
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
}

// the line of a round of `seeds` seeds, of which `entered` entered the working set
static void khw_seeds_printed(unsigned int seeds, unsigned int entered)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  seeds: ");
    mmgr_line_decimal(output_line, seeds, 1u);
    mmgr_line_put(output_line, " queried their relation, ");
    mmgr_line_decimal(output_line, entered, 1u);
    mmgr_line_put(output_line, " answered one and entered the working set");
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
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

// The wide seeds `lows` and `highs`, `count` of them. The call puts each seed in two questions in the wide kernel, side
// by side in one round. One question reads the low word of the answer and one reads the high word. A seed whose two
// questions answer a wide relation enters the working set as a discovered form. A seed that a form of the set answers
// for already enters nowhere.
//
// Where the kernel does not arrange, the call puts no seed. The return is the count that entered
static unsigned int khw_wide_round(const unsigned long long *lows, const unsigned long long *highs, unsigned int count)
{
    const unsigned int queried = ((count != 0u) && khw_wide_put(WIDE_LOW)) ? count : 0u;
    unsigned int entered = 0u;
    for (unsigned int first = 0u; first < queried;)
    {
        khw_round_emptied();
        unsigned int last = first;
        while ((last < queried) && khw_round_room(2u, s_union_cases))
        {
            (void)khw_wide_put(WIDE_LOW);
            khw_pooled(s_probe_place, lows[last], highs[last], s_union_word, s_union_cases);
            (void)khw_wide_put(WIDE_HIGH);
            khw_pooled(s_probe_place, lows[last], highs[last], s_union_word, s_union_cases);
            last += 1u;
        }
        (void)khw_wide_put(WIDE_NONE);
        khw_round_carried();
        for (unsigned int at = 0u; (at < (last - first)) && (s_names < KHW_FORMS); at += 1u)
        {
            KhwAnswered form;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &form, .bytes = sizeof(form), .val = 0);
            form.low = lows[first + at];
            form.high = highs[first + at];
            if (!khw_wide_of(&s_pool[2u * at], &s_pool[(2u * at) + 1u], &form) ||
                khw_form_was_for(s_named, s_names, &form))
            {
                continue;
            }
            form.phase = KHW_PHASE_DISCOVERED;
            s_named[s_names] = form;
            s_names += 1u;
            entered += 1u;
            khw_seed_entered_printed(&form);
        }
        khw_round_emptied();
        first = last;
    }
    (void)khw_wide_put(WIDE_NONE);
    khw_seeds_printed(queried, entered);
    return entered;
}

// The seeds of the wide frame round `lows` and `highs`, `count` of them (khw_wide_frame_seeded). Each round puts the
// unreached encoding first, then each seed, each in the low question and the high question of the wide kernel. Every
// question goes over the wide cases. A seed enters the working set as a discovered form where its
// two questions answer a relation of the frame in two words. Those two words are apart from the unreached encoding
// (khw_wide_frame_of). A seed that a form of the set
// answers for already enters nowhere.
//
// Where the kernel does not arrange, the call puts no seed. The return is the count that entered
static unsigned int khw_wide_frame_round(const unsigned long long *lows, const unsigned long long *highs,
                                         unsigned int count)
{
    const unsigned int queried = ((count != 0u) && khw_wide_put(WIDE_LOW)) ? count : 0u;
    unsigned int entered = 0u;
    khw_union_written();
    khw_wide_cases(1);
    for (unsigned int first = 0u; first < queried;)
    {
        khw_round_emptied();
        unsigned int last = first;
        for (unsigned int half = WIDE_LOW; half <= WIDE_HIGH; half += 1u)
        {
            (void)khw_wide_put(half);
            khw_pooled(s_probe_place, s_unreached_low, s_unreached_high, s_union_word, s_union_cases);
        }
        while ((last < queried) && khw_round_room(2u, s_union_cases))
        {
            for (unsigned int half = WIDE_LOW; half <= WIDE_HIGH; half += 1u)
            {
                (void)khw_wide_put(half);
                khw_pooled(s_probe_place, lows[last], highs[last], s_union_word, s_union_cases);
            }
            last += 1u;
        }
        (void)khw_wide_put(WIDE_NONE);
        // a round with room for the unreached encoding alone takes no seed, and the call stops
        if (last == first)
        {
            khw_round_emptied();
            break;
        }
        khw_round_carried();
        for (unsigned int at = 0u; (at < (last - first)) && (s_names < KHW_FORMS); at += 1u)
        {
            KhwAnswered form;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &form, .bytes = sizeof(form), .val = 0);
            form.low = lows[first + at];
            form.high = highs[first + at];
            if (!khw_wide_frame_of(&s_pool[2u * (at + 1u)], &s_pool[(2u * (at + 1u)) + 1u], &s_pool[0], &s_pool[1],
                                   &form) ||
                khw_form_was_for(s_named, s_names, &form))
            {
                continue;
            }
            form.phase = KHW_PHASE_DISCOVERED;
            s_named[s_names] = form;
            s_names += 1u;
            entered += 1u;
            khw_seed_entered_printed(&form);
        }
        khw_round_emptied();
        first = last;
    }
    khw_wide_cases(0);
    (void)khw_wide_put(WIDE_NONE);
    khw_seeds_printed(queried, entered);
    return entered;
}

// one seed of the listed frame round: the encoding and the qualifier masks that the listing gave with it. The address
// run that the listing names also comes with it
typedef struct
{
    unsigned long long low;
    unsigned long long high;
    unsigned long long qualifier_low;
    unsigned long long qualifier_high;
    unsigned int address_first;
    unsigned int address_bits;
} KhwListedSeed;

// The address run of the memory seed `memory` put into each frame load or store of the working set. The form has the
// key of `listed_low` and holds no address (khw_frame_address_listed). The kernel sets no address in the record
// register of a load, or in the index register of a store. Thus the registers pass cannot read the address through
// both, and the address comes from the listing.
//
// A void form that gains its address goes back to turned, and the registers pass reads it again. The return is the
// count of forms that gained an address
static unsigned int khw_listed_addresses_put(const KhwSeedMemory *memory, unsigned long long listed_low)
{
    const unsigned long long key = (1ULL << KHW_TURN_FIRST) - 1ULL;
    const unsigned int frame = (memory->access == 'L') ? (unsigned int)FRAME_LOAD : (unsigned int)FRAME_STORE;
    unsigned int put = 0u;
    for (unsigned int at = 0u; (memory->access != '\0') && (at < s_names); at += 1u)
    {
        KhwAnswered *const form = &s_named[at];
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

// the line of the forms of the working set that gained their address from the listing, `put` of them
static void khw_listed_addresses_printed(unsigned int put)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  listed addresses: ");
    mmgr_line_decimal(output_line, put, 1u);
    mmgr_line_put(output_line, " frame loads and stores of the working set took the address run of the listing");
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
}

// The seeds of the listed frame round, `count` of them (khw_frame_qualified_seeded). Each is the kept frame load or
// store with the qualifier bits of a listing seed. Each round puts the unreached encoding first, then each seed, over
// the frame cases.
//
// A seed that answers a frame relation enters the working set as a discovered form. It holds the qualifier runs of its
// masks and the address run of the listing (khw_frame_address_listed), and no other run. Those runs keep it apart from
// the kept form (khw_form_is_for). A seed that a form of the set answers for already enters nowhere. The return is the
// count that entered
static unsigned int khw_listed_frame_round(const KhwListedSeed *seeds, unsigned int count)
{
    static unsigned int s_pooled_at[SCHEDULER_ROUND_MAX];
    unsigned int entered = 0u;
    khw_frame_cases_written();
    for (unsigned int first = 0u; first < count;)
    {
        khw_round_emptied();
        const unsigned int nothing_at = khw_frame_pooled(s_unreached_low, s_unreached_high, s_frame_word, FRAME_CASES);
        unsigned int last = first;
        while ((last < count) && ((last - first) < SCHEDULER_ROUND_MAX) && khw_round_room(1u, FRAME_CASES))
        {
            s_pooled_at[last - first] = khw_frame_pooled(seeds[last].low, seeds[last].high, s_frame_word, FRAME_CASES);
            last += 1u;
        }
        // a round with room for the unreached encoding alone takes no seed, and the call stops
        if (last == first)
        {
            khw_round_emptied();
            break;
        }
        khw_round_carried();
        if (nothing_at < SCHEDULER_ROUND_MAX)
        {
            khw_frame_nothing_read(&s_pool[nothing_at]);
        }
        for (unsigned int at = 0u; (at < (last - first)) && (s_names < KHW_FORMS); at += 1u)
        {
            const KhwListedSeed *const seed = &seeds[first + at];
            KhwAnswered form;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &form, .bytes = sizeof(form), .val = 0);
            form.low = seed->low;
            form.high = seed->high;
            if ((s_pooled_at[at] >= SCHEDULER_ROUND_MAX) || !khw_frame_of(&s_pool[s_pooled_at[at]], &form))
            {
                continue;
            }
            khw_qualifiers_masked(&form, seed->qualifier_low, seed->qualifier_high);
            (void)khw_frame_address_listed(&form, seed->address_first, seed->address_bits);
            if (khw_form_was_for(s_named, s_names, &form))
            {
                continue;
            }
            form.phase = KHW_PHASE_DISCOVERED;
            s_named[s_names] = form;
            s_names += 1u;
            entered += 1u;
            khw_seed_entered_printed(&form);
        }
        khw_round_emptied();
        first = last;
    }
    khw_seeds_printed(count, entered);
    return entered;
}

// Every seed of the blob `name` of the run, with its relation queried from the top in the position. Each seed is a line
// `<low> <high>` in hex, as the reader of a listing of a vendor writes it (orior_sass_listing_seeds). The seed of the
// vendor's instruction set carries the mark T after its two words. A seed that
// answers a ladder relation enters the working set as a discovered form. Its fields stay for the turns and register
// passes, after a cross reads them. The call passes over a seed that answers none, or that is a form the part answered
// for.
//
// A seed goes with the own registers of the position, because the instruction of a listing names the registers of the
// compiler. The case words of the position lie in the registers of the kernel. The call writes into the seed the words
// that the own classified form of the kernel holds at its register fields, at the same fields. It sets each other
// register field in turn to the zero register that the part answered. The part reports whether the relation is true
// there.
//
// The seeds are the question that Q17 names, and the part answers it. No byte of the listing enters a form. The seeds
// go through the airlock in rounds, as any question does. The cross reads each, and the gate keeps its key unknown
// until a conference admits it (overseer.h). The return is the count that entered
unsigned int khw_seeds_queried(const char *name)
{
    const unsigned char *bytes = NULL;
    unsigned long long size = 0ULL;
    if (!qry_member_blob(name, &bytes, &size, NULL))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  khw_write: the run contains no seeds ");
            mmgr_line_put(output_line, name);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 0u;
    }
    // the kernel's own form, the position's encoding as classified, else the first classified form with operand runs
    const unsigned long long probe_low =
        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &s_kernel_text[s_probe_place * KHW_INSTRUCTION],
                   .width = MMGR_ENDIAN_64);
    const unsigned long long probe_high =
        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &s_kernel_text[s_probe_place * KHW_INSTRUCTION] + 8u,
                   .width = MMGR_ENDIAN_64);
    // the register fields of the layout of the instruction word. Each field is as wide as the last register that, as
    // the part answers, the code can name. The walk gives that answer in the .ksc (`register last`). Where the part
    // did not answer it, there are none, and the call uses the operand runs of the kernel. The turns found those runs
    // over two registers, and they reach only the bits that told the two apart
    static ContainerLayout s_container;
    const unsigned int register_bits = khw_register_bits(s_ksc_path);
    const int fields_read = (register_bits != 0u) && container_layout_read(&s_container, s_fields);
    const unsigned int zero = khw_fixed_register("zero");
    const KhwAnswered *kernel = NULL;
    for (unsigned int at = 0u; at < s_names; at += 1u)
    {
        const KhwAnswered *const form = &s_named[at];
        if ((form->phase != KHW_PHASE_CLASSIFIED) || (form->runs == 0u))
        {
            continue;
        }
        if ((kernel == NULL) || ((form->low == probe_low) && (form->high == probe_high)))
        {
            kernel = form;
        }
    }
    if (kernel == NULL)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(
                output_line,
                "  khw_write: no classified form contains the probe place's registers, and no seed is queried");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 0u;
    }
    // The seeds to query. Each seed of the listing goes in with the registers of the position in the register fields
    // that the form of the kernel covers. For each register field that the form does not cover, a copy goes in. The
    // copy has that field set to the zero register that the part answered (fixed zero, Open 6.2). Thus a source that
    // the form of the position does not hold adds nothing.
    //
    // The part decides which of these is a form. Where such a field holds no register, the reader of the vendor reads
    // the seed before the part
    static unsigned long long s_seed_low[KHW_SEEDS_MAX];
    static unsigned long long s_seed_high[KHW_SEEDS_MAX];
    unsigned int seeds = 0u;
    // the wide seeds: each seed of the listing with the registers of the pair at the places of the tuple
    // (khw_wide_seeded). A wide seed needs the register fields of the layout, because a run of the kernel's form can
    // reach only some bits of its field
    static unsigned long long s_wide_low[KHW_SEEDS_MAX];
    static unsigned long long s_wide_high[KHW_SEEDS_MAX];
    unsigned int wide_seeds = 0u;
    // the seeds of the wide frame round: each seed of the listing with the key of the kept load or store.
    // `khw_wide_frame_seeded` arranges them from that form. A seed with the mark T, from the vendor's instruction set,
    // goes in as it is
    static unsigned long long s_wide_frame_low[KHW_SEEDS_MAX];
    static unsigned long long s_wide_frame_high[KHW_SEEDS_MAX];
    unsigned int wide_frame_seeds = 0u;
    // the seeds of the listed frame round. Each is a memory seed whose qualifier masks hold a bit. It goes in as the
    // kept frame load or store with those bits from the listing (khw_frame_qualified_seeded)
    static KhwListedSeed s_listed[KHW_SEEDS_MAX];
    unsigned int listed = 0u;
    unsigned int addresses_put = 0u;
    char line[256];
    unsigned long long next = 0ULL;
    while ((seeds < KHW_SEEDS_MAX) && line_read(bytes, size, &next, line, sizeof(line)))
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
        addresses_put += khw_listed_addresses_put(&memory, listed_low);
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
                khw_run_write(&low, &high, first, last, khw_run_read(probe_low, probe_high, first, last));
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
        khw_seed_added(s_seed_low, s_seed_high, &seeds, pointed_low, pointed_high);
        for (unsigned int at = 0u; (zero != KHW_FIXED_NONE) && (at < opens); at += 1u)
        {
            unsigned long long zeroed_low = low;
            unsigned long long zeroed_high = high;
            khw_run_write(&zeroed_low, &zeroed_high, open_first[at], open_last[at], zero);
            (void)khw_seed_memory_pointed(&zeroed_low, &zeroed_high, listed_low, listed_high, &memory, field_first,
                                          field_last, fields);
            khw_seed_added(s_seed_low, s_seed_high, &seeds, zeroed_low, zeroed_high);
        }
        unsigned long long variant_low[KHW_WIDE_VARIANTS];
        unsigned long long variant_high[KHW_WIDE_VARIANTS];
        const unsigned int variants = (fields != 0u)
                                          ? khw_wide_seeded(kernel, field_first, field_last, fields, listed_low,
                                                            listed_high, zero, variant_low, variant_high)
                                          : 0u;
        for (unsigned int at = 0u; at < variants; at += 1u)
        {
            khw_seed_added(s_wide_low, s_wide_high, &wide_seeds, variant_low[at], variant_high[at]);
        }
        unsigned long long frame_low = listed_low;
        unsigned long long frame_high = listed_high;
        unsigned int frame_relation = WIDE_RELATION_COUNT;
        if (table || khw_wide_frame_seeded(&frame_low, &frame_high, &frame_relation))
        {
            khw_seed_added(s_wide_frame_low, s_wide_frame_high, &wide_frame_seeds, frame_low, frame_high);
        }
        unsigned long long qualified_low = listed_low;
        unsigned long long qualified_high = listed_high;
        int listed_already = 0;
        if (khw_frame_qualified_seeded(&qualified_low, &qualified_high, memory.qualifier_low, memory.qualifier_high))
        {
            for (unsigned int at = 0u; at < listed; at += 1u)
            {
                listed_already =
                    listed_already || ((s_listed[at].low == qualified_low) && (s_listed[at].high == qualified_high));
            }
            listed_already = listed_already || khw_named_already(qualified_low, qualified_high);
            if (!listed_already && (listed < KHW_SEEDS_MAX))
            {
                s_listed[listed].low = qualified_low;
                s_listed[listed].high = qualified_high;
                s_listed[listed].qualifier_low = memory.qualifier_low;
                s_listed[listed].qualifier_high = memory.qualifier_high;
                s_listed[listed].address_first = memory.address_first;
                s_listed[listed].address_bits = memory.address_bits;
                listed += 1u;
            }
        }
    }
    // the seeds queried in rounds, as many to a round as its rows hold, over the cases of the union at the position.
    // The call reads each for its relation, and one that answers a relation enters the working set as discovered
    khw_union_written();
    unsigned int entered = 0u;
    khw_plan_passed("seed", (unsigned long long)seeds);
    for (unsigned int first = 0u; first < seeds;)
    {
        khw_round_emptied();
        unsigned int last = first;
        while ((last < seeds) && khw_round_room(1u, s_union_cases))
        {
            khw_pooled(s_probe_place, s_seed_low[last], s_seed_high[last], s_union_word, s_union_cases);
            last += 1u;
        }
        khw_round_carried();
        static KhwAnswered s_seed_related[SCHEDULER_ROUND_MAX];
        const unsigned int related =
            khw_round_related(s_seed_low + first, s_seed_high + first, NULL, last - first, s_seed_related);
        for (unsigned int at = 0u; (at < related) && (s_names < KHW_FORMS); at += 1u)
        {
            KhwAnswered form = s_seed_related[at];
            // a seed the set's form answers for already, a turn of it, is that form, and enters nowhere
            if (khw_form_was_for(s_named, s_names, &form))
            {
                continue;
            }
            form.phase = KHW_PHASE_DISCOVERED;
            s_named[s_names] = form;
            s_names += 1u;
            entered += 1u;
            khw_seed_entered_printed(&form);
        }
        khw_round_emptied();
        first = last;
    }
    khw_seeds_printed(seeds, entered);
    khw_listed_addresses_printed(addresses_put);
    const unsigned int wide_entered = khw_wide_round(s_wide_low, s_wide_high, wide_seeds);
    const unsigned int wide_frame_entered = khw_wide_frame_round(s_wide_frame_low, s_wide_frame_high, wide_frame_seeds);
    return entered + wide_entered + wide_frame_entered + khw_listed_frame_round(s_listed, listed);
}

// Every form that the part answered for, widened. The call turns each bit outside the runs of its operands, its key and
// the word of the scheduler. It queries the relation of the turned encoding from the top. The run of an operand is one
// with a place in the tuple of the relation. A run that carries no word of the tuple is no operand of the relation, and
// the call turns its bits as any other bits.
//
// A pass turns at max KHW_FORMS encodings, those of the newest form first. A form that the set gained last is the
// frontier of the widen step. The turns of an older form, which R already answers, fill the rest of the pass. The
// relation of each turned encoding waits on no other answer, and the call puts as many to a round as its rows hold.
//
// A turned encoding that answers as the form that it came from is that form (khw_form_is_for), and enters the set
// nowhere. Only one that answers another relation is a form of its own, such as an add with its negate bits turned.
// Where `discover` is 0, the call then queries the fields of each one that answered a relation. Where it is not 0, the
// call keeps it with its fields not queried. A cross-check can then read its turns before a later pass queries them
// from the part. The part could hang on an encoding that the vendor calls illegal.
//
// Only a classified form is a source of a widen step. A form still short of its operand runs would widen on bits that
// its register-runs did not yet sort from the operands. The return is the count found this round
unsigned int khw_widened(unsigned int from, int discover)
{
    const unsigned int until = s_names;
    unsigned int found = 0u;
    // every turned encoding that has no answer yet, each once, and whether it came from a frame form. The call puts the
    // encodings of a frame form whole over the cases of the frame, and reads them against the relations of the frame
    static unsigned long long s_turned_low[KHW_FORMS];
    static unsigned long long s_turned_high[KHW_FORMS];
    static int s_turned_frame[KHW_FORMS];
    unsigned int turned = 0u;
    for (unsigned int at = until; at > from; at -= 1u)
    {
        const KhwAnswered form = s_named[at - 1u];
        const int framed = (form.frame != (unsigned int)FRAME_RELATION_COUNT);
        if ((discover != 0) && (form.phase != KHW_PHASE_CLASSIFIED))
        {
            continue;
        }
        for (unsigned int bit = KHW_TURN_FIRST; (bit <= KHW_TURN_LAST) && (turned < KHW_FORMS); bit += 1u)
        {
            int inside = 0;
            for (unsigned int run = 0u; run < form.runs; run += 1u)
            {
                inside = inside ||
                         ((form.place[run] != KHW_PLACE_NONE) && (bit >= form.first[run]) && (bit <= form.last[run]));
            }
            unsigned long long low = form.low;
            unsigned long long high = form.high;
            khw_run_write(&low, &high, bit, bit, khw_run_read(low, high, bit, bit) ^ 1ULL);
            int seen = inside || khw_named_already(low, high);
            for (unsigned int other = 0u; (other < turned) && !seen; other += 1u)
            {
                seen = (s_turned_low[other] == low) && (s_turned_high[other] == high);
            }
            if (!seen)
            {
                s_turned_low[turned] = low;
                s_turned_high[turned] = high;
                s_turned_frame[turned] = framed;
                turned += 1u;
            }
        }
    }
    khw_union_written();
    unsigned int frame_cases = 0u;
    const unsigned int (*const frame_word)[2] = khw_frame_cases(&frame_cases);
    static KhwAnswered s_related[SCHEDULER_ROUND_MAX];
    for (unsigned int first = 0u; first < turned;)
    {
        khw_round_emptied();
        unsigned int last = first;
        while ((last < turned) && khw_round_room(1u, (s_turned_frame[last] != 0) ? frame_cases : s_union_cases))
        {
            if (s_turned_frame[last] != 0)
            {
                khw_frame_pooled(s_turned_low[last], s_turned_high[last], frame_word, frame_cases);
            }
            else
            {
                khw_pooled(s_probe_place, s_turned_low[last], s_turned_high[last], s_union_word, s_union_cases);
            }
            last += 1u;
        }
        khw_round_carried();
        const unsigned int related = khw_round_related(s_turned_low + first, s_turned_high + first,
                                                       s_turned_frame + first, last - first, s_related);
        khw_round_emptied();
        for (unsigned int at = 0u; (at < related) && (s_names < KHW_FORMS); at += 1u)
        {
            KhwAnswered form = s_related[at];
            // a turn the set's form answers for already is that form, and enters nowhere
            if (khw_form_was_for(s_named, s_names, &form))
            {
                continue;
            }
            if (discover == 0)
            {
                khw_fields_queried(&form);
            }
            s_named[s_names] = form;
            s_names += 1u;
            found += 1u;
            char relation[64];
            khw_relation_named(&form, 1, relation, sizeof(relation));
            if (discover != 0)
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "    ");
                mmgr_line_put_columns(output_line, relation, 14u);
                mmgr_line_put(output_line, " ");
                mmgr_line_hex(output_line, form.low, 16u);
                mmgr_line_put(output_line, " ");
                mmgr_line_hex(output_line, form.high, 16u);
                mmgr_line_put(output_line, "  discovered, its turns retained for a cross-check");
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
            else
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "    ");
                mmgr_line_put_columns(output_line, relation, 14u);
                mmgr_line_put(output_line, " ");
                mmgr_line_hex(output_line, form.low, 16u);
                mmgr_line_put(output_line, " ");
                mmgr_line_hex(output_line, form.high, 16u);
                mmgr_line_put(output_line, "  ");
                mmgr_line_decimal(output_line, form.runs, 1u);
                mmgr_line_put(output_line, " runs, ");
                mmgr_line_decimal(output_line, form.survivors, 1u);
                mmgr_line_put(output_line, " surviving");
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
        }
        first = last;
    }
    return found;
}
