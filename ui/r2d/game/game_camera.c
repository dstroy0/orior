// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_camera.c: the camera of the Scene (game_camera.h), with the calls of the editor that move it (game_editor.h).
// Its state is one static record, as that of the play is (game_play.c).
//
// The camera keeps the place of the room at the middle of the Scene. Thus a new size of the panel shows more of the
// room on each side alike. The top left of the frame is a whole pixel of the raster, and no line of the room blurs
#include "game_camera.h"
#include "game_live.h"
#include "game_picks.h"
#include "game_tree_internal.h"

#include "../../../includes/arith/arith.h"
#include "../../../includes/command_line/commands.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "game_tree.h"

// the largest whole zoom, and the largest zoom that a frame of the selection takes
#define CAMERA_NEAREST 64
#define CAMERA_FRAMED 16

// the most pixels of the raster that a zoom below 1 averages for the Scene
#define CAMERA_PIXELS (1ULL << 25u)

// the least and the greatest place of a room, in 16.16
#define CAMERA_LEAST (-32768LL * REDDO2D_FIXED(1))
#define CAMERA_MOST (32767LL * REDDO2D_FIXED(1))

// half of the side that a row with no box takes in a frame of the selection, in 16.16
#define CAMERA_POINT ((long long)REDDO2D_FIXED(16))

// The camera. First its zoom: 1 and above is a whole scale, below -1 is the share -zoom, and 0 is a camera with no
// place. Then the place of the room at its middle, in 16.16. Then the largest zoom and the largest share that the game
// takes. Then 1 while it follows the instances that the Hierarchy marks (game_tree_internal.h). Last, the lens and the
// size of the last look
typedef struct
{
    int zoom;
    long long x;
    long long y;
    int nearest;
    int farthest;
    unsigned int locked;
    GameLens lens;
    unsigned int width;
    unsigned int height;
} GameCamera;

// the shares of a zoom below 1, the largest share first
static const int s_shares[] = {8, 6, 4, 3, 2};
#define CAMERA_SHARES ((unsigned int)(sizeof(s_shares) / sizeof(s_shares[0])))

static GameCamera s_camera = {.nearest = CAMERA_NEAREST, .farthest = 8};

// a mark for each instance that a command of the camera takes
static unsigned char s_marks[REDDO2D_INSTANCES];

// the zoom above the whole zoom `zoom`: one more, or a quarter more where that is more
static int camera_above(int zoom)
{
    const int quarter = zoom / 4;
    return zoom + ((quarter > 1) ? quarter : 1);
}

// The next zoom from `zoom` toward the room, inside the limit of the game
static int camera_nearer(int zoom)
{
    if (zoom >= 1)
    {
        const int above = camera_above(zoom);
        return (above > s_camera.nearest) ? s_camera.nearest : above;
    }
    for (unsigned int at = 0u; at < CAMERA_SHARES; at += 1u)
    {
        if (s_shares[at] < -zoom)
        {
            return -s_shares[at];
        }
    }
    return 1;
}

// The next zoom from `zoom` away from the room, inside the limit of the game
static int camera_farther(int zoom)
{
    if (zoom > 1)
    {
        int below = 1;
        while (camera_above(below) < zoom)
        {
            below = camera_above(below);
        }
        return below;
    }
    const int share = (zoom < 0) ? -zoom : 1;
    for (unsigned int at = CAMERA_SHARES; at > 0u; at -= 1u)
    {
        if ((s_shares[at - 1u] > share) && (s_shares[at - 1u] <= s_camera.farthest))
        {
            return -s_shares[at - 1u];
        }
    }
    return zoom;
}

// the scale of the raster and the share of the frame at the zoom `zoom`
static GameLens camera_lens(int zoom)
{
    // a zoom is a small number, and a share has no sign
    return (GameLens){.scale = (zoom > 1) ? (unsigned int)zoom : 1u, .shrink = (zoom < -1) ? (unsigned int)-zoom : 1u};
}

// The place of the room at the left or the top of a raster of `pixels` pixels at `scale`, whose middle is `middle`. The
// middle first moves inside the places of a room, and the start is a whole pixel of the raster
static long long camera_start(long long *middle, unsigned int pixels, unsigned int scale)
{
    const long long half = ((long long)pixels * REDDO2D_FIXED(1)) / (2LL * scale);
    const long long least = CAMERA_LEAST + half;
    const long long most = CAMERA_MOST - half;
    const long long inside = (*middle < least) ? least : ((*middle > most) ? most : *middle);
    *middle = (least > most) ? 0LL : inside;
    const long long center = game_lens_floored((*middle * scale) + (REDDO2D_FIXED(1) / 2), REDDO2D_FIXED(1));
    const long long left = (center - (long long)(pixels / 2u)) * REDDO2D_FIXED(1);
    const long long start = game_lens_floored(left, (long long)scale);
    return (start < CAMERA_LEAST) ? CAMERA_LEAST : start;
}

