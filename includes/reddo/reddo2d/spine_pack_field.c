// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine_pack_field.c: the bytes of the fields of one record of the binary of Spine. The walk takes the rules of a
// record `bytes` of the ruleset in their order. Each reads its member from the JSON, and its form gives the bytes. The
// ruleset holds each name, each bit and each code, and only the forms are here
#include "../../base/arith/arith.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "spine_pack_internal.h"

// the types of a curve, as the file numbers them
#define SPINE_CURVE_NONE 0u
#define SPINE_CURVE_STEPPED 1u
#define SPINE_CURVE_BEZIER 2u

// the numbers of the handles of one curve, and the numbers of a bone of a vertex after its place
#define SPINE_CURVE_NUMBERS 4u
#define SPINE_WEIGHT_NUMBERS 3u

// the bytes of a `long`
#define SPINE_LONG_BYTES 8u

void spine_pack_refused(SpinePack *pack, embed_bool refused, unsigned int answer)
{
    pack->answer = (refused && (pack->answer == REDDO2D_READ)) ? answer : pack->answer;
}

void spine_pack_byte(SpinePack *pack, unsigned int value)
{
    // the mask keeps one byte, and a char holds each byte of the file
    mmgr_line_ch(pack->out, (char)(unsigned char)(value & 0xffu));
}

void spine_pack_varint(SpinePack *pack, unsigned int value)
{
    unsigned int left = value;
    while (left >= 0x80u)
    {
        spine_pack_byte(pack, left | 0x80u);
        left >>= 7u;
    }
    spine_pack_byte(pack, left);
}

// the `count` low bytes of `value`, the highest of them first
static void pack_bytes(SpinePack *pack, unsigned int value, unsigned int count)
{
    for (unsigned int at = count; at > 0u; at -= 1u)
    {
        spine_pack_byte(pack, value >> (8u * (at - 1u)));
    }
}

// `value` as a float. A number that a float does not hold is REDDO2D_RANGE
static void pack_float(SpinePack *pack, double value)
{
    const float narrow = (float)value;
    unsigned int bits = 0u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &bits, .src = &narrow, .bytes = EMBED_SIZEOF(bits));
    // the exponent of an infinity and of a NaN has each bit set
    spine_pack_refused(pack, (bits & 0x7f800000u) == 0x7f800000u, REDDO2D_RANGE);
    pack_bytes(pack, bits, 4u);
}

// The bits of the whole number `value` as an int of 4 bytes. A number that such an int does not hold is REDDO2D_RANGE
static unsigned int pack_whole(SpinePack *pack, double value)
{
    const embed_bool held = (value >= -2147483648.0) && (value <= 2147483647.0);
    // the comparison comes first, and thus the cast holds the number
    const embed_i32 whole = held ? (embed_i32)value : 0;
    spine_pack_refused(pack, !held || ((double)whole != value), REDDO2D_RANGE);
    // the bits of the int of two's complement are the bits of the unsigned int
    return (unsigned int)whole;
}

unsigned int spine_pack_record(const SpinePack *pack, const char *at, const char *type)
{
    return EMBED_CALL(reddo2d_rules.record, Reddo2dRulesCfg, .rules_read = pack->json.rules, .name = "bytes", .at = at,
                      .type = type);
}

unsigned int spine_pack_list(const SpinePack *pack, const char *name)
{
    const unsigned int whole = spine_pack_record(pack, name, "");
    return (whole != REDDO2D_NONE) ? whole : spine_pack_record(pack, name, name);
}

SpineRules spine_pack_rules(const SpinePack *pack, unsigned int record)
{
    SpineRules rules = {EMBED_NULL, 0u};
    if (record != REDDO2D_NONE)
    {
        const Reddo2dRuleRecord *const found = &pack->json.rules->records[record];
        rules.rows = &pack->json.rules->rules[found->first_rule];
        rules.count = found->rules;
    }
    return rules;
}

int spine_pack_order(const void *left, const void *right)
{
    const SpinePackName *const one = (const SpinePackName *)left;
    const SpinePackName *const other = (const SpinePackName *)right;
    if (one->list != other->list)
    {
        return (one->list < other->list) ? -1 : 1;
    }
    const unsigned int least = (one->length < other->length) ? one->length : other->length;
    const embed_iword order = EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->text, .other = other->text, .bytes = least);
    if (order != 0)
    {
        return (order < 0) ? -1 : 1;
    }
    return (one->length == other->length) ? 0 : ((one->length < other->length) ? -1 : 1);
}

unsigned int spine_pack_found(const SpinePackName *table, unsigned int count, const char *text, unsigned int length,
                              unsigned int list)
{
    const SpinePackName key = {.text = text, .length = length, .list = list};
    unsigned int low = 0u;
    unsigned int high = count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int order = spine_pack_order(&table[middle], &key);
        if (order == 0)
        {
            return middle;
        }
        low = (order < 0) ? (middle + 1u) : low;
        high = (order < 0) ? high : middle;
    }
    return REDDO2D_NONE;
}

// the row or the list of the member `member` among `rows`, EMBED_NULL for none
static const Reddo2dRule *pack_row(SpineRules rows, const char *member)
{
    for (unsigned int at = 0u; at < rows.count; at += 1u)
    {
        if (spine_same(rows.rows[at].member, member))
        {
            return &rows.rows[at];
        }
    }
    return EMBED_NULL;
}

