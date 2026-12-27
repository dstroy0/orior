// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_rules.c: the ruleset of a skeleton (rulesets/skeleton.rrs) as the tables that the read of the statements
// takes. The rows of a record give its keys, the places of its values and their defaults. Its lines of `code` give the
// words of a table. The program reads the ruleset once and keeps it.
//
// The rules last as long as the program and do not grow. Thus their cell is on the persistent tier. The first call
// fills the tables in a job of their ring, and each later call reads the mark that the job left
#include "../../base/job_ring/job_ring.h"
#include "../../platform/platform_pool.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "rules.h"
#include "skeleton_internal.h"

// the words of one table of words at most
#define RULED_WORDS 16u

// A record of the ruleset by its name and its type, NULL for none. `places` names the type whose rows give the places
// of the values, NULL for the record itself
typedef struct
{
    const char *name;
    const char *type;
    const char *places;
} RuledRecord;

// the records, in the order of the codes SKELETON_RULES_*
static const RuledRecord s_named[SKELETON_RULES] = {{"bone", NULL, NULL},         {"slot", NULL, NULL},
                                                    {"ik", NULL, NULL},           {"transform", NULL, NULL},
                                                    {"path", NULL, NULL},         {"physics", NULL, NULL},
                                                    {"event", NULL, NULL},        {"keyed", NULL, NULL},
                                                    {"skin", NULL, NULL},         {"tag", NULL, NULL},
                                                    {"paint", NULL, NULL},        {"attachment", "", NULL},
                                                    {"attachment", "region", ""}, {"attachment", "boundingbox", ""},
                                                    {"attachment", "point", ""},  {"attachment", "clipping", ""},
                                                    {"attachment", "mesh", ""},   {"attachment", "linkedmesh", ""},
                                                    {"attachment", "path", ""}};
// the keys whose words have a table, in the order of the codes SKELETON_WORDS_*
static const char *const s_tabled[SKELETON_WORDS_TABLES] = {
    "inherit", "blend", "positionMode", "spacingMode", "rotateMode", "type", "shape", "direction", "curve", "sequence"};

static SkeletonRules s_ruled[SKELETON_RULES];
static StatementWords s_words[SKELETON_WORDS_TABLES];
static const char *s_word[SKELETON_WORDS_TABLES][RULED_WORDS];
static Reddo2dRules s_rules;

static JobRing s_jobs = JOB_RING_INIT(s_jobs);
// 1 once the tables hold the ruleset
static embed_atomic_word s_filled;

// whether the terminated words are the same
static int ruled_same(const char *one, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one, .other = other, .cap = REDDO2D_RULE_BYTES);
}

// the table of the words of the key `key`, SKELETON_WORDS_TABLES where it has none
static unsigned int ruled_table(const char *key)
{
    unsigned int found = SKELETON_WORDS_TABLES;
    for (unsigned int at = 0u; (found == SKELETON_WORDS_TABLES) && (at < SKELETON_WORDS_TABLES); at += 1u)
    {
        found = ruled_same(s_tabled[at], key) ? at : found;
    }
    return found;
}

// the code of the word `word` of the table `table`, 0 where the table does not have it
static double ruled_code(unsigned int table, const char *word)
{
    unsigned int code = 0u;
    for (unsigned int at = 0u; at < s_words[table].count; at += 1u)
    {
        code = ruled_same(s_word[table][at], word) ? at : code;
    }
    return (double)code;
}

// The type of the value of the row `rule`, a STATEMENT_*. A word with no table of words is a name
static unsigned char ruled_type(const Reddo2dRule *rule)
{
    switch (rule->kind)
    {
    case REDDO2D_RULE_NUMBER:
        return STATEMENT_NUMBER;
    case REDDO2D_RULE_TRUTH:
        return STATEMENT_TRUTH;
    case REDDO2D_RULE_COLOR:
        return STATEMENT_COLOR;
    case REDDO2D_RULE_DARK:
        return STATEMENT_DARK;
    case REDDO2D_RULE_WORD:
        return (ruled_table(rule->key) != SKELETON_WORDS_TABLES) ? STATEMENT_WORD : STATEMENT_NAME;
    case REDDO2D_RULE_TEXT:
        return STATEMENT_TEXT;
    case REDDO2D_RULE_BONES:
    case REDDO2D_RULE_NAMES:
        return STATEMENT_LIST;
    default:
        return STATEMENT_NAME;
    }
}

