// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine_record.c: the head, the bones, the `slot` records, the constraints and the events of an import of Spine. The
// ruleset of the version gives the members of each record (spine_rule.c). The keys that a source here names are keys of
// reddo2d.
//
// A constraint takes each value that Spine gives it, and each default of Spine that the format does not share. From
// version 4.3, a transform gives its mixes through a map of properties. The format holds a map of each property to
// itself. That map has an offset of 0, a scale of 1 and no clamp
#include "cellularum_laboro/cellularum_laboro.h"
#include "spine_internal.h"

// the keys that each record reads on its own, and not on the line of its rows
static const char *const s_head_own[] = {"version", "x", "bottom", "width", "height"};
static const char *const s_bone_own[] = {"chain", "parent"};
static const char *const s_slot_own[] = {"chain", "bone"};
static const char *const s_constraint_own[] = {"chain",     "type", "order", "clamp",     "localTarget",
                                               "mixRotate", "mixX", "mixY",  "mixScaleX", "mixScaleY",
                                               "mixShearY"};
// the count of the keys of s_constraint_own before the mixes, which a transform with no map of properties has on its
// line
#define SPINE_CONSTRAINT_OWN 5u

// The properties of the map of a transform at most. SPINE_PROPERTY_Y is the place of y among them, after x
#define SPINE_PROPERTIES 6u
#define SPINE_PROPERTY_Y 2u

// The head: the name, the box round the setup pose, and the keys after it. Spine puts the box from its y up, and the
// format from its y down.
//
// Where the ruleset gives x a default, the head gives its place, and a side that is not there is 0. Where it gives
// none, a head can give its size alone. The text then has no place, where the caller closes the head with the box of
// the setup pose. The answer is REDDO2D_READ, or a refusal of a read
static unsigned int spine_head_written(SpineImport *import, const char *name)
{
    VerbaLinea *const out = import->out;
    const unsigned int record = spine_ruled(import, "head", NULL);
    const SpineRules rules = spine_record_rules(import, record);
    const unsigned int head = spine_record_member(import, 0u, record);
    double box[4] = {0.0, 0.0, 0.0, 0.0};
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < SPINE_ROWS(box)); at += 1u)
    {
        // the sides of the box come after the version
        answer = spine_number(import, spine_key_member(import, head, rules, s_head_own[at + 1u]), NULL, &box[at]);
    }
    mmgr_line_put(out, "skeleton");
    spine_word_put(out, name);
    const Reddo2dRule *const place = spine_rule_found(rules, "x");
    const embed_bool sized = (box[2] > 0.0) && (box[3] > 0.0);
    const embed_bool placed = ((place != NULL) && (place->defaulted != 0u)) ||
                              (spine_ruled_member(import, head, place) != 0u) ||
                              (spine_key_member(import, head, rules, "bottom") != 0u);
    if ((import->boxed == NULL) || placed || !sized)
    {
        mmgr_line_put(out, "\nx");
        spine_number_put(out, box[0]);
        mmgr_line_put(out, "\ny");
        spine_number_put(out, -(box[1] + box[3]));
    }
    if (import->boxed != NULL)
    {
        *import->boxed = (placed && sized) ? 1u : 0u;
    }
    mmgr_line_ch(out, '\n');
    if (sized)
    {
        mmgr_line_put(out, "size");
        spine_number_put(out, box[2]);
        spine_number_put(out, box[3]);
        mmgr_line_ch(out, '\n');
    }
    // a row puts a space before its word, and a statement of the head begins its line with its word
    char row[(2u * REDDO2D_CHAIN_BYTES) + 32u];
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < rules.count); at += 1u)
    {
        VerbaLinea line = mmgr_line_over(row, sizeof(row));
        const SpineRules one = {&rules.rows[at], 1u};
        import->out = &line;
        answer = spine_rules_put(import, head, one, s_head_own, SPINE_ROWS(s_head_own));
        import->out = out;
        (void)mmgr_line_finish(&line);
        mmgr_line_put(out, (row[0] != '\0') ? (row + 1) : "");
        mmgr_line_put(out, (row[0] != '\0') ? "\n" : "");
    }
    return answer;
}

