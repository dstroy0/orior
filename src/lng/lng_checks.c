// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// lng_checks.c: the checks of the language tables against the forms, against each other and against the
// targets. It also holds the files of the tree that the checks read, and the anchors of the forms.
//
// The check counts each set and each map first, takes it once at its count, fills it and sorts it once, as lng.c
// describes. A map of a key to a set holds pairs, and a run of one key is its set.
#include "lng_internal.h"

// the operator C writes for `operator_text`
static const char *lng_family(const char *operator_text)
{
    for (unsigned int at = 0u; at < LNG_FAMILY; at += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = g_lng_family[at][0], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = operator_text, .ci = EMBED_FALSE))
        {
            return g_lng_family[at][1];
        }
    }
    return operator_text;
}

// the length of the terminated `text`
static size_t lng_length(const char *text)
{
    return EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR);
}

// 1 where the terminated texts `left` and `right` hold the same bytes
static int lng_same(const char *left, const char *right)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = left, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = right,
                      .ci = EMBED_FALSE);
}

// the place past the run of one key that starts at `at` of the `count` sorted pairs at `pairs`
static unsigned long long lng_pairs_end(const LngPair *pairs, unsigned long long count, unsigned long long at)
{
    unsigned long long end = at + 1ULL;
    while ((end < count) && lng_same(pairs[at].key.text, pairs[end].key.text))
    {
        end += 1ULL;
    }
    return end;
}

// a cell of the temporary tier for `count` pairs, which the caller gives back
static LngPair *lng_pairs_taken(unsigned long long count)
{
    return (LngPair *)lng_taken(platform_cell_taken((count + 1ULL) * sizeof(LngPair), platform_place_g_program_owner,
                                                    PLATFORM_TIER_TEMPORARY));
}

// the pair at `pair` made `key` and `member`
static void lng_pair_set(LngPair *pair, const char *key, const char *member)
{
    lng_word_set(&pair->key, key, lng_length(key));
    lng_word_set(&pair->member, member, lng_length(member));
}

// the members of the `count` pairs at `pairs` put on `line`, `between` between each two
static void lng_members_put(VerbaLinea *line, const LngPair *pairs, unsigned long long count, const char *between)
{
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        mmgr_line_put(line, (at == 0ULL) ? "" : between);
        mmgr_line_put(line, pairs[at].member.text);
    }
}

// 1 where the run of `count` pairs at `one` and the run of `other_count` pairs at `other` hold the same members
static int lng_members_same(const LngPair *one, unsigned long long count, const LngPair *other,
                            unsigned long long other_count)
{
    int same = (count == other_count);
    for (unsigned long long at = 0ULL; same && (at < count); at += 1ULL)
    {
        same = lng_same(one[at].member.text, other[at].member.text);
    }
    return same;
}

void lng_form_findings(const LngTable *table, const LngWord *names, const char *const *texts,
                       unsigned long long count, LngNotes *findings)
{
    // The operators each word claims, every row of it taken together, C's operator for each: a pair of the word and
    // the operator. The call counts the pairs, then takes them once and fills them. A target's own word names no form
    // of the transpiler's
    unsigned long long claim_count = 0ULL;
    for (unsigned int row = 0u; row < table->rows; row += 1u)
    {
        if (!lng_row_targeted(table, row))
        {
            LngFew operators;
            lng_operators_of(table, row, &operators);
            claim_count += operators.count;
        }
    }
    LngPair *const claims = lng_pairs_taken(claim_count);
    LngWord *const doing = lng_words_taken(table->rows);
    unsigned long long filled = 0ULL;
    unsigned long long doing_count = 0ULL;
    for (unsigned int row = 0u; row < table->rows; row += 1u)
    {
        if (lng_row_targeted(table, row))
        {
            continue;
        }
        const char *const word = lng_cell_or_none(table, row, "word");
        LngFew operators;
        lng_operators_of(table, row, &operators);
        for (unsigned int at = 0u; at < operators.count; at += 1u)
        {
            lng_pair_set(&claims[filled], word, lng_family(operators.word[at].text));
            filled += 1ULL;
        }
        if (lng_same(lng_cell_or_none(table, row, "type"), "doing"))
        {
            lng_word_set(&doing[doing_count], word, lng_length(word));
            doing_count += 1ULL;
        }
    }
    claim_count = lng_pairs_settled(claims, filled);
    doing_count = lng_words_settled(doing, doing_count);
    for (unsigned long long form = 0ULL; form < count; form += 1ULL)
    {
        const char *const name = names[form].text;
        LngFew words;
        words.count = 0u;
        lng_words_of(name, &words);
        // the operators every word of the name claims, counted over the runs, then taken once, filled and settled
        unsigned long long claimed_count = 0ULL;
        for (unsigned int at = 0u; at < words.count; at += 1u)
        {
            unsigned long long first = 0ULL;
            claimed_count += lng_pairs_run(claims, claim_count, words.word[at].text, &first);
        }
        LngWord *const claimed = lng_words_taken(claimed_count);
        claimed_count = 0ULL;
        for (unsigned int at = 0u; at < words.count; at += 1u)
        {
            unsigned long long first = 0ULL;
            const unsigned long long its = lng_pairs_run(claims, claim_count, words.word[at].text, &first);
            for (unsigned long long one = 0ULL; one < its; one += 1ULL)
            {
                claimed[claimed_count] = claims[first + one].member;
                claimed_count += 1ULL;
            }
        }
        claimed_count = lng_words_settled(claimed, claimed_count);
        LngFew written;
        lng_c_operators(texts[form], &written);
        for (unsigned int at = 0u; at < words.count; at += 1u)
        {
            unsigned long long first = 0ULL;
            const unsigned long long its = lng_pairs_run(claims, claim_count, words.word[at].text, &first);
            // the run holds its members in the order of their bytes, each once, and so does `checked`
            LngFew checked;
            checked.count = 0u;
            for (unsigned long long one = 0ULL; one < its; one += 1ULL)
            {
                const char *const family = claims[first + one].member.text;
                if (lng_one_of(family, g_lng_checked, LNG_CHECKED))
                {
                    lng_few_add(&checked, family, lng_length(family));
                }
            }
            int writes = 0;
            for (unsigned int one = 0u; (one < checked.count) && !writes; one += 1u)
            {
                writes = lng_words_has(written.word, written.count, checked.word[one].text);
            }
            if (lng_words_has(doing, doing_count, words.word[at].text) && (checked.count != 0u) && !writes)
            {
                VerbaLinea *const note = lng_note_line(findings);
                mmgr_line_put(note, name);
                mmgr_line_put(note, " claims ");
                lng_words_put(note, checked.word, checked.count, " ");
                mmgr_line_put(note, " through ");
                mmgr_line_put(note, words.word[at].text);
                mmgr_line_put(note, ", and its form writes none of it");
                lng_note_ended(findings);
            }
        }
        LngFew unclaimed;
        unclaimed.count = 0u;
        for (unsigned int at = 0u; at < written.count; at += 1u)
        {
            if (!lng_words_has(claimed, claimed_count, written.word[at].text))
            {
                unclaimed.word[unclaimed.count] = written.word[at];
                unclaimed.count += 1u;
            }
        }
        if (unclaimed.count != 0u)
        {
            VerbaLinea *const note = lng_note_line(findings);
            mmgr_line_put(note, name);
            mmgr_line_put(note, " writes ");
            lng_words_put(note, unclaimed.word, unclaimed.count, " ");
            mmgr_line_put(note, ", which no word of its name claims");
            lng_note_ended(findings);
        }
        platform_cell_released(claimed, platform_place_g_program_owner);
    }
    platform_cell_released(doing, platform_place_g_program_owner);
    platform_cell_released(claims, platform_place_g_program_owner);
}

