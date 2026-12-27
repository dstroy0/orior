// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine_record.c: the head, the bones, the `slot` records, the constraints and the events of an import of Spine. The
// ruleset of the version gives the members of each record (spine_rule.c). The keys that a source here names are keys of
// reddo2d.
//
// A constraint takes each value that Spine gives it, and each default of Spine that the format does not share. From
// version 4.3, a transform gives its mixes through a map of properties, and a slider is a constraint too. A map of each
// property to itself, with an offset of 0, a scale of 1 and no clamp, is a transform with no `map`
#include "cellularum_laboro/cellularum_laboro.h"
#include "spine_internal.h"

// the keys that each record reads on its own, and not on the line of its rows
static const char *const s_head_own[] = {"version", "x", "bottom", "width", "height"};
static const char *const s_bone_own[] = {"chain", "parent"};
static const char *const s_slot_own[] = {"chain", "bone"};
static const char *const s_constraint_own[] = {"chain", "type", "order"};
static const char *const s_transform_own[] = {"chain", "type", "order",     "localTarget", "mixRotate",
                                              "mixX",  "mixY", "mixScaleX", "mixScaleY",   "mixShearY"};
static const char *const s_slider_own[] = {"chain", "type",  "order", "property", "from",
                                           "to",    "scale", "max",   "local",    "time"};

// the properties of the map of a transform at most, the numbers of a map, and the bytes of their text at most
#define SPINE_PROPERTIES 6u
#define SPINE_MAP_NUMBERS 4u
#define SPINE_MAP_BYTES 160u

// The head: the name, the box round the setup pose, and the keys after it. Spine puts the box from its y up, and the
// format from its y down.
//
// Where the ruleset gives x a default, the head gives its place, and a side that is not there is 0. Where it gives
// none, a head can give its size alone. The text then has no place, where the caller closes the head with the box of
// the setup pose. The answer is REDDO2D_READ, or a refusal of a read
static unsigned int spine_head_written(SpineImport *import, const char *name)
{
    VerbaLinea *const out = import->out;
    const unsigned int record = spine_ruled(import, "head", EMBED_NULL);
    const SpineRules rules = spine_record_rules(import, record);
    const unsigned int head = spine_record_member(import, 0u, record);
    double box[4] = {0.0, 0.0, 0.0, 0.0};
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < SPINE_ROWS(box)); at += 1u)
    {
        // the sides of the box come after the version
        answer = spine_number(import, spine_key_member(import, head, rules, s_head_own[at + 1u]), EMBED_NULL, &box[at]);
    }
    mmgr_line_put(out, "skeleton");
    spine_word_put(out, name);
    const Reddo2dRule *const place = spine_rule_found(rules, "x");
    const embed_bool sized = (box[2] > 0.0) && (box[3] > 0.0);
    const embed_bool placed = ((place != EMBED_NULL) && (place->defaulted != 0u)) ||
                              (spine_ruled_member(import, head, place) != 0u) ||
                              (spine_key_member(import, head, rules, "bottom") != 0u);
    if ((import->boxed == EMBED_NULL) || placed || !sized)
    {
        mmgr_line_put(out, "\nx");
        spine_number_put(out, box[0]);
        mmgr_line_put(out, "\ny");
        spine_number_put(out, -(box[1] + box[3]));
    }
    if (import->boxed != EMBED_NULL)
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
        VerbaLinea line = mmgr_line_over(row, EMBED_SIZEOF(row));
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
    const SpineRules rules = spine_record_rules(import, spine_ruled(import, word, EMBED_NULL));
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

// The number of the key `key` of the object `node` into `value`, or the default of its row among `map`. The answer is
// REDDO2D_READ, or REDDO2D_NUMBER
static unsigned int spine_map_number(SpineImport *import, unsigned int node, SpineRules map, const char *key,
                                     double *value)
{
    const Reddo2dRule *const rule = spine_rule_found(map, key);
    *value = (rule != EMBED_NULL) ? rule->fallback : 0.0;
    return spine_number(import, spine_ruled_member(import, node, rule), EMBED_NULL, value);
}

// The sign in reddo2d of the property at the place `at` of `named`, 1 past the last one
static double spine_property_sign(SpineRules named, unsigned int at)
{
    return ((at < named.count) && (named.rows[at].negate == REDDO2D_RULE_NEGATED)) ? -1.0 : 1.0;
}

