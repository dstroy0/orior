// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_properties.c: the properties of the selection in the Inspector, as Spine names them. The name of the
// selected row stands over them.
//
// A path has Edit Path, Closed and Constant Speed. The group Skins has New Skin, and a `slot` has New Skin Placeholder.
// With a skin active, a bone or a constraint has Add to Skin, and one under the skin has Remove. A region of an image
// and a mesh have Mesh, which is lit for a mesh. A mesh has Wireframe, Edit Mesh, Freeze and Reset too.
//
// The groups Images and Audio have Refresh and Browse. A file under Audio has New Event. A file under Images has the
// word Set Parent. An animation has Clean Up and `Layered`. A skin, an attachment and an animation have `Export` as
// their last word but for New Folder, which each record of a group has
#include "skeletonview_internal.h"

// The properties under the tree for each set of R2D_SKELETON_PROPERTIES_*, as Spine names them, and the count of each.
// A path has Edit Path, then the keys of R2D_SKELETON_SHAPE_*. The group Skins has New Skin, the group Events New
// Event, and a `slot` has New Skin Placeholder. A skin has the buttons at its name alone.
//
// A `boundingbox` and a clip have their own edit, then the words of an attachment while Set Parent can take them. A
// bone and a `slot` have the new attachments of PROPERTIES_NEW_WORDS in setup mode. Mesh stands alone, or after
// the words of an attachment
#define PROPERTIES_SETS 19u
// the most words of a set, with `Export` after them
#define PROPERTIES_SET_WORDS (R2D_SKELETONVIEW_PROPERTY_WORDS - 1u)
// The words of a path, and the most words of a polygon. Then come the words of an attachment before those of a mesh,
// and the words of a mesh, in the order of PROPERTIES_MESH_*
#define PROPERTIES_PATH_WORDS 3u
#define PROPERTIES_ATTACHMENT_WORDS 2u
#define PROPERTIES_NEW_WORDS 4u
// New Bone comes after the new attachments of a bone. Then come Set Parent for a bone that is no root, and Split for a
// bone with a length
#define PROPERTIES_BONE_WORDS (PROPERTIES_NEW_WORDS + 1u)
// Set Parent of a `slot` comes after its New Skin Placeholder and the new attachments
#define PROPERTIES_SLOT_PARENT (PROPERTIES_NEW_WORDS + 1u)
#define PROPERTIES_MESH_TURN 0u
#define PROPERTIES_MESH_WIREFRAME 1u
#define PROPERTIES_MESH_EDIT 2u
#define PROPERTIES_MESH_FREEZE 3u
#define PROPERTIES_MESH_LINK 5u
#define PROPERTIES_MESH_WORDS 6u
// the words of a linked mesh in place of those of a mesh
#define PROPERTIES_LINKED_NEW 0u
#define PROPERTIES_LINKED_INHERIT 1u
#define PROPERTIES_LINKED_WORDS 2u
// the words of an animation
#define PROPERTIES_ANIMATION_CLEAN 0u
#define PROPERTIES_ANIMATION_LAYERED 1u
#define PROPERTIES_ANIMATION_SLIDER 2u
#define PROPERTIES_ANIMATION_WORDS 3u
static const char *const s_property_words[PROPERTIES_SETS][PROPERTIES_SET_WORDS] = {
    {"", "", "", "", "", "", "", ""},
    {"Edit Path", "Closed", "Constant Speed", "", "", "", "", ""},
    {"New Skin", "", "", "", "", "", "", ""},
    {"New Skin Placeholder", "New Bounding Box", "New Clipping", "New Path", "New Point", "Set Parent", "", ""},
    {"Add to Skin", "New Bounding Box", "New Clipping", "New Path", "New Point", "New Bone", "Set Parent", "Split"},
    {"Remove", "", "", "", "", "", "", ""},
    {"", "", "", "", "", "", "", ""},
    {"Set Parent", "New Skin Placeholder", "Mesh", "Wireframe", "Edit Mesh", "Freeze", "Reset", "New Linked Mesh"},
    {"Edit Bounding Box", "Set Parent", "New Skin Placeholder", "", "", "", "", ""},
    {"Edit Clipping", "Set Parent", "New Skin Placeholder", "", "", "", "", ""},
    {"New Bounding Box", "New Clipping", "New Path", "New Point", "New Bone", "Set Parent", "Split", ""},
    {"Mesh", "Wireframe", "Edit Mesh", "Freeze", "Reset", "New Linked Mesh", "", ""},
    {"New Event", "", "", "", "", "", "", ""},
    {"Reset", "", "", "", "", "", "", ""},
    {"Clean Up", "Layered", "New Slider", "", "", "", "", ""},
    {"New Animation", "", "", "", "", "", "", ""},
    {"Refresh", "Browse", "", "", "", "", "", ""},
    {"New Event", "", "", "", "", "", "", ""},
    {"Set Parent", "", "", "", "", "", "", ""}};
