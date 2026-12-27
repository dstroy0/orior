// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_pane_test.c: the floating panes of the skeleton editor. The check opens each skeleton of its own in
// a view and bakes it through the store of the sheets. Then it presses the view as a person does
#include "skeleton_editor_check.h"

// 1 where the field `field` of Slot Color shows `text`
static int tint_reads(unsigned int field, const char *text)
{
    const char *const own = shown_read().tint.texts[field];
    return (own != EMBED_NULL) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = own, .other = text, .cap = R2D_SKELETON_FIELD_BYTES);
}

// The part `part` of Slot Color pressed at its middle, a drag from there by `x` and `y` pixels, and the release
static void tint_dragged(Work *work, const WindowFrame *frame, unsigned int part, int x, int y)
{
    int middle_x = 0;
    int middle_y = 0;
    const unsigned int index = R2D_SKELETONVIEW_TINT + part;
    (void)part_found(work, frame, index, &middle_x, &middle_y);
    (void)key_pressed(work, frame, index, middle_x, middle_y, 0u, 1u);
    if ((x != 0) || (y != 0))
    {
        (void)moved_to(work, frame, middle_x + x, middle_y + y, 0u);
    }
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
}

// The Slot Color view of Spine. It takes the color of each selected `slot`, and of the `slot` of a selected attachment
static void tint_checked(Work *work, const WindowFrame *frame)
{
    static const char s_tints[] = "skeleton tints\n"
                                  "x -8\n"
                                  "y -8\n"
                                  "size 16 16\n"
                                  "fps 2\n"
                                  "bone root length 4\n"
                                  "slot root.hat color ff000080 attachment brim\n"
                                  "slot root.coat\n"
                                  "slot root.belt color 00ff00ff\n"
                                  "skin default\n"
                                  "attachment root.hat.brim boundingbox\n"
                                  "vertices -6 -6 -2 -6 -2 -2\n"
                                  "end\n"
                                  "end\n"
                                  "animation nod\n"
                                  "time 0\n"
                                  "root.rotate(deg 0)\n"
                                  "time 1\n"
                                  "root.rotate(deg 10)\n"
                                  "end\n";
    file_written("skel/tints.skeleton", s_tints);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/tints.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/tints.skeleton", s_tints, 1ULL);
    (void)editor_stepped(key, "skel/tints.skeleton");
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_SLOT_COLOR);
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "root"));
    cli_check(!shown_read().tint.offered, "with a bone as the selection, Slot Color has no `slot`");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_SLOT, "hat"));
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(shown_read().tint.offered && tint_reads(R2D_SKELETON_TINT_HUE, "0") &&
                  tint_reads(R2D_SKELETON_TINT_SATURATION, "100") && tint_reads(R2D_SKELETON_TINT_BRIGHTNESS, "100") &&
                  tint_reads(R2D_SKELETON_TINT_RED, "255") && tint_reads(R2D_SKELETON_TINT_GREEN, "0") &&
                  tint_reads(R2D_SKELETON_TINT_ALPHA, "128") && tint_reads(R2D_SKELETON_TINT_HEX, "ff000080"),
              "Slot Color shows the numbers of the selected `slot`");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_ATTACHMENT, "brim"));
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(shown_read().tint.offered && tint_reads(R2D_SKELETON_TINT_HEX, "ff000080"),
              "with an attachment as the selection, Slot Color shows its `slot`");
    tint_dragged(work, frame, R2D_SKELETONVIEW_TINT_BAR + R2D_SKELETON_TINT_HELD_ALPHA, 0, -4000);
    cli_check(view_holds(key, "slot root.hat color ff0000ff attachment brim\n") &&
                  view_holds(key, "slot root.belt color 00ff00ff\n"),
              "a drag to the top of the alpha gives that `slot` its whole alpha");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_SLOT, "hat"));
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame,
                     .index = R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_SLOT, "coat"), .mods = MOD_CONTROL);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    tint_dragged(work, frame, R2D_SKELETONVIEW_TINT_BAR + R2D_SKELETON_TINT_HELD_ALPHA, 0, 4000);
    cli_check(view_holds(key, "slot root.hat color ff000000 attachment brim\nslot root.coat color ffffff00\n"
                              "slot root.belt color 00ff00ff\n"),
              "the alpha goes to each selected `slot`, and each keeps its color");
    text_undone(key);
    cli_check(view_holds(key, "slot root.hat color ff0000ff attachment brim\nslot root.coat\n"),
              "one undo takes back the drag from each `slot`");
    cli_check(EMBED_CALL(r2d_skeleton_slot.blended, R2dSkeletonEditorCfg, .at = REDDO2D_BLEND_SCREEN) &&
                  view_holds(key, "slot root.hat color ff0000ff attachment brim blend screen\n"
                                  "slot root.coat blend screen\nslot root.belt color 00ff00ff\n"),
              "Blending goes to each selected `slot`");
    text_undone(key);
    cli_check(EMBED_CALL(r2d_skeleton_slot.tinted, R2dSkeletonEditorCfg, .key = EMBED_NULL) &&
                  view_holds(key, "slot root.hat color ff0000ff attachment brim dark 000000\n"
                                  "slot root.coat dark 000000\nslot root.belt color 00ff00ff\n"),
              "Tint Black goes to each selected `slot`");
    text_undone(key);
    cli_check(view_holds(key, "slot root.hat color ff0000ff attachment brim\nslot root.coat\n"),
              "one undo takes Tint Black from each of them");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_SLOT, "belt"));
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    tint_dragged(work, frame, R2D_SKELETONVIEW_TINT_BAR + R2D_SKELETON_TINT_HELD_BAR, 0, 4000);
    cli_check(view_holds(key, "slot root.belt color 000000ff\n") && tint_reads(R2D_SKELETON_TINT_HUE, "120") &&
                  tint_reads(R2D_SKELETON_TINT_SATURATION, "100"),
              "the foot of the bar of the brightness is black, and the hue and the saturation stay");
    tint_dragged(work, frame, R2D_SKELETONVIEW_TINT_BAR + R2D_SKELETON_TINT_HELD_BAR, 0, -4000);
    cli_check(view_holds(key, "slot root.belt color 00ff00ff\n"), "the top of the bar gives the color again");
    tint_dragged(work, frame, R2D_SKELETONVIEW_TINT_BAR + R2D_SKELETON_TINT_HELD_AREA, 0, -4000);
    cli_check(shown_read().tint.color >= 0xff000000u, "red stands at the top of the wheel");
    const unsigned int radio = R2D_SKELETONVIEW_TINT + R2D_SKELETONVIEW_TINT_RADIO;
    (void)list_pressed(work, frame, radio + R2D_SKELETON_TINT_RED, 1u);
    tint_dragged(work, frame, R2D_SKELETONVIEW_TINT_BAR + R2D_SKELETON_TINT_HELD_BAR, 0, 4000);
    tint_dragged(work, frame, R2D_SKELETONVIEW_TINT_BAR + R2D_SKELETON_TINT_HELD_AREA, 4000, 4000);
    cli_check((shown_read().tint.channel == R2D_SKELETON_TINT_RED) &&
                  view_holds(key, "slot root.belt color 0000ffff\n"),
              "with R on, the bar has the red, and the area has the blue across and the green up");
    (void)list_pressed(work, frame, radio + R2D_SKELETON_TINT_BRIGHTNESS, 1u);
    const unsigned int field = R2D_SKELETONVIEW_TINT + R2D_SKELETONVIEW_TINT_FIELD;
    (void)list_pressed(work, frame, field + R2D_SKELETON_TINT_GREEN, 1u);
    (void)field_typed(work, frame, "300");
    (void)key_typed(work, frame, "Enter");
    cli_check(view_holds(key, "slot root.belt color 00ffffff\n"), "a typed number goes to the most of its field");
    (void)list_pressed(work, frame, field + R2D_SKELETON_TINT_HEX, 1u);
    (void)field_typed(work, frame, "10203040");
    (void)key_typed(work, frame, "Enter");
    cli_check(view_holds(key, "slot root.belt color 10203040\n"), "the last field takes eight hex digits");
    (void)list_pressed(work, frame, field + R2D_SKELETON_TINT_HEX, 1u);
    (void)field_typed(work, frame, "ffffffff");
    (void)key_typed(work, frame, "Enter");
    cli_check(view_holds(key, "slot root.belt\n"), "white with a whole alpha has no key");
    const int wide = shown_read().tint.small;
    (void)list_pressed(work, frame, R2D_SKELETONVIEW_TINT + R2D_SKELETONVIEW_TINT_SIZE, 1u);
    int x = 0;
    int y = 0;
    cli_check(!wide && shown_read().tint.small && !part_found(work, frame, field + R2D_SKELETON_TINT_HEX, &x, &y),
              "the button of the title hides the numbers");
    (void)list_pressed(work, frame, R2D_SKELETONVIEW_TINT + R2D_SKELETONVIEW_TINT_SIZE, 1u);
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_ANIMATE);
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_SLOT, "belt"));
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    tint_dragged(work, frame, R2D_SKELETONVIEW_TINT_BAR + R2D_SKELETON_TINT_HELD_BAR, 0, 4000);
    cli_check(view_holds(key, "slot root.belt\n") && tint_reads(R2D_SKELETON_TINT_HEX, "000000ff"),
              "in animate mode the color is a change that no key holds");
    (void)k_typed(work, frame);
    cli_check(view_holds(key, "root.belt.rgba(000000ff)\n"), "K keys the color of the `slot`");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_SLOT, "hat"));
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame,
                     .index = R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_SLOT, "coat"), .mods = MOD_CONTROL);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(EMBED_CALL(r2d_skeleton_slot.keyed, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SLOT_COLOR) &&
                  view_holds(key, "root.hat.rgba(") && view_holds(key, "root.coat.rgba(ffffffff)\n"),
              "the key button keys each selected `slot`");
    cli_check(EMBED_CALL(r2d_skeleton_slot.separated, R2dSkeletonEditorCfg, .key = EMBED_NULL) &&
                  shown_read().slot.separate && view_holds(key, "root.hat.rgb(") &&
                  view_holds(key, "root.coat.rgb(ffffff)\n") && view_holds(key, "root.coat.alpha(1)\n") &&
                  !view_holds(key, "root.hat.rgba(") && view_holds(key, "root.belt.rgba(000000ff)\n"),
              "Separate splits the keys of each selected `slot`");
    cli_check(EMBED_CALL(r2d_skeleton_slot.separated, R2dSkeletonEditorCfg, .key = EMBED_NULL) &&
                  !shown_read().slot.separate && view_holds(key, "root.hat.rgba(") &&
                  view_holds(key, "root.coat.rgba(ffffffff)\n"),
              "Separate again joins the keys of each of them");
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_SLOT_COLOR);
    (void)pressed(work, frame, R2D_SKELETONVIEW_MODE);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// The number `number` typed into the slider `part` of a floating pane, and Enter. The answer is that of Enter
static int slider_typed(Work *work, const WindowFrame *frame, unsigned int part, const char *number)
{
    (void)list_pressed(work, frame, part, 1u);
    (void)field_typed(work, frame, number);
    return key_typed(work, frame, "Enter");
}

// the height of the tip of the root on show, which turns with the animation
static float playback_tip(void)
{
    return shown_read().bones[0].y1;
}

// 1 where the tip of the root on show stands at `tip`
static int playback_stands(float tip)
{
    const float off = playback_tip() - tip;
    return (off < 0.001f) && (off > -0.001f);
}

