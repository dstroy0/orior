// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// runner.h: a game that runs. The runner makes the play from the files of the game and begins the world. Then it takes
// the raster of the view and its compositor at a whole scale. The clock gives the whole steps of the time since its
// last read. Each step moves the world and puts its sounds into the mixer, which the device of the system plays.
//
// The draw of a frame poses the scene between the last two steps and composes the dirty tiles of the view. The texts
// of the game do not compose, and the caller draws them where it shows the view. The game compositor and the preview
// each run a game through this one record.
//
// A crop of the game that is open past the view, or an upscale, needs a second raster at the size that the window
// shows. The runner makes this picture from its view in each draw. Stretch Fill has a picture too, at the whole scale
// of the view. The caller draws the texts into it, and the picture then fills the window with them (runner.c).
//
// A game with a rule for the size of its view has a picture too. The view of the world fills the same place of the
// picture at each size, and thus a smaller view shows larger pixels. The texts keep their places and their size in the
// picture. A view that needs more pixels than the runner has takes new cells in the draw. Where the pool has no such
// cell, the draw shows the part of the view that fits, and the game goes on
#ifndef REDDO2D_RUNNER_H
#define REDDO2D_RUNNER_H
#include "../../graphics/compositor/compositor.h"
#include "../audio/audio_device.h"
#include "../physics/physics.h"
#include "play.h"
#include "world.h"

typedef struct Reddo2dRunnerCfg Reddo2dRunnerCfg;

// the commands that a layer of the view records at most, and the rectangles of the clip ring of the view
#define REDDO2D_RUNNER_COMMANDS 16384u
#define REDDO2D_RUNNER_RING 64u

// The side of a page of the atlas of the glyphs and its pages, and the glyphs that the atlas holds. Four pages of
// 1024 pixels hold 64 glyphs at the largest size of a font
#define REDDO2D_RUNNER_ATLAS_SIDE 1024u
#define REDDO2D_RUNNER_ATLAS_PAGES 4u
#define REDDO2D_RUNNER_GLYPHS 1024u

// the side of a retained tile of the compositor, and the retained layers of the view: the far and the near layers
#define REDDO2D_RUNNER_TILE 64u
#define REDDO2D_RUNNER_RETAINED 2u

// the light tiles that keep the light of the lamps, for each tile of the view, and the most of them
#define REDDO2D_RUNNER_LIGHT_TILES 4u
#define REDDO2D_RUNNER_LIGHT_TILES_MOST 512u

// the steps of one read of the clock at most, where the game falls behind its clock
#define REDDO2D_RUNNER_STEPS_CAP 8u

// the color of the view where nothing draws
#define REDDO2D_RUNNER_CLEAR 0xff000000u

// The times of a profile: the whole frame, then its steps. The physics is each step of the world. The gather poses the
// scene, records its commands and gathers its lamps and its edges. The last four are the steps of the compositor
#define REDDO2D_PROFILE_FRAME 0u
#define REDDO2D_PROFILE_PHYSICS 1u
#define REDDO2D_PROFILE_GATHER 2u
#define REDDO2D_PROFILE_PLANES 3u
#define REDDO2D_PROFILE_FIELD 4u
#define REDDO2D_PROFILE_COLOR 5u
#define REDDO2D_PROFILE_VOLUME 6u
#define REDDO2D_PROFILE_TIMES 7u

// the counts of a profile: the lamps and the caster edges of the surface, and the commands of its layers
#define REDDO2D_PROFILE_LAMPS 0u
#define REDDO2D_PROFILE_EDGES 1u
#define REDDO2D_PROFILE_COMMANDS 2u
// Then come the counts of the profiler modules of Unity. The sprites and the atlases of the scene come first, and then
// those that the frame drew. The layers of tiles that the frame drew come next. Last come the textures of the normals,
// of the light and of the shadows, as the profiler of Unity counts them
#define REDDO2D_PROFILE_SPRITES 3u
#define REDDO2D_PROFILE_ATLASES 4u
#define REDDO2D_PROFILE_SPRITES_RENDERED 5u
#define REDDO2D_PROFILE_ATLASES_RENDERED 6u
#define REDDO2D_PROFILE_TILEMAPS_RENDERED 7u
#define REDDO2D_PROFILE_NORMAL_TEXTURES 8u
#define REDDO2D_PROFILE_LIGHT_TEXTURES 9u
#define REDDO2D_PROFILE_SHADOW_TEXTURES 10u
#define REDDO2D_PROFILE_COUNTS 11u

