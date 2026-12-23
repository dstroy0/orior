// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_mesh_edit.c: Edit Mesh of Spine, the edit mode of the picked mesh in setup mode. It holds the mesh of
// the text, and it writes each change of a tool into the text (skeleton_editor_mesh_tools.c).
//
// With Deformed off, the viewport shows the whole image with no deformation, and each vertex at its place on the image.
// The image is that of a mesh with a vertex in each corner. The pose bake of the editor thus reads the text with that
// mesh in place of the picked one. The place of the image in the frame stays while the mode is on.
//
// With Deformed on, the viewport shows the mesh as it looks outside of the edit mode. Each triangle then maps a place
// of the frame to its place on the image. Dim makes the image of the mesh faint, and Isolate shows no other attachment
#include "skeleton_editor_mesh_internal.h"

#include "../../../includes/arith/arith.h"
#include "../../../includes/editor/document.h"
#include "../../../includes/editor/view.h"
#include "memoria_operor/memoria_operor.h"

// the alpha of the image of the mesh while Dim is on
#define MESH_DIM 0.35f
// the least area of a triangle that maps a place of the frame to the image
#define MESH_AREA 0.000001f
// The bytes that a new mesh adds to the text at most. A number takes MESH_NUMBER of them, and a weight takes the name
// of its bone too. The statement and the words of its lists take MESH_WORDS
#define MESH_NUMBER 24u
#define MESH_WORDS 4096u

SkeletonMeshEdit g_skeleton_mesh = {.options = R2D_SKELETON_MESH_TRIANGLES,
                                    .trace = {.detail = 30u, .concavity = 50u, .refinement = 20u, .alpha = 10u}};

// the mesh of the text at a change, and the mesh that the change makes
static Reddo2dEditMesh s_mesh_text;
static Reddo2dEditMesh s_mesh_made;

// The read of a change: the run of the text, the line of the statement of the mesh, the change and its values. A read
// with no change takes the mesh of the text alone. Last comes 1 where the read did its work
typedef struct
{
    SkeletonEditorRun run;
    unsigned int line;
    int (*change)(const Reddo2dEditCfg *args);
    const Reddo2dEditCfg *args;
    int done;
} MeshEditRead;

unsigned int skeleton_editor_mesh_editing(void)
{
    return (g_skeleton_mesh.on && (skeleton_editor_mesh_offered() == R2D_SKELETON_MESH_ON)) ? 1u : 0u;
}

int skeleton_editor_mesh_flat(void)
{
    return ((g_skeleton_mesh.options & R2D_SKELETON_MESH_DEFORMED) == 0u) || g_skeleton_mesh.drawing;
}

int skeleton_editor_mesh_viewed(void)
{
    const unsigned int options = R2D_SKELETON_MESH_DIM | R2D_SKELETON_MESH_ISOLATE;
    return (skeleton_editor_mesh_editing() != 0u) &&
           (skeleton_editor_mesh_flat() || ((g_skeleton_mesh.options & options) != 0u));
}

int skeleton_editor_mesh_still(void)
{
    // a change of the mesh changes no pixel of the whole image, and its bake needs no new read of the art
    const int still = g_skeleton_mesh.own && skeleton_editor_mesh_viewed() && skeleton_editor_mesh_flat();
    g_skeleton_mesh.own = 0;
    return still;
}

void skeleton_editor_mesh_placed(const float *image, float *place_out)
{
    const Reddo2dEditMesh *const corners = &g_skeleton_mesh.corners;
    const float *const world = corners->set.world;
    // the corners go round the image from its top left, and an image has a size
    const float across = image[0] / corners->width;
    const float down = image[1] / corners->height;
    place_out[0] = world[0] + (across * (world[2] - world[0])) + (down * (world[6] - world[0]));
    place_out[1] = world[1] + (across * (world[3] - world[1])) + (down * (world[7] - world[1]));
}

float skeleton_editor_mesh_shares(const float *one, const float *two, const float *three, float x, float y,
                                  float *share)
{
    const float area = ((two[0] - one[0]) * (three[1] - one[1])) - ((three[0] - one[0]) * (two[1] - one[1]));
    if (arith_abs_f32(area) <= MESH_AREA)
    {
        return 0.0f;
    }
    share[1] = (((x - one[0]) * (three[1] - one[1])) - ((three[0] - one[0]) * (y - one[1]))) / area;
    share[2] = (((two[0] - one[0]) * (y - one[1])) - ((x - one[0]) * (two[1] - one[1]))) / area;
    share[0] = 1.0f - share[1] - share[2];
    return arith_abs_f32(area);
}

