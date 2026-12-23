// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gameview_play_test.c: the tabs Scene and Game of the game view, on a tree of its own. A hero of a room moves to the
// right while the key Right is down.
//
// The Scene is on show first, and its handle stands on the hero. The Game shows the frame with no handle. Play puts the
// Game on show, and a key then moves the hero. The key is no key of the editor. A press on the Hierarchy takes the
// keys back, and the hero stops. The end of the play puts the Scene on show again.
//
// The game has one sound of silence. Its device is open through the play alone. A pause stops the sounds, and Mute
// Audio gives silence through the plays after it too.
//
// The bar of the Game sets the scale of the frame, and a drag moves a frame larger than its panel. The bar sets the
// mode of Play. Maximized gives the Game the whole work until a pause. Unfocused leaves the keys with the editor. The
// check turns Mute Audio, Unity Shortcuts, Stats and Gizmos on and off. Last, the Game shows the picture of an upscale
#include "../../../../../includes/editor/view.h"
#include "../../../../../includes/reddo/audio/audio.h"
#include "../../../../../includes/window/block.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/view/gameview_bar.h"
#include "../../../../../ui/r2d/view/gameview_play.h"
#include "../../../../../ui/r2d/view/viewpanels.h"
#include "../cli/cli_check.h"

// The state that main.c of r2d defines. The script gui_test.sh links the sources of r2d without main.c, and this check
// runs the editor alone, with no window of r2d
R2d g_r2d;

// The editor of the check gives no text of r2d, and thus a text is a failure
void r2d_said(const R2dCfg *args)
{
    cli_check(0, args->text);
}

// The editor of the check refuses nothing of r2d, and thus a refusal is a failure. The answer is 1, as main.c gives it
int r2d_refused(const R2dCfg *args)
{
    cli_check(0, args->text);
    return 1;
}

// the most waits of WAIT_MS that the check takes for a step of the world, and the steps that it waits for
#define WAITS 400u
#define WAIT_MS 5ULL
#define STEPS 3u

// the pixels of a row of the frame that the check keeps at most
#define PIXELS 2048u

static char s_root[PATH_MAX_LEN];
static Color s_row[PIXELS];
static Icons s_icons;

static const char s_game[] = "game play\n"
                             "view 320 180\n"
                             "atlas dot dot.skeleton\n"
                             "object hero sprite_index dot.dot.move\n"
                             "sound tick tick.wav\n"
                             "instance hero 100 90\n"
                             "key.Right.down hero.x.add(px 2)\n"
                             "key.Right.pressed audio_play_sound(tick)\n";

// a WAV file of PCM in 16 bits, one channel at 48000 frames a second, with three samples of silence
static const unsigned char s_wave[] = {'R', 'I', 'F', 'F',  42u, 0u, 0u, 0u, 'W', 'A', 'V', 'E',  'f',
                                       'm', 't', ' ', 16u,  0u,  0u, 0u, 1u, 0u,  1u,  0u,  0x80, 0xbb,
                                       0u,  0u,  0u,  0x77, 1u,  0u, 2u, 0u, 16u, 0u,  'd', 'a',  't',
                                       'a', 6u,  0u,  0u,   0u,  0u, 0u, 0u, 0u,  0u,  0u};

// the skeleton of the hero: a red square of eight units round its root, and an animation that holds it still
static const char s_skeleton[] = "skeleton dot\n"
                                 "x -8\n"
                                 "y -8\n"
                                 "size 16 16\n"
                                 "fps 2\n"
                                 "bone root\n"
                                 "slot root.body attachment square\n"
                                 "skin default\n"
                                 "attachment root.body.square region\n"
                                 "rect -4 -4 8 8 color ff0000ff\n"
                                 "end\n"
                                 "end\n"
                                 "animation move\n"
                                 "time 0\n"
                                 "root.translate(px 0 0)\n"
                                 "end\n";