// The last row of `table` with the word `word` and the type `type`, or the table's count of rows where none is. A row
// with a target is not a row of the transpiler, and this skips it
static unsigned int lng_row_of(const LngTable *table, const char *word, const char *type)
{
    unsigned int count = 0u;
    const unsigned int *const rows = lng_rows_of(table, "word", word, &count);
    unsigned int found = table->rows;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        found = (!lng_row_targeted(table, rows[at]) && lng_same(lng_cell_or_none(table, rows[at], "type"), type))
                    ? rows[at]
                    : found;
    }
    return found;
}

// The words of the rows of `table` with no target, into `words`, and the things among them into `things`. Each goes
// in the order of its bytes, each once, and the answers go into `word_count` and `thing_count`
static void lng_own_words(const LngTable *table, LngWord *words, unsigned long long *word_count, LngWord *things,
                          unsigned long long *thing_count)
{
    unsigned long long count = 0ULL;
    unsigned long long thing = 0ULL;
    for (unsigned int row = 0u; row < table->rows; row += 1u)
    {
        if (lng_row_targeted(table, row))
        {
            continue;
        }
        const char *const word = lng_cell_or_none(table, row, "word");
        lng_word_set(&words[count], word, lng_length(word));
        count += 1ULL;
        if (lng_same(lng_cell_or_none(table, row, "type"), "thing"))
        {
            lng_word_set(&things[thing], word, lng_length(word));
            thing += 1ULL;
        }
    }
    *word_count = lng_words_settled(words, count);
    *thing_count = lng_words_settled(things, thing);
}

// The operators each row of `table` marks, as a pair of the operator and the row's word, into `pairs` where it is not
// NULL. Where `core` is 1, a row whose type is not `core op` gives none. The answer is the count of pairs
static unsigned long long lng_meanings(const LngTable *table, int core, LngPair *pairs)
{
    unsigned long long count = 0ULL;
    for (unsigned int row = 0u; row < table->rows; row += 1u)
    {
        if (core && !lng_same(lng_cell_or_none(table, row, "type"), "core op"))
        {
            continue;
        }
        LngFew operators;
        lng_operators_of(table, row, &operators);
        for (unsigned int at = 0u; (pairs != NULL) && (at < operators.count); at += 1u)
        {
            lng_pair_set(&pairs[count + at], operators.word[at].text, lng_cell_or_none(table, row, "word"));
        }
        count += operators.count;
    }
    return count;
}

// the pairs of `table` that lng_meanings gives, counted, taken once, filled and settled, with their count into `count`
static LngPair *lng_meanings_settled(const LngTable *table, int core, unsigned long long *count)
{
    LngPair *const pairs = lng_pairs_taken(lng_meanings(table, core, NULL));
    *count = lng_pairs_settled(pairs, lng_meanings(table, core, pairs));
    return pairs;
}

void lng_hol_check(const LngTable *transpiler, const LngTable *hol, LngNotes *defects, LngNotes *findings)
{
    // the high order language crosses into the transpiler's own words, and no target's word
    LngWord *const words = lng_words_taken(transpiler->rows);
    LngWord *const things = lng_words_taken(transpiler->rows);
    unsigned long long word_count = 0ULL;
    unsigned long long thing_count = 0ULL;
    lng_own_words(transpiler, words, &word_count, things, &thing_count);
    for (unsigned int row = 0u; row < hol->rows; row += 1u)
    {
        const char *const crossed = lng_cell_or_none(hol, row, "transpiler");
        if (crossed[0] == '\0')
        {
            continue;
        }
        const char *const word = lng_cell_or_none(hol, row, "word");
        const char *const bits = lng_cell_or_none(hol, row, "bits");
        const char *const sign = lng_cell_or_none(hol, row, "signed");
        const unsigned int other = lng_row_of(transpiler, crossed, "thing");
        if (!lng_words_has(words, word_count, crossed))
        {
            VerbaLinea *const note = lng_note_line(defects);
            mmgr_line_put(note, word);
            mmgr_line_put(note, " crosses to ");
            mmgr_line_put(note, crossed);
            mmgr_line_put(note, ", which the transpiler has no word for");
            lng_note_ended(defects);
        }
        else if ((other != transpiler->rows) && ((!lng_same(lng_cell_or_none(transpiler, other, "bits"), bits)) ||
                                                 (!lng_same(lng_cell_or_none(transpiler, other, "signed"), sign))))
        {
            VerbaLinea *const note = lng_note_line(defects);
            mmgr_line_put(note, word);
            mmgr_line_put(note, " is ");
            mmgr_line_put(note, bits);
            mmgr_line_put(note, " bits signed ");
            mmgr_line_put(note, sign);
            mmgr_line_put(note, " and crosses to ");
            mmgr_line_put(note, lng_cell_or_none(transpiler, other, "word"));
            mmgr_line_put(note, ", which is ");
            mmgr_line_put(note, lng_cell_or_none(transpiler, other, "bits"));
            mmgr_line_put(note, " bits signed ");
            mmgr_line_put(note, lng_cell_or_none(transpiler, other, "signed"));
            lng_note_ended(defects);
        }
    }
    // the width and sign of each high order type, as one key
    LngWord *const found = lng_words_taken(hol->rows);
    unsigned long long found_count = 0ULL;
    for (unsigned int row = 0u; row < hol->rows; row += 1u)
    {
        if (lng_same(lng_cell_or_none(hol, row, "type"), "type"))
        {
            VerbaLinea width_line = mmgr_line_over(found[found_count].text, sizeof(found[found_count].text));
            mmgr_line_put(&width_line, lng_cell_or_none(hol, row, "bits"));
            mmgr_line_put(&width_line, "\x1f");
            mmgr_line_put(&width_line, lng_cell_or_none(hol, row, "signed"));
            lng_word_kept(&width_line);
            found_count += 1ULL;
        }
    }
    found_count = lng_words_settled(found, found_count);
    for (unsigned long long at = 0ULL; at < thing_count; at += 1ULL)
    {
        const unsigned int row = lng_row_of(transpiler, things[at].text, "thing");
        const char *const bits = lng_cell_or_none(transpiler, row, "bits");
        const char *const sign = lng_cell_or_none(transpiler, row, "signed");
        LngWord width;
        VerbaLinea width_line = mmgr_line_over(width.text, sizeof(width.text));
        mmgr_line_put(&width_line, bits);
        mmgr_line_put(&width_line, "\x1f");
        mmgr_line_put(&width_line, sign);
        lng_word_kept(&width_line);
        if (lng_one_of(bits, g_lng_hol_bits, LNG_HOL_BITS) && !lng_words_has(found, found_count, width.text))
        {
            VerbaLinea *const note = lng_note_line(findings);
            mmgr_line_put(note, "the transpiler's ");
            mmgr_line_put(note, things[at].text);
            mmgr_line_put(note, " is ");
            mmgr_line_put(note, bits);
            mmgr_line_put(note, " bits signed ");
            mmgr_line_put(note, sign);
            mmgr_line_put(note, ", and no high order type is");
            lng_note_ended(findings);
        }
    }

    // every operator a row of the high order table marks, each with its words, and the core ops of each
    unsigned long long hol_count = 0ULL;
    LngPair *const hol_means = lng_meanings_settled(hol, 0, &hol_count);
    unsigned long long core_count = 0ULL;
    LngPair *const ops = lng_meanings_settled(hol, 1, &core_count);
    unsigned long long means_count = 0ULL;
    LngPair *const transpiler_means = lng_meanings_settled(transpiler, 0, &means_count);
    for (unsigned long long at = 0ULL; at < means_count;)
    {
        const unsigned long long end = lng_pairs_end(transpiler_means, means_count, at);
        const char *const operator_text = transpiler_means[at].key.text;
        unsigned long long first = 0ULL;
        if ((lng_pairs_run(hol_means, hol_count, operator_text, &first) == 0ULL) &&
            !lng_one_of(operator_text, g_lng_hol_as_c, LNG_HOL_AS_C))
        {
            VerbaLinea *const note = lng_note_line(findings);
            mmgr_line_put(note, "the high order language has no word for ");
            mmgr_line_put(note, operator_text);
            mmgr_line_put(note, ", which the transpiler means by ");
            lng_members_put(note, &transpiler_means[at], end - at, ", ");
            lng_note_ended(findings);
        }
        at = end;
    }
    for (unsigned int row = 0u; row < transpiler->rows; row += 1u)
    {
        if (!lng_same(lng_cell_or_none(transpiler, row, "type"), "doing"))
        {
            continue;
        }
        const char *const word = lng_cell_or_none(transpiler, row, "word");
        LngFew operators;
        lng_operators_of(transpiler, row, &operators);
        for (unsigned int at = 0u; at < operators.count; at += 1u)
        {
            unsigned long long first = 0ULL;
            const unsigned long long core = lng_pairs_run(ops, core_count, operators.word[at].text, &first);
            int named = 0;
            for (unsigned long long one = 0ULL; (one < core) && !named; one += 1ULL)
            {
                named = lng_same(ops[first + one].member.text, word);
            }
            if ((core != 0ULL) && !named)
            {
                VerbaLinea *const note = lng_note_line(findings);
                mmgr_line_put(note, "the transpiler names ");
                mmgr_line_put(note, operators.word[at].text);
                mmgr_line_put(note, " ");
                mmgr_line_put(note, word);
                mmgr_line_put(note, " where the core op is ");
                lng_members_put(note, &ops[first], core, ", ");
                lng_note_ended(findings);
            }
        }
    }
    platform_cell_released(transpiler_means, platform_place_g_program_owner);
    platform_cell_released(ops, platform_place_g_program_owner);
    platform_cell_released(hol_means, platform_place_g_program_owner);
    platform_cell_released(found, platform_place_g_program_owner);
    platform_cell_released(things, platform_place_g_program_owner);
    platform_cell_released(words, platform_place_g_program_owner);
}