// the last words of a clip, in the order of R2D_SKELETON_SHAPE_* from R2D_SKELETON_SHAPE_INVERSE on
#define PROPERTIES_CLIP_WORDS 2u
static const char *const s_clip_words[PROPERTIES_CLIP_WORDS] = {"Inverse", "Convex"};
// the word of several meshes in the place of Edit Mesh
static const char s_trace_word[] = "Trace";
static const char *const s_linked_words[PROPERTIES_LINKED_WORDS] = {"New Linked Mesh", "Inherit timelines"};
static const unsigned int s_property_counts[PROPERTIES_SETS] = {
    0u, PROPERTIES_PATH_WORDS,      1u, 1u, 1u, 1u, 0u, 2u, 1u, 1u, 0u, 1u, 1u,
    1u, PROPERTIES_ANIMATION_WORDS, 1u, 2u, 1u, 1u};
// the types of the new attachments, in the order of their words
static const unsigned int s_new_types[PROPERTIES_NEW_WORDS] = {
    REDDO2D_ATTACHMENT_BOUNDINGBOX, REDDO2D_ATTACHMENT_CLIPPING, REDDO2D_ATTACHMENT_PATH, REDDO2D_ATTACHMENT_POINT};
_Static_assert(
    (PROPERTIES_PATH_WORDS == (1u + R2D_SKELETON_SHAPE_INVERSE)) &&
        ((R2D_SKELETON_SHAPE_INVERSE + PROPERTIES_CLIP_WORDS) == R2D_SKELETON_SHAPE_KEYS) &&
        (R2D_SKELETON_PROPERTIES_IMAGE < PROPERTIES_SETS),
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

// 1 where the set `set` has the words of a mesh
static unsigned int properties_meshed(unsigned int set)
{
    return (unsigned int)((set == R2D_SKELETON_PROPERTIES_MESH) || (set == R2D_SKELETON_PROPERTIES_ATTACHMENT));
}

// the first of the words of a mesh in the set `set`: they stand alone, or after the words of an attachment
static unsigned int properties_mesh_first(unsigned int set)
{
    return (set == R2D_SKELETON_PROPERTIES_ATTACHMENT) ? PROPERTIES_ATTACHMENT_WORDS : 0u;
}

// the count of the words of the set of `shown`, less `Export`
static unsigned int properties_own(const R2dSkeletonEditorShown *shown)
{
    const unsigned int set = properties_set(shown);
    const int parents = (properties_polygon(set) != 0u) && (shown->parent_offered != 0u);
    // the new attachments come after the word of a `slot` and after Add to Skin
    const int news =
        ((set == R2D_SKELETON_PROPERTIES_SLOT) || (set == R2D_SKELETON_PROPERTIES_LINK)) && (shown->new_offered != 0u);
    const unsigned int linked = (shown->mesh_offered == R2D_SKELETON_MESH_LINKED) ? PROPERTIES_LINKED_WORDS : 0u;
    // a region has Mesh alone, and a mesh has the edits of a mesh too
    const unsigned int meshes = (shown->mesh_offered == R2D_SKELETON_MESH_ON)
                                    ? PROPERTIES_MESH_WORDS
                                    : ((shown->mesh_offered == R2D_SKELETON_MESH_OFF) ? 1u : linked);
    if (set == R2D_SKELETON_PROPERTIES_MESH)
    {
        return meshes;
    }
    const unsigned int bones = PROPERTIES_BONE_WORDS + shown->bone_parents + shown->split.offered;
    if ((set == R2D_SKELETON_PROPERTIES_BONE) || ((set == R2D_SKELETON_PROPERTIES_LINK) && news))
    {
        return s_property_counts[set] + bones;
    }
    // the new attachments of a `slot` and its Set Parent both stand in setup mode
    const unsigned int after =
        (set == R2D_SKELETON_PROPERTIES_ATTACHMENT) ? meshes : (news ? PROPERTIES_SLOT_PARENT : 0u);
    const unsigned int clip = (set == R2D_SKELETON_PROPERTIES_CLIPPING) ? PROPERTIES_CLIP_WORDS : 0u;
    return (parents ? PROPERTIES_PATH_WORDS : (s_property_counts[set] + after)) + clip;
}

// the place of Inverse and Convex among the words of `shown`, past the last word where the set is not that of a clip
static unsigned int properties_clip_first(const R2dSkeletonEditorShown *shown)
{
    const int clip = properties_set(shown) == R2D_SKELETON_PROPERTIES_CLIPPING;
    return clip ? (properties_own(shown) - PROPERTIES_CLIP_WORDS) : R2D_SKELETONVIEW_PROPERTY_WORDS;
}

// The place of `Export` among the words of `shown`: after those of the set, and after Set Parent of an attachment with
// no active skin
static unsigned int properties_export(const R2dSkeletonEditorShown *shown)
{
    return properties_own(shown) + shown->attachment_parents;
}

// the place of New Folder among the words of `shown`: after `Export` where the selection has it
static unsigned int properties_folder(const R2dSkeletonEditorShown *shown)
{
    return properties_export(shown) + ((shown->exports != R2D_SKELETON_EXPORT_NONE) ? 1u : 0u);
}

// the count of the words of `shown`, with `Export` and New Folder where the selection has them
static unsigned int properties_count(const R2dSkeletonEditorShown *shown)
{
    return properties_folder(shown) + shown->folder_offered;
}

// The word `at` of the set `set` of `shown`. A linked mesh has words of its own in place of those of a mesh. After
// the words of the set come Set Parent, `Export` and New Folder
static const char *properties_word(const R2dSkeletonEditorShown *shown, unsigned int set, unsigned int at)
{
    if (at >= properties_own(shown))
    {
        const char *const last = (at < properties_folder(shown)) ? "Export" : "New Folder";
        return (at < properties_export(shown)) ? "Set Parent" : last;
    }
    const unsigned int clip = properties_clip_first(shown);
    if (at >= clip)
    {
        return s_clip_words[at - clip];
    }
    // a root has no Set Parent, and Split takes its place
    const unsigned int bones = PROPERTIES_BONE_WORDS + ((set == R2D_SKELETON_PROPERTIES_LINK) ? 1u : 0u);
    const int boned = (set == R2D_SKELETON_PROPERTIES_LINK) || (set == R2D_SKELETON_PROPERTIES_BONE);
    if (boned && (at >= bones) && (shown->bone_parents == 0u))
    {
        return s_property_words[set][at + 1u];
    }
    const unsigned int first = properties_mesh_first(set);
    const int linked = (properties_meshed(set) != 0u) && (shown->mesh_offered == R2D_SKELETON_MESH_LINKED) &&
                       (at >= first) && ((at - first) < PROPERTIES_LINKED_WORDS);
    // several meshes have Trace in the place of Edit Mesh, as in Spine
    const int traces = (properties_meshed(set) != 0u) && !linked && (shown->mesh.several != 0u) &&
                       (at == (first + PROPERTIES_MESH_EDIT));
    const char *const own = traces ? s_trace_word : s_property_words[set][at];
    return linked ? s_linked_words[at - first] : own;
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
        widths[at] = EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work,
                                .text = properties_word(args->shown, set, at));
        const int breaks = (at != 0u) && ((place + widths[at]) > laid->inspector.width);
        row += breaks;
        place = breaks ? pad : place;
        places[at] = place;
        rows[at] = row;
        place += widths[at] + gap;
    }
    const int high = (row + 1) * bar;
    // the name of the selected row and the properties of a bone or of a `slot` stand over the words
    const SkeletonviewCtx keys = {.work = work, .shown = args->shown, .laid = laid};
    const int over = bar + skeletonview_bone_keys_height(&keys) + skeletonview_slot_keys_height(&keys) +
                     skeletonview_event_height(&keys) + skeletonview_constraint_height(&keys);
    const int room = ((count != 0u) && (laid->inspector.height >= (high + over))) ? high : 0;
    laid->properties_bar = (Rect){laid->inspector.x, laid->inspector.y + over, laid->inspector.width, room};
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
    // the nodes of the files have titles of their own, and so have the files
    const R2dSkeletonTreeRow *const row = &shown->tree[at];
    const int files = shown->properties == R2D_SKELETON_PROPERTIES_FILES;
    const int images = files && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = row->name, .other = "Images",
                                           .cap = REDDO2D_CHAIN_BYTES);
    const char *const file = (row->kind == REDDO2D_TREE_IMAGE) ? "Image File: " : "Audio File: ";
    char title[REDDO2D_CHAIN_BYTES + 16u];
    VerbaLinea line = mmgr_line_over(title, EMBED_SIZEOF(title));
    mmgr_line_put(&line, (row->media != 0u) ? file : "");
    mmgr_line_put(&line, files ? (images ? "Image Files" : "Audio Files") : row->name);
    EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = (Rect){room.x, room.y, room.width, bar},
               .x = room.x +
                    EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = 2 * R2D_SKELETONVIEW_PAD),
               .text = title, .length = mmgr_line_finish(&line), .color = work->palette->text);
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
    const R2dSkeletonEditorShown *const shown = args->shown;
    unsigned int on[R2D_SKELETONVIEW_PROPERTY_WORDS] = {0u};
    if (set == R2D_SKELETON_PROPERTIES_PATH)
    {
        on[0] = shown->path_editing;
        on[1] = shown->shape_closed;
        on[2] = shown->shape_constant;
    }
    // Add to Skin and Set Parent are lit while their modes are on, and Split while its pane is open
    const int linking = set == R2D_SKELETON_PROPERTIES_LINK;
    if (linking || (set == R2D_SKELETON_PROPERTIES_BONE))
    {
        const unsigned int bones = PROPERTIES_BONE_WORDS + (linking ? 1u : 0u);
        on[0] = linking ? (unsigned int)shown->skin_adding : 0u;
        on[bones] = shown->parenting;
        on[bones + shown->bone_parents] |= shown->split.open ? 1u : 0u;
    }
    if (properties_polygon(set) != 0u)
    {
        on[0] = shown->path_editing;
        on[1] = shown->parenting;
    }
    if (set == R2D_SKELETON_PROPERTIES_CLIPPING)
    {
        const unsigned int clip = properties_clip_first(shown);
        on[clip] = shown->shape_inverse;
        on[clip + 1u] = shown->shape_convex;
    }
    if ((set == R2D_SKELETON_PROPERTIES_ATTACHMENT) || (set == R2D_SKELETON_PROPERTIES_IMAGE))
    {
        on[0] = shown->parenting;
    }
    if (set == R2D_SKELETON_PROPERTIES_SLOT)
    {
        on[PROPERTIES_SLOT_PARENT] = shown->parenting;
    }
    if (set == R2D_SKELETON_PROPERTIES_ANIMATION)
    {
        on[PROPERTIES_ANIMATION_LAYERED] = shown->animation_layered;
    }
    if ((properties_meshed(set) != 0u) && (shown->mesh_offered == R2D_SKELETON_MESH_LINKED))
    {
        on[properties_mesh_first(set) + PROPERTIES_LINKED_INHERIT] = shown->mesh_inherits;
    }
    else if (properties_meshed(set) != 0u)
    {
        const unsigned int meshes = properties_mesh_first(set);
        on[meshes + PROPERTIES_MESH_TURN] = (shown->mesh_offered == R2D_SKELETON_MESH_ON) ? 1u : 0u;
        on[meshes + PROPERTIES_MESH_WIREFRAME] = shown->mesh_wireframe;
        on[meshes + PROPERTIES_MESH_EDIT] = (shown->mesh.several != 0u) ? shown->mesh.tracing : shown->mesh.editing;
    }
    // the set has at most PROPERTIES_SET_WORDS words, and `Export` has the place after them
    const unsigned int parent = properties_own(shown) % R2D_SKELETONVIEW_PROPERTY_WORDS;
    on[parent] = (shown->attachment_parents != 0u) ? shown->parenting : on[parent];
    const unsigned int last = properties_export(shown) % R2D_SKELETONVIEW_PROPERTY_WORDS;
    on[last] = (shown->exports != R2D_SKELETON_EXPORT_NONE) ? (shown->exports == R2D_SKELETON_EXPORT_ON) : on[last];
    for (unsigned int at = 0u; at < properties_count(args->shown); at += 1u)
    {
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = laid->properties[at],
                   .text = properties_word(args->shown, set, at), .lit = (unsigned long long)on[at]);
    }
}