// the red of the square of the hero
#define CLI_CHECK_HERO 0xffff0000u

// what each part of the check reads: the view with its frame and its raster, and the file of the game
typedef struct
{
    Work work;
    WindowFrame frame;
    Raster raster;
    Glyphs glyphs;
    const Palette *palette;
    char key[NAME_MAX_LEN];
    char path[PATH_MAX_LEN];
} Check;

static Check s_check;

// the file `relative` of the tree written with `text`
static void file_written(const char *relative, const char *text)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = relative, .joined = path);
    cli_check(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path, .bytes = text,
                         .size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = 1ULL << 20u})),
              relative);
}

// the work of the check, in the rectangle of the editor
static WorkCfg work_made(void)
{
    return (WorkCfg){.frame = &s_check.frame, .rect = s_check.frame.editor, .glyphs = &s_check.glyphs};
}

// the panels of the game view
static R2dViewPanels panels_laid(void)
{
    const WorkCfg work = work_made();
    return gameview_panels(&work);
}

// the view drawn, with what the editor shows into `shown`
static void view_drawn(R2dGameEditorShown *shown)
{
    memor.set(&(MemoriaCfg){.dst = s_check.raster.pixels,
                            .val = 0,
                            .bytes = (unsigned long long)s_check.raster.width * s_check.raster.height * sizeof(Color)});
    EMBED_CALL(window_work.draw, WorkCfg, .work_read = &s_check.work, .frame = &s_check.frame,
               .raster = &s_check.raster, .glyphs = &s_check.glyphs, .icons = &s_icons, .palette = s_check.palette);
    const WorkCfg work = work_made();
    (void)gameview_laid(&work, shown);
}

// The left side of the hero in the row of the view of the game through it, in the pixels of the game. PIXELS for none
static unsigned int hero_left(void)
{
    R2dGameEditorShown shown;
    view_drawn(&shown);
    // the view of the game stands inside the frame, and thus its place and its sides are not negative
    const unsigned int wide = (unsigned int)shown.view.width;
    const int read = (wide <= PIXELS) &&
                     r2d_game_editor_row(&(WindowImageRowCfg){.x = (unsigned int)shown.view.x,
                                                              .y = (unsigned int)shown.view.y + (90u * shown.scale),
                                                              .width = wide,
                                                              .out = s_row});
    const Color ground = s_row[0];
    unsigned int at = read ? 0u : PIXELS;
    while ((at < wide) && (s_row[at] == ground))
    {
        at += 1u;
    }
    return (read && (at < wide)) ? (at / shown.scale) : PIXELS;
}

// the count of the pixels of the color `color` in the body of the Scene
static unsigned int scene_pixels(Color color)
{
    R2dGameEditorShown shown;
    view_drawn(&shown);
    const Rect body = panels_laid().body[R2D_PANEL_SCENE];
    unsigned int count = 0u;
    for (int y = body.y; y < body.y + body.height; y += 1)
    {
        for (int x = body.x; x < body.x + body.width; x += 1)
        {
            // the body lies inside the raster, and thus the place is not negative
            count +=
                (s_check.raster.pixels[((unsigned int)y * s_check.raster.width) + (unsigned int)x] == color) ? 1u : 0u;
        }
    }
    return count;
}

// the steps of the editor until the world moved STEPS times. 1 where it did
static int world_stepped(void)
{
    unsigned int moved = 0u;
    for (unsigned int wait = 0u; (wait < WAITS) && (moved < STEPS); wait += 1u)
    {
        platform_paused(WAIT_MS);
        moved += EMBED_CALL(r2d_game_editor.step, R2dGameEditorCfg, .key = s_check.key, .path = s_check.path) ? 1u : 0u;
    }
    return moved == STEPS;
}

// the command `name` of r2d run, as the menu, a key or the door runs it
static int command_run(const char *name)
{
    return EMBED_CALL(r2d_command_run, R2dCfg, .r2d = &g_r2d, .text = name);
}

