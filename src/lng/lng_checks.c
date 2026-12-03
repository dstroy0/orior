// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// lng_checks.c: the checks of the language tables against the forms, against each other and against the
// targets. It also holds the files of the tree that the checks read, and the anchors of the forms.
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

// the families of the operators `its` that the checks know, added to `checked`
static void lng_checked_add(const LngList *its, LngList *checked)
{
    if (its == NULL)
    {
        return;
    }
    for (unsigned int one = 0u; one < its->count; one += 1u)
    {
        const char *const family = lng_family(its->text[one]);
        if (lng_one_of(family, g_lng_checked, LNG_CHECKED))
        {
            lng_set_add(checked, family);
        }
    }
}

void lng_form_findings(const LngTable *table, const LngList *names, const LngList *texts, LngList *findings)
{
    // the operators each word claims, every row of it taken together, C's operator for each
    LngSets claims = {{NULL, 0u, 0u}, NULL, 0u};
    LngList doing = {NULL, 0u, 0u};
    for (unsigned int row = 0u; row < table->rows; row += 1u)
    {
        // a target's own word names no form of the transpiler's
        if (lng_row_targeted(table, row))
        {
            continue;
        }
        const char *const word = lng_cell_or_none(table, row, "word");
        LngList *const claimed = lng_sets_at(&claims, word);
        LngList operators = {NULL, 0u, 0u};
        lng_operators_of(table, row, &operators);
        for (unsigned int at = 0u; at < operators.count; at += 1u)
        {
            lng_set_add(claimed, operators.text[at]);
        }
        lng_list_free(&operators);
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = lng_cell_or_none(table, row, "type"),
                       .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "doing", .ci = EMBED_FALSE))
        {
            lng_set_add(&doing, word);
        }
    }
    for (unsigned int form = 0u; form < names->count; form += 1u)
    {
        const char *const name = names->text[form];
        LngList words = {NULL, 0u, 0u};
        lng_words_of(name, &words);
        LngList claimed = {NULL, 0u, 0u};
        for (unsigned int at = 0u; at < words.count; at += 1u)
        {
            const LngList *const its = lng_sets_get(&claims, words.text[at]);
            for (unsigned int one = 0u; (its != NULL) && (one < its->count); one += 1u)
            {
                lng_set_add(&claimed, lng_family(its->text[one]));
            }
        }
        LngList written = {NULL, 0u, 0u};
        lng_c_operators(texts->text[form], &written);
        for (unsigned int at = 0u; at < words.count; at += 1u)
        {
            const LngList *const its = lng_sets_get(&claims, words.text[at]);
            LngList checked = {NULL, 0u, 0u};
            lng_checked_add(its, &checked);
            int writes = 0;
            for (unsigned int one = 0u; (one < checked.count) && !writes; one += 1u)
            {
                writes = lng_set_has(&written, checked.text[one]);
            }
            if (lng_set_has(&doing, words.text[at]) && (checked.count != 0u) && !writes)
            {
                char *const claim = lng_list_joined(&checked, " ");
                {
                    LngNote lng_note;
                    lng_note_begun(&lng_note, findings);
                    mmgr_line_put(&lng_note.line, name);
                    mmgr_line_put(&lng_note.line, " claims ");
                    mmgr_line_put(&lng_note.line, claim);
                    mmgr_line_put(&lng_note.line, " through ");
                    mmgr_line_put(&lng_note.line, words.text[at]);
                    mmgr_line_put(&lng_note.line, ", and its form writes none of it");
                    lng_note_written(&lng_note);
                }
                platform_cell_released(claim, platform_place_g_program_owner);
            }
            lng_list_free(&checked);
        }
        LngList unclaimed = {NULL, 0u, 0u};
        for (unsigned int at = 0u; at < written.count; at += 1u)
        {
            if (!lng_set_has(&claimed, written.text[at]))
            {
                lng_set_add(&unclaimed, written.text[at]);
            }
        }
        if (unclaimed.count != 0u)
        {
            char *const unclaimed_text = lng_list_joined(&unclaimed, " ");
            {
                LngNote lng_note;
                lng_note_begun(&lng_note, findings);
                mmgr_line_put(&lng_note.line, name);
                mmgr_line_put(&lng_note.line, " writes ");
                mmgr_line_put(&lng_note.line, unclaimed_text);
                mmgr_line_put(&lng_note.line, ", which no word of its name claims");
                lng_note_written(&lng_note);
            }
            platform_cell_released(unclaimed_text, platform_place_g_program_owner);
        }
        lng_list_free(&unclaimed);
        lng_list_free(&written);
        lng_list_free(&claimed);
        lng_list_free(&words);
    }
    lng_list_free(&doing);
    lng_sets_free(&claims);
}

// The last row of `table` with the word `word` and the type `type`, or the table's count of rows where none is. A row
// with a target is not a row of the transpiler, and this skips it
static unsigned int lng_row_of(const LngTable *table, const char *word, const char *type)
{
    unsigned int found = table->rows;
    for (unsigned int row = 0u; row < table->rows; row += 1u)
    {
        found = (!lng_row_targeted(table, row) &&
                 EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = lng_cell_or_none(table, row, "word"),
                            .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = word, .ci = EMBED_FALSE) &&
                 EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = lng_cell_or_none(table, row, "type"),
                            .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = type, .ci = EMBED_FALSE))
                    ? row
                    : found;
    }
    return found;
}

