// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine_skin.c: the skins of an import of Spine, and their attachments. Up to version 3.7 the skins are an object of
// skins by name. From version 3.8 they are a list, and each skin names its bones and its constraints. The ruleset of
// the version gives the members of each type of attachment, and its lists are the body of the attachment
// (spine_rule.c).
//
// A list of vertices with weights is longer than two numbers for each vertex. Each of its vertices is the count of its
// bones, then a group for each bone. A group is the place of the bone in the order of the file, x, y and the weight
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "png_art.h"
#include "spine_internal.h"

// the most that a number of a sequence of images is in the import, far inside an unsigned int
#define SPINE_SEQUENCE_MOST 1000000.0

// the keys of an attachment that the import reads on its own, and not on the line of its rows
static const char *const s_attachment_own[] = {"type", "path", "slot", "count"};

// The vertices with weights of the array `array` put on the lines of `vertices`, one vertex on each line. The answer is
// REDDO2D_READ, a refusal of a read, or REDDO2D_RANGE for a count of bones or a bone past its bound
static unsigned int spine_weights_put(SpineImport *import, unsigned int array)
{
    const SpineRecord *const bones = import->records[SPINE_BONES];
    const unsigned int count = spine_count(import, array);
    unsigned int element = array + 1u;
    unsigned int at = 0u;
    unsigned int answer = REDDO2D_READ;
    while ((answer == REDDO2D_READ) && (at < count))
    {
        double bone_count = 0.0;
        answer = spine_number(import, element, EMBED_NULL, &bone_count);
        // The bounds come first, and so each cast to unsigned int holds the count. REDDO2D_VERTEX_BONES is a whole
        // number that a double holds exactly
        const embed_bool whole = (bone_count >= 1.0) && (bone_count <= (double)REDDO2D_VERTEX_BONES) &&
                                 (bone_count == (double)(unsigned int)bone_count) &&
                                 ((at + 1u + (4u * (unsigned int)bone_count)) <= count);
        answer = ((answer == REDDO2D_READ) && !whole) ? REDDO2D_RANGE : answer;
        mmgr_line_put(import->out, "vertices");
        spine_number_put(import->out, bone_count);
        element = import->tokens[element].next;
        at += 1u;
        // the count of the bones is whole from 1 to REDDO2D_VERTEX_BONES where the answer is REDDO2D_READ
        for (unsigned int bone = 0u; (answer == REDDO2D_READ) && (bone < (unsigned int)bone_count); bone += 1u)
        {
            double values[4] = {0.0, 0.0, 0.0, 0.0};
            for (unsigned int value = 0u; (answer == REDDO2D_READ) && (value < SPINE_ROWS(values)); value += 1u)
            {
                answer = spine_number(import, element, EMBED_NULL, &values[value]);
                element = import->tokens[element].next;
            }
            // The bounds come first, and so the cast to unsigned int holds the place. A count of the bones below
            // REDDO2D_BONES is a whole number that a double holds exactly
            const embed_bool placed = (values[0] >= 0.0) && (values[0] < (double)import->counts[SPINE_BONES]) &&
                                      (values[0] == (double)(unsigned int)values[0]);
            answer = ((answer == REDDO2D_READ) && !placed) ? REDDO2D_RANGE : answer;
            // the place of the bone is whole and below the count of the bones where the answer is REDDO2D_READ
            const unsigned int order = (answer == REDDO2D_READ) ? (unsigned int)values[0] : 0u;
            spine_word_put(import->out,
                           (answer == REDDO2D_READ) ? bones[import->orders[SPINE_BONES][order]].chain : "");
            spine_number_put(import->out, values[1]);
            spine_number_put(import->out, -values[2]);
            spine_number_put(import->out, values[3]);
            at += 4u;
        }
        mmgr_line_ch(import->out, '\n');
    }
    return answer;
}

// The vertices of the attachment `node` by the rule `list`. The attachment has `values` numbers for its vertices where
// they have no weights. The answer is REDDO2D_READ, or a refusal
static unsigned int spine_vertices_put(SpineImport *import, unsigned int node, const Reddo2dRule *list,
                                       unsigned int values)
{
    const unsigned int vertices = spine_ruled_member(import, node, list);
    const unsigned int count = spine_count(import, vertices);
    import->node = (vertices == 0u) ? node : vertices;
    if (vertices == 0u)
    {
        return REDDO2D_WORD_COUNT;
    }
    return (count == values) ? spine_list_put(import, list->key, vertices, 0u, count, SPINE_FLIP_ODD, list->scale)
                             : spine_weights_put(import, vertices);
}