// The Playback view of Spine. The play shows poses between the frames with Interpolated on, and at the speed of the
// view. Timeline FPS leaves each key on its frame
static void playback_checked(Work *work, const WindowFrame *frame)
{
    static const char s_played[] = "skeleton played\n"
                                   "x -8\n"
                                   "y -8\n"
                                   "size 16 16\n"
                                   "fps 2\n"
                                   "bone root length 4\n"
                                   "animation nod\n"
                                   "time 0\n"
                                   "root.rotate(deg 0)\n"
                                   "time 1\n"
                                   "root.rotate(deg 80)\n"
                                   "end\n";
    file_written("skel/played.skeleton", s_played);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/played.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/played.skeleton", s_played, 1ULL);
    (void)editor_stepped(key, "skel/played.skeleton");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_ANIMATE);
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_PLAYBACK);
    const unsigned int check = R2D_SKELETONVIEW_PLAYBACK + R2D_SKELETONVIEW_PLAYBACK_CHECK;
    (void)list_pressed(work, frame, check + R2D_SKELETON_PLAYBACK_INTERPOLATED, 1u);
    const R2dSkeletonPlaybackShown first = shown_read().playback;
    cli_check((first.sliders[R2D_SKELETON_PLAYBACK_FPS] == 2u) &&
                  (first.sliders[R2D_SKELETON_PLAYBACK_SPEED] == 100u) &&
                  (first.checks == (1u << R2D_SKELETON_PLAYBACK_INTERPOLATED)),
              "Playback shows the fps of the text and the speed 100, and a press turns Interpolated on");
    const float rest = playback_tip();
    (void)EMBED_CALL(r2d_skeleton_editor.played, R2dSkeletonEditorCfg, .control = R2D_SKELETON_EDITOR_PLAY,
                     .now_ms = 1000ULL);
    const unsigned long long soon =
        EMBED_CALL(r2d_skeleton_editor.deadline_ms, R2dSkeletonEditorCfg, .key = EMBED_NULL);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .now_ms = 1250ULL);
    const float between = playback_tip();
    const unsigned int between_at = shown_read().at;
    cli_check(near(shown_read().moment, 0.5f), "the line of the frame on show stands between the two frames");
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .now_ms = 1500ULL);
    const float next = playback_tip();
    // the tip goes one way from the first frame to the next one
    cli_check((soon == 1004ULL) && (between_at == 0u) && (shown_read().at == 1u) &&
                  (((between - rest) * (next - between)) > 0.0f),
              "with Interpolated on, a play shows a pose between two frames");
    (void)list_pressed(work, frame, check + R2D_SKELETON_PLAYBACK_INTERPOLATED, 1u);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .now_ms = 1750ULL);
    cli_check(playback_stands(next), "with Interpolated off, a play shows the frames alone");
    (void)EMBED_CALL(r2d_skeleton_editor.played, R2dSkeletonEditorCfg, .control = R2D_SKELETON_EDITOR_FIRST);
    (void)list_pressed(work, frame, R2D_SKELETONVIEW_PLAYBACK + R2D_SKELETONVIEW_PLAYBACK_SPEED + 4u, 1u);
    (void)EMBED_CALL(r2d_skeleton_editor.played, R2dSkeletonEditorCfg, .control = R2D_SKELETON_EDITOR_PLAY,
                     .now_ms = 3000ULL);
    cli_check((shown_read().playback.sliders[R2D_SKELETON_PLAYBACK_SPEED] == 200u) &&
                  (EMBED_CALL(r2d_skeleton_editor.deadline_ms, R2dSkeletonEditorCfg, .key = EMBED_NULL) == 3250ULL),
              "the button 200% halves the time of a frame");
    (void)EMBED_CALL(r2d_skeleton_editor.played, R2dSkeletonEditorCfg, .control = R2D_SKELETON_EDITOR_FIRST);
    (void)EMBED_CALL(r2d_skeleton_editor.played, R2dSkeletonEditorCfg, .control = R2D_SKELETON_EDITOR_NEXT);
    (void)list_pressed(work, frame, check + R2D_SKELETON_PLAYBACK_STEPPED, 1u);
    cli_check((shown_read().at == 1u) && playback_stands(rest),
              "with Stepped on, a frame between two keys holds the first of them");
    (void)list_pressed(work, frame, check + R2D_SKELETON_PLAYBACK_STEPPED, 1u);
    (void)list_pressed(work, frame, R2D_SKELETONVIEW_PLAYBACK + R2D_SKELETONVIEW_PLAYBACK_SPEED + 3u, 1u);
    EMBED_CALL(r2d_skeleton_playback.slid, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PLAYBACK_FPS, .to = 4u);
    cli_check((shown_read().playback.sliders[R2D_SKELETON_PLAYBACK_FPS] == 4u) && view_holds(key, s_played),
              "a drag of Timeline FPS shows its number, and the text waits");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(view_holds(key, "fps 4\n") && view_holds(key, "time 0.5\nroot.rotate(deg 80)\n") &&
                  (shown_read().playback.sliders[R2D_SKELETON_PLAYBACK_FPS] == 4u),
              "the release gives the text the fps, and the key stays on its frame");
    text_undone(key);
    cli_check(view_holds(key, s_played), "one undo takes back the fps and each time");
    const unsigned int rate = R2D_SKELETONVIEW_PLAYBACK + R2D_SKELETONVIEW_PLAYBACK_SLIDER + R2D_SKELETON_PLAYBACK_FPS;
    const int rated = slider_typed(work, frame, rate, "8");
    cli_check((rated == (int)WORK_EDITED) && view_holds(key, "fps 8\n"),
              "a typed Timeline FPS goes into the text at Enter");
    text_undone(key);
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_PLAYBACK);
    (void)pressed(work, frame, R2D_SKELETONVIEW_MODE);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// the pixel `x`, `y` of the images of the ghosts, 0 past them
static Color ghost_pixel(unsigned int x, unsigned int y)
{
    const R2dSheetFrame layer = shown_read().ghosts.layer;
    Color pixel = 0u;
    const int held =
        r2d_skeleton_editor_row(&(WindowImageRowCfg){.page = layer.page, .x = x, .y = y, .width = 1u, .out = &pixel});
    return held ? pixel : 0u;
}

// 1 where the images of the ghosts cover the box `x`, `y`, `width`, `height` of the frame
static int ghosts_cover(int x, int y, unsigned int width, unsigned int height)
{
    const R2dSheetFrame layer = shown_read().ghosts.layer;
    return (layer.offset_x == x) && (layer.offset_y == y) && (layer.width == width) && (layer.height == height);
}

// the slider `at` of `Ghosting` put at the number `number`, and let go
static void ghosts_slid(Work *work, const WindowFrame *frame, unsigned int at, float number)
{
    const float share = (at >= R2D_SKELETON_GHOST_OFFSETS) ? (0.5f + (number / (2.0f * R2D_SKELETON_GHOST_OFFSET_MOST)))
                                                           : (number / R2D_SKELETON_GHOST_FRAMES_MOST);
    EMBED_CALL(r2d_skeleton_ghosts.slid, R2dSkeletonEditorCfg, .at = at, .place = share);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
}

// the pixel `x`, `y` of the layer of Highlight attachments, 0 where it has none
static Color highlight_pixel(unsigned int x, unsigned int y)
{
    const R2dSheetFrame layer = shown_read().highlight;
    Color pixel = 0u;
    const int held =
        r2d_skeleton_editor_row(&(WindowImageRowCfg){.page = layer.page, .x = x, .y = y, .width = 1u, .out = &pixel});
    return held ? pixel : 0u;
}

// 1 where the layer of Highlight attachments covers the box `x`, `y`, `width`, `height` of the frame
static int highlight_covers(int x, int y, unsigned int width, unsigned int height)
{
    const R2dSheetFrame layer = shown_read().highlight;
    return (layer.offset_x == x) && (layer.offset_y == y) && (layer.width == width) && (layer.height == height);
}