float skeleton_editor_mesh_image_at(const Reddo2dEditMesh *mesh, float x, float y, float *image_out)
{
    const Reddo2dEditMesh *const from = skeleton_editor_mesh_flat() ? &g_skeleton_mesh.corners : mesh;
    const float *const world = from->set.world;
    float least = 0.0f;
    float scale = 0.0f;
    // the triangle that holds the place has the greatest least share, and outside the mesh the nearest one goes on
    for (unsigned int at = 0u; at < from->triangles; at += 1u)
    {
        const unsigned int *const corner = &from->triangle[3u * at];
        float share[3];
        const float area = skeleton_editor_mesh_shares(&world[2u * corner[0]], &world[2u * corner[1]],
                                                       &world[2u * corner[2]], x, y, share);
        const float low = arith_min_f32(share[0], arith_min_f32(share[1], share[2]));
        if ((area == 0.0f) || ((scale != 0.0f) && (low <= least)))
        {
            continue;
        }
        const float *const one = &from->uv[2u * corner[0]];
        const float *const two = &from->uv[2u * corner[1]];
        const float *const three = &from->uv[2u * corner[2]];
        image_out[0] = ((share[0] * one[0]) + (share[1] * two[0]) + (share[2] * three[0])) * from->width;
        image_out[1] = ((share[0] * one[1]) + (share[1] * two[1]) + (share[2] * three[1])) * from->height;
        const float side = (((two[0] - one[0]) * (three[1] - one[1])) - ((three[0] - one[0]) * (two[1] - one[1]))) *
                           from->width * from->height;
        // the root of the share of the areas is the share of the lengths
        const float grown = arith_root_f32(arith_abs_f32(side) / area);
        least = (grown > 0.0f) ? low : least;
        scale = (grown > 0.0f) ? grown : scale;
    }
    return scale;
}

// the places of the vertices of the mesh in the frame, as the viewport shows them
static void mesh_places_put(void)
{
    SkeletonMeshEdit *const edit = &g_skeleton_mesh;
    const Reddo2dEditMesh *const mesh = &edit->mesh;
    if (!skeleton_editor_mesh_flat())
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = edit->places, .src = mesh->set.world,
                   .bytes = 2u * mesh->set.vertices * sizeof(float));
        return;
    }
    for (unsigned int vertex = 0u; vertex < mesh->set.vertices; vertex += 1u)
    {
        const float image[2] = {mesh->uv[2u * vertex] * mesh->width, mesh->uv[(2u * vertex) + 1u] * mesh->height};
        skeleton_editor_mesh_placed(image, &edit->places[2u * vertex]);
    }
}

// The attachment of `skeleton` at the line `line` of its statement taken as a mesh into `mesh_out`, from the pose
// `pose`. The place of the attachment, or REDDO2D_NONE where it is no mesh
static unsigned int mesh_text_taken(const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose, unsigned int line,
                                    Reddo2dEditMesh *mesh_out)
{
    unsigned int at = 0u;
    while ((at < skeleton->count.attachments) && (skeleton->attachments[at].line != line))
    {
        at += 1u;
    }
    if (at == skeleton->count.attachments)
    {
        return REDDO2D_NONE;
    }
    float size[2];
    skeleton_editor_mesh_image_read(&skeleton->attachments[at], size);
    return EMBED_CALL(reddo2d_edit_mesh.taken, Reddo2dEditCfg, .pose_read = pose, .attachment = at,
                      .image_width = size[0], .image_height = size[1], .mesh_out = mesh_out)
               ? at
               : REDDO2D_NONE;
}

// The bytes that the text takes at most with the mesh `made` in it. Each deform key can take an offset for each vertex
static size_t mesh_room(const Reddo2dSkeleton *skeleton, unsigned long long length, const Reddo2dEditMesh *made)
{
    size_t deforms = 0u;
    for (unsigned int key = 0u; (made->renewed == 0u) && (key < skeleton->count.keys); key += 1u)
    {
        deforms += (skeleton->keys[key].timeline == REDDO2D_TIMELINE_DEFORM) ? 1u : 0u;
    }
    const size_t numbers = ((size_t)made->set.vertices * 2u * (deforms + 1u)) + made->set.numbers +
                           ((size_t)made->edges * 2u) + ((size_t)made->triangles * 3u);
    // a text is under REDDO2D_FILE_BYTES, and the rooms of a mesh inside its bounds fit a size
    return (size_t)length + (numbers * MESH_NUMBER) + ((size_t)made->set.weights * REDDO2D_CHAIN_BYTES) + MESH_WORDS;
}

