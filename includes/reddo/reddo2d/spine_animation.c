// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine_animation.c: the animations of an import of Spine. The walk of the timelines of an animation puts a key in the
// table of keys for each key of Spine. The keys go in the order of the walk. A key of the draw order puts a key for
// each `slot` that it moves. The import sorts the table once by time, and a `time` leads the keys of each time.
//
// Each key takes the curve of Spine to the next key of its timeline as a curve of its own. Up to version 3.8 a curve
// gives its handles as parts of the step, from 0 to 1. The import gives each handle its time and its value, as from
// version 4.0. A key of `deform` goes from 0 at the key to 1 at the next key.
//
// The ruleset of the version gives each group of timelines, each timeline and each value of its keys (spine_rule.c). A
// key holds the place of the rule of its timeline, and the rows after that rule are its values
#include "cellularum_laboro/cellularum_laboro.h"
#include "draw_order.h"
#include "memoria_operor/memoria_operor.h"
#include "spine_internal.h"

// The degrees of a round, and the most rounds between two keys. Last is the part of a round that the runtimes of Spine
// add before the cast of the rounds
#define SPINE_ROUND 360.0
#define SPINE_ROUNDS_MOST 16384.0
#define SPINE_ROUND_HALF 0.499999999996

// the values of the curves of a key, as below
static unsigned int spine_channels_read(SpineImport *import, const SpineKey *key, unsigned int node, double *values,
                                        unsigned int *count);

// The records that a group of timelines has as its targets. It holds the type of the group in the ruleset, and the
// table of its records. The timelines of the draw order, of the attachments and of the events have walks of their own
typedef struct
{
    const char *type;
    unsigned int table;
    unsigned int kind;
} SpineTargets;
static const SpineTargets s_targets[] = {{"bone", SPINE_BONES, 0u},
                                         {"slot", SPINE_SLOTS, 0u},
                                         {"ik", SPINE_CONSTRAINTS, REDDO2D_CONSTRAINT_IK},
                                         {"transform", SPINE_CONSTRAINTS, REDDO2D_CONSTRAINT_TRANSFORM},
                                         {"path", SPINE_CONSTRAINTS, REDDO2D_CONSTRAINT_PATH},
                                         {"physics", SPINE_CONSTRAINTS, REDDO2D_CONSTRAINT_PHYSICS},
                                         {"slider", SPINE_CONSTRAINTS, REDDO2D_CONSTRAINT_SLIDER}};

// the rows of the values of the key `key`, after the rule of its timeline
static SpineRules spine_key_rules(const SpineImport *import, const SpineKey *key)
{
    const SpineRules rules = {&import->rules->rules[key->rule + 1u], key->rows};
    return rules;
}

// The time of the key at the node `node` into `time`, which stays where the key leaves it out. The answer is
// REDDO2D_READ, or REDDO2D_NUMBER
static unsigned int spine_time_read(SpineImport *import, unsigned int node, double *time)
{
    const SpineRules rules = spine_record_rules(import, spine_ruled(import, "key", EMBED_NULL));
    return spine_number(import, spine_key_member(import, node, rules, "time"), EMBED_NULL, time);
}

// The key `key` put in the table of keys at the place of its walk, with the time of its node. A walk with no table
// counts the key alone. The count of that walk gives the room of the table, and so each key fits. The answer is
// REDDO2D_READ, or REDDO2D_NUMBER for a time that is not a number
static unsigned int spine_key_added(SpineImport *import, const SpineKey *key)
{
    double time = 0.0;
    const unsigned int answer = spine_time_read(import, key->node, &time);
    if (import->keys != EMBED_NULL)
    {
        SpineKey *const added = &import->keys[import->keys_count];
        *added = *key;
        added->time = time;
        added->walk = import->keys_count;
    }
    import->keys_count += 1u;
    return answer;
}

// whether the keys `model` are angles of a version that turns the shorter way round. Its curves are parts of the step
static embed_bool spine_wound(const SpineImport *import, const SpineKey *model)
{
    const SpineRules rules = spine_record_rules(import, spine_ruled(import, "key", EMBED_NULL));
    const Reddo2dRule *const form = spine_rule_found(rules, "curve");
    return (model->timeline == REDDO2D_TIMELINE_ROTATE) && (form != EMBED_NULL) && (form->kind == REDDO2D_RULE_SHARE);
}

// The degrees that the angle `angle` takes on after the angle `before`, so that the two are the shorter way apart. It
// is the sum of the runtimes of Spine, whose way is from -180 up to 180. A way of more turns than that sum holds takes
// none
static double spine_turn(double before, double angle)
{
    const double turns = (angle - before) / SPINE_ROUND;
    if ((turns >= SPINE_ROUNDS_MOST) || (turns <= -SPINE_ROUNDS_MOST))
    {
        return 0.0;
    }
    // the sum is above 0 and below twice SPINE_ROUNDS_MOST, and the cast cuts its part of a round
    return -((SPINE_ROUNDS_MOST - (double)(int)((SPINE_ROUNDS_MOST + SPINE_ROUND_HALF) - turns)) * SPINE_ROUND);
}