// the node of the member `member` of the object `node`, 0 where it has none or a null
static unsigned int pack_member(const SpinePack *pack, unsigned int node, const char *member)
{
    const unsigned int found = (node != 0u) ? spine_member(&pack->json, node, member) : 0u;
    return (pack->json.tokens[found].type == CFG_JSON_NULL) ? 0u : found;
}

// The node that gives the number or the truth `member` of `item`, and the value for a node of 0 into `fallback`. The
// member of the record comes first, and then the member of the `from` of its row, the default of its row, and its event
static unsigned int pack_given(const SpinePack *pack, const SpinePackItem *item, const char *member, double *fallback)
{
    unsigned int found = pack_member(pack, item->node, member);
    const Reddo2dRule *row = pack_row(item->rows, member);
    if ((found == 0u) && (row != EMBED_NULL) && (row->from[0] != '\0'))
    {
        found = pack_member(pack, item->node, row->from);
        row = pack_row(item->rows, row->from);
    }
    if ((found == 0u) && ((row == EMBED_NULL) || (row->defaulted == 0u)) && (item->base != 0u))
    {
        found = pack_member(pack, item->base, member);
        row = pack_row(item->base_rows, member);
    }
    *fallback = (row != EMBED_NULL) ? row->fallback : 0.0;
    return found;
}

// the number `member` of `item`
static double pack_number(SpinePack *pack, const SpinePackItem *item, const char *member)
{
    double value = 0.0;
    const unsigned int found = pack_given(pack, item, member, &value);
    const unsigned int answer = spine_number(&pack->json, found, EMBED_NULL, &value);
    spine_pack_refused(pack, answer != REDDO2D_READ, answer);
    return value;
}

// the truth `member` of `item`
static embed_bool pack_truth(SpinePack *pack, const SpinePackItem *item, const char *member)
{
    double fallback = 0.0;
    const unsigned int found = pack_given(pack, item, member, &fallback);
    embed_bool value = fallback != 0.0;
    const unsigned int answer = spine_truth(&pack->json, found, EMBED_NULL, &value);
    spine_pack_refused(pack, answer != REDDO2D_READ, answer);
    return value;
}

// The color `member` of `item`, of `digits` hex digits. One that is not there is the default of `field`, else the
// default of its row, else each bit set. `field` is EMBED_NULL for a flag
static unsigned int pack_color(SpinePack *pack, const SpinePackItem *item, const char *member, const Reddo2dRule *field,
                               unsigned int digits)
{
    const unsigned int found = pack_member(pack, item->node, member);
    const Reddo2dRule *const row = pack_row(item->rows, member);
    double value = 4294967295.0;
    value = ((row != EMBED_NULL) && (row->defaulted != 0u)) ? row->fallback : value;
    value = ((field != EMBED_NULL) && (field->defaulted != 0u)) ? field->fallback : value;
    if (found != 0u)
    {
        char text[REDDO2D_CHAIN_BYTES];
        unsigned int answer = spine_text(&pack->json, found, EMBED_NULL, SPINE_NAME, text, REDDO2D_CHAIN_BYTES);
        // the text is below REDDO2D_CHAIN_BYTES bytes
        const unsigned int length =
            (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = REDDO2D_CHAIN_BYTES);
        answer = (answer == REDDO2D_READ)
                     ? statement_color((StatementWord){.text = text, .length = length}, digits, &value)
                     : answer;
        spine_pack_refused(pack, answer != REDDO2D_READ, answer);
    }
    // a color of 8 digits at most is a whole number that an unsigned int holds
    return (pack->answer == REDDO2D_READ) ? (unsigned int)value : 0u;
}

// The number of the word `word` among the lines of `code` after the place `at` of `fields`. A word with no code is
// REDDO2D_UNKNOWN
static unsigned int pack_word_code(SpinePack *pack, SpineRules fields, unsigned int at, const char *word)
{
    for (unsigned int next = at + 1u; (next < fields.count) && (fields.rows[next].statement == REDDO2D_RULE_CODE);
         next += 1u)
    {
        if (spine_same(fields.rows[next].member, word))
        {
            return fields.rows[next].bits;
        }
    }
    spine_pack_refused(pack, EMBED_TRUE, REDDO2D_UNKNOWN);
    return 0u;
}

// The code of the word `member` of `item`, as above. A word that is not there is the default of its row
static unsigned int pack_code(SpinePack *pack, const SpinePackItem *item, const char *member, SpineRules fields,
                              unsigned int at)
{
    char text[REDDO2D_CHAIN_BYTES];
    const unsigned int found = pack_member(pack, item->node, member);
    const Reddo2dRule *const row = pack_row(item->rows, member);
    const unsigned int answer = spine_text(&pack->json, found, EMBED_NULL, SPINE_NAME, text, REDDO2D_CHAIN_BYTES);
    spine_pack_refused(pack, answer != REDDO2D_READ, answer);
    return pack_word_code(pack, fields, at, ((found == 0u) && (row != EMBED_NULL)) ? row->fallback_word : text);
}