void lng_hol_check(const LngTable *transpiler, const LngTable *hol, LngList *defects, LngList *findings)
{
    LngList things = {NULL, 0u, 0u};
    LngList words = {NULL, 0u, 0u};
    // the high order language crosses into the transpiler's own words, and no target's word
    for (unsigned int row = 0u; row < transpiler->rows; row += 1u)
    {
        if (lng_row_targeted(transpiler, row))
        {
            continue;
        }
        lng_set_add(&words, lng_cell_or_none(transpiler, row, "word"));
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = lng_cell_or_none(transpiler, row, "type"),
                       .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "thing", .ci = EMBED_FALSE))
        {
            lng_set_add(&things, lng_cell_or_none(transpiler, row, "word"));
        }
    }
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
        if (!lng_set_has(&words, crossed))
        {
            LngNote lng_note;
            lng_note_begun(&lng_note, defects);
            mmgr_line_put(&lng_note.line, word);
            mmgr_line_put(&lng_note.line, " crosses to ");
            mmgr_line_put(&lng_note.line, crossed);
            mmgr_line_put(&lng_note.line, ", which the transpiler has no word for");
            lng_note_written(&lng_note);
        }
        else if ((other != transpiler->rows) &&
                 ((!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = lng_cell_or_none(transpiler, other, "bits"),
                               .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = bits, .ci = EMBED_FALSE)) ||
                  (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = lng_cell_or_none(transpiler, other, "signed"),
                               .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = sign, .ci = EMBED_FALSE))))
        {
            LngNote lng_note;
            lng_note_begun(&lng_note, defects);
            mmgr_line_put(&lng_note.line, word);
            mmgr_line_put(&lng_note.line, " is ");
            mmgr_line_put(&lng_note.line, bits);
            mmgr_line_put(&lng_note.line, " bits signed ");
            mmgr_line_put(&lng_note.line, sign);
            mmgr_line_put(&lng_note.line, " and crosses to ");
            mmgr_line_put(&lng_note.line, lng_cell_or_none(transpiler, other, "word"));
            mmgr_line_put(&lng_note.line, ", which is ");
            mmgr_line_put(&lng_note.line, lng_cell_or_none(transpiler, other, "bits"));
            mmgr_line_put(&lng_note.line, " bits signed ");
            mmgr_line_put(&lng_note.line, lng_cell_or_none(transpiler, other, "signed"));
            lng_note_written(&lng_note);
        }
    }
    LngList found = {NULL, 0u, 0u};
    for (unsigned int row = 0u; row < hol->rows; row += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = lng_cell_or_none(hol, row, "type"),
                       .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "type", .ci = EMBED_FALSE))
        {
            LngList width = {NULL, 0u, 0u};
            {
                LngNote lng_note;
                lng_note_begun(&lng_note, &width);
                mmgr_line_put(&lng_note.line, lng_cell_or_none(hol, row, "bits"));
                mmgr_line_put(&lng_note.line, "\x1f");
                mmgr_line_put(&lng_note.line, lng_cell_or_none(hol, row, "signed"));
                lng_note_written(&lng_note);
            }
            lng_set_add(&found, width.text[0]);
            lng_list_free(&width);
        }
    }
    for (unsigned int at = 0u; at < things.count; at += 1u)
    {
        const unsigned int row = lng_row_of(transpiler, things.text[at], "thing");
        const char *const bits = lng_cell_or_none(transpiler, row, "bits");
        const char *const sign = lng_cell_or_none(transpiler, row, "signed");
        LngList width = {NULL, 0u, 0u};
        {
            LngNote lng_note;
            lng_note_begun(&lng_note, &width);
            mmgr_line_put(&lng_note.line, bits);
            mmgr_line_put(&lng_note.line, "\x1f");
            mmgr_line_put(&lng_note.line, sign);
            lng_note_written(&lng_note);
        }
        if (lng_one_of(bits, g_lng_hol_bits, LNG_HOL_BITS) && !lng_set_has(&found, width.text[0]))
        {
            LngNote lng_note;
            lng_note_begun(&lng_note, findings);
            mmgr_line_put(&lng_note.line, "the transpiler's ");
            mmgr_line_put(&lng_note.line, things.text[at]);
            mmgr_line_put(&lng_note.line, " is ");
            mmgr_line_put(&lng_note.line, bits);
            mmgr_line_put(&lng_note.line, " bits signed ");
            mmgr_line_put(&lng_note.line, sign);
            mmgr_line_put(&lng_note.line, ", and no high order type is");
            lng_note_written(&lng_note);
        }
        lng_list_free(&width);
    }

    LngList hol_means = {NULL, 0u, 0u};
    LngSets ops = {{NULL, 0u, 0u}, NULL, 0u};
    for (unsigned int row = 0u; row < hol->rows; row += 1u)
    {
        LngList operators = {NULL, 0u, 0u};
        lng_operators_of(hol, row, &operators);
        const int core = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = lng_cell_or_none(hol, row, "type"),
                                     .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "core op", .ci = EMBED_FALSE));
        for (unsigned int at = 0u; at < operators.count; at += 1u)
        {
            lng_set_add(&hol_means, operators.text[at]);
            if (core)
            {
                lng_set_add(lng_sets_at(&ops, operators.text[at]), lng_cell_or_none(hol, row, "word"));
            }
        }
        lng_list_free(&operators);
    }
    LngSets transpiler_means = {{NULL, 0u, 0u}, NULL, 0u};
    for (unsigned int row = 0u; row < transpiler->rows; row += 1u)
    {
        LngList operators = {NULL, 0u, 0u};
        lng_operators_of(transpiler, row, &operators);
        for (unsigned int at = 0u; at < operators.count; at += 1u)
        {
            lng_set_add(lng_sets_at(&transpiler_means, operators.text[at]), lng_cell_or_none(transpiler, row, "word"));
        }
        lng_list_free(&operators);
    }
    for (unsigned int at = 0u; at < transpiler_means.key.count; at += 1u)
    {
        const char *const operator_text = transpiler_means.key.text[at];
        if (!lng_set_has(&hol_means, operator_text) && !lng_one_of(operator_text, g_lng_hol_as_c, LNG_HOL_AS_C))
        {
            char *const meant = lng_list_joined(&transpiler_means.set[at], ", ");
            {
                LngNote lng_note;
                lng_note_begun(&lng_note, findings);
                mmgr_line_put(&lng_note.line, "the high order language has no word for ");
                mmgr_line_put(&lng_note.line, operator_text);
                mmgr_line_put(&lng_note.line, ", which the transpiler means by ");
                mmgr_line_put(&lng_note.line, meant);
                lng_note_written(&lng_note);
            }
            platform_cell_released(meant, platform_place_g_program_owner);
        }
    }
    for (unsigned int row = 0u; row < transpiler->rows; row += 1u)
    {
        if (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = lng_cell_or_none(transpiler, row, "type"),
                        .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "doing", .ci = EMBED_FALSE))
        {
            continue;
        }
        const char *const word = lng_cell_or_none(transpiler, row, "word");
        LngList operators = {NULL, 0u, 0u};
        lng_operators_of(transpiler, row, &operators);
        for (unsigned int at = 0u; at < operators.count; at += 1u)
        {
            const LngList *const core = lng_sets_get(&ops, operators.text[at]);
            if ((core != NULL) && !lng_set_has(core, word))
            {
                char *const named = lng_list_joined(core, ", ");
                {
                    LngNote lng_note;
                    lng_note_begun(&lng_note, findings);
                    mmgr_line_put(&lng_note.line, "the transpiler names ");
                    mmgr_line_put(&lng_note.line, operators.text[at]);
                    mmgr_line_put(&lng_note.line, " ");
                    mmgr_line_put(&lng_note.line, word);
                    mmgr_line_put(&lng_note.line, " where the core op is ");
                    mmgr_line_put(&lng_note.line, named);
                    lng_note_written(&lng_note);
                }
                platform_cell_released(named, platform_place_g_program_owner);
            }
        }
        lng_list_free(&operators);
    }
    lng_sets_free(&transpiler_means);
    lng_sets_free(&ops);
    lng_list_free(&hol_means);
    lng_list_free(&found);
    lng_list_free(&words);
    lng_list_free(&things);
}