// One kind of thing at a time in the viewport, as in Spine 4.3, with the image far as the selection. The bone root is
// between the two images. Attachment Hover takes the images with the bone as the selection, until the release of a key
static void kinds_checked(Work *work, const WindowFrame *frame)
{
    (void)arm_pressed(work, frame, 0.0f, 0.0f, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check((shown_read().shape_slot == 1u) && (shown_read().takes == R2D_SKELETON_TAKES_ATTACHMENTS),
              "with an attachment as the selection, a press on a bone does not select it");
    (void)EMBED_CALL(window_work.key, WorkCfg, .work = work, .frame = frame, .name = "Escape");
    cli_check(shown_read().takes == (R2D_SKELETON_TAKES_BONES | R2D_SKELETON_TAKES_ATTACHMENTS),
              "with no selection, the pointer takes each kind");
    (void)arm_pressed(work, frame, 0.0f, 0.0f, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check((shown_read().shape_slot == REDDO2D_NONE) && (shown_read().takes == R2D_SKELETON_TAKES_BONES),
              "a press then selects the bone");
    arm_pointed(work, frame, -4.0f, 1.0f);
    cli_check(highlight_covers(0, 0, 0u, 0u), "with a bone as the selection, a hover shows no edge of an image");
    (void)arm_pressed(work, frame, -4.0f, 1.0f, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check((shown_read().shape_slot == REDDO2D_NONE) && (shown_read().takes == R2D_SKELETON_TAKES_BONES),
              "with a bone as the selection, a press on an image does not select it");
    cli_check(EMBED_CALL(r2d_skeleton_bone.hovers, R2dSkeletonEditorCfg, .on = 1) == 1, "Attachment Hover goes down");
    arm_pointed(work, frame, -4.0f, 1.0f);
    cli_check(highlight_covers(0, 4, 8u, 8u), "Attachment Hover shows the edge of the image under the pointer");
    cli_check(r2d_skeletonview_camera_given(&(Input){.type = INPUT_KEY_RELEASED, .name = "H"}) == 1,
              "the release of a key ends Attachment Hover");
    arm_pointed(work, frame, -4.0f, 1.0f);
    cli_check(highlight_covers(0, 0, 0u, 0u), "the edge goes with Attachment Hover");
    (void)EMBED_CALL(r2d_skeleton_bone.hovers, R2dSkeletonEditorCfg, .on = 1);
    (void)arm_pressed(work, frame, -4.0f, 1.0f, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(shown_read().shape_slot == 0u, "Attachment Hover selects the image under a press");
    (void)EMBED_CALL(r2d_skeleton_bone.hovers, R2dSkeletonEditorCfg, .on = 0);
}

// Highlight attachments of Spine: the edge of the image under the pointer shows, and so does that of the selected image
static void highlight_checked(Work *work, const WindowFrame *frame)
{
    static const char s_marquee[] = "skeleton marquee\n"
                                    "x -8\n"
                                    "y -8\n"
                                    "size 16 16\n"
                                    "fps 2\n"
                                    "bone root\n"
                                    "slot root.near attachment near\n"
                                    "slot root.far attachment far color ffffff00\n"
                                    "skin default\n"
                                    "attachment root.near.near region x -4\n"
                                    "rect -2 -2 4 4 color ff0000ff\n"
                                    "end\n"
                                    "attachment root.far.far region x 4\n"
                                    "rect -2 -2 4 4 color 00ff00ff\n"
                                    "end\n"
                                    "end\n";
    file_written("skel/marquee.skeleton", s_marquee);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/marquee.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/marquee.skeleton", s_marquee, 1ULL);
    (void)editor_stepped(key, "skel/marquee.skeleton");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    EMBED_CALL(r2d_skeleton_bones.cleared, R2dSkeletonEditorCfg, .key = EMBED_NULL);
    arm_pointed(work, frame, 0.0f, 6.0f);
    cli_check(highlight_covers(0, 0, 0u, 0u), "no edge shows with the pointer off each image and no selection");
    arm_pointed(work, frame, -4.0f, 1.0f);
    cli_check(highlight_covers(0, 4, 8u, 8u), "the edge of the image under the pointer shows");
    cli_check((highlight_pixel(2u, 2u) == 0xa0a0a0a0u) && (highlight_pixel(5u, 4u) == 0xa0a0a0a0u) &&
                  (highlight_pixel(3u, 3u) == 0u) && (highlight_pixel(1u, 2u) == 0u),
              "the edge is one pixel round the image, inside it");
    arm_pointed(work, frame, 0.0f, 6.0f);
    cli_check(highlight_covers(0, 0, 0u, 0u), "the edge goes with the pointer");
    (void)arm_pressed(work, frame, 4.0f, 1.0f, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    arm_pointed(work, frame, 0.0f, 6.0f);
    cli_check((shown_read().shape_slot == 1u) && highlight_covers(8, 4, 8u, 8u) &&
                  (highlight_pixel(2u, 2u) == 0xffffffffu),
              "the edge of the selected image shows, also where its slot is clear");
    arm_pointed(work, frame, -4.0f, 1.0f);
    cli_check(highlight_covers(0, 4, 16u, 8u) && (highlight_pixel(2u, 2u) == 0xa0a0a0a0u) &&
                  (highlight_pixel(10u, 2u) == 0xffffffffu),
              "the selected image and the image under the pointer show their edges at once");
    setting_put(R2D_SKELETON_SETTING_HIGHLIGHT, 0);
    cli_check(highlight_covers(0, 0, 0u, 0u), "with Highlight attachments off, no edge shows");
    setting_put(R2D_SKELETON_SETTING_HIGHLIGHT, 1);
    cli_check(highlight_covers(0, 4, 16u, 8u), "with Highlight attachments on, the edges show again");
    kinds_checked(work, frame);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
    view_ended(key);
}

// The `Ghosting` view of Spine. The box of the skeleton moves one unit to the right in each frame, and so the place of
// a ghost tells its frame
static void ghosts_checked(Work *work, const WindowFrame *frame)
{
    static const char s_ghostly[] = "skeleton ghostly\n"
                                    "x -8\n"
                                    "y -8\n"
                                    "size 32 16\n"
                                    "fps 4\n"
                                    "bone root\n"
                                    "bone root.cart\n"
                                    "bone root.idle length 2\n"
                                    "slot root.cart.box attachment crate\n"
                                    "skin default\n"
                                    "attachment root.cart.box.crate region\n"
                                    "rect -2 -2 4 4 color 0000ffff\n"
                                    "end\n"
                                    "end\n"
                                    "animation roll\n"
                                    "time 0\n"
                                    "root.cart.translate(px 0 0)\n"
                                    "time 1\n"
                                    "root.cart.translate(px 4 0)\n"
                                    "time 2\n"
                                    "root.cart.translate(px 8 0)\n"
                                    "end\n";
    file_written("skel/ghostly.skeleton", s_ghostly);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/ghostly.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/ghostly.skeleton", s_ghostly, 1ULL);
    (void)editor_stepped(key, "skel/ghostly.skeleton");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_ANIMATE);
    (void)EMBED_CALL(r2d_skeleton_editor.played, R2dSkeletonEditorCfg, .control = R2D_SKELETON_EDITOR_FIRST);
    for (unsigned int step = 0u; step < 4u; step += 1u)
    {
        (void)EMBED_CALL(r2d_skeleton_editor.played, R2dSkeletonEditorCfg, .control = R2D_SKELETON_EDITOR_NEXT);
    }
    const int looped = shown_read().loop;
    if (!looped)
    {
        (void)EMBED_CALL(r2d_skeleton_editor.played, R2dSkeletonEditorCfg, .control = R2D_SKELETON_EDITOR_LOOP);
    }
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_GHOSTING);
    const R2dSkeletonGhostsShown first = shown_read().ghosts;
    cli_check((shown_read().at == 4u) && (first.checks[R2D_SKELETON_GHOST_FRAMES] == 0u) && (first.layer.width == 0u) &&
                  (first.line_count == 0u) &&
                  (first.options == ((1u << R2D_SKELETON_GHOST_ANCHOR) | (1u << R2D_SKELETON_GHOST_LOOP))),
              "Ghosting starts with no ghosts, and with Anchor and Loop on");
    const unsigned int ghosts = R2D_SKELETONVIEW_GHOSTS;
    const unsigned int option = ghosts + R2D_SKELETONVIEW_GHOST_OPTION;
    const unsigned int check = ghosts + R2D_SKELETONVIEW_GHOST_CHECK;
    const unsigned int keys = check + (R2D_SKELETON_GHOST_KEYS * R2D_SKELETON_GHOST_CHECKS);
    const unsigned int motion = check + (R2D_SKELETON_GHOST_MOTION * R2D_SKELETON_GHOST_CHECKS);
    (void)list_pressed(work, frame, option + R2D_SKELETON_GHOST_LOOP, 1u);
    (void)list_pressed(work, frame, check + R2D_SKELETON_GHOST_BEFORE, 1u);
    // the step 3 from the frame 0 gives the frames 0 and 3 before the frame 4
    cli_check(ghosts_cover(6, 6, 7u, 4u), "with Anchor on, the ghosts stand at each step from the frame 0");
    cli_check((ghost_pixel(1u, 1u) == 0xa0000009u) && (ghost_pixel(6u, 1u) == 0xa0000009u),
              "Images shows the image of a ghost in the tint of Before");
    (void)list_pressed(work, frame, option + R2D_SKELETON_GHOST_ANCHOR, 1u);
    cli_check(ghosts_cover(7, 6, 4u, 4u), "with Anchor off, the ghosts stand at each step from the frame on show");
    const unsigned int looks = ghosts + R2D_SKELETONVIEW_GHOST_LOOK;
    const unsigned int words = R2D_SKELETONVIEW_BONE_PANE + 1u;
    (void)list_pressed(work, frame, looks, 1u);
    const unsigned int listed = shown_read().picker.pane;
    (void)list_pressed(work, frame, words + R2D_SKELETON_GHOST_SOLID, 1u);
    cli_check((listed == R2D_SKELETON_BONE_PANE_GHOST_LOOK) &&
                  (shown_read().picker.pane == R2D_SKELETON_BONE_PANE_NONE) && (ghost_pixel(1u, 1u) == 0xa0a01409u),
              "a press on a select opens its list, and Solid gives each pixel the color");
    ghosts_slid(work, frame, R2D_SKELETON_GHOST_OFFSETS, 10.0f);
    ghosts_slid(work, frame, R2D_SKELETON_GHOST_OFFSETS + 1u, 2.0f);
    // the ghost is 3 frames before the frame on show, and a positive Y offset goes up
    cli_check(ghosts_cover(-23, 12, 4u, 4u), "the offsets move a ghost for each frame of its distance");
    ghosts_slid(work, frame, R2D_SKELETON_GHOST_OFFSETS, 0.0f);
    ghosts_slid(work, frame, R2D_SKELETON_GHOST_OFFSETS + 1u, 0.0f);
    (void)list_pressed(work, frame, looks, 1u);
    (void)list_pressed(work, frame, words + R2D_SKELETON_GHOST_NONE, 1u);
    (void)list_pressed(work, frame, looks + 1u, 1u);
    (void)list_pressed(work, frame, words + R2D_SKELETON_GHOST_SILHOUETTE, 1u);
    cli_check((ghost_pixel(0u, 1u) == 0xa0a01409u) && (ghost_pixel(1u, 0u) == 0xa0a01409u) &&
                  (ghost_pixel(1u, 1u) == 0u),
              "Silhouette shows the edge of a ghost alone");
    (void)list_pressed(work, frame, looks + 1u, 1u);
    (void)list_pressed(work, frame, words + R2D_SKELETON_GHOST_XRAY, 1u);
    const R2dSkeletonGhostsShown rayed = shown_read().ghosts;
    cli_check((rayed.layer.width == 0u) && (rayed.line_count == 4u) && (rayed.lines[0].color == 0xa0ff200fu),
              "Xray shows the edge of each image as lines");
    (void)list_pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "idle"), 1u);
    (void)list_pressed(work, frame, ghosts + R2D_SKELETONVIEW_GHOST_BUTTON + R2D_SKELETON_GHOST_BONES, 1u);
    const unsigned int idle = shown_read().ghosts.line_count;
    (void)list_pressed(work, frame, ghosts + R2D_SKELETONVIEW_GHOST_BUTTON + R2D_SKELETON_GHOST_LOCK, 1u);
    (void)list_pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "cart"), 1u);
    const unsigned int locked = shown_read().ghosts.line_count;
    (void)list_pressed(work, frame, ghosts + R2D_SKELETONVIEW_GHOST_BUTTON + R2D_SKELETON_GHOST_REFRESH, 1u);
    cli_check(
        (idle == 0u) && (locked == 0u) && (shown_read().ghosts.line_count == 4u),
        "the ghosts show the slots of the selected bones alone, Lock keeps the bones, and Refresh takes the new ones");
    (void)list_pressed(work, frame, ghosts + R2D_SKELETONVIEW_GHOST_BUTTON + R2D_SKELETON_GHOST_LOCK, 1u);
    (void)list_pressed(work, frame, ghosts + R2D_SKELETONVIEW_GHOST_BUTTON + R2D_SKELETON_GHOST_BONES, 1u);
    (void)list_pressed(work, frame, check + R2D_SKELETON_GHOST_BEFORE, 1u);
    (void)list_pressed(work, frame, keys + R2D_SKELETON_GHOST_AFTER, 1u);
    // the bake has no frame at the end, and so the pose bake draws the ghost in the whole frame
    cli_check(ghosts_cover(0, 0, 32u, 16u) && (ghost_pixel(13u, 7u) == 0u) && (ghost_pixel(14u, 7u) == 0xc00000c0u) &&
                  (ghost_pixel(17u, 7u) == 0xc00000c0u) && (ghost_pixel(18u, 7u) == 0u),
              "Keys shows a ghost at the key that stands at the end of the animation");
    (void)list_pressed(work, frame, option + R2D_SKELETON_GHOST_LOOP, 1u);
    cli_check(ghosts_cover(6, 6, 4u, 4u), "with Loop and Repeat on, the ghosts go past the end");
    (void)list_pressed(work, frame, keys + R2D_SKELETON_GHOST_AFTER, 1u);
    (void)list_pressed(work, frame, motion + R2D_SKELETON_GHOST_BEFORE, 1u);
    const R2dSkeletonGhostsShown moved = shown_read().ghosts;
    cli_check((moved.line_count == 4u) && ((moved.lines[0].ends[0] - moved.lines[0].ends[2]) == 3.0f) &&
                  (moved.lines[0].ends[1] == moved.lines[0].ends[3]),
              "Motion Vectors shows a line from each corner to its place 3 frames before");
    ghosts_slid(work, frame, R2D_SKELETON_GHOST_OFFSETS - 1u, 4.0f);
    cli_check(shown_read().ghosts.line_count == 0u, "a line shorter than the threshold does not show");
    const unsigned int numbers = ghosts + R2D_SKELETONVIEW_GHOST_SLIDER;
    const float step_held = shown_read().ghosts.sliders[2];
    (void)list_pressed(work, frame, numbers + 2u, 1u);
    const R2dSkeletonEditorShown opened = shown_read();
    (void)key_typed(work, frame, "Escape");
    (void)slider_typed(work, frame, numbers + 2u, "2.5");
    const float typed_step = shown_read().ghosts.sliders[2];
    (void)slider_typed(work, frame, numbers + 2u, "*2");
    const float doubled = shown_read().ghosts.sliders[2];
    (void)slider_typed(work, frame, numbers + 2u, "0");
    const float least = shown_read().ghosts.sliders[2];
    (void)slider_typed(work, frame, numbers + R2D_SKELETON_GHOST_OFFSETS, "-500");
    const float offset = shown_read().ghosts.sliders[R2D_SKELETON_GHOST_OFFSETS];
    cli_check(opened.field_open && opened.field_selected && near(typed_step, 2.5f) && near(doubled, 5.0f) &&
                  (least > 0.0f) && (least < 1.0f) && near(offset, -R2D_SKELETON_GHOST_OFFSET_MOST),
              "a press on the number of a slider opens its field, and a typed number stays inside the ends");
    ghosts_slid(work, frame, 2u, step_held);
    ghosts_slid(work, frame, R2D_SKELETON_GHOST_OFFSETS, 0.0f);
    ghosts_slid(work, frame, R2D_SKELETON_GHOST_OFFSETS - 1u, 0.0f);
    const unsigned int color = ghosts + R2D_SKELETONVIEW_GHOST_COLOR + (2u * R2D_SKELETON_GHOST_MOTION);
    (void)list_pressed(work, frame, color, 1u);
    const R2dSkeletonPickerShown picker = shown_read().picker;
    int x = 0;
    int y = 0;
    const unsigned int alpha = R2D_SKELETONVIEW_BONE_PANE + R2D_SKELETONVIEW_BONE_PANE_ALPHA;
    (void)part_found(work, frame, alpha, &x, &y);
    (void)key_pressed(work, frame, alpha, x, y, 0u, 1u);
    (void)moved_to(work, frame, x, y - 4000, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check((picker.pane >= R2D_SKELETON_BONE_PANE_GHOST_COLOR) && (picker.alphas != 0) &&
                  (shown_read().ghosts.lines[0].color == 0xffff200fu) && view_holds(key, s_ghostly),
              "a press on a color opens the picker, and a drag there changes the ghosts and not the text");
    (void)key_typed(work, frame, "Escape");
    (void)list_pressed(work, frame, ghosts + R2D_SKELETONVIEW_GHOST_SECTION + R2D_SKELETON_GHOST_MOTION, 1u);
    cli_check((shown_read().ghosts.folded == (1u << R2D_SKELETON_GHOST_MOTION)) &&
                  !part_found(work, frame, motion + R2D_SKELETON_GHOST_BEFORE, &x, &y),
              "a press on the name of a section folds it");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    cli_check(shown_read().ghosts.line_count == 0u, "setup mode shows no ghosts");
    (void)list_pressed(work, frame, ghosts + R2D_SKELETONVIEW_GHOST_SECTION + R2D_SKELETON_GHOST_MOTION, 1u);
    (void)list_pressed(work, frame, motion + R2D_SKELETON_GHOST_BEFORE, 1u);
    if (!looped)
    {
        (void)EMBED_CALL(r2d_skeleton_editor.played, R2dSkeletonEditorCfg, .control = R2D_SKELETON_EDITOR_LOOP);
    }
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_GHOSTING);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// the calls of the check that opens a folder, and what the last one answers. A refusal has the reason `closed`
static unsigned int s_opened = 0u;

