// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// writings.cu: the writings of the part (Open 1). The forms of the machine file put at the probe place and read against
// every relation. Then the arrangements of the .kdm and of the descent written from the writings found and put at their
// operator's link. Last, the ruleset's words of one precept looked for among the writings found
#include "../../../../../../../includes/platform/platform.h"
#include "../../gate/descent_placed.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "identity_internal.h"
#include "memoria_operor/memoria_operor.h"

// the cases a form goes over, one thread each, and the relations the mode reads a form against
#define WRITINGS_CASES 256u
#define WRITINGS_RELATIONS 64u

// the questions of one round at max. A question holds every case the channel can carry and is near 160 KB
#define WRITINGS_ROUND 64u

// the bytes of a form's text with its places filled, its terminator among them
#define WRITINGS_TEXT 256u

// the bytes of one instruction's encoding
#define WRITINGS_ENCODING 16u

// a put or a writing that is not
#define WRITINGS_NONE 0xffffffffu

#define WRITINGS_ANCHOR_TEXT(name_, text_, words_, measured_) text_,
#define WRITINGS_ANCHOR_WORDS(name_, text_, words_, measured_) words_,
#define WRITINGS_PRECEPT_TEXT(name_, text_, arity_) text_,
#define WRITINGS_PRECEPT_ARITY(name_, text_, arity_) arity_,
static const char *const s_writings_anchor_text[] = {LADDER_ANCHORS(WRITINGS_ANCHOR_TEXT)};
static const unsigned int s_writings_anchor_words[] = {LADDER_ANCHORS(WRITINGS_ANCHOR_WORDS)};
static const char *const s_writings_precept_text[] = {PRECEPTS(WRITINGS_PRECEPT_TEXT)};
static const unsigned int s_writings_precept_arity[] = {PRECEPTS(WRITINGS_PRECEPT_ARITY)};
#undef WRITINGS_ANCHOR_TEXT
#undef WRITINGS_ANCHOR_WORDS
#undef WRITINGS_PRECEPT_TEXT
#undef WRITINGS_PRECEPT_ARITY

// What the mode reads a form against: a relation of the ladder, which ladder_answer answers, or a precept of the
// alphabet, which precept_applied answers. Then the word it gives each case
struct WritingsRelation
{
    const char *name;
    int precept;
    unsigned int which;
    unsigned int expected[WRITINGS_CASES];
};

// One form put at the probe place: its row of the blob, its truth table and the assignment of its register sources.
// Then its text and its encoding, and 1 where the part answered every case. Then a bit for each relation that it gave
// every case the word of, and the reason where it did not run
struct WritingsPut
{
    unsigned int row;
    unsigned int value;
    unsigned int assignment;
    char text[WRITINGS_TEXT];
    unsigned char encoding[WRITINGS_ENCODING];
    int encoded;
    int ran;
    unsigned long long agreed;
    char refused[128];
};

// What the mode holds while it runs. The rows of the blob and the puts, each a cell of the temporary tier taken once
// at its count. The cases and the relations. The first put that gives every case each precept's word, WRITINGS_NONE
// where none does. The registers of the case's two words and of zero. Then the tables, the queries counted, and
// whether the run is dry
struct WritingsHeld
{
    WritingsBlobRow *row;
    unsigned long long row_count;
    WritingsPut *put;
    unsigned long long put_count;
    unsigned int case_word[WRITINGS_CASES][2];
    unsigned int cases;
    WritingsRelation relation[WRITINGS_RELATIONS];
    unsigned int relations;
    unsigned int found[PRECEPT_COUNT];
    IdentityName first;
    IdentityName second;
    IdentityName zero;
    RunWritten writings;
    RunWritten chains;
    RunWritten descent;
    RunWritten krs;
    unsigned long long queries;
    int dry;
};

static WritingsHeld s_writings;

// a line on the output stream: the mode's name, then `first`, then `second`
static void writings_said(const char *first, const char *second)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "orior_klq_identity writings: ");
    mmgr_line_put(output_line, first);
    mmgr_line_put(output_line, second);
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
}

// 1 where the ladder's relation `anchor` follows from two words. A measure's answer is the system's, and no form gives
// it. A relation of other than two words does not fit the two words of a case
static int writings_anchor_fits(unsigned int anchor)
{
    return (s_ladder_measured[anchor] == 0) && (s_writings_anchor_words[anchor] == 2u);
}

// The cases each form goes over. The ladder's own two-word cases come first. Then the words that a width turns on,
// against the counts that a shift turns on. Then words drawn as chain_build draws its sweep, to fill the cases. The
// ladder's cases are small words, and a form can agree with a relation on small words alone. The drawn words tell such
// a form apart
static void writings_cases(WritingsHeld *held)
{
    static const unsigned int s_edge_words[] = {0u, 1u, 0x7fffffffu, 0x80000000u, 0xffffffffu};
    static const unsigned int s_edge_counts[] = {0u, 1u, 31u, 32u, 33u, 0xffffffffu};
    held->cases = 0u;
    for (unsigned int at = 0u; (at < LADDER_CASE_COUNT) && (held->cases < WRITINGS_CASES); at += 1u)
    {
        const LadderQuestion *const question = &s_ladder_cases[at];
        if (writings_anchor_fits(question->anchor) && (question->words == 2u))
        {
            held->case_word[held->cases][0] = question->word[0];
            held->case_word[held->cases][1] = question->word[1];
            held->cases += 1u;
        }
    }
    for (unsigned int word = 0u; word < (sizeof(s_edge_words) / sizeof(s_edge_words[0])); word += 1u)
    {
        for (unsigned int count = 0u; count < (sizeof(s_edge_counts) / sizeof(s_edge_counts[0])); count += 1u)
        {
            if (held->cases < WRITINGS_CASES)
            {
                held->case_word[held->cases][0] = s_edge_words[word];
                held->case_word[held->cases][1] = s_edge_counts[count];
                held->cases += 1u;
            }
        }
    }
    unsigned int state = 0x9e3779b9u;
    while (held->cases < WRITINGS_CASES)
    {
        held->case_word[held->cases][0] = ladder_swept(&state);
        held->case_word[held->cases][1] = ladder_swept(&state);
        held->cases += 1u;
    }
}