// whether a value of the type `type` lies in the row of the values of its record
static int ruled_valued(unsigned char type)
{
    return type <= STATEMENT_WORD;
}

// the place of the record `named` in the ruleset, REDDO2D_NONE where the ruleset has none
static unsigned int ruled_record(const char *name, const char *type)
{
    return EMBED_CALL(reddo2d_rules.record, Reddo2dRulesCfg, .rules_read = &s_rules, .name = name, .type = type);
}

// The place of the value of the row `rule` in the record `record`: the count of the rows of its sort before it. A
// value counts the values, and a text the texts. A name and a list have the place 0
static unsigned char ruled_place(unsigned int record, const Reddo2dRule *rule)
{
    const Reddo2dRuleRecord *const held = &s_rules.records[record];
    const unsigned char type = ruled_type(rule);
    unsigned int place = 0u;
    int found = 0;
    for (unsigned int at = held->first_rule; !found && (at < (held->first_rule + held->rules)); at += 1u)
    {
        const Reddo2dRule *const row = &s_rules.rules[at];
        found = (row->statement == REDDO2D_RULE_ROW) && ruled_same(row->key, rule->key);
        const unsigned char other = ruled_type(row);
        const int counts = (ruled_valued(type) && ruled_valued(other)) || ((type == STATEMENT_TEXT) && (other == type));
        place += (!found && counts && (row->statement == REDDO2D_RULE_ROW)) ? 1u : 0u;
    }
    // a record has STATEMENT_KEYS_MOST rows at most, which a byte holds
    return (ruled_valued(type) || (type == STATEMENT_TEXT)) ? (unsigned char)place : 0u;
}

// the words of each table from the lines of `code` of its record: 1, or 0 where one is not there or has too many
static int ruled_words_filled(void)
{
    int whole = 1;
    for (unsigned int table = 0u; whole && (table < SKELETON_WORDS_TABLES); table += 1u)
    {
        const unsigned int record = EMBED_CALL(reddo2d_rules.record, Reddo2dRulesCfg, .rules_read = &s_rules,
                                               .name = "words", .at = s_tabled[table]);
        const unsigned int count = (record != REDDO2D_NONE) ? s_rules.records[record].rules : 0u;
        whole = (count != 0u) && (count <= RULED_WORDS);
        for (unsigned int at = 0u; whole && (at < count); at += 1u)
        {
            const Reddo2dRule *const code = &s_rules.rules[s_rules.records[record].first_rule + at];
            whole = (code->statement == REDDO2D_RULE_CODE) && (code->bits == at);
            s_word[table][at] = code->member;
        }
        s_words[table] = (StatementWords){s_word[table], count};
    }
    return whole;
}

// the default of the member `member` of `ruled`, whose row comes before the one that takes it, 0 where it has none
static double ruled_default(const SkeletonRules *ruled, const char *member)
{
    double fallback = 0.0;
    for (unsigned int at = 0u; at < ruled->count; at += 1u)
    {
        const StatementKey *const key = &ruled->keys[at];
        const int found = ruled_valued(key->type) && ruled_same(key->word, member);
        fallback = found ? ruled->defaults[key->place] : fallback;
    }
    return fallback;
}

