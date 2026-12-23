// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine_skin.c: the skins of an import of Spine, and their attachments. Up to version 3.7 the skins are an object of
// skins by name. From version 3.8 they are a list, and each skin names its bones and its constraints. A static table
// gives the keys and the body of each type of attachment, as the read of a skeleton gives them (skeleton_attachment.c).
//
// A list of vertices with weights is longer than two numbers for each vertex. Each of its vertices is the count of its
// bones, then a group for each bone. A group is the place of the bone in the order of the file, x, y and the weight
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "png_art.h"
#include "spine_internal.h"

// The bodies of the attachments: none, the vertices of a polygon, the lists of a mesh, and the lists of a path
#define SPINE_BODY_NONE 0u
#define SPINE_BODY_POLYGON 1u
#define SPINE_BODY_MESH 2u
#define SPINE_BODY_PATH 3u

// The numbers of the lists of a body that change sign: the y of each vertex, at the odd places
#define SPINE_FLIP_ODD 1u

// the rows of the keys of each type of attachment, but the `path` of an image (spine_image_put)
static const SpineRow s_region_rows[] = {{"x", "x", SPINE_ROW_NUMBER, 0u, 0.0},
                                         {"y", "y", SPINE_ROW_NUMBER, SPINE_ROW_NEGATE, 0.0},
                                         {"rotation", "rotation", SPINE_ROW_NUMBER, SPINE_ROW_NEGATE, 0.0},
                                         {"scaleX", "scaleX", SPINE_ROW_NUMBER, 0u, 1.0},
                                         {"scaleY", "scaleY", SPINE_ROW_NUMBER, 0u, 1.0},
                                         {"width", "width", SPINE_ROW_NUMBER, 0u, 0.0},
                                         {"height", "height", SPINE_ROW_NUMBER, 0u, 0.0},
                                         {"color", "color", SPINE_ROW_WORD, 0u, 0.0}};
static const SpineRow s_color_rows[] = {{"color", "color", SPINE_ROW_WORD, 0u, 0.0}};
static const SpineRow s_mesh_rows[] = {{"width", "width", SPINE_ROW_NUMBER, 0u, 0.0},
                                       {"height", "height", SPINE_ROW_NUMBER, 0u, 0.0},
                                       {"color", "color", SPINE_ROW_WORD, 0u, 0.0},
                                       {"hull", "hull", SPINE_ROW_NUMBER, 0u, 0.0}};
static const SpineRow s_linked_rows[] = {
    {"parent", "parent", SPINE_ROW_WORD, 0u, 0.0},     {"source", "parent", SPINE_ROW_WORD, 0u, 0.0},
    {"skin", "skin", SPINE_ROW_WORD, 0u, 0.0},         {"timelines", "timelines", SPINE_ROW_TRUTH, 0u, 1.0},
    {"deform", "timelines", SPINE_ROW_TRUTH, 0u, 1.0}, {"width", "width", SPINE_ROW_NUMBER, 0u, 0.0},
    {"height", "height", SPINE_ROW_NUMBER, 0u, 0.0},   {"color", "color", SPINE_ROW_WORD, 0u, 0.0}};
static const SpineRow s_path_rows[] = {{"closed", "closed", SPINE_ROW_TRUTH, 0u, 0.0},
                                       {"constantSpeed", "constantSpeed", SPINE_ROW_TRUTH, 0u, 1.0},
                                       {"color", "color", SPINE_ROW_WORD, 0u, 0.0}};
static const SpineRow s_point_rows[] = {{"x", "x", SPINE_ROW_NUMBER, 0u, 0.0},
                                        {"y", "y", SPINE_ROW_NUMBER, SPINE_ROW_NEGATE, 0.0},
                                        {"rotation", "rotation", SPINE_ROW_NUMBER, SPINE_ROW_NEGATE, 0.0},
                                        {"color", "color", SPINE_ROW_WORD, 0u, 0.0}};
static const SpineRow s_clipping_rows[] = {{"end", "end", SPINE_ROW_SLOT, 0u, 0.0},
                                           {"color", "color", SPINE_ROW_WORD, 0u, 0.0}};

