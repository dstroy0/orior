// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_deform.c: the deforms of animate mode, as Spine keys a move of vertices. A drag of the vertices of a
// mesh, a path, a `boundingbox` or a clip gives its attachment a change that no key holds. Images of Compensation gives
// one to each attachment with vertices of a bone. The editor holds the new numbers of each such attachment. The pose
// takes them in place of those of the text, and thus the image and the outline show them.
//
// Auto Key keys a change at each move of the drag, and K keys it with the changes of the bones. A key writes the deform
// of the attachment at the frame on show (dopesheet.h). A linked mesh with Timelines keys its parent. A change of the
// frame on show or of the mode loses the change, as it loses a change of a bone.
//
// The row of each such attachment in the tree has a key button in animate mode, as in Spine. The button shows red where
// a deform key of the attachment stands at the frame on show. It shows orange where the editor keeps a change of it,
// and green else.
//
// The vertices of the selection that stand off their setup pose at the frame on show have a mark. The viewport draws
// them in pink
#include "skeleton_editor_internal.h"

#include "../../../includes/editor/view.h"
#include "memoria_operor/memoria_operor.h"

// the words of the bits of the attachments
#define DEFORM_BITS ((REDDO2D_ATTACHMENTS + 63u) / 64u)

// The deforms that no key holds. The cell has the numbers of each attachment one after the other, and then the same
// again as the press of a drag had them. Its room counts the numbers of one half.
// Three sets have a bit for each attachment that a key names. They are its change, its wait for the next put of keys,
// and its change at the press. Last come the slot of the marked vertices from 1, 0 for none, and a bit for each marked
// vertex
typedef struct
{
    float *cell;
    unsigned int room;
    unsigned long long changed[DEFORM_BITS];
    unsigned long long keying[DEFORM_BITS];
    unsigned long long pressed[DEFORM_BITS];
    unsigned int marked;
    unsigned long long marks[REDDO2D_EDIT_VERTEX_WORDS];
} SkeletonDeform;

static SkeletonDeform s_deform;
// the vertices of an attachment that its key button keys, kept here until the take gives all of them
static Reddo2dEditVertices s_deform_taken;

// the bit of the attachment `at` in `bits`
static int deform_bit(const unsigned long long *bits, unsigned int at)
{
    return (at < REDDO2D_ATTACHMENTS) && (((bits[at / 64u] >> (at % 64u)) & 1ULL) != 0ULL);
}

// the attachment whose numbers the attachment `at` shows: the parent of a linked mesh, else itself
static const Reddo2dAttachment *deform_source(const Reddo2dSkeleton *skeleton, unsigned int at)
{
    const Reddo2dAttachment *const attachment = &skeleton->attachments[at];
    return (attachment->type == REDDO2D_ATTACHMENT_LINKEDMESH) ? &skeleton->attachments[attachment->parent]
                                                               : attachment;
}

// The place of the first number of the attachment `at` in a half of the cell. The count of the attachments as `at`
// gives the count of all the numbers. A key in the text does not move it
static unsigned int deform_first(const Reddo2dSkeleton *skeleton, unsigned int at)
{
    unsigned int first = 0u;
    for (unsigned int before = 0u; before < at; before += 1u)
    {
        first += deform_source(skeleton, before)->numbers;
    }
    return first;
}

// Room in each half of the cell for `count` numbers. 1, or 0 where the pool gives no larger cell. The cell is on the
// persistent tier, as a change lives from its drag to its key, over many frames
static int deform_room_taken(unsigned int count)
{
    if (count <= s_deform.room)
    {
        return 1;
    }
    float *const cell = g_platform_guard->persistent_buf_alloc(2u * (size_t)count * sizeof(float), g_skeleton_owner);
    if (cell == NULL)
    {
        return 0;
    }
    if (s_deform.cell != NULL)
    {
        g_platform_guard->buf_release(s_deform.cell, g_skeleton_owner);
    }
    // a larger count comes with another text, and the changes of the old one go
    skeleton_editor_deform_cleared();
    s_deform.cell = cell;
    s_deform.room = count;
    return 1;
}

// 1 where the numbers `held` have the bones of each vertex of `source` in `skeleton`. An edit of the text from outside
// can change them before the changes go
static int deform_fits(const Reddo2dSkeleton *skeleton, const Reddo2dAttachment *source, const float *held)
{
    const float *const setup = &skeleton->numbers[source->first_number];
    int fits = 1;
    unsigned int number = 0u;
    for (unsigned int vertex = 0u; fits && (source->weighted != 0u) && (vertex < source->vertices); vertex += 1u)
    {
        fits = held[number] == setup[number];
        // the count of the bones of a vertex is a whole number that the read keeps from 1 to 7
        number += 1u + (3u * (unsigned int)setup[number]);
    }
    return fits;
}