// The keys and the defaults of the record `at` from its rows. The second name of a row is a key too. 1, or 0 where the
// ruleset has no such record or the keys pass their room
static int ruled_keys_filled(unsigned int at)
{
    const RuledRecord *const named = &s_named[at];
    SkeletonRules *const ruled = &s_ruled[at];
    const unsigned int record = ruled_record(named->name, named->type);
    const unsigned int places = (named->places != NULL) ? ruled_record(named->name, named->places) : record;
    if ((record == REDDO2D_NONE) || (places == REDDO2D_NONE))
    {
        return 0;
    }
    const Reddo2dRuleRecord *const held = &s_rules.records[record];
    int whole = 1;
    for (unsigned int row = held->first_rule; whole && (row < (held->first_rule + held->rules)); row += 1u)
    {
        const Reddo2dRule *const rule = &s_rules.rules[row];
        if (rule->statement != REDDO2D_RULE_ROW)
        {
            continue;
        }
        const unsigned char type = ruled_type(rule);
        const unsigned int table = (type == STATEMENT_WORD) ? ruled_table(rule->key) : 0u;
        // a text has its place among the texts of its own type
        const unsigned char place = ruled_place((type == STATEMENT_TEXT) ? record : places, rule);
        const unsigned int more = (rule->other[0] != '\0') ? 2u : 1u;
        whole =
            ((ruled->count + more) <= SKELETON_RULES_KEYS) && (!ruled_valued(type) || (place < SKELETON_RULES_VALUES));
        if (!whole)
        {
            break;
        }
        // a table of words has a code below SKELETON_WORDS_TABLES, which a byte holds
        const StatementKey key = {rule->member, place, type, (unsigned char)table};
        ruled->keys[ruled->count] = key;
        ruled->keys[ruled->count + 1u] = (StatementKey){rule->other, place, type, (unsigned char)table};
        ruled->count += more;
        if (ruled_valued(type))
        {
            // a row that takes the value of another member has its default too
            ruled->defaults[place] = (rule->from[0] != '\0')    ? ruled_default(ruled, rule->from)
                                     : (type == STATEMENT_WORD) ? ruled_code(table, rule->fallback_word)
                                                                : rule->fallback;
        }
    }
    return whole;
}

// the ruleset read into its cell and into the tables, once for the program
static void ruled_filled(void *context)
{
    (void)context;
    if (EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &s_filled) != 0u)
    {
        return;
    }
    void *cell = NULL;
    unsigned int line = 0u;
    int whole = EMBED_CALL(reddo2d_rules.bundled, Reddo2dRulesCfg, .name = "skeleton", .rules = &s_rules,
                           .owner = g_program_owner, .cell_out = &cell, .line_out = &line, .kept = 1) == REDDO2D_READ;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_ruled, .val = 0, .bytes = sizeof(s_ruled));
    whole = whole && ruled_words_filled();
    for (unsigned int at = 0u; whole && (at < SKELETON_RULES); at += 1u)
    {
        whole = ruled_keys_filled(at);
    }
    if (whole)
    {
        EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &s_filled, .value = 1u);
    }
    else if (cell != NULL)
    {
        g_platform_guard->buf_release(cell, g_program_owner);
    }
}

int skeleton_rules_ready(void)
{
    if (EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &s_filled) == 0u)
    {
        job_ring_run(&s_jobs, ruled_filled, NULL);
    }
    return EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &s_filled) != 0u;
}

const SkeletonRules *skeleton_rules(unsigned int record)
{
    // with no ruleset the record has no key, and the read of its statement refuses each word
    (void)skeleton_rules_ready();
    return &s_ruled[record];
}

const StatementWords *skeleton_words(void)
{
    (void)skeleton_rules_ready();
    return s_words;
}

const StatementKey *skeleton_record_keys(unsigned int kind, unsigned int constraint, unsigned int *count)
{
    // the constraints come one after the other, in the order of their kinds
    unsigned int record = SKELETON_RULES_IK + constraint;
    record = (kind == REDDO2D_SKELETON_BONE) ? SKELETON_RULES_BONE : record;
    record = (kind == REDDO2D_SKELETON_SLOT) ? SKELETON_RULES_SLOT : record;
    record = (kind == REDDO2D_SKELETON_EVENT) ? SKELETON_RULES_EVENT : record;
    const SkeletonRules *const ruled = skeleton_rules(record);
    *count = ruled->count;
    return ruled->keys;
}

const StatementKey *skeleton_attachment_keys(unsigned int type, unsigned int *count)
{
    const SkeletonRules *const ruled = skeleton_rules(SKELETON_RULES_REGION + type);
    *count = ruled->count;
    return ruled->keys;
}