// The profile of a frame: its times in nanoseconds, and its counts. The steps of the world add to the times, and then
// the draw adds to them and sets the counts. The caller sets the profile to 0 before the first step of a frame
typedef struct
{
    unsigned long long ns[REDDO2D_PROFILE_TIMES];
    unsigned int count[REDDO2D_PROFILE_COUNTS];
} Reddo2dProfile;

// The view of an editor in place of the view of the game. First its top left in 16.16 of the room, then the size of the
// raster that shows it, in pixels. Last, the color of the raster where the room draws nothing
typedef struct
{
    embed_i32 x;
    embed_i32 y;
    unsigned int width;
    unsigned int height;
    Color clear;
} Reddo2dRunnerSeen;

// The rasters of a view for a window. `drawn` is the whole scale that the compositor draws at, 1 for the upscale. The
// margins are the whole pixels of the view that the draw adds past each side. The picture is the size that the window
// shows. `left`, `top` are its place in the drawn view, in pixels of the window. `pictured` is 1 where the picture is a
// raster of its own, or 0 where the drawn view is the picture
typedef struct
{
    unsigned int drawn;
    unsigned int margin_x;
    unsigned int margin_y;
    unsigned int width;
    unsigned int height;
    unsigned int left;
    unsigned int top;
    unsigned int pictured;
} Reddo2dFit;

// A runner. It holds the play, the world and the pads. It holds the compositor of the view with its block, and the
// raster of the view at the scale that it draws at. Then come the picture, with no pixels where the view is the
// picture, and `shown`, the one of the two that a window shows. Then come the fit of both, and the pixels that their
// one cell holds. `scale` is the whole scale of the view in the window.
//
// `view_width`, `view_height` is the size of the view of the world in the last draw, in 16.16, 0 before the first one.
// `texts_open` is 1 where the texts wait for a cell of the pool, and the next draw bakes them.
//
// Then it holds the clock of the steps, its last read, and the steps since the start. Then it holds the mixer of the
// sounds of the play, the device that plays it, and the owner of the cells of the runner.
//
// Then comes the profile that the steps and the draw fill, EMBED_NULL for none. A begin sets it to EMBED_NULL. Last is
// the view of an editor, whose width is 0 while the runner shows the view of the game
typedef struct
{
    Reddo2dPlay play;
    Reddo2dWorld world;
    Reddo2dPads pads;
    Compositor compositor;
    void *compositor_block;
    Raster view;
    Raster picture;
    const Raster *shown;
    Reddo2dFit fit;
    unsigned long long cell_pixels;
    unsigned int scale;
    embed_i32 view_width;
    embed_i32 view_height;
    unsigned int texts_open;
    PhysicsClock clock;
    unsigned long long clock_ns;
    unsigned long long steps;
    AudioMixer mixer;
    AudioDevice device;
    const CellOwner *owner;
    Reddo2dProfile *profile;
    Reddo2dRunnerSeen seen;
} Reddo2dRunner;