// The text at the node `node` as its count plus 1 and its bytes. A node of 0 is the count `none` alone
static void pack_text(SpinePack *pack, unsigned int node, unsigned int none)
{
    if (node == 0u)
    {
        spine_pack_varint(pack, none);
        return;
    }
    char text[REDDO2D_CHAIN_BYTES];
    const unsigned int answer = spine_text(&pack->json, node, EMBED_NULL, SPINE_TEXT, text, REDDO2D_CHAIN_BYTES);
    spine_pack_refused(pack, answer != REDDO2D_READ, answer);
    // the text is below REDDO2D_CHAIN_BYTES bytes
    const unsigned int length =
        (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = REDDO2D_CHAIN_BYTES);
    spine_pack_varint(pack, length + 1u);
    (void)mmgr_line_put_n(pack->out, text, length);
}

// The text at the node `node` as its place in the table of texts plus 1, or 0 for a node of 0. The first pass counts
// it, and the second puts it in the table
static void pack_ref(SpinePack *pack, unsigned int node)
{
    if (node == 0u)
    {
        spine_pack_varint(pack, 0u);
        return;
    }
    const CfgJsonToken *const token = &pack->json.tokens[node];
    const char *const text = pack->json.text + token->start;
    // the text of the JSON is REDDO2D_FILE_BYTES at most, which an unsigned int holds
    const unsigned int length = (unsigned int)(token->end - token->start);
    if (pack->pass == SPINE_PACK_WRITTEN)
    {
        const unsigned int place = spine_pack_found(pack->strings, pack->strings_count, text, length, 0u);
        spine_pack_refused(pack, place == REDDO2D_NONE, REDDO2D_NAME_UNKNOWN);
        spine_pack_varint(pack, place + 1u);
        return;
    }
    if (pack->pass == SPINE_PACK_FILLED)
    {
        pack->strings[pack->strings_count] = (SpinePackName){.text = text, .length = length, .node = node};
    }
    pack->strings_count += 1u;
}

// The table of texts: its count, and then each text. A text of the JSON can hold an escape, and thus the read of the
// JSON gives its bytes
static void pack_strings(SpinePack *pack)
{
    if (pack->pass != SPINE_PACK_WRITTEN)
    {
        return;
    }
    spine_pack_varint(pack, pack->strings_count);
    for (unsigned int at = 0u; (pack->answer == REDDO2D_READ) && (at < pack->strings_count); at += 1u)
    {
        pack_text(pack, pack->strings[at].node, 0u);
    }
}

// The place of the name at the node `node` among the records of the list of `field`. A node of 0 is the default word of
// the row `row`. A key takes the values of the record of its place. The answer is the place, and 0 after a refusal
static unsigned int pack_place(SpinePack *pack, SpinePackItem *item, const Reddo2dRule *field, unsigned int node,
                               const Reddo2dRule *row)
{
    const CfgJsonToken *const token = &pack->json.tokens[node];
    const char *const fallback = (row != EMBED_NULL) ? row->fallback_word : "";
    const char *const text = (node != 0u) ? (pack->json.text + token->start) : fallback;
    // a name of the JSON and a word of the ruleset are far inside an unsigned int
    const unsigned int length = (node != 0u) ? (unsigned int)(token->end - token->start)
                                             : (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = fallback,
                                                                        .cap = REDDO2D_RULE_BYTES);
    const unsigned int list = spine_pack_list(pack, field->other);
    const unsigned int found = spine_pack_found(pack->names, pack->names_count, text, length, list);
    spine_pack_refused(pack, found == REDDO2D_NONE, REDDO2D_NAME_UNKNOWN);
    if (found == REDDO2D_NONE)
    {
        return 0u;
    }
    if (item->keyed)
    {
        item->base = pack->names[found].node;
        item->base_rows = spine_record_rules(&pack->json, spine_ruled(&pack->json, field->other, EMBED_NULL));
    }
    return pack->names[found].place;
}

unsigned int spine_pack_placed(SpinePack *pack, const char *list, unsigned int node)
{
    const CfgJsonToken *const token = &pack->json.tokens[node];
    // a name of the JSON is far inside an unsigned int
    const unsigned int found = spine_pack_found(pack->names, pack->names_count, pack->json.text + token->start,
                                                (unsigned int)(token->end - token->start), spine_pack_list(pack, list));
    spine_pack_refused(pack, found == REDDO2D_NONE, REDDO2D_NAME_UNKNOWN);
    return (found == REDDO2D_NONE) ? 0u : pack->names[found].place;
}

// The places of each name of the lists of names of `item`, as one list with its count. Each member is the kind of its
// names
static void pack_gathered(SpinePack *pack, const SpinePackItem *item)
{
    unsigned int count = 0u;
    for (unsigned int pass = 0u; pass < 2u; pass += 1u)
    {
        for (unsigned int at = 0u; (pack->answer == REDDO2D_READ) && (at < item->rows.count); at += 1u)
        {
            const Reddo2dRule *const row = &item->rows.rows[at];
            const embed_bool names = (row->statement == REDDO2D_RULE_ROW) && (row->kind == REDDO2D_RULE_NAMES);
            const unsigned int array = names ? pack_member(pack, item->node, row->member) : 0u;
            unsigned int element = array + 1u;
            count += (pass == 0u) ? spine_count(&pack->json, array) : 0u;
            for (unsigned int name = 0u; (pass != 0u) && (name < spine_count(&pack->json, array)); name += 1u)
            {
                spine_pack_varint(pack, spine_pack_placed(pack, row->member, element));
                element = pack->json.tokens[element].next;
            }
        }
        if (pass == 0u)
        {
            spine_pack_varint(pack, count);
        }
    }
}