// The relations the mode reads a form against, each with the word it gives every case. Every ladder relation that
// follows from two words comes first. Then every precept that carries a word from one word or two. NOP, ERR and the
// branches carry none
static void writings_relations(WritingsHeld *held)
{
    held->relations = 0u;
    for (unsigned int anchor = 0u; anchor < LADDER_ANCHOR_COUNT; anchor += 1u)
    {
        if (writings_anchor_fits(anchor) && (held->relations < WRITINGS_RELATIONS))
        {
            WritingsRelation *const relation = &held->relation[held->relations];
            relation->name = s_writings_anchor_text[anchor];
            relation->precept = 0;
            relation->which = anchor;
            held->relations += 1u;
        }
    }
    for (unsigned int precept = 0u; precept < PRECEPT_COUNT; precept += 1u)
    {
        const int carries = (precept != PRECEPT_NOP) && (precept != PRECEPT_ERR) && (precept != PRECEPT_BRA) &&
                            (precept != PRECEPT_JCC) && (s_writings_precept_arity[precept] != 0u);
        if (carries && (held->relations < WRITINGS_RELATIONS))
        {
            WritingsRelation *const relation = &held->relation[held->relations];
            relation->name = s_writings_precept_text[precept];
            relation->precept = 1;
            relation->which = precept;
            held->relations += 1u;
        }
    }
    for (unsigned int at = 0u; at < held->relations; at += 1u)
    {
        WritingsRelation *const relation = &held->relation[at];
        for (unsigned int each = 0u; each < held->cases; each += 1u)
        {
            const unsigned int *const word = held->case_word[each];
            unsigned int answered = 0u;
            if (relation->precept)
            {
                // a precept's index is below PRECEPT_COUNT, which an unsigned char holds
                answered = precept_applied((unsigned char)relation->which, word[0], word[1]);
            }
            else
            {
                (void)ladder_answer(relation->which, word, 2u, &answered);
            }
            relation->expected[each] = answered;
        }
    }
}

// the source `source` of an assignment, a number in base three with the first source its lowest digit. 0 is the first
// word, 1 the second and 2 zero
static unsigned int writings_digit(unsigned int assignment, unsigned int source)
{
    for (unsigned int at = 0u; at < source; at += 1u)
    {
        assignment /= 3u;
    }
    return assignment % 3u;
}

// the assignment that gives the first source the first word, the second source the second, and zero to each past them
static unsigned int writings_in_order(unsigned int sources)
{
    unsigned int assignment = 0u;
    unsigned int place = 1u;
    for (unsigned int source = 0u; source < sources; source += 1u)
    {
        assignment += ((source == 0u) ? 0u : ((source == 1u) ? 1u : 2u)) * place;
        place *= 3u;
    }
    return assignment;
}

// 1 where `assignment` gives a source the digit `digit`
static int writings_reads(unsigned int assignment, unsigned int sources, unsigned int digit)
{
    int reads = 0;
    for (unsigned int source = 0u; source < sources; source += 1u)
    {
        reads = reads || (writings_digit(assignment, source) == digit);
    }
    return reads;
}

// the count of assignments of a row with `sources` register sources
static unsigned int writings_assignments(unsigned int sources)
{
    unsigned int assignments = 1u;
    for (unsigned int source = 0u; source < sources; source += 1u)
    {
        assignments *= 3u;
    }
    return assignments;
}

// 1 where the search puts `row` with the truth table `value` and the assignment `assignment`. A row that holds a truth
// table goes with every value of it and its sources in order. A table over three inputs holds every order of them. Any
// other row goes with every assignment of the two words and zero that gives both words, and in order
static int writings_kept(const WritingsBlobRow *row, unsigned int assignment)
{
    const int in_order = assignment == writings_in_order(row->sources);
    const int both = writings_reads(assignment, row->sources, 0u) && writings_reads(assignment, row->sources, 1u);
    return in_order || ((row->table == 0u) && both);
}

// The text of `row` onto `line`, each place filled. The result `{0}` is `result`. Each register source `{n}` is the
// name of its digit in `assignment` from `given`. The truth table `{t}` is `value`
static void writings_filled(const WritingsBlobRow *row, unsigned int value, unsigned int assignment,
                            const char *result, const char *const *given, VerbaLinea *line)
{
    const char *walk = row->text;
    const char *const end =
        row->text + EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = row->text, .cap = sizeof(row->text));
    while (walk < end)
    {
        const char *const brace = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = walk, .cap = (size_t)(end - walk),
                                             .byte = (unsigned char)'{');
        const char *const cut = (brace != NULL) ? brace : end;
        (void)mmgr_line_put_n(line, walk, (size_t)(cut - walk));
        walk = cut;
        if (brace == NULL)
        {
            continue;
        }
        const char place = ((brace + 2) < end) && (brace[2] == '}') ? brace[1] : '\0';
        const int source_place =
            (place >= WRITINGS_BLOB_SOURCE) && (place < (char)(WRITINGS_BLOB_SOURCE + WRITINGS_BLOB_SOURCES));
        if ((place != WRITINGS_BLOB_RESULT) && (place != WRITINGS_BLOB_TABLE) && !source_place)
        {
            mmgr_line_ch(line, '{');
            walk = brace + 1;
            continue;
        }
        if (place == WRITINGS_BLOB_RESULT)
        {
            mmgr_line_put(line, result);
        }
        else if (place == WRITINGS_BLOB_TABLE)
        {
            mmgr_line_put(line, "0x");
            mmgr_line_hex(line, value, 2u);
        }
        else
        {
            // a source's place is a digit from WRITINGS_BLOB_SOURCE on, below WRITINGS_BLOB_SOURCES
            const unsigned int source = (unsigned int)(place - WRITINGS_BLOB_SOURCE);
            mmgr_line_put(line, given[writings_digit(assignment, source)]);
        }
        walk = brace + 3;
    }
}

// the word of the row `run answers <k> <question>` of the .ksc at `ksc` whose question is `question`, or `none`
static unsigned int writings_ksc_word(const char *ksc, const char *question, unsigned int none)
{
    KscFile file = {};
    static KscRow s_row;
    unsigned int word = none;
    ksc_read(&file, ksc);
    KfileLinesWalk walk = {};
    for (unsigned int at = 0u; at < file.lines; at += 1u)
    {
        if (ksc_row_read(kfile_lines_line(&file, &walk, at), "run", &s_row) && identity_same(s_row.answer, "answers") &&
            identity_same(s_row.question, question))
        {
            // the row's word is a place or a register, at max eight hex digits
            word = (unsigned int)s_row.value;
        }
    }
    kfile_lines_walk_end(&walk);
    ksc_free(&file);
    return word;
}