const char *lng_arrow_of(const LngTable *table, unsigned int row)
{
    const char *const left = lng_cell_or_none(table, row, "left");
    const char *const right = lng_cell_or_none(table, row, "right");
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = lng_cell_or_none(table, row, "table"),
                   .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "the branch pair", .ci = EMBED_FALSE))
    {
        return "";
    }
    if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = left, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "-",
                    .ci = EMBED_FALSE)) ||
        (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = right, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "-",
                    .ci = EMBED_FALSE)))
    {
        return "*>";
    }
    if ((!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = left, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "=",
                     .ci = EMBED_FALSE)) &&
        (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = right, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "=",
                     .ci = EMBED_FALSE)))
    {
        return "x>";
    }
    return "->";
}

// the mirror of `side`, with lead and rite in each other's places
static const char *lng_mirror(const char *side)
{
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = side, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "lead",
                   .ci = EMBED_FALSE))
    {
        return "rite";
    }
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = side, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "rite",
                   .ci = EMBED_FALSE))
    {
        return "lead";
    }
    return side;
}

// the `field`th field of `key`, its fields apart by \x1f, copied into an allocation of the caller's to free
static char *lng_key_field(const char *key, unsigned int field)
{
    size_t start = 0u;
    size_t size = 0u;
    if (!lng_field(key, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = key, .cap = PLATFORM_TEXT_TO_TERMINATOR), '\x1f',
                   field, &start, &size))
    {
        return lng_copy("", 0u);
    }
    return lng_copy(&key[start], size);
}