// The game at `path` made into `runner` with the cells of `owner`, and its world begun. Its view comes at the largest
// whole scale that fits `width` by `height`, 1 at least, and no larger than `width_max` by `height_max`. The answer is
// REDDO2D_READ, or a refusal with its file in `path_out` and its line in `line_out`, 0 for none. A refusal gives back
// each cell that the call took.
//
// `window_width` by `window_height` is the window that shows the view, as reddo2d_runner_fitted takes it. A picture
// larger than `width_max` by `height_max` is a refusal.
//
// Where `text` is not EMBED_NULL, its `length` bytes are the game in place of its file. Where
// `open_texts` is not EMBED_NULL, the text files of the game read through it, as reddo2d_play_made reads them. Where
// `seen` is not EMBED_NULL, the runner begins with that view at the scale `scale`. A scale of 0 is the largest whole
// scale of the view of the game that fits `width` by `height`
unsigned int reddo2d_runner_begun(const Reddo2dRunnerCfg *args);
// The view of `runner`, its compositor, the drawn set of its play and its texts made again at the whole scale `scale`
// for the window `window_width` by `window_height`. The world goes on. The answer is REDDO2D_READ, or a refusal of the
// play, and a refusal gives back each cell of the runner.
//
// Where `seen` is not EMBED_NULL, the runner shows that view of the room in place of the view of the game. The world
// keeps its own view, and no step changes. A view that moves at the same scale takes no cell. A view of another size or
// another scale takes none where the cells of the last one have the room. Cells of far more room than the view needs go
// back first
unsigned int reddo2d_runner_rescaled(const Reddo2dRunnerCfg *args);
// The view of an editor on show in `runner` moved to `seen` at the whole scale `scale`, where that takes no cell. A new
// size opens the surface of the view again on the same block. 1, or 0 with no change. It is 0 where the runner shows
// the view of the game, where the scale is another one, or where the size needs other cells
int reddo2d_runner_moved(const Reddo2dRunnerCfg *args);
// the largest whole scale of the view of `runner_read` that fits `width` by `height`, 1 at least
unsigned int reddo2d_runner_scale(const Reddo2dRunnerCfg *args);
// The fit of the view of `game_read` at the whole scale `scale` in a window of `window_width` by `window_height`, into
// `fit_out`. An open side of the crop of the game goes to the edge of the window. A window that is smaller than the
// view opens no side. Thus a caller with no window gives 0 by 0, and its picture is a window box
void reddo2d_runner_fitted(const Reddo2dRunnerCfg *args);
// The largest place of the shape of a picture of `width` by `height` at the middle of a window of `window_width` by
// `window_height`, cut to whole pixels
Rect reddo2d_runner_filled(const Reddo2dRunnerCfg *args);
// The box `clip` of the picture of `runner_read` put into the window `raster`, as Stretch Fill shows it. The picture
// fills the place that reddo2d_runner_filled gives, through the filter mode of the game. The answer is the rectangle of
// the window that changed. Where `whole` is 1, the bands round that place clear first, and the answer is the window
Rect reddo2d_runner_stretched(const Reddo2dRunnerCfg *args);
// The clock of `runner` begun at `speed` steps a second, else at the speed of its game, with no step yet. Then the
// mixer begins on the sounds of the play and the device of the system opens. A system with no device gives no sound
void reddo2d_runner_started(const Reddo2dRunnerCfg *args);
// The clock of `runner` begun at the speed of its game, with no step and no rest. The mixer begins with no sound. An
// editor holds the world of the runner as it began, and draws it
void reddo2d_runner_held(const Reddo2dRunnerCfg *args);
// The mixer of `runner` begun on the sounds of the play, in the state `sound` of audio.h. The device of the system then
// opens where the play has a sound. A system with no device gives no sound
void reddo2d_runner_sounded(const Reddo2dRunnerCfg *args);
// the whole steps of the time since the last read of the clock of `runner`, at most REDDO2D_RUNNER_STEPS_CAP
unsigned int reddo2d_runner_due(const Reddo2dRunnerCfg *args);
// The input `input` given to the world of `runner`, as a key or a pad. A key that repeats gives nothing. A blur lets go
// of each key that is down
void reddo2d_runner_input(const Reddo2dRunnerCfg *args);
// One step of the world of `runner`, with the sounds of the step put into the mixer. The answer is 1 where the world
// ends, else 0
unsigned int reddo2d_runner_stepped(const Reddo2dRunnerCfg *args);
// The scene of `runner` posed between its last two steps. Its texts lay at `left`, `top` inside `clip` of the raster
// that shows them, at the scale of the view. That place is the top left of the view of the game, inside its margins.
// The clip is the place of the picture. The box of the old and the new texts goes into `box_out`. Where `whole` is 0,
// that box marks the view dirty.
//
// Then the dirty tiles of the view compose. Their box goes into the picture and into `made_out`, in the pixels of
// `shown`. Where `whole` is 1 and the runner has a picture, that box is the whole picture. So it is after a change of
// the size of the view of the world.
//
// The view of an editor draws without what `hidden` hides, EMBED_NULL for nothing. The view of the game draws
// everything
void reddo2d_runner_drawn(const Reddo2dRunnerCfg *args);
// The share of the way from the last step of `runner_read` to its next step, in 16.16 and below 1. The draw of a frame
// poses the scene there
embed_i32 reddo2d_runner_share(const Reddo2dRunnerCfg *args);
// Each cell of `runner` given back. The device of the sounds closes first. Then the view goes with its picture, and
// then the compositor and the play
void reddo2d_runner_ended(const Reddo2dRunnerCfg *args);