// The rows of the blob `name` and the puts of each, into `held`, each a cell taken once at its count. The call counts
// the puts first. 1, or 0 where the run holds no such blob or the pool cannot meet a cell
static int writings_puts_taken(const char *name, WritingsHeld *held)
{
    const unsigned char *blob = NULL;
    unsigned long long blob_size = 0ULL;
    if (!qry_member_blob(name, &blob, &blob_size, NULL) || (blob_size < sizeof(WritingsBlobRow)))
    {
        return 0;
    }
    const unsigned long long row_count = blob_size / sizeof(WritingsBlobRow);
    held->row = (WritingsBlobRow *)platform_cell_cleared(row_count, sizeof(WritingsBlobRow),
                                                         platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (held->row == NULL)
    {
        return 0;
    }
    // the blob's rows are its bytes, which a size_t counts
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = held->row, .src = blob,
               .bytes = (size_t)(row_count * sizeof(WritingsBlobRow)));
    held->row_count = row_count;
    unsigned long long count = 0ULL;
    for (unsigned long long at = 0ULL; at < row_count; at += 1ULL)
    {
        WritingsBlobRow *const row = &held->row[at];
        row->text[sizeof(row->text) - 1u] = '\0';
        row->sources = (row->sources <= WRITINGS_BLOB_SOURCES) ? row->sources : 0u;
        const unsigned int values = (row->table != 0u) ? 256u : 1u;
        const unsigned int assignments = writings_assignments(row->sources);
        for (unsigned int assignment = 0u; (row->sources != 0u) && (assignment < assignments); assignment += 1u)
        {
            count += writings_kept(row, assignment) ? values : 0ULL;
        }
    }
    held->put = (WritingsPut *)platform_cell_cleared((count != 0ULL) ? count : 1ULL, sizeof(WritingsPut),
                                                     platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (held->put == NULL)
    {
        return 0;
    }
    const char *const given[3] = {held->first.text, held->second.text, held->zero.text};
    for (unsigned long long at = 0ULL; at < row_count; at += 1ULL)
    {
        const WritingsBlobRow *const row = &held->row[at];
        const unsigned int values = (row->table != 0u) ? 256u : 1u;
        const unsigned int assignments = writings_assignments(row->sources);
        for (unsigned int assignment = 0u; (row->sources != 0u) && (assignment < assignments); assignment += 1u)
        {
            for (unsigned int value = 0u; writings_kept(row, assignment) && (value < values); value += 1u)
            {
                WritingsPut *const put = &held->put[held->put_count];
                // a row's place among the rows is far below 2^32
                put->row = (unsigned int)at;
                put->value = value;
                put->assignment = assignment;
                VerbaLinea text_line = mmgr_line_over(put->text, sizeof(put->text));
                writings_filled(row, value, assignment, held->second.text, given, &text_line);
                (void)mmgr_line_finish(&text_line);
                held->put_count += 1ULL;
            }
        }
    }
    return 1;
}

// 1 where `refused`, what the carrier reported, notes a dry run
static int writings_dry(const char *refused)
{
    return EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = refused, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                      .other = "skipped dry", .ci = EMBED_FALSE);
}

// The puts from `first`, `count` of them, assembled, each put as one encoding at `probe` of `kernel` and read. Each put
// that ran gets the relations it gives every case the word of
static void writings_round(const char *machine_path, const IdentityCode *kernel, unsigned int probe,
                           unsigned int registers, const RunQuestion *question, unsigned long long first,
                           unsigned int count, PlatformArray *questions, WritingsHeld *held)
{
    const char *texts[WRITINGS_ROUND];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        texts[at] = held->put[first + at].text;
    }
    PlatformArray codes;
    platform_array_begun(&codes, sizeof(IdentityCode), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    vendor_assembled(machine_path, texts, count, &codes);
    IdentityCode variants[WRITINGS_ROUND];
    unsigned int places[WRITINGS_ROUND];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        WritingsPut *const put = &held->put[first + at];
        identity_code_begun(&variants[at], PLATFORM_TIER_TEMPORARY);
        places[at] = probe;
        const IdentityCode *const code = (const IdentityCode *)platform_array_at(&codes, at);
        put->encoded = (code != NULL) && (code->count == WRITINGS_ENCODING);
        if (!put->encoded)
        {
            (void)identity_name_set(put->refused, sizeof(put->refused), "unassembled", PLATFORM_TEXT_TO_TERMINATOR);
            continue;
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = put->encoding, .src = code->cell, .bytes = WRITINGS_ENCODING);
        (void)identity_code_copied(&variants[at], kernel);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = (unsigned char *)variants[at].cell + (probe * WRITINGS_ENCODING),
                   .src = put->encoding, .bytes = WRITINGS_ENCODING);
    }
    identity_codes_ended(&codes);
    cuts_queried(variants, count, NULL, places, question, &held->queries, registers, questions);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        WritingsPut *const put = &held->put[first + at];
        const RunQuestion *const answer = (const RunQuestion *)platform_array_at(questions, at);
        platform_array_ended(&variants[at]);
        if (!put->encoded || (answer == NULL))
        {
            continue;
        }
        if (answer->outcome != RUN_ANSWERED)
        {
            VerbaLinea refused_line = mmgr_line_over(put->refused, sizeof(put->refused));
            mmgr_line_put(&refused_line, "refused ");
            mmgr_line_put(&refused_line, answer->refused);
            (void)mmgr_line_finish(&refused_line);
            held->dry = held->dry || writings_dry(answer->refused);
            continue;
        }
        put->ran = 1;
        for (unsigned int relation = 0u; relation < held->relations; relation += 1u)
        {
            int agreed = 1;
            for (unsigned int each = 0u; agreed && (each < held->cases); each += 1u)
            {
                agreed = (answer->answered[each] & 0xffffffffULL) == held->relation[relation].expected[each];
            }
            held->put[first + at].agreed |= agreed ? (1ULL << relation) : 0ULL;
        }
    }
}

