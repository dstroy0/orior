// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_transforms.c: the copy and the paste of the transforms of bones and attachments, and of the places of
// vertices, as in Spine. A copy takes the selected vertices, or else the selected bones and attachments. It keeps the
// values of each one, and its place in the world.
//
// A paste asks for World or Local first. Where the copy has each thing of the selection by its name, each takes its own
// values back. Else the first of the selection takes the first of the copy, and so on in the order of the hierarchy. A
// copy of one goes onto each of the selection.
//
// Vertices go onto the same count of vertices, in the order in which each selection took them.
//
// Setup mode writes the statements as one step of undo. In animate mode the values are changes of the bones, which Auto
// Key or K keys
#include "skeleton_editor_internal.h"

#include "../../../includes/arith/arith.h"
#include "../../../includes/editor/view.h"
#include "../../../includes/platform/platform.h"
#include "clz/clz.h"
#include "memoria_operor/memoria_operor.h"

// what the copy has: nothing or the keys of the Dopesheet, transforms, or vertices
#define TRANSFORMS_NONE 0u
#define TRANSFORMS_BONES 1u
#define TRANSFORMS_VERTICES 2u
// the least determinant of a bone that gives a place in the world back
#define TRANSFORMS_SMALL 0.0001f

// the copied transforms of one kind, in the order of their table
typedef struct
{
    unsigned int count;
    Reddo2dEditTransform copy[REDDO2D_BONES];
} TransformsCopied;

_Static_assert(REDDO2D_SLOTS <= REDDO2D_BONES, "skeleton_editor_transforms.c: a copy holds each attachment on show");

// The copy: what it has of TRANSFORMS_*, whether the paste asks for the axes, and the bones and the attachments. Then
// come the count of the vertices with their places on the bone and in the world, x and y for each
typedef struct
{
    unsigned int holds;
    int asks;
    TransformsCopied bones;
    TransformsCopied items;
    unsigned int vertices;
    float local[2u * REDDO2D_EDIT_VERTICES];
    float world[2u * REDDO2D_EDIT_VERTICES];
} SkeletonTransforms;

// The selected vertices in the order of their selection: the selection that they belong to, their bits, and their
// places with the count of them
typedef struct
{
    unsigned int shape;
    unsigned long long picks[REDDO2D_EDIT_VERTEX_WORDS];
    unsigned int count;
    unsigned int vertex[REDDO2D_EDIT_VERTICES];
} TransformsOrder;

static SkeletonTransforms s_transforms;
static TransformsOrder s_transforms_order;
// the change of the last paste
static SkeletonEditorBones s_transforms_set;
// the vertices of the copy as the read gives them
static Reddo2dEditVertices s_transforms_vertices;

void skeleton_editor_order_followed(void)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    TransformsOrder *const order = &s_transforms_order;
    if (order->shape != editor->shape)
    {
        *order = (TransformsOrder){.shape = editor->shape};
    }
    if (EMBED_CALL(memor.cmp, MemoriaCfg, .src = order->picks, .other = editor->vertex_picks,
                   .bytes = sizeof(order->picks)) == 0)
    {
        return;
    }
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < order->count; at += 1u)
    {
        const unsigned int vertex = order->vertex[at];
        const unsigned long long bits = editor->vertex_picks[vertex / 64u] >> (vertex % 64u);
        // a vertex that the selection lost gives its place to the next one
        order->vertex[count] = vertex;
        count += (unsigned int)(bits & 1ULL);
    }
    for (unsigned int word = 0u; word < REDDO2D_EDIT_VERTEX_WORDS; word += 1u)
    {
        unsigned long long added = editor->vertex_picks[word] & ~order->picks[word];
        for (; (added != 0ULL) && (count < REDDO2D_EDIT_VERTICES); added &= added - 1ULL)
        {
            // the count of the zeros under a bit of a word is below 64
            order->vertex[count] = (word * 64u) + (unsigned int)EMBED_CALL(clz.trail, ClzCfg, .val = added);
            count += 1u;
        }
        order->picks[word] = editor->vertex_picks[word];
    }
    order->count = count;
}