// a press and its release at the middle of `rect`. The answer is the number that the view gave to the place
static unsigned int rect_pressed(Rect rect)
{
    const int x = rect.x + (rect.width / 2);
    const int y = rect.y + (rect.height / 2);
    const unsigned int index = EMBED_CALL(window_work.hit, WorkCfg, .work_read = &s_check.work, .frame = &s_check.frame,
                                          .glyphs = &s_check.glyphs, .x = x, .y = y);
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = &s_check.work, .frame = &s_check.frame,
                     .glyphs = &s_check.glyphs, .index = index, .x = x, .y = y, .clicks = 1u);
    EMBED_CALL(window_work.released, WorkCfg, .work = &s_check.work, .frame = &s_check.frame, .glyphs = &s_check.glyphs,
               .x = x, .y = y);
    return index;
}

// the key `name` sent to the view. 1 where the view took it
static int key_sent(const char *name)
{
    return EMBED_CALL(window_work.key, WorkCfg, .work = &s_check.work, .frame = &s_check.frame,
                      .glyphs = &s_check.glyphs, .name = name) != 0;
}

// 1 where the game takes the press of the key `name`. An arrow key that the game leaves moves the camera of the Scene
static int game_given(const char *name)
{
    return EMBED_CALL(gameview_play.given, GameviewPlayCfg, .input = KEY_PRESSED_INPUT(name, 0u, 0u)) != 0;
}

// The two tabs with no play. A press on each puts its panel on show. The handle of the hero stands on the Scene alone.
// The commands of the menu Window do the same
static void tabs_checked(void)
{
    const R2dViewPanels laid = panels_laid();
    const Rect scene = laid.middle[R2D_MIDDLE_SCENE];
    const Rect game = laid.middle[R2D_MIDDLE_GAME];
    cli_check((laid.middle_on == R2D_MIDDLE_SCENE) && (scene.width > 0) && (game.width > 0) &&
                  (game.x == scene.x + scene.width) && (game.y == scene.y),
              "the middle has the tabs Scene and Game side by side, and the Scene is on show");
    const unsigned int handles = scene_pixels(s_check.palette->link);
    cli_check((rect_pressed(game) == R2D_GAMEVIEW_TABS + R2D_MIDDLE_GAME) &&
                  (panels_laid().middle_on == R2D_MIDDLE_GAME),
              "a press on the tab Game puts it on show");
    cli_check((handles > 0u) && (scene_pixels(s_check.palette->link) == 0u),
              "the Scene has the handle of the hero, and the Game has none");
    cli_check((rect_pressed(laid.body[R2D_PANEL_SCENE]) == 0u) && (scene_pixels(s_check.palette->signal) == 0u) &&
                  !key_sent("Right"),
              "a press on the frame of the Game selects nothing, and with no play the keys stay with the editor");
    cli_check((command_run("r2d-scene") == 1) && (panels_laid().middle_on == R2D_MIDDLE_SCENE) &&
                  (command_run("r2d-game") == 1) && (panels_laid().middle_on == R2D_MIDDLE_GAME) &&
                  (rect_pressed(scene) == R2D_GAMEVIEW_TABS + R2D_MIDDLE_SCENE) &&
                  (panels_laid().middle_on == R2D_MIDDLE_SCENE),
              "the menu Window and the tab Scene put a panel on show too");
}