// The keys of the array `array`, each with its next key and with the other values of `model`. The answer is
// REDDO2D_READ, or a refusal
static unsigned int spine_keys_added(SpineImport *import, unsigned int array, const SpineKey *model)
{
    const embed_bool wound = spine_wound(import, model);
    // the seconds of an image of a sequence key are its third value
    const embed_bool images = model->timeline == REDDO2D_TIMELINE_SEQUENCE;
    const Reddo2dRule *const delayed = images ? spine_rule_found(spine_key_rules(import, model), "2") : EMBED_NULL;
    double delay = 0.0;
    double turn = 0.0;
    const unsigned int count = spine_count(import, array);
    unsigned int element = array + 1u;
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < count); at += 1u)
    {
        SpineKey key = *model;
        key.node = element;
        key.next = ((at + 1u) < count) ? import->tokens[element].next : 0u;
        key.turns[0] = turn;
        if (wound && (key.next != 0u))
        {
            double angle[REDDO2D_CURVES] = {0.0};
            double next[REDDO2D_CURVES] = {0.0};
            unsigned int read = 0u;
            answer = spine_channels_read(import, &key, key.node, angle, &read);
            answer = (answer == REDDO2D_READ) ? spine_channels_read(import, &key, key.next, next, &read) : answer;
            // the turn of the key is in its angle, and this sum gives the turn of the next key
            turn = spine_turn(angle[0], next[0]);
        }
        key.turns[1] = turn;
        answer = (answer == REDDO2D_READ)
                     ? spine_number(import, spine_ruled_member(import, element, delayed), EMBED_NULL, &delay)
                     : answer;
        key.delay = delay;
        answer = (answer == REDDO2D_READ) ? spine_key_added(import, &key) : answer;
        element = import->tokens[element].next;
    }
    return answer;
}

// The timeline of the member `member` in the record `record` of the ruleset, as a key with its rule, the count of its
// rows and its timeline. A timeline of REDDO2D_NONE is none
static SpineKey spine_timeline_found(const SpineImport *import, unsigned int record, const char *member)
{
    const Reddo2dRuleRecord *const group = &import->rules->records[record];
    const unsigned int end = group->first_rule + group->rules;
    SpineKey key = {.timeline = REDDO2D_NONE};
    embed_bool open = EMBED_FALSE;
    for (unsigned int at = group->first_rule; at < end; at += 1u)
    {
        const Reddo2dRule *const rule = &import->rules->rules[at];
        if (rule->statement != REDDO2D_RULE_TIMELINE)
        {
            key.rows += open ? 1u : 0u;
            continue;
        }
        open = spine_same(rule->member, member);
        key.rule = open ? at : key.rule;
        for (unsigned int timeline = 0u; open && (timeline < REDDO2D_TIMELINES); timeline += 1u)
        {
            const char *const verb = EMBED_CALL(reddo2d_skeleton.timeline, Reddo2dSkeletonCfg, .timeline = timeline);
            key.timeline = spine_same(verb, rule->key) ? timeline : key.timeline;
        }
    }
    return key;
}

// The timeline of the name at the member `key` in the record `record` of the ruleset into `found`. The answer is
// REDDO2D_READ, a refusal of spine_text, or REDDO2D_UNKNOWN for a timeline that the ruleset does not have
static unsigned int spine_timeline_named(SpineImport *import, unsigned int key, unsigned int record, SpineKey *found)
{
    char name[REDDO2D_CHAIN_BYTES];
    const unsigned int answer = spine_text(import, key, EMBED_NULL, SPINE_NAME, name, REDDO2D_CHAIN_BYTES);
    *found = spine_timeline_found(import, record, name);
    return ((answer == REDDO2D_READ) && (found->timeline == REDDO2D_NONE)) ? REDDO2D_UNKNOWN : answer;
}

// whether the constraints at the places `one` and `other` of the table of the constraints have one name
static embed_bool spine_named_same(const SpineImport *import, unsigned int one, unsigned int other)
{
    const SpineRecord *const table = import->records[SPINE_CONSTRAINTS];
    return (one < import->counts[SPINE_CONSTRAINTS]) && (other < import->counts[SPINE_CONSTRAINTS]) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = table[one].name, .other = table[other].name,
                       .bytes = REDDO2D_CHAIN_BYTES) == 0);
}

// The place of the constraint of the kind `kind` with the name of the constraint `place`, REDDO2D_NONE for none. Two
// constraints of one name lie one after the other, in the order of their kinds
static unsigned int spine_kind_found(const SpineImport *import, unsigned int place, unsigned int kind)
{
    unsigned int first = place;
    while ((first != 0u) && spine_named_same(import, first - 1u, place))
    {
        first -= 1u;
    }
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = first; spine_named_same(import, at, place); at += 1u)
    {
        found = (import->records[SPINE_CONSTRAINTS][at].kind == kind) ? at : found;
    }
    return found;
}

// The keys of the object `group` of the records of `targets`, each an object of its timelines. The record `record` of
// the ruleset gives those timelines. Where it gives one with no name, each record of the group is a list of its keys. A
// group of a constraint holds the constraints of its kind alone. The answer is REDDO2D_READ, or a refusal
static unsigned int spine_records_walked(SpineImport *import, unsigned int group, unsigned int record,
                                         const SpineTargets *targets)
{
    const SpineKey direct = spine_timeline_found(import, record, "");
    unsigned int key = group + 1u;
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < spine_count(import, group)); at += 1u)
    {
        // the empty name is that of all the physics constraints with a global value
        const embed_bool every = (targets->table == SPINE_CONSTRAINTS) &&
                                 (targets->kind == REDDO2D_CONSTRAINT_PHYSICS) &&
                                 (import->tokens[key].start == import->tokens[key].end);
        unsigned int place = REDDO2D_NONE;
        answer = every ? REDDO2D_READ : spine_record_named(import, key, EMBED_NULL, targets->table, &place);
        if (!every && (answer == REDDO2D_READ) && (targets->table == SPINE_CONSTRAINTS))
        {
            place = spine_kind_found(import, place, targets->kind);
            answer = (place != REDDO2D_NONE) ? REDDO2D_READ : REDDO2D_NAME_UNKNOWN;
        }
        const unsigned int timelines = key + 1u;
        if ((answer == REDDO2D_READ) && (direct.timeline != REDDO2D_NONE))
        {
            SpineKey model = direct;
            model.target = place;
            answer = spine_keys_added(import, timelines, &model);
            key = import->tokens[timelines].next;
            continue;
        }
        unsigned int timeline_key = timelines + 1u;
        for (unsigned int named = 0u; (answer == REDDO2D_READ) && (named < spine_count(import, timelines)); named += 1u)
        {
            SpineKey model;
            answer = spine_timeline_named(import, timeline_key, record, &model);
            model.target = place;
            answer = (answer == REDDO2D_READ) ? spine_keys_added(import, timeline_key + 1u, &model) : answer;
            timeline_key = import->tokens[timeline_key + 1u].next;
        }
        key = import->tokens[timelines].next;
    }
    return answer;
}