// The body of the attachment `node`, which is each list of its rules `rules`, and its `end`. A type with no list has no
// body. A type with a count of its vertices has two numbers for each, and a mesh has as many as its uvs. The answer is
// REDDO2D_READ, or a refusal
static unsigned int spine_body_put(SpineImport *import, unsigned int node, SpineRules rules)
{
    const Reddo2dRule *const vertices = spine_rule_found(rules, "vertices");
    if (vertices == EMBED_NULL)
    {
        return REDDO2D_READ;
    }
    const Reddo2dRule *const counted = spine_rule_found(rules, "count");
    double count = 0.0;
    unsigned int answer = spine_number(import, spine_ruled_member(import, node, counted), EMBED_NULL, &count);
    // A list of vertices holds two numbers for each vertex at least. The count of a list is an unsigned int, and a
    // double holds it exactly
    const double held = (double)spine_count(import, spine_ruled_member(import, node, vertices));
    answer = ((answer == REDDO2D_READ) && ((count < 0.0) || ((2.0 * count) > held))) ? REDDO2D_RANGE : answer;
    // the count of the vertices is far inside an unsigned int where the answer is REDDO2D_READ
    const unsigned int numbers = (answer == REDDO2D_READ) ? (2u * (unsigned int)count) : 0u;
    const unsigned int values =
        (counted != EMBED_NULL) ? numbers : spine_count(import, spine_key_member(import, node, rules, "uvs"));
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < rules.count); at += 1u)
    {
        const Reddo2dRule *const list = &rules.rows[at];
        if (list->statement != REDDO2D_RULE_LIST)
        {
            continue;
        }
        const unsigned int array = spine_ruled_member(import, node, list);
        // a file can leave out a list that the editor of Spine alone reads, such as the edges
        answer = (list == vertices) ? spine_vertices_put(import, node, list, values)
                                    : spine_list_put(import, list->key, array, 0u, spine_count(import, array),
                                                     SPINE_FLIP_NONE, list->scale);
    }
    mmgr_line_put(import->out, "end\n");
    return answer;
}

// The place of the record of the type of the attachment `node` in the ruleset into `record`. The answer is
// REDDO2D_READ, a refusal of a read, or REDDO2D_UNKNOWN for a type or a member that the format does not hold
static unsigned int spine_type_read(SpineImport *import, unsigned int node, unsigned int *record)
{
    char word[REDDO2D_CHAIN_BYTES];
    const SpineRules first = spine_record_rules(import, spine_ruled(import, "attachment", EMBED_NULL));
    const Reddo2dRule *const type = spine_rule_found(first, "type");
    unsigned int answer =
        spine_text(import, spine_ruled_member(import, node, type), EMBED_NULL, SPINE_NAME, word, REDDO2D_CHAIN_BYTES);
    const char *const bare = (type != EMBED_NULL) ? type->fallback_word : "";
    *record = spine_ruled(import, "attachment", (word[0] != '\0') ? word : bare);
    answer = ((answer == REDDO2D_READ) && (*record == REDDO2D_NONE)) ? REDDO2D_UNKNOWN : answer;
    return (answer == REDDO2D_READ) ? spine_refused(import, node, spine_record_rules(import, *record)) : answer;
}

// the part of the image `name` of Spine into `part`. The answer is REDDO2D_READ, or a refusal of the name of the file
static unsigned int spine_image_part(const char *name, Reddo2dPngPart *part)
{
    char file[REDDO2D_CHAIN_BYTES];
    const unsigned int answer = EMBED_CALL(reddo2d_spine.image_named, Reddo2dSpineCfg, .name = name, .file_out = file);
    return (answer == REDDO2D_READ) ? spine_file_part(file, part) : answer;
}