static int s_opens = 1;

static int export_opened(const char *path, VerbaLinea *said)
{
    s_opened += (path[0] != '\0') ? 1u : 0u;
    mmgr_line_put(said, s_opens ? "" : "closed");
    return s_opens;
}

// 1 where the task of the Export pane ends inside ten seconds, and the pane then has no refusal
static int export_ended(void)
{
    const unsigned long long begun = clock_milliseconds();
    int ended = 0;
    while (!ended && ((clock_milliseconds() - begun) < 10000ULL))
    {
        ended = EMBED_CALL(r2d_skeleton_exporter.ticked, R2dSkeletonExporterCfg, .at = 0u);
    }
    return ended && (shown_read().exporter.refusal[0] == '\0');
}

// the bytes of the file `name` of the export, 0 for none
static unsigned long long export_bytes(const char *name)
{
    char path[PATH_MAX_LEN];
    VerbaLinea line = mmgr_line_over(path, EMBED_SIZEOF(path));
    mmgr_line_put(&line, s_root);
    mmgr_line_put(&line, "/skel/export/");
    mmgr_line_put(&line, name);
    (void)mmgr_line_finish(&line);
    unsigned long long bytes = 0ULL;
    return platform_file_size(path, &bytes) ? bytes : 0ULL;
}

// the place among the rows on show of the row `label` of the Export pane
static unsigned int export_row(const char *label)
{
    unsigned int rows[R2D_SKELETON_EXPORT_ROWS];
    const unsigned int count = EMBED_CALL(r2d_skeleton_export.rows, R2dSkeletonExportCfg,
                                          .settings_read = shown_read().exporter.settings, .rows_out = rows);
    unsigned int at = 0u;
    while ((at < count) &&
           !EMBED_CALL(cellul.eq, CatenaFinitaCfg,
                       .src = EMBED_CALL(r2d_skeleton_export.label, R2dSkeletonExportCfg, .at = rows[at]),
                       .other = label, .cap = 64u))
    {
        at += 1u;
    }
    return R2D_SKELETONVIEW_PANE(R2D_SKELETON_PANE_EXPORT) + R2D_SKELETONVIEW_EXPORT_ROW + at;
}

// the whole path of the file or the folder `relative` of the check into `path` of PATH_MAX_LEN bytes
static void texture_path(const char *relative, char *path)
{
    VerbaLinea line = mmgr_line_over(path, PATH_MAX_LEN);
    mmgr_line_put(&line, s_root);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, relative);
    (void)mmgr_line_finish(&line);
}

// 1 where the check has the file `relative` with a byte
static int texture_file(const char *relative)
{
    char path[PATH_MAX_LEN];
    unsigned long long bytes = 0ULL;
    texture_path(relative, path);
    return platform_file_size(path, &bytes) && (bytes != 0ULL);
}

// the path of `relative` typed whole into the field `row` of the texture pane `pane`
static void texture_typed(Work *work, const WindowFrame *frame, unsigned int pane, unsigned int row,
                          const char *relative)
{
    char path[PATH_MAX_LEN];
    texture_path(relative, path);
    (void)pressed(work, frame, R2D_SKELETONVIEW_PANE(pane) + R2D_SKELETONVIEW_TEXTURE_ROW + row);
    (void)EMBED_CALL(window_work.text, WorkCfg, .work = work, .frame = frame, .text = path,
                     .length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = PATH_MAX_LEN));
}

// The Texture Packer and the Texture Unpacker over the images that the export of the check wrote
static void textures_checked(Work *work, const WindowFrame *frame)
{
    const unsigned int packer = R2D_SKELETONVIEW_PANE(R2D_SKELETON_PANE_PACKER);
    const unsigned int unpacker = R2D_SKELETONVIEW_PANE(R2D_SKELETON_PANE_UNPACKER);
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_PACKER);
    (void)pressed(work, frame, packer + R2D_SKELETONVIEW_TEXTURE_RUN);
    cli_check(EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = shown_read().exporter.texts[2], .other = "moved",
                         .cap = REDDO2D_ART_PATH) &&
                  (shown_read().exporter.task == R2D_SKELETON_EXPORTER_NONE),
              "the atlas takes the name of the project, and no pack starts with no folder");
    texture_typed(work, frame, R2D_SKELETON_PANE_PACKER, 0u, "skel/export");
    texture_typed(work, frame, R2D_SKELETON_PANE_PACKER, 1u, "skel/packed");
    (void)pressed(work, frame, packer + R2D_SKELETONVIEW_TEXTURE_RUN);
    cli_check(export_ended() && texture_file("skel/packed/moved.atlas") && texture_file("skel/packed/moved.png"),
              "Pack writes the atlas of the input folder into the output folder");

    const unsigned int strip = shown_read().exporter.settings->packer.strip_x;
    (void)pressed(work, frame, packer + R2D_SKELETONVIEW_TEXTURE_OPTION);
    const unsigned int settings = R2D_SKELETONVIEW_PANE(R2D_SKELETON_PANE_PACK);
    (void)pressed(work, frame, settings + R2D_SKELETONVIEW_PACK_ROW);
    cli_check(shown_read().panes.pane[R2D_SKELETON_PANE_PACK].open && (shown_read().exporter.packs == 1u) &&
                  (shown_read().exporter.packer->packer.strip_x != strip) &&
                  (shown_read().exporter.settings->packer.strip_x == strip),
              "Settings of the packer opens Pack Settings over settings of its own");
    (void)pressed(work, frame, packer + R2D_SKELETONVIEW_TEXTURE_OPTION);
    cli_check(!shown_read().panes.pane[R2D_SKELETON_PANE_PACK].open, "a second press on Settings closes the pane");
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_PACKER);

    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_UNPACKER);
    texture_typed(work, frame, R2D_SKELETON_PANE_UNPACKER, 0u, "skel/packed/moved.atlas");
    texture_typed(work, frame, R2D_SKELETON_PANE_UNPACKER, 1u, "skel/unpacked");
    (void)pressed(work, frame, unpacker + R2D_SKELETONVIEW_TEXTURE_OPTION);
    (void)pressed(work, frame, unpacker + R2D_SKELETONVIEW_TEXTURE_RUN);
    cli_check(export_ended() && (shown_read().exporter.straight == 1u) && texture_file("skel/unpacked/moved.png"),
              "Unpack writes the images of the atlas into the output folder");
    texture_typed(work, frame, R2D_SKELETON_PANE_UNPACKER, 0u, "skel/packed/none.atlas");
    (void)pressed(work, frame, unpacker + R2D_SKELETONVIEW_TEXTURE_RUN);
    cli_check(!export_ended() && (shown_read().exporter.dialog == R2D_SKELETON_EXPORTER_UNPACKS) &&
                  (shown_read().exporter.task == R2D_SKELETON_EXPORTER_NONE),
              "an atlas that is not there shows a refusal in the unpacker");
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_UNPACKER);
}

// the import that the pane asks for, kept for the check
static char s_psd_path[REDDO2D_ART_PATH];
static Reddo2dPsdSettings s_psd_settings;
static unsigned int s_psd_imports;

static int psd_kept(const char *path, const Reddo2dPsdSettings *settings)
{
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_psd_path, .src = path, .cap = EMBED_SIZEOF(s_psd_path));
    s_psd_settings = *settings;
    s_psd_imports += 1u;
    return 1;
}

// `text` typed into the field `row` of Import PSD, and Enter
static void psd_typed(Work *work, const WindowFrame *frame, unsigned int row, const char *text)
{
    (void)pressed(work, frame, R2D_SKELETONVIEW_PANE(R2D_SKELETON_PANE_PSD) + R2D_SKELETONVIEW_TEXTURE_ROW + row);
    (void)field_typed(work, frame, text);
    (void)key_typed(work, frame, "Enter");
}