const char *lng_arrow_of(const LngTable *table, unsigned int row)
{
    const char *const left = lng_cell_or_none(table, row, "left");
    const char *const right = lng_cell_or_none(table, row, "right");
    if (lng_same(lng_cell_or_none(table, row, "table"), "the branch pair"))
    {
        return "";
    }
    if (lng_same(left, "-") || lng_same(right, "-"))
    {
        return "*>";
    }
    if (!lng_same(left, "=") && !lng_same(right, "="))
    {
        return "x>";
    }
    return "->";
}

// the mirror of `side`, with lead and rite in each other's places
static const char *lng_mirror(const char *side)
{
    return lng_same(side, "lead") ? "rite" : (lng_same(side, "rite") ? "lead" : side);
}

// the `field`th field of `key`, its fields apart by \x1f, into `to`, and "" where the key holds fewer
static void lng_key_field(const char *key, unsigned int field, LngWord *to)
{
    size_t start = 0u;
    size_t size = 0u;
    if (!lng_field(key, lng_length(key), '\x1f', field, &start, &size))
    {
        to->text[0] = '\0';
        return;
    }
    lng_word_set(to, &key[start], size);
}

// the past, the present and the table of the row `row` of `table` put on `line` as "past to present in table"
static void lng_transition_put(VerbaLinea *line, const LngTable *table, unsigned int row)
{
    mmgr_line_put(line, lng_cell_or_none(table, row, "past"));
    mmgr_line_put(line, " to ");
    mmgr_line_put(line, lng_cell_or_none(table, row, "present"));
    mmgr_line_put(line, " in ");
    mmgr_line_put(line, lng_cell_or_none(table, row, "table"));
}

// the arrow of each row of `table` that its bits do not give, a defect in `defects`
static void lng_arrows_check(const LngTable *table, LngNotes *defects)
{
    for (unsigned int row = 0u; row < table->rows; row += 1u)
    {
        const char *const arrow = lng_arrow_of(table, row);
        const char *const written = lng_cell(table, row, "arrow");
        const char *const given = (written != NULL) ? written : arrow;
        if (!lng_same(given, arrow))
        {
            VerbaLinea *const note = lng_note_line(defects);
            lng_transition_put(note, table, row);
            mmgr_line_put(note, " is written ");
            mmgr_line_put(note, (given[0] != '\0') ? given : "no arrow");
            mmgr_line_put(note, " and its bits give ");
            mmgr_line_put(note, (arrow[0] != '\0') ? arrow : "none");
            lng_note_ended(defects);
        }
    }
}

// each mnemonic of `table` that is also the name of a state, a finding in `findings`
static void lng_states_check(const LngTable *table, LngNotes *findings)
{
    LngWord *const states = lng_words_taken(2ULL * table->rows);
    LngWord *const mnemonics = lng_words_taken(table->rows);
    for (unsigned int row = 0u; row < table->rows; row += 1u)
    {
        const char *const past = lng_cell_or_none(table, row, "past");
        const char *const present = lng_cell_or_none(table, row, "present");
        const char *const mnemonic = lng_cell_or_none(table, row, "mnemonic");
        lng_word_set(&states[2u * row], past, lng_length(past));
        lng_word_set(&states[(2u * row) + 1u], present, lng_length(present));
        lng_word_set(&mnemonics[row], mnemonic, lng_length(mnemonic));
    }
    const unsigned long long state_count = lng_words_settled(states, 2ULL * table->rows);
    const unsigned long long mnemonic_count = lng_words_settled(mnemonics, table->rows);
    for (unsigned long long at = 0ULL; at < mnemonic_count; at += 1ULL)
    {
        if (!lng_words_has(states, state_count, mnemonics[at].text))
        {
            continue;
        }
        unsigned int count = 0u;
        const unsigned int *const rows = lng_rows_of(table, "mnemonic", mnemonics[at].text, &count);
        VerbaLinea *const note = lng_note_line(findings);
        mmgr_line_put(note, mnemonics[at].text);
        mmgr_line_put(note, " is a state and also the mnemonic of ");
        for (unsigned int one = 0u; one < count; one += 1u)
        {
            mmgr_line_put(note, (one == 0u) ? "" : ", ");
            lng_transition_put(note, table, rows[one]);
        }
        lng_note_ended(findings);
    }
    platform_cell_released(mnemonics, platform_place_g_program_owner);
    platform_cell_released(states, platform_place_g_program_owner);
}