// the play: the Game on show with the keys, the keys taken back, and the end of the play
static void play_checked(void)
{
    const unsigned int start = hero_left();
    cli_check((command_run("r2d-play") == 1) && (panels_laid().middle_on == R2D_MIDDLE_GAME), "Play shows the Game");
    cli_check(world_stepped() && (hero_left() == start), "the hero stays while no key is down");
    cli_check(key_sent("Right") && !key_sent("Mod+S") && !key_sent("Alt+W"),
              "a key of the game is no key of the editor, and a key with Mod or Alt stays with the editor");
    cli_check(EMBED_CALL(gameview_play.given, GameviewPlayCfg, .input = KEY_PRESSED_INPUT("Right", 0u, 0u)) &&
                  !EMBED_CALL(gameview_play.given, GameviewPlayCfg, .input = KEY_INPUT("Right")) && world_stepped(),
              "the game takes the press of the key");
    const unsigned int walked = hero_left();
    cli_check((start < PIXELS) && (walked < PIXELS) && (walked > start), "the key moves the hero");
    // the key is down still, and the end of the focus lets it go. The middle of the Hierarchy has no row
    (void)rect_pressed(panels_laid().body[R2D_PANEL_HIERARCHY]);
    cli_check(world_stepped() && !key_sent("Right") &&
                  !EMBED_CALL(gameview_play.given, GameviewPlayCfg, .input = KEY_PRESSED_INPUT("Right", 0u, 0u)),
              "a press on the Hierarchy takes the keys back");
    const unsigned int stood = hero_left();
    cli_check(world_stepped() && (hero_left() == stood), "the hero stops as the keys go back");
    (void)rect_pressed(panels_laid().body[R2D_PANEL_SCENE]);
    cli_check(key_sent("Right"), "a press on the frame gives the keys to the game again");
    cli_check((command_run("r2d-play") == 1) && (panels_laid().middle_on == R2D_MIDDLE_SCENE) &&
                  EMBED_CALL(r2d_game_editor.step, R2dGameEditorCfg, .key = s_check.key, .path = s_check.path) &&
                  (hero_left() == start) && !game_given("Right"),
              "the end of the play shows the Scene and the world as it begins, and the keys are of the editor");
    cli_check((command_run("r2d-game") == 1) && (command_run("r2d-play") == 1) && (command_run("r2d-play") == 1) &&
                  (panels_laid().middle_on == R2D_MIDDLE_GAME),
              "a play that began on the Game ends on the Game");
}

// the state of the sounds of the play after one step of the editor
static unsigned int sound_stated(void)
{
    (void)EMBED_CALL(r2d_game_editor.step, R2dGameEditorCfg, .key = s_check.key, .path = s_check.path);
    return EMBED_CALL(r2d_game_play.sound, R2dGameEditorCfg, .key = NULL);
}

// The sounds through a play, a pause, Mute Audio, and a second play
static void sounds_checked(void)
{
    cli_check(sound_stated() == R2D_GAME_EDITOR_SILENT, "the sounds of a game that does not play are off");
    cli_check((command_run("r2d-play") == 1) && (sound_stated() == AUDIO_SOUNDING), "Play puts the sounds on");
    cli_check((command_run("r2d-pause") == 1) && (sound_stated() == AUDIO_PAUSED) && (command_run("r2d-pause") == 1) &&
                  (sound_stated() == AUDIO_SOUNDING),
              "a pause stops the sounds, and they go on after it");
    EMBED_CALL(r2d_game_play.muted, R2dGameEditorCfg, .on = 1);
    cli_check((sound_stated() == AUDIO_MUTED) && EMBED_CALL(r2d_game_play.muting, R2dGameEditorCfg, .key = NULL),
              "Mute Audio takes the sounds out");
    cli_check((command_run("r2d-play") == 1) && (sound_stated() == R2D_GAME_EDITOR_SILENT) &&
                  (command_run("r2d-play") == 1) && (sound_stated() == AUDIO_MUTED),
              "the next play is muted too");
    EMBED_CALL(r2d_game_play.muted, R2dGameEditorCfg, .on = 0);
    cli_check((sound_stated() == AUDIO_SOUNDING) && (command_run("r2d-play") == 1) &&
                  (sound_stated() == R2D_GAME_EDITOR_SILENT),
              "Mute Audio off puts the sounds on again, and the end of the play takes them out");
}