// the press on the selection of `skeleton` in the pose `pose`, for each bone and each attachment of it
static SkeletonEditorPress transforms_press(const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose)
{
    const unsigned long long line = skeleton_editor_cursor_line();
    unsigned int bone = REDDO2D_NONE;
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        bone = ((unsigned long long)skeleton->bones[at].line == line) ? at : bone;
    }
    return (SkeletonEditorPress){.skeleton = skeleton,
                                 .pose = pose,
                                 .bone = bone,
                                 .attachment = REDDO2D_NONE,
                                 // a line of a text under REDDO2D_FILE_BYTES fits an unsigned int
                                 .line = (unsigned int)line,
                                 .tool = REDDO2D_TOOL_TRANSLATE,
                                 .axes = REDDO2D_AXES_LOCAL,
                                 .every = 1};
}

// The attachment `at` of the selection with its drag, NULL past the last. The attachment of the cursor is one also
// where the selection has no other thing
static const Reddo2dEditDrag *transforms_item(const SkeletonEditorPress *press, unsigned int at, unsigned int *own)
{
    static Reddo2dEditDrag s_alone;
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const int alone =
        (editor->shape != 0u) && !skeleton_editor_picks_held() && (editor->mode == R2D_SKELETON_EDITOR_SETUP);
    if (!alone)
    {
        return skeleton_editor_items_kept(at, own);
    }
    *own = (at == 0u) ? skeleton_editor_item_begun(press, editor->shape - 1u, &s_alone) : REDDO2D_NONE;
    return (*own != REDDO2D_NONE) ? &s_alone : NULL;
}

// the transform of `drag` with the name `name` put after those of `copied`
static void transforms_put(TransformsCopied *copied, const char *name, const Reddo2dEditDrag *drag)
{
    if (copied->count < REDDO2D_BONES)
    {
        Reddo2dEditTransform *const copy = &copied->copy[copied->count];
        copy->local = drag->local;
        copy->world = drag->world;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = copy->name, .src = name, .bytes = sizeof(copy->name));
        copied->count += 1u;
    }
}

// the selected vertices of `skeleton` in the pose `pose` copied in the order of their selection
static void transforms_vertices_copied(const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose)
{
    const TransformsOrder *const order = &s_transforms_order;
    SkeletonTransforms *const transforms = &s_transforms;
    const Reddo2dEditVertices *const set = &s_transforms_vertices;
    const unsigned int slot = g_skeleton_editor.shape - 1u;
    if ((slot >= skeleton->count.slots) || !EMBED_CALL(reddo2d_edit.vertices_taken, Reddo2dEditCfg, .pose_read = pose,
                                                       .slot = slot, .vertices_out = &s_transforms_vertices))
    {
        return;
    }
    const float *const deformed = skeleton_editor_deform_places(slot);
    const float *const places = (deformed != NULL) ? deformed : set->world;
    const Reddo2dPoseBone *const bone = &pose->bones[skeleton->slots[slot].bone];
    const float whole = (bone->a * bone->d) - (bone->b * bone->c);
    if (arith_abs_f32(whole) <= TRANSFORMS_SMALL)
    {
        return;
    }
    transforms->vertices = 0u;
    for (unsigned int at = 0u; at < order->count; at += 1u)
    {
        const unsigned int vertex = order->vertex[at];
        if (vertex >= set->vertices)
        {
            continue;
        }
        float *const world = &transforms->world[2u * transforms->vertices];
        float *const local = &transforms->local[2u * transforms->vertices];
        world[0] = places[2u * vertex];
        world[1] = places[(2u * vertex) + 1u];
        const float across = world[0] - bone->world_x;
        const float down = world[1] - bone->world_y;
        local[0] = ((bone->d * across) - (bone->b * down)) / whole;
        local[1] = ((bone->a * down) - (bone->c * across)) / whole;
        transforms->vertices += 1u;
    }
    transforms->holds = (transforms->vertices != 0u) ? TRANSFORMS_VERTICES : transforms->holds;
}

// the selected bones and attachments of `skeleton` in the pose `pose` copied. An empty selection keeps the last copy
static void transforms_bones_copied(const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose)
{
    SkeletonTransforms *const transforms = &s_transforms;
    const SkeletonEditorPress press = transforms_press(skeleton, pose);
    skeleton_editor_bones_begun(&press);
    unsigned int own = REDDO2D_NONE;
    unsigned int other = REDDO2D_NONE;
    if ((skeleton_editor_bones_kept(0u, &own) == NULL) && (transforms_item(&press, 0u, &other) == NULL))
    {
        return;
    }
    transforms->bones.count = 0u;
    transforms->items.count = 0u;
    const Reddo2dEditDrag *kept = skeleton_editor_bones_kept(0u, &own);
    for (unsigned int at = 1u; kept != NULL; at += 1u)
    {
        transforms_put(&transforms->bones, skeleton->bones[own].name, kept);
        kept = skeleton_editor_bones_kept(at, &own);
    }
    kept = transforms_item(&press, 0u, &own);
    for (unsigned int at = 1u; kept != NULL; at += 1u)
    {
        transforms_put(&transforms->items, skeleton->slots[skeleton->attachments[own].slot].name, kept);
        kept = transforms_item(&press, at, &own);
    }
    transforms->holds = TRANSFORMS_BONES;
}