// The keys of the attachment at the member `key`, with the other values of `model`. The record `record` of the ruleset
// has the timelines of an attachment. Where it gives the deform no name, the attachment is a list of the keys of that
// one. Else it is an object of its timelines. The answer is REDDO2D_READ, or a refusal
static unsigned int spine_attachment_walked(SpineImport *import, unsigned int key, unsigned int record,
                                            const SpineKey *model)
{
    // the deform is the first timeline of its record
    const Reddo2dRule *const rule = &import->rules->rules[import->rules->records[record].first_rule];
    const unsigned int timelines = key + 1u;
    if (rule->member[0] == '\0')
    {
        return spine_keys_added(import, timelines, model);
    }
    unsigned int name = timelines + 1u;
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < spine_count(import, timelines)); at += 1u)
    {
        SpineKey own;
        import->node = name;
        answer = spine_timeline_named(import, name, record, &own);
        own.data = model->data;
        own.target = model->target;
        own.skin = model->skin;
        answer = (answer == REDDO2D_READ) ? spine_keys_added(import, name + 1u, &own) : answer;
        name = import->tokens[name + 1u].next;
    }
    return answer;
}

// The keys of the object `group` of skins, each an object of `slot` records, each an object of attachments. The answer
// is REDDO2D_READ, or a refusal
static unsigned int spine_deforms_walked(SpineImport *import, unsigned int group, unsigned int record)
{
    const Reddo2dRule *const first = &import->rules->rules[import->rules->records[record].first_rule];
    SpineKey model = spine_timeline_found(import, record, first->member);
    unsigned int skin = group + 1u;
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < spine_count(import, group)); at += 1u)
    {
        const unsigned int slots = skin + 1u;
        unsigned int slot = slots + 1u;
        for (unsigned int slot_at = 0u; (answer == REDDO2D_READ) && (slot_at < spine_count(import, slots));
             slot_at += 1u)
        {
            unsigned int place = 0u;
            answer = spine_record_named(import, slot, EMBED_NULL, SPINE_SLOTS, &place);
            const unsigned int meshes = slot + 1u;
            unsigned int mesh = meshes + 1u;
            for (unsigned int mesh_at = 0u; (answer == REDDO2D_READ) && (mesh_at < spine_count(import, meshes));
                 mesh_at += 1u)
            {
                model.data = mesh;
                model.target = place;
                model.skin = skin;
                answer = spine_attachment_walked(import, mesh, record, &model);
                mesh = import->tokens[mesh + 1u].next;
            }
            slot = import->tokens[meshes].next;
        }
        skin = import->tokens[slots].next;
    }
    return answer;
}

// The keys of the draw order of the array `array`, by the record `record` of the ruleset. A key puts a key for each
// `slot` that it moves. A key that moves none puts a key of the first `slot` that moves it by 0. The answer is
// REDDO2D_READ, or a refusal
static unsigned int spine_orders_walked(SpineImport *import, unsigned int array, unsigned int record)
{
    // the record of the draw order has one timeline, and the member of that timeline holds the offsets of a key
    const Reddo2dRule *const rule = &import->rules->rules[import->rules->records[record].first_rule];
    const SpineKey model = spine_timeline_found(import, record, rule->member);
    const Reddo2dRule *const target = spine_rule_found(spine_key_rules(import, &model), "target");
    unsigned int element = array + 1u;
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < spine_count(import, array)); at += 1u)
    {
        const unsigned int offsets = spine_ruled_member(import, element, rule);
        const unsigned int count = spine_count(import, offsets);
        const embed_bool setup = (count == 0u) && (import->counts[SPINE_SLOTS] != 0u);
        SpineKey key = model;
        key.node = element;
        key.target = setup ? import->orders[SPINE_SLOTS][0] : 0u;
        answer = setup ? spine_key_added(import, &key) : answer;
        unsigned int offset = offsets + 1u;
        for (unsigned int offset_at = 0u; (answer == REDDO2D_READ) && (offset_at < count); offset_at += 1u)
        {
            key.data = offset;
            answer = spine_record_named(import, spine_ruled_member(import, offset, target), EMBED_NULL, SPINE_SLOTS,
                                        &key.target);
            answer = (answer == REDDO2D_READ) ? spine_key_added(import, &key) : answer;
            offset = import->tokens[offset].next;
        }
        element = import->tokens[element].next;
    }
    return answer;
}

// The keys of the folders of the draw order of the array `array`, by the record `record` of the ruleset. Each element
// is a folder, with its slots and its keys. The answer is REDDO2D_READ, or a refusal
static unsigned int spine_folders_walked(SpineImport *import, unsigned int array, unsigned int record)
{
    const Reddo2dRule *const rule = &import->rules->rules[import->rules->records[record].first_rule];
    const unsigned int folder = spine_ruled(import, "folder", EMBED_NULL);
    const SpineRules rules = spine_record_rules(import, folder);
    SpineKey key = spine_timeline_found(import, record, rule->member);
    unsigned int element = array + 1u;
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < spine_count(import, array)); at += 1u)
    {
        const unsigned int keys = spine_record_member(import, element, folder);
        key.data = spine_key_member(import, element, rules, "slots");
        unsigned int each = keys + 1u;
        // a folder with no `slot` moves nothing, and the format has no key for it
        for (unsigned int key_at = 0u;
             (answer == REDDO2D_READ) && (spine_count(import, key.data) != 0u) && (key_at < spine_count(import, keys));
             key_at += 1u)
        {
            key.node = each;
            answer = spine_key_added(import, &key);
            each = import->tokens[each].next;
        }
        element = import->tokens[element].next;
    }
    return answer;
}

