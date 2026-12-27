// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_ghost_test.c: the check of the list, the layer and the lines of the ghosts, with no editor
#include "../../../../../includes/platform/platform.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_ghost.h"
#include "../cli/cli_check.h"

// the ghosts and the lines of this check at most
#define GHOSTS 16u
#define LINES 8u

void r2d_said(const R2dCfg *args)
{
    cli_check(0, args->text);
}

int r2d_refused(const R2dCfg *args)
{
    cli_check(0, args->text);
    return 1;
}

static R2dSkeletonGhost s_ghosts[GHOSTS];
static R2dSkeletonGhost s_spare[GHOSTS];
static R2dSkeletonGhostLine s_lines[LINES];

// the settings with every ghost off, a step of 3 for Frames and of 1 for Keys, and 6 frames to each side
static R2dSkeletonGhostSettings settings_made(void)
{
    return (R2dSkeletonGhostSettings){.colors = {0xff200fa0u, 0x0f20ffa0u, 1u, 2u, 0xff200fa0u, 0x0f20ffffu},
                                      .looks = {R2D_SKELETON_GHOST_IMAGES, 0u, R2D_SKELETON_GHOST_IMAGES, 0u},
                                      .sliders = {6.0f, 6.0f, 3.0f, 6.0f, 6.0f, 1.0f, 3.0f, 3.0f, 0.0f, 0.0f, 0.0f}};
}

// the ghosts round the frame `at` of an animation of 10 frames, with the keys at the frames 0, 5 and 10
static unsigned int listed(const R2dSkeletonGhostSettings *settings, float at, int loops, unsigned int room)
{
    static const R2dSkeletonSheetKey s_keys[] = {{.frame = 0u}, {.frame = 5u}, {.frame = 5u}, {.frame = 10u}};
    return EMBED_CALL(r2d_skeleton_ghost.listed, R2dSkeletonGhostCfg, .settings = settings, .at = at, .frames = 10u,
                      .loops = loops, .keys = s_keys, .key_count = 4u, .ghosts_out = s_ghosts, .spare = s_spare,
                      .room = room);
}

static void list_checked(void)
{
    R2dSkeletonGhostSettings settings = settings_made();
    cli_check(listed(&settings, 4.0f, 0, GHOSTS) == 0u, "no check gives no ghost");
    settings.checks[R2D_SKELETON_GHOST_FRAMES] = 7u;
    cli_check((listed(&settings, 4.0f, 0, GHOSTS) == 3u) && (s_ghosts[0].distance == -3.0f) &&
                  (s_ghosts[1].distance == 3.0f) && (s_ghosts[1].color == 0x0f20ffa0u) && (s_ghosts[2].frame == 4.0f) &&
                  (s_ghosts[2].color == 0xff200fa0u),
              "Frames has a ghost at each step on each side, and Current comes last");
    settings.options = 1u << R2D_SKELETON_GHOST_ANCHOR;
    cli_check((listed(&settings, 4.0f, 0, GHOSTS) == 5u) && (s_ghosts[0].frame == 9.0f) &&
                  (s_ghosts[1].frame == 0.0f) && (s_ghosts[2].frame == 6.0f) && (s_ghosts[3].frame == 3.0f),
              "Anchor counts the steps from the frame 0, and the farthest ghost comes first");
    cli_check(listed(&settings, 4.0f, 0, 2u) == 2u, "the list stops at its room");
    settings.options = 0u;
    settings.checks[R2D_SKELETON_GHOST_FRAMES] = 1u << R2D_SKELETON_GHOST_BEFORE;
    cli_check((listed(&settings, 1.0f, 1, GHOSTS) == 2u) && (s_ghosts[0].frame == 5.0f) && (s_ghosts[1].frame == 8.0f),
              "with a loop, a ghost before the start wraps");
    settings.checks[R2D_SKELETON_GHOST_FRAMES] = 0u;
    settings.checks[R2D_SKELETON_GHOST_KEYS] = 3u;
    cli_check((listed(&settings, 4.0f, 0, GHOSTS) == 3u) && (s_ghosts[0].frame == 10.0f) &&
                  (s_ghosts[1].frame == 0.0f) && (s_ghosts[2].frame == 5.0f),
              "Keys has a ghost at each frame with a key, each frame once");
    settings.sliders[R2D_SKELETON_GHOST_SECTION_SLIDERS + 2u] = 2.0f;
    cli_check((listed(&settings, 4.0f, 0, GHOSTS) == 2u) && (s_ghosts[0].frame == 10.0f) && (s_ghosts[1].frame == 0.0f),
              "the step of Keys counts the frames with a key");
    settings.looks[2] = R2D_SKELETON_GHOST_NONE;
    cli_check(listed(&settings, 4.0f, 0, GHOSTS) == 0u, "a ghost with no image and no outline is not in the list");
}

