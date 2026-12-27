// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine_pack.c: the export of a skeleton as the binary `.skel` of Spine. The export writes the JSON first
// (spine_write.c), as the import of a binary does (spine_binary_internal.h). It parses that JSON once. The records
// `bytes` of the ruleset then give the bytes of the file in their order (spine_pack_field.c).
//
// A record of the file names another by its place in its list. Thus one table holds the names of each list, sorted
// once. The table of texts comes before the records that use it. The first pass counts those texts, the second one
// fills the table, and the last one writes the file
#include "memoria_operor/memoria_operor.h"
#include "spine_pack_internal.h"

// The name of the first skin, whose attachments stand before the other skins. The file does not hold that name
static const char s_default[] = "default";

// The cells of an export: the parse of the JSON, the names of the records, and the table of texts
typedef struct
{
    void *tokens;
    void *names;
    void *strings;
} SpinePackCells;

// A list of the JSON: its record in the rows of the ruleset, and the node of its array or its object
typedef struct
{
    unsigned int record;
    unsigned int node;
} SpinePackList;

// Whether the record `at` of the ruleset holds the bytes of the records of one list of the file. The bytes of a head,
// of an attachment and of a timeline are inside another record. The list goes into `list`
static embed_bool pack_listed(const SpinePack *pack, unsigned int at, SpinePackList *list)
{
    const Reddo2dRuleRecord *const bytes = &pack->json.rules->records[at];
    if (!spine_same(bytes->name, "bytes") || (bytes->type[0] != '\0') || spine_same(bytes->at, "head"))
    {
        return EMBED_FALSE;
    }
    static const char *const s_inside[] = {"attachment", "sequence", "offset"};
    embed_bool inside = EMBED_FALSE;
    for (unsigned int word = 0u; word < SPINE_ROWS(s_inside); word += 1u)
    {
        inside = inside || spine_same(bytes->at, s_inside[word]);
    }
    list->record = spine_ruled(&pack->json, bytes->at, EMBED_NULL);
    list->node = spine_record_member(&pack->json, 0u, list->record);
    return !inside && (list->record != REDDO2D_NONE);
}

// The next record of a list. `element` is the token that the walk stands at, and it goes on to the token after the
// record. The node of the name of the record goes into `name`. An object gives the name as the member, and an array
// gives it in the member of the key `chain`. The answer is the node of the record
static unsigned int pack_entry(const SpinePack *pack, const SpinePackList *list, unsigned int *element,
                               unsigned int *name)
{
    const embed_bool keyed = pack->json.tokens[list->node].type == CFG_JSON_OBJECT;
    const unsigned int node = keyed ? (*element + 1u) : *element;
    *name =
        keyed ? *element : spine_key_member(&pack->json, node, spine_record_rules(&pack->json, list->record), "chain");
    *element = pack->json.tokens[node].next;
    return node;
}

// the node of the attachments of the skin `skin`
static unsigned int pack_attachments_found(const SpinePack *pack, unsigned int skin)
{
    return spine_record_member(&pack->json, skin, spine_ruled(&pack->json, "attachment", EMBED_NULL));
}

// Whether the skin whose name is at the node `name` is the default one
static embed_bool pack_skin_default(const SpinePack *pack, unsigned int name)
{
    return cfg_json_names(pack->json.text, &pack->json.tokens[name], s_default) != 0;
}

// The node of the default skin of `list`, 0 where it has none
static unsigned int pack_default_found(const SpinePack *pack, const SpinePackList *list)
{
    unsigned int element = list->node + 1u;
    unsigned int found = 0u;
    for (unsigned int at = 0u; at < spine_count(&pack->json, list->node); at += 1u)
    {
        unsigned int name = 0u;
        const unsigned int node = pack_entry(pack, list, &element, &name);
        found = pack_skin_default(pack, name) ? node : found;
    }
    return found;
}