struct Reddo2dRunnerCfg
{
    Reddo2dRunner *runner;
    const Reddo2dRunner *runner_read;
    const char *path;
    const char *text;
    unsigned int length;
    Reddo2dOpenTexts open_texts;
    const CellOwner *owner;
    unsigned int width;
    unsigned int height;
    unsigned int width_max;
    unsigned int height_max;
    unsigned int window_width;
    unsigned int window_height;
    const Reddo2dGame *game_read;
    Reddo2dFit *fit_out;
    Raster *raster;
    unsigned int scale;
    unsigned int speed;
    unsigned int sound;
    const Input *input;
    embed_i32 left;
    embed_i32 top;
    CompositorRect clip;
    unsigned int whole;
    CompositorRect *box_out;
    CompositorRect *made_out;
    const char **path_out;
    unsigned int *line_out;
    const Reddo2dRunnerSeen *seen;
    const Reddo2dSceneHidden *hidden;
};

typedef struct
{
    unsigned int (*begun)(const Reddo2dRunnerCfg *args);
    unsigned int (*rescaled)(const Reddo2dRunnerCfg *args);
    unsigned int (*scale)(const Reddo2dRunnerCfg *args);
    void (*started)(const Reddo2dRunnerCfg *args);
    void (*held)(const Reddo2dRunnerCfg *args);
    unsigned int (*due)(const Reddo2dRunnerCfg *args);
    void (*input)(const Reddo2dRunnerCfg *args);
    unsigned int (*stepped)(const Reddo2dRunnerCfg *args);
    void (*drawn)(const Reddo2dRunnerCfg *args);
    void (*ended)(const Reddo2dRunnerCfg *args);
    void (*sounded)(const Reddo2dRunnerCfg *args);
    int (*moved)(const Reddo2dRunnerCfg *args);
    embed_i32 (*share)(const Reddo2dRunnerCfg *args);
    void (*fitted)(const Reddo2dRunnerCfg *args);
    Rect (*filled)(const Reddo2dRunnerCfg *args);
    Rect (*stretched)(const Reddo2dRunnerCfg *args);
} Reddo2dRunnerNs;
EMBED_TABLE_LAYOUT(Reddo2dRunnerNs, begun, rescaled, scale, started, held, due, input, stepped, drawn, ended, sounded,
                   moved, share, fitted, filled, stretched);
EMBED_TABLE_STORAGE Reddo2dRunnerNs reddo2d_runner EMBED_UNUSED = {
    .begun = reddo2d_runner_begun,
    .rescaled = reddo2d_runner_rescaled,
    .scale = reddo2d_runner_scale,
    .started = reddo2d_runner_started,
    .held = reddo2d_runner_held,
    .due = reddo2d_runner_due,
    .input = reddo2d_runner_input,
    .stepped = reddo2d_runner_stepped,
    .drawn = reddo2d_runner_drawn,
    .ended = reddo2d_runner_ended,
    .sounded = reddo2d_runner_sounded,
    .moved = reddo2d_runner_moved,
    .share = reddo2d_runner_share,
    .fitted = reddo2d_runner_fitted,
    .filled = reddo2d_runner_filled,
    .stretched = reddo2d_runner_stretched,
};

#endif