// The mesh `made` of the attachment `at` onto the run of the read, in place of the mesh of the text
static void mesh_run_made(MeshEditRead *read, const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose, unsigned int at,
                          const Reddo2dEditMesh *made)
{
    const size_t room = mesh_room(skeleton, read->run.length, made);
    read->run.cell = g_platform_guard->temporary_buf_alloc(room, g_skeleton_owner);
    if (read->run.cell == NULL)
    {
        return;
    }
    VerbaLinea out = mmgr_line_over(read->run.cell, room);
    unsigned int places[2] = {0u, 0u};
    unsigned int line = 0u;
    read->done = EMBED_CALL(reddo2d_edit_mesh.written, Reddo2dEditCfg, .text = read->run.text,
                            // a text under REDDO2D_FILE_BYTES fits an unsigned int
                            .length = (unsigned int)read->run.length, .skeleton_read = skeleton, .pose_read = pose,
                            .attachment = at, .mesh_read = made, .mesh_from_read = &s_mesh_text, .out = &out,
                            .places_out = places, .lines_out = &line, .owner = g_skeleton_owner);
    skeleton_editor_run_made(&read->run, places, out.at, read->done ? line : 0u);
}

// The change of the read made from the mesh of the text of `skeleton`, and written onto its run
static void mesh_change_run(const Reddo2dSkeleton *skeleton, void *context)
{
    MeshEditRead *const read = (MeshEditRead *)context;
    Reddo2dPose *const pose = skeleton_editor_vertices_posed(skeleton);
    const unsigned int at = (pose != NULL) ? mesh_text_taken(skeleton, pose, read->line, &s_mesh_text) : REDDO2D_NONE;
    if (at != REDDO2D_NONE)
    {
        Reddo2dEditCfg args = *read->args;
        args.skeleton_read = skeleton;
        args.pose_read = pose;
        args.mesh_read = (args.mesh_read != NULL) ? args.mesh_read : &s_mesh_text;
        args.mesh_out = &s_mesh_made;
        if (read->change(&args))
        {
            mesh_run_made(read, skeleton, pose, at, &s_mesh_made);
        }
    }
    if (pose != NULL)
    {
        g_platform_guard->buf_release(pose, g_skeleton_owner);
    }
}

// The edit mode begun on the mesh of the read: the mesh of the text, and the mesh with a vertex in each corner
static void mesh_begun(const Reddo2dSkeleton *skeleton, void *context)
{
    MeshEditRead *const read = (MeshEditRead *)context;
    Reddo2dPose *const pose = skeleton_editor_vertices_posed(skeleton);
    if (pose == NULL)
    {
        return;
    }
    SkeletonMeshEdit *const edit = &g_skeleton_mesh;
    read->done = (mesh_text_taken(skeleton, pose, read->line, &edit->mesh) != REDDO2D_NONE) &&
                 EMBED_CALL(reddo2d_edit_mesh.cornered, Reddo2dEditCfg, .skeleton_read = skeleton, .pose_read = pose,
                            .mesh_read = &edit->mesh, .mesh_out = &edit->corners);
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

static void mesh_begun_read(const EachTextLengthCfg *args)
{
    (void)skeleton_editor_read(
        &(SkeletonEditorRead){.text = args->text, .length = args->length, .use = mesh_begun, .context = args->context});
}

static void mesh_change_read(const EachTextLengthCfg *args)
{
    MeshEditRead *const read = (MeshEditRead *)args->context;
    read->run.text = args->text;
    read->run.length = args->length;
    (void)skeleton_editor_read(
        &(SkeletonEditorRead){.text = args->text, .length = args->length, .use = mesh_change_run, .context = read});
}

unsigned int skeleton_editor_mesh_line_changed(const char *key, unsigned int line,
                                               int (*change)(const Reddo2dEditCfg *args), const Reddo2dEditCfg *args,
                                               unsigned int drag)
{
    MeshEditRead read = {.line = line, .change = change, .args = args};
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = mesh_change_read, .context = &read);
    read.run.drag = drag;
    return skeleton_editor_run_put(key, &read.run);
}

