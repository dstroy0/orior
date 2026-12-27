// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_mesh_trace_test.c: the check of Trace. Each case draws an image, and the hull must hold each corner of each full
// pixel of it. The hull has the count of vertices of Detail at most, and it makes triangles. The check of the edge loop
// selection comes last
#include "../../../../../../includes/base/arith/arith.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/edit_mesh.h"
#include "../../../ui/cli/cli_check.h"

#include "memoria_operor/memoria_operor.h"

// the side of the images of the check, and the alpha of a full pixel and of a thin one
#define CHECK_SIDE 64u
#define CHECK_FULL 0xff000000u
#define CHECK_THIN 0x20000000u

static Color s_pixels[CHECK_SIDE * CHECK_SIDE];
static Raster s_image = {.width = CHECK_SIDE, .height = CHECK_SIDE, .pixels = s_pixels};
static Reddo2dEditMesh s_from;
// a pose of one bone at the origin, with one `slot` on it, which places the vertices
static Reddo2dSlot s_slot;
static Reddo2dSkeleton s_skeleton;
static Reddo2dPose s_pose;
static Reddo2dEditMesh s_made;

static void image_cleared(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_pixels, .val = 0, .bytes = EMBED_SIZEOF(s_pixels));
}

// the pixels from `left`, `top` to `right`, `bottom` at the color `color`
static void box_put(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom, Color color)
{
    for (unsigned int y = top; y < bottom; y += 1u)
    {
        for (unsigned int x = left; x < right; x += 1u)
        {
            s_pixels[(y * CHECK_SIDE) + x] = color;
        }
    }
}

// a full disc of the radius `radius` with its middle at `x`, `y`
static void disc_put(float x, float y, float radius)
{
    for (unsigned int down = 0u; down < CHECK_SIDE; down += 1u)
    {
        for (unsigned int across = 0u; across < CHECK_SIDE; across += 1u)
        {
            const float right = ((float)across + 0.5f) - x;
            const float below = ((float)down + 0.5f) - y;
            Color *const pixel = &s_pixels[(down * CHECK_SIDE) + across];
            *pixel = (((right * right) + (below * below)) <= (radius * radius)) ? CHECK_FULL : *pixel;
        }
    }
}

// Trace of the image with `settings` into the mesh of the check, on an image of twice the units of its pixels
static int traced(const Reddo2dEditTrace *settings)
{
    s_from.width = 2.0f * (float)CHECK_SIDE;
    s_from.height = 2.0f * (float)CHECK_SIDE;
    s_from.hull = 4u;
    s_from.set.vertices = 4u;
    static const float s_corners[8] = {0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1.0f};
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        s_from.uv[at] = s_corners[at];
        s_from.set.number[at] = s_corners[at] * 2.0f * (float)CHECK_SIDE;
    }
    s_skeleton.slots = &s_slot;
    s_pose.skeleton = &s_skeleton;
    s_pose.bones[0].a = 1.0f;
    s_pose.bones[0].d = 1.0f;
    return EMBED_CALL(reddo2d_edit_mesh.traced, Reddo2dEditCfg, .pose_read = &s_pose, .mesh_read = &s_from,
                      .mesh_out = &s_made, .image_read = &s_image, .trace_read = settings, .owner = g_view_owner);
}

// 1 where the place `x`, `y` in pixels is in the hull of the mesh, or within a hundredth of a pixel of it
static int hull_holds(float x, float y)
{
    int inside = 0;
    int near = 0;
    for (unsigned int vertex = 0u; vertex < s_made.hull; vertex += 1u)
    {
        const unsigned int next = ((vertex + 1u) == s_made.hull) ? 0u : (vertex + 1u);
        const float one[2] = {s_made.uv[2u * vertex] * (float)CHECK_SIDE,
                              s_made.uv[(2u * vertex) + 1u] * (float)CHECK_SIDE};
        const float two[2] = {s_made.uv[2u * next] * (float)CHECK_SIDE,
                              s_made.uv[(2u * next) + 1u] * (float)CHECK_SIDE};
        const float move[2] = {two[0] - one[0], two[1] - one[1]};
        const float whole = (move[0] * move[0]) + (move[1] * move[1]);
        const float along = (whole > 0.0f) ? ((((x - one[0]) * move[0]) + ((y - one[1]) * move[1])) / whole) : 0.0f;
        const float held = arith_min_f32(arith_max_f32(along, 0.0f), 1.0f);
        const float off[2] = {x - (one[0] + (held * move[0])), y - (one[1] + (held * move[1]))};
        near = near || (((off[0] * off[0]) + (off[1] * off[1])) < 0.0001f);
        const int spans = (one[1] > y) != (two[1] > y);
        inside ^= spans && (x < (one[0] + ((move[0] * (y - one[1])) / (spans ? move[1] : 1.0f))));
    }
    return inside || near;
}