void lng_asm_check(const LngTable *table, LngList *defects, LngList *findings)
{
    for (unsigned int row = 0u; row < table->rows; row += 1u)
    {
        const char *const arrow = lng_arrow_of(table, row);
        const char *const written = lng_cell(table, row, "arrow");
        const char *const given = (written != NULL) ? written : arrow;
        if (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = given, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = arrow,
                        .ci = EMBED_FALSE))
        {
            LngNote lng_note;
            lng_note_begun(&lng_note, defects);
            mmgr_line_put(&lng_note.line, lng_cell_or_none(table, row, "past"));
            mmgr_line_put(&lng_note.line, " to ");
            mmgr_line_put(&lng_note.line, lng_cell_or_none(table, row, "present"));
            mmgr_line_put(&lng_note.line, " in ");
            mmgr_line_put(&lng_note.line, lng_cell_or_none(table, row, "table"));
            mmgr_line_put(&lng_note.line, " is written ");
            mmgr_line_put(&lng_note.line, (given[0] != '\0') ? given : "no arrow");
            mmgr_line_put(&lng_note.line, " and its bits give ");
            mmgr_line_put(&lng_note.line, (arrow[0] != '\0') ? arrow : "none");
            lng_note_written(&lng_note);
        }
    }
    LngList states = {NULL, 0u, 0u};
    LngList mnemonics = {NULL, 0u, 0u};
    for (unsigned int row = 0u; row < table->rows; row += 1u)
    {
        lng_set_add(&states, lng_cell_or_none(table, row, "past"));
        lng_set_add(&states, lng_cell_or_none(table, row, "present"));
        lng_set_add(&mnemonics, lng_cell_or_none(table, row, "mnemonic"));
    }
    for (unsigned int at = 0u; at < mnemonics.count; at += 1u)
    {
        if (!lng_set_has(&states, mnemonics.text[at]))
        {
            continue;
        }
        LngList transitions = {NULL, 0u, 0u};
        for (unsigned int row = 0u; row < table->rows; row += 1u)
        {
            if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = lng_cell_or_none(table, row, "mnemonic"),
                           .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = mnemonics.text[at], .ci = EMBED_FALSE))
            {
                LngNote lng_note;
                lng_note_begun(&lng_note, &transitions);
                mmgr_line_put(&lng_note.line, lng_cell_or_none(table, row, "past"));
                mmgr_line_put(&lng_note.line, " to ");
                mmgr_line_put(&lng_note.line, lng_cell_or_none(table, row, "present"));
                mmgr_line_put(&lng_note.line, " in ");
                mmgr_line_put(&lng_note.line, lng_cell_or_none(table, row, "table"));
                lng_note_written(&lng_note);
            }
        }
        char *const joined = lng_list_joined(&transitions, ", ");
        {
            LngNote lng_note;
            lng_note_begun(&lng_note, findings);
            mmgr_line_put(&lng_note.line, mnemonics.text[at]);
            mmgr_line_put(&lng_note.line, " is a state and also the mnemonic of ");
            mmgr_line_put(&lng_note.line, joined);
            lng_note_written(&lng_note);
        }
        platform_cell_released(joined, platform_place_g_program_owner);
        lng_list_free(&transitions);
    }

    // A key for each transition: its table, its past and its present, with \x1f between them. The \x1f sorts before
    // every character of a cell, and the keys sort in the order of the three. Each key maps to the mnemonics each
    // table gives the transition
    LngSets named = {{NULL, 0u, 0u}, NULL, 0u};
    LngSets doing = {{NULL, 0u, 0u}, NULL, 0u};
    for (unsigned int row = 0u; row < table->rows; row += 1u)
    {
        LngList key = {NULL, 0u, 0u};
        {
            LngNote lng_note;
            lng_note_begun(&lng_note, &key);
            mmgr_line_put(&lng_note.line, lng_cell_or_none(table, row, "table"));
            mmgr_line_put(&lng_note.line, "\x1f");
            mmgr_line_put(&lng_note.line, lng_cell_or_none(table, row, "past"));
            mmgr_line_put(&lng_note.line, "\x1f");
            mmgr_line_put(&lng_note.line, lng_cell_or_none(table, row, "present"));
            lng_note_written(&lng_note);
        }
        lng_set_add(lng_sets_at(&named, key.text[0]), lng_cell_or_none(table, row, "mnemonic"));
        lng_list_free(&key);
        const char *const left = lng_cell_or_none(table, row, "left");
        const char *const right = lng_cell_or_none(table, row, "right");
        if ((!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = left, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "-",
                         .ci = EMBED_FALSE)) &&
            (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = right, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "-",
                         .ci = EMBED_FALSE)))
        {
            LngList pair = {NULL, 0u, 0u};
            {
                LngNote lng_note;
                lng_note_begun(&lng_note, &pair);
                mmgr_line_put(&lng_note.line, left);
                mmgr_line_put(&lng_note.line, "\x1f");
                mmgr_line_put(&lng_note.line, right);
                lng_note_written(&lng_note);
            }
            lng_set_add(lng_sets_at(&doing, lng_cell_or_none(table, row, "mnemonic")), pair.text[0]);
            lng_list_free(&pair);
        }
    }
    LngSets across = {{NULL, 0u, 0u}, NULL, 0u};
    for (unsigned int at = 0u; at < named.key.count; at += 1u)
    {
        char *const table_name = lng_key_field(named.key.text[at], 0u);
        char *const past = lng_key_field(named.key.text[at], 1u);
        char *const present = lng_key_field(named.key.text[at], 2u);
        if (named.set[at].count > 1u)
        {
            char *const both = lng_list_joined(&named.set[at], " and ");
            {
                LngNote lng_note;
                lng_note_begun(&lng_note, defects);
                mmgr_line_put(&lng_note.line, table_name);
                mmgr_line_put(&lng_note.line, " names ");
                mmgr_line_put(&lng_note.line, past);
                mmgr_line_put(&lng_note.line, " to ");
                mmgr_line_put(&lng_note.line, present);
                mmgr_line_put(&lng_note.line, " both ");
                mmgr_line_put(&lng_note.line, both);
                lng_note_written(&lng_note);
            }
            platform_cell_released(both, platform_place_g_program_owner);
        }
        if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = table_name, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = g_lng_matrix, .ci = EMBED_FALSE)) ||
            (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = table_name, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = g_lng_high_energy_matrix, .ci = EMBED_FALSE)))
        {
            LngList key = {NULL, 0u, 0u};
            {
                LngNote lng_note;
                lng_note_begun(&lng_note, &key);
                mmgr_line_put(&lng_note.line, past);
                mmgr_line_put(&lng_note.line, "\x1f");
                mmgr_line_put(&lng_note.line, present);
                lng_note_written(&lng_note);
            }
            lng_set_add(lng_sets_at(&across, key.text[0]), table_name);
            lng_list_free(&key);
        }
        platform_cell_released(table_name, platform_place_g_program_owner);
        platform_cell_released(past, platform_place_g_program_owner);
        platform_cell_released(present, platform_place_g_program_owner);
    }
    for (unsigned int at = 0u; at < across.key.count; at += 1u)
    {
        char *const past = lng_key_field(across.key.text[at], 0u);
        char *const present = lng_key_field(across.key.text[at], 1u);
        LngList names = {NULL, 0u, 0u};
        LngList each = {NULL, 0u, 0u};
        for (unsigned int one = 0u; one < across.set[at].count; one += 1u)
        {
            LngList key = {NULL, 0u, 0u};
            {
                LngNote lng_note;
                lng_note_begun(&lng_note, &key);
                mmgr_line_put(&lng_note.line, across.set[at].text[one]);
                mmgr_line_put(&lng_note.line, "\x1f");
                mmgr_line_put(&lng_note.line, past);
                mmgr_line_put(&lng_note.line, "\x1f");
                mmgr_line_put(&lng_note.line, present);
                lng_note_written(&lng_note);
            }
            const LngList *const its = lng_sets_get(&named, key.text[0]);
            for (unsigned int name = 0u; name < its->count; name += 1u)
            {
                lng_set_add(&names, its->text[name]);
            }
            char *const joined = lng_list_joined(its, " ");
            lng_list_add(&each, joined);
            platform_cell_released(joined, platform_place_g_program_owner);
            lng_list_free(&key);
        }
        if ((across.set[at].count > 1u) && (names.count > 1u) && !lng_set_has(&names, "sync"))
        {
            char *const joined = lng_list_joined(&each, " in one matrix and ");
            {
                LngNote lng_note;
                lng_note_begun(&lng_note, findings);
                mmgr_line_put(&lng_note.line, past);
                mmgr_line_put(&lng_note.line, " to ");
                mmgr_line_put(&lng_note.line, present);
                mmgr_line_put(&lng_note.line, " is ");
                mmgr_line_put(&lng_note.line, joined);
                lng_note_written(&lng_note);
            }
            platform_cell_released(joined, platform_place_g_program_owner);
        }
        lng_list_free(&each);
        lng_list_free(&names);
        platform_cell_released(past, platform_place_g_program_owner);
        platform_cell_released(present, platform_place_g_program_owner);
    }
    for (unsigned int at = 0u; at < doing.key.count; at += 1u)
    {
        if (doing.set[at].count <= 1u)
        {
            continue;
        }
        LngList pairs = {NULL, 0u, 0u};
        for (unsigned int one = 0u; one < doing.set[at].count; one += 1u)
        {
            char *const left = lng_key_field(doing.set[at].text[one], 0u);
            char *const right = lng_key_field(doing.set[at].text[one], 1u);
            {
                LngNote lng_note;
                lng_note_begun(&lng_note, &pairs);
                mmgr_line_put(&lng_note.line, "left ");
                mmgr_line_put(&lng_note.line, left);
                mmgr_line_put(&lng_note.line, " right ");
                mmgr_line_put(&lng_note.line, right);
                lng_note_written(&lng_note);
            }
            platform_cell_released(left, platform_place_g_program_owner);
            platform_cell_released(right, platform_place_g_program_owner);
        }
        char *const joined = lng_list_joined(&pairs, ", ");
        {
            LngNote lng_note;
            lng_note_begun(&lng_note, findings);
            mmgr_line_put(&lng_note.line, doing.key.text[at]);
            mmgr_line_put(&lng_note.line, " does ");
            mmgr_line_put(&lng_note.line, joined);
            mmgr_line_put(&lng_note.line, " to the pair");
            lng_note_written(&lng_note);
        }
        platform_cell_released(joined, platform_place_g_program_owner);
        lng_list_free(&pairs);
    }
    for (unsigned int at = 0u; at < named.key.count; at += 1u)
    {
        char *const table_name = lng_key_field(named.key.text[at], 0u);
        char *const past = lng_key_field(named.key.text[at], 1u);
        char *const present = lng_key_field(named.key.text[at], 2u);
        const char *const mirror_past = lng_mirror(past);
        const char *const mirror_present = lng_mirror(present);
        LngList key = {NULL, 0u, 0u};
        {
            LngNote lng_note;
            lng_note_begun(&lng_note, &key);
            mmgr_line_put(&lng_note.line, table_name);
            mmgr_line_put(&lng_note.line, "\x1f");
            mmgr_line_put(&lng_note.line, mirror_past);
            mmgr_line_put(&lng_note.line, "\x1f");
            mmgr_line_put(&lng_note.line, mirror_present);
            lng_note_written(&lng_note);
        }
        const LngList *const mirror = lng_sets_get(&named, key.text[0]);
        const int order = lng_text_order(past, mirror_past, PLATFORM_TEXT_TO_TERMINATOR);
        const int sooner =
            (order < 0) || ((order == 0) && (lng_text_order(present, mirror_present, PLATFORM_TEXT_TO_TERMINATOR) < 0));
        if ((!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = key.text[0], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                         .other = named.key.text[at], .ci = EMBED_FALSE)) &&
            (mirror != NULL) && !lng_list_same(mirror, &named.set[at]) && sooner)
        {
            char *const mine = lng_list_joined(&named.set[at], " ");
            char *const theirs = lng_list_joined(mirror, " ");
            {
                LngNote lng_note;
                lng_note_begun(&lng_note, findings);
                mmgr_line_put(&lng_note.line, table_name);
                mmgr_line_put(&lng_note.line, " names ");
                mmgr_line_put(&lng_note.line, past);
                mmgr_line_put(&lng_note.line, " to ");
                mmgr_line_put(&lng_note.line, present);
                mmgr_line_put(&lng_note.line, " ");
                mmgr_line_put(&lng_note.line, mine);
                mmgr_line_put(&lng_note.line, " and its mirror ");
                mmgr_line_put(&lng_note.line, mirror_past);
                mmgr_line_put(&lng_note.line, " to ");
                mmgr_line_put(&lng_note.line, mirror_present);
                mmgr_line_put(&lng_note.line, " ");
                mmgr_line_put(&lng_note.line, theirs);
                lng_note_written(&lng_note);
            }
            platform_cell_released(mine, platform_place_g_program_owner);
            platform_cell_released(theirs, platform_place_g_program_owner);
        }
        lng_list_free(&key);
        platform_cell_released(table_name, platform_place_g_program_owner);
        platform_cell_released(past, platform_place_g_program_owner);
        platform_cell_released(present, platform_place_g_program_owner);
    }
    lng_sets_free(&across);
    lng_sets_free(&doing);
    lng_sets_free(&named);
    lng_list_free(&mnemonics);
    lng_list_free(&states);
}