// whether the names at the nodes `one` and `other` are the same bytes
static embed_bool pack_named_same(const SpinePack *pack, unsigned int one, unsigned int other)
{
    const CfgJsonToken *const left = &pack->json.tokens[one];
    const CfgJsonToken *const right = &pack->json.tokens[other];
    const embed_word length = left->end - left->start;
    return (length == (right->end - right->start)) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = pack->json.text + left->start,
                       .other = pack->json.text + right->start, .bytes = length) == 0);
}

// Whether the attachment `node` is a linked mesh of the mesh `item` that moves with its keys. `rows` is the rows of a
// linked mesh, and the mesh stands in another `slot` than the linked one
static embed_bool pack_follows(SpinePack *pack, const SpinePackItem *item, SpineRules rows, unsigned int node)
{
    const unsigned int slot = spine_key_member(&pack->json, node, rows, "slot");
    const unsigned int source = spine_key_member(&pack->json, node, rows, "parent");
    const unsigned int skin = spine_key_member(&pack->json, node, rows, "skin");
    const Reddo2dRule *const skinned = spine_rule_found(rows, "skin");
    embed_bool moves = EMBED_TRUE;
    const unsigned int answer =
        spine_truth(&pack->json, spine_key_member(&pack->json, node, rows, "timelines"), EMBED_NULL, &moves);
    spine_pack_refused(pack, answer != REDDO2D_READ, answer);
    const embed_bool same_skin =
        (skin != 0u) ? pack_named_same(pack, skin, item->skin)
                     : ((skinned != EMBED_NULL) &&
                        (cfg_json_names(pack->json.text, &pack->json.tokens[item->skin], skinned->fallback_word) != 0));
    return moves && (slot != 0u) && (source != 0u) && pack_named_same(pack, slot, item->above) &&
           pack_named_same(pack, source, item->name) && same_skin;
}

// The places of the `slot` records with a linked mesh of the mesh `item` that moves with its keys, after their count.
// Each `slot` goes out once, in the order of the skins
static void pack_followers(SpinePack *pack, const SpinePackItem *item, const Reddo2dRule *field)
{
    const SpineRules rows = spine_record_rules(&pack->json, spine_ruled(&pack->json, "attachment", "linkedmesh"));
    const unsigned int attachment = spine_ruled(&pack->json, "attachment", EMBED_NULL);
    const unsigned int skins = spine_record_member(&pack->json, 0u, spine_ruled(&pack->json, "skin", EMBED_NULL));
    unsigned int found[REDDO2D_SLOTS];
    unsigned int count = 0u;
    unsigned int skin = skins + 1u;
    for (unsigned int at = 0u; at < spine_count(&pack->json, skins); at += 1u)
    {
        const unsigned int held = spine_record_member(&pack->json, skin, attachment);
        unsigned int slot = held + 1u;
        for (unsigned int slot_at = 0u; slot_at < spine_count(&pack->json, held); slot_at += 1u)
        {
            unsigned int key = slot + 2u;
            embed_bool follows = EMBED_FALSE;
            for (unsigned int each = 0u; each < spine_count(&pack->json, slot + 1u); each += 1u)
            {
                follows = follows || pack_follows(pack, item, rows, key + 1u);
                key = pack->json.tokens[key + 1u].next;
            }
            const unsigned int place = follows ? spine_pack_placed(pack, field->other, slot) : REDDO2D_NONE;
            embed_bool again = !follows;
            for (unsigned int before = 0u; !again && (before < count); before += 1u)
            {
                again = found[before] == place;
            }
            if (!again && (count < REDDO2D_SLOTS))
            {
                found[count] = place;
                count += 1u;
            }
            slot = pack->json.tokens[slot + 1u].next;
        }
        skin = pack->json.tokens[skin].next;
    }
    spine_pack_varint(pack, count);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        spine_pack_varint(pack, found[at]);
    }
}

