// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_properties.c: the properties of the selection in the Inspector, as Spine names them. The name of the
// selected row stands over them.
//
// A path has Edit Path, Closed and Constant Speed. The group Skins has New Skin, and a `slot` has New Skin Placeholder.
// With a skin active, a bone or a constraint has Add to Skin, and one under the skin has Remove. A region of an image
// and a mesh have Mesh, which is lit for a mesh. A mesh has Edit Mesh and Reset too
#include "skeletonview_internal.h"

// The properties under the tree for each set of R2D_SKELETON_PROPERTIES_*, as Spine names them, and the count of each.
// A path has Edit Path, then the keys of R2D_SKELETON_SHAPE_*. The group Skins has New Skin, and a `slot` has New Skin
// Placeholder. A skin has Duplicate.
//
// A `boundingbox` and a clip have their own edit, then the words of an attachment while Set Parent can take them. A
// bone and a `slot` have the new `boundingbox` in setup mode. Mesh stands alone, or after the words of an attachment
#define PROPERTIES_SETS 12u
// The words of a path, and the most words of a polygon. Then come the words of an attachment before those of a mesh,
// and the words of a mesh
#define PROPERTIES_PATH_WORDS 3u
#define PROPERTIES_ATTACHMENT_WORDS 2u
#define PROPERTIES_MESH_WORDS 3u
static const char *const s_property_words[PROPERTIES_SETS][R2D_SKELETONVIEW_PROPERTY_WORDS] = {
    {"", "", "", "", ""},
    {"Edit Path", "Closed", "Constant Speed", "", ""},
    {"New Skin", "", "", "", ""},
    {"New Skin Placeholder", "New Bounding Box", "", "", ""},
    {"Add to Skin", "New Bounding Box", "", "", ""},
    {"Remove", "", "", "", ""},
    {"Duplicate", "", "", "", ""},
    {"Set Parent", "New Skin Placeholder", "Mesh", "Edit Mesh", "Reset"},
    {"Edit Bounding Box", "Set Parent", "New Skin Placeholder", "", ""},
    {"Edit Clipping", "Set Parent", "New Skin Placeholder", "", ""},
    {"New Bounding Box", "", "", "", ""},
    {"Mesh", "Edit Mesh", "Reset", "", ""}};
static const unsigned int s_property_counts[PROPERTIES_SETS] = {
    0u, PROPERTIES_PATH_WORDS, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u};
_Static_assert(
    (PROPERTIES_PATH_WORDS == (1u + R2D_SKELETON_SHAPE_KEYS)) && (R2D_SKELETON_PROPERTIES_MESH < PROPERTIES_SETS),
    "skeletonview_properties.c: Edit Path comes before a word for each key of a path, and each set has words");

// the set of the properties of `shown`, the set with no words for a set past the table
static unsigned int properties_set(const R2dSkeletonEditorShown *shown)
{
    return (shown->properties < PROPERTIES_SETS) ? shown->properties : R2D_SKELETON_PROPERTIES_NONE;
}

// 1 where the set `set` is that of a `boundingbox` or of a clip
static unsigned int properties_polygon(unsigned int set)
{
    return (unsigned int)((set == R2D_SKELETON_PROPERTIES_BOUNDINGBOX) || (set == R2D_SKELETON_PROPERTIES_CLIPPING));
}

// the count of the words of the set of `shown`
static unsigned int properties_count(const R2dSkeletonEditorShown *shown)
{
    const unsigned int set = properties_set(shown);
    const int parents = (properties_polygon(set) != 0u) && (shown->parent_offered != 0u);
    // the new `boundingbox` comes after the word of a `slot` and after Add to Skin
    const int boxes =
        ((set == R2D_SKELETON_PROPERTIES_SLOT) || (set == R2D_SKELETON_PROPERTIES_LINK)) && (shown->box_offered != 0u);
    // a region has Mesh alone, and a mesh has the edits of a mesh too
    const unsigned int meshes = (shown->mesh_offered == R2D_SKELETON_MESH_ON)
                                    ? PROPERTIES_MESH_WORDS
                                    : ((shown->mesh_offered == R2D_SKELETON_MESH_OFF) ? 1u : 0u);
    if (set == R2D_SKELETON_PROPERTIES_MESH)
    {
        return meshes;
    }
    const unsigned int after = (set == R2D_SKELETON_PROPERTIES_ATTACHMENT) ? meshes : (boxes ? 1u : 0u);
    return parents ? PROPERTIES_PATH_WORDS : (s_property_counts[set] + after);
}