// The map of the property `from` to the property `to` put on the line as its key and its four numbers in quotes. They
// are the offset of the first, then the offset, the most and the scale of the second. Each takes the sign of its
// property
static void spine_map_put(SpineImport *import, SpineRules named, unsigned int from, unsigned int to,
                          const double *numbers)
{
    const double first = spine_property_sign(named, from);
    const double second = spine_property_sign(named, to);
    const double signs[SPINE_MAP_NUMBERS] = {first, second, second, first * second};
    char text[SPINE_MAP_BYTES];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    for (unsigned int at = 0u; at < SPINE_MAP_NUMBERS; at += 1u)
    {
        // a sum with 0 takes the sign off a 0
        spine_number_put(&line, (signs[at] * numbers[at]) + 0.0);
    }
    (void)mmgr_line_finish(&line);
    mmgr_line_ch(import->out, ' ');
    mmgr_line_put(import->out, named.rows[from].member);
    mmgr_line_ch(import->out, '.');
    mmgr_line_put(import->out, named.rows[to].member);
    // each number has a space before it, and the first one follows the quote
    mmgr_line_put(import->out, " \"");
    mmgr_line_put(import->out, text + 1);
    mmgr_line_ch(import->out, '"');
}

// The maps of the transform `node` by the record `record` of the ruleset. The properties that a map gives go into
// `mapped`, as bits in the order of that record. `plain` gets whether each map takes a property to itself, with no
// offset and a scale of 1. With `puts`, each map goes on the line. The answer is REDDO2D_READ, a refusal of a read, or
// REDDO2D_UNKNOWN for a property that the ruleset does not have
static unsigned int spine_maps_walked(SpineImport *import, unsigned int node, unsigned int record, embed_bool puts,
                                      unsigned int *mapped, embed_bool *plain)
{
    const unsigned int properties = spine_record_member(import, node, record);
    const SpineRules named = spine_record_rules(import, record);
    const unsigned int map_record = spine_ruled(import, "map", EMBED_NULL);
    const SpineRules map = spine_record_rules(import, map_record);
    unsigned int answer = REDDO2D_READ;
    unsigned int key = properties + 1u;
    *mapped = 0u;
    *plain = EMBED_TRUE;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < spine_count(import, properties)); at += 1u)
    {
        char name[REDDO2D_CHAIN_BYTES];
        double numbers[SPINE_MAP_NUMBERS] = {0.0};
        answer = spine_text(import, key, EMBED_NULL, SPINE_NAME, name, REDDO2D_CHAIN_BYTES);
        const unsigned int from = spine_property_found(named, name);
        answer = (answer == REDDO2D_READ) ? spine_map_number(import, key + 1u, map, "offset", &numbers[0]) : answer;
        const unsigned int targets = spine_record_member(import, key + 1u, map_record);
        unsigned int target = targets + 1u;
        for (unsigned int target_at = 0u; (answer == REDDO2D_READ) && (target_at < spine_count(import, targets));
             target_at += 1u)
        {
            static const char *const s_numbers[SPINE_MAP_NUMBERS] = {EMBED_NULL, "offset", "max", "scale"};
            answer = spine_text(import, target, EMBED_NULL, SPINE_NAME, name, REDDO2D_CHAIN_BYTES);
            const unsigned int to = spine_property_found(named, name);
            for (unsigned int number = 1u; (answer == REDDO2D_READ) && (number < SPINE_MAP_NUMBERS); number += 1u)
            {
                answer = spine_map_number(import, target + 1u, map, s_numbers[number], &numbers[number]);
            }
            const embed_bool known = (from != SPINE_PROPERTIES) && (to != SPINE_PROPERTIES);
            import->node = known ? import->node : target;
            answer = ((answer == REDDO2D_READ) && !known) ? REDDO2D_UNKNOWN : answer;
            if (answer == REDDO2D_READ)
            {
                *mapped |= 1u << to;
                *plain = *plain && (from == to) && (numbers[0] == 0.0) && (numbers[1] == 0.0) && (numbers[3] == 1.0);
            }
            if ((answer == REDDO2D_READ) && puts)
            {
                spine_map_put(import, named, from, to, numbers);
            }
            target = import->tokens[target + 1u].next;
        }
        key = import->tokens[key + 1u].next;
    }
    return answer;
}