// The maps of a transform at the node `node`, an object by the first property of each. The codes of the properties are
// the lines after the place `at` of `fields`
static void pack_maps(SpinePack *pack, SpineRules fields, unsigned int at, unsigned int node)
{
    static const char *const s_numbers[] = {"offset", "max", "scale"};
    const unsigned int record = spine_ruled(&pack->json, "map", EMBED_NULL);
    SpinePackItem map;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &map, .val = 0u, .bytes = EMBED_SIZEOF(map));
    map.rows = spine_record_rules(&pack->json, record);
    unsigned int key = node + 1u;
    for (unsigned int from = 0u; (pack->answer == REDDO2D_READ) && (from < spine_count(&pack->json, node)); from += 1u)
    {
        char name[REDDO2D_CHAIN_BYTES];
        unsigned int answer = spine_text(&pack->json, key, EMBED_NULL, SPINE_NAME, name, REDDO2D_CHAIN_BYTES);
        spine_pack_refused(pack, answer != REDDO2D_READ, answer);
        const unsigned int targets = spine_record_member(&pack->json, key + 1u, record);
        map.node = key + 1u;
        spine_pack_byte(pack, pack_word_code(pack, fields, at, name));
        pack_float(pack, pack_number(pack, &map, s_numbers[0]));
        spine_pack_byte(pack, spine_count(&pack->json, targets));
        unsigned int target = targets + 1u;
        for (unsigned int to = 0u; (pack->answer == REDDO2D_READ) && (to < spine_count(&pack->json, targets)); to += 1u)
        {
            answer = spine_text(&pack->json, target, EMBED_NULL, SPINE_NAME, name, REDDO2D_CHAIN_BYTES);
            spine_pack_refused(pack, answer != REDDO2D_READ, answer);
            map.node = target + 1u;
            spine_pack_byte(pack, pack_word_code(pack, fields, at, name));
            for (unsigned int number = 0u; number < SPINE_ROWS(s_numbers); number += 1u)
            {
                pack_float(pack, pack_number(pack, &map, s_numbers[number]));
            }
            target = pack->json.tokens[target + 1u].next;
        }
        key = pack->json.tokens[key + 1u].next;
    }
}

// the places of the names of the array `array`, after their count
static void pack_places(SpinePack *pack, SpinePackItem *item, const Reddo2dRule *field, unsigned int array)
{
    const unsigned int count = spine_count(&pack->json, array);
    unsigned int element = array + 1u;
    spine_pack_varint(pack, count);
    for (unsigned int at = 0u; (pack->answer == REDDO2D_READ) && (at < count); at += 1u)
    {
        spine_pack_varint(pack, pack_place(pack, item, field, element, EMBED_NULL));
        element = pack->json.tokens[element].next;
    }
}

// the number at the element `element`, and the next element into `element`
static double pack_element(SpinePack *pack, unsigned int *element)
{
    double value = 0.0;
    const unsigned int answer = spine_number(&pack->json, *element, EMBED_NULL, &value);
    spine_pack_refused(pack, answer != REDDO2D_READ, answer);
    *element = pack->json.tokens[*element].next;
    return value;
}

// the numbers of the array `array`, each a float or each a varint
static void pack_numbers(SpinePack *pack, unsigned int array, embed_bool floats)
{
    unsigned int element = array + 1u;
    for (unsigned int at = 0u; (pack->answer == REDDO2D_READ) && (at < spine_count(&pack->json, array)); at += 1u)
    {
        const double value = pack_element(pack, &element);
        if (floats)
        {
            pack_float(pack, value);
        }
        else
        {
            spine_pack_varint(pack, pack_whole(pack, value));
        }
    }
}

// The count of the vertices of the attachment `item`: its member of the key `count`, else half the count of its uvs
static double pack_vertices_count(SpinePack *pack, const SpinePackItem *item)
{
    const Reddo2dRule *const counted = spine_rule_found(item->rows, "count");
    const unsigned int uvs = spine_key_member(&pack->json, item->node, item->rows, "uvs");
    return (counted != EMBED_NULL) ? pack_number(pack, item, counted->member)
                                   : ((double)spine_count(&pack->json, uvs) / 2.0);
}

// Whether the array `array` of the vertices of `item` has weights, as it is then not two numbers for each vertex
static embed_bool pack_weighted(SpinePack *pack, const SpinePackItem *item, unsigned int array)
{
    return (double)spine_count(&pack->json, array) != (2.0 * pack_vertices_count(pack, item));
}

// The vertices of `item` from the array `array`: their count, and then each. Where `counted` holds, the count of the
// counts and the places of a list with weights comes between them. A list whose numbers do not come out at its end is
// REDDO2D_RANGE
static void pack_vertices(SpinePack *pack, const SpinePackItem *item, unsigned int array, embed_bool counted)
{
    const unsigned int count = pack_whole(pack, pack_vertices_count(pack, item));
    spine_pack_varint(pack, count);
    if (!pack_weighted(pack, item, array))
    {
        pack_numbers(pack, array, EMBED_TRUE);
        return;
    }
    const unsigned int numbers = spine_count(&pack->json, array);
    if (counted)
    {
        // each vertex has a count, and each bone has a place and SPINE_WEIGHT_NUMBERS numbers
        spine_pack_refused(pack, numbers < count, REDDO2D_RANGE);
        spine_pack_varint(pack, (numbers < count) ? 0u : (count + ((numbers - count) / (SPINE_WEIGHT_NUMBERS + 1u))));
    }
    unsigned int element = array + 1u;
    unsigned int taken = 0u;
    for (unsigned int at = 0u; (pack->answer == REDDO2D_READ) && (at < count); at += 1u)
    {
        spine_pack_refused(pack, taken >= numbers, REDDO2D_RANGE);
        const unsigned int bones = (pack->answer == REDDO2D_READ) ? pack_whole(pack, pack_element(pack, &element)) : 0u;
        taken += 1u;
        spine_pack_refused(pack, bones > ((numbers - taken) / (SPINE_WEIGHT_NUMBERS + 1u)), REDDO2D_RANGE);
        spine_pack_varint(pack, bones);
        for (unsigned int bone = 0u; (pack->answer == REDDO2D_READ) && (bone < bones); bone += 1u)
        {
            spine_pack_varint(pack, pack_whole(pack, pack_element(pack, &element)));
            for (unsigned int number = 0u; number < SPINE_WEIGHT_NUMBERS; number += 1u)
            {
                pack_float(pack, pack_element(pack, &element));
            }
            taken += SPINE_WEIGHT_NUMBERS + 1u;
        }
    }
    spine_pack_refused(pack, taken != numbers, REDDO2D_RANGE);
}