// Each put that ran, written onto the table writings.txt with the relations it gives every case the word of. Then each
// relation's count of writings and its first. The first put of each precept goes into `held->found`. A precept of one
// operand takes the first put that reads no second word
static void writings_written(WritingsHeld *held)
{
    for (unsigned int precept = 0u; precept < PRECEPT_COUNT; precept += 1u)
    {
        held->found[precept] = WRITINGS_NONE;
    }
    VerbaLinea *const line = &held->writings.text.line;
    for (unsigned long long at = 0ULL; at < held->put_count; at += 1ULL)
    {
        const WritingsPut *const put = &held->put[at];
        mmgr_line_put(line, put->text);
        mmgr_line_ch(line, '\t');
        mmgr_line_put(line, put->ran ? "ran" : ((put->refused[0] != '\0') ? put->refused : "not put"));
        for (unsigned int relation = 0u; relation < held->relations; relation += 1u)
        {
            if ((put->agreed & (1ULL << relation)) == 0ULL)
            {
                continue;
            }
            mmgr_line_ch(line, ' ');
            mmgr_line_put(line, held->relation[relation].name);
            const WritingsRelation *const read = &held->relation[relation];
            const unsigned int sources = held->row[put->row].sources;
            const int fits = read->precept && ((s_writings_precept_arity[read->which] == 2u) ||
                                               !writings_reads(put->assignment, sources, 1u));
            if (fits && (held->found[read->which] == WRITINGS_NONE))
            {
                // a put's place among the puts is far below 2^32
                held->found[read->which] = (unsigned int)at;
            }
        }
        mmgr_line_ch(line, '\n');
    }
    for (unsigned int relation = 0u; relation < held->relations; relation += 1u)
    {
        unsigned long long count = 0ULL;
        unsigned long long first = WRITINGS_NONE;
        for (unsigned long long at = 0ULL; at < held->put_count; at += 1ULL)
        {
            const int agreed = (held->put[at].agreed & (1ULL << relation)) != 0ULL;
            count += agreed ? 1ULL : 0ULL;
            first = (agreed && (first == WRITINGS_NONE)) ? at : first;
        }
        mmgr_line_put(line, "relation ");
        mmgr_line_put(line, held->relation[relation].name);
        mmgr_line_put(line, ": ");
        mmgr_line_decimal(line, count, 1u);
        mmgr_line_put(line, " writings");
        mmgr_line_put(line, (first != WRITINGS_NONE) ? ", the first " : "");
        mmgr_line_put(line, (first != WRITINGS_NONE) ? held->put[first].text : "");
        mmgr_line_ch(line, '\n');
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_columns(output_line, held->relation[relation].name, 10u);
        mmgr_line_put(output_line, " ");
        mmgr_line_decimal(output_line, count, 1u);
        mmgr_line_put(output_line, " writings");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

// The arrangement `tree` written from the writings found onto `out`, a line a node. Each node is the first writing of
// its precept, its result the register of its own numbered from `next` on, and the root's `to`. A source of the first
// word is the node's left child, of the second its right, and zero is `zero`. A leaf is the operand at its place of
// the `count` at `operands`, zero for a word of zeroes and `ones` for a word of ones. 1, or 0 and nothing put where a
// precept has no writing found
static int writings_arrangement_written(const WritingsHeld *held, const Ruleset *sass, const PreceptTree *tree,
                                        const char *const *operands, unsigned int count, const char *ones,
                                        const char *to, unsigned int next, PlatformText *out)
{
    IdentityName lines[PRECEPT_NODES];
    PlatformText written;
    identity_text_begun(&written);
    int whole = 1;
    for (unsigned int at = 0u; whole && (at < tree->count); at += 1u)
    {
        const PreceptNode node = tree->node[at];
        const unsigned int found = (node.precept < PRECEPT_COUNT) ? held->found[node.precept] : WRITINGS_NONE;
        if (found == WRITINGS_NONE)
        {
            whole = 0;
            continue;
        }
        if ((at + 1u) == tree->count)
        {
            (void)IDENTITY_SET_TEXT(lines[at], to);
        }
        else
        {
            lines[at] = ruleset_register_name(sass, "file", next + at);
        }
        const char *given[3] = {held->zero.text, held->zero.text, held->zero.text};
        const unsigned char child[2] = {node.left, node.right};
        for (unsigned int which = 0u; whole && (which < 2u); which += 1u)
        {
            const unsigned char leaf = child[which];
            const unsigned int place = (unsigned int)(leaf - PRECEPT_ARG);
            const int argument = (leaf >= PRECEPT_ARG) && (leaf != PRECEPT_ZERO) && (leaf != PRECEPT_ONES) &&
                                 (leaf != PRECEPT_NONE) && (place < count);
            const int known = (leaf == PRECEPT_NONE) || (leaf == PRECEPT_ZERO) ||
                              ((leaf == PRECEPT_ONES) && (ones[0] != '\0')) || argument || (leaf < at);
            whole = whole && known;
            given[which] = !known                   ? held->zero.text
                           : (leaf == PRECEPT_NONE) ? held->zero.text
                           : (leaf == PRECEPT_ZERO) ? held->zero.text
                           : (leaf == PRECEPT_ONES) ? ones
                           : argument               ? operands[place]
                                                    : lines[leaf].text;
        }
        const WritingsPut *const put = &held->put[found];
        mmgr_line_ch(&written.line, '\t');
        writings_filled(&held->row[put->row], put->value, put->assignment, lines[at].text, given, &written.line);
        mmgr_line_put(&written.line, ";\n");
    }
    whole = whole && (mmgr_line_ok(&written.line) != 0);
    if (whole)
    {
        identity_text_put(out, &written);
    }
    platform_text_ended(&written);
    return whole;
}

// One operator's link and what each arrangement at it takes: the chain and the chain's text before and after the link.
// Then the lines that write a word of ones. Each text is of the temporary tier, and writings_at_ended gives it back
struct WritingsAt
{
    OperatorLink link;
    const CarrierChain *chain;
    PlatformText before;
    PlatformText ones;
    IdentityName ones_name;
    int linked;
};

static void writings_at_ended(WritingsAt *at)
{
    platform_text_ended(&at->ones);
    platform_text_ended(&at->before);
    platform_text_ended(&at->link.clock_cut);
}

// The link of `operator_name`, for the `own_count` rows of `rows` at `own`, into `at`. The ones go to the first
// register past the chain's own, written from the writing found for NOT over zero
static void writings_at_found(const WritingsHeld *held, const Ruleset *sass, const Carriers *carriers,
                              unsigned long seed, const char *operator_name, const CostRows *rows,
                              const unsigned long long *own, unsigned long long own_count, WritingsAt *at)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &at->link, .bytes = sizeof(at->link), .val = 0);
    identity_text_begun(&at->before);
    identity_text_begun(&at->ones);
    at->chain = NULL;
    at->linked = operator_link(sass, carriers, seed, operator_name, rows, own, own_count, &at->link);
    at->chain = at->linked ? carrier_chain_of(carriers, at->link.link.chain.text) : NULL;
    at->linked = at->linked && (at->chain != NULL);
    if (!at->linked)
    {
        return;
    }
    (void)mmgr_line_put_n(&at->before.line, at->chain->text, (size_t)at->link.link.group[0].from);
    at->ones_name = ruleset_register_name(sass, "file", at->link.base);
    PreceptTree ones_tree;
    ones_tree.count = 1u;
    const PreceptNode ones_node = {PRECEPT_NOT, PRECEPT_ZERO, PRECEPT_NONE};
    ones_tree.node[0] = ones_node;
    (void)writings_arrangement_written(held, sass, &ones_tree, NULL, 0u, "", at->ones_name.text, at->link.base + 4u,
                                       &at->ones);
}