// a key of the fields `first`, `second` and `third` apart by \x1f into `to`, the third left out where it is NULL
static void lng_key_made(LngWord *to, const char *first, const char *second, const char *third)
{
    VerbaLinea key_line = mmgr_line_over(to->text, sizeof(to->text));
    mmgr_line_put(&key_line, first);
    mmgr_line_put(&key_line, "\x1f");
    mmgr_line_put(&key_line, second);
    if (third != NULL)
    {
        mmgr_line_put(&key_line, "\x1f");
        mmgr_line_put(&key_line, third);
    }
    lng_word_kept(&key_line);
}

// Each transition of the matrices of the `named_count` settled pairs at `named`, named by two tables or more with more
// than one mnemonic, a finding in `findings`. Two matrices share only the mnemonic sync
static void lng_across_check(const LngPair *named, unsigned long long named_count, LngNotes *findings)
{
    // a pair of each transition of a matrix, its past and present as the key, and the matrix as the member
    unsigned long long across_count = 0ULL;
    for (unsigned long long at = 0ULL; at < named_count; at = lng_pairs_end(named, named_count, at))
    {
        across_count += 1ULL;
    }
    LngPair *const across = lng_pairs_taken(across_count);
    unsigned long long filled = 0ULL;
    for (unsigned long long at = 0ULL; at < named_count; at = lng_pairs_end(named, named_count, at))
    {
        LngWord table_name;
        LngWord past;
        LngWord present;
        lng_key_field(named[at].key.text, 0u, &table_name);
        lng_key_field(named[at].key.text, 1u, &past);
        lng_key_field(named[at].key.text, 2u, &present);
        if (lng_same(table_name.text, g_lng_matrix) || lng_same(table_name.text, g_lng_high_energy_matrix))
        {
            lng_key_made(&across[filled].key, past.text, present.text, NULL);
            lng_word_set(&across[filled].member, table_name.text, lng_length(table_name.text));
            filled += 1ULL;
        }
    }
    across_count = lng_pairs_settled(across, filled);
    for (unsigned long long at = 0ULL; at < across_count;)
    {
        const unsigned long long end = lng_pairs_end(across, across_count, at);
        LngWord past;
        LngWord present;
        lng_key_field(across[at].key.text, 0u, &past);
        lng_key_field(across[at].key.text, 1u, &present);
        // the mnemonics every matrix of the run gives the transition, each once
        LngFew names;
        names.count = 0u;
        for (unsigned long long one = at; one < end; one += 1ULL)
        {
            LngWord key;
            lng_key_made(&key, across[one].member.text, past.text, present.text);
            unsigned long long first = 0ULL;
            const unsigned long long its = lng_pairs_run(named, named_count, key.text, &first);
            for (unsigned long long name = 0ULL; name < its; name += 1ULL)
            {
                lng_few_add(&names, named[first + name].member.text, lng_length(named[first + name].member.text));
            }
        }
        lng_few_settled(&names);
        if (((end - at) > 1ULL) && (names.count > 1u) && !lng_words_has(names.word, names.count, "sync"))
        {
            VerbaLinea *const note = lng_note_line(findings);
            mmgr_line_put(note, past.text);
            mmgr_line_put(note, " to ");
            mmgr_line_put(note, present.text);
            mmgr_line_put(note, " is ");
            for (unsigned long long one = at; one < end; one += 1ULL)
            {
                LngWord key;
                lng_key_made(&key, across[one].member.text, past.text, present.text);
                unsigned long long first = 0ULL;
                const unsigned long long its = lng_pairs_run(named, named_count, key.text, &first);
                mmgr_line_put(note, (one == at) ? "" : " in one matrix and ");
                lng_members_put(note, &named[first], its, " ");
            }
            lng_note_ended(findings);
        }
        at = end;
    }
    platform_cell_released(across, platform_place_g_program_owner);
}

// Each transition of the `named_count` settled pairs at `named` whose mirror in the same table has other mnemonics, a
// finding in `findings`. The transition that sorts first of the two gives the finding
static void lng_mirrors_check(const LngPair *named, unsigned long long named_count, LngNotes *findings)
{
    for (unsigned long long at = 0ULL; at < named_count;)
    {
        const unsigned long long end = lng_pairs_end(named, named_count, at);
        LngWord table_name;
        LngWord past;
        LngWord present;
        lng_key_field(named[at].key.text, 0u, &table_name);
        lng_key_field(named[at].key.text, 1u, &past);
        lng_key_field(named[at].key.text, 2u, &present);
        const char *const mirror_past = lng_mirror(past.text);
        const char *const mirror_present = lng_mirror(present.text);
        LngWord key;
        lng_key_made(&key, table_name.text, mirror_past, mirror_present);
        unsigned long long first = 0ULL;
        const unsigned long long mirror = lng_pairs_run(named, named_count, key.text, &first);
        const int order = lng_text_order(past.text, mirror_past, PLATFORM_TEXT_TO_TERMINATOR);
        const int sooner = (order < 0) ||
                           ((order == 0) && (lng_text_order(present.text, mirror_present, PLATFORM_TEXT_TO_TERMINATOR) < 0));
        if (!lng_same(key.text, named[at].key.text) && (mirror != 0ULL) &&
            !lng_members_same(&named[first], mirror, &named[at], end - at) && sooner)
        {
            VerbaLinea *const note = lng_note_line(findings);
            mmgr_line_put(note, table_name.text);
            mmgr_line_put(note, " names ");
            mmgr_line_put(note, past.text);
            mmgr_line_put(note, " to ");
            mmgr_line_put(note, present.text);
            mmgr_line_put(note, " ");
            lng_members_put(note, &named[at], end - at, " ");
            mmgr_line_put(note, " and its mirror ");
            mmgr_line_put(note, mirror_past);
            mmgr_line_put(note, " to ");
            mmgr_line_put(note, mirror_present);
            mmgr_line_put(note, " ");
            lng_members_put(note, &named[first], mirror, " ");
            lng_note_ended(findings);
        }
        at = end;
    }
}

