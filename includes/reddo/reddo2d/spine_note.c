// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine_note.c: the notes of an import of Spine, for the things that the import takes with a change. A note is one line
// with its line in the JSON. A member that the import does not know gives one note for each name of a table, at the
// first record that has it. The walk of the members runs once to count them. It runs once more to fill one cell of the
// temporary tier at that count. A sort by table and name puts each name together, and a sort by node puts the notes in
// the order of the file
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "spine_internal.h"

// the count of the line ends of the JSON from the byte `from` to the byte `to`
static unsigned int spine_line_ends(const SpineImport *import, embed_word from, embed_word to)
{
    unsigned int line = 0u;
    const char *at = import->text + from;
    const char *const end = import->text + to;
    while (at < end)
    {
        // the loop holds at below end, and so the distance between them is above zero
        const char *const next =
            EMBED_CALL(memor.chr, MemoriaCfg, .src = at, .bytes = (embed_word)(end - at), .val = '\n');
        if (next == EMBED_NULL)
        {
            break;
        }
        line += 1u;
        at = next + 1;
    }
    return line;
}

unsigned int spine_line(const SpineImport *import, unsigned int node)
{
    return 1u + spine_line_ends(import, 0u, import->tokens[node].start);
}

// The note of the text `text` and the word `word` put on the notes with the line `number`, as spine_note_put gives it
static void spine_note_line_put(const SpineImport *import, unsigned int number, const char *text, unsigned int word)
{
    VerbaLinea *const line = &import->notes->line;
    const CfgJsonToken *const token = &import->tokens[word];
    const embed_bool named = (word != 0u) && ((token->type == CFG_JSON_STRING) || (token->type == CFG_JSON_NUMBER));
    mmgr_line_decimal(line, import->binary ? 0u : number, 1u);
    mmgr_line_put(line, ": ");
    mmgr_line_put(line, text);
    if (named)
    {
        // the bytes of a text of the JSON hold no line end, and thus a note is one line
        mmgr_line_put(line, ": ");
        (void)mmgr_line_put_n(line, import->text + token->start, token->end - token->start);
    }
    mmgr_line_ch(line, '\n');
}

void spine_note_put(const SpineImport *import, unsigned int node, const char *text, unsigned int word)
{
    if (import->notes != EMBED_NULL)
    {
        spine_note_line_put(import, spine_line(import, node), text, word);
    }
}

// whether `known` has the member whose name is the token `token`
static embed_bool spine_member_known(const SpineImport *import, const CfgJsonToken *token, const SpineMembers *known)
{
    embed_bool found = EMBED_FALSE;
    for (unsigned int at = 0u; !found && (at < known->rules.count); at += 1u)
    {
        const Reddo2dRule *const rule = &known->rules.rows[at];
        found = ((rule->member[0] != '\0') && cfg_json_names(import->text, token, rule->member)) ||
                ((rule->other[0] != '\0') && cfg_json_names(import->text, token, rule->other));
    }
    for (unsigned int at = 0u; !found && (at < known->more_count); at += 1u)
    {
        found = cfg_json_names(import->text, token, known->more[at]);
    }
    return found;
}

void spine_members_gathered(const SpineImport *import, const char *const *names, unsigned int count,
                            SpineMembers *known)
{
    for (unsigned int record = 0u; record < import->rules->records_count; record += 1u)
    {
        const Reddo2dRuleRecord *const found = &import->rules->records[record];
        const char *const members[2] = {found->at, found->other};
        embed_bool named = EMBED_FALSE;
        for (unsigned int at = 0u; !named && (at < count); at += 1u)
        {
            named = spine_same(found->name, names[at]);
        }
        for (unsigned int at = 0u; named && (at < SPINE_ROWS(members)); at += 1u)
        {
            // a member past the room gives a note at most, and the text of the import does not change
            if ((members[at][0] != '\0') && (known->more_count < SPINE_MEMBERS_MORE))
            {
                known->more[known->more_count] = members[at];
                known->more_count += 1u;
            }
        }
    }
}

