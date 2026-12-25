// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_mesh_place_test.c: the check of a place of a mesh in the frame and on its image. The mesh is a square of two
// triangles, from 100, 100 to 140, 120 in the frame, with an image of 20 by 10
#include "../../../../../../includes/base/arith/arith.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/edit_mesh_place.h"
#include "../../../ui/cli/cli_check.h"

static Reddo2dEditMesh s_mesh;
static Reddo2dSkeleton s_skeleton;
static Reddo2dKey s_keys[2];
static const float s_world[8] = {100.0f, 100.0f, 140.0f, 100.0f, 140.0f, 120.0f, 100.0f, 120.0f};
static const float s_uv[8] = {0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1.0f};
static const unsigned int s_triangle[6] = {0u, 1u, 2u, 0u, 2u, 3u};

// 1 where the place `place` is at `x`, `y`
static int stands(const float *place, float x, float y)
{
    return (arith_abs_f32(place[0] - x) < 0.001f) && (arith_abs_f32(place[1] - y) < 0.001f);
}

static void places_checked(void)
{
    float place[2] = {0.0f, 0.0f};
    const float scale = EMBED_CALL(reddo2d_mesh_place.imaged, Reddo2dMeshPlaceCfg, .mesh_read = &s_mesh, .x = 110.0f,
                                   .y = 115.0f, .place_out = place);
    cli_check(stands(place, 5.0f, 7.5f) && (arith_abs_f32(scale - 0.5f) < 0.001f),
              "a place of the frame has its place on the image, and the scale between them");
    (void)EMBED_CALL(reddo2d_mesh_place.imaged, Reddo2dMeshPlaceCfg, .mesh_read = &s_mesh, .x = 150.0f, .y = 110.0f,
                     .place_out = place);
    cli_check(stands(place, 25.0f, 5.0f), "outside the mesh, the nearest triangle goes on");
    EMBED_CALL(reddo2d_mesh_place.cornered, Reddo2dMeshPlaceCfg, .mesh_read = &s_mesh, .x = 5.0f, .y = 7.5f,
               .place_out = place);
    cli_check(stands(place, 110.0f, 115.0f), "a place on the image goes back to its place in the frame");
    const unsigned int near = EMBED_CALL(reddo2d_mesh_place.nearest, Reddo2dMeshPlaceCfg, .places_read = s_world,
                                         .count = 4u, .x = 138.0f, .y = 119.0f, .grip = 4.0f);
    const unsigned int far = EMBED_CALL(reddo2d_mesh_place.nearest, Reddo2dMeshPlaceCfg, .places_read = s_world,
                                        .count = 4u, .x = 120.0f, .y = 110.0f, .grip = 4.0f);
    cli_check((near == 2u) && (far == REDDO2D_NONE), "the nearest vertex is inside the grip, or there is none");
}

static void borders_checked(void)
{
    // the vertex at the top left alone, near the left side and the top side
    const unsigned long long picks[REDDO2D_EDIT_VERTEX_WORDS] = {1ULL};
    float lines[4u * REDDO2D_MESH_PLACE_SIDES] = {0.0f};
    const unsigned int count = EMBED_CALL(reddo2d_mesh_place.bordered, Reddo2dMeshPlaceCfg, .mesh_read = &s_mesh,
                                          .vertex_picks = picks, .grip = 1.0f, .lines_out = lines);
    cli_check((count == 2u) && stands(&lines[0], 100.0f, 100.0f) && stands(&lines[2], 100.0f, 120.0f) &&
                  stands(&lines[4], 100.0f, 100.0f) && stands(&lines[6], 140.0f, 100.0f),
              "the two sides of the image near the vertex lie in the frame");
}

static void rooms_checked(void)
{
    const size_t plain = EMBED_CALL(reddo2d_mesh_place.mesh_room, Reddo2dMeshPlaceCfg, .skeleton_read = &s_skeleton,
                                    .length = 100ULL, .mesh_read = &s_mesh);
    s_keys[0].timeline = REDDO2D_TIMELINE_DEFORM;
    const size_t keyed = EMBED_CALL(reddo2d_mesh_place.mesh_room, Reddo2dMeshPlaceCfg, .skeleton_read = &s_skeleton,
                                    .length = 100ULL, .mesh_read = &s_mesh);
    s_mesh.renewed = 1u;
    const size_t renewed = EMBED_CALL(reddo2d_mesh_place.mesh_room, Reddo2dMeshPlaceCfg, .skeleton_read = &s_skeleton,
                                      .length = 100ULL, .mesh_read = &s_mesh);
    s_mesh.renewed = 0u;
    cli_check((plain > 100u) && (keyed > plain) && (renewed == plain),
              "a deform key takes room, and the keys of a new mesh take none");
    const size_t set = EMBED_CALL(reddo2d_mesh_place.vertices_room, Reddo2dMeshPlaceCfg, .skeleton_read = &s_skeleton,
                                  .length = 100ULL, .vertices_read = &s_mesh.set);
    cli_check(set > 100u, "the vertices of a path take room in the text");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    s_mesh.width = 20.0f;
    s_mesh.height = 10.0f;
    s_mesh.triangles = 2u;
    s_mesh.set.vertices = 4u;
    s_skeleton.keys = s_keys;
    s_skeleton.count.keys = 2u;
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        s_mesh.set.world[at] = s_world[at];
        s_mesh.uv[at] = s_uv[at];
    }
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        s_mesh.triangle[at] = s_triangle[at];
    }
    places_checked();
    borders_checked();
    rooms_checked();
    return cli_on_check();
}