void skeletonview_properties_laid(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    SkeletonviewLaid *const laid = args->laid_out;
    const unsigned int set = properties_set(args->shown);
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const unsigned int count = properties_count(args->shown);
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    // a word past the right edge of the Inspector begins a row under the words before it
    int places[R2D_SKELETONVIEW_PROPERTY_WORDS] = {0};
    int widths[R2D_SKELETONVIEW_PROPERTY_WORDS] = {0};
    int rows[R2D_SKELETONVIEW_PROPERTY_WORDS] = {0};
    int row = 0;
    int place = pad;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        widths[at] =
            EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = s_property_words[set][at]);
        const int breaks = (at != 0u) && ((place + widths[at]) > laid->inspector.width);
        row += breaks;
        place = breaks ? pad : place;
        places[at] = place;
        rows[at] = row;
        place += widths[at] + gap;
    }
    const int high = (row + 1) * bar;
    const int room = ((count != 0u) && (laid->inspector.height >= (high + bar))) ? high : 0;
    // the name of the selected row stands over the words
    laid->properties_bar = (Rect){laid->inspector.x, laid->inspector.y + bar, laid->inspector.width, room};
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_PROPERTY_WORDS; at += 1u)
    {
        laid->properties[at] = (Rect){laid->inspector.x + places[at], laid->properties_bar.y + gap + (rows[at] * bar),
                                      (room != 0) ? widths[at] : 0, (room != 0) ? (bar - (2 * gap)) : 0};
    }
}

// The name of the row of the selection, over the words of the Inspector. It is the picked row, or the first record
// whose statement holds the cursor of the text. No name shows where there is no selection
static void properties_name_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Rect room = args->laid->inspector;
    const R2dSkeletonEditorShown *const shown = args->shown;
    unsigned int at = (shown->picked_row != REDDO2D_NONE) ? shown->picked_row : 0u;
    while ((shown->picked_row == REDDO2D_NONE) && (at < shown->rows) &&
           ((shown->tree[at].kind == REDDO2D_TREE_GROUP) || (shown->tree[at].line == 0u) ||
            ((unsigned long long)shown->tree[at].line != args->lit)))
    {
        at += 1u;
    }
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    if ((at >= shown->rows) || (room.height < bar))
    {
        return;
    }
    EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = (Rect){room.x, room.y, room.width, bar},
               .x = room.x +
                    EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = 2 * R2D_SKELETONVIEW_PAD),
               .text = shown->tree[at].name,
               .length =
                   EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = shown->tree[at].name, .cap = REDDO2D_CHAIN_BYTES),
               .color = work->palette->text);
}

void skeletonview_properties_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const SkeletonviewLaid *const laid = args->laid;
    properties_name_draw(args);
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = laid->properties_bar))
    {
        return;
    }
    const Rect bar = laid->properties_bar;
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = (Rect){bar.x, bar.y, bar.width, 1},
               .color = work->palette->line);
    const unsigned int set = properties_set(args->shown);
    const int path = set == R2D_SKELETON_PROPERTIES_PATH;
    const unsigned int meshed = (args->shown->mesh_offered == R2D_SKELETON_MESH_ON) ? 1u : 0u;
    const int attached = set == R2D_SKELETON_PROPERTIES_ATTACHMENT;
    const unsigned int third = attached ? meshed : 0u;
    // Add to Skin and Set Parent are lit while their modes are on
    const unsigned int parents = (set == R2D_SKELETON_PROPERTIES_ATTACHMENT) ? args->shown->parenting : 0u;
    const unsigned int meshes = (set == R2D_SKELETON_PROPERTIES_MESH) ? meshed : parents;
    const unsigned int first = (set == R2D_SKELETON_PROPERTIES_LINK) ? args->shown->skin_adding : meshes;
    const int polygon = properties_polygon(set) != 0u;
    const unsigned int edited = (set == R2D_SKELETON_PROPERTIES_MESH) ? args->shown->mesh.editing : 0u;
    const unsigned int second = polygon ? args->shown->parenting : edited;
    const unsigned int on[R2D_SKELETONVIEW_PROPERTY_WORDS] = {
        (path || polygon) ? args->shown->path_editing : first, path ? args->shown->shape_closed : second,
        path ? args->shown->shape_constant : third, attached ? args->shown->mesh.editing : 0u, 0u};
    for (unsigned int at = 0u; at < properties_count(args->shown); at += 1u)
    {
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = laid->properties[at],
                   .text = s_property_words[set][at], .lit = (unsigned long long)on[at]);
    }
}