// The Import PSD pane: its file, its scale, its padding and its checks go to the import
static void psds_checked(Work *work, const WindowFrame *frame)
{
    const unsigned int psd = R2D_SKELETONVIEW_PANE(R2D_SKELETON_PANE_PSD);
    char path[PATH_MAX_LEN];
    texture_path("skel/moved.skeleton", path);
    EMBED_CALL(r2d_skeleton_exporter.begun, R2dSkeletonExporterCfg, .path = path, .imported = psd_kept);
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_PSD);
    (void)pressed(work, frame, psd + R2D_SKELETONVIEW_TEXTURE_RUN);
    const Reddo2dPsdSettings begun = shown_read().exporter.psd;
    cli_check((s_psd_imports == 0u) && (begun.scale == 1.0f) && (begun.pad == 1u) && (begun.trim == 1u) &&
                  (begun.hidden == 1u),
              "Import does nothing with no file, and the pane begins with the settings of an import");
    texture_typed(work, frame, R2D_SKELETON_PANE_PSD, 0u, "skel/hero.psd");
    psd_typed(work, frame, 1u, "1/4");
    psd_typed(work, frame, 2u, "v+2");
    psd_typed(work, frame, 1u, "0");
    psd_typed(work, frame, 2u, "(3");
    (void)pressed(work, frame, psd + R2D_SKELETONVIEW_TEXTURE_OPTION);
    for (unsigned int at = 1u; at < R2D_SKELETONVIEW_TEXTURE_OPTIONS; at += 1u)
    {
        (void)pressed(work, frame, psd + R2D_SKELETONVIEW_TEXTURE_OPTION + at);
    }
    (void)pressed(work, frame, psd + R2D_SKELETONVIEW_TEXTURE_RUN);
    texture_path("skel/hero.psd", path);
    cli_check(
        (s_psd_imports == 1u) &&
            EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_psd_path, .other = path, .cap = EMBED_SIZEOF(s_psd_path)) &&
            (s_psd_settings.scale == 0.25f) && (s_psd_settings.pad == 3u) && (s_psd_settings.trim == 0u) &&
            (s_psd_settings.hidden == 0u) && (s_psd_settings.into == 1u) && (s_psd_settings.replace == 1u) &&
            (s_psd_settings.clears == 1u),
        "Import takes the file with its scale, its padding and its checks, and a number that is odd stays out");
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_PSD);
}

// 1 where the last draw of the preview panel ends inside ten seconds with a frame. Each read of the editor starts a
// draw that is due, and the second read shows whether one runs
static int export_previewed(void)
{
    const unsigned long long begun = clock_milliseconds();
    int ended = 0;
    while (!ended && ((clock_milliseconds() - begun) < 10000ULL))
    {
        (void)EMBED_CALL(r2d_skeleton_export_preview.ticked, R2dSkeletonExportPreviewCfg, .at = 0u);
        (void)shown_read();
        ended = shown_read().exporter.preview.runs == 0u;
    }
    return ended && (shown_read().exporter.preview.ready == 1u);
}

// a drag of the left button on the part `part` of the panel, from `x`, `y` by `across` and `down`
static void export_preview_dragged(Work *work, const WindowFrame *frame, unsigned int part, int x, int y, int across,
                                   int down)
{
    (void)key_pressed(work, frame, part, x, y, 0u, 1u);
    (void)moved_to(work, frame, x + across, y + down, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
}

// The preview panel of the Export pane, over the settings of a GIF of the skeleton of the check
static void export_preview_checked(Work *work, const WindowFrame *frame)
{
    const unsigned int pane = R2D_SKELETONVIEW_PANE(R2D_SKELETON_PANE_EXPORT);
    const unsigned int first = pane + R2D_SKELETONVIEW_EXPORT_PREVIEW;
    (void)pressed(work, frame, pane + R2D_SKELETONVIEW_EXPORT_BUTTON + 1u);
    const int drew = export_previewed();
    const R2dSkeletonExportPreviewShown opened = shown_read().exporter.preview;
    cli_check(drew && (opened.open == 1u) && (opened.frame.frames == 50u) && (opened.frame.width == 8u) &&
                  (opened.frame.height == 8u) && (opened.frame.bytes != 0ULL),
              "Preview opens the panel with the first frame of the export");
    (void)pressed(work, frame, first + R2D_SKELETONVIEW_EXPORT_PREVIEW_AFTER);
    (void)pressed(work, frame, first + R2D_SKELETONVIEW_EXPORT_PREVIEW_AFTER);
    (void)pressed(work, frame, first + R2D_SKELETONVIEW_EXPORT_PREVIEW_BEFORE);
    cli_check(export_previewed() && (shown_read().exporter.preview.frame.frame == 1u),
              "the arrows step the frame of the panel");
    int left = 0;
    int top = 0;
    int slider_x = 0;
    int slider_y = 0;
    const int found = part_found(work, frame, first + R2D_SKELETONVIEW_EXPORT_PREVIEW_FRAME, &left, &top) &&
                      part_found(work, frame, first + R2D_SKELETONVIEW_EXPORT_PREVIEW_SLIDER, &slider_x, &slider_y);
    export_preview_dragged(work, frame, first + R2D_SKELETONVIEW_EXPORT_PREVIEW_SLIDER, slider_x + 200, slider_y + 4,
                           400, 0);
    cli_check(found && export_previewed() && (shown_read().exporter.preview.frame.frame == 49u),
              "a drag of the slider to its end shows the last frame");
    (void)key_pressed(work, frame, first + R2D_SKELETONVIEW_EXPORT_PREVIEW_SLIDER, slider_x + 4, slider_y + 4, 0u, 1u);
    (void)field_typed(work, frame, "7");
    (void)key_typed(work, frame, "Enter");
    cli_check(export_previewed() && (shown_read().exporter.preview.frame.frame == 7u),
              "the number of the slider takes a typed text");

    static const double s_crop[4] = {0.0, -4.0, 4.0, 4.0};
    EMBED_CALL(r2d_skeleton_exporter.cropped, R2dSkeletonExporterCfg, .crop_read = s_crop);
    const int cropped = export_previewed() && (shown_read().exporter.preview.frame.width == 4u) &&
                        // Crop has rows of its own, and thus the pane is higher
                        part_found(work, frame, first + R2D_SKELETONVIEW_EXPORT_PREVIEW_FRAME, &left, &top) &&
                        part_found(work, frame, first + R2D_SKELETONVIEW_EXPORT_PREVIEW_SLIDER, &slider_x, &slider_y);
    // the place 2, 2 of the frame at the middle of the area, with 10 pixels for a unit
    EMBED_CALL(r2d_skeleton_export_preview.zoomed, R2dSkeletonExportPreviewCfg, .zoom = 10.0f, .x = 2.0f, .y = 2.0f);
    const unsigned int area = first + R2D_SKELETONVIEW_EXPORT_PREVIEW_FRAME;
    const int middle_x = left + (shown_read().exporter.preview.size[0] / 2);
    const int middle_y = top + ((slider_y - R2D_SKELETONVIEW_GAP - top) / 2);
    export_preview_dragged(work, frame, area, middle_x + 20, middle_y + 20, 30, 10);
    const Reddo2dExportSettings cornered = *shown_read().exporter.settings;
    cli_check(cropped && (cornered.crop_place[0] == 0.0) && (cornered.crop_place[1] == -5.0) &&
                  (cornered.crop_size[0] == 7.0) && (cornered.crop_size[1] == 5.0),
              "a drag of an orange corner changes the sides of Crop at that corner");
    cli_check(export_previewed() && (shown_read().exporter.preview.frame.width == 7u) &&
                  (shown_read().exporter.preview.frame.height == 5u),
              "the frame takes the new box of Crop at the release");
    export_preview_dragged(work, frame, area, middle_x, middle_y, 10, -20);
    const Reddo2dExportSettings moved = *shown_read().exporter.settings;
    cli_check((moved.crop_place[0] == 1.0) && (moved.crop_place[1] == -3.0) && (moved.crop_size[0] == 7.0) &&
                  (moved.crop_size[1] == 5.0),
              "a drag inside the box moves Crop");
    int edge_x = 0;
    int edge_y = 0;
    const unsigned int across = first + R2D_SKELETONVIEW_EXPORT_PREVIEW_ACROSS;
    const int edged = part_found(work, frame, across, &edge_x, &edge_y);
    const int wide = shown_read().exporter.preview.size[0];
    export_preview_dragged(work, frame, across, edge_x, edge_y, 40, 0);
    cli_check(edged && (shown_read().exporter.preview.size[0] == (wide + 40)) &&
                  (shown_read().exporter.preview.hold == R2D_SKELETON_EXPORT_PREVIEW_FREE),
              "a drag of the right edge makes the panel wider");
    (void)pressed(work, frame, pane + R2D_SKELETONVIEW_EXPORT_BUTTON + 1u);
    cli_check(shown_read().exporter.preview.open == 0u, "a second press on Preview closes the panel");
    EMBED_CALL(r2d_skeleton_export_preview.ended, R2dSkeletonExportPreviewCfg, .at = 0u);
}

// The Export pane. Its export of an animation goes to the worker, and that of the current pose draws at once
static void export_checked(Work *work, const WindowFrame *frame)
{
    static const char s_moved[] = "skeleton moved\n"
                                  "x -8\n"
                                  "y -8\n"
                                  "size 16 16\n"
                                  "fps 4\n"
                                  "bone root\n"
                                  "slot root.box attachment box\n"
                                  "skin default\n"
                                  "attachment root.box.box region\n"
                                  "rect -2 -2 4 4 color ff0000ff\n"
                                  "end\n"
                                  "end\n"
                                  "animation slide\n"
                                  "time 0\n"
                                  "root.translate(px 0 0) curve bezier 0.25 0 0.75 4 0.5 0 0.75 4\n"
                                  "time 1\n"
                                  "root.translate(px 4 4)\n"
                                  "end\n";
    file_written("skel/moved.skeleton", s_moved);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/moved.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/moved.skeleton", s_moved, 1ULL);
    (void)editor_stepped(key, "skel/moved.skeleton");
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "skel/moved.skeleton", .joined = path);
    EMBED_CALL(r2d_skeleton_exporter.begun, R2dSkeletonExporterCfg, .path = path, .opened = export_opened);
    cli_check(!EMBED_CALL(r2d_skeleton_exports.ran, R2dSkeletonEditorCfg, .key = key, .on = 1),
              "with no last export, nothing runs again");
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_EXPORT);

    cli_check(EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = shown_read().exporter.settings->output, .other = "export",
                         .cap = REDDO2D_ART_PATH),
              "the output starts as a path from the folder of the skeleton");

    const unsigned int pane = R2D_SKELETONVIEW_PANE(R2D_SKELETON_PANE_EXPORT);
    const unsigned int run = pane + R2D_SKELETONVIEW_EXPORT_BUTTON + 4u;
    // an inline shape goes out as an image with Pack alone
    (void)pressed(work, frame, export_row("Pack"));
    (void)pressed(work, frame, run);
    cli_check(export_ended() && (export_bytes("moved.json") != 0ULL) && (export_bytes("moved.atlas") != 0ULL),
              "Export writes the JSON into the output folder");
    (void)pressed(work, frame, export_row("Pack Settings"));
    const unsigned int packer = R2D_SKELETONVIEW_PANE(R2D_SKELETON_PANE_PACK);
    const unsigned int strip = shown_read().exporter.settings->packer.strip_x;
    (void)pressed(work, frame, packer + R2D_SKELETONVIEW_PACK_ROW);
    cli_check(shown_read().panes.pane[R2D_SKELETON_PANE_PACK].open &&
                  (shown_read().exporter.settings->packer.strip_x != strip),
              "Pack Settings opens its pane, and a press there turns a setting of the packer");
    (void)pressed(work, frame, packer + R2D_SKELETONVIEW_PACK_ROW + 5u);
    (void)field_typed(work, frame, "9");
    // a press on another row takes the text of the open field
    (void)pressed(work, frame, packer + R2D_SKELETONVIEW_PACK_ROW + 2u);
    cli_check(shown_read().exporter.settings->packer.alpha_threshold == 9.0,
              "a number of the packer takes a typed text");
    (void)pressed(work, frame, packer + R2D_SKELETONVIEW_PACK_DEFAULTS);
    cli_check((shown_read().exporter.settings->packer.strip_x == strip) &&
                  (shown_read().exporter.settings->packer.alpha_threshold == 3.0) &&
                  (shown_read().exporter.settings->pack == 1u),
              "Defaults of the packer puts back its settings alone");
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_PACK);
    cli_check(shown_read().exporter.warnings_count == 0u, "the newest version holds each thing of the skeleton");
    // the version 3.8 stands four words after the newest one
    (void)pressed(work, frame, export_row("Version"));
    (void)pressed(work, frame, export_row("Version"));
    (void)pressed(work, frame, export_row("Version"));
    (void)pressed(work, frame, export_row("Version"));
    (void)pressed(work, frame, run);
    cli_check(export_ended() && (shown_read().exporter.warnings_count == 1u) &&
                  (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = shown_read().exporter.warnings, .cap = 256u,
                              .other = "15: ", .other_len = 4u) == shown_read().exporter.warnings),
              "an older version that does not hold a curve shows a warning at its line");
    // a press on a check past the last row draws the pane with its warning
    (void)pressed(work, frame, export_row("Warnings"));
    (void)pressed(work, frame, run);
    cli_check(export_ended() && (shown_read().exporter.warnings_count == 0u),
              "with Warnings off, the export shows none");

    (void)pressed(work, frame, pane + R2D_SKELETONVIEW_EXPORT_FORMAT + REDDO2D_FORMAT_GIF);
    cli_check(shown_read().exporter.settings->format == REDDO2D_FORMAT_GIF, "a press on a format shows its settings");
    int scale_x = 0;
    int scale_y = 0;
    const unsigned int scale = export_row("Scale");
    // the slider of the scale starts past its field, and its end is 200
    const int scaled = part_found(work, frame, scale, &scale_x, &scale_y);
    export_preview_dragged(work, frame, scale, scale_x + 80, scale_y + 4, 300, 0);
    cli_check(scaled && (shown_read().exporter.settings->scale == 200.0),
              "a drag of a slider to its end goes to its most");
    (void)pressed(work, frame, scale);
    (void)field_typed(work, frame, "300");
    (void)pressed(work, frame, run);
    cli_check(export_ended() && (export_bytes("moved.gif") != 0ULL) && (shown_read().exporter.settings->scale == 300.0),
              "in setup mode the current animation is the first one, and Export takes the text of an open field");

    (void)pressed(work, frame, pane + R2D_SKELETONVIEW_EXPORT_FORMAT + REDDO2D_FORMAT_PNG);
    (void)pressed(work, frame, export_row("Export type"));
    (void)pressed(work, frame, run);
    cli_check((export_bytes("moved.png") != 0ULL) && (shown_read().exporter.refusal[0] == '\0') &&
                  (shown_read().exporter.task == R2D_SKELETON_EXPORTER_NONE),
              "the current pose exports as one image");

    (void)pressed(work, frame, pane + R2D_SKELETONVIEW_EXPORT_FORMAT + REDDO2D_FORMAT_GIF);
    // the parts of one word are 2 pixels away from those of the next one at least, and Single is the last word
    int single_x = 0;
    int single_y = 0;
    const unsigned int animations = export_row("Animations");
    const int spread = part_found(work, frame, animations, &single_x, &single_y);
    int edge = 0;
    while (part_looked(single_x + edge + 2, single_y) == animations)
    {
        edge += 2;
    }
    (void)key_pressed(work, frame, animations, single_x + edge, single_y, 0u, 1u);
    const Reddo2dExportSettings *const own = shown_read().exporter.settings;
    cli_check(spread && (own->animation_type == REDDO2D_EXPORT_SINGLE) &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = own->animation, .other = "slide",
                             .cap = EMBED_SIZEOF(own->animation)),
              "a press on Single takes the active animation");
    (void)pressed(work, frame, export_row("Animation"));
    (void)field_typed(work, frame, "none");
    (void)pressed(work, frame, pane + R2D_SKELETONVIEW_EXPORT_NAME);
    cli_check(EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = shown_read().exporter.settings->animation, .other = "slide",
                         .cap = EMBED_SIZEOF(own->animation)) &&
                  !shown_read().field_open,
              "the open field of an animation has a list, and a press on a name takes it");
    (void)pressed(work, frame, pane + R2D_SKELETONVIEW_EXPORT_BUTTON);
    cli_check((shown_read().exporter.settings->scale == 100.0) && (shown_read().exporter.settings->output[0] != '\0'),
              "Defaults puts the settings back and keeps the output folder");
    export_preview_checked(work, frame);
    const unsigned int none = s_opened;
    (void)pressed(work, frame, export_row("Open after export"));
    (void)pressed(work, frame, run);
    cli_check((none == 0u) && export_ended() && (s_opened == 1u),
              "with Open after export, the output folder opens at the end of the export");
    s_opens = 0;
    (void)pressed(work, frame, run);
    cli_check(!export_ended() && (shown_read().exporter.refusal[0] == 'c'),
              "a folder that does not open is a refusal of the dialog");
    (void)pressed(work, frame, run + 1u);
    cli_check(!shown_read().panes.pane[R2D_SKELETON_PANE_EXPORT].open, "Cancel closes the pane");
    textures_checked(work, frame);
    psds_checked(work, frame);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// The Metrics view of Spine. Its numbers follow the frame on show, the mode and the selected attachments
