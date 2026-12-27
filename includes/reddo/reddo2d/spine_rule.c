// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine_rule.c: the ruleset of the version of an import of Spine, and the finds in it. The ruleset gives each member of
// the JSON, each sign and each default (rules.h). The sources of the import name the keys of reddo2d, and the finds
// here give the member of a key. A row of the ruleset goes on the line of a statement as one key with its value
#include "cellularum_laboro/cellularum_laboro.h"
#include "spine_internal.h"

embed_bool spine_same(const char *one, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one, .other = other, .cap = REDDO2D_CHAIN_BYTES);
}

unsigned int spine_rules_begun(SpineImport *import, Reddo2dRules *rules, void **cell)
{
    char name[REDDO2D_RULE_BYTES];
    VerbaLinea line = mmgr_line_over(name, EMBED_SIZEOF(name));
    mmgr_line_put(&line, "spine");
    mmgr_line_decimal(&line, import->version / 100u, 1u);
    mmgr_line_ch(&line, '_');
    mmgr_line_decimal(&line, import->version % 100u, 1u);
    (void)mmgr_line_finish(&line);
    unsigned int refused = 0u;
    // the bundle holds a ruleset for each version from the first to the last
    const unsigned int answer = EMBED_CALL(reddo2d_rules.bundled, Reddo2dRulesCfg, .name = name, .rules = rules,
                                           .owner = import->owner, .cell_out = cell, .line_out = &refused);
    import->rules = rules;
    return answer;
}

unsigned int spine_ruled(const SpineImport *import, const char *name, const char *type)
{
    return EMBED_CALL(reddo2d_rules.record, Reddo2dRulesCfg, .rules_read = import->rules, .name = name, .type = type);
}

SpineRules spine_record_rules(const SpineImport *import, unsigned int record)
{
    SpineRules rules = {EMBED_NULL, 0u};
    if (record == REDDO2D_NONE)
    {
        return rules;
    }
    const Reddo2dRuleRecord *const found = &import->rules->records[record];
    rules.rows = &import->rules->rules[found->first_rule];
    // the rows after a timeline are the rows of its keys
    while ((rules.count < found->rules) && (rules.rows[rules.count].statement != REDDO2D_RULE_TIMELINE))
    {
        rules.count += 1u;
    }
    return rules;
}

const Reddo2dRule *spine_rule_found(SpineRules rules, const char *key)
{
    for (unsigned int at = 0u; at < rules.count; at += 1u)
    {
        if (spine_same(rules.rows[at].key, key))
        {
            return &rules.rows[at];
        }
    }
    return EMBED_NULL;
}

// The member `name` of the object `node`, or its member `other` where it has none of the first name. 0 is none
static unsigned int spine_member_either(const SpineImport *import, unsigned int node, const char *name,
                                        const char *other)
{
    const unsigned int found = (name[0] != '\0') ? spine_member(import, node, name) : 0u;
    return ((found == 0u) && (other[0] != '\0')) ? spine_member(import, node, other) : found;
}

unsigned int spine_ruled_member(const SpineImport *import, unsigned int node, const Reddo2dRule *rule)
{
    return (rule == EMBED_NULL) ? 0u : spine_member_either(import, node, rule->member, rule->other);
}

unsigned int spine_key_member(const SpineImport *import, unsigned int node, SpineRules rules, const char *key)
{
    return spine_ruled_member(import, node, spine_rule_found(rules, key));
}

unsigned int spine_record_member(const SpineImport *import, unsigned int node, unsigned int record)
{
    if (record == REDDO2D_NONE)
    {
        return 0u;
    }
    const Reddo2dRuleRecord *const found = &import->rules->records[record];
    return spine_member_either(import, node, found->at, found->other);
}

unsigned int spine_refused(SpineImport *import, unsigned int node, SpineRules rules)
{
    for (unsigned int at = 0u; at < rules.count; at += 1u)
    {
        const unsigned int found =
            (rules.rows[at].statement == REDDO2D_RULE_REFUSE) ? spine_ruled_member(import, node, &rules.rows[at]) : 0u;
        const CfgJsonToken *const token = &import->tokens[found];
        const embed_bool listed = (token->type == CFG_JSON_ARRAY) || (token->type == CFG_JSON_OBJECT);
        const embed_bool untrue = (token->type == CFG_JSON_FALSE) || (token->type == CFG_JSON_NULL) ||
                                  cfg_json_names(import->text, token, "false");
        if ((found != 0u) && !untrue && !(listed && (token->count == 0u)))
        {
            import->node = found;
            return REDDO2D_UNKNOWN;
        }
    }
    return REDDO2D_READ;
}