// the suffixes a walk seeks, `count` of them, and the set of each, at the suffix's place
typedef struct
{
    const char *const *suffixes;
    unsigned int count;
    LngList *found;
} LngWalk;

// The entry `name` of the folder `folder`, a folder where `folder_exists`. For a folder, each file under it that the
// walk seeks goes into its set. For a file that ends in a suffix the walk seeks, the file goes into its set. Each
// path starts at the folder the run is in
static void lng_files_under(const char *folder, const LngWalk *walk);
static void lng_entry_taken(const char *folder, const char *name, int folder_exists, const LngWalk *walk)
{
    if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = ".",
                    .ci = EMBED_FALSE)) ||
        (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "..",
                    .ci = EMBED_FALSE)))
    {
        return;
    }
    LngList path = {NULL, 0u, 0u};
    {
        LngNote lng_note;
        lng_note_begun(&lng_note, &path);
        mmgr_line_put(&lng_note.line, folder);
        mmgr_line_put(&lng_note.line, "/");
        mmgr_line_put(&lng_note.line, name);
        lng_note_written(&lng_note);
    }
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    if (folder_exists)
    {
        lng_files_under(path.text[0], walk);
    }
    for (unsigned int at = 0u; !folder_exists && (at < walk->count); at += 1u)
    {
        const size_t ending =
            EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = walk->suffixes[at], .cap = PLATFORM_TEXT_TO_TERMINATOR);
        if ((length >= ending) &&
            (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = &name[length - ending], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = walk->suffixes[at], .ci = EMBED_FALSE)))
        {
            lng_set_add(&walk->found[at], path.text[0]);
        }
    }
    lng_list_free(&path);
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

void lng_files_ending(const char *const *suffixes, unsigned int count, LngList *found)
{
    static const char *const s_searched[2] = {"src", "utils"};
    const LngWalk walk = {suffixes, count, found};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        lng_files_under(s_searched[at], &walk);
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
    const size_t length =
        (dot != NULL) ? (size_t)(dot - name)
                      : EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const size_t retained = (length < capacity) ? length : (capacity - 1u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = target, .src = name, .bytes = retained);
    target[retained] = '\0';
}

void lng_used_check(const LngTable *table, const char *path, const LngMap *used, LngList *defects)
{
    char target[256];
    lng_target_of(path, target, sizeof(target));
    for (unsigned int at = 0u; at < used->key.count; at += 1u)
    {
        int contained = 0;
        for (unsigned int row = 0u; (row < table->rows) && !contained; row += 1u)
        {
            const char *const row_target = lng_cell_or_none(table, row, "target");
            contained =
                (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = lng_cell_or_none(table, row, "word"),
                            .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = used->key.text[at], .ci = EMBED_FALSE)) &&
                ((row_target[0] == '\0') ||
                 (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = row_target, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = target, .ci = EMBED_FALSE)));
        }
        if (!contained)
        {
            LngNote lng_note;
            lng_note_begun(&lng_note, defects);
            mmgr_line_put(&lng_note.line, used->key.text[at]);
            mmgr_line_put(&lng_note.line, " is used at ");
            mmgr_line_put(&lng_note.line, used->value.text[at]);
            mmgr_line_put(&lng_note.line, " and no table contains it");
            lng_note_written(&lng_note);
        }
    }
}

// the row of the transpiler's own words in `transpiler` whose word is `word`, or the table's count of rows where none
// is
static unsigned int lng_bridge_word_row(const LngTable *transpiler, const char *word)
{
    for (unsigned int row = 0u; row < transpiler->rows; row += 1u)
    {
        if (!lng_row_targeted(transpiler, row) &&
            (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = lng_cell_or_none(transpiler, row, "word"),
                        .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = word, .ci = EMBED_FALSE)))
        {
            return row;
        }
    }
    return transpiler->rows;
}

// the first row of the target table `target` that bridges to the transpiler word `bridge`, or the table's count of
// rows where none does
static unsigned int lng_bridged_row(const LngTable *target, const char *bridge)
{
    for (unsigned int row = 0u; row < target->rows; row += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = lng_cell_or_none(target, row, "transpiler"),
                       .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = bridge, .ci = EMBED_FALSE))
        {
            return row;
        }
    }
    return target->rows;
}