// The keys of the group `group` of timelines, by the record `record` of the ruleset. The answer is REDDO2D_READ, or a
// refusal
static unsigned int spine_group_walked(SpineImport *import, unsigned int group, unsigned int record)
{
    const char *const type = import->rules->records[record].type;
    if (spine_same(type, "attachment"))
    {
        return spine_deforms_walked(import, group, record);
    }
    if (spine_same(type, "draworder"))
    {
        return spine_orders_walked(import, group, record);
    }
    if (spine_same(type, "folder"))
    {
        return spine_folders_walked(import, group, record);
    }
    if (spine_same(type, "event"))
    {
        const SpineKey model = spine_timeline_found(import, record, "");
        return spine_keys_added(import, group, &model);
    }
    for (unsigned int at = 0u; at < SPINE_ROWS(s_targets); at += 1u)
    {
        if (spine_same(type, s_targets[at].type))
        {
            return spine_records_walked(import, group, record, &s_targets[at]);
        }
    }
    return REDDO2D_UNKNOWN;
}

// The keys of the animation `node` put in the table of keys, in the order of the groups of the ruleset. The answer is
// REDDO2D_READ, or a refusal
static unsigned int spine_animation_walked(SpineImport *import, unsigned int node)
{
    import->keys_count = 0u;
    unsigned int answer =
        spine_refused(import, node, spine_record_rules(import, spine_ruled(import, "animation", EMBED_NULL)));
    for (unsigned int record = 0u; (answer == REDDO2D_READ) && (record < import->rules->records_count); record += 1u)
    {
        const unsigned int group = spine_same(import->rules->records[record].name, "timelines")
                                       ? spine_record_member(import, node, record)
                                       : 0u;
        answer = (group != 0u) ? spine_group_walked(import, group, record) : REDDO2D_READ;
    }
    return answer;
}

unsigned int spine_keys_counted(SpineImport *import, unsigned int *most_keys)
{
    const unsigned int animations = spine_record_member(import, 0u, spine_ruled(import, "animation", EMBED_NULL));
    unsigned int key = animations + 1u;
    unsigned int answer = REDDO2D_READ;
    *most_keys = 0u;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < spine_count(import, animations)); at += 1u)
    {
        answer = spine_animation_walked(import, key + 1u);
        *most_keys = (import->keys_count > *most_keys) ? import->keys_count : *most_keys;
        key = import->tokens[key + 1u].next;
    }
    return answer;
}

// the order of two keys by their times, then by their places in the walk
static int spine_key_order(const void *left, const void *right)
{
    const SpineKey *const left_key = (const SpineKey *)left;
    const SpineKey *const right_key = (const SpineKey *)right;
    if (left_key->time != right_key->time)
    {
        return (left_key->time < right_key->time) ? -1 : 1;
    }
    return (left_key->walk < right_key->walk) ? -1 : ((left_key->walk > right_key->walk) ? 1 : 0);
}

// The channels of the color at the node `node`, of `digits` hex digits, from 0 to 1 into `values`. The answer is
// REDDO2D_READ, a refusal of spine_text, or REDDO2D_NUMBER for a color that does not read
static unsigned int spine_color_read(SpineImport *import, unsigned int node, unsigned int digits, double *values)
{
    char text[REDDO2D_CHAIN_BYTES];
    const unsigned int answer = spine_text(import, node, EMBED_NULL, SPINE_NAME, text, REDDO2D_CHAIN_BYTES);
    const char *end = EMBED_NULL;
    const embed_word color = EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = text, .end = &end, .base = 16u);
    if ((answer == REDDO2D_READ) && ((end != (text + digits)) || (text[digits] != '\0')))
    {
        return REDDO2D_NUMBER;
    }
    for (unsigned int channel = 0u; channel < (digits / 2u); channel += 1u)
    {
        // a channel is one byte of the color
        values[channel] = (double)((color >> (4u * (digits - 2u - (2u * channel)))) & 0xffu) / 255.0;
    }
    return answer;
}

// The place among the `count` rows `rows` of the row whose member the row `rule` takes its default from, `count` for
// none
static unsigned int spine_from_found(SpineRules rules, unsigned int count, const Reddo2dRule *rule)
{
    unsigned int found = count;
    for (unsigned int at = 0u; (rule->from[0] != '\0') && (at < count); at += 1u)
    {
        found = spine_same(rules.rows[at].member, rule->from) ? at : found;
    }
    return found;
}