// A type of attachment. It holds its word in Spine and in the format, the rows of its keys and their count, and its
// body. Last is whether it takes the name of its image from its own name
typedef struct
{
    const char *word;
    const SpineRow *rows;
    unsigned int rows_count;
    unsigned int body;
    embed_bool imaged;
} SpineType;

#define SPINE_TYPES 7u
static const SpineType s_types[SPINE_TYPES] = {
    {"region", s_region_rows, SPINE_ROWS(s_region_rows), SPINE_BODY_NONE, EMBED_TRUE},
    {"boundingbox", s_color_rows, SPINE_ROWS(s_color_rows), SPINE_BODY_POLYGON, EMBED_FALSE},
    {"mesh", s_mesh_rows, SPINE_ROWS(s_mesh_rows), SPINE_BODY_MESH, EMBED_TRUE},
    {"linkedmesh", s_linked_rows, SPINE_ROWS(s_linked_rows), SPINE_BODY_NONE, EMBED_TRUE},
    {"path", s_path_rows, SPINE_ROWS(s_path_rows), SPINE_BODY_PATH, EMBED_FALSE},
    {"point", s_point_rows, SPINE_ROWS(s_point_rows), SPINE_BODY_NONE, EMBED_FALSE},
    {"clipping", s_clipping_rows, SPINE_ROWS(s_clipping_rows), SPINE_BODY_POLYGON, EMBED_FALSE}};

// The members of an attachment that the format does not hold where they are true or given. They are a sequence of
// images, and a clip that is convex or that clips the outside
static const char *const s_refused[3] = {"sequence", "convex", "inverse"};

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
        answer = spine_number(import, element, NULL, &bone_count);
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
                answer = spine_number(import, element, NULL, &values[value]);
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

// The vertices of the attachment `node`, which has `values` numbers for its vertices where they have no weights. The
// answer is REDDO2D_READ, or a refusal
static unsigned int spine_vertices_put(SpineImport *import, unsigned int node, unsigned int values)
{
    const unsigned int vertices = spine_member(import, node, "vertices");
    const unsigned int count = spine_count(import, vertices);
    import->node = (vertices == 0u) ? node : vertices;
    if (vertices == 0u)
    {
        return REDDO2D_WORD_COUNT;
    }
    return (count == values) ? spine_list_put(import, "vertices", vertices, 0u, count, SPINE_FLIP_ODD)
                             : spine_weights_put(import, vertices);
}

// The list `name` of the attachment `node` put on its lines whole, with no change of sign. The answer is REDDO2D_READ,
// or a refusal
static unsigned int spine_whole_put(SpineImport *import, unsigned int node, const char *name)
{
    const unsigned int list = spine_member(import, node, name);
    return spine_list_put(import, name, list, 0u, spine_count(import, list), SPINE_FLIP_NONE);
}

// The edges of the mesh `node` put on their lines, two vertices for each. The editor of Spine alone reads them, and a
// file can leave them out. The answer is REDDO2D_READ, or a refusal
static unsigned int spine_edges_put(SpineImport *import, unsigned int node)
{
    const unsigned int list = spine_member(import, node, "edges");
    return spine_list_put(import, "edges", list, 0u, spine_count(import, list), SPINE_FLIP_HALF);
}

// The body of the attachment `node` of the type `type`, and its `end`. The answer is REDDO2D_READ, or a refusal
static unsigned int spine_body_put(SpineImport *import, unsigned int node, const SpineType *type)
{
    double count = 0.0;
    unsigned int answer = REDDO2D_READ;
    switch (type->body)
    {
    case SPINE_BODY_POLYGON:
    case SPINE_BODY_PATH:
        answer = spine_number(import, node, "vertexCount", &count);
        answer = ((answer == REDDO2D_READ) && (type->body == SPINE_BODY_PATH))
                     ? spine_whole_put(import, node, "lengths")
                     : answer;
        // A list of vertices holds two numbers for each vertex at least. The count of a list is an unsigned int, and a
        // double holds it exactly
        answer =
            ((answer == REDDO2D_READ) &&
             ((count < 0.0) || ((2.0 * count) > (double)spine_count(import, spine_member(import, node, "vertices")))))
                ? REDDO2D_RANGE
                : answer;
        // the count of the vertices is far inside an unsigned int where the answer is REDDO2D_READ
        answer = (answer == REDDO2D_READ) ? spine_vertices_put(import, node, 2u * (unsigned int)count) : answer;
        break;
    case SPINE_BODY_MESH:
        answer = spine_whole_put(import, node, "uvs");
        answer = (answer == REDDO2D_READ) ? spine_whole_put(import, node, "triangles") : answer;
        answer = (answer == REDDO2D_READ) ? spine_edges_put(import, node) : answer;
        answer = (answer == REDDO2D_READ)
                     ? spine_vertices_put(import, node, spine_count(import, spine_member(import, node, "uvs")))
                     : answer;
        break;
    default:
        return REDDO2D_READ;
    }
    mmgr_line_put(import->out, "end\n");
    return answer;
}