void lng_asm_check(const LngTable *table, LngNotes *defects, LngNotes *findings)
{
    lng_arrows_check(table, defects);
    lng_states_check(table, findings);

    // A pair for each transition: its table, its past and its present as the key, with \x1f between them, and its
    // mnemonic as the member. The \x1f sorts before every character of a cell, and the keys sort in the order of the
    // three. A pair for each mnemonic and what each transition of it does to the pair, where both sides hold a bit
    LngPair *const named = lng_pairs_taken(table->rows);
    LngPair *const doing = lng_pairs_taken(table->rows);
    unsigned long long doing_count = 0ULL;
    for (unsigned int row = 0u; row < table->rows; row += 1u)
    {
        const char *const mnemonic = lng_cell_or_none(table, row, "mnemonic");
        lng_key_made(&named[row].key, lng_cell_or_none(table, row, "table"), lng_cell_or_none(table, row, "past"),
                     lng_cell_or_none(table, row, "present"));
        lng_word_set(&named[row].member, mnemonic, lng_length(mnemonic));
        const char *const left = lng_cell_or_none(table, row, "left");
        const char *const right = lng_cell_or_none(table, row, "right");
        if (!lng_same(left, "-") && !lng_same(right, "-"))
        {
            lng_word_set(&doing[doing_count].key, mnemonic, lng_length(mnemonic));
            lng_key_made(&doing[doing_count].member, left, right, NULL);
            doing_count += 1ULL;
        }
    }
    const unsigned long long named_count = lng_pairs_settled(named, table->rows);
    doing_count = lng_pairs_settled(doing, doing_count);
    for (unsigned long long at = 0ULL; at < named_count;)
    {
        const unsigned long long end = lng_pairs_end(named, named_count, at);
        if ((end - at) > 1ULL)
        {
            LngWord table_name;
            LngWord past;
            LngWord present;
            lng_key_field(named[at].key.text, 0u, &table_name);
            lng_key_field(named[at].key.text, 1u, &past);
            lng_key_field(named[at].key.text, 2u, &present);
            VerbaLinea *const note = lng_note_line(defects);
            mmgr_line_put(note, table_name.text);
            mmgr_line_put(note, " names ");
            mmgr_line_put(note, past.text);
            mmgr_line_put(note, " to ");
            mmgr_line_put(note, present.text);
            mmgr_line_put(note, " both ");
            lng_members_put(note, &named[at], end - at, " and ");
            lng_note_ended(defects);
        }
        at = end;
    }
    lng_across_check(named, named_count, findings);
    for (unsigned long long at = 0ULL; at < doing_count;)
    {
        const unsigned long long end = lng_pairs_end(doing, doing_count, at);
        if ((end - at) > 1ULL)
        {
            VerbaLinea *const note = lng_note_line(findings);
            mmgr_line_put(note, doing[at].key.text);
            mmgr_line_put(note, " does ");
            for (unsigned long long one = at; one < end; one += 1ULL)
            {
                LngWord left;
                LngWord right;
                lng_key_field(doing[one].member.text, 0u, &left);
                lng_key_field(doing[one].member.text, 1u, &right);
                mmgr_line_put(note, (one == at) ? "left " : ", left ");
                mmgr_line_put(note, left.text);
                mmgr_line_put(note, " right ");
                mmgr_line_put(note, right.text);
            }
            mmgr_line_put(note, " to the pair");
            lng_note_ended(findings);
        }
        at = end;
    }
    lng_mirrors_check(named, named_count, findings);
    platform_cell_released(doing, platform_place_g_program_owner);
    platform_cell_released(named, platform_place_g_program_owner);
}

// The suffixes a walk seeks, `count` of them, and the set of each at the suffix's place. The first walk counts the
// paths of each set into its count, with `filling` 0. The second fills each set's cell up to its room, with `filling` 1
typedef struct
{
    const char *const *suffixes;
    unsigned int count;
    LngPaths *found;
    unsigned long long *room;
    int filling;
} LngWalk;

// The entry `name` of the folder `folder`, a folder where `folder_exists`. For a folder, each file under it that the
// walk seeks goes into its set. For a file that ends in a suffix the walk seeks, the file goes into its set. Each
// path starts at the folder the run is in
static void lng_files_under(const char *folder, const LngWalk *walk);
static void lng_entry_taken(const char *folder, const char *name, int folder_exists, const LngWalk *walk)
{
    if (lng_same(name, ".") || lng_same(name, ".."))
    {
        return;
    }
    LngPath path;
    VerbaLinea path_line = mmgr_line_over(path.text, sizeof(path.text));
    mmgr_line_put(&path_line, folder);
    mmgr_line_put(&path_line, "/");
    mmgr_line_put(&path_line, name);
    lng_word_kept(&path_line);
    if (folder_exists)
    {
        lng_files_under(path.text, walk);
        return;
    }
    const size_t length = lng_length(name);
    for (unsigned int at = 0u; at < walk->count; at += 1u)
    {
        const size_t ending = lng_length(walk->suffixes[at]);
        if ((length < ending) || !lng_same(&name[length - ending], walk->suffixes[at]))
        {
            continue;
        }
        LngPaths *const found = &walk->found[at];
        if (walk->filling && (found->count >= walk->room[at]))
        {
            lng_refused("the second walk of the tree finds more paths than the first");
        }
        if (walk->filling)
        {
            found->path[found->count] = path;
        }
        found->count += 1ULL;
    }
}

// what one listing of a folder hands to the platform: the folder and the walk that it is part of
typedef struct
{
    const char *folder;
    const LngWalk *walk;
} LngListing;

// one entry of the folder, which the platform heard, taken into the walk
static void lng_entry_heard(void *context, const char *name, int folder)
{
    // Explicit cast takes the context that lng_files_under gave as the listing that it holds
    const LngListing *const listing = (const LngListing *)context;
    lng_entry_taken(listing->folder, name, folder, listing->walk);
}

static void lng_files_under(const char *folder, const LngWalk *walk)
{
    LngListing listing = {folder, walk};
    // a folder that the system does not open adds nothing to the walk
    (void)platform_folder_listed(folder, lng_entry_heard, &listing);
}

// the order of two paths as their bytes order, for a sort
static int lng_path_order(const void *left, const void *right)
{
    return lng_text_order(((const LngPath *)left)->text, ((const LngPath *)right)->text, PLATFORM_TEXT_TO_TERMINATOR);
}

void lng_files_ending(const char *const *suffixes, unsigned int count, LngPaths *found)
{
    static const char *const s_searched[2] = {"src", "utils"};
    // the rooms of the sets, a count of suffixes at most that the caller's array holds
    unsigned long long room[8] = {0ULL};
    if (count > 8u)
    {
        lng_refused("a walk seeks more than 8 suffixes");
    }
    LngWalk walk = {suffixes, count, found, room, 0};
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        found[at].path = NULL;
        found[at].count = 0ULL;
    }
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        lng_files_under(s_searched[at], &walk);
    }
    // the process keeps the paths of the tree until the run ends, past every call but the caller's: the persistent
    // tier
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        room[at] = found[at].count;
        found[at].path = (LngPath *)lng_taken(platform_cell_taken(
            (room[at] + 1ULL) * sizeof(LngPath), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT));
        found[at].count = 0ULL;
    }
    walk.filling = 1;
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        lng_files_under(s_searched[at], &walk);
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        lng_sorted(found[at].path, found[at].count, sizeof(LngPath), lng_path_order);
    }
}

void lng_target_of(const char *path, char *target, size_t capacity)
{
    // the name past the last separator of either kind
    const char *const slash =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '/');
    const char *const back =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '\\');
    const char *const separator = ((back != NULL) && ((slash == NULL) || (back > slash))) ? back : slash;
    const char *const name = (separator != NULL) ? (separator + 1) : path;
    const char *const dot =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '.');
    const size_t length = (dot != NULL) ? (size_t)(dot - name) : lng_length(name);
    const size_t retained = (length < capacity) ? length : (capacity - 1u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = target, .src = name, .bytes = retained);
    target[retained] = '\0';
}