// a press with the modifiers `mods` on the control `at` of the bar. The answer is the number of the hit
static unsigned int bar_pressed(unsigned int at, unsigned int mods)
{
    R2dGameEditorShown shown;
    view_drawn(&shown);
    const WorkCfg work = work_made();
    Rect rects[R2D_GAMEVIEW_BAR_CONTROLS];
    EMBED_CALL(gameview_bar.laid, GameviewBarCfg, .work = &work, .panel = panels_laid().body[R2D_PANEL_SCENE],
               .shown = &shown, .rects_out = rects);
    const int x = rects[at].x + (rects[at].width / 2);
    const int y = rects[at].y + (rects[at].height / 2);
    const unsigned int index = EMBED_CALL(window_work.hit, WorkCfg, .work_read = &s_check.work, .frame = &s_check.frame,
                                          .glyphs = &s_check.glyphs, .x = x, .y = y);
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = &s_check.work, .frame = &s_check.frame,
                     .glyphs = &s_check.glyphs, .index = index, .x = x, .y = y, .mods = mods, .clicks = 1u);
    EMBED_CALL(window_work.released, WorkCfg, .work = &s_check.work, .frame = &s_check.frame, .glyphs = &s_check.glyphs,
               .x = x, .y = y);
    return index;
}

// the scale of the frame as the view draws it now
static unsigned int scale_drawn(void)
{
    R2dGameEditorShown shown;
    view_drawn(&shown);
    return shown.scale;
}

// the wheel turned `rows` rows over the middle of the Game, and the scale of the frame after it
static unsigned int scale_wheeled(int rows)
{
    const Rect body = panels_laid().body[R2D_PANEL_SCENE];
    (void)EMBED_CALL(window_work.wheel, WorkCfg, .work = &s_check.work, .frame = &s_check.frame,
                     .glyphs = &s_check.glyphs, .x = body.x + (body.width / 2), .y = body.y + (body.height / 2),
                     .rows = rows);
    return scale_drawn();
}

// the pixel of the last draw at the top left corner inside the room of the Game
static Color corner_drawn(void)
{
    R2dGameEditorShown shown;
    view_drawn(&shown);
    const WorkCfg work = work_made();
    const Rect room =
        EMBED_CALL(gameview_bar.room, GameviewBarCfg, .work = &work, .panel = panels_laid().body[R2D_PANEL_SCENE]);
    // the room lies inside the raster, and thus the place is not negative
    return s_check.raster.pixels[((unsigned int)(room.y + 1) * s_check.raster.width) + (unsigned int)(room.x + 1)];
}

// The scale of the Game with no play. The largest that fits is the first, the wheel goes past it, and a drag then moves
// the frame
static void bar_scale_checked(void)
{
    (void)command_run("r2d-game");
    const unsigned int fit = scale_drawn();
    cli_check(
        (fit > 1u) && (bar_pressed(R2D_GAMEVIEW_BAR_SCALE, MOD_SHIFT) == R2D_GAMEVIEW_BARS + R2D_GAMEVIEW_BAR_SCALE) &&
            (scale_drawn() == fit - 1u) && (bar_pressed(R2D_GAMEVIEW_BAR_SCALE, 0u) != 0u) && (scale_drawn() == fit),
        "a press with Shift on the scale of the Game takes the one before, and a press takes the next");
    cli_check((scale_wheeled(1) == fit - 1u) && (scale_wheeled(-1) == fit) && (scale_wheeled(0) == fit),
              "the wheel down makes the frame smaller, and the wheel up makes it larger");
    const Color ground = corner_drawn();
    cli_check((scale_wheeled(-1) == fit + 1u) && (scale_wheeled(-1) == fit + 2u) && (corner_drawn() != ground),
              "the wheel takes the frame past its panel, and the frame then covers it");
    const Rect body = panels_laid().body[R2D_PANEL_SCENE];
    const int x = body.x + (body.width / 2);
    const int y = body.y + (body.height / 2);
    const unsigned int before = scene_pixels(CLI_CHECK_HERO);
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = &s_check.work, .frame = &s_check.frame,
                     .glyphs = &s_check.glyphs, .index = 0u, .x = x, .y = y, .clicks = 1u);
    (void)EMBED_CALL(window_work.moved, WorkCfg, .work = &s_check.work, .frame = &s_check.frame,
                     .glyphs = &s_check.glyphs, .x = x - 9000, .y = y);
    const Color dragged = corner_drawn();
    EMBED_CALL(window_work.released, WorkCfg, .work = &s_check.work, .frame = &s_check.frame, .glyphs = &s_check.glyphs,
               .x = x - 9000, .y = y);
    cli_check((before > 0u) && (dragged != ground), "a drag past the edge of the frame leaves the panel covered");
    cli_check((scale_wheeled(1) == fit + 1u) && (scale_wheeled(1) == fit) &&
                  (EMBED_CALL(gameview_bar.scale, GameviewBarCfg, .work = NULL) == 0u),
              "the largest scale that fits follows the panel again");
}