static void layer_checked(void)
{
    R2dSkeletonGhostSettings settings = settings_made();
    settings.sliders[R2D_SKELETON_GHOST_OFFSETS] = 2.0f;
    settings.sliders[R2D_SKELETON_GHOST_OFFSETS + 1u] = 1.0f;
    const R2dSheetFrame sheet = {.width = 3u, .height = 3u, .offset_x = 5, .offset_y = 1};
    const R2dSkeletonGhost ghosts[] = {
        {.distance = -1.0f, .images = R2D_SKELETON_GHOST_SOLID, .color = 0xff0000ffu, .sheet = sheet},
        {.distance = 0.0f, .outline = R2D_SKELETON_GHOST_SILHOUETTE, .color = 0x00ff00ffu, .sheet = sheet},
        {.distance = 9.0f, .outline = R2D_SKELETON_GHOST_XRAY, .color = 0x00ff00ffu, .sheet = sheet}};
    R2dSkeletonGhostLayer layer = {0};
    const embed_word most = EMBED_CALL(r2d_skeleton_ghost.laid, R2dSkeletonGhostCfg, .settings = &settings,
                                       .ghosts = ghosts, .count = 3u, .height = 16u, .layer_out = &layer);
    cli_check((most == 9u) && (layer.x == 3) && (layer.y == 12) && (layer.width == 5u) && (layer.height == 4u),
              "the layer holds the images of each ghost with its move, and Xray has no images");
    Color cells[20] = {0u};
    Color rows[6] = {0u};
    const Color solid[9] = {0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu,
                            0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu};
    const R2dSkeletonGhostPixels pixels = {.pixels = solid, .pitch = 3u, .x = 5, .y = 12, .width = 3u, .height = 3u};
    layer.pixels = cells;
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        EMBED_CALL(r2d_skeleton_ghost.put, R2dSkeletonGhostCfg, .settings = &settings, .ghost = &ghosts[at],
                   .pixels = &pixels, .layer = &layer, .rows = rows, .room = 3u);
    }
    cli_check((cells[5] == 0xffff0000u) && (cells[0] == 0u), "Solid gives each pixel the color of the ghost");
    cli_check((cells[2] == 0xff00ff00u) && (cells[8] == 0u) && (cells[14] == 0xff00ff00u),
              "Silhouette puts the edge alone, over the ghost before it");
}