// Each record of the table `table` as the statement `word`, in the order of the file. The record `word` of the ruleset
// gives its rows, and the `own_count` keys `own` do not go out. The answer is REDDO2D_READ, or a refusal of a read
static unsigned int spine_chains_written(SpineImport *import, unsigned int table, const char *word,
                                         const char *const *own, unsigned int own_count)
{
    const SpineRules rules = spine_record_rules(import, spine_ruled(import, word, NULL));
    unsigned int answer = REDDO2D_READ;
    for (unsigned int order = 0u; (answer == REDDO2D_READ) && (order < import->counts[table]); order += 1u)
    {
        const SpineRecord *const record = &import->records[table][import->orders[table][order]];
        mmgr_line_put(import->out, word);
        spine_word_put(import->out, record->chain);
        answer = spine_rules_put(import, record->node, rules, own, own_count);
        mmgr_line_ch(import->out, '\n');
    }
    return answer;
}

// The place of the property `name` among the rows `properties`, SPINE_PROPERTIES where none has it
static unsigned int spine_property_found(SpineRules properties, const char *name)
{
    unsigned int found = SPINE_PROPERTIES;
    for (unsigned int at = 0u; (at < properties.count) && (at < SPINE_PROPERTIES); at += 1u)
    {
        found = spine_same(properties.rows[at].member, name) ? at : found;
    }
    return found;
}

// Whether the number of the key `key` of the object `node` is absent or the default of its row among `map`. The answer
// goes into `held`, and the answer is REDDO2D_READ, or REDDO2D_NUMBER
static unsigned int spine_number_held(SpineImport *import, unsigned int node, SpineRules map, const char *key,
                                      embed_bool *held)
{
    const Reddo2dRule *const rule = spine_rule_found(map, key);
    if (rule == NULL)
    {
        return REDDO2D_READ;
    }
    double read_value = rule->fallback;
    const unsigned int answer = spine_number(import, spine_ruled_member(import, node, rule), NULL, &read_value);
    *held = *held && (read_value == rule->fallback);
    return answer;
}

// The properties of the transform `node` that map to themselves, as bits in the order of the record `record` of the
// ruleset, into `mapped`. `rules` holds the rows of the transform. The answer is REDDO2D_READ, a refusal of a read, or
// REDDO2D_UNKNOWN for a map to another property, an offset, a scale or a clamp
static unsigned int spine_properties_mapped(SpineImport *import, unsigned int node, SpineRules rules,
                                            unsigned int record, unsigned int *mapped)
{
    const unsigned int properties = spine_record_member(import, node, record);
    const SpineRules named = spine_record_rules(import, record);
    const unsigned int map_record = spine_ruled(import, "map", NULL);
    const SpineRules map = spine_record_rules(import, map_record);
    embed_bool clamp = EMBED_FALSE;
    unsigned int answer = spine_truth(import, spine_key_member(import, node, rules, "clamp"), NULL, &clamp);
    embed_bool held = !clamp;
    embed_bool local[2] = {EMBED_FALSE, EMBED_FALSE};
    answer = (answer == REDDO2D_READ)
                 ? spine_truth(import, spine_key_member(import, node, rules, "local"), NULL, &local[0])
                 : answer;
    answer = (answer == REDDO2D_READ)
                 ? spine_truth(import, spine_key_member(import, node, rules, "localTarget"), NULL, &local[1])
                 : answer;
    held = held && (local[0] == local[1]);
    *mapped = 0u;
    unsigned int key = properties + 1u;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < spine_count(import, properties)); at += 1u)
    {
        char from_property[REDDO2D_CHAIN_BYTES];
        answer = spine_text(import, key, NULL, SPINE_NAME, from_property, REDDO2D_CHAIN_BYTES);
        answer = (answer == REDDO2D_READ) ? spine_number_held(import, key + 1u, map, "offset", &held) : answer;
        const unsigned int to_array = spine_record_member(import, key + 1u, map_record);
        unsigned int target = to_array + 1u;
        for (unsigned int target_at = 0u; (answer == REDDO2D_READ) && (target_at < spine_count(import, to_array));
             target_at += 1u)
        {
            char name[REDDO2D_CHAIN_BYTES];
            answer = spine_text(import, target, NULL, SPINE_NAME, name, REDDO2D_CHAIN_BYTES);
            held = held && spine_same(name, from_property);
            answer = (answer == REDDO2D_READ) ? spine_number_held(import, target + 1u, map, "offset", &held) : answer;
            answer = (answer == REDDO2D_READ) ? spine_number_held(import, target + 1u, map, "scale", &held) : answer;
            const unsigned int property = spine_property_found(named, name);
            *mapped |= (property < SPINE_PROPERTIES) ? (1u << property) : 0u;
            target = import->tokens[target + 1u].next;
        }
        key = import->tokens[key + 1u].next;
    }
    return ((answer == REDDO2D_READ) && !held) ? REDDO2D_UNKNOWN : answer;
}