// The count of the array `array` checked against the vertices and the hull of `item`, where `field` gives their parts.
// The file gives no count of such a list, and thus one that does not agree is REDDO2D_RANGE
static void pack_list_checked(SpinePack *pack, const SpinePackItem *item, const Reddo2dRule *field, unsigned int array)
{
    if (field->vertices == 0.0)
    {
        return;
    }
    const Reddo2dRule *const hull = spine_rule_found(item->rows, "hull");
    const double edge = (hull != EMBED_NULL) ? pack_number(pack, item, hull->member) : 0.0;
    const double held = (pack_vertices_count(pack, item) * field->vertices) + (edge * field->hull) + field->more;
    spine_pack_refused(pack, ((double)spine_count(&pack->json, array) * field->part) != held, REDDO2D_RANGE);
}

unsigned int spine_pack_curve(const SpinePack *pack, unsigned int node)
{
    const SpineRules rules = spine_record_rules(&pack->json, spine_ruled(&pack->json, "key", EMBED_NULL));
    const unsigned int curve = (node != 0u) ? spine_key_member(&pack->json, node, rules, "curve") : 0u;
    const unsigned int given =
        (pack->json.tokens[curve].type == CFG_JSON_ARRAY) ? SPINE_CURVE_BEZIER : SPINE_CURVE_STEPPED;
    return (curve == 0u) ? SPINE_CURVE_NONE : given;
}

// The curve that ends at the key `item`: its type where `typed` holds, and then its numbers. A curve has 4 numbers for
// each curve of the timeline
static void pack_curve(SpinePack *pack, const SpinePackItem *item, embed_bool typed)
{
    if (item->past == 0u)
    {
        return;
    }
    const unsigned int type = spine_pack_curve(pack, item->past);
    if (typed)
    {
        spine_pack_byte(pack, type);
    }
    if (type != SPINE_CURVE_BEZIER)
    {
        return;
    }
    const SpineRules rules = spine_record_rules(&pack->json, spine_ruled(&pack->json, "key", EMBED_NULL));
    const unsigned int curve = spine_key_member(&pack->json, item->past, rules, "curve");
    spine_pack_refused(pack, spine_count(&pack->json, curve) != (SPINE_CURVE_NUMBERS * item->curves), REDDO2D_RANGE);
    pack_numbers(pack, curve, EMBED_TRUE);
}

// The record or the records of the member `node` by the record `bytes` of `field`. An array gives its count first
static void pack_nested(SpinePack *pack, const Reddo2dRule *field, unsigned int node, embed_bool listed)
{
    const SpineRules fields = spine_pack_rules(pack, spine_pack_record(pack, field->other, ""));
    const unsigned int count = listed ? spine_count(&pack->json, node) : 1u;
    spine_pack_refused(pack, fields.count == 0u, REDDO2D_UNKNOWN);
    if (listed)
    {
        spine_pack_varint(pack, count);
    }
    SpinePackItem nested;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &nested, .val = 0u, .bytes = EMBED_SIZEOF(nested));
    nested.rows = spine_record_rules(&pack->json, spine_ruled(&pack->json, field->other, EMBED_NULL));
    nested.node = listed ? (node + 1u) : node;
    for (unsigned int at = 0u; (pack->answer == REDDO2D_READ) && (at < count); at += 1u)
    {
        nested.first = at == 0u;
        spine_pack_fields(pack, fields, &nested);
        nested.node = pack->json.tokens[nested.node].next;
    }
}

// The bytes of the record `item` by the word at the node `node`, which is its type. The rows of the JSON and the record
// `bytes` both have that word as their name
static void pack_typed(SpinePack *pack, const SpinePackItem *item, unsigned int node)
{
    char word[REDDO2D_CHAIN_BYTES];
    const unsigned int answer = spine_text(&pack->json, node, EMBED_NULL, SPINE_NAME, word, REDDO2D_CHAIN_BYTES);
    spine_pack_refused(pack, answer != REDDO2D_READ, answer);
    const SpineRules fields = spine_pack_rules(pack, spine_pack_record(pack, word, word));
    spine_pack_refused(pack, fields.count == 0u, REDDO2D_UNKNOWN);
    SpinePackItem typed = *item;
    typed.rows = spine_record_rules(&pack->json, spine_ruled(&pack->json, word, EMBED_NULL));
    spine_pack_fields(pack, fields, &typed);
}

