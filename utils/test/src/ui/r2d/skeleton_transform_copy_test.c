// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_transform_copy_test.c: the check of the copy of transforms and of the places of vertices, with no editor
#include "../../../../../includes/platform/platform.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_transform_copy.h"
#include "../cli/cli_check.h"

void r2d_said(const R2dCfg *args)
{
    cli_check(0, args->text);
}

int r2d_refused(const R2dCfg *args)
{
    cli_check(0, args->text);
    return 1;
}

static R2dSkeletonTransformCopied s_copied;
static R2dSkeletonVertexOrder s_order;
static Reddo2dEditVertices s_vertices;

// a drag whose bone turns by `turn` put into the copy with the name `name`
static void put(const char *name, float turn)
{
    const Reddo2dEditDrag drag = {.local = {.rotation = turn}};
    EMBED_CALL(r2d_skeleton_transform_copy.put, R2dSkeletonTransformCopyCfg, .copied_out = &s_copied, .name = name,
               .drag = &drag);
}

// the turn that the thing `at` with the name `name` takes from the copy, -1 for none
static float given(unsigned int at, const char *name, int by_name)
{
    const Reddo2dEditTransform *const copy =
        EMBED_CALL(r2d_skeleton_transform_copy.given, R2dSkeletonTransformCopyCfg, .copied = &s_copied, .at = at,
                   .name = name, .by_name = by_name);
    return (copy != EMBED_NULL) ? copy->local.rotation : -1.0f;
}

static int named(const char *name)
{
    return EMBED_CALL(r2d_skeleton_transform_copy.named, R2dSkeletonTransformCopyCfg, .copied = &s_copied,
                      .name = name);
}

static void copies_checked(void)
{
    put("root.arm", 10.0f);
    cli_check((given(3u, "root.leg", 0) == 10.0f) && named("root.arm") && !named("root.leg"),
              "a copy of one goes onto each thing of the selection");
    put("root.leg", 20.0f);
    cli_check((given(0u, "root.leg", 1) == 20.0f) && (given(0u, "root.leg", 0) == 10.0f),
              "a thing takes the copy with its name, or else the one at its place");
    cli_check((given(2u, "root", 0) == -1.0f) && (given(0u, "root", 1) == -1.0f),
              "a place past the copy and a lost name give no transform");
}

// the order after a change of the selection `shape` to the bits `picks` of its first word
static void ordered(unsigned int shape, unsigned long long picks)
{
    const unsigned long long words[REDDO2D_EDIT_VERTEX_WORDS] = {picks};
    EMBED_CALL(r2d_skeleton_transform_copy.ordered, R2dSkeletonTransformCopyCfg, .shape = shape, .picks = words,
               .order_out = &s_order);
}

static void order_checked(void)
{
    ordered(1u, 4ULL);
    ordered(1u, 5ULL);
    ordered(1u, 7ULL);
    cli_check((s_order.count == 3u) && (s_order.vertex[0] == 2u) && (s_order.vertex[1] == 0u) &&
                  (s_order.vertex[2] == 1u),
              "the vertices keep the order in which the selection took them");
    ordered(1u, 3ULL);
    cli_check((s_order.count == 2u) && (s_order.vertex[0] == 0u) && (s_order.vertex[1] == 1u),
              "a vertex that the selection lost goes out of the order");
    ordered(2u, 8ULL);
    cli_check((s_order.count == 1u) && (s_order.vertex[0] == 3u), "another attachment begins a new order");
}

static void places_checked(void)
{
    s_order = (R2dSkeletonVertexOrder){.count = 3u, .vertex = {1u, 9u, 0u}};
    s_vertices.vertices = 2u;
    s_vertices.world[0] = 5.0f;
    s_vertices.world[1] = 1.0f;
    s_vertices.world[2] = 7.0f;
    s_vertices.world[3] = 3.0f;
    // the bone stands at 5, 1, and its x axis goes up with the scale 2
    Reddo2dPoseBone bone = {.b = -1.0f, .c = 2.0f, .world_x = 5.0f, .world_y = 1.0f};
    float world[8] = {0.0f};
    float local[8] = {0.0f};
    unsigned int count = EMBED_CALL(r2d_skeleton_transform_copy.places, R2dSkeletonTransformCopyCfg, .order = &s_order,
                                    .vertices = &s_vertices, .bone = &bone, .world_out = world, .local_out = local);
    cli_check((count == 2u) && (world[0] == 7.0f) && (world[1] == 3.0f) && (world[2] == 5.0f),
              "the places go by the order, and a lost vertex has none");
    cli_check((local[0] == 1.0f) && (local[1] == -2.0f) && (local[2] == 0.0f) && (local[3] == 0.0f),
              "the local places are those on the bone");
    bone.c = 0.0f;
    count = EMBED_CALL(r2d_skeleton_transform_copy.places, R2dSkeletonTransformCopyCfg, .order = &s_order,
                       .vertices = &s_vertices, .bone = &bone, .world_out = world, .local_out = local);
    cli_check(count == 0u, "a bone with a scale of 0 gives no places");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(1u << 26u);
    copies_checked();
    order_checked();
    places_checked();
    return cli_on_check();
}