static void metrics_checked(Work *work, const WindowFrame *frame)
{
    static const char s_measured[] = "skeleton measured\n"
                                     "x -8\n"
                                     "y -8\n"
                                     "size 16 16\n"
                                     "fps 2\n"
                                     "bone root\n"
                                     "slot root.big attachment big\n"
                                     "slot root.small attachment small\n"
                                     "skin default\n"
                                     "attachment root.big.big region\n"
                                     "rect -4 -4 8 8 color ff0000ff\n"
                                     "end\n"
                                     "attachment root.small.small region\n"
                                     "rect -1 -1 2 2 color 00ff00ff\n"
                                     "end\n"
                                     "end\n"
                                     "animation blink\n"
                                     "time 0\n"
                                     "root.small.attachment(small)\n"
                                     "time 0.5\n"
                                     "root.small.attachment()\n"
                                     "time 1\n"
                                     "root.small.attachment(small)\n"
                                     "end\n";
    file_written("skel/measured.skeleton", s_measured);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/measured.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/measured.skeleton", s_measured, 1ULL);
    (void)editor_stepped(key, "skel/measured.skeleton");
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_METRICS);
    const R2dSkeletonMetricsShown setup = shown_read().metrics;
    cli_check((setup.counts[REDDO2D_METRICS_BONES] == 1u) && (setup.counts[REDDO2D_METRICS_VISIBLE] == 2u) &&
                  (setup.counts[REDDO2D_METRICS_VERTICES] == 8u) && (setup.counts[REDDO2D_METRICS_AREA] == 68u) &&
                  (setup.counts[REDDO2D_METRICS_KEYS] == 0u) && !setup.picks,
              "Metrics counts the setup pose, with no numbers of an animation");
    (void)list_pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_ATTACHMENT, "small"), 1u);
    const R2dSkeletonMetricsShown picked = shown_read().metrics;
    cli_check(picked.picks && (picked.picked[REDDO2D_METRICS_VISIBLE] == 1u) &&
                  (picked.picked[REDDO2D_METRICS_AREA] == 4u) && (picked.counts[REDDO2D_METRICS_AREA] == 68u),
              "a selected attachment has numbers of its own");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_ANIMATE);
    (void)EMBED_CALL(r2d_skeleton_editor.played, R2dSkeletonEditorCfg, .control = R2D_SKELETON_EDITOR_FIRST);
    const R2dSkeletonMetricsShown whole = shown_read().metrics;
    (void)EMBED_CALL(r2d_skeleton_editor.played, R2dSkeletonEditorCfg, .control = R2D_SKELETON_EDITOR_NEXT);
    const R2dSkeletonMetricsShown less = shown_read().metrics;
    cli_check((whole.counts[REDDO2D_METRICS_TIMELINES] == 1u) && (whole.counts[REDDO2D_METRICS_KEYS] == 3u) &&
                  (whole.counts[REDDO2D_METRICS_VISIBLE] == 2u) && (less.counts[REDDO2D_METRICS_VISIBLE] == 1u) &&
                  (less.counts[REDDO2D_METRICS_AREA] == 64u),
              "in animate mode the numbers follow the frame on show");
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_METRICS);
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// the place of the problem of the kind `kind` among the rows of the Problems pane, their most for none
static unsigned int problem_row(unsigned int kind)
{
    const R2dSkeletonProblemsShown shown = shown_read().problems;
    unsigned int found = R2D_SKELETON_PROBLEM_ROWS;
    for (unsigned int at = 0u; at < shown.rows; at += 1u)
    {
        found = (shown.row[at]->problem.kind == kind) ? at : found;
    }
    return found;
}

// a press on the part `part` of the problem of the kind `kind`, and the step that reads the text
static int problem_pressed(Work *work, const WindowFrame *frame, const char *key, unsigned int part, unsigned int kind)
{
    const int answer =
        list_pressed(work, frame, R2D_SKELETONVIEW_PANE(R2D_SKELETON_PANE_PROBLEMS) + part + problem_row(kind), 1u);
    (void)stepped_at(key, 0ULL);
    return answer;
}