// the bits of the flag at the place `at` of `fields` for the record `item`
static unsigned int pack_flag(SpinePack *pack, const SpinePackItem *item, SpineRules fields, unsigned int at)
{
    const Reddo2dRule *const flag = &fields.rows[at];
    const Reddo2dRule *const row = pack_row(item->rows, flag->member);
    const unsigned int found = pack_member(pack, item->node, flag->member);
    embed_bool set = EMBED_FALSE;
    switch (flag->kind)
    {
    case REDDO2D_TEST_TRUE:
        set = pack_truth(pack, item, flag->member);
        break;
    case REDDO2D_TEST_GIVEN:
        set = found != 0u;
        break;
    case REDDO2D_TEST_NONZERO:
        set = pack_number(pack, item, flag->member) != 0.0;
        break;
    case REDDO2D_TEST_OTHER: {
        const embed_bool colored = (row != EMBED_NULL) && (row->kind == REDDO2D_RULE_COLOR);
        const double value = colored ? (double)pack_color(pack, item, flag->member, EMBED_NULL, 8u)
                                     : pack_number(pack, item, flag->member);
        set = value != ((row != EMBED_NULL) ? row->fallback : 0.0);
        break;
    }
    case REDDO2D_TEST_WEIGHTED:
        set = pack_weighted(pack, item, found);
        break;
    case REDDO2D_TEST_CODE:
        return flag->bits * pack_code(pack, item, flag->member, fields, at);
    case REDDO2D_TEST_FALSE:
        set = !pack_truth(pack, item, flag->member);
        break;
    case REDDO2D_TEST_SIZE:
        return flag->bits * spine_count(&pack->json, found);
    case REDDO2D_TEST_STEPPED:
        set = spine_pack_curve(pack, item->past) == SPINE_CURVE_STEPPED;
        break;
    default:
        set = spine_pack_curve(pack, item->past) == SPINE_CURVE_BEZIER;
        break;
    }
    return set ? flag->bits : 0u;
}

// The number of the member of `field` in the record `item`, or its default where it has no member, and its `more`
static double pack_value(SpinePack *pack, const SpinePackItem *item, const Reddo2dRule *field)
{
    return ((field->member[0] != '\0') ? pack_number(pack, item, field->member) : field->fallback) + field->more;
}

// The bytes of a field that holds one number or one truth of the record `item`
static void pack_scalar(SpinePack *pack, const SpinePackItem *item, const Reddo2dRule *field)
{
    const embed_bool truth = field->kind == REDDO2D_FIELD_TRUTH;
    const double value = truth ? (pack_truth(pack, item, field->member) ? 1.0 : 0.0) : pack_value(pack, item, field);
    switch (field->kind)
    {
    case REDDO2D_FIELD_COUNT:
        spine_pack_varint(pack, pack_whole(pack, value));
        break;
    case REDDO2D_FIELD_SIGNED: {
        const unsigned int bits = pack_whole(pack, value);
        // the sign goes to the low bit, and the bits of a number below 0 turn round
        spine_pack_varint(pack, (bits << 1u) ^ (0u - (bits >> 31u)));
        break;
    }
    case REDDO2D_FIELD_FLOAT:
        pack_float(pack, value);
        break;
    case REDDO2D_FIELD_INVERSE:
        spine_pack_refused(pack, value == 0.0, REDDO2D_RANGE);
        pack_float(pack, (value != 0.0) ? (1.0 / value) : 0.0);
        break;
    default: {
        const double whole = (field->kind == REDDO2D_FIELD_PART) ? arith_floor((value * 255.0) + 0.5) : value;
        const unsigned int byte = pack_whole(pack, whole);
        spine_pack_refused(pack, byte > 0xffu, REDDO2D_RANGE);
        spine_pack_byte(pack, byte);
        break;
    }
    }
}

