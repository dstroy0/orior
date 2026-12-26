// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_rules_test.c: the check of the ruleset of a `.skeleton` file (rulesets/skeleton.rrs). Each key of the read
// has a row of its kind, and the row gives the place of its value. Each word of a table of words has its code. A record
// that gives no value takes the default of each row, and each timeline has its count of curves
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/rules.h"
#include "../../../../../../includes/reddo/reddo2d/skeleton.h"
#include "../../../../../../includes/reddo/reddo2d/skeleton_internal.h"
#include "../../../ui/cli/cli_check.h"

static Reddo2dRules s_rules;

// whether the terminated texts are the same
static int same(const char *one, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one, .other = other, .cap = REDDO2D_RULE_BYTES);
}

// the place of the record `name` at `at` of the type `type`
static unsigned int record_of(const char *name, const char *at, const char *type)
{
    return EMBED_CALL(reddo2d_rules.record, Reddo2dRulesCfg, .rules_read = &s_rules, .name = name, .at = at,
                      .type = type);
}

// whether the rule `rule` has a value with a place: a number, a truth, a color, or a word with a record of codes
static int rule_valued(const Reddo2dRule *rule)
{
    const int coded = (rule->kind == REDDO2D_RULE_WORD) && (record_of("words", rule->key, NULL) != REDDO2D_NONE);
    return (rule->statement == REDDO2D_RULE_ROW) &&
           ((rule->kind == REDDO2D_RULE_NUMBER) || (rule->kind == REDDO2D_RULE_TRUTH) ||
            (rule->kind == REDDO2D_RULE_COLOR) || (rule->kind == REDDO2D_RULE_DARK) || coded);
}

// The rule of the word `word` in the record `record`, NULL for none. The count of the rows with a value before it goes
// into `place`
static const Reddo2dRule *rule_of(unsigned int record, const char *word, unsigned int *place)
{
    const Reddo2dRuleRecord *const held = &s_rules.records[record];
    *place = 0u;
    for (unsigned int at = held->first_rule; at < (held->first_rule + held->rules); at += 1u)
    {
        const Reddo2dRule *const rule = &s_rules.rules[at];
        if (same(rule->member, word) || ((rule->other[0] != '\0') && same(rule->other, word)))
        {
            return rule;
        }
        *place += rule_valued(rule) ? 1u : 0u;
    }
    return NULL;
}

// whether the kind of the rule `rule` is that of the key `key`
static int kind_fits(const Reddo2dRule *rule, const StatementKey *key)
{
    switch (key->type)
    {
    case STATEMENT_NUMBER:
        return rule->kind == REDDO2D_RULE_NUMBER;
    case STATEMENT_TRUTH:
        return rule->kind == REDDO2D_RULE_TRUTH;
    case STATEMENT_COLOR:
        return rule->kind == REDDO2D_RULE_COLOR;
    case STATEMENT_DARK:
        return rule->kind == REDDO2D_RULE_DARK;
    case STATEMENT_WORD:
        return (rule->kind == REDDO2D_RULE_WORD) && rule_valued(rule);
    case STATEMENT_NAME:
        return (rule->kind == REDDO2D_RULE_BONE) || (rule->kind == REDDO2D_RULE_SLOT) ||
               ((rule->kind == REDDO2D_RULE_WORD) && !rule_valued(rule));
    case STATEMENT_LIST:
        return (rule->kind == REDDO2D_RULE_BONES) || (rule->kind == REDDO2D_RULE_NAMES);
    default:
        return rule->kind == REDDO2D_RULE_TEXT;
    }
}

