// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_rules.c: the ruleset of a skeleton (rulesets/skeleton.rrs) for the read of the statements. The read of the
// ruleset gives the keys, the defaults and the words of each record (rules.c). This file has the place of each record
// there. The program reads the ruleset once and keeps it.
//
// The rules last as long as the program and do not grow. Thus their cell is on the persistent tier. The first call
// reads them in a job of their ring, and each later call reads the mark that the job left
#include "../../base/job_ring/job_ring.h"
#include "../../platform/platform_pool.h"
#include "skeleton_internal.h"

// a record of the ruleset by its name and its type, NULL for each type
typedef struct
{
    const char *name;
    const char *type;
} RuledRecord;

// the records, in the order of the codes SKELETON_RULES_*
static const RuledRecord s_named[SKELETON_RULES] = {{"bone", NULL},
                                                    {"slot", NULL},
                                                    {"ik", NULL},
                                                    {"transform", NULL},
                                                    {"path", NULL},
                                                    {"physics", NULL},
                                                    {"slider", NULL},
                                                    {"event", NULL},
                                                    {"keyed", NULL},
                                                    {"skin", NULL},
                                                    {"tag", NULL},
                                                    {"paint", NULL},
                                                    {"attachment", ""},
                                                    {"attachment", "region"},
                                                    {"attachment", "boundingbox"},
                                                    {"attachment", "point"},
                                                    {"attachment", "clipping"},
                                                    {"attachment", "mesh"},
                                                    {"attachment", "linkedmesh"},
                                                    {"attachment", "path"},
                                                    {"psd", NULL}};

// the ruleset, and where each record has its keys and its defaults in it
static Reddo2dRules s_rules;
static SkeletonRules s_ruled[SKELETON_RULES];

// the defaults and the words of a program with no ruleset
static const double s_no_defaults[REDDO2D_RULE_VALUES];
static const unsigned char s_no_taken[REDDO2D_RULE_VALUES];
static const StatementWords s_no_words[SKELETON_WORDS_TABLES];

static JobRing s_jobs = JOB_RING_INIT(s_jobs);
// 1 once the program has the ruleset
static embed_atomic_word s_filled;

// the ruleset read into its cell, and each record found there, once for the program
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
    whole = whole && (s_rules.words_count >= SKELETON_WORDS_TABLES);
    for (unsigned int at = 0u; whole && (at < SKELETON_WORDS_TABLES); at += 1u)
    {
        whole = s_rules.words[at].count != 0u;
    }
    for (unsigned int at = 0u; whole && (at < SKELETON_RULES); at += 1u)
    {
        const unsigned int found = EMBED_CALL(reddo2d_rules.record, Reddo2dRulesCfg, .rules_read = &s_rules,
                                              .name = s_named[at].name, .type = s_named[at].type);
        whole = found != REDDO2D_NONE;
        if (whole)
        {
            const Reddo2dRuleRecord *const record = &s_rules.records[found];
            s_ruled[at] = (SkeletonRules){.keys = &s_rules.keys[record->first_key],
                                          .count = record->keys,
                                          .defaults = &s_rules.defaults[(embed_word)found * REDDO2D_RULE_VALUES],
                                          .taken = &s_rules.taken[(embed_word)found * REDDO2D_RULE_VALUES]};
        }
    }
    if (whole)
    {
        EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &s_filled, .value = 1u);
        return;
    }
    // with no whole ruleset no record has a key
    for (unsigned int at = 0u; at < SKELETON_RULES; at += 1u)
    {
        s_ruled[at] = (SkeletonRules){.defaults = s_no_defaults, .taken = s_no_taken};
    }
    if (cell != NULL)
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
    return skeleton_rules_ready() ? s_rules.words : s_no_words;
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