// The type of the attachment `node` into `type`. The answer is REDDO2D_READ, a refusal of a read, or REDDO2D_UNKNOWN
// for a type or a member that the format does not hold
static unsigned int spine_type_read(SpineImport *import, unsigned int node, const SpineType **type)
{
    char word[REDDO2D_CHAIN_BYTES];
    unsigned int answer = spine_text(import, node, "type", SPINE_NAME, word, REDDO2D_CHAIN_BYTES);
    *type = (word[0] == '\0') ? &s_types[0] : NULL;
    for (unsigned int at = 0u; at < SPINE_TYPES; at += 1u)
    {
        *type =
            EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word, .other = s_types[at].word, .cap = REDDO2D_CHAIN_BYTES)
                ? &s_types[at]
                : *type;
    }
    answer = ((answer == REDDO2D_READ) && (*type == NULL)) ? REDDO2D_UNKNOWN : answer;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < SPINE_ROWS(s_refused)); at += 1u)
    {
        const unsigned int member = spine_member(import, node, s_refused[at]);
        embed_bool truth = EMBED_TRUE;
        const CfgJsonType kind = import->tokens[member].type;
        answer = ((member != 0u) && ((kind == CFG_JSON_TRUE) || (kind == CFG_JSON_FALSE)))
                     ? spine_truth(import, member, NULL, &truth)
                     : answer;
        import->node = (member != 0u) ? member : import->node;
        answer = ((answer == REDDO2D_READ) && (member != 0u) && truth) ? REDDO2D_UNKNOWN : answer;
    }
    return answer;
}

// The image of the attachment `node` of the name `name`. Spine gives it as the `path` of the attachment, else its
// `name`, else the name of the attachment. Its chain is the part of the file that reddo2d_spine_image_named gives it
// (png_art.h). The key `path` goes on the line where that chain is not the name of the attachment. The answer is
// REDDO2D_READ, a refusal of spine_text, or a refusal of the name of the file
static unsigned int spine_image_put(SpineImport *import, unsigned int node, const char *name)
{
    static const char s_png[] = ".png";
    char image[REDDO2D_CHAIN_BYTES];
    unsigned int answer = spine_text(import, node, "path", SPINE_NAME, image, REDDO2D_CHAIN_BYTES);
    answer = ((answer == REDDO2D_READ) && (image[0] == '\0'))
                 ? spine_text(import, node, "name", SPINE_NAME, image, REDDO2D_CHAIN_BYTES)
                 : answer;
    char file[REDDO2D_CHAIN_BYTES + sizeof(s_png)];
    answer = (answer == REDDO2D_READ) ? EMBED_CALL(reddo2d_spine.image_named, Reddo2dSpineCfg,
                                                   .name = (image[0] != '\0') ? image : name, .file_out = file)
                                      : answer;
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    // The name of the file is below REDDO2D_CHAIN_BYTES bytes, and the end of a PNG is 5 bytes with its zero. Each fits
    // an unsigned int, and the room after the name holds that end
    const unsigned int length =
        (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = file, .cap = REDDO2D_CHAIN_BYTES);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = file + length, .src = s_png, .bytes = sizeof(s_png));
    Reddo2dPngPart part;
    answer = EMBED_CALL(reddo2d_png_art.named, Reddo2dPngArtCfg, .path = file,
                        .length = length + (unsigned int)sizeof(s_png) - 1u, .part_out = &part);
    if ((answer == REDDO2D_READ) &&
        !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = part.name, .other = name, .cap = REDDO2D_CHAIN_BYTES))
    {
        mmgr_line_put(import->out, " path");
        spine_word_put(import->out, part.name);
    }
    return answer;
}