// The record `bytes` of the type of the constraint `node` of the one list `list`. Two constraints of different types
// can have one name, and thus each type is a list of names. A type with no record is REDDO2D_NONE
static unsigned int pack_kind_listed(const SpinePack *pack, const SpinePackList *list, unsigned int node)
{
    const SpineRules rows = spine_record_rules(&pack->json, list->record);
    const unsigned int type = spine_ruled_member(&pack->json, node, spine_rule_found(rows, "type"));
    for (unsigned int kind = 0u; kind < REDDO2D_CONSTRAINT_KINDS; kind += 1u)
    {
        if (cfg_json_names(pack->json.text, &pack->json.tokens[type], spine_kind_words[kind]) != 0)
        {
            return spine_pack_list(pack, spine_kind_words[kind]);
        }
    }
    return REDDO2D_NONE;
}

// The names of each list into `names`, or their count alone where `names` is EMBED_NULL. The answer is the count. The
// default skin has the place 0 where it has an attachment. It has no place where it has none, as the file then does not
// hold it
static unsigned int pack_names_filled(const SpinePack *pack, SpinePackName *names)
{
    unsigned int count = 0u;
    for (unsigned int record = 0u; record < pack->json.rules->records_count; record += 1u)
    {
        SpinePackList list = {REDDO2D_NONE, 0u};
        if (!pack_listed(pack, record, &list))
        {
            continue;
        }
        const embed_bool skins = spine_same(pack->json.rules->records[record].at, "skin");
        const embed_bool kinds = spine_same(pack->json.rules->records[record].at, "constraint");
        const unsigned int first = skins ? pack_default_found(pack, &list) : 0u;
        const embed_bool held = (first != 0u) && (spine_count(&pack->json, pack_attachments_found(pack, first)) != 0u);
        unsigned int place = held ? 1u : 0u;
        unsigned int element = list.node + 1u;
        for (unsigned int at = 0u; at < spine_count(&pack->json, list.node); at += 1u)
        {
            unsigned int name = 0u;
            const unsigned int node = pack_entry(pack, &list, &element, &name);
            const embed_bool fronted = (first != 0u) && (node == first);
            if (fronted && !held)
            {
                continue;
            }
            if (names != EMBED_NULL)
            {
                const CfgJsonToken *const token = &pack->json.tokens[name];
                // the text of the JSON is REDDO2D_FILE_BYTES at most, which an unsigned int holds
                const unsigned int typed = kinds ? pack_kind_listed(pack, &list, node) : record;
                names[count] = (SpinePackName){.text = pack->json.text + token->start,
                                               .length = (unsigned int)(token->end - token->start),
                                               .list = typed,
                                               .place = fronted ? 0u : place,
                                               .node = node};
            }
            count += 1u;
            place += fronted ? 0u : 1u;
        }
    }
    return count;
}