// the three modes of Play, and the keys of each
static void bar_play_checked(void)
{
    (void)command_run("r2d-scene");
    (void)command_run("r2d-game");
    const int side = panels_laid().body[R2D_PANEL_HIERARCHY].width;
    const int across = panels_laid().body[R2D_PANEL_SCENE].width;
    (void)bar_pressed(R2D_GAMEVIEW_BAR_PLAY, 0u);
    cli_check((EMBED_CALL(gameview_play.mode, GameviewPlayCfg, .name = NULL) == R2D_GAMEVIEW_PLAY_MAXIMIZED) &&
                  (side > 0) && (panels_laid().body[R2D_PANEL_HIERARCHY].width == side),
              "a press on the mode of Play takes Play Maximized, and no panel changes before the play");
    (void)command_run("r2d-play");
    const R2dViewPanels whole = panels_laid();
    cli_check((whole.body[R2D_PANEL_HIERARCHY].width == 0) && (whole.body[R2D_PANEL_INSPECTOR].width == 0) &&
                  (whole.body[R2D_PANEL_SCENE].width > across) && (whole.foot_on == R2D_FOOTS) && key_sent("Right"),
              "Play Maximized gives the Game the whole work and the keys");
    (void)command_run("r2d-pause");
    const int paused = panels_laid().body[R2D_PANEL_HIERARCHY].width;
    (void)command_run("r2d-pause");
    const int resumed = panels_laid().body[R2D_PANEL_HIERARCHY].width;
    (void)command_run("r2d-play");
    cli_check((paused == side) && (resumed == 0) && (panels_laid().body[R2D_PANEL_HIERARCHY].width == side),
              "a pause gives the panels back, and the end of the play does too");
    (void)bar_pressed(R2D_GAMEVIEW_BAR_PLAY, 0u);
    (void)command_run("r2d-scene");
    (void)command_run("r2d-play");
    cli_check((EMBED_CALL(gameview_play.mode, GameviewPlayCfg, .name = NULL) == R2D_GAMEVIEW_PLAY_UNFOCUSED) &&
                  (panels_laid().middle_on == R2D_MIDDLE_SCENE) && !game_given("Right"),
              "Play Unfocused leaves the Scene on show and the keys with the editor");
    (void)command_run("r2d-play");
    (void)command_run("r2d-game");
    (void)bar_pressed(R2D_GAMEVIEW_BAR_PLAY, 0u);
    (void)command_run("r2d-play");
    const int before = key_sent("Right");
    (void)bar_pressed(R2D_GAMEVIEW_BAR_SHORTCUTS, 0u);
    cli_check((EMBED_CALL(gameview_play.mode, GameviewPlayCfg, .name = NULL) == R2D_GAMEVIEW_PLAY_FOCUSED) && before &&
                  !key_sent("Right") && EMBED_CALL(gameview_play.listens, GameviewPlayCfg, .name = NULL),
              "with Unity Shortcuts on, a key goes to the game and to the editor too");
    (void)bar_pressed(R2D_GAMEVIEW_BAR_SHORTCUTS, 0u);
    cli_check(key_sent("Right"), "with Unity Shortcuts off, the key is no key of the editor again");
    (void)command_run("r2d-play");
}