// The names of the array `array` put on the line, each after a space. A row of the kind `bones` puts the chain of each,
// and its value can be the name of one bone in place of an array. The answer is REDDO2D_READ, or a refusal
static unsigned int spine_names_put(SpineImport *import, unsigned int array, embed_bool bones)
{
    const embed_bool one = import->tokens[array].type == CFG_JSON_STRING;
    const unsigned int count = one ? 1u : spine_count(import, array);
    unsigned int element = one ? array : (array + 1u);
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < count); at += 1u)
    {
        char name[REDDO2D_CHAIN_BYTES];
        unsigned int place = 0u;
        answer = bones ? spine_record_named(import, element, EMBED_NULL, SPINE_BONES, &place)
                       : spine_text(import, element, EMBED_NULL, SPINE_NAME, name, REDDO2D_CHAIN_BYTES);
        const char *const named = bones ? import->records[SPINE_BONES][place].chain : name;
        spine_word_put(import->out, (answer == REDDO2D_READ) ? named : "");
        element = import->tokens[element].next;
    }
    return answer;
}

unsigned int spine_rule_put(SpineImport *import, unsigned int node, const Reddo2dRule *rule)
{
    const unsigned int found = spine_ruled_member(import, node, rule);
    const embed_bool negated = rule->negate == REDDO2D_RULE_NEGATED;
    if (((found == 0u) && (rule->given == 0u)) || ((found != 0u) && (import->tokens[found].type == CFG_JSON_NULL)))
    {
        return REDDO2D_READ;
    }
    const unsigned int table = (rule->kind == REDDO2D_RULE_SLOT) ? SPINE_SLOTS : SPINE_BONES;
    char text[REDDO2D_CHAIN_BYTES];
    double number = rule->fallback;
    embed_bool truth = rule->fallback != 0.0;
    unsigned int place = 0u;
    unsigned int answer = REDDO2D_READ;
    switch (rule->kind)
    {
    case REDDO2D_RULE_NUMBER:
        answer = spine_number(import, found, EMBED_NULL, &number);
        break;
    case REDDO2D_RULE_TRUTH:
        answer = spine_truth(import, found, EMBED_NULL, &truth);
        break;
    case REDDO2D_RULE_BONE:
    case REDDO2D_RULE_SLOT:
        answer = spine_record_named(import, found, EMBED_NULL, table, &place);
        break;
    case REDDO2D_RULE_BONES:
    case REDDO2D_RULE_NAMES:
        break;
    default:
        answer = spine_text(import, found, EMBED_NULL, (rule->kind == REDDO2D_RULE_TEXT) ? SPINE_TEXT : SPINE_NAME,
                            text, REDDO2D_CHAIN_BYTES);
        break;
    }
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    mmgr_line_ch(import->out, ' ');
    mmgr_line_put(import->out, rule->key);
    switch (rule->kind)
    {
    case REDDO2D_RULE_NUMBER:
        spine_number_put(import->out, negated ? -number : number);
        break;
    case REDDO2D_RULE_TRUTH:
        spine_word_put(import->out, (truth != negated) ? "true" : "false");
        break;
    case REDDO2D_RULE_BONE:
    case REDDO2D_RULE_SLOT:
        spine_word_put(import->out, import->records[table][place].chain);
        break;
    case REDDO2D_RULE_BONES:
    case REDDO2D_RULE_NAMES:
        answer = spine_names_put(import, found, rule->kind == REDDO2D_RULE_BONES);
        break;
    default:
        spine_word_put(import->out, text);
        break;
    }
    return answer;
}

unsigned int spine_rules_put(SpineImport *import, unsigned int node, SpineRules rules, const char *const *own,
                             unsigned int own_count)
{
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < rules.count); at += 1u)
    {
        embed_bool taken = rules.rows[at].statement != REDDO2D_RULE_ROW;
        for (unsigned int key = 0u; !taken && (key < own_count); key += 1u)
        {
            taken = spine_same(rules.rows[at].key, own[key]);
        }
        answer = taken ? REDDO2D_READ : spine_rule_put(import, node, &rules.rows[at]);
    }
    return answer;
}