// The table of the names in one cell, sorted. The answer is REDDO2D_READ, REDDO2D_TWICE for two records of one list and
// one name, or REDDO2D_NO_CELL
static unsigned int pack_names_laid(SpinePack *pack, SpinePackCells *cells)
{
    const unsigned int count = pack_names_filled(pack, EMBED_NULL);
    // the names are fewer than the tokens, whose cell fits a size
    cells->names =
        g_platform_guard->temporary_buf_alloc(((embed_word)count * EMBED_SIZEOF(SpinePackName)) + 8u, pack->json.owner);
    SpinePackName *const names = (SpinePackName *)cells->names;
    if (names == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    pack->names = names;
    pack->names_count = pack_names_filled(pack, names);
    const unsigned int second =
        statement_sorted(names, count, EMBED_SIZEOF(SpinePackName), spine_pack_order, pack->json.owner);
    return (second == REDDO2D_NONE) ? REDDO2D_NO_CELL : ((second != 0u) ? REDDO2D_TWICE : REDDO2D_READ);
}

// The table of texts sorted, with each text once. The answer is REDDO2D_READ, or REDDO2D_NO_CELL
static unsigned int pack_strings_sorted(SpinePack *pack)
{
    if (statement_sorted(pack->strings, pack->strings_count, EMBED_SIZEOF(SpinePackName), spine_pack_order,
                         pack->json.owner) == REDDO2D_NONE)
    {
        return REDDO2D_NO_CELL;
    }
    unsigned int kept = 0u;
    for (unsigned int at = 0u; at < pack->strings_count; at += 1u)
    {
        const embed_bool same = (kept != 0u) && (spine_pack_order(&pack->strings[kept - 1u], &pack->strings[at]) == 0);
        if (!same)
        {
            pack->strings[kept] = pack->strings[at];
            kept += 1u;
        }
    }
    pack->strings_count = kept;
    return REDDO2D_READ;
}

// The attachments of the object `node` of the skin of the name at the node `skin`. They are the count of its `slot`
// records, and then each with the count of its attachments
static void pack_attachments(SpinePack *pack, unsigned int node, unsigned int skin)
{
    const SpineRules heads = spine_pack_rules(pack, spine_pack_record(pack, "attachment", ""));
    const SpineRules first = spine_record_rules(&pack->json, spine_ruled(&pack->json, "attachment", EMBED_NULL));
    const Reddo2dRule *const type = spine_rule_found(first, "type");
    spine_pack_refused(pack, (heads.count != 2u) || (type == EMBED_NULL), REDDO2D_UNKNOWN);
    const unsigned int slots = spine_count(&pack->json, node);
    spine_pack_varint(pack, slots);
    unsigned int slot = node + 1u;
    SpinePackItem item;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &item, .val = 0u, .bytes = EMBED_SIZEOF(item));
    item.skin = skin;
    for (unsigned int at = 0u; (pack->answer == REDDO2D_READ) && (at < slots); at += 1u)
    {
        const unsigned int held = slot + 1u;
        const unsigned int attachments = spine_count(&pack->json, held);
        item.name = slot;
        item.above = slot;
        spine_pack_fields(pack, (SpineRules){&heads.rows[0], 1u}, &item);
        spine_pack_varint(pack, attachments);
        unsigned int key = held + 1u;
        for (unsigned int named = 0u; (pack->answer == REDDO2D_READ) && (named < attachments); named += 1u)
        {
            char word[REDDO2D_CHAIN_BYTES];
            item.name = key;
            item.node = key + 1u;
            spine_pack_fields(pack, (SpineRules){&heads.rows[1], 1u}, &item);
            const unsigned int given = spine_ruled_member(&pack->json, item.node, type);
            const unsigned int answer =
                spine_text(&pack->json, given, EMBED_NULL, SPINE_NAME, word, REDDO2D_CHAIN_BYTES);
            spine_pack_refused(pack, answer != REDDO2D_READ, answer);
            const char *const kind = (given != 0u) ? word : type->fallback_word;
            const SpineRules fields = spine_pack_rules(pack, spine_pack_record(pack, "attachment", kind));
            spine_pack_refused(pack, fields.count == 0u, REDDO2D_UNKNOWN);
            item.rows = spine_record_rules(&pack->json, spine_ruled(&pack->json, "attachment", kind));
            spine_pack_fields(pack, fields, &item);
            pack->flags = 0u;
            key = pack->json.tokens[key + 1u].next;
        }
        slot = pack->json.tokens[held].next;
    }
}

// The skins of `list`: the attachments of the default skin, the count of the other skins, and then each with the fields
// `fields` and its attachments. A default skin that names a bone or a constraint is REDDO2D_UNKNOWN
static void pack_skins(SpinePack *pack, const SpinePackList *list, SpineRules fields)
{
    const SpineRules rows = spine_record_rules(&pack->json, list->record);
    const unsigned int first = pack_default_found(pack, list);
    const unsigned int count = spine_count(&pack->json, list->node);
    for (unsigned int at = 0u; (first != 0u) && (at < rows.count); at += 1u)
    {
        const unsigned int named = spine_ruled_member(&pack->json, first, &rows.rows[at]);
        spine_pack_refused(pack, spine_count(&pack->json, named) != 0u, REDDO2D_UNKNOWN);
    }
    pack_attachments(pack, (first != 0u) ? pack_attachments_found(pack, first) : 0u,
                     spine_ruled_member(&pack->json, first, spine_rule_found(rows, "chain")));
    spine_pack_varint(pack, count - ((first != 0u) ? 1u : 0u));
    unsigned int element = list->node + 1u;
    for (unsigned int at = 0u; (pack->answer == REDDO2D_READ) && (at < count); at += 1u)
    {
        SpinePackItem item;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &item, .val = 0u, .bytes = EMBED_SIZEOF(item));
        item.rows = rows;
        item.node = pack_entry(pack, list, &element, &item.name);
        if (item.node != first)
        {
            spine_pack_fields(pack, fields, &item);
            pack_attachments(pack, pack_attachments_found(pack, item.node), item.name);
        }
    }
}