// The keys of the sequence `sequence` put on the line, and the part of each of its images on the images of the import.
// An image has the name `name` and its number. The answer is REDDO2D_READ, or a refusal
static unsigned int spine_images_put(SpineImport *import, unsigned int sequence, const char *name)
{
    static const char *const s_numbers[3] = {"count", "start", "digits"};
    const SpineRules rules = spine_record_rules(import, spine_ruled(import, "sequence", EMBED_NULL));
    double numbers[3] = {0.0, 0.0, 0.0};
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < SPINE_ROWS(s_numbers)); at += 1u)
    {
        const Reddo2dRule *const rule = spine_rule_found(rules, s_numbers[at]);
        numbers[at] = (rule != EMBED_NULL) ? rule->fallback : 0.0;
        answer = spine_number(import, spine_ruled_member(import, sequence, rule), EMBED_NULL, &numbers[at]);
        // the read of the text holds each of the three to its own bound
        answer = ((answer == REDDO2D_READ) && ((numbers[at] < 0.0) || (numbers[at] > SPINE_SEQUENCE_MOST)))
                     ? REDDO2D_RANGE
                     : answer;
    }
    answer = (answer == REDDO2D_READ) ? spine_rules_put(import, sequence, rules, EMBED_NULL, 0u) : answer;
    // the bound above holds each number inside an unsigned int
    const unsigned int count = (answer == REDDO2D_READ) ? (unsigned int)numbers[0] : 0u;
    const unsigned int digits = (answer == REDDO2D_READ) ? (unsigned int)numbers[2] : 0u;
    for (unsigned int at = 0u;
         (answer == REDDO2D_READ) && (import->parts != EMBED_NULL) && (at < count) && (at < REDDO2D_SEQUENCE_IMAGES);
         at += 1u)
    {
        char image[REDDO2D_CHAIN_BYTES];
        VerbaLinea line = mmgr_line_over(image, EMBED_SIZEOF(image));
        mmgr_line_put(&line, name);
        mmgr_line_decimal(&line, (unsigned int)numbers[1] + at, (digits != 0u) ? digits : 1u);
        Reddo2dPngPart part;
        answer = (mmgr_line_finish(&line) != 0u) ? spine_image_part(image, &part) : REDDO2D_TEXT_LONG;
        if (answer == REDDO2D_READ)
        {
            mmgr_line_put(&import->parts->line, part.name);
            mmgr_line_ch(&import->parts->line, '\n');
        }
    }
    return answer;
}

// The image of the attachment `node` of the name `name`. The rule `path` gives it as the `path` of the attachment, else
// its `name`. Else it is the name of the attachment. Its chain is the part of the file that reddo2d_spine_image_named
// gives it (png_art.h). The key `path` goes on the line where that chain is not the name of the attachment.
//
// The chain also goes on the images of the import, or the chain of each image of the sequence `sequence`, 0 for none.
// The answer is REDDO2D_READ, a refusal of spine_text, or a refusal of the name of the file
static unsigned int spine_image_put(SpineImport *import, unsigned int node, const Reddo2dRule *path, const char *name,
                                    unsigned int sequence)
{
    char image[REDDO2D_CHAIN_BYTES];
    unsigned int answer =
        spine_text(import, spine_ruled_member(import, node, path), EMBED_NULL, SPINE_NAME, image, REDDO2D_CHAIN_BYTES);
    const char *const own = (image[0] != '\0') ? image : name;
    Reddo2dPngPart part;
    answer = (answer == REDDO2D_READ) ? spine_image_part(own, &part) : answer;
    if ((answer == REDDO2D_READ) &&
        !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = part.name, .other = name, .cap = REDDO2D_CHAIN_BYTES))
    {
        mmgr_line_put(import->out, " path");
        spine_word_put(import->out, part.name);
    }
    if ((answer == REDDO2D_READ) && (sequence != 0u))
    {
        return spine_images_put(import, sequence, own);
    }
    if ((answer == REDDO2D_READ) && (import->parts != EMBED_NULL))
    {
        mmgr_line_put(&import->parts->line, part.name);
        mmgr_line_ch(&import->parts->line, '\n');
    }
    return answer;
}

// The node of the sequence of images of the attachment `node`, 0 for none. A sequence can be there as `false` or `null`
static unsigned int spine_sequence_found(const SpineImport *import, unsigned int node)
{
    const unsigned int sequence = spine_record_member(import, node, spine_ruled(import, "sequence", EMBED_NULL));
    const CfgJsonType kind = import->tokens[sequence].type;
    return ((kind == CFG_JSON_FALSE) || (kind == CFG_JSON_NULL)) ? 0u : sequence;
}