void lng_target_check(const LngTable *transpiler, const LngTable *target, const char *name, LngList *defects,
                      LngList *findings)
{
    LngList bridged = {NULL, 0u, 0u};
    for (unsigned int row = 0u; row < target->rows; row += 1u)
    {
        const char *const word = lng_cell_or_none(target, row, "word");
        const char *const type = lng_cell_or_none(target, row, "type");
        const char *const bridge = lng_cell_or_none(target, row, "transpiler");
        const int probed = (lng_cell_or_none(target, row, "probe")[0] != '\0');
        const int expected = (lng_cell_or_none(target, row, "expected")[0] != '\0');
        const int typed = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = type, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                      .other = "type", .ci = EMBED_FALSE));
        if (!lng_one_of(type, g_lng_hol_types, LNG_HOL_TYPES))
        {
            LngNote lng_note;
            lng_note_begun(&lng_note, defects);
            mmgr_line_put(&lng_note.line, name);
            mmgr_line_put(&lng_note.line, "'s ");
            mmgr_line_put(&lng_note.line, word);
            mmgr_line_put(&lng_note.line, " has the type ");
            mmgr_line_put(&lng_note.line, type);
            mmgr_line_put(&lng_note.line, ", which no table names");
            lng_note_written(&lng_note);
        }
        // a type's probe prints its expected output; a relation's probe runs on the ladder's cases, which give the
        // expected outputs
        if (typed && (probed != expected))
        {
            LngNote lng_note;
            lng_note_begun(&lng_note, defects);
            mmgr_line_put(&lng_note.line, name);
            mmgr_line_put(&lng_note.line, "'s ");
            mmgr_line_put(&lng_note.line, word);
            mmgr_line_put(&lng_note.line, " has a ");
            mmgr_line_put(&lng_note.line, probed ? "probe" : "expected output");
            mmgr_line_put(&lng_note.line, " and no ");
            mmgr_line_put(&lng_note.line, probed ? "expected output" : "probe");
            lng_note_written(&lng_note);
        }
        if (!typed && expected)
        {
            LngNote lng_note;
            lng_note_begun(&lng_note, defects);
            mmgr_line_put(&lng_note.line, name);
            mmgr_line_put(&lng_note.line, "'s ");
            mmgr_line_put(&lng_note.line, word);
            mmgr_line_put(&lng_note.line, " has an expected output, and the ladder's cases give a relation's outputs");
            lng_note_written(&lng_note);
        }
        if (bridge[0] == '\0')
        {
            {
                LngNote lng_note;
                lng_note_begun(&lng_note, defects);
                mmgr_line_put(&lng_note.line, name);
                mmgr_line_put(&lng_note.line, "'s ");
                mmgr_line_put(&lng_note.line, word);
                mmgr_line_put(&lng_note.line, " bridges to no transpiler word, and no lift takes it to gsm");
                lng_note_written(&lng_note);
            }
            continue;
        }
        const unsigned int crossed = lng_bridge_word_row(transpiler, bridge);
        if (crossed == transpiler->rows)
        {
            {
                LngNote lng_note;
                lng_note_begun(&lng_note, defects);
                mmgr_line_put(&lng_note.line, name);
                mmgr_line_put(&lng_note.line, "'s ");
                mmgr_line_put(&lng_note.line, word);
                mmgr_line_put(&lng_note.line, " bridges to ");
                mmgr_line_put(&lng_note.line, bridge);
                mmgr_line_put(&lng_note.line, ", which the transpiler has no word for");
                lng_note_written(&lng_note);
            }
            continue;
        }
        if (lng_set_has(&bridged, bridge))
        {
            LngNote lng_note;
            lng_note_begun(&lng_note, defects);
            mmgr_line_put(&lng_note.line, name);
            mmgr_line_put(&lng_note.line, " bridges to ");
            mmgr_line_put(&lng_note.line, bridge);
            mmgr_line_put(&lng_note.line, " twice");
            lng_note_written(&lng_note);
        }
        lng_set_add(&bridged, bridge);
        // a type and its bridge agree on width and sign
        if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = type, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "type",
                        .ci = EMBED_FALSE)) &&
            ((!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = lng_cell_or_none(target, row, "bits"),
                          .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = lng_cell_or_none(transpiler, crossed, "bits"),
                          .ci = EMBED_FALSE)) ||
             (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = lng_cell_or_none(target, row, "signed"),
                          .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = lng_cell_or_none(transpiler, crossed, "signed"),
                          .ci = EMBED_FALSE))))
        {
            LngNote lng_note;
            lng_note_begun(&lng_note, defects);
            mmgr_line_put(&lng_note.line, name);
            mmgr_line_put(&lng_note.line, "'s ");
            mmgr_line_put(&lng_note.line, word);
            mmgr_line_put(&lng_note.line, " is ");
            mmgr_line_put(&lng_note.line, lng_cell_or_none(target, row, "bits"));
            mmgr_line_put(&lng_note.line, " bits signed ");
            mmgr_line_put(&lng_note.line, lng_cell_or_none(target, row, "signed"));
            mmgr_line_put(&lng_note.line, " and bridges to ");
            mmgr_line_put(&lng_note.line, bridge);
            mmgr_line_put(&lng_note.line, ", which is ");
            mmgr_line_put(&lng_note.line, lng_cell_or_none(transpiler, crossed, "bits"));
            mmgr_line_put(&lng_note.line, " bits signed ");
            mmgr_line_put(&lng_note.line, lng_cell_or_none(transpiler, crossed, "signed"));
            lng_note_written(&lng_note);
        }
        // each relation the row marks, its bridge marks too
        LngList marked = {NULL, 0u, 0u};
        LngList bridge_marked = {NULL, 0u, 0u};
        lng_operators_of(target, row, &marked);
        lng_operators_of(transpiler, crossed, &bridge_marked);
        for (unsigned int at = 0u; at < marked.count; at += 1u)
        {
            if (!lng_set_has(&bridge_marked, marked.text[at]))
            {
                LngNote lng_note;
                lng_note_begun(&lng_note, defects);
                mmgr_line_put(&lng_note.line, name);
                mmgr_line_put(&lng_note.line, "'s ");
                mmgr_line_put(&lng_note.line, word);
                mmgr_line_put(&lng_note.line, " marks ");
                mmgr_line_put(&lng_note.line, marked.text[at]);
                mmgr_line_put(&lng_note.line, ", and its bridge ");
                mmgr_line_put(&lng_note.line, bridge);
                mmgr_line_put(&lng_note.line, " does not");
                lng_note_written(&lng_note);
            }
        }
        lng_list_free(&bridge_marked);
        lng_list_free(&marked);
        // a relation goes to gsm through the ladder anchor of its bridge word
        const char *const anchor = lng_cell_or_none(transpiler, crossed, "anchor");
        if (!typed && (anchor[0] == '\0'))
        {
            {
                LngNote lng_note;
                lng_note_begun(&lng_note, findings);
                mmgr_line_put(&lng_note.line, name);
                mmgr_line_put(&lng_note.line, "'s ");
                mmgr_line_put(&lng_note.line, word);
                mmgr_line_put(&lng_note.line, " bridges to ");
                mmgr_line_put(&lng_note.line, bridge);
                mmgr_line_put(&lng_note.line, ", which has no gsm cases, and no lift goes through it");
                lng_note_written(&lng_note);
            }
            continue;
        }
        if (!typed && !probed)
        {
            LngNote lng_note;
            lng_note_begun(&lng_note, defects);
            mmgr_line_put(&lng_note.line, name);
            mmgr_line_put(&lng_note.line, "'s ");
            mmgr_line_put(&lng_note.line, word);
            mmgr_line_put(&lng_note.line, " bridges to ");
            mmgr_line_put(&lng_note.line, bridge);
            mmgr_line_put(&lng_note.line, ", which gsm reads as ");
            mmgr_line_put(&lng_note.line, anchor);
            mmgr_line_put(&lng_note.line, ", and has no probe");
            lng_note_written(&lng_note);
        }
        if (lng_cell_or_none(target, row, "witness")[0] == '\0')
        {
            LngNote lng_note;
            lng_note_begun(&lng_note, findings);
            mmgr_line_put(&lng_note.line, name);
            mmgr_line_put(&lng_note.line, "'s ");
            mmgr_line_put(&lng_note.line, word);
            mmgr_line_put(&lng_note.line, " for ");
            mmgr_line_put(&lng_note.line, bridge);
            mmgr_line_put(&lng_note.line, " has no witness, and no lift goes through it");
            lng_note_written(&lng_note);
        }
    }
    lng_list_free(&bridged);
}

