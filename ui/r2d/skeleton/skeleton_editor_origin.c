// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_origin.c: the origin of Rotate and Scale on the vertices of the selection, as in Spine. A crosshair
// shows it. It stands at the centroid of the vertices that the tool takes, and a drag of the crosshair moves it. The
// drag snaps to the vertices of the selection. A circle shows round the crosshair where a press takes it.
//
// A moved origin belongs to its selection. Another selection, a drag of the vertices and Translate each put the origin
// back at the centroid
#include "skeleton_editor_internal.h"

#include "memoria_operor/memoria_operor.h"

// First come whether a drag moved the origin, its place then, and the selection that it belongs to: the `slot` from 1
// and the vertices. Then come whether a press holds the crosshair and whether the pointer is on it. Last comes the
// place that shows
typedef struct
{
    int moved;
    float place[2];
    unsigned int shape;
    unsigned long long picks[REDDO2D_EDIT_VERTEX_WORDS];
    int held;
    int pointed;
    float shown[2];
} SkeletonOrigin;

static SkeletonOrigin s_origin;

// 1 where a drag moved the origin of the selection on show
static int origin_kept(void)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    return s_origin.moved && (s_origin.shape == editor->shape) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_origin.picks, .other = editor->vertex_picks,
                       .bytes = sizeof(s_origin.picks)) == 0);
}

// The places of the vertices of the selection on show, with their count into `count`. NULL where the viewport shows no
// attachment as the selection
static const float *origin_vertices(unsigned int *count)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const float *places = NULL;
    for (unsigned int at = 0u; at < editor->outline_count; at += 1u)
    {
        const Reddo2dBakeOutline *const outline = &editor->outlines[at];
        if ((editor->shape == (outline->slot + 1u)) && (outline->attachment != REDDO2D_NONE))
        {
            const float *const held = skeleton_editor_deform_places(outline->slot);
            places = (held != NULL) ? held : &editor->outline_places[2u * outline->first];
            *count = (outline->count < REDDO2D_EDIT_VERTICES) ? outline->count : REDDO2D_EDIT_VERTICES;
        }
    }
    return places;
}

const float *skeleton_editor_origin(void)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const int setup = editor->mode == R2D_SKELETON_EDITOR_SETUP;
    const int tooled = (editor->tool == REDDO2D_TOOL_ROTATE) || (editor->tool == REDDO2D_TOOL_SCALE);
    // each of several selected things goes round its own origin, and no crosshair shows
    const int edits =
        (editor->path_editing && setup) || (skeleton_editor_mesh_editing() != 0u) || skeleton_editor_picks_several();
    // animate mode deforms a path alone
    // a region goes round its middle, and shows no crosshair
    const int takes = (editor->shape != 0u) && (editor->shape_type != REDDO2D_ATTACHMENT_REGION) &&
                      (setup || (editor->shape_type == REDDO2D_ATTACHMENT_PATH));
    unsigned int count = 0u;
    const float *const places = (tooled && takes && !edits) ? origin_vertices(&count) : NULL;
    if ((places == NULL) || (EMBED_CALL(reddo2d_edit_vertices.centered, Reddo2dEditCfg, .places_read = places,
                                        .count = count, .options = editor->shape_type,
                                        .vertex_picks = editor->vertex_picks, .transform_out = s_origin.shown) == 0u))
    {
        return NULL;
    }
    const int kept = origin_kept();
    s_origin.shown[0] = kept ? s_origin.place[0] : s_origin.shown[0];
    s_origin.shown[1] = kept ? s_origin.place[1] : s_origin.shown[1];
    return s_origin.shown;
}

const float *skeleton_editor_origin_given(void)
{
    return origin_kept() ? s_origin.place : NULL;
}

int skeleton_editor_origin_circled(void)
{
    return s_origin.held || s_origin.pointed;
}

// the vertex of the selection nearest to the place `x`, `y` inside `grip`, REDDO2D_NONE for none, and its place into
// `place`
static unsigned int origin_vertex(float x, float y, float grip, float *place)
{
    unsigned int count = 0u;
    const float *const places = origin_vertices(&count);
    float nearest = grip * grip;
    unsigned int found = REDDO2D_NONE;
    for (unsigned int vertex = 0u; vertex < count; vertex += 1u)
    {
        const float across = places[2u * vertex] - x;
        const float down = places[(2u * vertex) + 1u] - y;
        const float far = (across * across) + (down * down);
        const int nearer = far <= nearest;
        place[0] = nearer ? places[2u * vertex] : place[0];
        place[1] = nearer ? places[(2u * vertex) + 1u] : place[1];
        nearest = nearer ? far : nearest;
        found = nearer ? vertex : found;
    }
    return found;
}

// 1 where a press at the place of `args` takes the crosshair. A selected vertex under a crosshair that no drag moved
// takes the press, and thus one selected vertex still moves
static int origin_reached(const R2dSkeletonEditorCfg *args)
{
    const float *const origin = skeleton_editor_origin();
    if (origin == NULL)
    {
        return 0;
    }
    const float across = origin[0] - args->x;
    const float down = origin[1] - args->y;
    if (((across * across) + (down * down)) > (args->grip * args->grip))
    {
        return 0;
    }
    float place[2] = {0.0f, 0.0f};
    const unsigned int vertex = origin_vertex(args->x, args->y, args->grip, place);
    const int picked =
        (vertex != REDDO2D_NONE) && (((g_skeleton_editor.vertex_picks[vertex / 64u] >> (vertex % 64u)) & 1ULL) != 0ULL);
    return origin_kept() || !picked;
}

int r2d_skeleton_origin_pressed(const R2dSkeletonEditorCfg *args)
{
    s_origin.held = origin_reached(args);
    return s_origin.held;
}

void r2d_skeleton_origin_pointed(const R2dSkeletonEditorCfg *args)
{
    s_origin.pointed = (args->at != 0u) && origin_reached(args);
}

int skeleton_editor_origin_held(void)
{
    return s_origin.held;
}

void skeleton_editor_origin_dragged(float x, float y, float grip)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    s_origin.place[0] = x;
    s_origin.place[1] = y;
    (void)origin_vertex(x, y, grip, s_origin.place);
    s_origin.moved = 1;
    s_origin.shape = editor->shape;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_origin.picks, .src = editor->vertex_picks,
               .bytes = sizeof(s_origin.picks));
}

void skeleton_editor_origin_released(void)
{
    s_origin.held = 0;
}

void skeleton_editor_origin_dropped(void)
{
    s_origin.moved = 0;
}