// The attachment of the member `key` of the `slot` record `slot`, with its keys and its body. From version 4.3, a
// linked mesh can name the `slot` of its mesh. The answer is REDDO2D_READ, or a refusal
static unsigned int spine_attachment_written(SpineImport *import, const SpineRecord *slot, unsigned int key)
{
    const unsigned int node = key + 1u;
    char name[REDDO2D_CHAIN_BYTES];
    unsigned int record = REDDO2D_NONE;
    unsigned int answer = spine_text(import, key, EMBED_NULL, SPINE_NAME, name, REDDO2D_CHAIN_BYTES);
    answer = (answer == REDDO2D_READ) ? spine_type_read(import, node, &record) : answer;
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    const SpineRules rules = spine_record_rules(import, record);
    const unsigned int sequence = spine_sequence_found(import, node);
    const unsigned int across = spine_key_member(import, node, rules, "slot");
    unsigned int other = REDDO2D_NONE;
    answer = (across != 0u) ? spine_record_named(import, across, EMBED_NULL, SPINE_SLOTS, &other) : answer;
    // a chain and a name are below REDDO2D_CHAIN_BYTES bytes
    const unsigned int length =
        (unsigned int)(EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = slot->chain, .cap = REDDO2D_CHAIN_BYTES) +
                       EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = REDDO2D_CHAIN_BYTES));
    answer = ((answer == REDDO2D_READ) && ((length + 1u) >= REDDO2D_CHAIN_BYTES)) ? REDDO2D_TEXT_LONG : answer;
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    mmgr_line_put(import->out, "attachment ");
    mmgr_line_put(import->out, slot->chain);
    mmgr_line_ch(import->out, '.');
    mmgr_line_put(import->out, name);
    spine_word_put(import->out, import->rules->records[record].type);
    answer = spine_rules_put(import, node, rules, s_attachment_own, SPINE_ROWS(s_attachment_own));
    if ((other != REDDO2D_NONE) && (&import->records[SPINE_SLOTS][other] != slot))
    {
        mmgr_line_put(import->out, " slot");
        spine_word_put(import->out, import->records[SPINE_SLOTS][other].chain);
    }
    const Reddo2dRule *const path = spine_rule_found(rules, "path");
    answer = ((answer == REDDO2D_READ) && (path != EMBED_NULL)) ? spine_image_put(import, node, path, name, sequence)
                                                                : answer;
    mmgr_line_ch(import->out, '\n');
    return (answer == REDDO2D_READ) ? spine_body_put(import, node, rules) : answer;
}

// The skin of the name at the member `key`, with the attachments of the object `attachments`. From version 3.8, the
// skin `skin` names its bones and its constraints. The answer is REDDO2D_READ, or a refusal
static unsigned int spine_skin_written(SpineImport *import, unsigned int key, unsigned int skin,
                                       unsigned int attachments)
{
    char name[REDDO2D_CHAIN_BYTES];
    const SpineRules rules = spine_record_rules(import, spine_ruled(import, "skin", EMBED_NULL));
    unsigned int answer = spine_text(import, key, EMBED_NULL, SPINE_NAME, name, REDDO2D_CHAIN_BYTES);
    answer = ((answer == REDDO2D_READ) && (skin != 0u)) ? spine_refused(import, skin, rules) : answer;
    mmgr_line_put(import->out, "skin");
    spine_word_put(import->out, name);
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (skin != 0u) && (at < rules.count); at += 1u)
    {
        // the lists of a skin are its rows, and an empty list puts no key
        const Reddo2dRule *const rule = &rules.rows[at];
        const embed_bool listed = (rule->statement == REDDO2D_RULE_ROW) &&
                                  (spine_count(import, spine_ruled_member(import, skin, rule)) != 0u);
        answer = listed ? spine_rule_put(import, skin, rule) : answer;
    }
    mmgr_line_ch(import->out, '\n');
    unsigned int slot_key = attachments + 1u;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < spine_count(import, attachments)); at += 1u)
    {
        unsigned int place = 0u;
        answer = spine_record_named(import, slot_key, EMBED_NULL, SPINE_SLOTS, &place);
        const unsigned int entries = slot_key + 1u;
        unsigned int entry = entries + 1u;
        for (unsigned int entry_at = 0u; (answer == REDDO2D_READ) && (entry_at < spine_count(import, entries));
             entry_at += 1u)
        {
            answer = spine_attachment_written(import, &import->records[SPINE_SLOTS][place], entry);
            entry = import->tokens[entry + 1u].next;
        }
        slot_key = import->tokens[entries].next;
    }
    mmgr_line_put(import->out, "end\n");
    return answer;
}