// Mute Audio, Stats and Gizmos
static void bar_states_checked(void)
{
    (void)command_run("r2d-game");
    (void)bar_pressed(R2D_GAMEVIEW_BAR_MUTE, 0u);
    const int muted = EMBED_CALL(r2d_game_play.muting, R2dGameEditorCfg, .key = NULL);
    (void)bar_pressed(R2D_GAMEVIEW_BAR_MUTE, 0u);
    cli_check(muted && !EMBED_CALL(r2d_game_play.muting, R2dGameEditorCfg, .key = NULL),
              "a press on Mute Audio mutes the play, and a second press ends that");
    R2dGameEditorRow row;
    const int none = EMBED_CALL(r2d_game_play.counted, R2dGameEditorCfg, .index = 0u, .row_out = &row);
    (void)bar_pressed(R2D_GAMEVIEW_BAR_STATS, 0u);
    (void)command_run("r2d-play");
    (void)world_stepped();
    (void)scale_drawn();
    const unsigned int kept =
        EMBED_CALL(r2d_game_play.counted, R2dGameEditorCfg, .index = 0u, .row_out = &row) ? row.length : 0u;
    const int profiled = EMBED_CALL(r2d_game_editor.profiling, R2dGameEditorCfg, .key = NULL);
    cli_check(!none && (kept > 0u) && (row.value[0] != '0' || row.value[2] != '0' || row.value[3] != '0') && !profiled,
              "Stats has the times of the frames of the play, and the 2D profiler stays closed");
    (void)command_run("r2d-play");
    (void)bar_pressed(R2D_GAMEVIEW_BAR_STATS, 0u);
    cli_check(!EMBED_CALL(r2d_game_play.counted, R2dGameEditorCfg, .index = 0u, .row_out = &row),
              "Stats off has no row");
    (void)EMBED_CALL(r2d_game_editor.step, R2dGameEditorCfg, .key = s_check.key, .path = s_check.path);
    const unsigned int bare = scene_pixels(s_check.palette->link);
    (void)bar_pressed(R2D_GAMEVIEW_BAR_GIZMOS, 0u);
    const unsigned int marked = scene_pixels(s_check.palette->link);
    (void)bar_pressed(R2D_GAMEVIEW_BAR_GIZMOS, 0u);
    cli_check((bare == 0u) && (marked > 0u) && (scene_pixels(s_check.palette->link) == 0u),
              "Gizmos puts the handle of the hero over the Game");
}

