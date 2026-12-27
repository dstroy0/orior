// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine_binary_skin.c: the skins of the binary of Spine, and their attachments. The first skin is the default one, and
// it has no name in the file. Up to version 4.1 an attachment gives each of its values. From version 4.2 its first byte
// holds its type and the flags of the values that it gives
#include "spine_binary_internal.h"

// the types of an attachment, as the file numbers them, and their words in the JSON
#define SPINE_ATTACHMENT_REGION 0u
#define SPINE_ATTACHMENT_BOUNDINGBOX 1u
#define SPINE_ATTACHMENT_MESH 2u
#define SPINE_ATTACHMENT_LINKEDMESH 3u
#define SPINE_ATTACHMENT_PATH 4u
#define SPINE_ATTACHMENT_POINT 5u
#define SPINE_ATTACHMENT_CLIPPING 6u
static const char *const s_types[] = {"region", "boundingbox", "mesh", "linkedmesh", "path", "point", "clipping"};

// the colors that the editor of Spine gives an attachment of a type that draws no image
#define SPINE_COLOR_WHITE 0xffffffffu
#define SPINE_COLOR_BOUNDINGBOX 0x60f000ffu
#define SPINE_COLOR_PATH 0xff7f00ffu
#define SPINE_COLOR_POINT 0xf1f100ffu
#define SPINE_COLOR_CLIPPING 0xce3a3affu

// the flags of an attachment of version 4.2 and later: its name, its path, its color, and the images of a sequence
#define SPINE_FLAG_NAME 8u
#define SPINE_FLAG_PATH 16u
#define SPINE_FLAG_COLOR 32u
#define SPINE_FLAG_SEQUENCE 64u
#define SPINE_FLAG_LAST 128u

// the numbers of a bone of a vertex: its x, its y and its weight
#define SPINE_WEIGHT_NUMBERS 3u

// whether the file gives an attachment by its flags
static embed_bool binary_flagged(const SpineBinary *binary)
{
    return binary->version >= SPINE_VERSION(4u, 2u);
}

// The sequence of images of an attachment. It has the count of the images and the number of the first. Then come the
// digits of a number and the image of the setup pose. Version 4.1 gives a truth for a sequence, and a later version a
// flag
static void binary_sequence_put(SpineBinary *binary, unsigned int flags)
{
    embed_bool given = binary_flagged(binary) && ((flags & SPINE_FLAG_SEQUENCE) != 0u);
    if (binary->version == SPINE_VERSION(4u, 1u))
    {
        given = spine_binary_truth(binary);
    }
    static const char *const s_numbers[] = {"count", "start", "digits", "setup"};
    if (given)
    {
        spine_binary_opened(binary, "sequence", '{');
        for (unsigned int at = 0u; at < SPINE_ROWS(s_numbers); at += 1u)
        {
            spine_binary_number_put(binary, s_numbers[at], (double)spine_binary_count(binary));
        }
        spine_binary_closed(binary, '}');
    }
}

// The path and the color of an image, which the versions from 4.2 give by their flags
static void binary_image_put(SpineBinary *binary, unsigned int flags)
{
    const embed_bool flagged = binary_flagged(binary);
    const unsigned int path = (!flagged || ((flags & SPINE_FLAG_PATH) != 0u)) ? spine_binary_reference(binary) : 0u;
    if (path != 0u)
    {
        spine_binary_text_put(binary, "path", path);
    }
}

// the color of an image, as above
static void binary_tint_put(SpineBinary *binary, unsigned int flags)
{
    const embed_bool given = !binary_flagged(binary) || ((flags & SPINE_FLAG_COLOR) != 0u);
    spine_binary_color_put(binary, "color", given ? spine_binary_word(binary) : SPINE_COLOR_WHITE, 8u,
                           SPINE_COLOR_WHITE);
}

// the color of an attachment with no image, which the file gives with the data of the editor alone
static void binary_mark_color_put(SpineBinary *binary, unsigned int fallback)
{
    if (binary->extra)
    {
        spine_binary_color_put(binary, "color", spine_binary_word(binary), 8u, fallback);
    }
}

// The count of the vertices of an attachment. A vertex takes 8 bytes of the file at least. Thus a count that the bytes
// cannot hold is REDDO2D_UNREAD
static unsigned int binary_vertices_count(SpineBinary *binary)
{
    const unsigned int count = spine_binary_count(binary);
    spine_binary_refused(binary, count > (binary->length / 8u), REDDO2D_UNREAD);
    return (binary->answer == REDDO2D_READ) ? count : 0u;
}