// The bytes of the field at the place `at` of `fields` for the record `item`
static void pack_field(SpinePack *pack, SpineRules fields, unsigned int at, SpinePackItem *item)
{
    const Reddo2dRule *const field = &fields.rows[at];
    const embed_bool named = field->member[0] == '\0';
    const unsigned int found = named ? item->name : pack_member(pack, item->node, field->member);
    switch (field->kind)
    {
    case REDDO2D_FIELD_TEXT:
    case REDDO2D_FIELD_STRING:
        // the count of a text of no byte is 1
        pack_text(pack, found, (field->kind == REDDO2D_FIELD_STRING) ? 1u : 0u);
        break;
    case REDDO2D_FIELD_REF:
        pack_ref(pack, found);
        break;
    case REDDO2D_FIELD_LONG:
        for (unsigned int byte = 0u; byte < SPINE_LONG_BYTES; byte += 1u)
        {
            spine_pack_byte(pack, 0u);
        }
        break;
    case REDDO2D_FIELD_CODE:
        spine_pack_varint(pack, pack_code(pack, item, field->member, fields, at));
        break;
    case REDDO2D_FIELD_SCALED: {
        // the mode 0 is the number itself, and the file has the sum of another mode and the number below 0
        const double mode = (double)pack_code(pack, item, field->other, fields, at);
        const double number = pack_number(pack, item, field->member);
        pack_float(pack, (mode != 0.0) ? (-mode - number) : number);
        break;
    }
    case REDDO2D_FIELD_TYPED:
        pack_typed(pack, item, found);
        break;
    case REDDO2D_FIELD_GATHERED:
        pack_gathered(pack, item);
        break;
    case REDDO2D_FIELD_MAPS:
        pack_maps(pack, fields, at, found);
        break;
    case REDDO2D_FIELD_OWN:
        spine_pack_varint(pack, spine_pack_placed(pack, field->other, (found != 0u) ? found : item->above));
        break;
    case REDDO2D_FIELD_FOLLOWERS:
        pack_followers(pack, item, field);
        break;
    case REDDO2D_FIELD_JOINED: {
        const unsigned int code = pack_code(pack, item, field->member, fields, at);
        const unsigned int joined = pack_whole(pack, pack_number(pack, item, field->other));
        // the code takes the 4 low bits
        spine_pack_refused(pack, joined > (0xffffffffu >> 4u), REDDO2D_RANGE);
        pack_bytes(pack, code | (joined << 4u), 4u);
        break;
    }
    case REDDO2D_FIELD_NONESSENTIAL:
        spine_pack_byte(pack, pack->essential ? 0u : 1u);
        break;
    case REDDO2D_FIELD_COLOR:
        pack_bytes(pack, pack_color(pack, item, field->member, field, 8u), 4u);
        break;
    case REDDO2D_FIELD_DARK:
        pack_bytes(pack, pack_color(pack, item, field->member, field, 6u), 4u);
        break;
    case REDDO2D_FIELD_RGB:
        pack_bytes(pack, pack_color(pack, item, field->member, field, 6u), 3u);
        break;
    case REDDO2D_FIELD_PLACE: {
        const CfgJsonToken *const token = &pack->json.tokens[found];
        // the empty name of all the global physics constraints is 0, and the first of them is 1
        const embed_bool every = (found != 0u) && (field->more != 0.0) && (token->start == token->end);
        const unsigned int place =
            every ? 0u : pack_place(pack, item, field, found, pack_row(item->rows, field->member));
        spine_pack_varint(pack, every ? 0u : pack_whole(pack, (double)place + field->more));
        break;
    }
    case REDDO2D_FIELD_PLACES:
        pack_places(pack, item, field, found);
        break;
    case REDDO2D_FIELD_SIZE:
        spine_pack_varint(pack, spine_count(&pack->json, found));
        break;
    case REDDO2D_FIELD_COUNTED:
    case REDDO2D_FIELD_COUNTS:
    case REDDO2D_FIELD_FLOATS:
        pack_list_checked(pack, item, field, found);
        if (field->kind == REDDO2D_FIELD_COUNTED)
        {
            spine_pack_varint(pack, spine_count(&pack->json, found));
        }
        pack_numbers(pack, found, field->kind == REDDO2D_FIELD_FLOATS);
        break;
    case REDDO2D_FIELD_VERTICES:
    case REDDO2D_FIELD_SKINNED:
        pack_vertices(pack, item, found, field->kind == REDDO2D_FIELD_SKINNED);
        break;
    case REDDO2D_FIELD_RECORD:
    case REDDO2D_FIELD_RECORDS:
        pack_nested(pack, field, found, field->kind == REDDO2D_FIELD_RECORDS);
        break;
    case REDDO2D_FIELD_CURVE:
    case REDDO2D_FIELD_HANDLES:
        pack_curve(pack, item, field->kind == REDDO2D_FIELD_CURVE);
        break;
    case REDDO2D_FIELD_STRINGS:
        pack_strings(pack);
        break;
    case REDDO2D_FIELD_TIMELINES:
        spine_pack_varint(pack, spine_pack_timelines_counted(pack, item->node));
        break;
    default:
        pack_scalar(pack, item, field);
        break;
    }
}

// whether the member `member` is there in the record `item` or in its event, and is not an empty list
static embed_bool pack_held(const SpinePack *pack, const SpinePackItem *item, const char *member)
{
    const unsigned int own = pack_member(pack, item->node, member);
    const unsigned int found = (own != 0u) ? own : pack_member(pack, item->base, member);
    const CfgJsonToken *const token = &pack->json.tokens[found];
    return (found != 0u) && ((token->type != CFG_JSON_ARRAY) || (token->count != 0u));
}

void spine_pack_fields(SpinePack *pack, SpineRules fields, SpinePackItem *item)
{
    unsigned int at = 0u;
    while ((pack->answer == REDDO2D_READ) && (at < fields.count))
    {
        const Reddo2dRule *const rule = &fields.rows[at];
        if (rule->statement == REDDO2D_RULE_FLAG)
        {
            // the flags with no field between them are one byte, and the codes of a flag stand after it
            pack->flags = 0u;
            while ((at < fields.count) && (fields.rows[at].statement != REDDO2D_RULE_FIELD))
            {
                const embed_bool out = pack->essential && (fields.rows[at].nonessential != 0u);
                const embed_bool flag = (fields.rows[at].statement == REDDO2D_RULE_FLAG) && !out;
                pack->flags |= flag ? pack_flag(pack, item, fields, at) : 0u;
                at += 1u;
            }
            spine_pack_byte(pack, pack->flags);
            continue;
        }
        const embed_bool left_out = pack->essential && (rule->nonessential != 0u);
        const embed_bool field = (rule->statement == REDDO2D_RULE_FIELD) && !left_out;
        const embed_bool flagged = (pack->flags & rule->bits) == rule->bits;
        const embed_bool with = (rule->from[0] == '\0') || pack_held(pack, item, rule->from);
        if (field && flagged && with && ((rule->first != 0u) || !item->first))
        {
            pack_field(pack, fields, at, item);
        }
        at += 1u;
    }
}