static void lines_checked(void)
{
    R2dSkeletonGhostSettings settings = settings_made();
    const Reddo2dBakeOutline outlines[] = {
        {.attachment = 0u, .type = REDDO2D_ATTACHMENT_MESH, .first = 0u, .count = 4u}};
    const float places[8] = {0.0f, 0.0f, 4.0f, 0.0f, 0.0f, 4.0f, 1.0f, 1.0f};
    const float moved[8] = {0.0f, 0.0f, 4.0f, 3.0f, 0.0f, 5.0f, 1.0f, 1.0f};
    const unsigned int hulls[1] = {3u};
    const R2dSkeletonGhostShape shape = {.outlines = outlines, .count = 1u, .places = places};
    const R2dSkeletonGhostShape other = {.outlines = outlines, .count = 1u, .places = moved};
    const R2dSkeletonGhost ghost = {.color = 0x11223344u};
    unsigned int count =
        EMBED_CALL(r2d_skeleton_ghost.rayed, R2dSkeletonGhostCfg, .settings = &settings, .ghost = &ghost,
                   .shape = shape, .hulls = hulls, .lines_out = s_lines, .room = LINES);
    cli_check((count == 3u) && (s_lines[0].color == 0x44112233u) && (s_lines[2].ends[1] == 4.0f) &&
                  (s_lines[2].ends[3] == 0.0f),
              "Xray has a line for each edge of the hull");
    count = EMBED_CALL(r2d_skeleton_ghost.vectors, R2dSkeletonGhostCfg, .settings = &settings, .shape = shape,
                       .other = other, .check = R2D_SKELETON_GHOST_AFTER, .lines_out = s_lines, .count = count,
                       .room = LINES);
    cli_check((count == 5u) && (s_lines[3].color == 0xff0f20ffu) && (s_lines[3].ends[3] == 3.0f),
              "Motion Vectors has a line for each vertex that moves, after the lines there");
    settings.sliders[R2D_SKELETON_GHOST_OFFSETS - 1u] = 2.0f;
    cli_check(EMBED_CALL(r2d_skeleton_ghost.vectors, R2dSkeletonGhostCfg, .settings = &settings, .shape = shape,
                         .other = other, .lines_out = s_lines, .room = LINES) == 1u,
              "a line shorter than the threshold does not show");
    cli_check(EMBED_CALL(r2d_skeleton_ghost.rayed, R2dSkeletonGhostCfg, .settings = &settings, .ghost = &ghost,
                         .shape = shape, .hulls = hulls, .lines_out = s_lines, .count = 7u, .room = LINES) == LINES,
              "the lines stop at their room");
}

// the frame of the side `check` of Motion Vectors, 3 frames from the frame `at` of an animation of 10 frames
static float side_of(unsigned int check, float at, int loops)
{
    const R2dSkeletonGhostSettings settings = settings_made();
    return EMBED_CALL(r2d_skeleton_ghost.side, R2dSkeletonGhostCfg, .settings = &settings, .check = check, .at = at,
                      .frames = 10u, .loops = loops);
}

static float slid(unsigned int slider, float share)
{
    return EMBED_CALL(r2d_skeleton_ghost.slid, R2dSkeletonGhostCfg, .slider = slider, .number = share);
}

static float ended(unsigned int slider, float number)
{
    return EMBED_CALL(r2d_skeleton_ghost.ended, R2dSkeletonGhostCfg, .slider = slider, .number = number);
}

static void numbers_checked(void)
{
    cli_check((side_of(R2D_SKELETON_GHOST_BEFORE, 1.0f, 1) == 8.0f) &&
                  (side_of(R2D_SKELETON_GHOST_BEFORE, 1.0f, 0) == 0.0f) &&
                  (side_of(R2D_SKELETON_GHOST_AFTER, 8.0f, 0) == 9.0f),
              "a side of Motion Vectors wraps with a loop, and stops at the ends with none");
    cli_check((slid(0u, 0.0f) == 1.0f) && (slid(0u, 2.0f) == R2D_SKELETON_GHOST_FRAMES_MOST) &&
                  (slid(R2D_SKELETON_GHOST_OFFSETS - 1u, 0.0f) == 0.0f) &&
                  (slid(R2D_SKELETON_GHOST_OFFSETS, 0.0f) == -R2D_SKELETON_GHOST_OFFSET_MOST),
              "a drag of a slider gives whole numbers inside its ends");
    cli_check((ended(2u, 0.0f) > 0.0f) && (ended(2u, 0.0f) < 1.0f) &&
                  (ended(R2D_SKELETON_GHOST_SECTION_SLIDERS + 2u, 0.0f) == 1.0f) &&
                  (ended(R2D_SKELETON_GHOST_OFFSETS, 900.0f) == R2D_SKELETON_GHOST_OFFSET_MOST),
              "a typed number stays inside the ends of its slider");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(1u << 26u);
    list_checked();
    layer_checked();
    lines_checked();
    numbers_checked();
    return cli_on_check();
}
