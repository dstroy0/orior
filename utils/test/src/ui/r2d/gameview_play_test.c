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
// Audio gives silence through the plays after it too
#include "../../../../../includes/editor/view.h"
#include "../../../../../includes/reddo/audio/audio.h"
#include "../../../../../includes/window/block.h"
#include "../../../../../ui/r2d/r2d.h"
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

// the panels of the game view
static R2dViewPanels panels_laid(void)
{
    const WorkCfg work = {.frame = &s_check.frame, .rect = s_check.frame.editor, .glyphs = &s_check.glyphs};
    R2dViewPanels laid;
    EMBED_CALL(r2d_view_panels.laid, R2dViewPanelsCfg, .work = &work, .laid_out = &laid, .shows = R2D_GAMEVIEW_PANELS);
    return laid;
}

// the view drawn, with what the editor shows into `shown`
static void view_drawn(R2dGameEditorShown *shown)
{
    memor.set(&(MemoriaCfg){.dst = s_check.raster.pixels,
                            .val = 0,
                            .bytes = (unsigned long long)s_check.raster.width * s_check.raster.height * sizeof(Color)});
    EMBED_CALL(window_work.draw, WorkCfg, .work_read = &s_check.work, .frame = &s_check.frame,
               .raster = &s_check.raster, .glyphs = &s_check.glyphs, .icons = &s_icons, .palette = s_check.palette);
    const Rect scene = panels_laid().body[R2D_PANEL_SCENE];
    // the room of the check is far wider and taller than the pads
    EMBED_CALL(r2d_game_editor.view, R2dGameEditorCfg, .width = (unsigned int)(scene.width - (2 * R2D_GAMEVIEW_PAD)),
               .height = (unsigned int)(scene.height - (2 * R2D_GAMEVIEW_PAD)), .shown_out = shown);
}

// The left side of the hero in the row of the frame through it, in the pixels of the game. PIXELS for none
static unsigned int hero_left(void)
{
    R2dGameEditorShown shown;
    view_drawn(&shown);
    const int read =
        (shown.width <= PIXELS) &&
        r2d_game_editor_row(&(WindowImageRowCfg){.x = 0u, .y = 90u * shown.scale, .width = shown.width, .out = s_row});
    const Color ground = s_row[0];
    unsigned int at = read ? 0u : PIXELS;
    while ((at < shown.width) && (s_row[at] == ground))
    {
        at += 1u;
    }
    return (read && (at < shown.width)) ? (at / shown.scale) : PIXELS;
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
                  (hero_left() == start) && !key_sent("Right"),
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
    EMBED_CALL(r2d_game_editor.closed, R2dGameEditorCfg, .key = s_check.key);
    return cli_on_check();
}