void lng_targets_holes(const LngTable *const *targets, const char *const *names, unsigned int count, LngList *defects,
                       LngList *findings)
{
    // every bridge word a target table gives, with the first table that gives it
    LngMap given = {{NULL, 0u, 0u}, {NULL, 0u, 0u}};
    for (unsigned int table = 0u; table < count; table += 1u)
    {
        for (unsigned int row = 0u; row < targets[table]->rows; row += 1u)
        {
            const char *const bridge = lng_cell_or_none(targets[table], row, "transpiler");
            if (bridge[0] != '\0')
            {
                lng_map_put(&given, bridge, names[table]);
            }
        }
    }
    for (unsigned int at = 0u; at < given.key.count; at += 1u)
    {
        const char *const bridge = given.key.text[at];
        const char *first_expected = NULL;
        const char *first_name = NULL;
        for (unsigned int table = 0u; table < count; table += 1u)
        {
            const unsigned int row = lng_bridged_row(targets[table], bridge);
            if (row == targets[table]->rows)
            {
                {
                    LngNote lng_note;
                    lng_note_begun(&lng_note, findings);
                    mmgr_line_put(&lng_note.line, names[table]);
                    mmgr_line_put(&lng_note.line, " has no row for ");
                    mmgr_line_put(&lng_note.line, bridge);
                    mmgr_line_put(&lng_note.line, ", which ");
                    mmgr_line_put(&lng_note.line, given.value.text[at]);
                    mmgr_line_put(&lng_note.line, " bridges to");
                    lng_note_written(&lng_note);
                }
                continue;
            }
            // one bridge word, one output for every target's probe
            const char *const expected = lng_cell_or_none(targets[table], row, "expected");
            if ((first_expected != NULL) &&
                (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = first_expected, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = expected, .ci = EMBED_FALSE)))
            {
                LngNote lng_note;
                lng_note_begun(&lng_note, defects);
                mmgr_line_put(&lng_note.line, first_name);
                mmgr_line_put(&lng_note.line, " expects ");
                mmgr_line_put(&lng_note.line, first_expected);
                mmgr_line_put(&lng_note.line, " for ");
                mmgr_line_put(&lng_note.line, bridge);
                mmgr_line_put(&lng_note.line, ", and ");
                mmgr_line_put(&lng_note.line, names[table]);
                mmgr_line_put(&lng_note.line, " expects ");
                mmgr_line_put(&lng_note.line, expected);
                lng_note_written(&lng_note);
            }
            first_expected = (first_expected == NULL) ? expected : first_expected;
            first_name = (first_name == NULL) ? names[table] : first_name;
        }
    }
    lng_map_free(&given);
}

void lng_theorem_names(const char *const *line, unsigned int lines, LngList *names)
{
    static const char s_theorem[] = "theorem ";
    for (unsigned int at = 0u; at < lines; at += 1u)
    {
        if (lng_text_order(line[at], s_theorem, (size_t)(sizeof(s_theorem) - 1u)) != 0)
        {
            continue;
        }
        // a name that Lean keeps for itself goes in guillemets, as «not»
        const char *start = line[at] + sizeof(s_theorem) - 1u;
        const int guarded = (lng_text_order(start, "\xc2\xab", (size_t)(2u)) == 0);
        start += guarded ? 2u : 0u;
        // the name up to a space, a colon or the close of its guillemets. Each lead byte 0xc2 reached is the close
        // where 0xbb follows it, and is part of the name where not
        size_t length = 0u;
        for (;;)
        {
            length += EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &start[length],
                                 .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " :\xc2");
            if ((start[length] != '\xc2') || (lng_text_order(&start[length], "\xc2\xbb", (size_t)(2u)) == 0))
            {
                break;
            }
            length += 1u;
        }
        LngList name = {NULL, 0u, 0u};
        {
            LngNote lng_note;
            lng_note_begun(&lng_note, &name);
            mmgr_line_put_max(&lng_note.line, start, (size_t)((int)length));
            lng_note_written(&lng_note);
        }
        lng_set_add(names, name.text[0]);
        lng_list_free(&name);
    }
}