static void transforms_copied(const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonVertexRead *const read = (SkeletonVertexRead *)context;
    Reddo2dPose *const pose = skeleton_editor_vertices_posed(skeleton);
    if (pose == NULL)
    {
        return;
    }
    const unsigned int before = s_transforms.holds;
    s_transforms.holds = TRANSFORMS_NONE;
    if ((g_skeleton_editor.shape != 0u) && (s_transforms_order.count != 0u))
    {
        transforms_vertices_copied(skeleton, pose);
    }
    else
    {
        transforms_bones_copied(skeleton, pose);
    }
    read->answer = (s_transforms.holds != TRANSFORMS_NONE) ? 1u : 0u;
    s_transforms.holds = (read->answer != 0u) ? s_transforms.holds : before;
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

int r2d_skeleton_transform_copied(const R2dSkeletonEditorCfg *args)
{
    skeleton_editor_order_followed();
    SkeletonVertexRead read = {.use = transforms_copied};
    skeleton_editor_vertices_each(args->key, &read);
    return read.answer != 0u;
}

void skeleton_editor_transforms_dropped(void)
{
    s_transforms.holds = TRANSFORMS_NONE;
    s_transforms.asks = 0;
}

int r2d_skeleton_transform_asked(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    skeleton_editor_order_followed();
    const SkeletonTransforms *const transforms = &s_transforms;
    const int counted = (transforms->holds == TRANSFORMS_VERTICES) && (g_skeleton_editor.shape != 0u) &&
                        (s_transforms_order.count == transforms->vertices);
    s_transforms.asks = counted || (transforms->holds == TRANSFORMS_BONES);
    return transforms->holds != TRANSFORMS_NONE;
}

int skeleton_editor_transforms_asking(void)
{
    return s_transforms.asks;
}

void r2d_skeleton_transform_closed(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    s_transforms.asks = 0;
}

// the transform of `copied` with the name `name`, or NULL
static const Reddo2dEditTransform *transforms_named(const TransformsCopied *copied, const char *name)
{
    const Reddo2dEditTransform *found = NULL;
    for (unsigned int at = 0u; (found == NULL) && (at < copied->count); at += 1u)
    {
        const int own = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = copied->copy[at].name, .other = name,
                                   .cap = REDDO2D_CHAIN_BYTES) != EMBED_FALSE;
        found = own ? &copied->copy[at] : NULL;
    }
    return found;
}

// The transform of `copied` for the thing `at` of the selection with the name `name`. With `named` at 1 the names give
// it. Else its place gives it, or the only transform goes onto each. NULL for none
static const Reddo2dEditTransform *transforms_of(const TransformsCopied *copied, unsigned int at, const char *name,
                                                 int named)
{
    if (named)
    {
        return transforms_named(copied, name);
    }
    const unsigned int place = (copied->count == 1u) ? 0u : at;
    return (place < copied->count) ? &copied->copy[place] : NULL;
}

// the bones of the selection put into the set of the paste in the axes `axes`, each under its parent after the change
static void transforms_bones_pasted(const SkeletonEditorPress *press, Reddo2dPose *pose, unsigned int axes)
{
    const Reddo2dSkeleton *const skeleton = press->skeleton;
    const TransformsCopied *const copied = &s_transforms.bones;
    unsigned int own = REDDO2D_NONE;
    int named = 1;
    Reddo2dEditDrag *kept = skeleton_editor_bones_kept(0u, &own);
    for (unsigned int at = 1u; named && (kept != NULL); at += 1u)
    {
        named = transforms_named(copied, skeleton->bones[own].name) != NULL;
        kept = skeleton_editor_bones_kept(at, &own);
    }
    kept = skeleton_editor_bones_kept(0u, &own);
    // the kept bones have the order of the table, and there a parent stands before its children
    for (unsigned int at = 1u; kept != NULL; at += 1u)
    {
        const Reddo2dEditTransform *const copy = transforms_of(copied, at - 1u, skeleton->bones[own].name, named);
        if (copy != NULL)
        {
            Reddo2dPoseValues values;
            EMBED_CALL(reddo2d_edit.begun, Reddo2dEditCfg, .pose_read = pose, .bone = own, .tool = press->tool,
                       .axes = press->axes, .drag = kept);
            const unsigned int changed = EMBED_CALL(reddo2d_edit_transform.pasted, Reddo2dEditCfg, .drag_read = kept,
                                                    .copy_read = copy, .axes = axes, .values_out = &values);
            skeleton_editor_bones_put(&s_transforms_set, own, &kept->local, &values, changed);
            pose->bones[own].local = values;
            EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = pose);
        }
        kept = skeleton_editor_bones_kept(at, &own);
    }
}

