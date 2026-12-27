// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine_pack_key.c: the timelines of an animation in the binary of Spine. Each group of timelines has a record `bytes`
// in the ruleset. The fields before its first `keys` are the names above a timeline: a bone, or a skin, a `slot` and an
// attachment. The rules after a `keys` are the bytes of each key of that timeline.
//
// A group with no such name is one list of keys, as the draw order and the events are. A group whose timeline has no
// member has one timeline for each name, as an ik has
#include "memoria_operor/memoria_operor.h"
#include "spine_pack_internal.h"

// A group of timelines: the rules of the names above a timeline, and the rules from the first `keys` on. `rows` is the
// place of the group in the rows of the JSON. `direct` is whether its timeline has no member
typedef struct
{
    SpineRules heads;
    SpineRules keys;
    unsigned int rows;
    embed_bool direct;
} SpinePackGroup;

// the group of the record `record` of the ruleset, whose name is `timelines`
static SpinePackGroup pack_group_found(const SpinePack *pack, unsigned int record)
{
    const char *const type = pack->json.rules->records[record].type;
    const SpineRules rules = spine_pack_rules(pack, spine_pack_record(pack, "timelines", type));
    SpinePackGroup group = {{rules.rows, 0u}, {EMBED_NULL, 0u}, record, EMBED_FALSE};
    while ((group.heads.count < rules.count) && (rules.rows[group.heads.count].statement != REDDO2D_RULE_KEYS))
    {
        group.heads.count += 1u;
    }
    if (group.heads.count < rules.count)
    {
        group.keys.rows = &rules.rows[group.heads.count];
        group.keys.count = rules.count - group.heads.count;
        group.direct = group.keys.rows[0].member[0] == '\0';
    }
    return group;
}

// The count of the timelines of `node`, which lies `level` names above a timeline of the group `group`
static unsigned int pack_group_counted(const SpinePack *pack, const SpinePackGroup *group, unsigned int node,
                                       unsigned int level)
{
    if (group->heads.count == 0u)
    {
        return (spine_count(&pack->json, node) != 0u) ? 1u : 0u;
    }
    if (level == 0u)
    {
        return group->direct ? 1u : spine_count(&pack->json, node);
    }
    unsigned int count = 0u;
    unsigned int key = node + 1u;
    // the levels are the names above a timeline, and the ruleset gives 3 at most
    for (unsigned int at = 0u; at < spine_count(&pack->json, node); at += 1u)
    {
        count += pack_group_counted(pack, group, key + 1u, level - 1u);
        key = pack->json.tokens[key + 1u].next;
    }
    return count;
}

unsigned int spine_pack_timelines_counted(const SpinePack *pack, unsigned int node)
{
    unsigned int count = 0u;
    for (unsigned int record = 0u; record < pack->json.rules->records_count; record += 1u)
    {
        if (spine_same(pack->json.rules->records[record].type, "folder"))
        {
            // each folder of the draw order is a timeline
            const embed_bool rows = spine_same(pack->json.rules->records[record].name, "timelines");
            count += rows ? spine_count(&pack->json, spine_record_member(&pack->json, node, record)) : 0u;
        }
        else if (spine_same(pack->json.rules->records[record].name, "timelines"))
        {
            const SpinePackGroup group = pack_group_found(pack, record);
            count +=
                pack_group_counted(pack, &group, spine_record_member(&pack->json, node, record), group.heads.count);
        }
    }
    return count;
}

// The rows of the JSON of the timeline of the member at the node `name` in the group `group`, after the rule of that
// timeline. Its curves go into `curves`. A node of 0 takes the first timeline of the group
static SpineRules pack_rows_found(const SpinePack *pack, const SpinePackGroup *group, unsigned int name,
                                  unsigned int *curves)
{
    const Reddo2dRuleRecord *const record = &pack->json.rules->records[group->rows];
    SpineRules rows = {EMBED_NULL, 0u};
    embed_bool open = EMBED_FALSE;
    *curves = 0u;
    for (unsigned int at = 0u; at < record->rules; at += 1u)
    {
        const Reddo2dRule *const rule = &pack->json.rules->rules[record->first_rule + at];
        if (rule->statement != REDDO2D_RULE_TIMELINE)
        {
            rows.count += open ? 1u : 0u;
            continue;
        }
        open = (rows.rows == EMBED_NULL) &&
               ((name == 0u) || cfg_json_names(pack->json.text, &pack->json.tokens[name], rule->member));
        rows.rows = open ? (rule + 1) : rows.rows;
        *curves = open ? rule->curves : *curves;
    }
    return rows;
}

// The rules of the bytes of the timeline of the member at the node `name` in the group `group`, with its `keys` first.
// A node of 0 takes the first timeline. The answer has no rule where the group has no such timeline
static SpineRules pack_keys_found(const SpinePack *pack, const SpinePackGroup *group, unsigned int name)
{
    SpineRules found = {EMBED_NULL, 0u};
    embed_bool open = EMBED_FALSE;
    for (unsigned int at = 0u; at < group->keys.count; at += 1u)
    {
        const Reddo2dRule *const rule = &group->keys.rows[at];
        if (rule->statement == REDDO2D_RULE_KEYS)
        {
            open = (found.rows == EMBED_NULL) &&
                   ((name == 0u) || cfg_json_names(pack->json.text, &pack->json.tokens[name], rule->member));
            found.rows = open ? rule : found.rows;
        }
        found.count += open ? 1u : 0u;
    }
    return found;
}