void lng_used_check(const LngTable *table, const char *path, const LngUses *used, LngNotes *defects)
{
    char target[256];
    lng_target_of(path, target, sizeof(target));
    for (unsigned long long at = 0ULL; at < used->count; at += 1ULL)
    {
        unsigned int count = 0u;
        const unsigned int *const rows = lng_rows_of(table, "word", used->use[at].word.text, &count);
        int contained = 0;
        for (unsigned int one = 0u; (one < count) && !contained; one += 1u)
        {
            const char *const row_target = lng_cell_or_none(table, rows[one], "target");
            contained = (row_target[0] == '\0') || lng_same(row_target, target);
        }
        if (!contained)
        {
            VerbaLinea *const note = lng_note_line(defects);
            mmgr_line_put(note, used->use[at].word.text);
            mmgr_line_put(note, " is used at ");
            mmgr_line_put(note, used->use[at].where);
            mmgr_line_put(note, " and no table contains it");
            lng_note_ended(defects);
        }
    }
}

// the first row of the transpiler's own words in `transpiler` whose word is `word`, or the table's count of rows where
// none is
static unsigned int lng_bridge_word_row(const LngTable *transpiler, const char *word)
{
    unsigned int count = 0u;
    const unsigned int *const rows = lng_rows_of(transpiler, "word", word, &count);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (!lng_row_targeted(transpiler, rows[at]))
        {
            return rows[at];
        }
    }
    return transpiler->rows;
}

// the first row of the target table `target` that bridges to the transpiler word `bridge`, or the table's count of
// rows where none does
static unsigned int lng_bridged_row(const LngTable *target, const char *bridge)
{
    unsigned int count = 0u;
    const unsigned int *const rows = lng_rows_of(target, "transpiler", bridge, &count);
    return (count != 0u) ? rows[0] : target->rows;
}

// the start of a note of the target table `name` about its word `word`: "name's word"
static VerbaLinea *lng_target_note(LngNotes *notes, const char *name, const char *word)
{
    VerbaLinea *const note = lng_note_line(notes);
    mmgr_line_put(note, name);
    mmgr_line_put(note, "'s ");
    mmgr_line_put(note, word);
    return note;
}