// The values of the curves of the key `key` at the node `node` into `values`, in the units of Spine, and their count
// into `count`. Each number is one value, and each color is a value for each of its channels. The answer is
// REDDO2D_READ, or a refusal of a read
static unsigned int spine_channels_read(SpineImport *import, const SpineKey *key, unsigned int node, double *values,
                                        unsigned int *count)
{
    const SpineRules rules = spine_key_rules(import, key);
    const unsigned int curves = import->rules->rules[key->rule].curves;
    unsigned int answer = REDDO2D_READ;
    *count = 0u;
    if (key->timeline == REDDO2D_TIMELINE_DEFORM)
    {
        // the curve of a deform goes from 0 at its key
        values[0] = 0.0;
        *count = 1u;
        return REDDO2D_READ;
    }
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < rules.count) && (*count < curves); at += 1u)
    {
        const Reddo2dRule *const rule = &rules.rows[at];
        const unsigned int found = spine_ruled_member(import, node, rule);
        const embed_bool colored = (rule->kind == REDDO2D_RULE_COLOR) || (rule->kind == REDDO2D_RULE_DARK);
        const unsigned int channels = colored ? ((rule->kind == REDDO2D_RULE_COLOR) ? 4u : 3u) : 1u;
        if ((*count + channels) > REDDO2D_CURVES)
        {
            return REDDO2D_RANGE;
        }
        if (colored)
        {
            answer = spine_color_read(import, found, 2u * channels, values + *count);
        }
        else
        {
            // the rows of a timeline of numbers go in the order of its curves, and so the place of a row is its value
            const unsigned int from = spine_from_found(rules, at, rule);
            values[*count] = (from < at) ? values[from] : rule->fallback;
            answer = spine_number(import, found, EMBED_NULL, &values[*count]);
        }
        *count += channels;
    }
    values[0] += (key->timeline == REDDO2D_TIMELINE_ROTATE) ? key->turns[(node == key->next) ? 1u : 0u] : 0.0;
    const embed_bool mixed = (key->timeline == REDDO2D_TIMELINE_MIX) && (key->target != REDDO2D_NONE) &&
                             (import->records[SPINE_CONSTRAINTS][key->target].kind == REDDO2D_CONSTRAINT_TRANSFORM);
    // A mix of y takes the mix of x as the key gives it, and so the mask comes after each read. A mix of a property
    // that the map of a transform leaves out is 0
    for (unsigned int at = 0u; mixed && (at < *count); at += 1u)
    {
        const unsigned int mapped = import->records[SPINE_CONSTRAINTS][key->target].mapped;
        values[at] = (((mapped >> at) & 1u) != 0u) ? values[at] : 0.0;
    }
    return answer;
}

// The number `value` of the curve `channel` of the key `key` put on the line, its sign changed where the row of that
// value changes it. The channels of a color change none
static void spine_channel_put(SpineImport *import, const SpineKey *key, unsigned int channel, double value)
{
    const SpineRules rules = spine_key_rules(import, key);
    const embed_bool negated = (channel < rules.count) && (rules.rows[channel].kind == REDDO2D_RULE_NUMBER) &&
                               (rules.rows[channel].negate == REDDO2D_RULE_NEGATED);
    spine_number_put(import->out, negated ? -value : value);
}

// The handles of a curve of the form `share` as parts of the step into `parts`. The curve is a list of 4 numbers, or
// the first of them with the members of the rows of the places 1 to 3 among `rules`. The answer is REDDO2D_READ, or a
// refusal
static unsigned int spine_parts_read(SpineImport *import, unsigned int node, SpineRules rules, unsigned int curve,
                                     double *parts)
{
    static const char *const s_places[3] = {"1", "2", "3"};
    unsigned int answer = REDDO2D_READ;
    if (import->tokens[curve].type == CFG_JSON_NUMBER)
    {
        answer = spine_number(import, curve, EMBED_NULL, &parts[0]);
        for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < SPINE_ROWS(s_places)); at += 1u)
        {
            const Reddo2dRule *const rule = spine_rule_found(rules, s_places[at]);
            parts[at + 1u] = (rule != EMBED_NULL) ? rule->fallback : parts[at + 1u];
            answer = spine_number(import, spine_ruled_member(import, node, rule), EMBED_NULL, &parts[at + 1u]);
        }
        return answer;
    }
    unsigned int element = curve + 1u;
    answer = (spine_count(import, curve) < 4u) ? REDDO2D_RANGE : REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < 4u); at += 1u)
    {
        answer = spine_number(import, element, EMBED_NULL, &parts[at]);
        element = import->tokens[element].next;
    }
    return answer;
}

// The curve of its own of the key `key` put on the line: the curve of Spine to the next key of its timeline. A last key
// and a key with no curve put none. The answer is REDDO2D_READ, or a refusal of a read
static unsigned int spine_curve_put(SpineImport *import, const SpineKey *key)
{
    const SpineRules rules = spine_record_rules(import, spine_ruled(import, "key", EMBED_NULL));
    const Reddo2dRule *const form = spine_rule_found(rules, "curve");
    const unsigned int curve = (key->next == 0u) ? 0u : spine_ruled_member(import, key->node, form);
    double from[REDDO2D_CURVES] = {0.0};
    double to[REDDO2D_CURVES] = {0.0};
    unsigned int count = 0u;
    unsigned int answer = (curve == 0u) ? REDDO2D_READ : spine_channels_read(import, key, key->node, from, &count);
    import->node = (curve != 0u) ? curve : import->node;
    // a timeline with no curve, such as the timeline of an attachment, takes none of its own
    if ((answer != REDDO2D_READ) || (count == 0u) || (import->tokens[curve].type == CFG_JSON_STRING))
    {
        mmgr_line_put(import->out, ((count != 0u) && (answer == REDDO2D_READ)) ? " curve stepped" : "");
        return answer;
    }
    answer = spine_channels_read(import, key, key->next, to, &count);
    to[0] = (key->timeline == REDDO2D_TIMELINE_DEFORM) ? 1.0 : to[0];
    double times[2] = {key->time, 0.0};
    answer = (answer == REDDO2D_READ) ? spine_time_read(import, key->next, &times[1]) : answer;
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    mmgr_line_put(import->out, " curve bezier");
    if (form->kind == REDDO2D_RULE_ABSOLUTE)
    {
        answer = (spine_count(import, curve) < (4u * count)) ? REDDO2D_RANGE : REDDO2D_READ;
        unsigned int element = curve + 1u;
        for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < (4u * count)); at += 1u)
        {
            double handle = 0.0;
            answer = spine_number(import, element, EMBED_NULL, &handle);
            // each second number of a handle is a value of its curve, and the first is a time
            if ((at % 2u) == 0u)
            {
                spine_number_put(import->out, handle);
            }
            else
            {
                spine_channel_put(import, key, at / 4u, handle);
            }
            element = import->tokens[element].next;
        }
        return answer;
    }
    double parts[4] = {0.0, 0.0, 1.0, 1.0};
    answer = spine_parts_read(import, key->node, rules, curve, parts);
    for (unsigned int channel = 0u; (answer == REDDO2D_READ) && (channel < count); channel += 1u)
    {
        for (unsigned int handle = 0u; handle < 2u; handle += 1u)
        {
            spine_number_put(import->out, times[0] + (parts[2u * handle] * (times[1] - times[0])));
            spine_channel_put(import, key, channel,
                              from[channel] + (parts[(2u * handle) + 1u] * (to[channel] - from[channel])));
        }
    }
    return answer;
}