// The mixes and the maps of the transform `record`, and the mixes that act into its `mapped`. `rules` holds the rows of
// the transform, and `properties` is the record of the maps. A property that no map gives has a mix of 0, and the mix
// of y then takes that 0 where it is not there. The answer is REDDO2D_READ, or a refusal
static unsigned int spine_transform_maps_put(SpineImport *import, SpineRecord *record, SpineRules rules,
                                             unsigned int properties)
{
    const SpineRules named = spine_record_rules(import, properties);
    const unsigned int node = record->node;
    embed_bool plain = EMBED_TRUE;
    embed_bool truths[3] = {EMBED_FALSE, EMBED_FALSE, EMBED_FALSE};
    static const char *const s_truths[3] = {"clamp", "local", "localTarget"};
    unsigned int answer = spine_maps_walked(import, node, properties, EMBED_FALSE, &record->mapped, &plain);
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < SPINE_ROWS(truths)); at += 1u)
    {
        answer = spine_truth(import, spine_key_member(import, node, rules, s_truths[at]), EMBED_NULL, &truths[at]);
    }
    // `localTarget` of reddo2d takes the value of `local` where it is not there, and that of Spine is false
    if ((answer == REDDO2D_READ) && (truths[1] != truths[2]))
    {
        mmgr_line_put(import->out, truths[2] ? " localTarget true" : " localTarget false");
    }
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < named.count) && (at < SPINE_PROPERTIES); at += 1u)
    {
        const Reddo2dRule *const rule = spine_rule_found(rules, named.rows[at].key);
        const embed_bool acts = ((record->mapped >> at) & 1u) != 0u;
        // a mix that does not act has no member, and it goes out as 0
        Reddo2dRule row = (acts && (rule != EMBED_NULL)) ? *rule : named.rows[at];
        row.member[0] = acts ? row.member[0] : '\0';
        row.negate = acts ? row.negate : 0u;
        row.given = acts ? row.given : 1u;
        answer = spine_rule_put(import, node, &row);
    }
    // a map of each property to itself is what a transform with no map does
    return ((answer == REDDO2D_READ) && (truths[0] || !plain))
               ? spine_maps_walked(import, node, properties, EMBED_TRUE, &record->mapped, &plain)
               : answer;
}

// The keys of the slider at the node `node` that its bone decides. `rules` holds its rows. A slider with a bone has the
// property that it reads, whose sign its `from` and its `scale` take. A slider with none has its time. The answer is
// REDDO2D_READ, or a refusal
static unsigned int spine_slider_put(SpineImport *import, unsigned int node, SpineRules rules)
{
    static const char *const s_bone[] = {"property", "from", "to", "scale", "max", "local"};
    const SpineRules named = spine_record_rules(import, spine_ruled(import, "properties", EMBED_NULL));
    if (spine_key_member(import, node, rules, "bone") == 0u)
    {
        const Reddo2dRule *const time = spine_rule_found(rules, "time");
        return (time != EMBED_NULL) ? spine_rule_put(import, node, time) : REDDO2D_READ;
    }
    char name[REDDO2D_CHAIN_BYTES];
    unsigned int answer = spine_text(import, spine_key_member(import, node, rules, "property"), EMBED_NULL, SPINE_NAME,
                                     name, REDDO2D_CHAIN_BYTES);
    const unsigned int property = spine_property_found(named, name);
    answer = ((answer == REDDO2D_READ) && (property == SPINE_PROPERTIES)) ? REDDO2D_UNKNOWN : answer;
    const embed_bool negated = spine_property_sign(named, property) < 0.0;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < SPINE_ROWS(s_bone)); at += 1u)
    {
        const Reddo2dRule *const rule = spine_rule_found(rules, s_bone[at]);
        const embed_bool turns = negated && (spine_same(s_bone[at], "from") || spine_same(s_bone[at], "scale"));
        Reddo2dRule row = (rule != EMBED_NULL) ? *rule : (Reddo2dRule){0};
        row.negate = turns ? REDDO2D_RULE_NEGATED : row.negate;
        // the format has a scale of 1 where the text has none, and a turn of it is another number
        row.given = (turns && (row.fallback != 0.0)) ? 1u : row.given;
        answer = (rule != EMBED_NULL) ? spine_rule_put(import, node, &row) : answer;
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
        (record->kind == REDDO2D_CONSTRAINT_TRANSFORM) ? spine_ruled(import, "properties", EMBED_NULL) : REDDO2D_NONE;
    const embed_bool mapped = properties != REDDO2D_NONE;
    record->mapped = (1u << SPINE_PROPERTIES) - 1u;
    const embed_bool slides = record->kind == REDDO2D_CONSTRAINT_SLIDER;
    const char *const *const own = mapped ? s_transform_own : (slides ? s_slider_own : s_constraint_own);
    const unsigned int own_count =
        mapped ? SPINE_ROWS(s_transform_own) : (slides ? SPINE_ROWS(s_slider_own) : SPINE_ROWS(s_constraint_own));
    answer = spine_rules_put(import, node, rules, own, own_count);
    answer =
        ((answer == REDDO2D_READ) && mapped) ? spine_transform_maps_put(import, record, rules, properties) : answer;
    answer = ((answer == REDDO2D_READ) && slides) ? spine_slider_put(import, node, rules) : answer;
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
        const SpineRules rules =
            spine_record_rules(import, spine_ruled(import, spine_kind_words[record->kind], EMBED_NULL));
        const Reddo2dRule *const named = spine_rule_found(rules, "order");
        const Reddo2dRule *const ordered =
            ((named != EMBED_NULL) && (named->statement == REDDO2D_RULE_ROW)) ? named : EMBED_NULL;
        // a place below REDDO2D_CONSTRAINTS is a whole number that a double holds exactly
        double order = (ordered == EMBED_NULL) ? (double)at : ordered->fallback;
        answer = spine_number(import, spine_ruled_member(import, record->node, ordered), EMBED_NULL, &order);
        answer = (answer == REDDO2D_READ) ? spine_constraint_written(import, record, rules, order) : answer;
    }
    return answer;
}