// The count of the corners of the pixels at the alpha `alpha` or above that are outside the hull
static unsigned int pixels_lost(unsigned int alpha)
{
    unsigned int lost = 0u;
    for (unsigned int at = 0u; at < (CHECK_SIDE * CHECK_SIDE); at += 1u)
    {
        for (unsigned int corner = 0u; ((s_pixels[at] >> 24) >= alpha) && (corner < 4u); corner += 1u)
        {
            const float x = (float)((at % CHECK_SIDE) + (corner & 1u));
            const float y = (float)((at / CHECK_SIDE) + (corner >> 1u));
            lost += hull_holds(x, y) ? 0u : 1u;
        }
    }
    return lost;
}

// the area of the hull in pixels
static float hull_area(void)
{
    float area = 0.0f;
    for (unsigned int vertex = 0u; vertex < s_made.hull; vertex += 1u)
    {
        const unsigned int next = ((vertex + 1u) == s_made.hull) ? 0u : (vertex + 1u);
        area += (s_made.uv[2u * vertex] * s_made.uv[(2u * next) + 1u]) -
                (s_made.uv[2u * next] * s_made.uv[(2u * vertex) + 1u]);
    }
    return arith_abs_f32(area) * 0.5f * (float)(CHECK_SIDE * CHECK_SIDE);
}

static void shapes_checked(void)
{
    const Reddo2dEditTrace plain = {.detail = 0u, .concavity = 50u, .alpha = 128u};
    image_cleared();
    cli_check(!traced(&plain), "Trace of an image with no pixel is a refusal");
    box_put(8u, 16u, 40u, 48u, CHECK_FULL);
    cli_check(traced(&plain) && (s_made.hull == 4u) && (s_made.set.vertices == 4u) && (pixels_lost(1u) == 0u) &&
                  (arith_abs_f32(hull_area() - 1024.0f) < 0.1f),
              "Trace of a box gives its four corners");
    image_cleared();
    box_put(0u, 0u, CHECK_SIDE, CHECK_SIDE, CHECK_FULL);
    cli_check(traced(&plain) && (s_made.hull == 4u) && (arith_abs_f32(hull_area() - 4096.0f) < 0.1f),
              "Trace of a full image gives the corners of the image");
    image_cleared();
    disc_put(32.0f, 32.0f, 24.0f);
    cli_check(traced(&plain) && (s_made.hull <= 4u) && (pixels_lost(1u) == 0u),
              "Trace of a disc at Detail 0 holds it with four vertices");
    const float coarse = hull_area();
    const Reddo2dEditTrace fine = {.detail = 50u, .concavity = 50u, .alpha = 128u};
    cli_check(traced(&fine) && (s_made.hull > 4u) && (s_made.hull <= 34u) && (pixels_lost(1u) == 0u) &&
                  (hull_area() < coarse),
              "more Detail gives more vertices and a smaller hull, and cuts off no pixel");
}

// The area of the convex hull of the pixels of a disc with the radius 28, in the middle of the image. No convex hull
// that holds each pixel is smaller
#define CHECK_DISC_HULL 2536.0f

// The hull of a disc lies close to its pixels. With 22 vertices at most, it is not one part of a hundred larger than
// the convex hull of the pixels
static void close_checked(void)
{
    image_cleared();
    disc_put(32.0f, 32.0f, 28.0f);
    const Reddo2dEditTrace fine = {.detail = 30u, .concavity = 50u, .refinement = 20u, .alpha = 128u};
    cli_check(traced(&fine) && (s_made.hull <= 22u) && (pixels_lost(1u) == 0u) &&
                  (hull_area() < (1.01f * CHECK_DISC_HULL)),
              "the hull of a disc lies close to its pixels");
}

static void islands_checked(void)
{
    const Reddo2dEditTrace fine = {.detail = 60u, .concavity = 100u, .refinement = 20u, .alpha = 128u};
    image_cleared();
    disc_put(12.0f, 12.0f, 9.0f);
    disc_put(50.0f, 50.0f, 11.0f);
    box_put(48u, 2u, 60u, 9u, CHECK_FULL);
    cli_check(traced(&fine) && (s_made.hull <= 40u) && (pixels_lost(1u) == 0u) && (hull_area() < 2048.0f),
              "one hull holds each island of the image");
    image_cleared();
    box_put(8u, 8u, 56u, 20u, CHECK_FULL);
    box_put(8u, 20u, 20u, 56u, CHECK_FULL);
    const Reddo2dEditTrace six = {.detail = 4u, .concavity = 100u, .alpha = 128u};
    cli_check(traced(&six) && (s_made.hull == 6u) && (pixels_lost(1u) == 0u) &&
                  (arith_abs_f32(hull_area() - 1008.0f) < 0.1f),
              "Trace keeps the concave corner of an L");
}