void lng_target_proofs(const LngTable *target, const char *name, const char *path, const LngList *theorems,
                       LngList *findings)
{
    if (theorems == NULL)
    {
        {
            LngNote lng_note;
            lng_note_begun(&lng_note, findings);
            mmgr_line_put(&lng_note.line, name);
            mmgr_line_put(&lng_note.line, " has no proof file, ");
            mmgr_line_put(&lng_note.line, path);
            lng_note_written(&lng_note);
        }
        return;
    }
    for (unsigned int row = 0u; row < target->rows; row += 1u)
    {
        const char *const bridge = lng_cell_or_none(target, row, "transpiler");
        // a type and a hole have no proof to give: a type is a width, and a hole is no symbol of the relation
        if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = lng_cell_or_none(target, row, "type"),
                        .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "type", .ci = EMBED_FALSE)) ||
            (bridge[0] == '\0') || (lng_cell_or_none(target, row, "witness")[0] == '\0'))
        {
            continue;
        }
        if (!lng_set_has(theorems, bridge))
        {
            LngNote lng_note;
            lng_note_begun(&lng_note, findings);
            mmgr_line_put(&lng_note.line, name);
            mmgr_line_put(&lng_note.line, "'s ");
            mmgr_line_put(&lng_note.line, lng_cell_or_none(target, row, "word"));
            mmgr_line_put(&lng_note.line, " for ");
            mmgr_line_put(&lng_note.line, bridge);
            mmgr_line_put(&lng_note.line, " has no proof in ");
            mmgr_line_put(&lng_note.line, path);
            lng_note_written(&lng_note);
        }
    }
}

const char *lng_side_anchor(const char *operation)
{
    if ((operation[0] == '\0') || (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = operation,
                                              .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "-", .ci = EMBED_FALSE)))
    {
        return NULL;
    }
    // a side that keeps its bit copies it, and a side that reaches the other bit inverts it
    return (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = operation, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "=",
                       .ci = EMBED_FALSE))
               ? "copy"
               : "invert";
}

// the transpiler's own word whose anchor is `anchor`, or NULL where no word or two words have it
static const char *lng_anchor_word(const LngTable *transpiler, const char *anchor)
{
    const char *found = NULL;
    for (unsigned int row = 0u; row < transpiler->rows; row += 1u)
    {
        if (lng_row_targeted(transpiler, row) ||
            (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = lng_cell_or_none(transpiler, row, "anchor"),
                         .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = anchor, .ci = EMBED_FALSE)))
        {
            continue;
        }
        if (found != NULL)
        {
            return NULL;
        }
        found = lng_cell_or_none(transpiler, row, "word");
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

unsigned int lng_asm_forms(const LngTable *transpiler, const LngTable *table, LngList *defects, LngList *findings)
{
    LngList mnemonics = {NULL, 0u, 0u};
    for (unsigned int row = 0u; row < table->rows; row += 1u)
    {
        lng_set_add(&mnemonics, lng_cell_or_none(table, row, "mnemonic"));
        const char *const left = lng_side_anchor(lng_cell_or_none(table, row, "left"));
        const char *const right = lng_side_anchor(lng_cell_or_none(table, row, "right"));
        const char *const sides[2] = {left, right};
        for (unsigned int side = 0u; side < 2u; side += 1u)
        {
            if ((sides[side] != NULL) && (lng_anchor_word(transpiler, sides[side]) == NULL))
            {
                LngNote lng_note;
                lng_note_begun(&lng_note, defects);
                mmgr_line_put(&lng_note.line, lng_cell_or_none(table, row, "past"));
                mmgr_line_put(&lng_note.line, " to ");
                mmgr_line_put(&lng_note.line, lng_cell_or_none(table, row, "present"));
                mmgr_line_put(&lng_note.line, " in ");
                mmgr_line_put(&lng_note.line, lng_cell_or_none(table, row, "table"));
                mmgr_line_put(&lng_note.line, " takes the anchor ");
                mmgr_line_put(&lng_note.line, sides[side]);
                mmgr_line_put(&lng_note.line, ", and no one transpiler word has it");
                lng_note_written(&lng_note);
            }
        }
    }
    unsigned int formed = 0u;
    for (unsigned int at = 0u; at < mnemonics.count; at += 1u)
    {
        unsigned int given = 0u;
        for (unsigned int row = 0u; row < table->rows; row += 1u)
        {
            const char *left = NULL;
            const char *right = NULL;
            if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = lng_cell_or_none(table, row, "mnemonic"),
                            .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = mnemonics.text[at], .ci = EMBED_FALSE)) &&
                lng_asm_form(transpiler, table, row, &left, &right))
            {
                given += 1u;
            }
        }
        if (given == 0u)
        {
            LngNote lng_note;
            lng_note_begun(&lng_note, findings);
            mmgr_line_put(&lng_note.line, mnemonics.text[at]);
            mmgr_line_put(&lng_note.line, " has no transpiler form: no transition of it gives each side a bit");
            lng_note_written(&lng_note);
        }
        formed += (given != 0u) ? 1u : 0u;
    }
    lng_list_free(&mnemonics);
    return formed;
}

const char *lng_g_anchor(const LngTable *hol, const LngTable *transpiler, const char *symbol, const char **word)
{
    for (unsigned int row = 0u; row < hol->rows; row += 1u)
    {
        if (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = lng_cell_or_none(hol, row, "type"),
                        .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "core op", .ci = EMBED_FALSE) ||
            !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = lng_cell_or_none(hol, row, symbol),
                        .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "1", .ci = EMBED_FALSE))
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

unsigned int lng_g_bindings(const LngTable *hol, const LngTable *transpiler, LngList *findings)
{
    LngList symbols = {NULL, 0u, 0u};
    for (unsigned int row = 0u; row < hol->rows; row += 1u)
    {
        if (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = lng_cell_or_none(hol, row, "type"),
                        .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "type", .ci = EMBED_FALSE))
        {
            lng_operators_of(hol, row, &symbols);
        }
    }
    unsigned int bound = 0u;
    for (unsigned int at = 0u; at < symbols.count; at += 1u)
    {
        const char *word = NULL;
        if (lng_g_anchor(hol, transpiler, symbols.text[at], &word) != NULL)
        {
            bound += 1u;
            continue;
        }
        if (word == NULL)
        {
            LngNote lng_note;
            lng_note_begun(&lng_note, findings);
            mmgr_line_put(&lng_note.line, "the .g operator ");
            mmgr_line_put(&lng_note.line, symbols.text[at]);
            mmgr_line_put(&lng_note.line, " has no core op, and no gsm cases");
            lng_note_written(&lng_note);
        }
        else
        {
            LngNote lng_note;
            lng_note_begun(&lng_note, findings);
            mmgr_line_put(&lng_note.line, "the .g operator ");
            mmgr_line_put(&lng_note.line, symbols.text[at]);
            mmgr_line_put(&lng_note.line, " reads ");
            mmgr_line_put(&lng_note.line, word);
            mmgr_line_put(&lng_note.line, ", which has no gsm cases");
            lng_note_written(&lng_note);
        }
    }
    lng_list_free(&symbols);
    return bound;
}