// The `count` vertices of an attachment. A vertex with weights gives the count of its bones, and then the place, the x,
// the y and the weight of each
static void binary_vertices_put(SpineBinary *binary, unsigned int count, embed_bool weighted)
{
    if (!weighted)
    {
        spine_binary_floats_put(binary, "vertices", 2u * count);
        return;
    }
    if (binary->version >= SPINE_VERSION(4u, 3u))
    {
        // the count of the bones of every vertex, which the counts below give again
        (void)spine_binary_count(binary);
    }
    spine_binary_opened(binary, "vertices", '[');
    for (unsigned int at = 0u; (binary->answer == REDDO2D_READ) && (at < count); at += 1u)
    {
        const unsigned int bones = spine_binary_count(binary);
        spine_binary_number_put(binary, EMBED_NULL, (double)bones);
        for (unsigned int bone = 0u; (binary->answer == REDDO2D_READ) && (bone < bones); bone += 1u)
        {
            spine_binary_number_put(binary, EMBED_NULL, (double)spine_binary_count(binary));
            for (unsigned int number = 0u; number < SPINE_WEIGHT_NUMBERS; number += 1u)
            {
                spine_binary_number_put(binary, EMBED_NULL, spine_binary_float(binary));
            }
        }
    }
    spine_binary_closed(binary, ']');
}

// The count of the vertices of an attachment with no image, and then its vertices. Up to version 4.1 a truth after the
// count gives whether they have weights, and from version 4.2 the flag `weighted`. The answer is the count
static unsigned int binary_outline_put(SpineBinary *binary, embed_bool weighted)
{
    const unsigned int count = binary_vertices_count(binary);
    spine_binary_number_put(binary, "vertexCount", (double)count);
    binary_vertices_put(binary, count, binary_flagged(binary) ? weighted : spine_binary_truth(binary));
    return count;
}

// The next `count` ints of a mesh put as the member `name`, or only read where `name` is EMBED_NULL. Each takes 2 bytes
// up to version 4.1, and from version 4.2 it is an int of 7 bits in each byte
static void binary_places_put(SpineBinary *binary, const char *name, unsigned int count)
{
    if (name != EMBED_NULL)
    {
        spine_binary_opened(binary, name, '[');
    }
    for (unsigned int at = 0u; (binary->answer == REDDO2D_READ) && (at < count); at += 1u)
    {
        const unsigned int high = binary_flagged(binary) ? 0u : spine_binary_byte(binary);
        const unsigned int value =
            binary_flagged(binary) ? spine_binary_count(binary) : ((high << 8u) | spine_binary_byte(binary));
        if (name != EMBED_NULL)
        {
            spine_binary_number_put(binary, EMBED_NULL, (double)value);
        }
    }
    if (name != EMBED_NULL)
    {
        spine_binary_closed(binary, ']');
    }
}

// the width and the height of a mesh, which the file gives with the data of the editor alone
static void binary_size_put(SpineBinary *binary)
{
    if (binary->extra)
    {
        spine_binary_float_put(binary, "width", 0.0);
        spine_binary_float_put(binary, "height", 0.0);
    }
}

// The members of a region
static void binary_region_put(SpineBinary *binary, unsigned int flags)
{
    const embed_bool flagged = binary_flagged(binary);
    binary_image_put(binary, flags);
    if (flagged)
    {
        binary_tint_put(binary, flags);
        binary_sequence_put(binary, flags);
    }
    if (!flagged || ((flags & SPINE_FLAG_LAST) != 0u))
    {
        spine_binary_float_put(binary, "rotation", 0.0);
    }
    spine_binary_float_put(binary, "x", 0.0);
    spine_binary_float_put(binary, "y", 0.0);
    spine_binary_float_put(binary, "scaleX", 1.0);
    spine_binary_float_put(binary, "scaleY", 1.0);
    spine_binary_float_put(binary, "width", 0.0);
    spine_binary_float_put(binary, "height", 0.0);
    if (!flagged)
    {
        binary_tint_put(binary, flags);
        binary_sequence_put(binary, flags);
    }
}

// The members of a mesh up to version 4.1
static void binary_mesh_early_put(SpineBinary *binary)
{
    const unsigned int count = binary_vertices_count(binary);
    spine_binary_floats_put(binary, "uvs", 2u * count);
    binary_places_put(binary, "triangles", spine_binary_count(binary));
    binary_vertices_put(binary, count, spine_binary_truth(binary));
    spine_binary_number_put(binary, "hull", (double)spine_binary_count(binary));
    binary_sequence_put(binary, 0u);
}