// The keys of the array `array` of the timeline of the member at the node `name` in the group `group`. The type of the
// timeline goes first where it has a member. The count of its keys comes next, and then the count of its curves where
// it has any. The draw order and the events have neither
static void pack_timeline(SpinePack *pack, const SpinePackGroup *group, unsigned int name, unsigned int array)
{
    unsigned int curves = 0u;
    const SpineRules rows = pack_rows_found(pack, group, name, &curves);
    const SpineRules rules = pack_keys_found(pack, group, name);
    const unsigned int count = spine_count(&pack->json, array);
    const embed_bool headed = group->heads.count != 0u;
    spine_pack_refused(pack, rules.count == 0u, REDDO2D_UNKNOWN);
    // a timeline of the file has a key at least
    spine_pack_refused(pack, headed && (count == 0u), REDDO2D_RANGE);
    if (pack->answer != REDDO2D_READ)
    {
        return;
    }
    if (headed && !group->direct)
    {
        spine_pack_byte(pack, rules.rows[0].bits);
    }
    spine_pack_varint(pack, count);
    unsigned int handles = 0u;
    unsigned int element = array + 1u;
    for (unsigned int at = 0u; (curves != 0u) && ((at + 1u) < count); at += 1u)
    {
        handles += (spine_pack_curve(pack, element) == 2u) ? curves : 0u;
        element = pack->json.tokens[element].next;
    }
    if (curves != 0u)
    {
        spine_pack_varint(pack, handles);
    }
    const SpineRules fields = {rules.rows + 1, rules.count - 1u};
    SpinePackItem item;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &item, .val = 0u, .bytes = EMBED_SIZEOF(item));
    item.rows = rows;
    item.keyed = EMBED_TRUE;
    item.curves = curves;
    element = array + 1u;
    for (unsigned int at = 0u; (pack->answer == REDDO2D_READ) && (at < count); at += 1u)
    {
        item.node = element;
        item.first = at == 0u;
        item.base = 0u;
        spine_pack_fields(pack, fields, &item);
        item.past = element;
        element = pack->json.tokens[element].next;
    }
}

// the bytes of the name at the node `name` by the head `level` of the group `group`
static void pack_head(SpinePack *pack, const SpinePackGroup *group, unsigned int level, unsigned int name)
{
    const SpineRules head = {&group->heads.rows[level], 1u};
    SpinePackItem item;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &item, .val = 0u, .bytes = EMBED_SIZEOF(item));
    item.name = name;
    pack->flags = 0u;
    spine_pack_fields(pack, head, &item);
}

// The timelines of the object `node`, the value of the name at the node `name` by the last head of the group `group`.
// Where that head is `apart`, each timeline has the name on its own. Else the name goes out once, with the count of its
// timelines after it
static void pack_timelines(SpinePack *pack, const SpinePackGroup *group, unsigned int name, unsigned int node)
{
    const unsigned int last = group->heads.count - 1u;
    const embed_bool apart = group->heads.rows[last].apart != 0u;
    const unsigned int count = spine_count(&pack->json, node);
    if (!apart)
    {
        pack_head(pack, group, last, name);
    }
    if (group->direct)
    {
        pack_timeline(pack, group, 0u, node);
        return;
    }
    if (!apart)
    {
        spine_pack_varint(pack, count);
    }
    unsigned int key = node + 1u;
    for (unsigned int at = 0u; (pack->answer == REDDO2D_READ) && (at < count); at += 1u)
    {
        if (apart)
        {
            pack_head(pack, group, last, name);
        }
        pack_timeline(pack, group, key, key + 1u);
        key = pack->json.tokens[key + 1u].next;
    }
}

// The bytes of the object `node` of the group `group`, whose members are the names of the head `level`
static void pack_level(SpinePack *pack, const SpinePackGroup *group, unsigned int node, unsigned int level)
{
    const embed_bool last = (level + 1u) == group->heads.count;
    const embed_bool apart = group->heads.rows[level].apart != 0u;
    const unsigned int count = spine_count(&pack->json, node);
    spine_pack_varint(pack, apart ? pack_group_counted(pack, group, node, 1u) : count);
    unsigned int key = node + 1u;
    for (unsigned int at = 0u; (pack->answer == REDDO2D_READ) && (at < count); at += 1u)
    {
        if (last)
        {
            pack_timelines(pack, group, key, key + 1u);
        }
        else
        {
            // the levels are the names above a timeline, and the ruleset gives 3 at most
            pack_head(pack, group, level, key);
            pack_level(pack, group, key + 1u, level + 1u);
        }
        key = pack->json.tokens[key + 1u].next;
    }
}