// The camera begun on the view of the game: its middle, at the largest whole scale that fits the Scene inside the
// margin
static void camera_begun(const GameCameraCfg *args)
{
    const Reddo2dWorld *const world = &args->runner->world;
    const unsigned int margins = 2u * args->margin;
    const unsigned int fit = EMBED_CALL(reddo2d_runner.scale, Reddo2dRunnerCfg, .runner_read = args->runner,
                                        .width = (args->width > margins) ? (args->width - margins) : 1u,
                                        .height = (args->height > margins) ? (args->height - margins) : 1u);
    s_camera.zoom = (fit > (unsigned int)s_camera.nearest) ? s_camera.nearest : (int)fit;
    s_camera.x = (long long)world->view_x + (world->view_width / 2);
    s_camera.y = (long long)world->view_y + (world->view_height / 2);
}

// The box of the instance `index` in 16.16 of the room, as left, top, right and bottom. It is the mask of the instance,
// or a square about its place where it has none. 1, or 0 where the instance does not live
static int camera_box(const Reddo2dWorld *world, unsigned int index, long long box[4])
{
    const unsigned int row = game_live_row(&(GameLiveCfg){.index = index});
    if (row == REDDO2D_NONE)
    {
        return 0;
    }
    PhysicsBox mask;
    EMBED_CALL(reddo2d_world.boxed, Reddo2dWorldCfg, .world_read = world, .row = row, .x = world->x[row],
               .y = world->y[row], .box_out = &mask);
    const int masked = (mask.right > mask.left) && (mask.bottom > mask.top);
    box[0] = masked ? (long long)mask.left : ((long long)world->x[row] - CAMERA_POINT);
    box[1] = masked ? (long long)mask.top : ((long long)world->y[row] - CAMERA_POINT);
    box[2] = masked ? (long long)mask.right : ((long long)world->x[row] + CAMERA_POINT);
    box[3] = masked ? (long long)mask.bottom : ((long long)world->y[row] + CAMERA_POINT);
    return 1;
}

// The box round each instance that the camera follows, as camera_box gives one. 1, or 0 with none that lives
static int camera_followed(const Reddo2dRunner *runner, long long box[4])
{
    int lives = 0;
    for (unsigned int at = 0u; at < runner->play.game.count.placements; at += 1u)
    {
        long long own[4];
        if (game_tree_follows(at) && camera_box(&runner->world, at, own))
        {
            box[0] = (lives && (box[0] < own[0])) ? box[0] : own[0];
            box[1] = (lives && (box[1] < own[1])) ? box[1] : own[1];
            box[2] = (lives && (box[2] > own[2])) ? box[2] : own[2];
            box[3] = (lives && (box[3] > own[3])) ? box[3] : own[3];
            lives = 1;
        }
    }
    return lives;
}

// The instances of the active row with the instance `index` marked as those that the camera follows. They are the
// selected ones, or the one instance that carries the light of the row
static void camera_marked(const GameCameraCfg *args)
{
    const unsigned int count = args->runner->play.game.count.placements;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        // while the row of a light is the active one, no instance is in the selection
        const int takes = (at == args->index) || r2d_game_picks.has(&(R2dGamePicksCfg){.index = at});
        s_marks[at] = takes ? 1u : 0u;
    }
    game_tree_followed(s_marks);
}

// the camera put with its middle at the middle of `box`
static void camera_centered(const long long box[4])
{
    s_camera.x = (box[0] + box[2]) / 2LL;
    s_camera.y = (box[1] + box[3]) / 2LL;
}

// 1 where `box` covers half of the Scene of the last look at most, on each axis, at the zoom `zoom`
static int camera_fits(const long long box[4], int zoom)
{
    const GameLens lens = camera_lens(zoom);
    return ((2LL * game_lens_pixels(&lens, box[2] - box[0], 0u)) <= (long long)s_camera.width) &&
           ((2LL * game_lens_pixels(&lens, box[3] - box[1], 1u)) <= (long long)s_camera.height);
}

// the camera put on `box`, at the largest zoom that shows it in half of the Scene
static void camera_framed(const long long box[4])
{
    camera_centered(box);
    int zoom = -s_shares[0];
    int nearer = camera_nearer(zoom);
    while ((nearer != zoom) && (nearer <= CAMERA_FRAMED) && camera_fits(box, nearer))
    {
        zoom = nearer;
        nearer = camera_nearer(zoom);
    }
    s_camera.zoom = (zoom < -s_camera.farthest) ? -s_camera.farthest : zoom;
}

void game_camera_cleared(const GameCameraCfg *args)
{
    (void)args;
    s_camera = (GameCamera){.nearest = CAMERA_NEAREST, .farthest = s_shares[0]};
}