// The numbers of each attachment with a bit in `bits` given to its `slot` in `pose`, from the half of the cell at
// `half`. With `alone` at 1, each other `slot` takes the numbers of its text
static void deform_given(Reddo2dPose *pose, const unsigned long long *bits, const float *half, int alone)
{
    const Reddo2dSkeleton *const skeleton = pose->skeleton;
    for (unsigned int slot = 0u; slot < skeleton->count.slots; slot += 1u)
    {
        Reddo2dPoseSlot *const own = &pose->slots[slot];
        const unsigned int target = (own->attachment < skeleton->count.attachments)
                                        ? skeleton_editor_keyer(skeleton, own->attachment)
                                        : REDDO2D_NONE;
        own->numbers = alone ? NULL : own->numbers;
        if (!deform_bit(bits, target))
        {
            continue;
        }
        const Reddo2dAttachment *const source = deform_source(skeleton, target);
        const unsigned int first = deform_first(skeleton, target);
        const int fits = ((first + source->numbers) <= s_deform.room) && deform_fits(skeleton, source, half + first);
        own->numbers = fits ? (half + first) : own->numbers;
    }
}

void skeleton_editor_deform_posed(Reddo2dPose *pose)
{
    deform_given(pose, s_deform.changed, s_deform.cell, 0);
}

void skeleton_editor_deform_pressed(void)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_deform.pressed, .src = s_deform.changed,
               .bytes = sizeof(s_deform.pressed));
    if (skeleton_editor_deform_held())
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_deform.cell + s_deform.room, .src = s_deform.cell,
                   .bytes = (size_t)s_deform.room * sizeof(float));
    }
}

void skeleton_editor_deform_press_posed(Reddo2dPose *pose)
{
    // a cell that a move took after the press holds no press, and then each bit is 0
    deform_given(pose, s_deform.pressed, (s_deform.cell != NULL) ? (s_deform.cell + s_deform.room) : NULL, 1);
}

void skeleton_editor_deform_moved(const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose,
                                  const Reddo2dEditVertices *made)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const unsigned int shown = pose->slots[made->slot].attachment;
    const unsigned int target =
        (shown < skeleton->count.attachments) ? skeleton_editor_keyer(skeleton, shown) : REDDO2D_NONE;
    if ((target >= REDDO2D_ATTACHMENTS) || (deform_source(skeleton, target)->numbers != made->numbers) ||
        !deform_room_taken(deform_first(skeleton, skeleton->count.attachments)))
    {
        return;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_deform.cell + deform_first(skeleton, target), .src = made->number,
               .bytes = (size_t)made->numbers * sizeof(float));
    s_deform.changed[target / 64u] |= 1ULL << (target % 64u);
    // a change of another frame went with that frame
    editor->change_at = editor->at;
    editor->change_serial += 1ULL;
}

int skeleton_editor_deform_held(void)
{
    unsigned long long any = 0ULL;
    for (unsigned int word = 0u; word < DEFORM_BITS; word += 1u)
    {
        any |= s_deform.changed[word];
    }
    return any != 0ULL;
}

void skeleton_editor_deform_cleared(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_deform.changed, .val = 0, .bytes = sizeof(s_deform.changed));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_deform.keying, .val = 0, .bytes = sizeof(s_deform.keying));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_deform.pressed, .val = 0, .bytes = sizeof(s_deform.pressed));
}

void skeleton_editor_deform_keying(void)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_deform.keying, .src = s_deform.changed,
               .bytes = sizeof(s_deform.keying));
}

void skeleton_editor_deform_keyed(int written)
{
    for (unsigned int word = 0u; word < DEFORM_BITS; word += 1u)
    {
        s_deform.changed[word] &= ~(written ? s_deform.keying[word] : 0ULL);
        s_deform.keying[word] = 0ULL;
    }
}