// The attachment of the member `key` of the `slot` record `slot`, with its keys and its body. A linked mesh of version
// 4.3 that names another `slot` is REDDO2D_UNKNOWN. The answer is REDDO2D_READ, or a refusal
static unsigned int spine_attachment_written(SpineImport *import, const SpineRecord *slot, unsigned int key)
{
    const unsigned int node = key + 1u;
    char name[REDDO2D_CHAIN_BYTES];
    char slot_name[REDDO2D_CHAIN_BYTES];
    const SpineType *type = NULL;
    unsigned int answer = spine_text(import, key, NULL, SPINE_NAME, name, REDDO2D_CHAIN_BYTES);
    answer = (answer == REDDO2D_READ) ? spine_type_read(import, node, &type) : answer;
    answer = (answer == REDDO2D_READ) ? spine_text(import, node, "slot", SPINE_NAME, slot_name, REDDO2D_CHAIN_BYTES)
                                      : answer;
    if ((answer == REDDO2D_READ) && (slot_name[0] != '\0') &&
        !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = slot_name, .other = slot->name, .cap = REDDO2D_CHAIN_BYTES))
    {
        answer = REDDO2D_UNKNOWN;
    }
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
    spine_word_put(import->out, type->word);
    answer = spine_rows_put(import, node, type->rows, type->rows_count);
    answer = ((answer == REDDO2D_READ) && type->imaged) ? spine_image_put(import, node, name) : answer;
    mmgr_line_ch(import->out, '\n');
    return (answer == REDDO2D_READ) ? spine_body_put(import, node, type) : answer;
}

// The names of the array `array` put on the line after the key `word`, where it has any. The answer is REDDO2D_READ,
// or a refusal of spine_text
static unsigned int spine_names_put(SpineImport *import, const char *word, unsigned int array)
{
    const unsigned int count = spine_count(import, array);
    unsigned int element = array + 1u;
    unsigned int answer = REDDO2D_READ;
    mmgr_line_put(import->out, (count != 0u) ? " " : "");
    mmgr_line_put(import->out, (count != 0u) ? word : "");
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < count); at += 1u)
    {
        char name[REDDO2D_CHAIN_BYTES];
        answer = spine_text(import, element, NULL, SPINE_NAME, name, REDDO2D_CHAIN_BYTES);
        spine_word_put(import->out, name);
        element = import->tokens[element].next;
    }
    return answer;
}

// The skin of the name at the member `key`, with the attachments of the object `attachments`. From version 3.8, the
// skin `skin` names its bones and its constraints, and a skin with a slider is REDDO2D_UNKNOWN. The answer is
// REDDO2D_READ, or a refusal
static unsigned int spine_skin_written(SpineImport *import, unsigned int key, unsigned int skin,
                                       unsigned int attachments)
{
    static const char *const s_lists[4] = {"ik", "transform", "path", "physics"};
    char name[REDDO2D_CHAIN_BYTES];
    unsigned int answer = spine_text(import, key, NULL, SPINE_NAME, name, REDDO2D_CHAIN_BYTES);
    const unsigned int slider = (skin == 0u) ? 0u : spine_member(import, skin, "slider");
    import->node = (slider != 0u) ? slider : import->node;
    answer = ((answer == REDDO2D_READ) && (spine_count(import, slider) != 0u)) ? REDDO2D_UNKNOWN : answer;
    mmgr_line_put(import->out, "skin");
    spine_word_put(import->out, name);
    const SpineRow bones_row = {"bones", "bones", SPINE_ROW_BONES, 0u, 0.0};
    const embed_bool listed = (skin != 0u) && (spine_count(import, spine_member(import, skin, "bones")) != 0u);
    answer = ((answer == REDDO2D_READ) && listed) ? spine_rows_put(import, skin, &bones_row, 1u) : answer;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (skin != 0u) && (at < SPINE_ROWS(s_lists)); at += 1u)
    {
        answer = spine_names_put(import, s_lists[at], spine_member(import, skin, s_lists[at]));
    }
    mmgr_line_ch(import->out, '\n');
    unsigned int slot_key = attachments + 1u;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < spine_count(import, attachments)); at += 1u)
    {
        unsigned int place = 0u;
        answer = spine_record_named(import, slot_key, NULL, SPINE_SLOTS, &place);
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

unsigned int spine_skins_written(SpineImport *import)
{
    const unsigned int skins = spine_member(import, 0u, "skins");
    const embed_bool listed = import->version >= SPINE_VERSION(3u, 8u);
    unsigned int element = skins + 1u;
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < spine_count(import, skins)); at += 1u)
    {
        // a skin of the list gives its name, and a skin of the object is the value after its name
        const unsigned int name = listed ? spine_member(import, element, "name") : element;
        import->node = element;
        answer = (name == 0u) ? REDDO2D_NAME_UNKNOWN : REDDO2D_READ;
        answer = (answer == REDDO2D_READ)
                     ? spine_skin_written(import, name, listed ? element : 0u,
                                          listed ? spine_member(import, element, "attachments") : (element + 1u))
                     : answer;
        element = listed ? import->tokens[element].next : import->tokens[element + 1u].next;
    }
    return answer;
}