void game_camera_looked(const GameCameraCfg *args)
{
    if (s_camera.zoom == 0)
    {
        camera_begun(args);
    }
    long long box[4];
    if ((s_camera.locked != 0u) && camera_followed(args->runner, box))
    {
        camera_centered(box);
    }
    GameLens lens = camera_lens(s_camera.zoom);
    const unsigned long long pixels = (unsigned long long)args->width * args->height;
    while ((lens.shrink > 1u) && ((pixels * lens.shrink * lens.shrink) > CAMERA_PIXELS))
    {
        lens.shrink -= 1u;
    }
    if (s_camera.zoom < 0)
    {
        // a share is a small number, and thus it fits an int
        s_camera.zoom = (lens.shrink > 1u) ? -(int)lens.shrink : 1;
    }
    const unsigned int across = args->width * lens.shrink;
    const unsigned int down = args->height * lens.shrink;
    lens.x = camera_start(&s_camera.x, across, lens.scale);
    lens.y = camera_start(&s_camera.y, down, lens.scale);
    s_camera.lens = lens;
    s_camera.width = args->width;
    s_camera.height = args->height;
    *args->lens_out = lens;
    // the start of a frame lies inside the places of a room, which 16.16 holds
    *args->seen_out =
        (Reddo2dRunnerSeen){.x = (embed_i32)lens.x, .y = (embed_i32)lens.y, .width = across, .height = down};
}

int game_camera_refused(const GameCameraCfg *args)
{
    (void)args;
    const int zoom = s_camera.zoom;
    if (zoom > 1)
    {
        s_camera.zoom = camera_farther(zoom);
        s_camera.nearest = s_camera.zoom;
        return 1;
    }
    if (zoom < 0)
    {
        s_camera.zoom = camera_nearer(zoom);
        s_camera.farthest = (s_camera.zoom < 0) ? -s_camera.zoom : 1;
        return 1;
    }
    return 0;
}

int game_camera_place(const GameCameraCfg *args)
{
    *args->x_out = s_camera.x;
    *args->y_out = s_camera.y;
    *args->zoom_out = s_camera.zoom;
    return s_camera.zoom != 0;
}

void game_camera_placed(const GameCameraCfg *args)
{
    // the clamps keep each number inside its type
    const int zoom = (int)arith_clamp(args->place[2], -(double)s_shares[0], (double)CAMERA_NEAREST);
    if ((zoom == 0) || (zoom == -1))
    {
        return;
    }
    s_camera.x = (long long)arith_clamp(args->place[0], (double)CAMERA_LEAST, (double)CAMERA_MOST);
    s_camera.y = (long long)arith_clamp(args->place[1], (double)CAMERA_LEAST, (double)CAMERA_MOST);
    s_camera.zoom = zoom;
    s_camera.locked = 0u;
}

int game_camera_middle(const GameCameraCfg *args)
{
    if (s_camera.zoom == 0)
    {
        return 0;
    }
    *args->x_out = s_camera.x >> REDDO2D_FIXED_SHIFT;
    *args->y_out = s_camera.y >> REDDO2D_FIXED_SHIFT;
    return 1;
}

int game_camera_named(const GameCameraCfg *args)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->name, .other = GAME_CAMERA_LOCK, .cap = LABEL_MAX_LEN) ||
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->name, .other = GAME_CAMERA_FRAME, .cap = LABEL_MAX_LEN);
}

int game_camera_commanded(const GameCameraCfg *args)
{
    if (!game_camera_named(args))
    {
        return 0;
    }
    const int locks =
        EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->name, .other = GAME_CAMERA_LOCK, .cap = LABEL_MAX_LEN);
    const int unlocks = locks && (s_camera.locked != 0u);
    s_camera.locked = 0u;
    if (unlocks || (args->runner == NULL) || (s_camera.zoom == 0))
    {
        return 1;
    }
    const Reddo2dWorld *const world = &args->runner->world;
    if ((args->kind != R2D_GAME_TREE_INSTANCE) && (args->kind != R2D_GAME_TREE_CARRIED))
    {
        camera_framed((const long long[4]){0LL, 0LL, world->room_width, world->room_height});
        return 1;
    }
    long long box[4];
    camera_marked(args);
    if (camera_followed(args->runner, box))
    {
        camera_framed(box);
        s_camera.locked = locks ? 1u : 0u;
    }
    return 1;
}

void r2d_game_editor_panned(const R2dGameEditorCfg *args)
{
    if (s_camera.zoom == 0)
    {
        return;
    }
    s_camera.locked = 0u;
    s_camera.x -= game_lens_way(&s_camera.lens, args->x);
    s_camera.y -= game_lens_way(&s_camera.lens, args->y);
}

void r2d_game_editor_zoomed(const R2dGameEditorCfg *args)
{
    if (s_camera.zoom == 0)
    {
        return;
    }
    const GameLens before = camera_lens(s_camera.zoom);
    const int steps = (args->steps < 0) ? -args->steps : args->steps;
    for (int step = 0; step < steps; step += 1)
    {
        s_camera.zoom = (args->steps > 0) ? camera_nearer(s_camera.zoom) : camera_farther(s_camera.zoom);
    }
    const GameLens after = camera_lens(s_camera.zoom);
    // the sides of the Scene are far inside an int
    const long long across = (long long)args->x - (long long)(s_camera.width / 2u);
    const long long down = (long long)args->y - (long long)(s_camera.height / 2u);
    if (s_camera.locked == 0u)
    {
        s_camera.x += game_lens_way(&before, across) - game_lens_way(&after, across);
        s_camera.y += game_lens_way(&before, down) - game_lens_way(&after, down);
    }
}