// The mixes of the transform `record` by the map of its properties, and the mixes that act into its `mapped`. `rules`
// holds the rows of the transform, and `properties` is the record of the map. A property that the map leaves out has a
// mix of 0. Where the map has y and not x, there is no mix of x to take. A mix of y that is not there is then 1. The
// answer is REDDO2D_READ, or a refusal
static unsigned int spine_transform_mixes_put(SpineImport *import, SpineRecord *record, SpineRules rules,
                                              unsigned int properties)
{
    const SpineRules named = spine_record_rules(import, properties);
    unsigned int answer = spine_properties_mapped(import, record->node, rules, properties, &record->mapped);
    const unsigned int mapped = record->mapped;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < named.count) && (at < SPINE_PROPERTIES); at += 1u)
    {
        const Reddo2dRule *const rule = spine_rule_found(rules, named.rows[at].key);
        const embed_bool acts = ((mapped >> at) & 1u) != 0u;
        const embed_bool alone = acts && (at == SPINE_PROPERTY_Y) && (((mapped >> (at - 1u)) & 1u) == 0u);
        // a mix that does not act has no member, and it goes out as 0
        Reddo2dRule row = (acts && (rule != NULL)) ? *rule : named.rows[at];
        row.member[0] = acts ? row.member[0] : '\0';
        // The format takes the mix of x for a mix of y that is not there. Thus a mix of y alone always goes out
        row.given = (!acts || alone) ? 1u : row.given;
        row.fallback = alone ? 1.0 : row.fallback;
        answer = spine_rule_put(import, record->node, &row);
    }
    return answer;
}

// The constraint `record`, with its place `order` in the order of the pose. `rules` holds its rows. The answer is
// REDDO2D_READ, or a refusal
static unsigned int spine_constraint_written(SpineImport *import, SpineRecord *record, SpineRules rules, double order)
{
    const unsigned int node = record->node;
    import->node = node;
    unsigned int answer = spine_refused(import, node, rules);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    mmgr_line_put(import->out, spine_kind_words[record->kind]);
    spine_word_put(import->out, record->name);
    mmgr_line_put(import->out, " order");
    spine_number_put(import->out, order);
    const unsigned int properties =
        (record->kind == REDDO2D_CONSTRAINT_TRANSFORM) ? spine_ruled(import, "properties", NULL) : REDDO2D_NONE;
    const embed_bool mapped = properties != REDDO2D_NONE;
    record->mapped = (1u << SPINE_PROPERTIES) - 1u;
    answer = spine_rules_put(import, node, rules, s_constraint_own,
                             mapped ? SPINE_ROWS(s_constraint_own) : SPINE_CONSTRAINT_OWN);
    answer = ((answer == REDDO2D_READ) && mapped) ? spine_transform_mixes_put(import, record, rules, properties)
                                                  : answer;
    mmgr_line_ch(import->out, '\n');
    return answer;
}

// Each constraint, in the order of the file. Where the ruleset gives a constraint an order, that is its place in the
// order of the pose. Where it gives none, its place in the list is that place. The answer is REDDO2D_READ, or a refusal
static unsigned int spine_constraints_written(SpineImport *import)
{
    SpineRecord *const records = import->records[SPINE_CONSTRAINTS];
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < import->counts[SPINE_CONSTRAINTS]); at += 1u)
    {
        SpineRecord *const record = &records[import->orders[SPINE_CONSTRAINTS][at]];
        const SpineRules rules = spine_record_rules(import, spine_ruled(import, spine_kind_words[record->kind], NULL));
        const Reddo2dRule *const ordered = spine_rule_found(rules, "order");
        // a place below REDDO2D_CONSTRAINTS is a whole number that a double holds exactly
        double order = (ordered == NULL) ? (double)at : ordered->fallback;
        answer = spine_number(import, spine_ruled_member(import, record->node, ordered), NULL, &order);
        answer = (answer == REDDO2D_READ) ? spine_constraint_written(import, record, rules, order) : answer;
    }
    return answer;
}