// The Problems view of Spine 4.3: the list, a press that selects the record, the fix of one problem, and Fix All
static void problems_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    static const char s_wrong[] = "skeleton wrong\n"
                                  "x -8\n"
                                  "y -8\n"
                                  "size 16 16\n"
                                  "bone root\n"
                                  "bone root.arm length 4 inherit noScale\n"
                                  "bone root.arm.hand length 4 inherit onlyTranslation\n"
                                  "bone root.wing length 4 skin true\n"
                                  "bone root.tail length 4\n"
                                  "bone root.goal x 6\n"
                                  "slot root.body attachment cloth\n"
                                  "ik reach bones root.arm root.arm.hand target root.goal\n"
                                  "physics idle bone root.tail\n"
                                  "physics flap bone root.wing x 1\n"
                                  "skin default\n"
                                  "attachment root.body.cloth path\n"
                                  "vertices 3 root 0 0 0.5 root.arm 0 0 0.3 root.goal 0 0 0.2 1 root 0 0 1 "
                                  "1 root 0 1 1\n"
                                  "vertices 1 root 0 2 1 1 root 0 3 1 1 root 0 3 1\n"
                                  "end\n"
                                  "end\n"
                                  "skin red bones root.wing\n"
                                  "attachment root.body.cape path\n"
                                  "vertices 0 0 0 0 0 1 0 2 0 3 0 3\n"
                                  "end\n"
                                  "end\n"
                                  "skin blue\n"
                                  "attachment root.body.scarf path\n"
                                  "vertices 1 root.wing 0 0 1 1 root.wing 0 0 1 1 root.wing 0 1 1\n"
                                  "vertices 1 root.wing 0 2 1 1 root.wing 0 3 1 1 root.wing 0 3 1\n"
                                  "end\n"
                                  "end\n"
                                  "event step audio gone\n";
    file_written("skel/wrong.skeleton", s_wrong);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/wrong.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/wrong.skeleton", s_wrong, 1ULL);
    (void)editor_stepped(key, "skel/wrong.skeleton");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    cli_check(shown_read().problems.count == 5u, "the problems count with the pane closed");
    // the warning stands at the top right of the viewport
    const Rect scene = panel_body(frame, R2D_PANEL_SCENE);
    int hit = 0;
    view_looked(work, frame);
    for (int x = scene.x + scene.width - 1; !hit && (x > (scene.x + scene.width - 40)); x -= 1)
    {
        hit = part_looked(x, scene.y + 12) == R2D_SKELETONVIEW_PROBLEMS;
    }
    cli_check(hit, "the warning of the viewport takes a press at its top right");
    (void)pressed(work, frame, R2D_SKELETONVIEW_PROBLEMS);
    cli_check(pane_shown(R2D_SKELETON_PANE_PROBLEMS), "the warning of the viewport opens the Problems pane");
    drawn(raster, work, frame, palette);
    const R2dSkeletonProblemsShown first = shown_read().problems;
    cli_check((first.rows == 5u) && first.fixes && (problem_row(REDDO2D_PROBLEM_IK_INHERIT) == 0u) &&
                  (problem_row(REDDO2D_PROBLEM_PHYSICS_IDLE) < 5u) && (problem_row(REDDO2D_PROBLEM_BONES_SKIN) < 5u) &&
                  (problem_row(REDDO2D_PROBLEM_WEIGHT_SKIN) < 5u) && (problem_row(REDDO2D_PROBLEM_SOUND) < 5u),
              "the pane has a row for each problem");
    const unsigned int slider = R2D_SKELETON_WEIGHTS_LIMIT;
    (void)EMBED_CALL(r2d_skeleton_weights.slid, R2dSkeletonEditorCfg, .key = key, .at = slider, .place = 0.17f);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check((shown_read().problems.count == 6u) && (problem_row(REDDO2D_PROBLEM_INFLUENCES) < 6u),
              "a lower Influence limit gives the attachment a problem at once");
    const unsigned int before = shown_read().constraint.rows;
    (void)problem_pressed(work, frame, key, R2D_SKELETONVIEW_PROBLEMS_ROW, REDDO2D_PROBLEM_PHYSICS_IDLE);
    cli_check((before == 0u) && (shown_read().constraint.rows != 0u),
              "a press on a problem selects its constraint, whose properties then show");
    cli_check(tree_row_found(REDDO2D_TREE_ATTACHMENT, "scarf") >= shown_read().rows,
              "the tree does not have an attachment of a skin that is not active");
    (void)problem_pressed(work, frame, key, R2D_SKELETONVIEW_PROBLEMS_ROW, REDDO2D_PROBLEM_WEIGHT_SKIN);
    cli_check(tree_row_found(REDDO2D_TREE_ATTACHMENT, "scarf") < shown_read().rows,
              "a press on its problem makes the skin of the attachment active");
    (void)problem_pressed(work, frame, key, R2D_SKELETONVIEW_PROBLEMS_FIX, REDDO2D_PROBLEM_IK_INHERIT);
    cli_check(view_holds(key, "bone root.arm length 4\n") && view_holds(key, "bone root.arm.hand length 4\n") &&
                  (shown_read().problems.count == 5u),
              "the fix of an ik gives its two bones the normal inherit");
    text_undone(key);
    (void)stepped_at(key, 0ULL);
    cli_check(view_holds(key, "bone root.arm length 4 inherit noScale\n") &&
                  view_holds(key, "bone root.arm.hand length 4 inherit onlyTranslation\n"),
              "one undo takes the fix of both bones back");
    (void)problem_pressed(work, frame, key, R2D_SKELETONVIEW_PROBLEMS_ROW, REDDO2D_PROBLEM_PHYSICS_IDLE);
    const unsigned int rows = shown_read().constraint.rows;
    (void)list_pressed(work, frame, R2D_SKELETONVIEW_PANE(R2D_SKELETON_PANE_PROBLEMS) + R2D_SKELETONVIEW_PROBLEMS_MEND,
                       1u);
    (void)stepped_at(key, 0ULL);
    const R2dSkeletonProblemsShown after = shown_read().problems;
    cli_check((after.count == 2u) && !after.fixes && (problem_row(REDDO2D_PROBLEM_PHYSICS_IDLE) < 2u) &&
                  (problem_row(REDDO2D_PROBLEM_SOUND) < 2u),
              "Fix All leaves the problems that have no fix");
    cli_check((rows != 0u) && (shown_read().constraint.rows == rows), "the selection stays over Fix All");
    cli_check(view_holds(key, "skin red bones root.wing physics flap\n") &&
                  view_holds(key, "skin blue bones root.wing\n") && !view_holds(key, "vertices 3 root") &&
                  view_holds(key, "vertices 2 root"),
              "the constraint and the bone go into their skins, and the vertex keeps two bones");
    text_undone(key);
    (void)stepped_at(key, 0ULL);
    cli_check(shown_read().problems.count == 6u, "one undo takes each of the fixes back");
    (void)EMBED_CALL(r2d_skeleton_weights.slid, R2dSkeletonEditorCfg, .key = key, .at = slider, .place = 1.0f);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_PROBLEMS);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
    view_ended(key);
}

// The Timeline view of Spine. Its controls play, its ruler scrubs, and its slider and its button zoom
static void timeline_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette);

// The frame `number` typed into the frame field, then the bone root keyed there by the button of Rotate
static int place_keyed(Work *work, const WindowFrame *frame, const char *number)
{
    (void)pressed(work, frame, R2D_SKELETONVIEW_FIELD + R2D_SKELETON_FIELD_FRAME);
    (void)field_typed(work, frame, number);
    (void)key_typed(work, frame, "Enter");
    return pressed(work, frame, R2D_SKELETONVIEW_KEYING + REDDO2D_TOOL_ROTATE) == (int)WORK_EDITED;
}

// The keys between two frames and past the end of the animation. A key at a frame and a key a hundredth after it stand
// apart, and each has its own state of the key button
static void places_keyed(Work *work, const WindowFrame *frame, const char *key)
{
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "root"));
    const int put = place_keyed(work, frame, "3.01");
    (void)stepped_at(key, 0ULL);
    cli_check(put && view_holds(key, "time 0.301\n") &&
                  (shown_read().key_states[REDDO2D_TOOL_ROTATE] == R2D_SKELETON_EDITOR_KEY_KEYED),
              "a key goes to a place between two frames");
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 3u);
    const unsigned int before = shown_read().key_states[REDDO2D_TOOL_ROTATE];
    const int beside = place_keyed(work, frame, "3");
    (void)stepped_at(key, 0ULL);
    cli_check((before == R2D_SKELETON_EDITOR_KEY_NONE) && beside && view_holds(key, "time 0.3\n") &&
                  view_holds(key, "time 0.301\n"),
              "a key at a frame leaves the key a hundredth of a frame after it");
    const int past = place_keyed(work, frame, "20");
    (void)stepped_at(key, 0ULL);
    cli_check(past && view_holds(key, "time 2\n") && (shown_read().at == 20u) &&
                  (shown_read().key_states[REDDO2D_TOOL_ROTATE] == R2D_SKELETON_EDITOR_KEY_KEYED),
              "a key goes past the end of the animation, and makes it longer");
}

// The Audio pane: the list with its colors, the wave from the key on, the volume with Mute, and the scrub on its plot
static void audio_pane_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    static const char s_rest[] = "/skel\n"
                                 "size 16 16\n"
                                 "fps 10\n"
                                 "bone root length 4\n"
                                 "event step audio step\n"
                                 "event clap audio clap\n"
                                 "animation walk\n"
                                 "time 0\n"
                                 "root.rotate(deg 0)\n"
                                 "time 0.2\n"
                                 "event step\n"
                                 "time 0.5\n"
                                 "event clap\n"
                                 "time 1\n"
                                 "root.rotate(deg 10)\n"
                                 "end\n";
    static unsigned char s_wave[44u + 9600u] = {'R', 'I', 'F',   'F',   0xa4u, 0x25u, 0u,  0u,    'W',   'A', 'V',
                                                'E', 'f', 'm',   't',   ' ',   16u,   0u,  0u,    0u,    1u,  0u,
                                                1u,  0u,  0x80u, 0xbbu, 0u,    0u,    0u,  0x77u, 1u,    0u,  2u,
                                                0u,  16u, 0u,    'd',   'a',   't',   'a', 0x80u, 0x25u, 0u,  0u};
    char wave_path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "skel/step.wav", .joined = wave_path);
    cli_check(platform_file_written(wave_path, s_wave, EMBED_SIZEOF(s_wave)), "skel/step.wav");
    // the folder of the sounds is whole, as the check opens its files by short paths
    char sounding[PATH_MAX_LEN + EMBED_SIZEOF(s_rest) + 32u];
    VerbaLinea line = mmgr_line_over(sounding, EMBED_SIZEOF(sounding));
    mmgr_line_put(&line, "skeleton sounding\naudio ");
    mmgr_line_put(&line, s_root);
    mmgr_line_put(&line, s_rest);
    cli_check(mmgr_line_finish(&line) != 0u, "the skeleton of the sounds is whole");
    file_written("skel/sounding.skeleton", sounding);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/sounding.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/sounding.skeleton", sounding, 1ULL);
    (void)editor_stepped(key, "skel/sounding.skeleton");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_ANIMATE);
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_AUDIO);
    const unsigned int first = R2D_SKELETONVIEW_PANE(R2D_SKELETON_PANE_AUDIO);
    cli_check(shown_read().audio.row_count == 2u, "the Audio pane lists the audio keys of the active animation");
    (void)list_pressed(work, frame, first + R2D_SKELETONVIEW_TIMELINE_KEYS, 1u);
    (void)list_pressed(work, frame, first + R2D_SKELETONVIEW_AUDIO_ROW + 1u, 1u);
    const R2dSkeletonEditorShown chosen = shown_read();
    (void)list_pressed(work, frame, first + R2D_SKELETONVIEW_AUDIO_ROW + 1u, 1u);
    cli_check((chosen.at == 5u) && (chosen.audio.chosen == 1u) && (shown_read().audio.chosen == REDDO2D_NONE),
              "a press on a key of the list shows its frame and chooses it, and a second press lets it go");
    (void)slider_typed(work, frame, first + R2D_SKELETONVIEW_AUDIO_VOLUME, "40");
    (void)list_pressed(work, frame, first + R2D_SKELETONVIEW_AUDIO_MUTE, 1u);
    const R2dSkeletonAudioShown quiet = shown_read().audio;
    (void)list_pressed(work, frame, first + R2D_SKELETONVIEW_AUDIO_MUTE, 1u);
    (void)slider_typed(work, frame, first + R2D_SKELETONVIEW_AUDIO_VOLUME, "100");
    cli_check((quiet.volume == 40u) && (quiet.muted == 1u) && (shown_read().audio.volume == 100u) &&
                  (shown_read().audio.muted == 0u),
              "the slider takes a typed volume, and Mute turns on and off");
    (void)list_pressed(work, frame, first + R2D_SKELETONVIEW_AUDIO_OUTPUT, 1u);
    const R2dSkeletonAudioShown choosing = shown_read().audio;
    (void)list_pressed(work, frame, first + R2D_SKELETONVIEW_AUDIO_ROW, 1u);
    cli_check(choosing.choosing && (choosing.output_count >= 1u) && !shown_read().audio.choosing &&
                  (shown_read().audio.output[0] == '\0'),
              "the select box lists the outputs, and a press on the first one takes the default output");
    int x = 0;
    int y = 0;
    const unsigned int ruler = first + R2D_SKELETONVIEW_TIMELINE_RULER;
    const int found = part_found(work, frame, ruler, &x, &y);
    int right = x;
    while (EMBED_CALL(window_work.hit, WorkCfg, .work_read = work, .frame = frame, .x = right + 1, .y = y) == ruler)
    {
        right += 1;
    }
    int foot = y;
    while (EMBED_CALL(window_work.hit, WorkCfg, .work_read = work, .frame = frame, .x = x, .y = foot + 1) == ruler)
    {
        foot += 1;
    }
    const R2dSkeletonEditorShown wide = shown_read();
    const float step = (float)(right + 1 - x) / wide.sheet_across;
    const int third = x + (int)((3.5f - wide.sheet_from) * step);
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .index = ruler, .x = third,
                     .y = foot - 4);
    const unsigned int pressed_at = shown_read().at;
    (void)moved_to(work, frame, third + (int)step, foot - 4, 0u);
    const unsigned int moved_at = shown_read().at;
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(found && (pressed_at == 3u) && (moved_at == 4u), "a press on the plot scrubs as one on the ruler");
    int row_x = 0;
    int row_y = 0;
    (void)part_found(work, frame, first + R2D_SKELETONVIEW_AUDIO_ROW, &row_x, &row_y);
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 9u);
    drawn(raster, work, frame, palette);
    // the wave of silence is a line at the foot of the plot, and it starts at its key
    const Color color = pixel_at(raster, row_x + 10, row_y + 10);
    const int start = x + (int)((2.5f - wide.sheet_from) * step);
    cli_check((color != palette->surface) && (pixel_at(raster, start + 1, foot) == color) &&
                  (pixel_at(raster, start - 2, foot) != color),
              "the wave starts at its key, in the color of the key in the list");
    EMBED_CALL(r2d_skeleton_hide.turned, R2dSkeletonEditorCfg, .at = tree_row_found(REDDO2D_TREE_EVENT, "step"));
    cli_check(shown_read().audio.row_count == 1u, "an event with its dot off leaves the Audio pane");
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_AUDIO);
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