// `tree` written at the link of `at` into the whole chain's text onto `whole_text`: 1, or 0 and nothing put where a
// precept of it has no writing found
static int writings_at_written(const WritingsHeld *held, const Ruleset *sass, WritingsAt *at, const PreceptTree *tree,
                               PlatformText *whole_text)
{
    const char *const ones_bytes = platform_text_bytes(&at->ones);
    const char *const ones = ((ones_bytes != NULL) && (ones_bytes[0] != '\0')) ? at->ones_name.text : "";
    const char *const operands[2] = {at->link.operands[0].text, at->link.operands[1].text};
    PlatformText located;
    identity_text_begun(&located);
    const int written = writings_arrangement_written(held, sass, tree, operands, 2u, ones, at->link.to.text,
                                                     at->link.base + 4u, &located);
    if (written)
    {
        const char *const before = platform_text_bytes(&at->before);
        mmgr_line_put(&whole_text->line, (before != NULL) ? before : "");
        mmgr_line_put(&whole_text->line, (ones_bytes != NULL) ? ones_bytes : "");
        identity_text_put(whole_text, &located);
        mmgr_line_put(&whole_text->line, at->chain->text + at->link.link.group[0].to);
    }
    platform_text_ended(&located);
    return written;
}

// The `count` texts at `texts` assembled and put over the cases of `question`, each with `mark` registers declared.
// Each question goes into `questions` in their order. A text that is empty or does not assemble goes unqueried, its
// question's outcome RUN_NO_CHANNEL
static void writings_texts_put(const char *machine_path, const char *const *texts, unsigned int count,
                               const RunQuestion *question, unsigned int mark, PlatformArray *questions,
                               WritingsHeld *held)
{
    PlatformArray codes;
    platform_array_begun(&codes, sizeof(IdentityCode), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    vendor_assembled(machine_path, texts, count, &codes);
    IdentityCode round[WRITINGS_ROUND];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        identity_code_begun(&round[at], PLATFORM_TIER_TEMPORARY);
        const IdentityCode *const code = (const IdentityCode *)platform_array_at(&codes, at);
        if ((texts[at][0] != '\0') && (code != NULL))
        {
            (void)identity_code_copied(&round[at], code);
        }
    }
    identity_codes_ended(&codes);
    cuts_queried(round, count, NULL, NULL, question, &held->queries, mark, questions);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        RunQuestion *const answer = (RunQuestion *)platform_array_at(questions, at);
        if ((answer != NULL) && (round[at].count == 0ULL))
        {
            answer->outcome = RUN_NO_CHANNEL;
            (void)identity_name_set(answer->refused, sizeof(answer->refused), "unassembled",
                                    PLATFORM_TEXT_TO_TERMINATOR);
        }
        held->dry = held->dry || ((answer != NULL) && (answer->outcome != RUN_ANSWERED) &&
                                  writings_dry(answer->refused));
        platform_array_ended(&round[at]);
    }
}

// the places of the host's cases that stall_cases puts
static unsigned int s_writings_places[RUN_CASES_MAX];

// Each arrangement of the .kdm written from the writings found, at its operator's link over the host's cases. The
// check holds it against the host's answers for the link's chain. Each verdict goes onto the table chains.txt
static void writings_chains(const Ruleset *sass, const char *machine_path, const Carriers *carriers,
                            const HostAnswers *host, unsigned long seed, CostRows *rows, PlatformArray *questions,
                            WritingsHeld *held)
{
    static RunQuestion s_question;
    static RunRows s_question_rows;
    s_question.word = s_question_rows.word;
    s_question.answered = s_question_rows.answered;
    s_question.place = RUN_PLACE_NONE;
    stall_cases(&s_question, s_writings_places);
    unsigned long long alike = 0ULL;
    unsigned long long apart = 0ULL;
    for (unsigned long long first = 0ULL; (first < rows->row_count) && !held->dry;)
    {
        const unsigned long long end = operator_end(rows, first);
        const unsigned long long *const own = &rows->by_operator[first];
        const unsigned long long own_count = end - first;
        first = end;
        static WritingsAt s_at;
        writings_at_found(held, sass, carriers, seed, rows->row[own[0]].field[0].text, rows, own, own_count, &s_at);
        const HostCases *const cases = s_at.linked ? host_cases_of(host, s_at.link.link.chain.text) : NULL;
        for (unsigned long long at = 0ULL; at < own_count; at += WRITINGS_ROUND)
        {
            const unsigned int count =
                (unsigned int)(((own_count - at) < WRITINGS_ROUND) ? (own_count - at) : WRITINGS_ROUND);
            PlatformText whole[WRITINGS_ROUND];
            const char *texts[WRITINGS_ROUND];
            for (unsigned int each = 0u; each < count; each += 1u)
            {
                CostRow *const row = &rows->row[own[at + each]];
                identity_text_begun(&whole[each]);
                if ((row->verdict.text[0] == '\0') && !s_at.linked)
                {
                    (void)IDENTITY_SET_TEXT(row->verdict, "no link");
                }
                if ((row->verdict.text[0] == '\0') && !writings_at_written(held, sass, &s_at, &row->tree, &whole[each]))
                {
                    (void)IDENTITY_SET_TEXT(row->verdict, "unwritable");
                }
                const char *const bytes = platform_text_bytes(&whole[each]);
                texts[each] = ((row->verdict.text[0] == '\0') && (bytes != NULL)) ? bytes : "";
            }
            writings_texts_put(machine_path, texts, count, &s_question, s_at.link.base + 4u + PRECEPT_NODES,
                               questions, held);
            for (unsigned int each = 0u; each < count; each += 1u)
            {
                CostRow *const row = &rows->row[own[at + each]];
                const RunQuestion *const answer = (const RunQuestion *)platform_array_at(questions, each);
                platform_text_ended(&whole[each]);
                if ((row->verdict.text[0] != '\0') || (answer == NULL))
                {
                    continue;
                }
                if (answer->outcome != RUN_ANSWERED)
                {
                    VerbaLinea verdict_line = mmgr_line_over(row->verdict.text, sizeof(row->verdict.text));
                    mmgr_line_put(&verdict_line, "refused ");
                    mmgr_line_put(&verdict_line, answer->refused);
                    (void)mmgr_line_finish(&verdict_line);
                    continue;
                }
                for (unsigned int place = 0u; (row->verdict.text[0] == '\0') && (place < s_question.cases); place += 1u)
                {
                    const unsigned int case_at = s_writings_places[place];
                    if ((cases == NULL) || (bracket_contains(host_case(cases, case_at), answer->answered[place]) == 0))
                    {
                        VerbaLinea verdict_line = mmgr_line_over(row->verdict.text, sizeof(row->verdict.text));
                        mmgr_line_put(&verdict_line, "apart at case ");
                        mmgr_line_decimal(&verdict_line, case_at, 1u);
                        (void)mmgr_line_finish(&verdict_line);
                    }
                }
                if (row->verdict.text[0] == '\0')
                {
                    (void)IDENTITY_SET_TEXT(row->verdict, "alike");
                }
            }
        }
        writings_at_ended(&s_at);
    }
    VerbaLinea *const line = &held->chains.text.line;
    for (unsigned long long at = 0ULL; at < rows->row_count; at += 1ULL)
    {
        const CostRow *const row = &rows->row[rows->by_operator[at]];
        alike += identity_same(row->verdict.text, "alike") ? 1ULL : 0ULL;
        apart += identity_has(row->verdict.text, "apart") ? 1ULL : 0ULL;
        mmgr_line_put(line, row->field[0].text);
        mmgr_line_ch(line, '\t');
        mmgr_line_put(line, row->field[2].text);
        mmgr_line_ch(line, '\t');
        mmgr_line_put(line, (row->verdict.text[0] != '\0') ? row->verdict.text : "not put");
        mmgr_line_ch(line, '\n');
    }
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  chains: ");
    mmgr_line_decimal(output_line, rows->row_count, 1u);
    mmgr_line_put(output_line, " arrangements, ");
    mmgr_line_decimal(output_line, alike, 1u);
    mmgr_line_put(output_line, " alike with the host, ");
    mmgr_line_decimal(output_line, apart, 1u);
    mmgr_line_put(output_line, " apart");
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
}