// The words of the key `key` of an attachment that a sequence key and a deform key share: the attachment and its skin.
// The answer is REDDO2D_READ, or a refusal
static unsigned int spine_attached_put(SpineImport *import, const SpineKey *key)
{
    char text[REDDO2D_CHAIN_BYTES];
    unsigned int answer = spine_text(import, key->data, EMBED_NULL, SPINE_NAME, text, REDDO2D_CHAIN_BYTES);
    spine_word_put(import->out, text);
    answer = (answer == REDDO2D_READ) ? spine_text(import, key->skin, EMBED_NULL, SPINE_NAME, text, REDDO2D_CHAIN_BYTES)
                                      : answer;
    // a key with no skin takes the skin `default`
    if (!spine_same(text, "default"))
    {
        mmgr_line_put(import->out, " skin");
        spine_word_put(import->out, text);
    }
    return answer;
}

// The words of the sequence key `key` in its brackets, after its attachment. They are its mode, the place of its image
// and the seconds of each image. The answer is REDDO2D_READ, or a refusal
static unsigned int spine_sequence_put(SpineImport *import, const SpineKey *key)
{
    const SpineRules rules = spine_key_rules(import, key);
    const Reddo2dRule *const mode = spine_rule_found(rules, "0");
    char text[REDDO2D_CHAIN_BYTES];
    double index = 0.0;
    unsigned int answer = spine_attached_put(import, key);
    answer = (answer == REDDO2D_READ) ? spine_text(import, spine_ruled_member(import, key->node, mode), EMBED_NULL,
                                                   SPINE_NAME, text, REDDO2D_CHAIN_BYTES)
                                      : answer;
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    spine_word_put(import->out, ((text[0] == '\0') && (mode != EMBED_NULL)) ? mode->fallback_word : text);
    answer = spine_number(import, spine_key_member(import, key->node, rules, "1"), EMBED_NULL, &index);
    if ((index != 0.0) || (key->delay != 0.0))
    {
        spine_number_put(import->out, index);
    }
    if (key->delay != 0.0)
    {
        spine_number_put(import->out, key->delay);
    }
    return answer;
}

// The words of the deform key `key` in its brackets, after its attachment: its offset. The answer is REDDO2D_READ, or a
// refusal
static unsigned int spine_deform_put(SpineImport *import, const SpineKey *key)
{
    double offset = 0.0;
    unsigned int answer = spine_attached_put(import, key);
    const unsigned int found = spine_key_member(import, key->node, spine_key_rules(import, key), "0");
    answer = (answer == REDDO2D_READ) ? spine_number(import, found, EMBED_NULL, &offset) : answer;
    mmgr_line_put(import->out, (offset != 0.0) ? " offset" : "");
    if (offset != 0.0)
    {
        spine_number_put(import->out, offset);
    }
    return answer;
}

// The words of the key `key` in its brackets, one for each row of its timeline in the order of the rows. The answer is
// REDDO2D_READ, or a refusal
static unsigned int spine_words_put(SpineImport *import, const SpineKey *key)
{
    const SpineRules rules = spine_key_rules(import, key);
    if (key->timeline == REDDO2D_TIMELINE_DEFORM)
    {
        return spine_deform_put(import, key);
    }
    if (key->timeline == REDDO2D_TIMELINE_SEQUENCE)
    {
        return spine_sequence_put(import, key);
    }
    if (key->timeline == REDDO2D_TIMELINE_DRAWORDER)
    {
        double offset = 0.0;
        const unsigned int found = (key->data != 0u) ? spine_key_member(import, key->data, rules, "0") : 0u;
        const unsigned int moved = spine_number(import, found, EMBED_NULL, &offset);
        spine_number_put(import->out, offset);
        return moved;
    }
    double values[REDDO2D_CURVES] = {0.0};
    unsigned int count = 0u;
    const embed_bool numbered = (rules.count != 0u) && (rules.rows[0].kind == REDDO2D_RULE_NUMBER);
    unsigned int answer = numbered ? spine_channels_read(import, key, key->node, values, &count) : REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < rules.count); at += 1u)
    {
        const Reddo2dRule *const rule = &rules.rows[at];
        const unsigned int found = spine_ruled_member(import, key->node, rule);
        char text[REDDO2D_CHAIN_BYTES];
        embed_bool truth = rule->fallback != 0.0;
        switch (rule->kind)
        {
        case REDDO2D_RULE_NUMBER:
            spine_channel_put(import, key, at, values[at]);
            break;
        case REDDO2D_RULE_TRUTH:
            answer = spine_truth(import, found, EMBED_NULL, &truth);
            spine_word_put(import->out, (truth != (rule->negate == REDDO2D_RULE_NEGATED)) ? "true" : "false");
            break;
        default:
            answer = spine_text(import, found, EMBED_NULL, SPINE_NAME, text, REDDO2D_CHAIN_BYTES);
            spine_word_put(import->out, (text[0] != '\0') ? text : rule->fallback_word);
            break;
        }
    }
    return answer;
}

