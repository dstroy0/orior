// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_body_test.c: the bodies of the physics of the room in the game editor, on a tree of its own. A hero with a
// ragdoll of live limbs stands at the middle of the room. Its arm goes 8 units across from its place, and its hand goes
// 6 units on from the end of the arm. The two frames of the animation turn the hand to 0 and 30 degrees.
//
// The editor shows the box of the mask of the hero, the bone of the arm and the bone of the hand. The joint of the hand
// has two limits, each the length of the hand from the end of the arm. The view draws each bone
// in the link color. A close keeps no body
#include "../../../../../includes/editor/view.h"
#include "../../../../../includes/window/block.h"
#include "../../../../../ui/r2d/game/game_editor.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/view/gameview.h"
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

static char s_root[PATH_MAX_LEN];

// a room of 32 by 24 with the hero at its middle, under a white global light
static const char s_game[] = "game bodies\n"
                             "view 32 24\n"
                             "atlas stick stick.skeleton\n"
                             "light sun global color ffffff intensity 1\n"
                             "object hero sprite_index stick.stick.swing ragdoll true strength 0.9 density 0.5\n"
                             "instance hero 16 12\n";

// The live limbs of the hero: an arm of 8 units and a hand of 6 units, each a red line. The hand turns 60 degrees.
// The box of the hero goes 2 units each way across and 6 units up from its place
static const char s_skeleton[] = "skeleton stick\n"
                                 "x -16\n"
                                 "y -16\n"
                                 "size 32 32\n"
                                 "fps 2\n"
                                 "bone root\n"
                                 "bone root.arm\n"
                                 "bone root.arm.hand x 8\n"
                                 "slot root.box attachment body\n"
                                 "slot root.arm.art attachment limb\n"
                                 "slot root.arm.hand.art attachment palm\n"
                                 "skin default\n"
                                 "attachment root.box.body boundingbox\n"
                                 "vertices -2 -6 2 -6 2 0 -2 0\n"
                                 "end\n"
                                 "attachment root.arm.art.limb region\n"
                                 "line 0 0 8 0 color ff0000ff stroke 1\n"
                                 "end\n"
                                 "attachment root.arm.hand.art.palm region\n"
                                 "line 0 0 6 0 color ff0000ff stroke 1\n"
                                 "end\n"
                                 "end\n"
                                 "animation swing\n"
                                 "time 0\n"
                                 "root.arm.hand.rotate(deg 0)\n"
                                 "time 1\n"
                                 "root.arm.hand.rotate(deg 60)\n"
                                 "end\n";

// the file `relative` of the tree written with `text`
static void file_written(const char *relative, const char *text)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = relative, .joined = path);
    cli_check(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path, .bytes = text,
                         .size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = 1ULL << 20u})),
              relative);
}

// the body of the panel `panel` of the game view
static Rect panel_body(const WindowFrame *frame, unsigned int panel)
{
    const WorkCfg work = {.frame = frame, .rect = frame->editor};
    R2dViewPanels laid;
    EMBED_CALL(r2d_view_panels.laid, R2dViewPanelsCfg, .work = &work, .laid_out = &laid,
               .shows = R2D_PANEL_BIT(R2D_PANEL_INSPECTOR));
    return laid.body[panel];
}

// the room of the frame across: the Scene inside the pad
static int room_across(const WindowFrame *frame)
{
    return panel_body(frame, R2D_PANEL_SCENE).width - (2 * R2D_GAMEVIEW_PAD);
}

// the room of the frame down: the Scene inside the pad
static int room_down(const WindowFrame *frame)
{
    return panel_body(frame, R2D_PANEL_SCENE).height - (2 * R2D_GAMEVIEW_PAD);
}

// what the editor shows for the room of the frame of the view of `frame`
static void shown_read(const WindowFrame *frame, R2dGameEditorShown *shown)
{
    // the room of the check is far wider and taller than the pads and the inspector
    EMBED_CALL(r2d_game_editor.view, R2dGameEditorCfg, .width = (unsigned int)room_across(frame),
               .height = (unsigned int)room_down(frame), .shown_out = shown);
}