// the word `word` of PROPERTIES_MESH_* of the picked region or mesh pressed, or of PROPERTIES_LINKED_* of a linked mesh
static unsigned int properties_mesh_press(const SkeletonviewCtx *args, unsigned int word)
{
    const char *const key = args->shown->key;
    const int linked = args->shown->mesh_offered == R2D_SKELETON_MESH_LINKED;
    if (linked && (word == PROPERTIES_LINKED_INHERIT))
    {
        return EMBED_CALL(r2d_skeleton_mesh.inherited, R2dSkeletonEditorCfg, .key = key) ? WORK_EDITED : WORK_TAKEN;
    }
    const int links = linked || (word == PROPERTIES_MESH_LINK);
    if (!links && (word == PROPERTIES_MESH_EDIT) && (args->shown->mesh.several != 0u))
    {
        return EMBED_CALL(r2d_skeleton_mesh.picked, R2dSkeletonEditorCfg, .key = key, .at = R2D_SKELETON_MESH_TRACE)
                   ? WORK_EDITED
                   : WORK_TAKEN;
    }
    if (!links && (word == PROPERTIES_MESH_EDIT))
    {
        EMBED_CALL(r2d_skeleton_mesh.edited, R2dSkeletonEditorCfg, .key = key);
        return WORK_TAKEN;
    }
    if (links || (word == PROPERTIES_MESH_TURN))
    {
        unsigned int (*const turn)(const R2dSkeletonEditorCfg *) =
            links ? r2d_skeleton_mesh.linked : r2d_skeleton_mesh.turned;
        const unsigned int turned = EMBED_CALL(turn, R2dSkeletonEditorCfg, .key = key);
        if (turned != 0u)
        {
            EMBED_CALL(skeletonview_cursor_put, SkeletonviewCtx, .key = key, .line = turned);
        }
        return (turned != 0u) ? WORK_EDITED : WORK_TAKEN;
    }
    int (*const rest)(const R2dSkeletonEditorCfg *) =
        (word == PROPERTIES_MESH_FREEZE) ? r2d_skeleton_mesh.frozen : r2d_skeleton_mesh.reset;
    int (*const change)(const R2dSkeletonEditorCfg *) =
        (word == PROPERTIES_MESH_WIREFRAME) ? r2d_skeleton_mesh.wired : rest;
    return EMBED_CALL(change, R2dSkeletonEditorCfg, .key = key) ? WORK_EDITED : WORK_TAKEN;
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
    if ((index - R2D_SKELETONVIEW_PROPERTIES) == properties_folder(args->shown))
    {
        return EMBED_CALL(r2d_skeleton_tree.foldered, R2dSkeletonEditorCfg, .key = args->shown->key) ? WORK_EDITED
                                                                                                     : WORK_TAKEN;
    }
    if ((args->shown->attachment_parents != 0u) &&
        (index == (R2D_SKELETONVIEW_PROPERTIES + properties_own(args->shown))))
    {
        EMBED_CALL(r2d_skeleton_parent.turned, R2dSkeletonEditorCfg, .key = EMBED_NULL);
        return WORK_TAKEN;
    }
    if (index == (R2D_SKELETONVIEW_PROPERTIES + properties_export(args->shown)))
    {
        return EMBED_CALL(r2d_skeleton_tree.exported, R2dSkeletonEditorCfg, .key = args->shown->key) ? WORK_EDITED
                                                                                                     : WORK_TAKEN;
    }
    if ((set == R2D_SKELETON_PROPERTIES_SLOT) && (index == (R2D_SKELETONVIEW_PROPERTIES + PROPERTIES_SLOT_PARENT)))
    {
        EMBED_CALL(r2d_skeleton_parent.turned, R2dSkeletonEditorCfg, .key = EMBED_NULL);
        return WORK_TAKEN;
    }
    const int second = (index != R2D_SKELETONVIEW_PROPERTIES) &&
                       ((set == R2D_SKELETON_PROPERTIES_SLOT) || (set == R2D_SKELETON_PROPERTIES_LINK));
    if (second || (set == R2D_SKELETON_PROPERTIES_BONE))
    {
        const unsigned int word = index - R2D_SKELETONVIEW_PROPERTIES - (second ? 1u : 0u);
        if (word >= (PROPERTIES_BONE_WORDS + args->shown->bone_parents))
        {
            EMBED_CALL(r2d_skeleton_split.opened, R2dSkeletonEditorCfg, .key = EMBED_NULL);
            return WORK_TAKEN;
        }
        if (word == PROPERTIES_BONE_WORDS)
        {
            EMBED_CALL(r2d_skeleton_parent.turned, R2dSkeletonEditorCfg, .key = EMBED_NULL);
            return WORK_TAKEN;
        }
        const unsigned int made =
            (word == PROPERTIES_NEW_WORDS)
                ? EMBED_CALL(r2d_skeleton_parent.grown, R2dSkeletonEditorCfg, .key = args->shown->key)
                : EMBED_CALL(r2d_skeleton_paths.made, R2dSkeletonEditorCfg, .key = args->shown->key,
                             .at = s_new_types[word]);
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
    const unsigned int meshes = R2D_SKELETONVIEW_PROPERTIES + properties_mesh_first(set);
    if ((properties_meshed(set) != 0u) && (index >= meshes))
    {
        return properties_mesh_press(args, index - meshes);
    }
    const unsigned int clip = properties_clip_first(args->shown);
    if (index >= (R2D_SKELETONVIEW_PROPERTIES + clip))
    {
        return EMBED_CALL(r2d_skeleton_vertices.keyed, R2dSkeletonEditorCfg, .key = args->shown->key,
                          .at = R2D_SKELETON_SHAPE_INVERSE + (index - R2D_SKELETONVIEW_PROPERTIES - clip))
                   ? WORK_EDITED
                   : WORK_TAKEN;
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
        EMBED_CALL(r2d_skeleton_parent.turned, R2dSkeletonEditorCfg, .key = EMBED_NULL);
        return WORK_TAKEN;
    }
    if ((set == R2D_SKELETON_PROPERTIES_ANIMATION) &&
        (index == (R2D_SKELETONVIEW_PROPERTIES + PROPERTIES_ANIMATION_SLIDER)))
    {
        const unsigned int slider = EMBED_CALL(r2d_skeleton_choose.begun, R2dSkeletonEditorCfg, .key = args->shown->key,
                                               .at = REDDO2D_CONSTRAINT_SLIDER);
        if (slider != 0u)
        {
            EMBED_CALL(skeletonview_cursor_put, SkeletonviewCtx, .key = args->shown->key, .line = slider);
        }
        return (slider != 0u) ? WORK_EDITED : WORK_TAKEN;
    }
    if (set == R2D_SKELETON_PROPERTIES_ANIMATION)
    {
        int (*const change)(const R2dSkeletonEditorCfg *) =
            (index == (R2D_SKELETONVIEW_PROPERTIES + PROPERTIES_ANIMATION_CLEAN)) ? r2d_skeleton_animation.cleaned
                                                                                  : r2d_skeleton_animation.layered;
        return EMBED_CALL(change, R2dSkeletonEditorCfg, .key = args->shown->key) ? WORK_EDITED : WORK_TAKEN;
    }
    if (set == R2D_SKELETON_PROPERTIES_CONSTRAINTS)
    {
        return EMBED_CALL(r2d_skeleton_constraint.settled, R2dSkeletonEditorCfg, .key = args->shown->key) ? WORK_EDITED
                                                                                                          : WORK_TAKEN;
    }
    if (set == R2D_SKELETON_PROPERTIES_IMAGE)
    {
        EMBED_CALL(r2d_skeleton_parent.turned, R2dSkeletonEditorCfg, .key = EMBED_NULL);
        return WORK_TAKEN;
    }
    if (set == R2D_SKELETON_PROPERTIES_FILES)
    {
        if (index == R2D_SKELETONVIEW_PROPERTIES)
        {
            EMBED_CALL(r2d_skeleton_files.refreshed, R2dSkeletonEditorCfg, .key = args->shown->key);
        }
        else
        {
            (void)EMBED_CALL(r2d_skeleton_files.browsing, R2dSkeletonEditorCfg, .key = args->shown->key);
        }
        return WORK_TAKEN;
    }
    // New Skin, New Event, New Animation and New Skin Placeholder put the cursor on the new statement
    const int events = (set == R2D_SKELETON_PROPERTIES_EVENTS) || (set == R2D_SKELETON_PROPERTIES_SOUND);
    if ((set == R2D_SKELETON_PROPERTIES_SKINS) || (set == R2D_SKELETON_PROPERTIES_SLOT) || events ||
        (set == R2D_SKELETON_PROPERTIES_ANIMATIONS))
    {
        const unsigned int line =
            events ? EMBED_CALL(r2d_skeleton_event.made, R2dSkeletonEditorCfg, .key = args->shown->key)
            : (set == R2D_SKELETON_PROPERTIES_ANIMATIONS)
                ? EMBED_CALL(r2d_skeleton_animation.made, R2dSkeletonEditorCfg, .key = args->shown->key)
            : (set == R2D_SKELETON_PROPERTIES_SKINS)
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
        EMBED_CALL(r2d_skeleton_paths.turned, R2dSkeletonEditorCfg, .key = EMBED_NULL);
        return WORK_TAKEN;
    }
    return EMBED_CALL(r2d_skeleton_vertices.keyed, R2dSkeletonEditorCfg, .key = args->shown->key,
                      .at = index - R2D_SKELETONVIEW_PROPERTIES - 1u)
               ? WORK_EDITED
               : WORK_TAKEN;
}