// The place of the `slot` at the node `slot` among the names of the array `slots`. One that they do not have is
// REDDO2D_NAME_UNKNOWN
static unsigned int pack_folder_place(SpinePack *pack, unsigned int slots, unsigned int slot)
{
    const unsigned int count = spine_count(&pack->json, slots);
    const unsigned int own = spine_pack_placed(pack, "slot", slot);
    unsigned int element = slots + 1u;
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u; (found == REDDO2D_NONE) && (at < count); at += 1u)
    {
        found = (spine_pack_placed(pack, "slot", element) == own) ? at : REDDO2D_NONE;
        element = pack->json.tokens[element].next;
    }
    spine_pack_refused(pack, found == REDDO2D_NONE, REDDO2D_NAME_UNKNOWN);
    return found;
}

// The keys of a folder of the draw order at the array `keys`, after their count. `slots` is the names of its slots, and
// `rows` is the rows of a key. The fields of the group `group` have the time of a key third, and then the places that a
// `slot` moves
static void pack_folder_keys(SpinePack *pack, const SpinePackGroup *group, SpineRules rows, unsigned int slots,
                             unsigned int keys)
{
    const char *const offsets = pack->json.rules->rules[pack->json.rules->records[group->rows].first_rule].member;
    SpinePackItem item;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &item, .val = 0u, .bytes = EMBED_SIZEOF(item));
    item.rows = rows;
    spine_pack_varint(pack, spine_count(&pack->json, keys));
    unsigned int key = keys + 1u;
    for (unsigned int at = 0u; (pack->answer == REDDO2D_READ) && (at < spine_count(&pack->json, keys)); at += 1u)
    {
        const unsigned int moves = spine_member(&pack->json, key, offsets);
        item.node = key;
        spine_pack_fields(pack, (SpineRules){&group->keys.rows[2], 1u}, &item);
        spine_pack_varint(pack, spine_count(&pack->json, moves));
        unsigned int move = moves + 1u;
        for (unsigned int each = 0u; (pack->answer == REDDO2D_READ) && (each < spine_count(&pack->json, moves));
             each += 1u)
        {
            const unsigned int slot = spine_key_member(&pack->json, move, rows, "target");
            spine_pack_varint(pack, pack_folder_place(pack, slots, slot));
            item.node = move;
            spine_pack_fields(pack, (SpineRules){&group->keys.rows[3], 1u}, &item);
            move = pack->json.tokens[move].next;
        }
        key = pack->json.tokens[key].next;
    }
}

// The folders of the draw order of the array `array`, after their count. Each has its slots, the second field of the
// group `group`, and then its keys
static void pack_folders(SpinePack *pack, const SpinePackGroup *group, unsigned int array)
{
    const unsigned int record = spine_ruled(&pack->json, "folder", EMBED_NULL);
    const SpineRules named = spine_record_rules(&pack->json, record);
    unsigned int curves = 0u;
    const SpineRules rows = pack_rows_found(pack, group, 0u, &curves);
    const unsigned int count = spine_count(&pack->json, array);
    spine_pack_varint(pack, count);
    spine_pack_refused(pack, (count != 0u) && ((group->keys.count != 4u) || (record == REDDO2D_NONE)), REDDO2D_UNKNOWN);
    SpinePackItem item;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &item, .val = 0u, .bytes = EMBED_SIZEOF(item));
    item.rows = named;
    pack->flags = 0u;
    unsigned int folder = array + 1u;
    for (unsigned int at = 0u; (pack->answer == REDDO2D_READ) && (at < count); at += 1u)
    {
        item.node = folder;
        spine_pack_fields(pack, (SpineRules){&group->keys.rows[1], 1u}, &item);
        pack_folder_keys(pack, group, rows, spine_key_member(&pack->json, folder, named, "slots"),
                         spine_record_member(&pack->json, folder, record));
        folder = pack->json.tokens[folder].next;
    }
}

void spine_pack_timelines(SpinePack *pack, unsigned int node)
{
    const Reddo2dRules *const rules = pack->json.rules;
    // the records `bytes` of the ruleset give the order of the groups in the file
    for (unsigned int at = 0u; (pack->answer == REDDO2D_READ) && (at < rules->records_count); at += 1u)
    {
        const Reddo2dRuleRecord *const bytes = &rules->records[at];
        if (!spine_same(bytes->name, "bytes") || !spine_same(bytes->at, "timelines"))
        {
            continue;
        }
        const unsigned int record = spine_ruled(&pack->json, "timelines", bytes->type);
        spine_pack_refused(pack, record == REDDO2D_NONE, REDDO2D_UNKNOWN);
        if (record == REDDO2D_NONE)
        {
            return;
        }
        const SpinePackGroup group = pack_group_found(pack, record);
        const unsigned int held = spine_record_member(&pack->json, node, record);
        if (spine_same(bytes->type, "folder"))
        {
            pack_folders(pack, &group, held);
        }
        else if (group.heads.count != 0u)
        {
            pack_level(pack, &group, held, 0u);
        }
        else
        {
            pack_timeline(pack, &group, 0u, held);
        }
    }
}