void lng_target_check(const LngTable *transpiler, const LngTable *target, const char *name, LngNotes *defects,
                      LngNotes *findings)
{
    // each row whose bridge word the transpiler has, with that word as its key; a row of a run after its first
    // bridges twice
    LngKeyed *const keyed = (LngKeyed *)lng_taken(platform_cell_taken(
        ((size_t)target->rows + 1u) * sizeof(LngKeyed), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    unsigned char *const twice = (unsigned char *)lng_taken(platform_cell_cleared(
        (size_t)target->rows + 1u, 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    unsigned long long reached = 0ULL;
    for (unsigned int row = 0u; row < target->rows; row += 1u)
    {
        const char *const bridge = lng_cell_or_none(target, row, "transpiler");
        if ((bridge[0] != '\0') && (lng_bridge_word_row(transpiler, bridge) != transpiler->rows))
        {
            lng_word_set(&keyed[reached].key, bridge, lng_length(bridge));
            keyed[reached].row = row;
            reached += 1ULL;
        }
    }
    lng_keyed_sorted(keyed, reached);
    for (unsigned long long at = 1ULL; at < reached; at += 1ULL)
    {
        if (lng_same(keyed[at - 1ULL].key.text, keyed[at].key.text))
        {
            twice[keyed[at].row] = 1u;
        }
    }
    for (unsigned int row = 0u; row < target->rows; row += 1u)
    {
        const char *const word = lng_cell_or_none(target, row, "word");
        const char *const type = lng_cell_or_none(target, row, "type");
        const char *const bridge = lng_cell_or_none(target, row, "transpiler");
        const int probed = (lng_cell_or_none(target, row, "probe")[0] != '\0');
        const int expected = (lng_cell_or_none(target, row, "expected")[0] != '\0');
        const int typed = lng_same(type, "type");
        if (!lng_one_of(type, g_lng_hol_types, LNG_HOL_TYPES))
        {
            VerbaLinea *const note = lng_target_note(defects, name, word);
            mmgr_line_put(note, " has the type ");
            mmgr_line_put(note, type);
            mmgr_line_put(note, ", which no table names");
            lng_note_ended(defects);
        }
        // a type's probe prints its expected output; a relation's probe runs on the ladder's cases, which give the
        // expected outputs
        if (typed && (probed != expected))
        {
            VerbaLinea *const note = lng_target_note(defects, name, word);
            mmgr_line_put(note, " has a ");
            mmgr_line_put(note, probed ? "probe" : "expected output");
            mmgr_line_put(note, " and no ");
            mmgr_line_put(note, probed ? "expected output" : "probe");
            lng_note_ended(defects);
        }
        if (!typed && expected)
        {
            VerbaLinea *const note = lng_target_note(defects, name, word);
            mmgr_line_put(note, " has an expected output, and the ladder's cases give a relation's outputs");
            lng_note_ended(defects);
        }
        if (bridge[0] == '\0')
        {
            VerbaLinea *const note = lng_target_note(defects, name, word);
            mmgr_line_put(note, " bridges to no transpiler word, and no lift takes it to gsm");
            lng_note_ended(defects);
            continue;
        }
        const unsigned int crossed = lng_bridge_word_row(transpiler, bridge);
        if (crossed == transpiler->rows)
        {
            VerbaLinea *const note = lng_target_note(defects, name, word);
            mmgr_line_put(note, " bridges to ");
            mmgr_line_put(note, bridge);
            mmgr_line_put(note, ", which the transpiler has no word for");
            lng_note_ended(defects);
            continue;
        }
        if (twice[row] != 0u)
        {
            VerbaLinea *const note = lng_note_line(defects);
            mmgr_line_put(note, name);
            mmgr_line_put(note, " bridges to ");
            mmgr_line_put(note, bridge);
            mmgr_line_put(note, " twice");
            lng_note_ended(defects);
        }
        // a type and its bridge agree on width and sign
        if (typed && ((!lng_same(lng_cell_or_none(target, row, "bits"), lng_cell_or_none(transpiler, crossed, "bits"))) ||
                      (!lng_same(lng_cell_or_none(target, row, "signed"),
                                 lng_cell_or_none(transpiler, crossed, "signed")))))
        {
            VerbaLinea *const note = lng_target_note(defects, name, word);
            mmgr_line_put(note, " is ");
            mmgr_line_put(note, lng_cell_or_none(target, row, "bits"));
            mmgr_line_put(note, " bits signed ");
            mmgr_line_put(note, lng_cell_or_none(target, row, "signed"));
            mmgr_line_put(note, " and bridges to ");
            mmgr_line_put(note, bridge);
            mmgr_line_put(note, ", which is ");
            mmgr_line_put(note, lng_cell_or_none(transpiler, crossed, "bits"));
            mmgr_line_put(note, " bits signed ");
            mmgr_line_put(note, lng_cell_or_none(transpiler, crossed, "signed"));
            lng_note_ended(defects);
        }
        // each relation the row marks, its bridge marks too
        LngFew marked;
        LngFew bridge_marked;
        lng_operators_of(target, row, &marked);
        lng_operators_of(transpiler, crossed, &bridge_marked);
        for (unsigned int at = 0u; at < marked.count; at += 1u)
        {
            if (!lng_words_has(bridge_marked.word, bridge_marked.count, marked.word[at].text))
            {
                VerbaLinea *const note = lng_target_note(defects, name, word);
                mmgr_line_put(note, " marks ");
                mmgr_line_put(note, marked.word[at].text);
                mmgr_line_put(note, ", and its bridge ");
                mmgr_line_put(note, bridge);
                mmgr_line_put(note, " does not");
                lng_note_ended(defects);
            }
        }
        // a relation goes to gsm through the ladder anchor of its bridge word
        const char *const anchor = lng_cell_or_none(transpiler, crossed, "anchor");
        if (!typed && (anchor[0] == '\0'))
        {
            VerbaLinea *const note = lng_target_note(findings, name, word);
            mmgr_line_put(note, " bridges to ");
            mmgr_line_put(note, bridge);
            mmgr_line_put(note, ", which has no gsm cases, and no lift goes through it");
            lng_note_ended(findings);
            continue;
        }
        if (!typed && !probed)
        {
            VerbaLinea *const note = lng_target_note(defects, name, word);
            mmgr_line_put(note, " bridges to ");
            mmgr_line_put(note, bridge);
            mmgr_line_put(note, ", which gsm reads as ");
            mmgr_line_put(note, anchor);
            mmgr_line_put(note, ", and has no probe");
            lng_note_ended(defects);
        }
        if (lng_cell_or_none(target, row, "witness")[0] == '\0')
        {
            VerbaLinea *const note = lng_target_note(findings, name, word);
            mmgr_line_put(note, " for ");
            mmgr_line_put(note, bridge);
            mmgr_line_put(note, " has no witness, and no lift goes through it");
            lng_note_ended(findings);
        }
    }
    platform_cell_released(twice, platform_place_g_program_owner);
    platform_cell_released(keyed, platform_place_g_program_owner);
}

void lng_targets_holes(const LngTable *const *targets, const char *const *names, unsigned int count,
                       LngNotes *defects, LngNotes *findings)
{
    // every bridge word a target table gives, with the place of each table that gives it; the first of a run is the
    // first table
    unsigned long long given_count = 0ULL;
    for (unsigned int table = 0u; table < count; table += 1u)
    {
        for (unsigned int row = 0u; row < targets[table]->rows; row += 1u)
        {
            given_count += (lng_cell_or_none(targets[table], row, "transpiler")[0] != '\0') ? 1ULL : 0ULL;
        }
    }
    LngKeyed *const given = (LngKeyed *)lng_taken(platform_cell_taken(
        (given_count + 1ULL) * sizeof(LngKeyed), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    unsigned long long filled = 0ULL;
    for (unsigned int table = 0u; table < count; table += 1u)
    {
        for (unsigned int row = 0u; row < targets[table]->rows; row += 1u)
        {
            const char *const bridge = lng_cell_or_none(targets[table], row, "transpiler");
            if (bridge[0] != '\0')
            {
                lng_word_set(&given[filled].key, bridge, lng_length(bridge));
                given[filled].row = table;
                filled += 1ULL;
            }
        }
    }
    lng_keyed_sorted(given, filled);
    for (unsigned long long at = 0ULL; at < filled;)
    {
        unsigned long long end = at + 1ULL;
        while ((end < filled) && lng_same(given[at].key.text, given[end].key.text))
        {
            end += 1ULL;
        }
        const char *const bridge = given[at].key.text;
        const char *const giver = names[given[at].row];
        const char *first_expected = NULL;
        const char *first_name = NULL;
        for (unsigned int table = 0u; table < count; table += 1u)
        {
            const unsigned int row = lng_bridged_row(targets[table], bridge);
            if (row == targets[table]->rows)
            {
                VerbaLinea *const note = lng_note_line(findings);
                mmgr_line_put(note, names[table]);
                mmgr_line_put(note, " has no row for ");
                mmgr_line_put(note, bridge);
                mmgr_line_put(note, ", which ");
                mmgr_line_put(note, giver);
                mmgr_line_put(note, " bridges to");
                lng_note_ended(findings);
                continue;
            }
            // one bridge word, one output for every target's probe
            const char *const expected = lng_cell_or_none(targets[table], row, "expected");
            if ((first_expected != NULL) && !lng_same(first_expected, expected))
            {
                VerbaLinea *const note = lng_note_line(defects);
                mmgr_line_put(note, first_name);
                mmgr_line_put(note, " expects ");
                mmgr_line_put(note, first_expected);
                mmgr_line_put(note, " for ");
                mmgr_line_put(note, bridge);
                mmgr_line_put(note, ", and ");
                mmgr_line_put(note, names[table]);
                mmgr_line_put(note, " expects ");
                mmgr_line_put(note, expected);
                lng_note_ended(defects);
            }
            first_expected = (first_expected == NULL) ? expected : first_expected;
            first_name = (first_name == NULL) ? names[table] : first_name;
        }
        at = end;
    }
    platform_cell_released(given, platform_place_g_program_owner);
}

// The name of the theorem the line `text` states, into `name`. 1, or 0 where the line states none
static int lng_theorem_name(const char *text, LngWord *name)
{
    static const char s_theorem[] = "theorem ";
    if (lng_text_order(text, s_theorem, (size_t)(sizeof(s_theorem) - 1u)) != 0)
    {
        return 0;
    }
    // a name that Lean keeps for itself goes in guillemets, as «not»
    const char *start = text + sizeof(s_theorem) - 1u;
    const int guarded = (lng_text_order(start, "\xc2\xab", (size_t)(2u)) == 0);
    start += guarded ? 2u : 0u;
    // the name up to a space, a colon or the close of its guillemets. Each lead byte 0xc2 reached is the close where
    // 0xbb follows it, and is part of the name where not
    size_t length = 0u;
    for (;;)
    {
        length += EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &start[length], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = " :\xc2");
        if ((start[length] != '\xc2') || (lng_text_order(&start[length], "\xc2\xbb", (size_t)(2u)) == 0))
        {
            break;
        }
        length += 1u;
    }
    if (name != NULL)
    {
        lng_word_set(name, start, length);
    }
    return 1;
}

void lng_theorem_names(const char *const *line, unsigned int lines, LngWords *names)
{
    unsigned long long count = 0ULL;
    for (unsigned int at = 0u; at < lines; at += 1u)
    {
        count += (unsigned long long)lng_theorem_name(line[at], NULL);
    }
    names->word = lng_words_taken(count);
    unsigned long long filled = 0ULL;
    for (unsigned int at = 0u; at < lines; at += 1u)
    {
        filled += (unsigned long long)lng_theorem_name(line[at], &names->word[filled]);
    }
    names->count = lng_words_settled(names->word, filled);
}

void lng_target_proofs(const LngTable *target, const char *name, const char *path, const LngWords *theorems,
                       LngNotes *findings)
{
    if (theorems == NULL)
    {
        VerbaLinea *const note = lng_note_line(findings);
        mmgr_line_put(note, name);
        mmgr_line_put(note, " has no proof file, ");
        mmgr_line_put(note, path);
        lng_note_ended(findings);
        return;
    }
    for (unsigned int row = 0u; row < target->rows; row += 1u)
    {
        const char *const bridge = lng_cell_or_none(target, row, "transpiler");
        // a type and a hole have no proof to give: a type is a width, and a hole is no symbol of the relation
        if (lng_same(lng_cell_or_none(target, row, "type"), "type") || (bridge[0] == '\0') ||
            (lng_cell_or_none(target, row, "witness")[0] == '\0'))
        {
            continue;
        }
        if (!lng_words_has(theorems->word, theorems->count, bridge))
        {
            VerbaLinea *const note = lng_target_note(findings, name, lng_cell_or_none(target, row, "word"));
            mmgr_line_put(note, " for ");
            mmgr_line_put(note, bridge);
            mmgr_line_put(note, " has no proof in ");
            mmgr_line_put(note, path);
            lng_note_ended(findings);
        }
    }
}

const char *lng_side_anchor(const char *operation)
{
    if ((operation[0] == '\0') || lng_same(operation, "-"))
    {
        return NULL;
    }
    // a side that keeps its bit copies it, and a side that reaches the other bit inverts it
    return lng_same(operation, "=") ? "copy" : "invert";
}

// the transpiler's own word whose anchor is `anchor`, or NULL where no word or two words have it
static const char *lng_anchor_word(const LngTable *transpiler, const char *anchor)
{
    unsigned int count = 0u;
    const unsigned int *const rows = lng_rows_of(transpiler, "anchor", anchor, &count);
    const char *found = NULL;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (lng_row_targeted(transpiler, rows[at]))
        {
            continue;
        }
        if (found != NULL)
        {
            return NULL;
        }
        found = lng_cell_or_none(transpiler, rows[at], "word");
    }
    return found;
}

int lng_asm_form(const LngTable *transpiler, const LngTable *table, unsigned int row, const char **left,
                 const char **right)
{
    const char *const left_anchor = lng_side_anchor(lng_cell_or_none(table, row, "left"));
    const char *const right_anchor = lng_side_anchor(lng_cell_or_none(table, row, "right"));
    if ((left_anchor == NULL) || (right_anchor == NULL))
    {
        return 0;
    }
    *left = lng_anchor_word(transpiler, left_anchor);
    *right = lng_anchor_word(transpiler, right_anchor);
    return (*left != NULL) && (*right != NULL);
}

unsigned int lng_asm_forms(const LngTable *transpiler, const LngTable *table, LngNotes *defects, LngNotes *findings)
{
    LngWord *const mnemonics = lng_words_taken(table->rows);
    for (unsigned int row = 0u; row < table->rows; row += 1u)
    {
        const char *const mnemonic = lng_cell_or_none(table, row, "mnemonic");
        lng_word_set(&mnemonics[row], mnemonic, lng_length(mnemonic));
        const char *const left = lng_side_anchor(lng_cell_or_none(table, row, "left"));
        const char *const right = lng_side_anchor(lng_cell_or_none(table, row, "right"));
        const char *const sides[2] = {left, right};
        for (unsigned int side = 0u; side < 2u; side += 1u)
        {
            if ((sides[side] != NULL) && (lng_anchor_word(transpiler, sides[side]) == NULL))
            {
                VerbaLinea *const note = lng_note_line(defects);
                lng_transition_put(note, table, row);
                mmgr_line_put(note, " takes the anchor ");
                mmgr_line_put(note, sides[side]);
                mmgr_line_put(note, ", and no one transpiler word has it");
                lng_note_ended(defects);
            }
        }
    }
    const unsigned long long mnemonic_count = lng_words_settled(mnemonics, table->rows);
    unsigned int formed = 0u;
    for (unsigned long long at = 0ULL; at < mnemonic_count; at += 1ULL)
    {
        unsigned int count = 0u;
        const unsigned int *const rows = lng_rows_of(table, "mnemonic", mnemonics[at].text, &count);
        unsigned int given = 0u;
        for (unsigned int one = 0u; one < count; one += 1u)
        {
            const char *left = NULL;
            const char *right = NULL;
            given += lng_asm_form(transpiler, table, rows[one], &left, &right) ? 1u : 0u;
        }
        if (given == 0u)
        {
            VerbaLinea *const note = lng_note_line(findings);
            mmgr_line_put(note, mnemonics[at].text);
            mmgr_line_put(note, " has no transpiler form: no transition of it gives each side a bit");
            lng_note_ended(findings);
        }
        formed += (given != 0u) ? 1u : 0u;
    }
    platform_cell_released(mnemonics, platform_place_g_program_owner);
    return formed;
}

const char *lng_g_anchor(const LngTable *hol, const LngTable *transpiler, const char *symbol, const char **word)
{
    unsigned int count = 0u;
    const unsigned int *const rows = lng_rows_of(hol, "type", "core op", &count);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int row = rows[at];
        if (!lng_same(lng_cell_or_none(hol, row, symbol), "1"))
        {
            continue;
        }
        *word = lng_cell_or_none(hol, row, "word");
        // a core op crosses to the transpiler's word of its own name, where its row names no other
        const char *const crossed = lng_cell_or_none(hol, row, "transpiler");
        const unsigned int bridge = lng_bridge_word_row(transpiler, (crossed[0] != '\0') ? crossed : *word);
        if (bridge == transpiler->rows)
        {
            return NULL;
        }
        const char *const anchor = lng_cell_or_none(transpiler, bridge, "anchor");
        return (anchor[0] != '\0') ? anchor : NULL;
    }
    *word = NULL;
    return NULL;
}

// The operators each row of `hol` that is no type marks, into `symbols` where it is not NULL. The answer is their
// count
static unsigned long long lng_symbols(const LngTable *hol, LngWord *symbols)
{
    unsigned long long count = 0ULL;
    for (unsigned int row = 0u; row < hol->rows; row += 1u)
    {
        if (lng_same(lng_cell_or_none(hol, row, "type"), "type"))
        {
            continue;
        }
        LngFew operators;
        lng_operators_of(hol, row, &operators);
        for (unsigned int at = 0u; (symbols != NULL) && (at < operators.count); at += 1u)
        {
            symbols[count + at] = operators.word[at];
        }
        count += operators.count;
    }
    return count;
}

unsigned int lng_g_bindings(const LngTable *hol, const LngTable *transpiler, LngNotes *findings)
{
    LngWord *const symbols = lng_words_taken(lng_symbols(hol, NULL));
    const unsigned long long symbol_count = lng_words_settled(symbols, lng_symbols(hol, symbols));
    unsigned int bound = 0u;
    for (unsigned long long at = 0ULL; at < symbol_count; at += 1ULL)
    {
        const char *word = NULL;
        if (lng_g_anchor(hol, transpiler, symbols[at].text, &word) != NULL)
        {
            bound += 1u;
            continue;
        }
        VerbaLinea *const note = lng_note_line(findings);
        mmgr_line_put(note, "the .g operator ");
        mmgr_line_put(note, symbols[at].text);
        if (word == NULL)
        {
            mmgr_line_put(note, " has no core op, and no gsm cases");
        }
        else
        {
            mmgr_line_put(note, " reads ");
            mmgr_line_put(note, word);
            mmgr_line_put(note, ", which has no gsm cases");
        }
        lng_note_ended(findings);
    }
    platform_cell_released(symbols, platform_place_g_program_owner);
    return bound;
}