// The members of a mesh from version 4.2. The hull and the vertices give the count of the triangles
static void binary_mesh_late_put(SpineBinary *binary, unsigned int flags)
{
    binary_sequence_put(binary, flags);
    const unsigned int hull = spine_binary_count(binary);
    spine_binary_number_put(binary, "hull", (double)hull);
    const unsigned int count = binary_vertices_count(binary);
    binary_vertices_put(binary, count, (flags & SPINE_FLAG_LAST) != 0u);
    spine_binary_floats_put(binary, "uvs", 2u * count);
    // the count of the vertices is below the bytes of the file, and so twice it does not wrap
    spine_binary_refused(binary, (hull > (2u * count)) || (((2u * count) - hull) < 2u), REDDO2D_RANGE);
    binary_places_put(binary, "triangles", (binary->answer == REDDO2D_READ) ? (3u * ((2u * count) - hull - 2u)) : 0u);
    if (binary->version >= SPINE_VERSION(4u, 3u))
    {
        // the `slot` records whose keys can bend the mesh, which the JSON does not hold
        binary_places_put(binary, EMBED_NULL, spine_binary_count(binary));
    }
}

// The members of a mesh
static void binary_mesh_put(SpineBinary *binary, unsigned int flags)
{
    binary_image_put(binary, flags);
    binary_tint_put(binary, flags);
    if (binary_flagged(binary))
    {
        binary_mesh_late_put(binary, flags);
    }
    else
    {
        binary_mesh_early_put(binary);
    }
    if (binary->extra)
    {
        // the edges, which only the editor of Spine reads
        binary_places_put(binary, "edges", spine_binary_count(binary));
    }
    binary_size_put(binary);
}

// The members of a linked mesh. Up to version 4.1 it names its skin, and no name is the default skin. From version 4.2
// it gives the place of its skin
static void binary_linkedmesh_put(SpineBinary *binary, unsigned int flags)
{
    const embed_bool flagged = binary_flagged(binary);
    const embed_bool late = binary->version >= SPINE_VERSION(4u, 3u);
    binary_image_put(binary, flags);
    binary_tint_put(binary, flags);
    if (flagged)
    {
        binary_sequence_put(binary, flags);
    }
    if (late)
    {
        const unsigned int slot = spine_binary_count(binary);
        spine_binary_text_put(binary, "slot", spine_binary_found(binary, SPINE_LIST_SLOTS, slot));
    }
    const unsigned int skin = flagged ? spine_binary_found(binary, SPINE_LIST_SKINS, spine_binary_count(binary))
                                      : spine_binary_reference(binary);
    if ((skin != 0u) && (skin != SPINE_PLACE_DEFAULT))
    {
        spine_binary_text_put(binary, "skin", skin);
    }
    spine_binary_text_put(binary, late ? "source" : "parent", spine_binary_reference(binary));
    const embed_bool timelines = flagged ? ((flags & SPINE_FLAG_LAST) != 0u) : spine_binary_truth(binary);
    spine_binary_mark_put(binary, (binary->version >= SPINE_VERSION(4u, 1u)) ? "timelines" : "deform", timelines,
                          EMBED_TRUE);
    if (!flagged)
    {
        binary_sequence_put(binary, flags);
    }
    binary_size_put(binary);
}

// The members of a path. A length is there for each 3 vertices
static void binary_path_put(SpineBinary *binary, unsigned int flags)
{
    const embed_bool flagged = binary_flagged(binary);
    const embed_bool closed = flagged ? ((flags & 16u) != 0u) : spine_binary_truth(binary);
    const embed_bool constant = flagged ? ((flags & 32u) != 0u) : spine_binary_truth(binary);
    spine_binary_mark_put(binary, "closed", closed, EMBED_FALSE);
    spine_binary_mark_put(binary, "constantSpeed", constant, EMBED_TRUE);
    const unsigned int count = binary_outline_put(binary, (flags & 64u) != 0u);
    spine_binary_floats_put(binary, "lengths", count / 3u);
    binary_mark_color_put(binary, SPINE_COLOR_PATH);
}