unsigned int skeletonview_properties_press(const SkeletonviewCtx *args)
{
    const unsigned int index = args->work->index;
    const unsigned int set = properties_set(args->shown);
    if ((index < R2D_SKELETONVIEW_PROPERTIES) ||
        (index >= (R2D_SKELETONVIEW_PROPERTIES + properties_count(args->shown))))
    {
        return ((index >= R2D_SKELETONVIEW_PROPERTIES) &&
                (index < (R2D_SKELETONVIEW_PROPERTIES + R2D_SKELETONVIEW_PROPERTY_WORDS)))
                   ? WORK_TAKEN
                   : WORK_PASSED;
    }
    const int second = (index != R2D_SKELETONVIEW_PROPERTIES) &&
                       ((set == R2D_SKELETON_PROPERTIES_SLOT) || (set == R2D_SKELETON_PROPERTIES_LINK));
    if (second || (set == R2D_SKELETON_PROPERTIES_BONE))
    {
        const unsigned int made = EMBED_CALL(r2d_skeleton_paths.made, R2dSkeletonEditorCfg, .key = args->shown->key);
        if (made != 0u)
        {
            EMBED_CALL(skeletonview_cursor_put, SkeletonviewCtx, .key = args->shown->key, .line = made);
        }
        return (made != 0u) ? WORK_EDITED : WORK_TAKEN;
    }
    if ((set == R2D_SKELETON_PROPERTIES_LINK) || (set == R2D_SKELETON_PROPERTIES_UNLINK))
    {
        const int edited =
            (set == R2D_SKELETON_PROPERTIES_LINK)
                ? EMBED_CALL(r2d_skeleton_editor.skin_added, R2dSkeletonEditorCfg, .key = args->shown->key)
                : EMBED_CALL(r2d_skeleton_editor.skin_removed, R2dSkeletonEditorCfg, .key = args->shown->key);
        return edited ? WORK_EDITED : WORK_TAKEN;
    }
    // Mesh, Edit Mesh and Reset stand alone, or after the words of an attachment
    const unsigned int meshes =
        R2D_SKELETONVIEW_PROPERTIES + ((set == R2D_SKELETON_PROPERTIES_ATTACHMENT) ? PROPERTIES_ATTACHMENT_WORDS : 0u);
    const int meshed =
        ((set == R2D_SKELETON_PROPERTIES_MESH) || (set == R2D_SKELETON_PROPERTIES_ATTACHMENT)) && (index >= meshes);
    if (meshed && (index == (meshes + 1u)))
    {
        EMBED_CALL(r2d_skeleton_mesh.edited, R2dSkeletonEditorCfg, .key = args->shown->key);
        return WORK_TAKEN;
    }
    if (meshed && (index == (meshes + 2u)))
    {
        return EMBED_CALL(r2d_skeleton_mesh.reset, R2dSkeletonEditorCfg, .key = args->shown->key) ? WORK_EDITED
                                                                                                  : WORK_TAKEN;
    }
    if (meshed)
    {
        const unsigned int turned = EMBED_CALL(r2d_skeleton_mesh.turned, R2dSkeletonEditorCfg, .key = args->shown->key);
        if (turned != 0u)
        {
            EMBED_CALL(skeletonview_cursor_put, SkeletonviewCtx, .key = args->shown->key, .line = turned);
        }
        return (turned != 0u) ? WORK_EDITED : WORK_TAKEN;
    }
    // Set Parent and New Skin Placeholder come after the edit of a polygon
    const unsigned int parent = R2D_SKELETONVIEW_PROPERTIES + properties_polygon(set);
    const int parents = (set == R2D_SKELETON_PROPERTIES_ATTACHMENT) || (properties_polygon(set) != 0u);
    if (parents && (index > parent))
    {
        const unsigned int moved = EMBED_CALL(r2d_skeleton_parent.made, R2dSkeletonEditorCfg, .key = args->shown->key);
        if (moved != 0u)
        {
            EMBED_CALL(skeletonview_cursor_put, SkeletonviewCtx, .key = args->shown->key, .line = moved);
        }
        return (moved != 0u) ? WORK_EDITED : WORK_TAKEN;
    }
    if (parents && (index == parent))
    {
        EMBED_CALL(r2d_skeleton_parent.turned, R2dSkeletonEditorCfg, .key = NULL);
        return WORK_TAKEN;
    }
    if (set == R2D_SKELETON_PROPERTIES_SKIN)
    {
        (void)EMBED_CALL(r2d_skeleton_duplicate.opened, R2dSkeletonEditorCfg, .key = args->shown->key);
        return WORK_TAKEN;
    }
    // New Skin and New Skin Placeholder put the cursor on the new statement
    if ((set == R2D_SKELETON_PROPERTIES_SKINS) || (set == R2D_SKELETON_PROPERTIES_SLOT))
    {
        const unsigned int line =
            (set == R2D_SKELETON_PROPERTIES_SKINS)
                ? EMBED_CALL(r2d_skeleton_editor.skin_made, R2dSkeletonEditorCfg, .key = args->shown->key)
                : EMBED_CALL(r2d_skeleton_editor.placeholder_made, R2dSkeletonEditorCfg, .key = args->shown->key);
        if (line != 0u)
        {
            EMBED_CALL(skeletonview_cursor_put, SkeletonviewCtx, .key = args->shown->key, .line = line);
        }
        return (line != 0u) ? WORK_EDITED : WORK_TAKEN;
    }
    if (index == R2D_SKELETONVIEW_PROPERTIES)
    {
        EMBED_CALL(r2d_skeleton_paths.turned, R2dSkeletonEditorCfg, .key = NULL);
        return WORK_TAKEN;
    }
    return EMBED_CALL(r2d_skeleton_vertices.keyed, R2dSkeletonEditorCfg, .key = args->shown->key,
                      .at = index - R2D_SKELETONVIEW_PROPERTIES - 1u)
               ? WORK_EDITED
               : WORK_TAKEN;
}