// The records of `list` by the fields `fields`: their count, and then each. An animation has its timelines after its
// fields, where `animated` holds
static void pack_records(SpinePack *pack, const SpinePackList *list, SpineRules fields, embed_bool animated)
{
    const unsigned int count = spine_count(&pack->json, list->node);
    unsigned int element = list->node + 1u;
    spine_pack_varint(pack, count);
    for (unsigned int at = 0u; (pack->answer == REDDO2D_READ) && (at < count); at += 1u)
    {
        SpinePackItem item;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &item, .val = 0u, .bytes = EMBED_SIZEOF(item));
        item.rows = spine_record_rules(&pack->json, list->record);
        item.node = pack_entry(pack, list, &element, &item.name);
        item.first = at == 0u;
        pack->flags = 0u;
        spine_pack_fields(pack, fields, &item);
        if (animated)
        {
            spine_pack_timelines(pack, item.node);
            spine_pack_fields(pack, spine_pack_rules(pack, spine_pack_record(pack, "animation", "last")), &item);
        }
    }
}

// The bytes of each constraint that stand after the animations, from version 4.3. The list has no count there
static void pack_last(SpinePack *pack)
{
    const SpineRules fields = spine_pack_rules(pack, spine_pack_record(pack, "constraint", "last"));
    const unsigned int record = spine_ruled(&pack->json, "constraint", EMBED_NULL);
    const SpinePackList list = {record, spine_record_member(&pack->json, 0u, record)};
    unsigned int element = list.node + 1u;
    for (unsigned int at = 0u; (fields.count != 0u) && (at < spine_count(&pack->json, list.node)); at += 1u)
    {
        SpinePackItem item;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &item, .val = 0u, .bytes = EMBED_SIZEOF(item));
        item.rows = spine_record_rules(&pack->json, record);
        item.node = pack_entry(pack, &list, &element, &item.name);
        pack->flags = 0u;
        spine_pack_fields(pack, fields, &item);
    }
}

// the bytes of the whole file, in the order of the records `bytes` of the ruleset
static void pack_file(SpinePack *pack)
{
    const unsigned int record = spine_ruled(&pack->json, "head", EMBED_NULL);
    const SpineRules head = spine_pack_rules(pack, spine_pack_record(pack, "head", ""));
    SpinePackItem item;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &item, .val = 0u, .bytes = EMBED_SIZEOF(item));
    item.rows = spine_record_rules(&pack->json, record);
    item.node = spine_record_member(&pack->json, 0u, record);
    // a ruleset with no bytes is of a version whose binary the export does not write
    spine_pack_refused(pack, head.count == 0u, REDDO2D_UNKNOWN);
    spine_pack_fields(pack, head, &item);
    for (unsigned int at = 0u; (pack->answer == REDDO2D_READ) && (at < pack->json.rules->records_count); at += 1u)
    {
        SpinePackList list = {REDDO2D_NONE, 0u};
        if (!pack_listed(pack, at, &list))
        {
            continue;
        }
        const SpineRules fields = spine_pack_rules(pack, at);
        const char *const name = pack->json.rules->records[at].at;
        if (spine_same(name, "skin"))
        {
            pack_skins(pack, &list, fields);
        }
        else
        {
            pack_records(pack, &list, fields, spine_same(name, "animation"));
        }
    }
    pack_last(pack);
}