// The members of an attachment of the type `type`
static void binary_members_put(SpineBinary *binary, unsigned int type, unsigned int flags)
{
    switch (type)
    {
    case SPINE_ATTACHMENT_REGION:
        binary_region_put(binary, flags);
        break;
    case SPINE_ATTACHMENT_BOUNDINGBOX:
        (void)binary_outline_put(binary, (flags & 16u) != 0u);
        binary_mark_color_put(binary, SPINE_COLOR_BOUNDINGBOX);
        break;
    case SPINE_ATTACHMENT_MESH:
        binary_mesh_put(binary, flags);
        break;
    case SPINE_ATTACHMENT_LINKEDMESH:
        binary_linkedmesh_put(binary, flags);
        break;
    case SPINE_ATTACHMENT_PATH:
        binary_path_put(binary, flags);
        break;
    case SPINE_ATTACHMENT_POINT:
        spine_binary_float_put(binary, "rotation", 0.0);
        spine_binary_float_put(binary, "x", 0.0);
        spine_binary_float_put(binary, "y", 0.0);
        binary_mark_color_put(binary, SPINE_COLOR_POINT);
        break;
    default: {
        const unsigned int slot = spine_binary_count(binary);
        spine_binary_text_put(binary, "end", spine_binary_found(binary, SPINE_LIST_SLOTS, slot));
        (void)binary_outline_put(binary, (flags & 16u) != 0u);
        binary_mark_color_put(binary, SPINE_COLOR_CLIPPING);
        const embed_bool late = binary->version >= SPINE_VERSION(4u, 3u);
        spine_binary_mark_put(binary, "convex", late && ((flags & 32u) != 0u), EMBED_FALSE);
        spine_binary_mark_put(binary, "inverse", late && ((flags & 64u) != 0u), EMBED_FALSE);
        break;
    }
    }
}

// The next attachment, as the member of its name in the skin
static void binary_attachment_put(SpineBinary *binary)
{
    const unsigned int placeholder = spine_binary_reference(binary);
    unsigned int flags = 0u;
    unsigned int name = 0u;
    unsigned int type = 0u;
    if (binary_flagged(binary))
    {
        flags = spine_binary_byte(binary);
        name = ((flags & SPINE_FLAG_NAME) != 0u) ? spine_binary_reference(binary) : 0u;
        type = flags & 7u;
    }
    else
    {
        name = spine_binary_reference(binary);
        type = spine_binary_byte(binary);
    }
    spine_binary_opened_at(binary, placeholder, '{');
    if (name != 0u)
    {
        spine_binary_text_put(binary, "name", name);
    }
    if (type != SPINE_ATTACHMENT_REGION)
    {
        spine_binary_code_put(binary, "type", s_types, SPINE_ROWS(s_types), type);
    }
    if (binary->answer == REDDO2D_READ)
    {
        binary_members_put(binary, type, flags);
    }
    spine_binary_closed(binary, '}');
}

// The attachments of a skin, `count` `slot` records of them
static void binary_attachments_put(SpineBinary *binary, unsigned int count)
{
    for (unsigned int at = 0u; (binary->answer == REDDO2D_READ) && (at < count); at += 1u)
    {
        const unsigned int slot = spine_binary_count(binary);
        spine_binary_opened_at(binary, spine_binary_found(binary, SPINE_LIST_SLOTS, slot), '{');
        const unsigned int attachments = spine_binary_count(binary);
        for (unsigned int named = 0u; (binary->answer == REDDO2D_READ) && (named < attachments); named += 1u)
        {
            binary_attachment_put(binary);
        }
        spine_binary_closed(binary, '}');
    }
}

// The next list of places of a skin put as the member `name`, each place as its name in the list `list`
static void binary_names_put(SpineBinary *binary, const char *name, unsigned int list)
{
    const unsigned int count = spine_binary_count(binary);
    spine_binary_opened(binary, name, '[');
    for (unsigned int at = 0u; (binary->answer == REDDO2D_READ) && (at < count); at += 1u)
    {
        const unsigned int place = spine_binary_count(binary);
        spine_binary_text_put(binary, EMBED_NULL, spine_binary_found(binary, list, place));
    }
    spine_binary_closed(binary, ']');
}

// the kinds of the constraints that a skin names: the member of each in the JSON, and the list of its names
static const struct
{
    const char *word;
    unsigned int list;
} s_kinds[] = {{"ik", SPINE_LIST_IK},
               {"transform", SPINE_LIST_TRANSFORM},
               {"path", SPINE_LIST_PATH},
               {"physics", SPINE_LIST_PHYSICS},
               {"slider", SPINE_LIST_SLIDER}};