void spine_members_walked(SpineImport *import, unsigned int table, unsigned int node, const SpineMembers *known)
{
    // the count of a list is not the count of its members, and a list has no member
    const unsigned int count = (import->tokens[node].type == CFG_JSON_OBJECT) ? import->tokens[node].count : 0u;
    unsigned int key = node + 1u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const CfgJsonToken *const token = &import->tokens[key];
        if (!spine_member_known(import, token, known))
        {
            if (import->unknown != EMBED_NULL)
            {
                // the bytes of a name are inside the file, whose length is an unsigned int
                import->unknown[import->unknown_count] =
                    (SpineUnknown){.word = import->text + token->start,
                                   .length = (unsigned int)(token->end - token->start),
                                   .table = table,
                                   .node = key};
            }
            import->unknown_count += 1u;
        }
        key = import->tokens[key + 1u].next;
    }
}

// the order of two unknown members by their tables, then by the bytes of their names, then by their nodes
static int spine_unknown_order(const void *left, const void *right)
{
    const SpineUnknown *const one = (const SpineUnknown *)left;
    const SpineUnknown *const other = (const SpineUnknown *)right;
    if (one->table != other->table)
    {
        return (one->table < other->table) ? -1 : 1;
    }
    if (one->length != other->length)
    {
        return (one->length < other->length) ? -1 : 1;
    }
    const embed_iword order =
        EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->word, .other = other->word, .bytes = one->length);
    if (order != 0)
    {
        return (order < 0) ? -1 : 1;
    }
    return (one->node < other->node) ? -1 : ((one->node > other->node) ? 1 : 0);
}

// the order of two unknown members by their nodes, as the file has them
static int spine_unknown_place_order(const void *left, const void *right)
{
    const SpineUnknown *const one = (const SpineUnknown *)left;
    const SpineUnknown *const other = (const SpineUnknown *)right;
    return (one->node < other->node) ? -1 : ((one->node > other->node) ? 1 : 0);
}

// the walk of the members of the file and of each of its records
static void spine_members_all(SpineImport *import)
{
    static const char *const s_records[] = {"head",    "bone",   "slot", "ik",    "transform", "path",
                                            "physics", "slider", "skin", "event", "animation"};
    SpineMembers file = {{EMBED_NULL, 0u}, {EMBED_NULL}, 0u};
    spine_members_gathered(import, s_records, SPINE_ROWS(s_records), &file);
    import->unknown_count = 0u;
    spine_members_walked(import, SPINE_MEMBERS_FILE, 0u, &file);
    spine_records_members(import);
    spine_skins_members(import);
    spine_animations_members(import);
}

unsigned int spine_unknown_noted(SpineImport *import)
{
    if (import->notes == EMBED_NULL)
    {
        return REDDO2D_READ;
    }
    spine_members_all(import);
    const unsigned int count = import->unknown_count;
    if (count == 0u)
    {
        return REDDO2D_READ;
    }
    // each unknown member is a token of the JSON and smaller than its token, whose cell fits a size
    import->unknown = (SpineUnknown *)g_platform_guard->temporary_buf_alloc(
        (embed_word)count * EMBED_SIZEOF(SpineUnknown), import->owner);
    if (import->unknown == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    spine_members_all(import);
    SpineUnknown *const unknown = import->unknown;
    unsigned int answer = (statement_sorted(unknown, count, EMBED_SIZEOF(SpineUnknown), spine_unknown_order,
                                            import->owner) == REDDO2D_NONE)
                              ? REDDO2D_NO_CELL
                              : REDDO2D_READ;
    unsigned int kept = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const embed_bool again = (kept != 0u) && (unknown[at].table == unknown[kept - 1u].table) &&
                                 (unknown[at].length == unknown[kept - 1u].length) &&
                                 (EMBED_CALL(memor.cmp, MemoriaCfg, .src = unknown[at].word,
                                             .other = unknown[kept - 1u].word, .bytes = unknown[at].length) == 0);
        if (!again)
        {
            unknown[kept] = unknown[at];
            kept += 1u;
        }
    }
    answer = ((answer == REDDO2D_READ) && (statement_sorted(unknown, kept, EMBED_SIZEOF(SpineUnknown),
                                                            spine_unknown_place_order, import->owner) == REDDO2D_NONE))
                 ? REDDO2D_NO_CELL
                 : answer;
    // the notes go in the order of the file, and so each line counts on from the line before it
    unsigned int line = 1u;
    embed_word from = 0u;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < kept); at += 1u)
    {
        const embed_word start = import->tokens[unknown[at].node].start;
        line += spine_line_ends(import, from, start);
        from = start;
        spine_note_line_put(import, line, "a member that the import does not know", unknown[at].node);
    }
    g_platform_guard->buf_release(import->unknown, import->owner);
    import->unknown = EMBED_NULL;
    return answer;
}
