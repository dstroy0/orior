// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine_write_lost.c: the things of a skeleton that an older version of Spine does not hold. An export with a text for
// its notes leaves such a thing out. It puts one note for it, at the first record that has it. An export with no such
// text refuses it.
//
// The ruleset of the newest version gives the default of each value. A value that is equal to its default changes
// nothing where it is absent, and it gives no note
#include "cellularum_laboro/cellularum_laboro.h"
#include "spine_write_internal.h"

// whether the terminated words `one` and `other` are the same
static int lost_same(const char *one, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one, .other = other, .cap = REDDO2D_CHAIN_BYTES) ? 1 : 0;
}

void spine_write_lost(SpineWrite *write, const char *table, const char *word)
{
    if (write->notes == EMBED_NULL)
    {
        spine_write_refused(write, 1, REDDO2D_UNKNOWN);
        return;
    }
    int noted = write->lost_count == SPINE_WRITE_LOST;
    for (unsigned int at = 0u; !noted && (at < write->lost_count); at += 1u)
    {
        noted = lost_same(write->lost[at].table, table) && lost_same(write->lost[at].word, word);
    }
    if (noted || (write->answer != REDDO2D_READ))
    {
        return;
    }
    write->lost[write->lost_count] = (SpineWriteLost){table, word};
    write->lost_count += 1u;
    mmgr_line_decimal(write->notes, write->line, 1u);
    mmgr_line_put(write->notes, ": a thing that the version does not hold: ");
    mmgr_line_put(write->notes, word);
    mmgr_line_ch(write->notes, '\n');
}

// The row of the key `key` in the newest ruleset, in the record of the name and the type of `record`. EMBED_NULL is
// none
static const Reddo2dRule *lost_newest(const SpineWrite *write, const Reddo2dRuleRecord *record, const char *key)
{
    const unsigned int newest = EMBED_CALL(reddo2d_rules.record, Reddo2dRulesCfg, .rules_read = write->newest,
                                           .name = record->name, .at = EMBED_NULL, .type = record->type);
    const unsigned int rule = (newest == REDDO2D_NONE)
                                  ? REDDO2D_NONE
                                  : EMBED_CALL(reddo2d_rules.found, Reddo2dRulesCfg, .rules_read = write->newest,
                                               .record = newest, .key = key);
    const Reddo2dRule *const row = (rule == REDDO2D_NONE) ? EMBED_NULL : &write->newest->rules[rule];
    return ((row != EMBED_NULL) && (row->statement == REDDO2D_RULE_ROW)) ? row : EMBED_NULL;
}

int spine_write_rested(const SpineWrite *write, unsigned int record, const char *key, double value)
{
    const Reddo2dRule *const row = lost_newest(write, &write->rules->records[record], key);
    return (row != EMBED_NULL) && (row->defaulted != 0u) && (spine_write_turned(row, value) == row->fallback);
}

void spine_write_texts_checked(SpineWrite *write, unsigned int record, const SpineSource *source)
{
    const Reddo2dRuleRecord *const rows = &write->rules->records[record];
    for (unsigned int at = 0u; (write->notes != EMBED_NULL) && (at < SPINE_WRITE_TEXTS); at += 1u)
    {
        const SpineWriteText *const text = &source->texts[at];
        const int given = (text->key != EMBED_NULL) && (text->length != 0u);
        const int ruled = given && (EMBED_CALL(reddo2d_rules.found, Reddo2dRulesCfg, .rules_read = write->rules,
                                               .record = record, .key = text->key) != REDDO2D_NONE);
        if (given && !ruled && (lost_newest(write, rows, text->key) != EMBED_NULL))
        {
            spine_write_lost(write, rows->name, text->key);
        }
    }
}