// Each event, with its keys. The answer is REDDO2D_READ, or a refusal of a read
static unsigned int spine_events_written(SpineImport *import)
{
    const unsigned int record = spine_ruled(import, "event", EMBED_NULL);
    const SpineRules rules = spine_record_rules(import, record);
    const unsigned int events = spine_record_member(import, 0u, record);
    unsigned int key = events + 1u;
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < spine_count(import, events)); at += 1u)
    {
        char name[REDDO2D_CHAIN_BYTES];
        answer = spine_text(import, key, EMBED_NULL, SPINE_NAME, name, REDDO2D_CHAIN_BYTES);
        mmgr_line_put(import->out, "event");
        spine_word_put(import->out, name);
        answer = (answer == REDDO2D_READ) ? spine_rules_put(import, key + 1u, rules, EMBED_NULL, 0u) : answer;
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
    SpineMembers maps = {{EMBED_NULL, 0u}, {EMBED_NULL}, 0u};
    spine_members_gathered(import, s_maps, SPINE_ROWS(s_maps), &maps);
    const unsigned int head_record = spine_ruled(import, "head", EMBED_NULL);
    const unsigned int head = spine_record_member(import, 0u, head_record);
    if (head != 0u)
    {
        const SpineMembers known = {spine_record_rules(import, head_record), {EMBED_NULL}, 0u};
        spine_members_walked(import, SPINE_MEMBERS_HEAD, head, &known);
    }
    for (unsigned int table = 0u; table < SPINE_TABLES; table += 1u)
    {
        for (unsigned int at = 0u; at < import->counts[table]; at += 1u)
        {
            const SpineRecord *const record = &import->records[table][at];
            const embed_bool constraint = table == SPINE_CONSTRAINTS;
            SpineMembers known = {{EMBED_NULL, 0u}, {EMBED_NULL}, 0u};
            known = (constraint && (record->kind == REDDO2D_CONSTRAINT_TRANSFORM)) ? maps : known;
            known.rules = spine_record_rules(
                import, spine_ruled(import, constraint ? spine_kind_words[record->kind] : s_tables[table], EMBED_NULL));
            spine_members_walked(import,
                                 constraint ? (SPINE_MEMBERS_CONSTRAINT + record->kind) : (SPINE_MEMBERS_BONE + table),
                                 record->node, &known);
        }
    }
    const unsigned int event = spine_ruled(import, "event", EMBED_NULL);
    const SpineMembers known = {spine_record_rules(import, event), {EMBED_NULL}, 0u};
    const unsigned int events = spine_record_member(import, 0u, event);
    unsigned int key = events + 1u;
    for (unsigned int at = 0u; at < spine_count(import, events); at += 1u)
    {
        spine_members_walked(import, SPINE_MEMBERS_EVENT, key + 1u, &known);
        key = import->tokens[key + 1u].next;
    }
}