// Each event, with its keys. The answer is REDDO2D_READ, or a refusal of a read
static unsigned int spine_events_written(SpineImport *import)
{
    const unsigned int record = spine_ruled(import, "event", NULL);
    const SpineRules rules = spine_record_rules(import, record);
    const unsigned int events = spine_record_member(import, 0u, record);
    unsigned int key = events + 1u;
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < spine_count(import, events)); at += 1u)
    {
        char name[REDDO2D_CHAIN_BYTES];
        answer = spine_text(import, key, NULL, SPINE_NAME, name, REDDO2D_CHAIN_BYTES);
        mmgr_line_put(import->out, "event");
        spine_word_put(import->out, name);
        answer = (answer == REDDO2D_READ) ? spine_rules_put(import, key + 1u, rules, NULL, 0u) : answer;
        mmgr_line_ch(import->out, '\n');
        key = import->tokens[key + 1u].next;
    }
    return answer;
}

unsigned int spine_records_written(SpineImport *import, const char *name)
{
    unsigned int answer = spine_head_written(import, name);
    answer = (answer == REDDO2D_READ)
                 ? spine_chains_written(import, SPINE_BONES, "bone", s_bone_own, SPINE_ROWS(s_bone_own))
                 : answer;
    answer = (answer == REDDO2D_READ)
                 ? spine_chains_written(import, SPINE_SLOTS, "slot", s_slot_own, SPINE_ROWS(s_slot_own))
                 : answer;
    answer = (answer == REDDO2D_READ) ? spine_constraints_written(import) : answer;
    return (answer == REDDO2D_READ) ? spine_events_written(import) : answer;
}

void spine_records_members(SpineImport *import)
{
    static const char *const s_tables[SPINE_CONSTRAINTS] = {"bone", "slot"};
    static const char *const s_maps[] = {"properties"};
    SpineMembers maps = {{NULL, 0u}, {NULL}, 0u};
    spine_members_gathered(import, s_maps, SPINE_ROWS(s_maps), &maps);
    const unsigned int head_record = spine_ruled(import, "head", NULL);
    const unsigned int head = spine_record_member(import, 0u, head_record);
    if (head != 0u)
    {
        const SpineMembers known = {spine_record_rules(import, head_record), {NULL}, 0u};
        spine_members_walked(import, SPINE_MEMBERS_HEAD, head, &known);
    }
    for (unsigned int table = 0u; table < SPINE_TABLES; table += 1u)
    {
        for (unsigned int at = 0u; at < import->counts[table]; at += 1u)
        {
            const SpineRecord *const record = &import->records[table][at];
            const embed_bool constraint = table == SPINE_CONSTRAINTS;
            SpineMembers known = {{NULL, 0u}, {NULL}, 0u};
            known = (constraint && (record->kind == REDDO2D_CONSTRAINT_TRANSFORM)) ? maps : known;
            known.rules = spine_record_rules(
                import, spine_ruled(import, constraint ? spine_kind_words[record->kind] : s_tables[table], NULL));
            spine_members_walked(import,
                                 constraint ? (SPINE_MEMBERS_CONSTRAINT + record->kind) : (SPINE_MEMBERS_BONE + table),
                                 record->node, &known);
        }
    }
    const unsigned int event = spine_ruled(import, "event", NULL);
    const SpineMembers known = {spine_record_rules(import, event), {NULL}, 0u};
    const unsigned int events = spine_record_member(import, 0u, event);
    unsigned int key = events + 1u;
    for (unsigned int at = 0u; at < spine_count(import, events); at += 1u)
    {
        spine_members_walked(import, SPINE_MEMBERS_EVENT, key + 1u, &known);
        key = import->tokens[key + 1u].next;
    }
}