int skeleton_editor_deform_put(const Reddo2dSkeleton *skeleton, unsigned int animation, SkeletonKeysTake *take,
                               unsigned int *any)
{
    int kept = 1;
    for (unsigned int at = 0u; kept && (at < skeleton->count.attachments); at += 1u)
    {
        if (!deform_bit(s_deform.keying, at))
        {
            continue;
        }
        *any = 1u;
        kept = EMBED_CALL(reddo2d_dopesheet.deformed, Reddo2dDopesheetCfg, .skeleton_read = skeleton,
                          .animation = animation, .slot = skeleton->attachments[at].slot, .attachment = at,
                          .numbers_read = s_deform.cell + deform_first(skeleton, at), .frame = g_skeleton_editor.at,
                          .entries = take->entries, .entries_count = take->count,
                          .entries_room = R2D_SKELETON_EDITOR_SHEET_KEYS, .entries_count_out = &take->count,
                          .text_out = take->text, .length = take->length, .text_room = SKELETON_KEYS_BODY,
                          .length_out = &take->length);
    }
    return kept;
}

void skeleton_editor_deform_states(void)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const int animate = (editor->mode == R2D_SKELETON_EDITOR_ANIMATE) && (editor->span.frames != 0u);
    for (unsigned int row = 0u; row < editor->rows; row += 1u)
    {
        const unsigned int shape = editor->tree_shapes[row];
        const int keyed = skeleton_editor_mark_held(SKELETON_EDITOR_DEFORM_MARK(shape, editor->at));
        const unsigned int held = keyed ? R2D_SKELETON_EDITOR_KEY_KEYED : R2D_SKELETON_EDITOR_KEY_NONE;
        const unsigned int state = deform_bit(s_deform.changed, shape) ? R2D_SKELETON_EDITOR_KEY_CHANGED : held;
        editor->tree[row].key_state = (animate && (shape != REDDO2D_NONE)) ? state : R2D_SKELETON_EDITOR_KEY_OFF;
    }
}

// The vertices of the attachment `at` of the read at the frame on show become its deform, where its `slot` shows it
// there. The answer of the read is 1 where the editor keeps them
static void deform_taken(const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonVertexRead *const read = (SkeletonVertexRead *)context;
    if (read->at >= skeleton->count.attachments)
    {
        return;
    }
    Reddo2dPose *const pose = skeleton_editor_vertices_posed(skeleton);
    if (pose == NULL)
    {
        return;
    }
    const unsigned int slot = skeleton->attachments[read->at].slot;
    const unsigned int shown = (slot < skeleton->count.slots) ? pose->slots[slot].attachment : REDDO2D_NONE;
    if ((shown < skeleton->count.attachments) && (skeleton_editor_keyer(skeleton, shown) == read->at) &&
        EMBED_CALL(reddo2d_edit.vertices_taken, Reddo2dEditCfg, .pose_read = pose, .slot = slot,
                   .vertices_out = &s_deform_taken))
    {
        skeleton_editor_deform_moved(skeleton, pose, &s_deform_taken);
        read->answer = deform_bit(s_deform.changed, read->at) ? 1u : 0u;
    }
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

int r2d_skeleton_key_deformed(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const unsigned int shape = (args->at < editor->rows) ? editor->tree_shapes[args->at] : REDDO2D_NONE;
    if ((shape >= REDDO2D_ATTACHMENTS) || (editor->mode != R2D_SKELETON_EDITOR_ANIMATE))
    {
        return 0;
    }
    const int held = deform_bit(s_deform.changed, shape);
    if (!held)
    {
        SkeletonVertexRead read = {.use = deform_taken, .at = shape};
        skeleton_editor_vertices_each(args->key, &read);
        if (read.answer == 0u)
        {
            return 0;
        }
    }
    const unsigned long long bit = 1ULL << (shape % 64u);
    s_deform.keying[shape / 64u] |= bit;
    const int written = skeleton_editor_visible_key(VIEW_DRAG_NONE);
    // the vertices as the frame shows them are no change
    s_deform.changed[shape / 64u] &= ~(held ? 0ULL : bit);
    return written;
}

void skeleton_editor_deform_marked(const Reddo2dSkeleton *skeleton, const Reddo2dEditVertices *set)
{
    const int animate = g_skeleton_editor.mode == R2D_SKELETON_EDITOR_ANIMATE;
    s_deform.marked = animate ? (set->slot + 1u) : 0u;
    if (animate)
    {
        EMBED_CALL(reddo2d_edit_vertices.deformed, Reddo2dEditCfg, .skeleton_read = skeleton, .vertices_read = set,
                   .picks_out = s_deform.marks);
    }
}

const unsigned long long *skeleton_editor_deform_marks(void)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const int shows = (editor->mode == R2D_SKELETON_EDITOR_ANIMATE) && !editor->playing && (editor->shape != 0u) &&
                      (s_deform.marked == editor->shape);
    return shows ? s_deform.marks : NULL;
}