// the attachments of the selection put into the set of the paste, on the changed bones
static void transforms_items_pasted(const SkeletonEditorPress *press, unsigned int axes)
{
    const Reddo2dSkeleton *const skeleton = press->skeleton;
    const TransformsCopied *const copied = &s_transforms.items;
    unsigned int own = REDDO2D_NONE;
    int named = 1;
    const Reddo2dEditDrag *kept = transforms_item(press, 0u, &own);
    for (unsigned int at = 1u; named && (kept != NULL); at += 1u)
    {
        named = transforms_named(copied, skeleton->slots[skeleton->attachments[own].slot].name) != NULL;
        kept = transforms_item(press, at, &own);
    }
    kept = transforms_item(press, 0u, &own);
    for (unsigned int at = 1u; kept != NULL; at += 1u)
    {
        const char *const name = skeleton->slots[skeleton->attachments[own].slot].name;
        const Reddo2dEditTransform *const copy = transforms_of(copied, at - 1u, name, named);
        if (copy != NULL)
        {
            Reddo2dPoseValues values;
            const unsigned int changed = EMBED_CALL(reddo2d_edit_transform.pasted, Reddo2dEditCfg, .drag_read = kept,
                                                    .copy_read = copy, .axes = axes, .values_out = &values);
            skeleton_editor_items_put(&s_transforms_set, own, &kept->local, &values, changed);
        }
        kept = transforms_item(press, at, &own);
    }
}

// the set of the paste made for the selection of `skeleton`, in the axes `at` of the read
static void transforms_pasted(const Reddo2dSkeleton *skeleton, void *context)
{
    const SkeletonVertexRead *const read = (const SkeletonVertexRead *)context;
    Reddo2dPose *const pose = skeleton_editor_vertices_posed(skeleton);
    if (pose == NULL)
    {
        return;
    }
    const SkeletonEditorPress press = transforms_press(skeleton, pose);
    skeleton_editor_bones_begun(&press);
    s_transforms_set.line = skeleton_editor_bones_line();
    transforms_bones_pasted(&press, pose, read->at);
    skeleton_editor_bones_begun(&press);
    transforms_items_pasted(&press, read->at);
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

int r2d_skeleton_transform_pasted(const R2dSkeletonEditorCfg *args)
{
    SkeletonTransforms *const transforms = &s_transforms;
    if (!transforms->asks)
    {
        return 0;
    }
    transforms->asks = 0;
    if (transforms->holds == TRANSFORMS_VERTICES)
    {
        skeleton_editor_order_followed();
        const TransformsOrder *const order = &s_transforms_order;
        if ((order->count != transforms->vertices) || (order->shape == 0u))
        {
            return 0;
        }
        const int world = args->axes == REDDO2D_AXES_WORLD;
        return skeleton_editor_vertices_pasted(
            args->key, &(SkeletonVertexPaste){.vertex = order->vertex,
                                              .count = order->count,
                                              .places = world ? transforms->world : transforms->local,
                                              .world = world});
    }
    s_transforms_set.count = 0u;
    s_transforms_set.items = 0u;
    SkeletonVertexRead read = {.use = transforms_pasted, .at = args->axes};
    skeleton_editor_vertices_each(args->key, &read);
    if ((s_transforms_set.count == 0u) && (s_transforms_set.items == 0u))
    {
        return 0;
    }
    const int changed = skeleton_editor_bones_changed(args->key, &s_transforms_set, VIEW_DRAG_NONE);
    skeleton_editor_compensate_released();
    // the bones on show follow the change of animate mode, also where no key takes it
    return changed || (g_skeleton_editor.mode == R2D_SKELETON_EDITOR_ANIMATE);
}