// whether a body of `kind` goes from `x0`, `y0` to `x1`, `y1` on the frame, each end inside `slack` pixels
static int body_found(const R2dGameEditorShown *shown, unsigned int kind, const int *ends, int slack)
{
    int found = 0;
    for (unsigned int index = 0u; index < shown->bodies; index += 1u)
    {
        R2dGameEditorBody body;
        const int read = EMBED_CALL(r2d_game_editor.body, R2dGameEditorCfg, .index = index, .body_out = &body);
        const int near = (body.x0 - ends[0] <= slack) && (ends[0] - body.x0 <= slack) && (body.y0 - ends[1] <= slack) &&
                         (ends[1] - body.y0 <= slack) && (body.x1 - ends[2] <= slack) && (ends[2] - body.x1 <= slack) &&
                         (body.y1 - ends[3] <= slack) && (ends[3] - body.y1 <= slack);
        found = found || (read && (body.kind == kind) && near);
    }
    return found;
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check(EMBED_CALL(window_block_size.init, BlockSizeCfg, .pages = &g_gui_pages, .width = CLI_CHECK_MONITOR_WIDTH,
                         .height = CLI_CHECK_MONITOR_HEIGHT),
              "the block is reserved for the monitor");
    char error_text[1024];
    VerbaLinea why = {error_text, sizeof(error_text), 0ULL};
    Glyphs glyphs;
    if (!EMBED_CALL(window_glyphs.init, GlyphsCfg, .glyphs = &glyphs, .faces = &g_gui_faces, .err_msg = &why))
    {
        (void)mmgr_line_finish(&why);
        cli_check(0, error_text);
        return cli_on_check();
    }
    const Palette *const palette = EMBED_CALL(palette_scheme.palette, PaletteCfg, .scheme = SCHEME_DARK);
    WindowFrame frame = {0};
    EMBED_CALL(frame_scale.layout, FrameScaleCfg, .frame = &frame, .width = 1440u, .height = 920u, .scale = 100);
    Raster raster;
    cli_check(EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &raster, .width = 1440u, .height = 920u),
              "the raster is taken");
    cli_check_folder("game_body_tree", s_root);
    char room[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "room", .joined = room);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = room);
    file_written("room/bodies.game", s_game);
    file_written("room/stick.skeleton", s_skeleton);
    char key[NAME_MAX_LEN];
    char why_open_text[ERR_MSG_MAX_LEN];
    VerbaLinea why_open = {why_open_text, sizeof(why_open_text), 0ULL};
    const int place = view_file_open(s_root, "room/bodies.game", 40u, 120u, NULL, &why_open);
    // the place of the view is not negative, as checked
    cli_check((place >= 0) && editor_view_key(&(ViewAtCfg){.at = (unsigned int)place, .key_out = key}),
              "the view of the game opens");
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "room/bodies.game", .joined = path);
    cli_check(EMBED_CALL(r2d_game_editor.opened, R2dGameEditorCfg, .key = key) &&
                  EMBED_CALL(r2d_game_editor.step, R2dGameEditorCfg, .key = key, .path = path),
              "the editor opens and reads the game");
    Work work;
    EMBED_CALL(window_work.init, WorkCfg, .work = &work);
    EMBED_CALL(window_work.open, WorkCfg, .work = &work, .table = &r2d_gameview_table, .frame = &frame);
    R2dGameEditorShown shown;
    shown_read(&frame, &shown);
    // the scale of the frame is far inside an int
    const int scale = (int)shown.scale;
    const int box[4] = {14 * scale, 6 * scale, 18 * scale, 12 * scale};
    cli_check((shown.framed != 0u) && body_found(&shown, R2D_GAME_EDITOR_BOX, box, 0),
              "the box of the mask of the hero stands over its place");
    const int arm[4] = {16 * scale, 12 * scale, 24 * scale, 12 * scale};
    const int hand[4] = {24 * scale, 12 * scale, 30 * scale, 12 * scale};
    cli_check(body_found(&shown, R2D_GAME_EDITOR_BONE, arm, scale / 2) &&
                  body_found(&shown, R2D_GAME_EDITOR_BONE, hand, scale / 2),
              "the arm and the hand each show a bone from its joint to its end");
    // The frames turn the hand to 0 and 30 degrees, and the slack of 0.26 adds about 15 degrees each way. The ends
    // of the hand at -0.26 and at 0.78 radians lie 6 units from the joint, given here in thousandths of a unit
    const int low[4] = {24 * scale, 12 * scale, ((24000 + 5798) * scale) / 1000, ((12000 - 1543) * scale) / 1000};
    const int high[4] = {24 * scale, 12 * scale, ((24000 + 4251) * scale) / 1000, ((12000 + 4235) * scale) / 1000};
    cli_check(body_found(&shown, R2D_GAME_EDITOR_LIMIT, low, 2) && body_found(&shown, R2D_GAME_EDITOR_LIMIT, high, 2),
              "the joint of the hand shows a limit at each end of the turn of its frames, past it by the slack");
    memor.set(&(MemoriaCfg){
        .dst = raster.pixels, .val = 0, .bytes = (unsigned long long)raster.width * raster.height * sizeof(Color)});
    EMBED_CALL(window_work.draw, WorkCfg, .work_read = &work, .frame = &frame, .raster = &raster, .glyphs = &glyphs,
               .palette = palette);
    // the frame stands in the middle of its room, and its sides are far inside an int
    const int left =
        panel_body(&frame, R2D_PANEL_SCENE).x + R2D_GAMEVIEW_PAD + ((room_across(&frame) - (int)shown.width) / 2);
    const int top =
        panel_body(&frame, R2D_PANEL_SCENE).y + R2D_GAMEVIEW_PAD + ((room_down(&frame) - (int)shown.height) / 2);
    // the middle of the bone of the arm lies inside the raster
    const Color middle =
        raster.pixels[((unsigned int)(top + (12 * scale)) * raster.width) + (unsigned int)(left + (20 * scale))];
    cli_check(middle == palette->link, "the view draws the bone of the arm in the link color");
    EMBED_CALL(r2d_game_editor.closed, R2dGameEditorCfg, .key = key);
    shown_read(&frame, &shown);
    cli_check(shown.bodies == 0u, "a close keeps no body");
    return cli_on_check();
}