static void settings_checked(void)
{
    const Reddo2dEditTrace high = {.detail = 0u, .concavity = 50u, .alpha = 128u};
    const Reddo2dEditTrace low = {.detail = 0u, .concavity = 50u, .alpha = 16u};
    image_cleared();
    box_put(16u, 16u, 48u, 48u, CHECK_THIN);
    box_put(24u, 24u, 40u, 40u, CHECK_FULL);
    cli_check(traced(&high) && (arith_abs_f32(hull_area() - 256.0f) < 0.1f),
              "Trace ignores a pixel under the threshold");
    cli_check(traced(&low) && (arith_abs_f32(hull_area() - 1024.0f) < 0.1f), "a lower threshold takes that pixel");
    const Reddo2dEditTrace padded = {.detail = 0u, .concavity = 50u, .alpha = 128u, .padding = 4u};
    cli_check(traced(&padded) && (arith_abs_f32(hull_area() - 576.0f) < 0.1f), "Padding adds space on each side");
    image_cleared();
    disc_put(20.0f, 22.0f, 17.0f);
    disc_put(44.0f, 40.0f, 15.0f);
    int simple = 1;
    int differs = 0;
    float first = 0.0f;
    for (unsigned int seed = 0u; seed < 12u; seed += 1u)
    {
        const Reddo2dEditTrace again = {.detail = 20u, .concavity = 50u, .alpha = 128u, .seed = seed};
        simple = simple && traced(&again) && (pixels_lost(1u) == 0u);
        first = (seed == 0u) ? hull_area() : first;
        differs = differs || (arith_abs_f32(hull_area() - first) > 0.01f);
    }
    cli_check(simple && differs, "Refresh gives another hull that cuts off no pixel");
    const Reddo2dEditTrace refined = {.detail = 20u, .concavity = 50u, .refinement = 100u, .alpha = 128u};
    cli_check(traced(&refined) && (pixels_lost(1u) == 0u) && (hull_area() <= (first + 0.01f)),
              "Refinement gives a hull that is not larger");
}

// an image with no order, whose outline has more corners than the bound at one cell for each pixel
static void noise_checked(void)
{
    static Color s_noise[512u * 512u];
    unsigned int state = 1u;
    for (unsigned int at = 0u; at < (512u * 512u); at += 1u)
    {
        state = (state * 1664525u) + 1013904223u;
        s_noise[at] = ((state >> 30) == 0u) ? CHECK_FULL : 0u;
    }
    s_image = (Raster){.width = 512u, .height = 512u, .pixels = s_noise};
    const Reddo2dEditTrace fine = {.detail = 100u, .concavity = 100u, .refinement = 100u, .alpha = 128u, .padding = 1u};
    cli_check(traced(&fine) && (s_made.hull <= 64u), "an image with very many corners gives a hull");
}

// a mesh of 8 by 8 with a vertex in the middle of each of two sides, and a manual line between them
static void loop_checked(void)
{
    static const float s_places[12] = {0.0f, 0.0f, 4.0f, 0.0f, 8.0f, 0.0f, 8.0f, 8.0f, 4.0f, 8.0f, 0.0f, 8.0f};
    s_from.width = 8.0f;
    s_from.height = 8.0f;
    s_from.hull = 6u;
    s_from.set.vertices = 6u;
    s_from.edges = 1u;
    s_from.edge[0] = 1u;
    s_from.edge[1] = 4u;
    for (unsigned int at = 0u; at < 12u; at += 1u)
    {
        s_from.uv[at] = s_places[at] / 8.0f;
    }
    unsigned long long picks[REDDO2D_EDIT_VERTEX_WORDS] = {0ULL};
    cli_check(EMBED_CALL(reddo2d_edit_mesh.edge_picked, Reddo2dEditCfg, .mesh_read = &s_from, .x = 2.0f, .y = 0.2f,
                         .grip = 0.5f, .picks_out = picks) &&
                  (picks[0] == 3ULL),
              "a press on an edge selects its two vertices");
    picks[0] = 0ULL;
    cli_check(EMBED_CALL(reddo2d_edit_mesh.edge_picked, Reddo2dEditCfg, .mesh_read = &s_from, .x = 2.0f, .y = 0.2f,
                         .grip = 0.5f, .options = REDDO2D_MESH_LOOP, .picks_out = picks) &&
                  (picks[0] == 7ULL),
              "an edge loop goes on in a line and ends at a corner");
    cli_check(EMBED_CALL(reddo2d_edit_mesh.edge_picked, Reddo2dEditCfg, .mesh_read = &s_from, .x = 4.1f, .y = 4.0f,
                         .grip = 0.5f, .options = REDDO2D_MESH_LOOP, .picks_out = picks) &&
                  (picks[0] == 23ULL),
              "a manual edge adds its vertices to the selection");
    cli_check(!EMBED_CALL(reddo2d_edit_mesh.edge_picked, Reddo2dEditCfg, .mesh_read = &s_from, .x = 2.0f, .y = 4.0f,
                          .grip = 0.5f, .picks_out = picks),
              "a press off each edge selects none");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    shapes_checked();
    close_checked();
    islands_checked();
    settings_checked();
    noise_checked();
    loop_checked();
    return cli_on_check();
}