// The JSON of `pack` as the binary onto `text_out`, through the passes. The answer is REDDO2D_READ, or a refusal
static unsigned int pack_passed(SpinePack *pack, PlatformText *text_out, SpinePackCells *cells)
{
    const unsigned long long size = platform_text_size(text_out);
    for (unsigned int pass = SPINE_PACK_COUNTED; (pack->answer == REDDO2D_READ) && (pass <= SPINE_PACK_WRITTEN);
         pass += 1u)
    {
        if (pass == SPINE_PACK_FILLED)
        {
            // each text comes from a token of the JSON, whose cell fits a size
            cells->strings = g_platform_guard->temporary_buf_alloc(
                ((embed_word)pack->strings_count * EMBED_SIZEOF(SpinePackName)) + 8u, pack->json.owner);
            pack->strings = (SpinePackName *)cells->strings;
            pack->strings_count = 0u;
            spine_pack_refused(pack, pack->strings == EMBED_NULL, REDDO2D_NO_CELL);
        }
        if ((pass == SPINE_PACK_WRITTEN) && (pack->answer == REDDO2D_READ))
        {
            pack->answer = pack_strings_sorted(pack);
        }
        platform_text_cut(text_out, size);
        pack->pass = pass;
        pack->flags = 0u;
        if (pack->answer == REDDO2D_READ)
        {
            pack_file(pack);
        }
    }
    // the line of a text past its bound fills, and its bytes are then not whole
    spine_pack_refused(pack, !mmgr_line_ok(pack->out), REDDO2D_TOO_LARGE);
    return pack->answer;
}

// the `length` bytes of the JSON at `text` as the binary of the call `args`. The answer is REDDO2D_READ, or a refusal
static unsigned int pack_json(const Reddo2dSpineWriteCfg *args, const char *text, unsigned int length)
{
    SpinePackCells cells = {EMBED_NULL, EMBED_NULL, EMBED_NULL};
    const unsigned int bound = cfg_json_tokens_counted(text, length);
    // the tokens are no more than the bytes of the text, and so their bytes fit a size
    cells.tokens =
        g_platform_guard->temporary_buf_alloc(((embed_word)bound * EMBED_SIZEOF(CfgJsonToken)) + 8u, args->owner);
    if (cells.tokens == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    CfgJsonParse parsed;
    unsigned int answer =
        cfg_json_parse_metadata(text, length, cells.tokens, bound, &parsed) ? REDDO2D_READ : REDDO2D_MARKUP;
    SpinePack pack;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &pack, .val = 0u, .bytes = EMBED_SIZEOF(pack));
    pack.json.text = text;
    pack.json.tokens = (const CfgJsonToken *)cells.tokens;
    pack.json.rules = args->rules_read;
    pack.json.owner = args->owner;
    pack.out = &args->text_out->line;
    pack.essential = args->essential != 0;
    pack.answer = REDDO2D_READ;
    answer = (answer == REDDO2D_READ) ? pack_names_laid(&pack, &cells) : answer;
    answer = (answer == REDDO2D_READ) ? pack_passed(&pack, args->text_out, &cells) : answer;
    void *const held_cells[] = {cells.strings, cells.names, cells.tokens};
    for (unsigned int at = 0u; at < SPINE_ROWS(held_cells); at += 1u)
    {
        if (held_cells[at] != EMBED_NULL)
        {
            g_platform_guard->buf_release(held_cells[at], args->owner);
        }
    }
    return answer;
}

unsigned int reddo2d_spine_packed(const Reddo2dSpineWriteCfg *args)
{
    const unsigned long long size = platform_text_size(args->text_out);
    // the JSON grows across many writes, and so it takes the movable tier, as the JSON of a binary does (spine.c)
    PlatformText json;
    // the place of an owner is a row of the list of owners, which an unsigned int holds
    platform_text_begun(&json, REDDO2D_FILE_BYTES, platform_owner_place(args->owner), PLATFORM_TIER_MOVABLE);
    Reddo2dSpineWriteCfg write = *args;
    write.text_out = &json;
    write.data_format = REDDO2D_DATA_JSON;
    unsigned int answer = reddo2d_spine_written(&write);
    const char *const bytes = (answer == REDDO2D_READ) ? platform_text_bytes(&json) : EMBED_NULL;
    answer = ((answer == REDDO2D_READ) && (bytes == EMBED_NULL)) ? REDDO2D_NO_CELL : answer;
    if (answer == REDDO2D_READ)
    {
        // the text is REDDO2D_FILE_BYTES at most, which an unsigned int holds
        answer = pack_json(args, bytes, (unsigned int)platform_text_size(&json));
    }
    if (answer != REDDO2D_READ)
    {
        platform_text_cut(args->text_out, size);
    }
    platform_text_ended(&json);
    return answer;
}