// The skins of the import: the node that holds them, the record of an attachment, and the rule of the name of a skin. A
// ruleset with no such rule holds the skins as an object by name
typedef struct
{
    unsigned int node;
    unsigned int attachment;
    const Reddo2dRule *name;
} SpineSkins;

// the skins of the import, as above
static SpineSkins spine_skins_found(const SpineImport *import)
{
    const unsigned int record = spine_ruled(import, "skin", EMBED_NULL);
    const SpineSkins skins = {spine_record_member(import, 0u, record), spine_ruled(import, "attachment", EMBED_NULL),
                              spine_rule_found(spine_record_rules(import, record), "chain")};
    return skins;
}

unsigned int spine_skins_written(SpineImport *import)
{
    const SpineSkins found = spine_skins_found(import);
    const unsigned int skins = found.node;
    const embed_bool listed = found.name != EMBED_NULL;
    unsigned int element = skins + 1u;
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < spine_count(import, skins)); at += 1u)
    {
        // a skin of the list gives its name, and a skin of the object is the value after its name
        const unsigned int name = listed ? spine_ruled_member(import, element, found.name) : element;
        import->node = element;
        answer = (name == 0u) ? REDDO2D_NAME_UNKNOWN : REDDO2D_READ;
        answer =
            (answer == REDDO2D_READ)
                ? spine_skin_written(import, name, listed ? element : 0u,
                                     listed ? spine_record_member(import, element, found.attachment) : (element + 1u))
                : answer;
        element = listed ? import->tokens[element].next : import->tokens[element + 1u].next;
    }
    return answer;
}

// The members of each attachment of the object `attachments` of a skin, by its type. The import wrote each attachment
// before this walk, and so each type and each entry reads
static void spine_attachments_members(SpineImport *import, unsigned int attachments)
{
    static const char *const s_sequence[] = {"sequence"};
    const unsigned int first = spine_ruled(import, "attachment", EMBED_NULL);
    SpineMembers known = {{EMBED_NULL, 0u}, {EMBED_NULL}, 0u};
    spine_members_gathered(import, s_sequence, SPINE_ROWS(s_sequence), &known);
    unsigned int slot_key = attachments + 1u;
    for (unsigned int at = 0u; at < spine_count(import, attachments); at += 1u)
    {
        const unsigned int entries = slot_key + 1u;
        unsigned int entry = entries + 1u;
        for (unsigned int entry_at = 0u; entry_at < spine_count(import, entries); entry_at += 1u)
        {
            unsigned int record = REDDO2D_NONE;
            if (spine_type_read(import, entry + 1u, &record) == REDDO2D_READ)
            {
                known.rules = spine_record_rules(import, record);
                // the records of the types of an attachment stand one after the other in a ruleset
                spine_members_walked(import, SPINE_MEMBERS_ATTACHMENT + (record - first), entry + 1u, &known);
            }
            entry = import->tokens[entry + 1u].next;
        }
        slot_key = import->tokens[entries].next;
    }
}

void spine_skins_members(SpineImport *import)
{
    static const char *const s_attachment[] = {"attachment"};
    SpineMembers known = {spine_record_rules(import, spine_ruled(import, "skin", EMBED_NULL)), {EMBED_NULL}, 0u};
    spine_members_gathered(import, s_attachment, SPINE_ROWS(s_attachment), &known);
    const SpineSkins found = spine_skins_found(import);
    const unsigned int skins = found.node;
    const embed_bool listed = found.name != EMBED_NULL;
    unsigned int element = skins + 1u;
    for (unsigned int at = 0u; at < spine_count(import, skins); at += 1u)
    {
        if (listed)
        {
            spine_members_walked(import, SPINE_MEMBERS_SKIN, element, &known);
        }
        spine_attachments_members(import,
                                  listed ? spine_record_member(import, element, found.attachment) : (element + 1u));
        element = listed ? import->tokens[element].next : import->tokens[element + 1u].next;
    }
}