// The `count` keys at `keys` against the record `record`. The places of their values are those of the record `places`
static void keys_checked(const StatementKey *keys, unsigned int count, unsigned int record, unsigned int places,
                         const char *what)
{
    int fits = (record != REDDO2D_NONE) && (places != REDDO2D_NONE);
    for (unsigned int at = 0u; fits && (at < count); at += 1u)
    {
        unsigned int place = 0u;
        const Reddo2dRule *const rule = rule_of(record, keys[at].word, &place);
        fits = (rule != NULL) && kind_fits(rule, &keys[at]);
        if (fits && rule_valued(rule))
        {
            fits = (rule_of(places, keys[at].word, &place) != NULL) && (place == keys[at].place);
        }
    }
    cli_check(fits, what);
}

// the words of the table `table` of the read, each with its code in the record of the key `key`
static void words_checked(unsigned int table, const char *key)
{
    const StatementWords *const words = &skeleton_words()[table];
    const unsigned int record = record_of("words", key, NULL);
    int fits = (record != REDDO2D_NONE) && (s_rules.records[record].rules == words->count);
    for (unsigned int at = 0u; fits && (at < words->count); at += 1u)
    {
        const Reddo2dRule *const code = &s_rules.rules[s_rules.records[record].first_rule + at];
        fits = (code->statement == REDDO2D_RULE_CODE) && same(code->member, words->words[at]) && (code->bits == at);
    }
    cli_check(fits, key);
}

// the `values` at `value` against the default of each row of the record `name`
static void defaults_checked(const char *name, const double *value)
{
    const Reddo2dRuleRecord *const record = &s_rules.records[record_of(name, name, NULL)];
    unsigned int place = 0u;
    int fits = 1;
    for (unsigned int at = record->first_rule; at < (record->first_rule + record->rules); at += 1u)
    {
        const Reddo2dRule *const rule = &s_rules.rules[at];
        if (!rule_valued(rule))
        {
            continue;
        }
        double held = rule->fallback;
        unsigned int from = 0u;
        if (rule->from[0] != '\0')
        {
            held = (rule_of(record_of(name, name, NULL), rule->from, &from) != NULL) ? value[from] : -1.0;
        }
        else if (rule->kind == REDDO2D_RULE_WORD)
        {
            unsigned int unused = 0u;
            const Reddo2dRule *const code = rule_of(record_of("words", rule->key, NULL), rule->fallback_word, &unused);
            held = (code != NULL) ? (double)code->bits : -1.0;
        }
        fits = fits && (held == value[place]);
        place += 1u;
    }
    cli_check(fits, name);
}

// a skeleton whose records give no value, read by the read of today
static void records_checked(void)
{
    static const char s_text[] = "skeleton a\nbone b\nslot b.s\nik i bones b target b\n"
                                 "transform t bones b target b\npath p bones b target b.s\nphysics h bone b\nevent e\n";
    static double s_cell[8192];
    const unsigned int length = (unsigned int)(sizeof(s_text) - 1u);
    Reddo2dSkeletonCounts counts;
    Reddo2dSkeleton skeleton;
    unsigned int line = 0u;
    const unsigned int counted = EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = s_text,
                                            .length = length, .counts_out = &counts);
    const int fits = (counted == REDDO2D_READ) &&
                     (EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts) <= sizeof(s_cell));
    cli_check(fits, "the cell of the check holds its skeleton");
    if (!fits)
    {
        return;
    }
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = s_cell, .skeleton = &skeleton);
    const unsigned int answer = EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = s_text, .length = length,
                                           .skeleton = &skeleton, .owner = g_view_owner, .line_out = &line);
    cli_check(answer == REDDO2D_READ, "the skeleton with no values reads");
    if (answer != REDDO2D_READ)
    {
        return;
    }
    defaults_checked("bone", skeleton.bones[0].value);
    defaults_checked("slot", skeleton.slots[0].value);
    defaults_checked("ik", skeleton.constraints[0].value);
    defaults_checked("transform", skeleton.constraints[1].value);
    defaults_checked("path", skeleton.constraints[2].value);
    defaults_checked("physics", skeleton.constraints[3].value);
    defaults_checked("event", skeleton.events[0].value);
}