int skeleton_editor_mesh_changed(int (*change)(const Reddo2dEditCfg *args), const Reddo2dEditCfg *args,
                                 unsigned int drag)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    if (skeleton_editor_mesh_offered() != R2D_SKELETON_MESH_ON)
    {
        return 0;
    }
    R2dSkeletonTreeRow *const row = &editor->tree[editor->attachment_row];
    const unsigned int line = skeleton_editor_mesh_line_changed(editor->key, row->line, change, args, drag);
    if (line == 0u)
    {
        return 0;
    }
    SkeletonMeshEdit *const edit = &g_skeleton_mesh;
    row->line = line;
    if (edit->on)
    {
        edit->own = 1;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &edit->mesh, .src = &s_mesh_made, .bytes = sizeof(Reddo2dEditMesh));
        mesh_places_put();
    }
    // the cursor stays on the statement of the mesh, and the mesh stays the pick
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
    const ViewInput placed = {.type = VIEW_POSITION, .row = (unsigned long long)line - 1ULL};
    (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = editor->key, .input = &placed, .err_msg = &err_msg);
    if (drag == VIEW_DRAG_NONE)
    {
        // the rows after the mesh take their new lines before the next bake. A drag reads them at its release
        skeleton_editor_tree_read();
    }
    return 1;
}

void skeleton_editor_mesh_followed(const Reddo2dSkeleton *skeleton)
{
    SkeletonMeshEdit *const edit = &g_skeleton_mesh;
    if ((skeleton_editor_mesh_editing() == 0u) || (edit->drag != SKELETON_MESH_DRAG_NONE))
    {
        return;
    }
    Reddo2dPose *const pose = skeleton_editor_vertices_posed(skeleton);
    if (pose == NULL)
    {
        return;
    }
    const unsigned int line = g_skeleton_editor.tree[g_skeleton_editor.attachment_row].line;
    const unsigned int vertices = edit->mesh.set.vertices;
    const int taken = mesh_text_taken(skeleton, pose, line, &edit->mesh) != REDDO2D_NONE;
    g_platform_guard->buf_release(pose, g_skeleton_owner);
    if (!taken)
    {
        skeleton_editor_mesh_dropped();
        return;
    }
    if (vertices != edit->mesh.set.vertices)
    {
        // the bits name vertices of another list
        EMBED_CALL(memor.set, MemoriaCfg, .dst = edit->picks, .val = 0, .bytes = sizeof(edit->picks));
    }
    mesh_places_put();
}

void skeleton_editor_mesh_reviewed(void)
{
    mesh_places_put();
    // the pose bake reads the text again as the viewport now shows it, or goes where the store has the frame
    skeleton_editor_changes_cleared();
    skeleton_editor_frame_read();
}

void skeleton_editor_mesh_dropped(void)
{
    g_skeleton_mesh.on = 0;
    g_skeleton_mesh.tracing = 0;
    skeleton_editor_mesh_tools_ended();
}

// the edit mode ended, and the viewport back to the frame of the store
static void mesh_ended(void)
{
    skeleton_editor_mesh_dropped();
    skeleton_editor_changes_cleared();
    skeleton_editor_frame_read();
}

int skeleton_editor_mesh_left(void)
{
    // a press on another row, a move of the cursor and animate mode each end the edit mode
    const int left = g_skeleton_mesh.on && (skeleton_editor_mesh_editing() == 0u);
    if (left)
    {
        mesh_ended();
    }
    return left;
}

void r2d_skeleton_mesh_edited(const R2dSkeletonEditorCfg *args)
{
    SkeletonMeshEdit *const edit = &g_skeleton_mesh;
    if (edit->on)
    {
        mesh_ended();
        return;
    }
    const SkeletonEditor *const editor = &g_skeleton_editor;
    if (skeleton_editor_mesh_offered() != R2D_SKELETON_MESH_ON)
    {
        return;
    }
    MeshEditRead read = {.line = editor->tree[editor->attachment_row].line};
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = editor->key, .each = mesh_begun_read,
                     .context = &read);
    if (!read.done)
    {
        return;
    }
    skeleton_editor_mesh_tools_ended();
    edit->on = 1;
    edit->own = 0;
    edit->tool = R2D_SKELETON_MESH_MODIFY;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = edit->picks, .val = 0, .bytes = sizeof(edit->picks));
    // the bits of the viewport can name vertices that an edit deletes
    (void)r2d_skeleton_vertices_emptied(args);
    skeleton_editor_mesh_reviewed();
}