static void timeline_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    static const char s_timed[] = "skeleton timed\n"
                                  "x -8\n"
                                  "y -8\n"
                                  "size 16 16\n"
                                  "fps 10\n"
                                  "bone root length 4\n"
                                  "animation nod\n"
                                  "time 0\n"
                                  "root.translate(px 0 0)\n"
                                  "time 0.2\n"
                                  "root.rotate(deg 0)\n"
                                  "time 0.5\n"
                                  "root.rotate(deg 80)\n"
                                  "time 1\n"
                                  "root.translate(px 0 0)\n"
                                  "end\n";
    file_written("skel/timed.skeleton", s_timed);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/timed.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/timed.skeleton", s_timed, 1ULL);
    (void)editor_stepped(key, "skel/timed.skeleton");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_ANIMATE);
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_TIMELINE);
    const unsigned int first = R2D_SKELETONVIEW_PANE(R2D_SKELETON_PANE_TIMELINE);
    // the columns keep the zoom of the checks before
    (void)list_pressed(work, frame, first + R2D_SKELETONVIEW_TIMELINE_KEYS, 1u);
    (void)list_pressed(work, frame, first + R2D_SKELETONVIEW_TIMELINE_CONTROL + R2D_SKELETON_EDITOR_NEXT, 1u);
    cli_check(shown_read().at == 1u, "a control of the Timeline pane shows the next frame");
    int x = 0;
    int y = 0;
    const unsigned int ruler = first + R2D_SKELETONVIEW_TIMELINE_RULER;
    const int found = part_found(work, frame, ruler, &x, &y);
    int right = x;
    while (EMBED_CALL(window_work.hit, WorkCfg, .work_read = work, .frame = frame, .x = right + 1, .y = y) == ruler)
    {
        right += 1;
    }
    // the ruler has the columns 0 to 10
    const R2dSkeletonEditorShown begun = shown_read();
    const float step = (float)(right + 1 - x) / begun.sheet_across;
    const int fourth = x + (int)(3.5f * step);
    const int past = right + 1 + (int)(2.5f * step);
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .index = ruler, .x = fourth, .y = y);
    const unsigned int pressed_at = shown_read().at;
    (void)moved_to(work, frame, past, y, 0u);
    const unsigned int past_at = shown_read().at;
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    // the column under the pointer is 13, three frames into the next turn
    cli_check(found && (begun.sheet_across == 11.0f) && (pressed_at == 3u) && (past_at == (begun.loop ? 3u : 13u)),
              "a scrub on the ruler goes past the last frame as Repeat gives it");
    (void)list_pressed(work, frame, first + R2D_SKELETONVIEW_TIMELINE_CONTROL + R2D_SKELETON_EDITOR_LOOP, 1u);
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .index = ruler, .x = fourth, .y = y);
    (void)moved_to(work, frame, past, y, 0u);
    const unsigned int other_at = shown_read().at;
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)list_pressed(work, frame, first + R2D_SKELETONVIEW_TIMELINE_CONTROL + R2D_SKELETON_EDITOR_LOOP, 1u);
    cli_check(other_at == (begun.loop ? 13u : 3u), "a press on Repeat changes what a scrub past the last frame shows");
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 0u);
    drawn(raster, work, frame, palette);
    int foot = y;
    while (EMBED_CALL(window_work.hit, WorkCfg, .work_read = work, .frame = frame, .x = x, .y = foot + 1) == ruler)
    {
        foot += 1;
    }
    const int high = foot + 1 - y;
    const int row = y + high - (high / 4);
    const int end = x + (int)(10.5f * step);
    cli_check((pixel_at(raster, x + (int)(2.5f * step), row) == palette->dot_stopping) &&
                  (pixel_at(raster, x + (int)(5.5f * step), row) == palette->dot_stopping) &&
                  (pixel_at(raster, x + (int)(4.5f * step), row) != palette->dot_stopping) &&
                  (pixel_at(raster, end, y + (high / 2)) == palette->dot_stopping),
              "an orange diamond marks a frame with a key, and an orange line the last key");
    (void)EMBED_CALL(window_work.wheel, WorkCfg, .work = work, .frame = frame, .x = fourth, .y = y, .rows = -4);
    const R2dSkeletonEditorShown zoomed = shown_read();
    cli_check((zoomed.sheet_across < 11.0f) && (zoomed.timeline.share > begun.timeline.share),
              "the wheel over the ruler zooms, and the slider follows");
    (void)EMBED_CALL(window_work.right_press, WorkCfg, .work = work, .frame = frame, .index = ruler, .x = right - 10,
                     .y = y);
    (void)moved_to(work, frame, right - 110, y, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(shown_read().sheet_from > zoomed.sheet_from, "a drag with the right button pans the ruler");
    (void)list_pressed(work, frame, first + R2D_SKELETONVIEW_TIMELINE_KEYS, 1u);
    cli_check((shown_read().sheet_from == 0.0f) && (shown_read().sheet_across == 11.0f),
              "the button beside the slider shows every key");
    (void)key_pressed(work, frame, ruler, x + (int)(3.75f * step), y, MOD_SHIFT, 1u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    const R2dSkeletonEditorShown between = shown_read();
    cli_check((between.at == 3u) && (between.part >= 20u) && (between.part <= 30u) && (between.moment > 3.1f),
              "a press with Shift shows the place between two frames");
    places_keyed(work, frame, key);
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_TIMELINE);
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// the place down of the bone `bone` on show
static float bone_down(unsigned int bone)
{
    return shown_read().bones[bone].y0;
}

// the steps of the view `key` at its deadlines, up to `most` of them or until it has none. 1 where it has none
static int steps_ended(const char *key, unsigned int most)
{
    unsigned long long due = EMBED_CALL(r2d_skeleton_editor.deadline_ms, R2dSkeletonEditorCfg, .key = key);
    for (unsigned int at = 0u; (at < most) && (due != 0ULL); at += 1u)
    {
        (void)stepped_at(key, due);
        due = EMBED_CALL(r2d_skeleton_editor.deadline_ms, R2dSkeletonEditorCfg, .key = key);
    }
    return due == 0ULL;
}

// Simulate and Deterministic of a physics constraint, as Spine gives them. A bone falls in the viewport until the
// physics is still. Reset lets it fall again. Deterministic shows the physics of a play from the frame 0
static void simulate_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    static const char s_swing[] = "skeleton swing\n"
                                  "x -8\n"
                                  "y -8\n"
                                  "size 48 64\n"
                                  "fps 10\n"
                                  "bone root\n"
                                  "bone root.arm length 20\n"
                                  "physics sway bone root.arm y 1 gravity 10 damping 0.8\n"
                                  "animation fall\n"
                                  "time 0\n"
                                  "root.translate(px 0 0)\n"
                                  "time 1\n"
                                  "root.translate(px 0 0)\n"
                                  "end\n";
    file_written("skel/swing.skeleton", s_swing);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/swing.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/swing.skeleton", s_swing, 1ULL);
    (void)editor_stepped(key, "skel/swing.skeleton");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_CONSTRAINT, "sway"));
    drawn(raster, work, frame, palette);
    cli_check((shown_read().constraint.row[constraint_row("Simulate")].lit == 1u) &&
                  (shown_read().constraint.row[constraint_row("Deterministic")].lit == 0u),
              "a physics constraint has Simulate on and Deterministic off");
    const float rest = bone_down(0u);
    cli_check(steps_ended(key, 4000u) && ((bone_down(1u) - rest) > 9.9f) && ((bone_down(1u) - rest) < 10.1f),
              "the bone falls in setup mode until the physics is still");
    cli_check((constraint_pressed(work, frame, "Reset", 0u) == (int)WORK_TAKEN) && (bone_down(1u) == rest) &&
                  steps_ended(key, 4000u) && ((bone_down(1u) - rest) > 9.9f),
              "Reset brings the bone to rest, and it falls again");
    (void)constraint_pressed(work, frame, "Simulate", 0u);
    cli_check((bone_down(1u) == rest) && steps_ended(key, 1u), "setup mode with no Simulate shows no physics");

    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_ANIMATION, "fall"));
    float places[2][10];
    for (unsigned int stepped = 0u; stepped < 2u; stepped += 1u)
    {
        // the first way takes the frames of the bake, and the second one the poses of the text
        for (unsigned int at = 0u; at < 10u; at += 1u)
        {
            EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = stepped ? (9u - at) : at);
            places[stepped][stepped ? (9u - at) : at] = bone_down(1u);
        }
        EMBED_CALL(r2d_skeleton_playback.checked, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PLAYBACK_STEPPED);
    }
    int same = 1;
    for (unsigned int at = 0u; at < 10u; at += 1u)
    {
        const float off = places[0][at] - places[1][at];
        same = same && (off < 0.001f) && (off > -0.001f);
    }
    cli_check(same && (places[0][9] > (rest + 5.0f)), "each frame has one physics from the frame 0, in each order");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_CONSTRAINT, "sway"));
    drawn(raster, work, frame, palette);
    (void)constraint_pressed(work, frame, "Simulate", 0u);
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
    view_ended(key);
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    static CheckRoom room;
    if (!room_begun(&room, "skeleton_editor_pane_tree"))
    {
        return cli_on_check();
    }
    playback_checked(&room.work, &room.frame);
    tint_checked(&room.work, &room.frame);
    ghosts_checked(&room.work, &room.frame);
    highlight_checked(&room.work, &room.frame);
    metrics_checked(&room.work, &room.frame);
    problems_checked(&room.raster, &room.work, &room.frame, room.palette);
    export_checked(&room.work, &room.frame);
    timeline_checked(&room.raster, &room.work, &room.frame, room.palette);
    audio_pane_checked(&room.raster, &room.work, &room.frame, room.palette);
    simulate_checked(&room.raster, &room.work, &room.frame, room.palette);
    return room_ended(&room);
}