// each timeline of the read in the timelines of a kind of record, and no other timeline
static void timelines_checked(void)
{
    static const char *const s_kinds[] = {"bone", "slot", "ik", "transform", "path", "physics"};
    int known = 1;
    for (unsigned int timeline = 0u; timeline < REDDO2D_TIMELINE_EVENT; timeline += 1u)
    {
        const char *const verb = EMBED_CALL(reddo2d_skeleton.timeline, Reddo2dSkeletonCfg, .timeline = timeline);
        int found = 0;
        for (unsigned int kind = 0u; kind < (sizeof(s_kinds) / sizeof(s_kinds[0])); kind += 1u)
        {
            const unsigned int record = record_of("timelines", s_kinds[kind], NULL);
            unsigned int rows = 0u;
            found = found || ((record != REDDO2D_NONE) &&
                              (EMBED_CALL(reddo2d_rules.timeline, Reddo2dRulesCfg, .rules_read = &s_rules,
                                          .record = record, .key = verb, .count_out = &rows) != REDDO2D_NONE));
        }
        known = known && found;
    }
    cli_check(known, "each timeline of the read has its rows");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    void *cell = NULL;
    unsigned int line = 0u;
    const unsigned int answer =
        EMBED_CALL(reddo2d_rules.bundled, Reddo2dRulesCfg, .name = "skeleton", .rules = &s_rules, .owner = g_view_owner,
                   .cell_out = &cell, .line_out = &line);
    cli_check((answer == REDDO2D_READ) && (line == 0u), "the ruleset of a skeleton reads whole");
    if (answer != REDDO2D_READ)
    {
        return cli_on_check();
    }
    unsigned int count = 0u;
    const StatementKey *keys = skeleton_record_keys(REDDO2D_SKELETON_BONE, 0u, &count);
    keys_checked(keys, count, record_of("bone", NULL, NULL), record_of("bone", NULL, NULL), "the keys of a bone");
    keys = skeleton_record_keys(REDDO2D_SKELETON_SLOT, 0u, &count);
    keys_checked(keys, count, record_of("slot", NULL, NULL), record_of("slot", NULL, NULL), "the keys of a slot");
    keys = skeleton_record_keys(REDDO2D_SKELETON_EVENT, 0u, &count);
    keys_checked(keys, count, record_of("event", NULL, NULL), record_of("event", NULL, NULL), "the keys of an event");
    static const char *const s_constraints[] = {"ik", "transform", "path", "physics"};
    for (unsigned int kind = 0u; kind < 4u; kind += 1u)
    {
        const unsigned int record = record_of(s_constraints[kind], NULL, NULL);
        keys = skeleton_record_keys(REDDO2D_SKELETON_CONSTRAINT, kind, &count);
        keys_checked(keys, count, record, record, s_constraints[kind]);
    }
    const StatementWords *const types = &skeleton_words()[SKELETON_WORDS_TYPE];
    for (unsigned int type = 0u; type < types->count; type += 1u)
    {
        keys = skeleton_attachment_keys(type, &count);
        keys_checked(keys, count, record_of("attachment", NULL, types->words[type]), record_of("attachment", NULL, ""),
                     types->words[type]);
    }
    words_checked(SKELETON_WORDS_INHERIT, "inherit");
    words_checked(SKELETON_WORDS_BLEND, "blend");
    words_checked(SKELETON_WORDS_POSITION, "positionMode");
    words_checked(SKELETON_WORDS_SPACING, "spacingMode");
    words_checked(SKELETON_WORDS_ROTATE, "rotateMode");
    words_checked(SKELETON_WORDS_TYPE, "type");
    words_checked(SKELETON_WORDS_SHAPE, "shape");
    words_checked(SKELETON_WORDS_DIRECTION, "direction");
    words_checked(SKELETON_WORDS_CURVE, "curve");
    words_checked(SKELETON_WORDS_SEQUENCE, "sequence");
    records_checked();
    timelines_checked();
    g_platform_guard->buf_release(cell, g_view_owner);
    return cli_on_check();
}