// The lines of `vertices` of a deform key: the offsets of Spine from its `offset`, each y with its sign changed. The
// answer is REDDO2D_READ, or a refusal
static unsigned int spine_offsets_put(SpineImport *import, const SpineKey *key)
{
    double offset = 0.0;
    const SpineRules rules = spine_key_rules(import, key);
    const Reddo2dRule *const list = spine_rule_found(rules, "vertices");
    const unsigned int vertices = spine_ruled_member(import, key->node, list);
    unsigned int answer = spine_number(import, spine_key_member(import, key->node, rules, "0"), EMBED_NULL, &offset);
    import->node = key->node;
    // The reader of the format refuses an offset past REDDO2D_FILE_BYTES, and so the import refuses it too. The bound
    // comes first, and so each cast to unsigned int holds the offset
    if ((answer == REDDO2D_READ) &&
        ((offset < 0.0) || (offset > (double)REDDO2D_FILE_BYTES) || (offset != (double)(unsigned int)offset)))
    {
        return REDDO2D_RANGE;
    }
    // the offset is whole and from 0 to REDDO2D_FILE_BYTES where the answer is REDDO2D_READ
    const unsigned int flip = ((((unsigned int)offset) & 1u) == 0u) ? 1u : 0u;
    return (answer == REDDO2D_READ) ? spine_list_put(import, "vertices", vertices, 0u, spine_count(import, vertices),
                                                     flip, (list != EMBED_NULL) ? list->scale : 1.0)
                                    : answer;
}

// The key `key` of a folder of the draw order on a line of its own, as each `slot` of the folder in its order. Spine
// gives the slots in the order of the setup pose, and the moves of some of them. The answer is REDDO2D_READ, a refusal
// of a read, REDDO2D_TWICE for more slots than the skeleton has, or REDDO2D_NAME_UNKNOWN for a move of another `slot`
static unsigned int spine_folder_put(SpineImport *import, const SpineKey *key)
{
    const Reddo2dRule *const offsets = &import->rules->rules[key->rule];
    const SpineRules rules = spine_key_rules(import, key);
    const unsigned int count = spine_count(import, key->data);
    unsigned int slots[REDDO2D_SLOTS];
    unsigned int order[REDDO2D_SLOTS];
    long long places[REDDO2D_SLOTS];
    unsigned int element = key->data + 1u;
    unsigned int answer = (count > REDDO2D_SLOTS) ? REDDO2D_TWICE : REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < count); at += 1u)
    {
        answer = spine_record_named(import, element, EMBED_NULL, SPINE_SLOTS, &slots[at]);
        places[at] = DRAW_ORDER_UNMOVED;
        element = import->tokens[element].next;
    }
    const unsigned int moves = spine_ruled_member(import, key->node, offsets);
    element = moves + 1u;
    for (unsigned int move = 0u; (answer == REDDO2D_READ) && (move < spine_count(import, moves)); move += 1u)
    {
        unsigned int slot = 0u;
        double offset = 0.0;
        answer = spine_record_named(import, spine_key_member(import, element, rules, "target"), EMBED_NULL, SPINE_SLOTS,
                                    &slot);
        answer = (answer == REDDO2D_READ)
                     ? spine_number(import, spine_key_member(import, element, rules, "0"), EMBED_NULL, &offset)
                     : answer;
        unsigned int own = 0u;
        while ((answer == REDDO2D_READ) && (own < count) && (slots[own] != slot))
        {
            own += 1u;
        }
        import->node = element;
        answer = ((answer == REDDO2D_READ) && (own == count)) ? REDDO2D_NAME_UNKNOWN : answer;
        // the bound comes first, and thus the cast holds the offset
        answer = ((answer == REDDO2D_READ) && ((offset < -(double)REDDO2D_SLOTS) || (offset > (double)REDDO2D_SLOTS)))
                     ? REDDO2D_RANGE
                     : answer;
        if (answer == REDDO2D_READ)
        {
            places[own] = (long long)own + (long long)offset;
        }
        element = import->tokens[element].next;
    }
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    draw_order_made(places, count, order);
    mmgr_line_put(import->out, "draworder");
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        spine_word_put(import->out, import->records[SPINE_SLOTS][slots[order[at]]].chain);
    }
    mmgr_line_ch(import->out, '\n');
    return REDDO2D_READ;
}

