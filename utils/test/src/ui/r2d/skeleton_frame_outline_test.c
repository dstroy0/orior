// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_frame_outline_test.c: the check of the finds in the outlines of a frame, with no editor. Two regions lie one
// over the other, a box stands to the right of them, and a path under them
#include "../../../../../includes/platform/platform.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_frame_outline.h"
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

#define OUTLINES 4u

static const float s_places[] = {0.0f,  0.0f,  10.0f, 0.0f,  10.0f, 10.0f, 0.0f,  10.0f, 5.0f,  5.0f,  15.0f, 5.0f,
                                 15.0f, 15.0f, 5.0f,  15.0f, 20.0f, 0.0f,  30.0f, 0.0f,  30.0f, 8.0f,  20.0f, 8.0f,
                                 -9.0f, 30.0f, 0.0f,  30.0f, 9.0f,  30.0f, 20.0f, 30.0f, 29.0f, 30.0f, 38.0f, 30.0f};
static const Reddo2dBakeOutline s_outlines[OUTLINES] = {
    {.slot = 0u, .attachment = 0u, .type = REDDO2D_ATTACHMENT_REGION, .first = 0u, .count = 4u},
    {.slot = 1u, .attachment = 1u, .type = REDDO2D_ATTACHMENT_REGION, .first = 4u, .count = 4u},
    {.slot = 2u, .attachment = 2u, .type = REDDO2D_ATTACHMENT_BOUNDINGBOX, .first = 8u, .count = 4u},
    {.slot = 3u, .attachment = 3u, .type = REDDO2D_ATTACHMENT_PATH, .first = 12u, .count = 6u}};
static Reddo2dSlot s_slots[OUTLINES];
static Reddo2dAttachment s_attachments[OUTLINES] = {{.type = REDDO2D_ATTACHMENT_REGION},
                                                    {.type = REDDO2D_ATTACHMENT_REGION},
                                                    {.type = REDDO2D_ATTACHMENT_BOUNDINGBOX},
                                                    {.type = REDDO2D_ATTACHMENT_PATH}};
static Reddo2dSkeleton s_skeleton;
static unsigned long long s_foreign[REDDO2D_ATTACHMENTS / 64u];

// the `slot` in front at `x`, `y` in the draw order `order`
static unsigned int front(const unsigned int *order, float x, float y)
{
    return EMBED_CALL(r2d_skeleton_frame_outline.front, R2dSkeletonFrameOutlineCfg, .skeleton_read = &s_skeleton,
                      .outlines_read = s_outlines, .count = OUTLINES, .places_read = s_places,
                      .foreign_read = s_foreign, .order_read = order, .x = x, .y = y);
}

// the bits of the slots in the box of the drag from `x`, `y` to `right`, `bottom`
static unsigned long long boxed(float x, float y, float right, float bottom, int images, int others)
{
    const float drag[4] = {x, y, right, bottom};
    unsigned long long slots[1] = {0ULL};
    EMBED_CALL(r2d_skeleton_frame_outline.boxed, R2dSkeletonFrameOutlineCfg, .skeleton_read = &s_skeleton,
               .outlines_read = s_outlines, .count = OUTLINES, .places_read = s_places, .foreign_read = s_foreign,
               .drag_read = drag, .images = images, .others = others, .slots_out = slots);
    return slots[0];
}

// the `slot` and the vertex nearest to `x`, `y`, as `slot` * 16 and the vertex, REDDO2D_NONE for none
static unsigned int vertex(float x, float y, unsigned int slot, int others)
{
    unsigned int found = REDDO2D_NONE;
    unsigned int place = REDDO2D_NONE;
    EMBED_CALL(r2d_skeleton_frame_outline.vertex, R2dSkeletonFrameOutlineCfg, .outlines_read = s_outlines,
               .count = OUTLINES, .places_read = s_places, .foreign_read = s_foreign, .x = x, .y = y, .grip = 3.0f,
               .slot = slot, .others = others, .slot_out = &found, .vertex_out = &place);
    return (found != REDDO2D_NONE) ? ((found * 16u) + place) : REDDO2D_NONE;
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    s_skeleton.slots = s_slots;
    s_skeleton.attachments = s_attachments;
    s_skeleton.count.slots = OUTLINES;
    s_skeleton.count.attachments = OUTLINES;
    const unsigned int up[OUTLINES] = {0u, 1u, 2u, 3u};
    const unsigned int down[OUTLINES] = {1u, 0u, 2u, 3u};
    cli_check((front(up, 7.0f, 7.0f) == 1u) && (front(down, 7.0f, 7.0f) == 0u),
              "the last of the draw order is in front");
    cli_check((front(up, 2.0f, 2.0f) == 0u) && (front(up, 25.0f, 4.0f) == REDDO2D_NONE), "a press takes images alone");
    cli_check(boxed(1.0f, 1.0f, 26.0f, 9.0f, 1, 1) == 7ULL, "a box takes each thing that it touches");
    cli_check((boxed(26.0f, 9.0f, 1.0f, 1.0f, 1, 0) == 3ULL) && (boxed(26.0f, 9.0f, 1.0f, 1.0f, 0, 1) == 4ULL),
              "a kind with its selection off takes no box");
    cli_check(boxed(-1.0f, 29.0f, 1.0f, 31.0f, 1, 1) == 8ULL, "a box takes a path");
    cli_check(vertex(29.0f, 1.0f, REDDO2D_NONE, 1) == ((2u * 16u) + 1u), "a press takes the nearest vertex");
    cli_check((vertex(29.0f, 1.0f, 2u, 0) == ((2u * 16u) + 1u)) && (vertex(29.0f, 1.0f, 3u, 0) == REDDO2D_NONE),
              "the selection alone takes a press");
    cli_check((vertex(0.0f, 0.0f, 0u, 1) == REDDO2D_NONE) && (vertex(25.0f, 4.0f, 2u, 1) == REDDO2D_NONE),
              "a region has no vertex, and a press past the grip takes none");
    s_foreign[0] = 6ULL;
    cli_check((front(up, 7.0f, 7.0f) == 0u) && (vertex(29.0f, 1.0f, REDDO2D_NONE, 1) == REDDO2D_NONE),
              "a press takes no attachment of a pinned skin");
    float middle[2] = {0.0f, 0.0f};
    EMBED_CALL(r2d_skeleton_frame_outline.middle, R2dSkeletonFrameOutlineCfg, .outline_read = &s_outlines[2],
               .places_read = s_places, .middle_out = middle);
    cli_check((middle[0] == 25.0f) && (middle[1] == 4.0f), "a name tag stands at the middle of its outline");
    cli_check(EMBED_CALL(r2d_skeleton_frame_outline.imaged, R2dSkeletonFrameOutlineCfg,
                         .type = REDDO2D_ATTACHMENT_LINKEDMESH) &&
                  !EMBED_CALL(r2d_skeleton_frame_outline.imaged, R2dSkeletonFrameOutlineCfg,
                              .type = REDDO2D_ATTACHMENT_CLIPPING),
              "a linked mesh draws an image, and a clip draws none");
    return cli_on_check();
}