// One relation's descent put to the part: each arrangement written from the writings found at the relation's link.
// It goes over the cases that the descent placed, with each word in the chain's operand of the same order. The part
// locates an arrangement where the low word of its answer is the relation's word on every case. The link's own form
// goes first, the check that the chain answers the relation over the two words. Each verdict that differs from the
// descent's goes onto the table descent.txt, then the relation's counts
static void writings_descent_one(unsigned int anchor, const Ruleset *sass, const char *machine_path,
                                 const Carriers *carriers, unsigned long seed, PlatformArray *questions,
                                 WritingsHeld *held)
{
    static DescentPlaced s_descent;
    static CostRow s_row;
    const unsigned int arrangements = descent_placed(anchor, &s_descent);
    const char *const name = s_writings_anchor_text[anchor];
    VerbaLinea *const line = &held->descent.text.line;
    if ((arrangements == 0u) || (s_descent.placed == 0u))
    {
        mmgr_line_put(line, name);
        mmgr_line_put(line, ": the descent placed no case\n");
        return;
    }
    // the link: the first arrangement whose tree produces a word of the web
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_row, .bytes = sizeof(s_row), .val = 0);
    for (unsigned int at = 0u; (at < arrangements) && (s_row.tree.count == 0u); at += 1u)
    {
        PreceptTree tree;
        tree.count = s_descent.fitted.chain[at].nodes;
        for (unsigned int node = 0u; node < tree.count; node += 1u)
        {
            tree.node[node] = s_descent.fitted.chain[at].node[node];
        }
        s_row.tree = (word_produced(&tree) != NULL) ? tree : s_row.tree;
    }
    CostRows view;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &view, .bytes = sizeof(view), .val = 0);
    view.row = &s_row;
    view.row_count = 1ULL;
    const unsigned long long own[1] = {0ULL};
    static WritingsAt s_at;
    writings_at_found(held, sass, carriers, seed, name, &view, own, 1ULL, &s_at);
    if (!s_at.linked)
    {
        writings_at_ended(&s_at);
        mmgr_line_put(line, name);
        mmgr_line_put(line, ": no link of ours carries the relation\n");
        return;
    }
    static RunQuestion s_question;
    static RunRows s_question_rows;
    s_question.word = s_question_rows.word;
    s_question.answered = s_question_rows.answered;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_question_rows.word, .bytes = sizeof(s_question_rows.word), .val = 0);
    s_question.place = RUN_PLACE_NONE;
    s_question.cases = s_descent.placed;
    for (unsigned int at = 0u; at < s_descent.placed; at += 1u)
    {
        s_question.word[at][0] = s_descent.word[at][0];
        s_question.word[at][2] = s_descent.word[at][1];
    }
    const unsigned int mark = s_at.link.base + 4u + PRECEPT_NODES;
    int own_form = 0;
    unsigned int ran = 0u;
    unsigned int located_part = 0u;
    unsigned int located_host = 0u;
    unsigned int differ = 0u;
    // the place 0 of the questions is the link's own form, and arrangement n is at place n + 1
    for (unsigned int at = 0u; (at < (arrangements + 1u)) && !held->dry; at += WRITINGS_ROUND)
    {
        const unsigned int count = ((arrangements + 1u - at) < WRITINGS_ROUND) ? (arrangements + 1u - at) : WRITINGS_ROUND;
        PlatformText whole[WRITINGS_ROUND];
        const char *texts[WRITINGS_ROUND];
        for (unsigned int each = 0u; each < count; each += 1u)
        {
            identity_text_begun(&whole[each]);
            if ((at + each) == 0u)
            {
                mmgr_line_put(&whole[each].line, s_at.chain->text);
            }
            else
            {
                const Chain *const chain = &s_descent.fitted.chain[at + each - 1u];
                PreceptTree tree;
                tree.count = chain->nodes;
                for (unsigned int node = 0u; node < tree.count; node += 1u)
                {
                    tree.node[node] = chain->node[node];
                }
                (void)writings_at_written(held, sass, &s_at, &tree, &whole[each]);
            }
            const char *const bytes = platform_text_bytes(&whole[each]);
            texts[each] = (bytes != NULL) ? bytes : "";
        }
        writings_texts_put(machine_path, texts, count, &s_question, mark, questions, held);
        for (unsigned int each = 0u; each < count; each += 1u)
        {
            platform_text_ended(&whole[each]);
            const RunQuestion *const answer = (const RunQuestion *)platform_array_at(questions, each);
            const int answered = (answer != NULL) && (answer->outcome == RUN_ANSWERED);
            int agreed = answered;
            for (unsigned int place = 0u; agreed && (place < s_descent.placed); place += 1u)
            {
                agreed = (answer->answered[place] & 0xffffffffULL) == s_descent.word[place][2];
            }
            if ((at + each) == 0u)
            {
                own_form = agreed;
                continue;
            }
            const unsigned int arrangement = at + each - 1u;
            ran += answered ? 1u : 0u;
            located_part += agreed ? 1u : 0u;
            const int host = s_descent.located[arrangement] != 0u;
            located_host += host ? 1u : 0u;
            if (agreed == host)
            {
                continue;
            }
            differ += 1u;
            char text[256];
            (void)chain_text(&s_descent.fitted.chain[arrangement], text, sizeof(text));
            mmgr_line_put(line, name);
            mmgr_line_put(line, " `");
            mmgr_line_put(line, text);
            mmgr_line_put(line, "`: ");
            mmgr_line_put(line, host ? "located" : "out");
            mmgr_line_put(line, " by the descent, ");
            mmgr_line_put(line, answered ? (agreed ? "located" : "out") : "not run");
            mmgr_line_put(line, " on the part\n");
        }
    }
    writings_at_ended(&s_at);
    mmgr_line_put(line, name);
    mmgr_line_put(line, ": ");
    mmgr_line_decimal(line, s_descent.placed, 1u);
    mmgr_line_put(line, " cases placed, ");
    mmgr_line_decimal(line, arrangements, 1u);
    mmgr_line_put(line, " arrangements, ");
    mmgr_line_decimal(line, ran, 1u);
    mmgr_line_put(line, " run, ");
    mmgr_line_decimal(line, located_part, 1u);
    mmgr_line_put(line, " located on the part and ");
    mmgr_line_decimal(line, located_host, 1u);
    mmgr_line_put(line, " by the descent, ");
    mmgr_line_decimal(line, differ, 1u);
    mmgr_line_put(line, " verdicts differ; the link's own form ");
    mmgr_line_put(line, own_form ? "gives" : "does not give");
    mmgr_line_put(line, " every placed case its word\n");
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  descent ");
    mmgr_line_put_columns(output_line, name, 8u);
    mmgr_line_put(output_line, " ");
    mmgr_line_decimal(output_line, s_descent.placed, 1u);
    mmgr_line_put(output_line, " cases, ");
    mmgr_line_decimal(output_line, located_part, 1u);
    mmgr_line_put(output_line, " located on the part, ");
    mmgr_line_decimal(output_line, located_host, 1u);
    mmgr_line_put(output_line, " by the descent, ");
    mmgr_line_decimal(output_line, differ, 1u);
    mmgr_line_put(output_line, " differ");
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
}