// The key `key` on a line of its own. The answer is REDDO2D_READ, or a refusal
static unsigned int spine_key_put(SpineImport *import, const SpineKey *key)
{
    static const char *const s_event_own[] = {"target"};
    const SpineRules rules = spine_key_rules(import, key);
    import->node = key->node;
    if (key->timeline == REDDO2D_TIMELINE_FOLDER)
    {
        return spine_folder_put(import, key);
    }
    if (key->timeline == REDDO2D_TIMELINE_EVENT)
    {
        char name[REDDO2D_CHAIN_BYTES];
        unsigned int answer = spine_text(import, spine_key_member(import, key->node, rules, "target"), EMBED_NULL,
                                         SPINE_NAME, name, REDDO2D_CHAIN_BYTES);
        mmgr_line_put(import->out, "event");
        spine_word_put(import->out, name);
        answer = (answer == REDDO2D_READ)
                     ? spine_rules_put(import, key->node, rules, s_event_own, SPINE_ROWS(s_event_own))
                     : answer;
        mmgr_line_ch(import->out, '\n');
        return answer;
    }
    const unsigned int table = (key->timeline < REDDO2D_TIMELINE_ATTACHMENT) ? SPINE_BONES
                               : ((key->timeline >= REDDO2D_TIMELINE_MIX) && (key->timeline <= REDDO2D_TIMELINE_TIME))
                                   ? SPINE_CONSTRAINTS
                                   : SPINE_SLOTS;
    const embed_bool constrained = table == SPINE_CONSTRAINTS;
    const embed_bool every = constrained && (key->target == REDDO2D_NONE);
    const SpineRecord *const record = every ? EMBED_NULL : &import->records[table][key->target];
    // a key gives the kind of its constraint where another kind has the name too
    const embed_bool shared = constrained && !every &&
                              (((key->target != 0u) && spine_named_same(import, key->target - 1u, key->target)) ||
                               spine_named_same(import, key->target + 1u, key->target));
    if (every)
    {
        mmgr_line_put(import->out, spine_kind_words[REDDO2D_CONSTRAINT_PHYSICS]);
        mmgr_line_ch(import->out, ' ');
    }
    else
    {
        mmgr_line_put(import->out, shared ? spine_kind_words[record->kind] : "");
        mmgr_line_put(import->out, shared ? " " : "");
        statement_name_put(import->out, constrained ? record->name : record->chain);
        mmgr_line_ch(import->out, '.');
    }
    mmgr_line_put(import->out, EMBED_CALL(reddo2d_skeleton.timeline, Reddo2dSkeletonCfg, .timeline = key->timeline));
    const embed_bool bare = (key->timeline == REDDO2D_TIMELINE_RESET) ||
                            ((key->timeline == REDDO2D_TIMELINE_ATTACHMENT) &&
                             (import->tokens[spine_key_member(import, key->node, rules, "0")].type != CFG_JSON_STRING));
    // each word in the brackets puts a space before it, and the first word follows the bracket
    char words[(2u * REDDO2D_CHAIN_BYTES) + 256u];
    VerbaLinea line = mmgr_line_over(words, EMBED_SIZEOF(words));
    VerbaLinea *const out = import->out;
    import->out = &line;
    unsigned int answer = bare ? REDDO2D_READ : spine_words_put(import, key);
    import->out = out;
    (void)mmgr_line_finish(&line);
    mmgr_line_put(out, bare ? "" : "(");
    mmgr_line_put(out, (words[0] == ' ') ? (words + 1) : words);
    mmgr_line_put(out, bare ? "" : ")");
    answer = (answer == REDDO2D_READ) ? spine_curve_put(import, key) : answer;
    mmgr_line_ch(import->out, '\n');
    return ((answer == REDDO2D_READ) && (key->timeline == REDDO2D_TIMELINE_DEFORM)) ? spine_offsets_put(import, key)
                                                                                    : answer;
}

// The animation of the name at the member `key`: its keys sorted by time, each time with its `time`. The answer is
// REDDO2D_READ, or a refusal
static unsigned int spine_animation_written(SpineImport *import, unsigned int key)
{
    char name[REDDO2D_CHAIN_BYTES];
    unsigned int answer = spine_text(import, key, EMBED_NULL, SPINE_NAME, name, REDDO2D_CHAIN_BYTES);
    answer = (answer == REDDO2D_READ) ? spine_animation_walked(import, key + 1u) : answer;
    const unsigned int second_place =
        (answer == REDDO2D_READ)
            ? statement_sorted(import->keys, import->keys_count, EMBED_SIZEOF(SpineKey), spine_key_order, import->owner)
            : 0u;
    answer = (second_place == REDDO2D_NONE) ? REDDO2D_NO_CELL : answer;
    mmgr_line_put(import->out, "animation");
    spine_word_put(import->out, name);
    mmgr_line_ch(import->out, '\n');
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < import->keys_count); at += 1u)
    {
        const SpineKey *const sorted_key = &import->keys[at];
        if ((at == 0u) || (sorted_key->time != import->keys[at - 1u].time))
        {
            mmgr_line_put(import->out, "time");
            spine_number_put(import->out, sorted_key->time);
            mmgr_line_ch(import->out, '\n');
        }
        answer = spine_key_put(import, sorted_key);
    }
    mmgr_line_put(import->out, "end\n");
    return answer;
}

unsigned int spine_animations_written(SpineImport *import)
{
    const unsigned int animations = spine_record_member(import, 0u, spine_ruled(import, "animation", EMBED_NULL));
    unsigned int key = animations + 1u;
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < spine_count(import, animations)); at += 1u)
    {
        answer = spine_animation_written(import, key);
        key = import->tokens[key + 1u].next;
    }
    return answer;
}

void spine_animations_members(SpineImport *import)
{
    static const char *const s_timelines[] = {"timelines"};
    const unsigned int record = spine_ruled(import, "animation", EMBED_NULL);
    const unsigned int group = spine_ruled(import, "timelines", "event");
    SpineMembers animation = {spine_record_rules(import, record), {EMBED_NULL}, 0u};
    spine_members_gathered(import, s_timelines, SPINE_ROWS(s_timelines), &animation);
    SpineMembers event = {{EMBED_NULL, 0u}, {EMBED_NULL}, 0u};
    if (group != REDDO2D_NONE)
    {
        const SpineKey key = spine_timeline_found(import, group, "");
        event.rules = spine_key_rules(import, &key);
    }
    const SpineRules keys = spine_record_rules(import, spine_ruled(import, "key", EMBED_NULL));
    const Reddo2dRule *const time = spine_rule_found(keys, "time");
    event.more[0] = (time != EMBED_NULL) ? time->member : EMBED_NULL;
    event.more_count = (time != EMBED_NULL) ? 1u : 0u;
    const unsigned int animations = spine_record_member(import, 0u, record);
    unsigned int key = animations + 1u;
    for (unsigned int at = 0u; at < spine_count(import, animations); at += 1u)
    {
        spine_members_walked(import, SPINE_MEMBERS_ANIMATION, key + 1u, &animation);
        const unsigned int events = spine_record_member(import, key + 1u, group);
        unsigned int element = events + 1u;
        for (unsigned int event_at = 0u; event_at < spine_count(import, events); event_at += 1u)
        {
            spine_members_walked(import, SPINE_MEMBERS_EVENT_KEY, element, &event);
            element = import->tokens[element].next;
        }
        key = import->tokens[key + 1u].next;
    }
}