// The constraints of a skin of version 4.3. The file gives one list of them, and the JSON gives a list for each kind.
// Thus the read takes the list again for each kind
static void binary_constraints_put(SpineBinary *binary)
{
    const unsigned int count = spine_binary_count(binary);
    const unsigned int start = binary->at;
    for (unsigned int kind = 0u; kind < SPINE_ROWS(s_kinds); kind += 1u)
    {
        binary->at = start;
        spine_binary_opened(binary, s_kinds[kind].word, '[');
        for (unsigned int at = 0u; (binary->answer == REDDO2D_READ) && (at < count); at += 1u)
        {
            const unsigned int place = spine_binary_count(binary);
            if (spine_binary_found(binary, SPINE_LIST_KINDS, place) == s_kinds[kind].list)
            {
                spine_binary_text_put(binary, EMBED_NULL, spine_binary_found(binary, SPINE_LIST_CONSTRAINTS, place));
            }
        }
        spine_binary_closed(binary, ']');
    }
}

// The bones and the constraints of a skin, from version 3.8
static void binary_active_put(SpineBinary *binary)
{
    binary_names_put(binary, "bones", SPINE_LIST_BONES);
    if (binary->version >= SPINE_VERSION(4u, 3u))
    {
        binary_constraints_put(binary);
        return;
    }
    // a slider comes with version 4.3, and a physics constraint with version 4.2
    const unsigned int kinds = SPINE_ROWS(s_kinds) - ((binary->version >= SPINE_VERSION(4u, 2u)) ? 1u : 2u);
    for (unsigned int kind = 0u; kind < kinds; kind += 1u)
    {
        binary_names_put(binary, s_kinds[kind].word, s_kinds[kind].list);
    }
}

// The skin of the name at `name`. Up to version 3.7 a skin is a member of an object, and from version 3.8 it is an
// element of a list. The default skin names no bone and no constraint
static void binary_skin_put(SpineBinary *binary, unsigned int name, embed_bool given, unsigned int slots)
{
    const embed_bool listed = binary->version >= SPINE_VERSION(3u, 8u);
    unsigned int count = slots;
    if (listed)
    {
        spine_binary_opened(binary, EMBED_NULL, '{');
        spine_binary_text_put(binary, "name", name);
        if (given && binary->extra && (binary->version >= SPINE_VERSION(4u, 2u)))
        {
            // the color of the skin, which only the editor of Spine reads
            (void)spine_binary_word(binary);
        }
        if (given)
        {
            binary_active_put(binary);
        }
        count = given ? spine_binary_count(binary) : slots;
        spine_binary_opened(binary, "attachments", '{');
    }
    else
    {
        spine_binary_opened_at(binary, name, '{');
        count = given ? spine_binary_count(binary) : slots;
    }
    binary_attachments_put(binary, count);
    spine_binary_closed(binary, '}');
    if (listed)
    {
        spine_binary_closed(binary, '}');
    }
}

void spine_binary_skins_put(SpineBinary *binary)
{
    const embed_bool listed = binary->version >= SPINE_VERSION(3u, 8u);
    // the versions 3.8 to 4.1 give the name of a skin through the table of texts
    const embed_bool named_once = listed && (binary->version <= SPINE_VERSION(4u, 1u));
    spine_binary_opened(binary, "skins", listed ? '[' : '{');
    const unsigned int slots = spine_binary_count(binary);
    const unsigned int first = (slots != 0u) ? 1u : 0u;
    if (first != 0u)
    {
        spine_binary_grown(binary, SPINE_LIST_SKINS, 1u);
        spine_binary_listed(binary, SPINE_LIST_SKINS, 0u, SPINE_PLACE_DEFAULT);
        binary_skin_put(binary, SPINE_PLACE_DEFAULT, EMBED_FALSE, slots);
    }
    const unsigned int count = spine_binary_count(binary);
    spine_binary_grown(binary, SPINE_LIST_SKINS, count);
    for (unsigned int at = 0u; (binary->answer == REDDO2D_READ) && (at < count); at += 1u)
    {
        const unsigned int name = named_once ? spine_binary_reference(binary) : spine_binary_text(binary);
        spine_binary_listed(binary, SPINE_LIST_SKINS, first + at, name);
        binary_skin_put(binary, name, EMBED_TRUE, 0u);
    }
    spine_binary_closed(binary, listed ? ']' : '}');
}