// the members of an attachment that no row has, for each body, and the members of a skin
static const char *const s_plain_more[] = {"type", "name", "path", "slot", "sequence", "convex", "inverse"};
static const char *const s_polygon_more[] = {"type",   "name",    "path",     "slot",       "sequence",
                                             "convex", "inverse", "vertices", "vertexCount"};
static const char *const s_mesh_more[] = {"type",    "name", "path",      "slot",  "sequence", "convex",
                                          "inverse", "uvs",  "triangles", "edges", "vertices"};
static const char *const s_path_more[] = {"type",   "name",    "path",     "slot",        "sequence",
                                          "convex", "inverse", "vertices", "vertexCount", "lengths"};
static const char *const s_skin_more[] = {"name", "bones",   "ik",     "transform",
                                          "path", "physics", "slider", "attachments"};

// The members of each attachment of the object `attachments` of a skin, by its type. The import wrote each attachment
// before this walk, and so each type and each entry reads
static void spine_attachments_members(SpineImport *import, unsigned int attachments)
{
    static const SpineMembers s_bodies[SPINE_BODY_PATH + 1u] = {{NULL, 0u, s_plain_more, SPINE_ROWS(s_plain_more)},
                                                                {NULL, 0u, s_polygon_more, SPINE_ROWS(s_polygon_more)},
                                                                {NULL, 0u, s_mesh_more, SPINE_ROWS(s_mesh_more)},
                                                                {NULL, 0u, s_path_more, SPINE_ROWS(s_path_more)}};
    unsigned int slot_key = attachments + 1u;
    for (unsigned int at = 0u; at < spine_count(import, attachments); at += 1u)
    {
        const unsigned int entries = slot_key + 1u;
        unsigned int entry = entries + 1u;
        for (unsigned int entry_at = 0u; entry_at < spine_count(import, entries); entry_at += 1u)
        {
            const SpineType *type = NULL;
            if (spine_type_read(import, entry + 1u, &type) == REDDO2D_READ)
            {
                SpineMembers known = s_bodies[type->body];
                known.rows = type->rows;
                known.rows_count = type->rows_count;
                // the type is a row of s_types, and its place there is below SPINE_TYPES
                spine_members_walked(import, SPINE_MEMBERS_ATTACHMENT + (unsigned int)(type - s_types), entry + 1u,
                                     &known);
            }
            entry = import->tokens[entry + 1u].next;
        }
        slot_key = import->tokens[entries].next;
    }
}

void spine_skins_members(SpineImport *import)
{
    static const SpineMembers s_skin = {NULL, 0u, s_skin_more, SPINE_ROWS(s_skin_more)};
    const unsigned int skins = spine_member(import, 0u, "skins");
    const embed_bool listed = import->version >= SPINE_VERSION(3u, 8u);
    unsigned int element = skins + 1u;
    for (unsigned int at = 0u; at < spine_count(import, skins); at += 1u)
    {
        if (listed)
        {
            spine_members_walked(import, SPINE_MEMBERS_SKIN, element, &s_skin);
        }
        spine_attachments_members(import, listed ? spine_member(import, element, "attachments") : (element + 1u));
        element = listed ? import->tokens[element].next : import->tokens[element + 1u].next;
    }
}