// The upscale gives the Game a picture at the scale of the frame. The hero stands at the same place in it, and in the
// Scene too. A crop opens no side, as the editor has no window for the game
static void upscale_checked(void)
{
    (void)command_run("r2d-game");
    const unsigned int before = hero_left();
    R2dGameEditorShown first;
    view_drawn(&first);
    char error_text[ERR_MSG_MAX_LEN];
    VerbaLinea why = {error_text, sizeof(error_text), 0ULL};
    static const char lines[] = "crop_frame none\ngrid_snapping upscale_render_texture\n";
    const ViewInput replaced = {.type = VIEW_REPLACE,
                                .text = lines,
                                .length = sizeof(lines) - 1u,
                                .from = {1ULL, 0ULL},
                                .to = {1ULL, 0ULL},
                                .drag = VIEW_DRAG_NONE};
    cli_check(
        EMBED_CALL(view_input_table.input, ViewInputCfg, .key = s_check.key, .input = &replaced, .err_msg = &why) &&
            EMBED_CALL(r2d_game_editor.step, R2dGameEditorCfg, .key = s_check.key, .path = s_check.path),
        "the step reads the upscale");
    R2dGameEditorShown shown;
    view_drawn(&shown);
    cli_check((shown.refusal_length == 0u) && (shown.scale > 1u) && (shown.width == (320u * shown.scale)) &&
                  (shown.height == (180u * shown.scale)) && (shown.width == first.width),
              "the frame of the Game keeps its size with the upscale");
    cli_check((before < PIXELS) && (hero_left() == before), "the hero stands at its place in the picture");
    (void)command_run("r2d-scene");
    cli_check(hero_left() == before, "and at the same place in the Scene");
    (void)command_run("r2d-game");
    cli_check(hero_left() == before, "the Game takes its picture again after the Scene");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check(EMBED_CALL(window_block_size.init, BlockSizeCfg, .pages = &g_gui_pages, .width = CLI_CHECK_MONITOR_WIDTH,
                         .height = CLI_CHECK_MONITOR_HEIGHT),
              "the block is reserved for the monitor");
    char error_text[ERR_MSG_MAX_LEN];
    VerbaLinea why = {error_text, sizeof(error_text), 0ULL};
    // the catalog read first, as main.c reads it
    if (!EMBED_CALL(command_line_commands.read, CommandsCfg, .err_msg = &why) ||
        !EMBED_CALL(window_glyphs.init, GlyphsCfg, .glyphs = &s_check.glyphs, .faces = &g_gui_faces, .err_msg = &why))
    {
        (void)mmgr_line_finish(&why);
        cli_check(0, error_text);
        return cli_on_check();
    }
    s_check.palette = EMBED_CALL(palette_scheme.palette, PaletteCfg, .scheme = SCHEME_DARK);
    EMBED_CALL(frame_scale.layout, FrameScaleCfg, .frame = &s_check.frame, .width = 1440u, .height = 920u,
               .scale = 100);
    cli_check(EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &s_check.raster, .width = 1440u, .height = 920u),
              "the raster is taken");
    cli_check_folder("gameview_play_tree", s_root);
    char room[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "room", .joined = room);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = room);
    file_written("room/play.game", s_game);
    file_written("room/dot.skeleton", s_skeleton);
    char wave[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "room/tick.wav", .joined = wave);
    (void)platform_file_written(wave, s_wave, sizeof(s_wave));
    const int place = view_file_open(s_root, "room/play.game", 40u, 120u, NULL, &why);
    // the place of the view is not negative, as checked
    cli_check((place >= 0) && editor_view_key(&(ViewAtCfg){.at = (unsigned int)place, .key_out = s_check.key}),
              "the view of the game opens");
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "room/play.game",
               .joined = s_check.path);
    cli_check(EMBED_CALL(r2d_game_editor.opened, R2dGameEditorCfg, .key = s_check.key) &&
                  EMBED_CALL(r2d_game_editor.step, R2dGameEditorCfg, .key = s_check.key, .path = s_check.path),
              "the editor opens and reads the game");
    EMBED_CALL(window_work.init, WorkCfg, .work = &s_check.work);
    EMBED_CALL(window_work.open, WorkCfg, .work = &s_check.work, .table = &r2d_gameview_table, .frame = &s_check.frame);
    g_r2d.game = 1;
    // the Project has rows of the machine, and its handles are none of the frame
    EMBED_CALL(r2d_view_panels.footed, R2dViewPanelsCfg, .at = R2D_FOOT_CONSOLE);
    tabs_checked();
    play_checked();
    sounds_checked();
    bar_scale_checked();
    bar_play_checked();
    bar_states_checked();
    upscale_checked();
    EMBED_CALL(r2d_game_editor.closed, R2dGameEditorCfg, .key = s_check.key);
    return cli_on_check();
}