void skeleton_editor_mesh_posed(const Reddo2dSkeleton *skeleton, Reddo2dPose *pose)
{
    if (!skeleton_editor_mesh_viewed())
    {
        return;
    }
    const unsigned int slot = g_skeleton_mesh.mesh.set.slot;
    const unsigned int options = g_skeleton_mesh.options;
    for (unsigned int at = 0u; at < skeleton->count.slots; at += 1u)
    {
        const int hides = (at != slot) && ((options & R2D_SKELETON_MESH_ISOLATE) != 0u);
        pose->slots[at].attachment = hides ? REDDO2D_NONE : pose->slots[at].attachment;
    }
    // the edit mode shows its mesh also where the `slot` shows another attachment
    pose->slots[slot].attachment = g_skeleton_mesh.mesh.set.attachment;
    pose->slots[slot].color[3] *= ((options & R2D_SKELETON_MESH_DIM) != 0u) ? MESH_DIM : 1.0f;
}

// The text of the read with the corners of the image in place of its mesh, given to the pose bake
static void mesh_corners_put(const Reddo2dSkeleton *skeleton, void *context)
{
    MeshEditRead *const read = (MeshEditRead *)context;
    Reddo2dPose *const pose = skeleton_editor_vertices_posed(skeleton);
    const unsigned int at = (pose != NULL) ? mesh_text_taken(skeleton, pose, read->line, &s_mesh_text) : REDDO2D_NONE;
    if (at != REDDO2D_NONE)
    {
        mesh_run_made(read, skeleton, pose, at, &g_skeleton_mesh.corners);
    }
    if (pose != NULL)
    {
        g_platform_guard->buf_release(pose, g_skeleton_owner);
    }
}

// the byte of the text of `text` where the line `line` from 0 starts, the end of the text for a line past it
static size_t mesh_byte(const EachTextLengthCfg *text, unsigned long long line, unsigned long long column)
{
    // a text of the view is under REDDO2D_FILE_BYTES here, and its length fits an unsigned int
    const SkeletonVertexRead read = {.text = text->text, .length = (unsigned int)text->length};
    const char *const from = (column == 0ULL) ? skeleton_editor_lines_jumped(&read, text->text, line) : NULL;
    return (from != NULL) ? (size_t)(from - text->text) : (size_t)text->length;
}

void skeleton_editor_mesh_text(const EachTextLengthCfg *args)
{
    if (!skeleton_editor_mesh_viewed() || !skeleton_editor_mesh_flat())
    {
        skeleton_editor_pose_begun(args);
        return;
    }
    const SkeletonEditor *const editor = &g_skeleton_editor;
    MeshEditRead read = {.run = {.text = args->text, .length = args->length},
                         .line = editor->tree[editor->attachment_row].line};
    (void)skeleton_editor_read(
        &(SkeletonEditorRead){.text = args->text, .length = args->length, .use = mesh_corners_put, .context = &read});
    if (read.run.line != 0u)
    {
        // the run stands between two lines of the text, and the bytes round it stay
        const size_t from = mesh_byte(args, read.run.ends[0].line, read.run.ends[0].col);
        const size_t to = mesh_byte(args, read.run.ends[1].line, read.run.ends[1].col);
        const size_t rest = (size_t)args->length - to;
        char *const whole = g_platform_guard->temporary_buf_alloc(from + read.run.bytes + rest + 1u, g_skeleton_owner);
        if (whole != NULL)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = whole, .src = args->text, .bytes = from);
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = whole + from, .src = read.run.cell, .bytes = read.run.bytes);
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = whole + from + read.run.bytes, .src = args->text + to,
                       .bytes = rest);
            skeleton_editor_pose_begun(
                &(EachTextLengthCfg){.text = whole, .length = from + read.run.bytes + rest, .context = NULL});
            g_platform_guard->buf_release(whole, g_skeleton_owner);
        }
    }
    if (read.run.cell != NULL)
    {
        g_platform_guard->buf_release(read.run.cell, g_skeleton_owner);
    }
}