// Each word of the web that is one precept over its operands, written by the ruleset and assembled. Its result is the
// second word's register and its operands are the two words' registers. The call looks for its encoding among the
// puts. Each verdict goes onto the table krs.txt
static void writings_krs(const Ruleset *sass, const char *machine_path, WritingsHeld *held)
{
    const char *const operands[2] = {held->first.text, held->second.text};
    unsigned int words[WORD_WEB_COUNT];
    unsigned int word_count = 0u;
    for (unsigned int at = 0u; at < WORD_WEB_COUNT; at += 1u)
    {
        if (s_word_web[at].nodes == 1u)
        {
            words[word_count] = at;
            word_count += 1u;
        }
    }
    unsigned int matched = 0u;
    unsigned int differ = 0u;
    VerbaLinea *const line = &held->krs.text.line;
    for (unsigned int at = 0u; at < word_count; at += WRITINGS_ROUND)
    {
        const unsigned int count = ((word_count - at) < WRITINGS_ROUND) ? (word_count - at) : WRITINGS_ROUND;
        PlatformText written[WRITINGS_ROUND];
        const char *texts[WRITINGS_ROUND];
        for (unsigned int each = 0u; each < count; each += 1u)
        {
            const PreceptNode node = s_word_web[words[at + each]].node[0];
            identity_text_begun(&written[each]);
            (void)node_written(sass, node.precept, node.left, node.right, operands, 2u, "", held->second.text, 0u,
                               &written[each]);
            const char *const bytes = platform_text_bytes(&written[each]);
            texts[each] = (bytes != NULL) ? bytes : "";
        }
        PlatformArray codes;
        platform_array_begun(&codes, sizeof(IdentityCode), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        vendor_assembled(machine_path, texts, count, &codes);
        for (unsigned int each = 0u; each < count; each += 1u)
        {
            const Word *const word = &s_word_web[words[at + each]];
            const IdentityCode *const code = (const IdentityCode *)platform_array_at(&codes, each);
            platform_text_ended(&written[each]);
            unsigned int relation = held->relations;
            for (unsigned int read = 0u; read < held->relations; read += 1u)
            {
                const WritingsRelation *const one = &held->relation[read];
                relation = (one->precept && (one->which == word->node[0].precept)) ? read : relation;
            }
            const char *verdict = "no form";
            const char *text = "";
            if ((code != NULL) && (code->count != 0ULL) && (code->count != WRITINGS_ENCODING))
            {
                verdict = "more than one instruction";
            }
            if ((code != NULL) && (code->count == WRITINGS_ENCODING))
            {
                verdict = "not among the writings put";
                for (unsigned long long put = 0ULL; put < held->put_count; put += 1ULL)
                {
                    const WritingsPut *const one = &held->put[put];
                    if (!one->encoded || (EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->encoding, .other = code->cell,
                                                     .bytes = WRITINGS_ENCODING) != 0))
                    {
                        continue;
                    }
                    const int agreed = (relation < held->relations) && ((one->agreed & (1ULL << relation)) != 0ULL);
                    verdict = !one->ran ? "put and not run" : agreed ? "gives every case its word" : "does not give every case its word";
                    text = one->text;
                    matched += agreed ? 1u : 0u;
                    differ += (one->ran && !agreed) ? 1u : 0u;
                    break;
                }
            }
            mmgr_line_put(line, word->name);
            mmgr_line_ch(line, '\t');
            mmgr_line_put(line, s_writings_precept_text[word->node[0].precept]);
            mmgr_line_ch(line, '\t');
            mmgr_line_put(line, text);
            mmgr_line_ch(line, '\t');
            mmgr_line_put(line, verdict);
            mmgr_line_ch(line, '\n');
        }
        identity_codes_ended(&codes);
    }
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  krs: ");
    mmgr_line_decimal(output_line, word_count, 1u);
    mmgr_line_put(output_line, " words of one precept, ");
    mmgr_line_decimal(output_line, matched, 1u);
    mmgr_line_put(output_line, " match a writing, ");
    mmgr_line_decimal(output_line, differ, 1u);
    mmgr_line_put(output_line, " are a writing that does not give every case its word");
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
}

// the four tables passed to the run, the channel closed, and what the mode holds given back. 1 where every table
// passed
static int writings_closed(WritingsHeld *held)
{
    RunWritten *const tables[4] = {&held->writings, &held->chains, &held->descent, &held->krs};
    int closed = 1;
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        const int passed = run_closed(tables[at]);
        if (!passed)
        {
            writings_said(tables[at]->path.text, " could not be written");
        }
        closed = closed && passed;
        run_written_ended(tables[at]);
    }
    run_channel_close();
    platform_cell_released(held->put, platform_place_g_program_owner);
    platform_cell_released(held->row, platform_place_g_program_owner);
    held->put = NULL;
    held->row = NULL;
    return closed;
}

int identity_writings(const char *engine, const char *answers, const char *ksc, const char *folder, const char *kdm,
                      const char *machine_path, const char *writings, const char *const *carrier)
{
    const Ruleset *const sass = identity_ruleset();
    if (sass == NULL)
    {
        writings_said("the ruleset ", IDENTITY_RULESET " names is not read");
        return 1;
    }
    WritingsHeld *const held = &s_writings;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = held, .bytes = sizeof(*held), .val = 0);
    const unsigned int probe = writings_ksc_word(ksc, "probe place", WRITINGS_NONE);
    const unsigned int first = writings_ksc_word(ksc, "case word 0", WRITINGS_NONE);
    const unsigned int second = writings_ksc_word(ksc, "case word 1", WRITINGS_NONE);
    held->first = ruleset_register_name(sass, "file", first);
    held->second = ruleset_register_name(sass, "file", second);
    held->zero = ruleset_fixed_name(sass, "zero");
    if ((probe == WRITINGS_NONE) || (first == WRITINGS_NONE) || (second == WRITINGS_NONE) ||
        (held->first.text[0] == '\0') || (held->second.text[0] == '\0') || (held->zero.text[0] == '\0'))
    {
        writings_said(ksc, " gives no probe place, no register of a case word, or the ruleset no zero");
        return 1;
    }
    const unsigned char *code = NULL;
    unsigned int places = 0u;
    unsigned int registers = 0u;
    if (!frame_kernel_read(&code, &places, &registers) || (probe >= places))
    {
        writings_said("the run holds no kernel, or the probe place is past it", "");
        return 1;
    }
    writings_cases(held);
    writings_relations(held);
    if (!writings_puts_taken(writings, held))
    {
        platform_cell_released(held->row, platform_place_g_program_owner);
        writings_said(writings, ": the run holds none of the blob, or the pool cannot meet the puts");
        return 1;
    }
    HostAnswers host;
    Carriers carriers;
    CostRows rows;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &carriers, .bytes = sizeof(carriers), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &rows, .bytes = sizeof(rows), .val = 0);
    if (!host_answers_read(answers, 1, &host) || !carriers_read(engine, &host, &carriers) ||
        !kdm_rows_read(kdm, &rows))
    {
        cost_rows_ended(&rows);
        carriers_ended(&carriers);
        host_answers_ended(&host);
        platform_cell_released(held->put, platform_place_g_program_owner);
        platform_cell_released(held->row, platform_place_g_program_owner);
        writings_said(kdm, ": the host's answers, the chains of ours or the arrangements do not read");
        return 1;
    }
    if (!run_channel_open(carrier, 60000000ULL))
    {
        cost_rows_ended(&rows);
        carriers_ended(&carriers);
        host_answers_ended(&host);
        platform_cell_released(held->put, platform_place_g_program_owner);
        platform_cell_released(held->row, platform_place_g_program_owner);
        return 1;
    }
    const unsigned long seed = identity_seed();
    record_open(ksc, "writings");
    {
        char seed_text[24];
        VerbaLinea seed_line = mmgr_line_over(seed_text, sizeof(seed_text));
        mmgr_line_decimal(&seed_line, seed, 1u);
        (void)mmgr_line_finish(&seed_line);
        kqr_mark(&s_query_record, KQR_SEED_RECORD, seed_text);
    }
    run_written_begun(&held->writings, identity_path_joined(folder, "/writings.txt").text, 0);
    run_written_begun(&held->chains, identity_path_joined(folder, "/chains.txt").text, 0);
    run_written_begun(&held->descent, identity_path_joined(folder, "/descent.txt").text, 0);
    run_written_begun(&held->krs, identity_path_joined(folder, "/krs.txt").text, 0);
    IdentityCode kernel;
    identity_code_begun(&kernel, PLATFORM_TIER_TEMPORARY);
    if (platform_array_counted(&kernel, 16ULL * places))
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = kernel.cell, .src = code, .bytes = 16u * (size_t)places);
    }
    // each case's first word goes where the kernel loads the case word 0, and its second where it loads case word 1
    static RunQuestion s_question;
    static RunRows s_question_rows;
    s_question.word = s_question_rows.word;
    s_question.answered = s_question_rows.answered;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_question_rows.word, .bytes = sizeof(s_question_rows.word), .val = 0);
    s_question.cases = held->cases;
    for (unsigned int at = 0u; at < held->cases; at += 1u)
    {
        s_question.word[at][0] = held->case_word[at][0];
        s_question.word[at][1] = held->case_word[at][1];
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_decimal(output_line, held->row_count, 1u);
        mmgr_line_put(output_line, " forms, ");
        mmgr_line_decimal(output_line, held->put_count, 1u);
        mmgr_line_put(output_line, " puts at the probe place ");
        mmgr_line_decimal(output_line, probe, 1u);
        mmgr_line_put(output_line, " over ");
        mmgr_line_decimal(output_line, held->cases, 1u);
        mmgr_line_put(output_line, " cases and ");
        mmgr_line_decimal(output_line, held->relations, 1u);
        mmgr_line_put(output_line, " relations");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    PlatformArray questions;
    platform_array_begun(&questions, sizeof(RunQuestion), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    for (unsigned long long at = 0ULL; (at < held->put_count) && !held->dry; at += WRITINGS_ROUND)
    {
        const unsigned long long left = held->put_count - at;
        // a round is at max WRITINGS_ROUND puts
        const unsigned int count = (unsigned int)((left < WRITINGS_ROUND) ? left : WRITINGS_ROUND);
        writings_round(machine_path, &kernel, probe, registers, &s_question, at, count, &questions, held);
    }
    platform_array_ended(&kernel);
    writings_written(held);
    if (!held->dry)
    {
        writings_chains(sass, machine_path, &carriers, &host, seed, &rows, &questions, held);
    }
    for (unsigned int anchor = 0u; (anchor < LADDER_ANCHOR_COUNT) && !held->dry; anchor += 1u)
    {
        if (writings_anchor_fits(anchor))
        {
            writings_descent_one(anchor, sass, machine_path, &carriers, seed, &questions, held);
        }
    }
    if (!held->dry)
    {
        writings_krs(sass, machine_path, held);
    }
    platform_array_ended(&questions);
    cost_rows_ended(&rows);
    carriers_ended(&carriers);
    host_answers_ended(&host);
    const int dry = held->dry;
    const unsigned long long queries = held->queries;
    if (!writings_closed(held))
    {
        return 1;
    }
    if (dry)
    {
        writings_said("the run is dry, and the tables hold what was put before it", "");
        return 0;
    }
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "orior_klq_identity writings: ");
    mmgr_line_decimal(output_line, queries, 1u);
    mmgr_line_put(output_line, " queries, the tables written to ");
    mmgr_line_put(output_line, folder);
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
    return 0;
}
