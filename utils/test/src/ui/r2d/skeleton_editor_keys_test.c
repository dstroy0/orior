// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_keys_test.c: the keys of the skeleton editor for each kind of record. The check opens each skeleton
// of its own in a view and bakes it through the store of the sheets. Then it presses the view as a person does
#include "../../../../../ui/r2d/skeleton/skeleton_size.h"
#include "skeleton_editor_check.h"

// whether the camera of the viewport has the zoom `zoom`, with the place `x`, `y` of the frame at the middle
static int camera_at(float zoom, float x, float y)
{
    const R2dSkeletonCamera camera = shown_read().camera;
    return near(camera.zoom, zoom) && near(camera.x, x) && near(camera.y, y);
}

// 1 where a pixel of `box` has the orange of the rectangle of the Outline pane
static int outline_orange(const Raster *raster, Rect box, const Palette *palette)
{
    int found = 0;
    for (int at = 0; !found && (at < (box.width * box.height)); at += 1)
    {
        found = pixel_at(raster, box.x + (at % box.width), box.y + (at / box.width)) == palette->dot_stopping;
    }
    return found;
}

// 1 where the camera of the Outline pane is at `zoom`, with the place `x`, `y` at its middle
static int outline_at(float zoom, float x, float y)
{
    const R2dSkeletonCamera camera = shown_read().outline.camera;
    return near(camera.zoom, zoom) && near(camera.x, x) && near(camera.y, y);
}

// The Outline view of Spine over the skeleton of camera_checked, a frame of 16 by 16. Its camera is not that of the
// viewport. A click centers the viewport, and the rectangle goes after its time
static void outline_pane_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_OUTLINE);
    const unsigned int first = R2D_SKELETONVIEW_PANE(R2D_SKELETON_PANE_OUTLINE);
    int left = 0;
    int top = 0;
    const int found = part_found(work, frame, first + R2D_SKELETONVIEW_OUTLINE_FRAME, &left, &top);
    cli_check(found && (shown_read().outline.camera.zoom == 0.0f), "the Outline pane opens with the whole frame");
    (void)pressed(work, frame, (int)(first + R2D_SKELETONVIEW_OUTLINE_ACTUAL));
    cli_check(outline_at(1.0f, 8.0f, 8.0f) && (shown_read().camera.zoom == 0.0f),
              "a button of the pane puts its zoom at 100%, and the viewport stays");
    (void)EMBED_CALL(window_work.right_press, WorkCfg, .work = work, .frame = frame,
                     .index = first + R2D_SKELETONVIEW_OUTLINE_FRAME, .x = left + 40, .y = top + 40);
    (void)moved_to(work, frame, left + 44, top + 32, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(outline_at(1.0f, 4.0f, 16.0f) && (shown_read().camera.zoom == 0.0f),
              "a drag with the right button pans the pane alone");
    (void)EMBED_CALL(window_work.wheel, WorkCfg, .work = work, .frame = frame, .x = left + 40, .y = top + 40,
                     .rows = -1);
    cli_check(near(shown_read().outline.camera.zoom, 2.0f) && (shown_read().camera.zoom == 0.0f),
              "the wheel over the pane zooms the pane alone");
    (void)pressed(work, frame, (int)(first + R2D_SKELETONVIEW_OUTLINE_FIT));
    cli_check(shown_read().outline.camera.zoom == 0.0f, "the other button fits the skeleton in the pane");
    toast_gone(EMBED_NULL);
    // the viewport shows less than the pane. The zoom stays, and the left edge of the pane stands outside the frame
    EMBED_CALL(r2d_skeleton_camera.placed, R2dSkeletonEditorCfg, .zoom = 64.0f, .x = 8.0f, .y = 8.0f);
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame,
                     .index = first + R2D_SKELETONVIEW_OUTLINE_FRAME, .x = left, .y = top + 120);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    const R2dSkeletonEditorShown clicked = shown_read();
    cli_check(clicked.outline.shines && near(clicked.camera.zoom, 64.0f) && (clicked.camera.x < 0.0f),
              "a click in the pane centers the viewport there, and the rectangle shows");
    const Rect box = {left, top, 340, 240};
    drawn(raster, work, frame, palette);
    const int orange = outline_orange(raster, box, palette);
    const unsigned long long end = EMBED_CALL(r2d_skeleton_editor.deadline_ms, R2dSkeletonEditorCfg, .key = EMBED_NULL);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .now_ms = end);
    drawn(raster, work, frame, palette);
    cli_check(orange && !shown_read().outline.shines && !outline_orange(raster, box, palette),
              "the orange rectangle goes after a moment");
    (void)pressed(work, frame, (int)(first + R2D_SKELETONVIEW_OUTLINE_GHOSTING));
    const int off = !shown_read().outline.ghosts;
    (void)pressed(work, frame, (int)(first + R2D_SKELETONVIEW_OUTLINE_GHOSTING));
    cli_check(off && shown_read().outline.ghosts, "the check turns the ghosts of the pane off and on");
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_OUTLINE);
    EMBED_CALL(r2d_skeleton_camera.placed, R2dSkeletonEditorCfg, .zoom = 0.0f);
}

// Bone scale at 200 with the pointer at the middle `x`, `y` of the viewport. The sides of the long bone there stand 10
// pixels from its middle line, and 5 at 100. The wheel stops at half of each zoom
static void bone_scale_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette, int x,
                               int y)
{
    EMBED_CALL(r2d_skeleton_camera.placed, R2dSkeletonEditorCfg, .zoom = 64.0f, .x = shown_read().bones[0].x0,
               .y = shown_read().bones[0].y0);
    drawn(raster, work, frame, palette);
    unsigned int changed = 0u;
    static Color s_row[64];
    for (unsigned int at = 0u; at < 64u; at += 1u)
    {
        s_row[at] = pixel_at(raster, x - 32 + (int)at, y - 7);
    }
    EMBED_CALL(r2d_skeleton_size.put, R2dSkeletonSizeCfg, .at = R2D_SKELETON_SIZE_BONE, .value = 200u);
    drawn(raster, work, frame, palette);
    for (unsigned int at = 0u; at < 64u; at += 1u)
    {
        changed += (s_row[at] != pixel_at(raster, x - 32 + (int)at, y - 7)) ? 1u : 0u;
    }
    EMBED_CALL(r2d_skeleton_camera.placed, R2dSkeletonEditorCfg, .zoom = 3.0f, .x = 8.0f, .y = 8.0f);
    (void)EMBED_CALL(window_work.wheel, WorkCfg, .work = work, .frame = frame, .x = x, .y = y, .rows = 1);
    const float lower = shown_read().camera.zoom;
    EMBED_CALL(r2d_skeleton_size.put, R2dSkeletonSizeCfg, .at = R2D_SKELETON_SIZE_BONE, .value = 100u);
    cli_check(changed != 0u, "Bone scale makes the bones larger");
    cli_check(near(lower, 2.5f), "Bone scale moves the zooms of the wheel");
    EMBED_CALL(r2d_skeleton_camera.placed, R2dSkeletonEditorCfg, .zoom = 0.0f);
}

// The background with checkers of white on black, and a gradient of white. Two squares side by side differ, and the
// gradient makes the foot lighter. The text that is no color gives the theme back
static void background_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette, int x,
                               int y)
{
    static const char *const s_texts[R2D_SKELETON_GROUNDS] = {"000000", "ffffff80", "ffffff00"};
    for (unsigned int at = 0u; at < R2D_SKELETON_GROUNDS; at += 1u)
    {
        const unsigned long long length = (at == 0u) ? 6ULL : 8ULL;
        cli_check(
            EMBED_CALL(r2d_skeleton_ground.put, R2dSkeletonGroundCfg, .at = at, .text = s_texts[at], .length = length),
            "the background takes a color");
    }
    drawn(raster, work, frame, palette);
    unsigned int black = 0u;
    unsigned int light = 0u;
    for (int at = 0; at < 62; at += 1)
    {
        const Color color = pixel_at(raster, x + 200 + at, y - 200) & 0xffffffu;
        black += (color == 0u) ? 1u : 0u;
        light += (color == 0x808080u) ? 1u : 0u;
    }
    cli_check((black == 31u) && (light == 31u), "the checkers are squares of 31 pixels at the size 50");
    (void)EMBED_CALL(r2d_skeleton_ground.put, R2dSkeletonGroundCfg, .at = R2D_SKELETON_GROUND_CHECKERS,
                     .text = "00000000", .length = 8ULL);
    (void)EMBED_CALL(r2d_skeleton_ground.put, R2dSkeletonGroundCfg, .at = R2D_SKELETON_GROUND_GRADIENT,
                     .text = "ffffffff", .length = 8ULL);
    drawn(raster, work, frame, palette);
    cli_check((pixel_at(raster, x + 200, y - 200) & 0xffu) < (pixel_at(raster, x + 200, y + 200) & 0xffu),
              "the gradient grows to the foot");
    cli_check(!EMBED_CALL(r2d_skeleton_ground.put, R2dSkeletonGroundCfg, .at = R2D_SKELETON_GROUND_BACKGROUND,
                          .text = "blue", .length = 4ULL) &&
                  (EMBED_CALL(r2d_skeleton_ground.color, R2dSkeletonGroundCfg, .at = R2D_SKELETON_GROUND_BACKGROUND,
                              .first = 5u) == 5u),
              "a text that is no color gives the color of the theme back");
    ground_cleared();
}

// The drags of Spine that pan and zoom, from the middle `x`, `y` of the viewport. They are those of the left button
// with J and with U, and that of the right button with Ctrl. A release of the key and a blur each end its hold
static void camera_drags_checked(Work *work, const WindowFrame *frame, int x, int y)
{
    cli_check(EMBED_CALL(r2d_skeleton_sheet.setting, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_MOMENTUM),
              "Pan momentum starts on");
    setting_put(R2D_SKELETON_SETTING_MOMENTUM, 0);
    EMBED_CALL(r2d_skeleton_camera.placed, R2dSkeletonEditorCfg, .zoom = 8.0f, .x = 8.0f, .y = 8.0f);
    r2d_skeletonview_camera_given(KEY_PRESSED_INPUT("J", 0u, 0u));
    (void)key_pressed(work, frame, R2D_SKELETONVIEW_VIEWPORT, x, y, 0u, 1u);
    (void)moved_to(work, frame, x + 16, y - 8, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    r2d_skeletonview_camera_given(KEY_RELEASED_INPUT("J", 0u));
    cli_check(camera_at(8.0f, 6.0f, 9.0f), "a drag with J down pans the viewport");
    // Pan momentum: the pan of 4 units in 20 milliseconds goes on after its release
    const unsigned long long begun = clock_milliseconds() + 1000ULL;
    setting_put(R2D_SKELETON_SETTING_MOMENTUM, 1);
    for (unsigned int move = 0u; move < 3u; move += 1u)
    {
        // a move is a small whole number, which a float holds
        EMBED_CALL(r2d_skeleton_camera.placed, R2dSkeletonEditorCfg, .zoom = 8.0f, .x = 6.0f - (2.0f * (float)move),
                   .y = 9.0f, .now_ms = begun + (10ULL * move));
    }
    EMBED_CALL(r2d_skeleton_camera.released, R2dSkeletonEditorCfg, .now_ms = begun + 20ULL);
    const unsigned long long due = EMBED_CALL(r2d_skeleton_editor.deadline_ms, R2dSkeletonEditorCfg, .key = EMBED_NULL);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = shown_read().key,
                     .path = "skel/lens.skeleton", .now_ms = begun + 500ULL);
    cli_check((due > begun) && (due < (begun + 100ULL)) && (shown_read().camera.x < 1.0f) &&
                  near(shown_read().camera.y, 9.0f),
              "with Pan momentum on, a fast pan goes on after its release");
    setting_put(R2D_SKELETON_SETTING_MOMENTUM, 0);
    EMBED_CALL(r2d_skeleton_camera.placed, R2dSkeletonEditorCfg, .zoom = 8.0f, .x = 8.0f, .y = 8.0f);
    r2d_skeletonview_camera_given(KEY_PRESSED_INPUT("U", 0u, 0u));
    (void)key_pressed(work, frame, R2D_SKELETONVIEW_VIEWPORT, x + 32, y, 0u, 1u);
    (void)moved_to(work, frame, x + 32, y - 100, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    // the press is 4 units right of the middle at the zoom 8, and 2 units at the zoom 16
    cli_check(camera_at(16.0f, 10.0f, 8.0f), "a drag up with U down doubles the zoom round the press");
    r2d_skeletonview_camera_given(&(Input){.type = INPUT_BLUR});
    EMBED_CALL(r2d_skeleton_camera.placed, R2dSkeletonEditorCfg, .zoom = 8.0f, .x = 8.0f, .y = 8.0f);
    (void)key_pressed(work, frame, R2D_SKELETONVIEW_VIEWPORT, x + 32, y, 0u, 1u);
    (void)moved_to(work, frame, x + 32, y - 100, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(camera_at(8.0f, 8.0f, 8.0f), "the end of the focus ends the hold of the key");
    const unsigned int tool = shown_read().tool;
    (void)EMBED_CALL(window_work.right_press, WorkCfg, .work = work, .frame = frame, .index = R2D_SKELETONVIEW_VIEWPORT,
                     .x = x, .y = y, .mods = MOD_CONTROL);
    (void)moved_to(work, frame, x, y + 100, MOD_CONTROL);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(camera_at(4.0f, 8.0f, 8.0f) && (shown_read().tool == tool),
              "a drag down with the right button and Ctrl halves the zoom, and picks no tool");
    EMBED_CALL(r2d_skeleton_camera.placed, R2dSkeletonEditorCfg, .zoom = 0.0f);
}

// The zoom, the pan and the rulers of Spine. The wheel zooms round the pointer, a drag with the right button pans, and
// a click of it picks the tool before. The slider zooms round the middle, and F frames the selection
static void camera_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    static const char s_lens[] = "skeleton lens\n"
                                 "x -8\n"
                                 "y -8\n"
                                 "size 16 16\n"
                                 "fps 2\n"
                                 "bone root length 4\n";
    file_written("skel/lens.skeleton", s_lens);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/lens.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/lens.skeleton", s_lens, 1ULL);
    (void)editor_stepped(key, "skel/lens.skeleton");
    EMBED_CALL(r2d_skeleton_editor.picked, R2dSkeletonEditorCfg, .tool = REDDO2D_TOOL_ROTATE,
               .axes = REDDO2D_AXES_PARENT);
    EMBED_CALL(r2d_skeleton_editor.picked, R2dSkeletonEditorCfg, .tool = REDDO2D_TOOL_TRANSLATE,
               .axes = REDDO2D_AXES_PARENT);
    const R2dSkeletonCamera begun = shown_read().camera;
    cli_check((begun.zoom == 0.0f) && near(begun.left, -8.0f) && near(begun.top, -8.0f) && !begun.rulers,
              "a skeleton opens with its whole frame in the viewport and no rulers");
    const Rect box = arm_box(frame);
    const int middle_x = arm_pixel(box, 0.0f);
    const int middle_y = arm_row(box, 0.0f);
    // the pointer 40 pixels right of the middle is on the place 13 of the frame, at the zooms 8 and 10 alike
    (void)EMBED_CALL(window_work.wheel, WorkCfg, .work = work, .frame = frame, .x = middle_x + 40, .y = middle_y,
                     .rows = -1);
    cli_check(camera_at(10.0f, 9.0f, 8.0f), "the wheel up zooms in, and the place under the pointer stays");
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .index = R2D_SKELETONVIEW_VIEWPORT,
                     .x = middle_x + 10, .y = middle_y);
    (void)moved_to(work, frame, middle_x + 30, middle_y, 0u);
    cli_check(view_holds(key, "bone root length 4 x 2 y 0\n"), "a drag counts in the zoom of the viewport");
    arm_undone(work, frame, key);
    (void)EMBED_CALL(window_work.wheel, WorkCfg, .work = work, .frame = frame, .x = middle_x + 40, .y = middle_y,
                     .rows = 1);
    cli_check(camera_at(8.0f, 8.0f, 8.0f), "the wheel down zooms out the same way");
    setting_put(R2D_SKELETON_SETTING_ZOOM, 0);
    (void)EMBED_CALL(window_work.wheel, WorkCfg, .work = work, .frame = frame, .x = middle_x + 40, .y = middle_y,
                     .rows = -1);
    const int centered = camera_at(10.0f, 8.0f, 8.0f);
    (void)EMBED_CALL(window_work.wheel, WorkCfg, .work = work, .frame = frame, .x = middle_x + 40, .y = middle_y,
                     .rows = 1);
    setting_put(R2D_SKELETON_SETTING_ZOOM, 1);
    cli_check(centered && camera_at(8.0f, 8.0f, 8.0f), "with Zoom to mouse off, the wheel zooms round the middle");
    setting_put(R2D_SKELETON_SETTING_MIDDLE, 1);
    (void)EMBED_CALL(window_work.middle_press, WorkCfg, .work = work, .frame = frame,
                     .index = R2D_SKELETONVIEW_VIEWPORT, .x = middle_x, .y = middle_y);
    (void)moved_to(work, frame, middle_x + 16, middle_y - 8, 0u);
    const int panned = camera_at(8.0f, 6.0f, 9.0f) && !shown_read().bone_boxing;
    (void)moved_to(work, frame, middle_x, middle_y, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    setting_put(R2D_SKELETON_SETTING_MIDDLE, 0);
    cli_check(panned && camera_at(8.0f, 8.0f, 8.0f), "with Middle mouse pans on, the middle button pans");
    (void)EMBED_CALL(window_work.right_press, WorkCfg, .work = work, .frame = frame, .index = R2D_SKELETONVIEW_VIEWPORT,
                     .x = middle_x, .y = middle_y);
    (void)moved_to(work, frame, middle_x + 16, middle_y - 8, 0u);
    cli_check(camera_at(8.0f, 6.0f, 9.0f), "a drag with the right button pans");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(shown_read().tool == REDDO2D_TOOL_TRANSLATE, "a pan picks no tool");
    (void)EMBED_CALL(window_work.right_press, WorkCfg, .work = work, .frame = frame, .index = R2D_SKELETONVIEW_VIEWPORT,
                     .x = middle_x, .y = middle_y);
    (void)moved_to(work, frame, middle_x + 2, middle_y, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check((shown_read().tool == REDDO2D_TOOL_ROTATE) && camera_at(8.0f, 6.0f, 9.0f),
              "a click of the right button picks the tool before and pans nothing");
    int x = 0;
    int y = 0;
    const unsigned int slider = R2D_SKELETONVIEW_CAMERA + R2D_SKELETONVIEW_CAMERA_SLIDER;
    const int slides = part_found(work, frame, slider, &x, &y);
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .index = slider, .x = x, .y = y);
    cli_check(slides && camera_at(64.0f, 6.0f, 9.0f), "the top of the slider is the largest zoom, round the middle");
    (void)moved_to(work, frame, x, y + 400, 0u);
    cli_check(camera_at(0.125f, 6.0f, 9.0f), "the foot of the slider is the smallest zoom");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    // the bone is 4 long from the middle of the frame, and the largest zoom of a frame of the selection is 16
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "root"));
    (void)editor_stepped(key, "skel/lens.skeleton");
    cli_check((key_typed(work, frame, "F") == (int)WORK_TAKEN) && camera_at(16.0f, 10.0f, 8.0f),
              "F puts the selected bone in the middle of the viewport");
    (void)key_typed(work, frame, "Escape");
    (void)editor_stepped(key, "skel/lens.skeleton");
    (void)key_typed(work, frame, "F");
    cli_check(shown_read().camera.zoom == 0.0f, "F with no selection shows the whole frame");
    (void)pressed(work, frame, (int)(R2D_SKELETONVIEW_CAMERA + R2D_SKELETONVIEW_CAMERA_RULER));
    const Rect scene = panel_body(frame, R2D_PANEL_SCENE);
    EMBED_CALL(window_work.pointed, WorkCfg, .work = work, .frame = frame, .x = middle_x + 21, .y = middle_y);
    drawn(raster, work, frame, palette);
    const unsigned int over =
        EMBED_CALL(window_work.hit, WorkCfg, .work_read = work, .frame = frame, .x = middle_x, .y = scene.y + 2);
    cli_check(shown_read().camera.rulers && (over != R2D_SKELETONVIEW_VIEWPORT),
              "the button above the slider shows the rulers, and a ruler is no part of the viewport");
    cli_check((pixel_at(raster, middle_x + 21, scene.y + 1) == palette->dot_failed) &&
                  (pixel_at(raster, scene.x + 1, middle_y) == palette->dot_failed),
              "a red line on each ruler shows the place of the pointer");
    EMBED_CALL(window_work.pointed, WorkCfg, .work = work, .frame = frame, .x = -1, .y = -1);
    drawn(raster, work, frame, palette);
    cli_check(pixel_at(raster, middle_x + 21, scene.y + 1) != palette->dot_failed,
              "the red line goes with the pointer off the viewport");
    (void)pressed(work, frame, (int)(R2D_SKELETONVIEW_CAMERA + R2D_SKELETONVIEW_CAMERA_RULER));
    cli_check(!shown_read().camera.rulers, "a second press takes the rulers away");
    (void)key_typed(work, frame, "Mod+F");
    cli_check(camera_at(1.0f, 8.0f, 8.0f), "Ctrl+F puts the zoom at 100% round the middle");
    (void)key_typed(work, frame, "Mod+Shift+F");
    cli_check(shown_read().camera.zoom == 0.0f, "Ctrl+Shift+F fits the skeleton in the viewport");
    outline_pane_checked(raster, work, frame, palette);
    camera_drags_checked(work, frame, middle_x, middle_y);
    bone_scale_checked(raster, work, frame, palette, middle_x, middle_y);
    background_checked(raster, work, frame, palette, middle_x, middle_y);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// Inherit of the bone `turn` in animate mode, at the frame 0 of the animation `wave`. A press on a check waits for a
// key, and its key button, K and Auto Key each write one
static void bone_inherit_checked(Work *work, const WindowFrame *frame, const char *key)
{
    const unsigned int first = R2D_SKELETONVIEW_BONE_KEYS;
    const unsigned int keying = first + R2D_SKELETONVIEW_BONE_KEYING;
    int x = 0;
    int y = 0;
    cli_check(part_found(work, frame, keying, &x, &y) &&
                  (shown_read().bone.inherit_state == R2D_SKELETON_EDITOR_KEY_NONE),
              "in animate mode Inherit has its key button, with no key");
    cli_check((pressed(work, frame, first + R2D_SKELETON_BONE_SCALE) == (int)WORK_TAKEN) &&
                  (shown_read().bone.on == 0x15u) &&
                  (shown_read().bone.inherit_state == R2D_SKELETON_EDITOR_KEY_CHANGED) &&
                  view_holds(key, "root.rotate(deg 0)\nend\n"),
              "a press on Scale is a change that no key holds");
    cli_check((pressed(work, frame, keying) == (int)WORK_EDITED) &&
                  view_holds(key, "root.rotate(deg 0)\nroot.turn.inherit(noScale)\nend\n") &&
                  view_holds(key, "bone root.turn x 2 y 6\n") &&
                  (shown_read().bone.inherit_state == R2D_SKELETON_EDITOR_KEY_KEYED) && (shown_read().bone.on == 0x15u),
              "the key button writes the key, and the setup pose stays");
    (void)pressed(work, frame, first + R2D_SKELETON_BONE_ROTATION);
    cli_check((shown_read().bone.inherit_state == R2D_SKELETON_EDITOR_KEY_CHANGED) &&
                  EMBED_CALL(r2d_skeleton_key.changes, R2dSkeletonEditorCfg, .key = EMBED_NULL) &&
                  view_holds(key, "root.rotate(deg 0)\nroot.turn.inherit(onlyTranslation)\nend\n"),
              "K puts the next change into the same key");
    arm_undone(work, frame, key);
    (void)editor_stepped(key, "skel/knob.skeleton");
    cli_check(view_holds(key, "root.turn.inherit(noScale)\n") && (shown_read().bone.on == 0x15u) &&
                  (shown_read().bone.inherit_state == R2D_SKELETON_EDITOR_KEY_KEYED),
              "after an undo the checks follow the key of the text");
    EMBED_CALL(r2d_skeleton_key.automatic, R2dSkeletonEditorCfg, .key = EMBED_NULL);
    cli_check((pressed(work, frame, first + R2D_SKELETON_BONE_SCALE) == (int)WORK_EDITED) &&
                  view_holds(key, "root.turn.inherit(normal)\n"),
              "with Auto Key the press writes the key");
    EMBED_CALL(r2d_skeleton_key.automatic, R2dSkeletonEditorCfg, .key = EMBED_NULL);
    (void)pressed(work, frame, first + R2D_SKELETON_BONE_SCALE);
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    cli_check((shown_read().bone.on == 0x17u) && (shown_read().bone.inherit_state == R2D_SKELETON_EDITOR_KEY_OFF) &&
                  !part_found(work, frame, keying, &x, &y),
              "setup mode loses the change, shows the setup pose and has no key button");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_ANIMATE);
}

// Separate of the bone `turn` in animate mode, at the frame 0 of the animation `wave`. The key button of Translate
// writes a key of both, and Separate splits it and joins it again
static void bone_separate_checked(Work *work, const WindowFrame *frame, const char *key)
{
    const unsigned int check = R2D_SKELETONVIEW_BONE_KEYS + R2D_SKELETONVIEW_BONE_SEPARATE;
    const unsigned int button = R2D_SKELETONVIEW_KEYING + REDDO2D_TOOL_TRANSLATE;
    // the fields of a number go by tool, X before Y, after the one field of Rotate
    const unsigned int across = R2D_SKELETONVIEW_VALUES + 1u;
    const unsigned int bit = 1u << REDDO2D_TOOL_TRANSLATE;
    cli_check(shown_read().bone.separating && (shown_read().bone.separate == 0u) &&
                  (pressed(work, frame, check) == (int)WORK_TAKEN) && (shown_read().bone.separate == bit),
              "Separate goes on for a bone with no key, and the text stays");
    cli_check((pressed(work, frame, button) == (int)WORK_EDITED) &&
                  view_holds(key, "root.turn.translatex(px 0)\nroot.turn.translatey(px 0)\nend\n") &&
                  (shown_read().key_states[REDDO2D_TOOL_TRANSLATE] == R2D_SKELETON_EDITOR_KEY_KEYED),
              "the key button then writes a key of X and a key of Y");
    (void)pressed(work, frame, across);
    (void)field_typed(work, frame, "5");
    (void)key_typed(work, frame, "Enter");
    cli_check(EMBED_CALL(r2d_skeleton_key.changes, R2dSkeletonEditorCfg, .key = EMBED_NULL) &&
                  view_holds(key, "root.turn.translatex(px 3)\nroot.turn.translatey(px 0)\nend\n"),
              "K after a change of X writes the key of X");
    cli_check((pressed(work, frame, check) == (int)WORK_EDITED) &&
                  view_holds(key, "root.turn.translate(px 3 0)\nend\n") && (shown_read().bone.separate == 0u),
              "Separate off joins the two keys");
    arm_undone(work, frame, key);
    (void)editor_stepped(key, "skel/knob.skeleton");
    cli_check(view_holds(key, "root.turn.translatex(px 3)\nroot.turn.translatey(px 0)\nend\n") &&
                  (shown_read().bone.separate == bit),
              "one undo splits the key again, and the check follows the text");
    // the button in the row of the bone, with a change of X
    const unsigned int row = tree_row_found(REDDO2D_TREE_BONE, "turn");
    const unsigned int still = shown_read().tree[row].key_state;
    (void)pressed(work, frame, across);
    (void)field_typed(work, frame, "+2");
    (void)key_typed(work, frame, "Enter");
    cli_check((still == R2D_SKELETON_EDITOR_KEY_OFF) &&
                  (shown_read().tree[row].key_state == R2D_SKELETON_EDITOR_KEY_CHANGED) &&
                  (pressed(work, frame, R2D_SKELETONVIEW_ROW_BUTTONS + row) == (int)WORK_EDITED) &&
                  view_holds(key, "root.turn.translatex(px 5)\nroot.turn.translatey(px 0)\nend\n") &&
                  (shown_read().tree[row].key_state == R2D_SKELETON_EDITOR_KEY_OFF),
              "a bone with a change has a key button in the tree, and a press keys the change");
}

// The properties of the bones in the Inspector. The bone `reach` is of an IK constraint, and thus has a lock on its
// Inherit. A change goes to each selected bone as one step of undo
static void bone_keys_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    static const char s_knob[] = "skeleton knob\n"
                                 "x -8\n"
                                 "y -8\n"
                                 "size 16 16\n"
                                 "fps 2\n"
                                 "bone root x -6 y -6 length 4\n"
                                 "bone root.turn x 2 y 6 length 3\n"
                                 "bone root.reach x 8 y 2 length 2\n"
                                 "bone root.goal x 8 y 8\n"
                                 "ik grab target root.goal bones root.reach\n"
                                 "animation wave\n"
                                 "time 0\n"
                                 "root.rotate(deg 0)\n"
                                 "end\n";
    const unsigned int first = R2D_SKELETONVIEW_BONE_KEYS;
    file_written("skel/knob.skeleton", s_knob);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/knob.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/knob.skeleton", s_knob, 1ULL);
    (void)editor_stepped(key, "skel/knob.skeleton");
    int x = 0;
    int y = 0;
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_ANIMATION, "wave"));
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    cli_check(!shown_read().bone.offered && !part_found(work, frame, first, &x, &y),
              "the row of an animation shows no properties of a bone");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "turn"));
    (void)editor_stepped(key, "skel/knob.skeleton");
    int every = 1;
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_BONE_KEYING; at += 1u)
    {
        every = every && part_found(work, frame, first + at, &x, &y);
    }
    const R2dSkeletonBoneShown begun = shown_read().bone;
    cli_check(every && begun.offered, "the row of a bone shows each property of the bone");
    cli_check(
        (begun.on == 0x17u) && (begun.locked == (1u << R2D_SKELETON_BONE_REFLECTION)) && !begun.length_locked &&
            EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = begun.length, .other = "3", .cap = R2D_SKELETON_FIELD_BYTES),
        "a bone shows the defaults of Spine and its length, and Reflection is locked");
    drawn(raster, work, frame, palette);
    cli_check((pressed(work, frame, first + R2D_SKELETON_BONE_REFLECTION) == (int)WORK_TAKEN) &&
                  view_holds(key, "bone root.turn x 2 y 6 length 3\n"),
              "a press on a locked property changes nothing");
    cli_check((pressed(work, frame, first + R2D_SKELETON_BONE_SCALE) == (int)WORK_EDITED) &&
                  view_holds(key, "bone root.turn x 2 y 6 length 3 inherit noScale\n") &&
                  (shown_read().bone.on == 0x15u) && (shown_read().bone.locked == 0u),
              "Scale off keeps the reflection, and opens Reflection");
    cli_check((pressed(work, frame, first + R2D_SKELETON_BONE_REFLECTION) == (int)WORK_EDITED) &&
                  view_holds(key, "bone root.turn x 2 y 6 length 3 inherit noScaleOrReflection\n"),
              "Reflection off gives its own word");
    cli_check((pressed(work, frame, first + R2D_SKELETON_BONE_SCALE) == (int)WORK_EDITED) &&
                  view_holds(key, "bone root.turn x 2 y 6 length 3\n"),
              "a bone that inherits each part has no key");
    // the first bone, the bone of the constraint, and the bone of the row
    rows_picked(work, frame, REDDO2D_TREE_BONE, "turn", "reach");
    (void)editor_stepped(key, "skel/knob.skeleton");
    (void)pressed(work, frame, first + R2D_SKELETON_BONE_NAME);
    cli_check(
        view_holds(key, "bone root.turn x 2 y 6 length 3 name true\nbone root.reach x 8 y 2 length 2 name true\n"),
        "Name goes to each selected bone");
    unsigned int tags = shown_read().tag_count;
    (void)editor_stepped(key, "skel/knob.skeleton");
    tags = shown_read().tag_count;
    cli_check(tags == 2u, "a bone with Name on has its tag while the names of the bones are off");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, "bone root.turn x 2 y 6 length 3\nbone root.reach x 8 y 2 length 2\n"),
              "one undo takes the property back from each bone");
    rows_picked(work, frame, REDDO2D_TREE_BONE, "reach", "turn");
    (void)editor_stepped(key, "skel/knob.skeleton");
    const unsigned int length = first + R2D_SKELETONVIEW_BONE_LENGTH;
    (void)pressed(work, frame, length);
    (void)field_typed(work, frame, "+1.5");
    cli_check((key_typed(work, frame, "Enter") == (int)WORK_EDITED) &&
                  view_holds(key, "bone root.turn x 2 y 6 length 4.5\nbone root.reach x 8 y 2 length 3.5\n"),
              "an amount typed into Length adds to the length of each selected bone");
    (void)pressed(work, frame, length);
    (void)field_typed(work, frame, "(v-1.5)*2");
    cli_check((key_typed(work, frame, "Enter") == (int)WORK_EDITED) &&
                  view_holds(key, "bone root.turn x 2 y 6 length 6\nbone root.reach x 8 y 2 length 4\n"),
              "math in Length works on the length of each selected bone");
    arm_undone(work, frame, key);
    (void)pressed(work, frame, length);
    cli_check((key_typed(work, frame, "Up") == (int)WORK_EDITED) &&
                  view_holds(key, "bone root.turn x 2 y 6 length 5.5\nbone root.reach x 8 y 2 length 4.5\n"),
              "the key up adds one to each length");
    (void)key_typed(work, frame, "Escape");
    (void)pressed(work, frame, length);
    (void)field_typed(work, frame, "0");
    (void)key_typed(work, frame, "Enter");
    cli_check(view_holds(key, "bone root.turn x 2 y 6\nbone root.reach x 8 y 2\n"), "a length of 0 has no key");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "reach"));
    (void)editor_stepped(key, "skel/knob.skeleton");
    cli_check((shown_read().bone.locked == 7u) &&
                  (pressed(work, frame, first + R2D_SKELETON_BONE_ROTATION) == (int)WORK_TAKEN) &&
                  view_holds(key, "bone root.reach x 8 y 2\n"),
              "Inherit is locked for a bone of an IK constraint");
    // Select of the root, whose line is from -6 to -2 at the height -6
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "root"));
    (void)editor_stepped(key, "skel/knob.skeleton");
    (void)pressed(work, frame, first + R2D_SKELETON_BONE_SELECT);
    cli_check(view_holds(key, "bone root x -6 y -6 length 4 select false\n"), "Select off has its key");
    EMBED_CALL(r2d_skeleton_bones.cleared, R2dSkeletonEditorCfg, .key = EMBED_NULL);
    (void)arm_pressed(work, frame, -4.0f, -6.0f, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(arm_picks() == 0ULL, "with Select off, a press in the viewport passes over the bone");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "root"));
    (void)editor_stepped(key, "skel/knob.skeleton");
    cli_check(arm_picks() == 1ULL, "with Select off, the tree still selects the bone");
    (void)pressed(work, frame, first + R2D_SKELETON_BONE_SELECT);
    cli_check(view_holds(key, "bone root x -6 y -6 length 4\n"), "Select on takes its key out");
    // the icon, with its pane
    const unsigned int pane = R2D_SKELETONVIEW_BONE_PANE;
    cli_check(!part_found(work, frame, pane + 1u, &x, &y), "no pane shows before its button");
    (void)pressed(work, frame, first + R2D_SKELETONVIEW_BONE_ICON);
    cli_check(part_found(work, frame, pane + 1u, &x, &y) &&
                  part_found(work, frame, pane + R2D_SKELETONVIEW_BONE_ICONS, &x, &y),
              "the button of Icon opens the icons");
    drawn(raster, work, frame, palette);
    cli_check((pressed(work, frame, pane + 2u) == (int)WORK_EDITED) &&
                  view_holds(key, "bone root x -6 y -6 length 4 icon circle\n") &&
                  !part_found(work, frame, pane + 1u, &x, &y),
              "a press on an icon gives it to the bone and closes the pane");
    (void)pressed(work, frame, first + R2D_SKELETONVIEW_BONE_ICON);
    (void)pressed(work, frame, pane + 1u);
    cli_check(view_holds(key, "bone root x -6 y -6 length 4\n"), "the shape of a bone has no key");
    // the color, with its picker
    (void)pressed(work, frame, first + R2D_SKELETONVIEW_BONE_COLOR);
    drawn(raster, work, frame, palette);
    (void)pressed(work, frame, pane + R2D_SKELETONVIEW_BONE_PANE_FIELD);
    (void)field_typed(work, frame, "00f");
    cli_check((key_typed(work, frame, "Enter") == (int)WORK_TAKEN) && view_holds(key, "bone root x -6 y -6 length 4\n"),
              "a color of three digits changes nothing");
    (void)pressed(work, frame, pane + R2D_SKELETONVIEW_BONE_PANE_FIELD);
    (void)field_typed(work, frame, "00ff00");
    cli_check((key_typed(work, frame, "Enter") == (int)WORK_EDITED) &&
                  view_holds(key, "bone root x -6 y -6 length 4 color 00ff00ff\n") &&
                  near(shown_read().picker.hue, 1.0f / 3.0f) && near(shown_read().picker.saturation, 1.0f) &&
                  near(shown_read().picker.value, 1.0f),
              "a typed color goes to the bone, and the picker follows it");
    // the corner at the lower left of the square is black, and the hue of the bar stays
    int left = 0;
    int top = 0;
    (void)part_found(work, frame, pane + R2D_SKELETONVIEW_BONE_PANE_SQUARE, &left, &top);
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame,
                     .index = pane + R2D_SKELETONVIEW_BONE_PANE_SQUARE, .x = left, .y = top + 40);
    (void)moved_to(work, frame, left, top + 400, 0u);
    cli_check(view_holds(key, "bone root x -6 y -6 length 4 color 000000ff\n") &&
                  near(shown_read().picker.hue, 1.0f / 3.0f),
              "a drag past the foot of the square stops at black, and the hue stays");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)moved_to(work, frame, left + 40, top, 0u);
    cli_check(view_holds(key, "color 000000ff\n"), "after the release a move changes nothing");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, "bone root x -6 y -6 length 4 color 00ff00ff\n"), "one undo takes the whole drag back");
    // the tree and the looks follow the undo at the next bake
    static const char s_green[] = "skeleton knob\n"
                                  "x -8\n"
                                  "y -8\n"
                                  "size 16 16\n"
                                  "fps 2\n"
                                  "bone root x -6 y -6 length 4 color 00ff00ff\n"
                                  "bone root.turn x 2 y 6\n"
                                  "bone root.reach x 8 y 2\n"
                                  "bone root.goal x 8 y 8\n"
                                  "ik grab target root.goal bones root.reach\n"
                                  "animation wave\n"
                                  "time 0\n"
                                  "root.rotate(deg 0)\n"
                                  "end\n";
    baked("skel/knob.skeleton", s_green, 2ULL);
    (void)editor_stepped(key, "skel/knob.skeleton");
    EMBED_CALL(r2d_skeleton_bones.cleared, R2dSkeletonEditorCfg, .key = EMBED_NULL);
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "turn"));
    (void)editor_stepped(key, "skel/knob.skeleton");
    drawn(raster, work, frame, palette);
    const Rect box = arm_box(frame);
    cli_check(!part_found(work, frame, pane + 1u, &x, &y) &&
                  (pixel_at(raster, arm_pixel(box, -4.0f), arm_row(box, -6.0f)) == 0xff00ff00u),
              "a press off the pane closes it, and the bone draws in its color");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_ANIMATE);
    const R2dSkeletonBoneShown animated = shown_read().bone;
    (void)pressed(work, frame, length);
    cli_check(animated.offered && (animated.locked == (1u << R2D_SKELETON_BONE_REFLECTION)) && animated.length_locked &&
                  !shown_read().field_open,
              "animate mode locks Length and keeps Inherit open");
    bone_inherit_checked(work, frame, key);
    bone_separate_checked(work, frame, key);
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
}

// The color of a `slot` in animate mode: a change that the viewport shows, its key, and Separate of the color and the
// alpha. The `slot` has white as its color at the start
static void slot_color_keys_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette,
                                    const char *key)
{
    const unsigned int first = R2D_SKELETONVIEW_SLOT_KEYS;
    const unsigned int pane = R2D_SKELETONVIEW_BONE_PANE;
    int x = 0;
    int y = 0;
    const R2dSkeletonSlotShown begun = shown_read().slot;
    cli_check(begun.offered && begun.animates && begun.locked && !begun.separate && (begun.color == 0xffffffffu) &&
                  (begun.states[R2D_SKELETON_SLOT_COLOR] == R2D_SKELETON_EDITOR_KEY_NONE) &&
                  part_found(work, frame, first + R2D_SKELETONVIEW_SLOT_SEPARATE, &x, &y) &&
                  part_found(work, frame, first + R2D_SKELETONVIEW_SLOT_KEYING, &x, &y),
              "animate mode shows Alpha of Separate and one key button, and locks Tint Black and Blending");
    (void)pressed(work, frame, first + R2D_SKELETONVIEW_SLOT_TINT);
    (void)pressed(work, frame, first + R2D_SKELETONVIEW_SLOT_BLEND);
    cli_check(!part_found(work, frame, pane + 1u, &x, &y) && !shown_read().slot.tinted,
              "a press on a locked property of a slot changes nothing");
    (void)pressed(work, frame, first + R2D_SKELETONVIEW_SLOT_COLOR);
    (void)pressed(work, frame, pane + R2D_SKELETONVIEW_BONE_PANE_FIELD);
    (void)field_typed(work, frame, "ff0000");
    cli_check((key_typed(work, frame, "Enter") == (int)WORK_TAKEN) && !view_holds(key, "rgba") &&
                  (shown_read().slot.color == 0xff0000ffu) &&
                  (shown_read().slot.states[R2D_SKELETON_SLOT_COLOR] == R2D_SKELETON_EDITOR_KEY_CHANGED),
              "a typed color is a change that no key holds, and six digits keep the alpha");
    (void)key_typed(work, frame, "Escape");
    (void)editor_stepped(key, "skel/latch.skeleton");
    drawn(raster, work, frame, palette);
    const Rect box = arm_box(frame);
    cli_check(pixel_at(raster, arm_pixel(box, 5.0f), arm_row(box, 5.0f)) == 0xffff0000u,
              "the viewport shows the change");
    cli_check((pressed(work, frame, first + R2D_SKELETONVIEW_SLOT_KEYING) == (int)WORK_EDITED) &&
                  view_holds(key, "root.rotate(deg 0)\nroot.hand.rgba(ff0000ff)\nend\n") &&
                  (shown_read().slot.states[R2D_SKELETON_SLOT_COLOR] == R2D_SKELETON_EDITOR_KEY_KEYED),
              "the key button keys the color with its alpha");
    cli_check((pressed(work, frame, first + R2D_SKELETONVIEW_SLOT_SEPARATE) == (int)WORK_EDITED) &&
                  view_holds(key, "root.hand.rgb(ff0000)\nroot.hand.alpha(1)\nend\n") && shown_read().slot.separate &&
                  part_found(work, frame, first + R2D_SKELETONVIEW_SLOT_KEYING_COLOR, &x, &y) &&
                  part_found(work, frame, first + R2D_SKELETONVIEW_SLOT_OPAQUE, &x, &y),
              "Separate splits the key, and each part has a button of its own");
    // the middle of the bar of the alpha
    (void)pressed(work, frame, first + R2D_SKELETONVIEW_SLOT_OPAQUE);
    drawn(raster, work, frame, palette);
    int left = 0;
    int top = 0;
    (void)part_found(work, frame, pane + R2D_SKELETONVIEW_BONE_PANE_ALPHA, &left, &top);
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame,
                     .index = pane + R2D_SKELETONVIEW_BONE_PANE_ALPHA, .x = left, .y = top);
    (void)moved_to(work, frame, left, top + 400, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    const R2dSkeletonSlotShown faded = shown_read().slot;
    cli_check((faded.color == 0xff000000u) &&
                  (faded.states[R2D_SKELETON_SLOT_ALPHA] == R2D_SKELETON_EDITOR_KEY_CHANGED) &&
                  (faded.states[R2D_SKELETON_SLOT_COLOR] == R2D_SKELETON_EDITOR_KEY_KEYED),
              "a drag to the foot of the bar of the alpha changes the alpha alone");
    (void)key_typed(work, frame, "Escape");
    cli_check(EMBED_CALL(r2d_skeleton_key.changes, R2dSkeletonEditorCfg, .key = EMBED_NULL) &&
                  view_holds(key, "root.hand.rgb(ff0000)\nroot.hand.alpha(0)\nend\n"),
              "K keys the alpha alone");
    cli_check((pressed(work, frame, first + R2D_SKELETONVIEW_SLOT_SEPARATE) == (int)WORK_EDITED) &&
                  view_holds(key, "root.rotate(deg 0)\nroot.hand.rgba(ff000000)\nend\n") && !shown_read().slot.separate,
              "Separate off joins the two keys");
    // Auto Key keys each move of a drag, and the whole drag is one step of undo
    EMBED_CALL(r2d_skeleton_key.automatic, R2dSkeletonEditorCfg, .key = EMBED_NULL);
    (void)pressed(work, frame, first + R2D_SKELETONVIEW_SLOT_COLOR);
    (void)part_found(work, frame, pane + R2D_SKELETONVIEW_BONE_PANE_ALPHA, &left, &top);
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame,
                     .index = pane + R2D_SKELETONVIEW_BONE_PANE_ALPHA, .x = left, .y = top + 60);
    (void)moved_to(work, frame, left, top + 30, 0u);
    (void)moved_to(work, frame, left, top - 400, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    EMBED_CALL(r2d_skeleton_key.automatic, R2dSkeletonEditorCfg, .key = EMBED_NULL);
    (void)key_typed(work, frame, "Escape");
    cli_check(view_holds(key, "root.hand.rgba(ff0000ff)\nend\n"), "Auto Key keys the drag of a color");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, "root.hand.rgba(ff000000)\nend\n") && (shown_read().slot.color == 0xff000000u),
              "one undo takes the whole drag back, and the color follows the text");
}

// The properties of a `slot` in the Inspector, as Spine gives them: Color, Tint Black and Blending. Setup mode writes
// them into the statement of the `slot`
static void slot_keys_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    static const char s_latch[] = "skeleton latch\n"
                                  "x -8\n"
                                  "y -8\n"
                                  "size 16 16\n"
                                  "fps 2\n"
                                  "bone root\n"
                                  "slot root.hand attachment square\n"
                                  "skin default\n"
                                  "attachment root.hand.square region\n"
                                  "rect 3 3 4 4 color ffffffff\n"
                                  "end\n"
                                  "end\n"
                                  "animation wave\n"
                                  "time 0\n"
                                  "root.rotate(deg 0)\n"
                                  "end\n";
    const unsigned int first = R2D_SKELETONVIEW_SLOT_KEYS;
    const unsigned int pane = R2D_SKELETONVIEW_BONE_PANE;
    file_written("skel/latch.skeleton", s_latch);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/latch.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/latch.skeleton", s_latch, 1ULL);
    (void)editor_stepped(key, "skel/latch.skeleton");
    int x = 0;
    int y = 0;
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_ANIMATION, "wave"));
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    cli_check(!shown_read().slot.offered && !part_found(work, frame, first + R2D_SKELETONVIEW_SLOT_COLOR, &x, &y),
              "the row of an animation shows no properties of a slot");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_SLOT, "hand"));
    (void)editor_stepped(key, "skel/latch.skeleton");
    const R2dSkeletonSlotShown begun = shown_read().slot;
    cli_check(begun.offered && !shown_read().bone.offered && !begun.locked && !begun.tinted &&
                  (begun.color == 0xffffffffu) && (begun.blend == REDDO2D_BLEND_NORMAL) &&
                  part_found(work, frame, first + R2D_SKELETONVIEW_SLOT_COLOR, &x, &y) &&
                  part_found(work, frame, first + R2D_SKELETONVIEW_SLOT_TINT, &x, &y) &&
                  part_found(work, frame, first + R2D_SKELETONVIEW_SLOT_BLEND, &x, &y) &&
                  !part_found(work, frame, first + R2D_SKELETONVIEW_SLOT_KEYING, &x, &y) &&
                  !part_found(work, frame, first + R2D_SKELETONVIEW_SLOT_DARK, &x, &y),
              "the row of a slot shows Color, Tint Black and Blending, with the defaults of Spine");
    drawn(raster, work, frame, palette);
    (void)pressed(work, frame, first + R2D_SKELETONVIEW_SLOT_COLOR);
    drawn(raster, work, frame, palette);
    (void)pressed(work, frame, pane + R2D_SKELETONVIEW_BONE_PANE_FIELD);
    (void)field_typed(work, frame, "00ff0080");
    cli_check((key_typed(work, frame, "Enter") == (int)WORK_EDITED) &&
                  view_holds(key, "slot root.hand attachment square color 00ff0080\n") &&
                  near(shown_read().picker.hue, 1.0f / 3.0f) && near(shown_read().picker.alpha, 128.0f / 255.0f),
              "eight typed digits give the slot its color and its alpha");
    (void)pressed(work, frame, pane + R2D_SKELETONVIEW_BONE_PANE_FIELD);
    (void)field_typed(work, frame, "ffffffff");
    (void)key_typed(work, frame, "Enter");
    cli_check(view_holds(key, "slot root.hand attachment square\n"), "white with a whole alpha has no key");
    // a press off the pane closes it, and goes on to its own part
    cli_check((pressed(work, frame, first + R2D_SKELETONVIEW_SLOT_TINT) == (int)WORK_EDITED) &&
                  view_holds(key, "slot root.hand attachment square dark 000000\n") && shown_read().slot.tinted &&
                  part_found(work, frame, first + R2D_SKELETONVIEW_SLOT_DARK, &x, &y),
              "Tint Black on gives the slot a black dark color and a second button");
    (void)pressed(work, frame, first + R2D_SKELETONVIEW_SLOT_DARK);
    cli_check(!part_found(work, frame, pane + R2D_SKELETONVIEW_BONE_PANE_ALPHA, &x, &y),
              "the picker of the dark color has no alpha");
    (void)pressed(work, frame, pane + R2D_SKELETONVIEW_BONE_PANE_FIELD);
    (void)field_typed(work, frame, "102030");
    cli_check((key_typed(work, frame, "Enter") == (int)WORK_EDITED) &&
                  view_holds(key, "slot root.hand attachment square dark 102030\n"),
              "a typed color goes to the dark color");
    (void)pressed(work, frame, first + R2D_SKELETONVIEW_SLOT_TINT);
    cli_check(view_holds(key, "slot root.hand attachment square\n") && !shown_read().slot.tinted,
              "Tint Black off takes the dark color out");
    (void)pressed(work, frame, first + R2D_SKELETONVIEW_SLOT_BLEND);
    drawn(raster, work, frame, palette);
    cli_check((pressed(work, frame, pane + 1u + REDDO2D_BLEND_SCREEN) == (int)WORK_EDITED) &&
                  view_holds(key, "slot root.hand attachment square blend screen\n") &&
                  (shown_read().slot.blend == REDDO2D_BLEND_SCREEN) && !part_found(work, frame, pane + 1u, &x, &y),
              "Blending opens the blends, and a press gives one to the slot and closes them");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, "slot root.hand attachment square\n"), "one undo takes the blend back");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_ANIMATE);
    (void)editor_stepped(key, "skel/latch.skeleton");
    slot_color_keys_checked(raster, work, frame, palette, key);
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    cli_check((shown_read().slot.color == 0xffffffffu) && !shown_read().slot.animates,
              "setup mode shows the color of the setup pose");
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// the names of the `count` rows under Draw Order, from the front, as `names` with a blank after each
static int drawn_named(unsigned int count, const char *names)
{
    const R2dSkeletonEditorShown shown = shown_read();
    const unsigned int group = tree_row_found(REDDO2D_TREE_GROUP, "Draw Order");
    char text[CHECK_COPY];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    int drawn = (group + count) < shown.rows;
    for (unsigned int at = 0u; drawn && (at < count); at += 1u)
    {
        drawn = shown.tree[group + 1u + at].kind == REDDO2D_TREE_DRAWN;
        mmgr_line_put(&line, shown.tree[group + 1u + at].name);
        mmgr_line_ch(&line, ' ');
    }
    (void)mmgr_line_finish(&line);
    return drawn && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .other = names, .cap = CHECK_COPY);
}

// a drag of the row of the `slot` `name` under Draw Order to the edge `edge` of the row of `over`, 0 for its top
static void drawn_dragged(Work *work, const WindowFrame *frame, const char *name, const char *over, int edge)
{
    int x = 0;
    int y = 0;
    int height = 0;
    const unsigned int to = R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_DRAWN, over);
    (void)part_found(work, frame, to, &x, &y);
    int part_x = x;
    int part_y = y;
    (void)part_found(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_DRAWN, name), &part_x, &part_y);
    // the row over a row starts one height before it. The drag begins after its delay
    const unsigned int group = R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_GROUP, "Draw Order");
    int first_x = 0;
    int first_y = 0;
    (void)part_found(work, frame, group, &first_x, &first_y);
    (void)part_found(work, frame, group + 1u, &x, &height);
    height -= first_y;
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame,
                     .index = R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_DRAWN, name), .x = part_x,
                     .y = part_y + 2);
    platform_paused(DRAG_WAIT_MS);
    (void)moved_to(work, frame, part_x, y + (edge * height) + 2, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
}

// Draw Order of the tree. The `slot` in front stands first. A drag puts a `slot` between two others, and + and - move
// the `slot` of the selection. Setup mode writes the order of the `slot` statements. Animate mode has a change that no
// key holds, and a key button
static void draw_order_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    static const char s_stack[] = "skeleton stack\n"
                                  "x -8\n"
                                  "y -8\n"
                                  "size 16 16\n"
                                  "fps 2\n"
                                  "bone root\n"
                                  "slot root.red attachment card\n"
                                  "slot root.lime attachment card\n"
                                  "slot root.blue attachment card\n"
                                  "skin default\n"
                                  "attachment root.red.card region\n"
                                  "rect 2 2 4 4 color ff0000ff\n"
                                  "end\n"
                                  "attachment root.lime.card region\n"
                                  "rect 2 2 4 4 color 00ff00ff\n"
                                  "end\n"
                                  "attachment root.blue.card region\n"
                                  "rect 2 2 4 4 color 0000ffff\n"
                                  "end\n"
                                  "end\n"
                                  "animation wave\n"
                                  "time 0\n"
                                  "root.rotate(deg 0)\n"
                                  "end\n";
    file_written("skel/stack.skeleton", s_stack);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/stack.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/stack.skeleton", s_stack, 1ULL);
    (void)editor_stepped(key, "skel/stack.skeleton");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_ANIMATION, "wave"));
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    cli_check(drawn_named(3u, "blue lime red "), "Draw Order lists each slot, that in front first");
    cli_check(
        (pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_DRAWN, "red")) == (int)WORK_CURSOR) &&
            (shown_read().properties == R2D_SKELETON_PROPERTIES_SLOT) && shown_read().slot.offered &&
            (shown_read().picked_row == tree_row_found(REDDO2D_TREE_DRAWN, "red")),
        "a press on a slot of Draw Order picks it there, with its properties");
    drawn_dragged(work, frame, "red", "blue", 0);
    cli_check(
        view_holds(key, "slot root.lime attachment card\nslot root.blue attachment card\nslot root.red attachment "
                        "card\n") &&
            drawn_named(3u, "red blue lime ") && (shown_read().picked_row == tree_row_found(REDDO2D_TREE_DRAWN, "red")),
        "a drag to the top puts the slot in front, and the pick stays on it");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, "slot root.red attachment card\nslot root.lime attachment card\n") &&
                  drawn_named(3u, "blue lime red ") &&
                  (shown_read().picked_row == tree_row_found(REDDO2D_TREE_DRAWN, "red")),
              "one undo takes the order back, with the pick");
    cli_check((key_typed(work, frame, "=") == (int)WORK_EDITED) && drawn_named(3u, "blue red lime ") &&
                  (key_typed(work, frame, "Shift+=") == (int)WORK_EDITED) && drawn_named(3u, "red blue lime ") &&
                  (key_typed(work, frame, "=") == (int)WORK_TAKEN),
              "+ moves the slot one place to the front, and with Shift by five, up to the front");
    cli_check((key_typed(work, frame, "Shift+-") == (int)WORK_EDITED) && drawn_named(3u, "blue lime red ") &&
                  view_holds(key, "slot root.red attachment card\nslot root.lime attachment card\n"),
              "- moves it to the back");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_ATTACHMENT, "card"));
    cli_check((key_typed(work, frame, "=") == (int)WORK_EDITED) && drawn_named(3u, "blue red lime ") &&
                  (key_typed(work, frame, "-") == (int)WORK_EDITED) && drawn_named(3u, "blue lime red "),
              "the keys move the slot of a selected attachment");
    // a dot of Draw Order is that of the `slot` in the hierarchy
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROW_CLIPS + tree_row_found(REDDO2D_TREE_DRAWN, "lime"));
    cli_check((shown_read().tree[tree_row_found(REDDO2D_TREE_SLOT, "lime")].viewport == R2D_SKELETON_TREE_DOT_OFF) &&
                  (shown_read().tree[tree_row_found(REDDO2D_TREE_DRAWN, "lime")].viewport == R2D_SKELETON_TREE_DOT_OFF),
              "the visibility dot of a slot is the same in Draw Order and in the hierarchy");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROW_CLIPS + tree_row_found(REDDO2D_TREE_SLOT, "lime"));

    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_ANIMATE);
    (void)editor_stepped(key, "skel/stack.skeleton");
    const unsigned int button = R2D_SKELETONVIEW_ROW_BUTTONS + tree_row_found(REDDO2D_TREE_GROUP, "Draw Order");
    const unsigned int group = tree_row_found(REDDO2D_TREE_GROUP, "Draw Order");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + group);
    cli_check((shown_read().picked_row == group) && (shown_read().properties != R2D_SKELETON_PROPERTIES_SKINS),
              "a press on Draw Order selects it");
    cli_check(shown_read().tree[group].key_state == R2D_SKELETON_EDITOR_KEY_NONE,
              "animate mode shows a key button next to Draw Order");
    drawn_dragged(work, frame, "red", "lime", 0);
    (void)editor_stepped(key, "skel/stack.skeleton");
    drawn(raster, work, frame, palette);
    const Rect box = arm_box(frame);
    cli_check(!view_holds(key, "draworder") && drawn_named(3u, "blue red lime ") &&
                  (shown_read().tree[group].key_state == R2D_SKELETON_EDITOR_KEY_CHANGED) &&
                  (pixel_at(raster, arm_pixel(box, 4.0f), arm_row(box, 4.0f)) == 0xff0000ffu),
              "a drag in animate mode is a change that no key holds");
    drawn_dragged(work, frame, "blue", "lime", 1);
    (void)editor_stepped(key, "skel/stack.skeleton");
    drawn(raster, work, frame, palette);
    cli_check(drawn_named(3u, "red lime blue ") &&
                  (pixel_at(raster, arm_pixel(box, 4.0f), arm_row(box, 4.0f)) == 0xffff0000u),
              "the viewport shows the new order");
    cli_check((pressed(work, frame, button) == (int)WORK_EDITED) &&
                  view_holds(key, "root.rotate(deg 0)\nroot.lime.draworder(0)\nroot.blue.draworder(-2)\nend\n") &&
                  (shown_read().tree[group].key_state == R2D_SKELETON_EDITOR_KEY_KEYED) &&
                  drawn_named(3u, "red lime blue "),
              "the key button keys the order, with a statement for each slot that moves");
    cli_check((shown_read().sheet_rows == 3u) && (shown_read().sheet[2].expands == 0u) &&
                  (shown_read().sheet[2].keys == 2u) &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = shown_read().sheet[2].name, .other = "Draw Order",
                             .cap = REDDO2D_CHAIN_BYTES),
              "the Dopesheet has the bone of the slot, and then one row for the draw order, with no arrow");
    (void)EMBED_CALL(r2d_skeleton_sheet.keyed, R2dSkeletonEditorCfg, .at = shown_read().sheet[2].first);
    const R2dSkeletonEditorShown chosen = shown_read();
    cli_check((chosen.keys[chosen.sheet[2].first].selected != 0u) &&
                  (chosen.keys[chosen.sheet[2].first + 1u].selected != 0u) && (chosen.sheet[0].keys == 3u),
              "a press on a key of the draw order selects each of its statements");
    cli_check(EMBED_CALL(r2d_skeleton_sheet.deleted, R2dSkeletonEditorCfg, .at = chosen.sheet[2].first) &&
                  view_holds(key, "time 0\nroot.rotate(deg 0)\nend\n"),
              "a double press deletes the whole key of the draw order");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, "root.lime.draworder(0)\nroot.blue.draworder(-2)\nend\n"), "one undo takes it back");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    cli_check(drawn_named(3u, "blue lime red "), "setup mode shows the order of the setup pose");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_DRAWN, "red"));
    cli_check((key_typed(work, frame, "=") == (int)WORK_EDITED) &&
                  view_holds(key, "slot root.lime attachment card\nslot root.red attachment card\n") &&
                  !view_holds(key, "root.lime.draworder(0)\nroot.blue.draworder(-2)\n"),
              "a new order of the setup pose gives the key new moves");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_ANIMATE);
    (void)editor_stepped(key, "skel/stack.skeleton");
    cli_check(drawn_named(3u, "red lime blue "), "the key keeps its order across a new order of the setup pose");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// The folders under Draw Order. In animate mode a folder has a key button, which keys the order of its slots alone. A
// change of the other slots waits for its own key
static void drawn_folders_checked(Work *work, const WindowFrame *frame)
{
    static const char s_hair[] =
        "skeleton hair\nsize 16 16\nfps 2\nbone root\nslot root.red\nslot root.hair/lime\n"
        "slot root.hair/blue\nslot root.gold\nanimation wave\ntime 0\nroot.rotate(deg 0)\nend\n";
    file_written("skel/hair.skeleton", s_hair);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/hair.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/hair.skeleton", s_hair, 1ULL);
    (void)editor_stepped(key, "skel/hair.skeleton");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_ANIMATION, "wave"));
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    const unsigned int group = tree_row_found(REDDO2D_TREE_GROUP, "Draw Order");
    const unsigned int folder = tree_row_found(REDDO2D_TREE_FOLDER, "hair");
    cli_check((shown_read().tree[folder].records == REDDO2D_TREE_DRAWN) &&
                  (shown_read().tree[folder].key_state == R2D_SKELETON_EDITOR_KEY_OFF),
              "setup mode has no key button next to a folder of slots");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_ANIMATE);
    (void)editor_stepped(key, "skel/hair.skeleton");
    cli_check(shown_read().tree[folder].key_state == R2D_SKELETON_EDITOR_KEY_NONE,
              "animate mode shows a key button next to it");
    drawn_dragged(work, frame, "hair/lime", "hair/blue", 0);
    (void)editor_stepped(key, "skel/hair.skeleton");
    cli_check((shown_read().tree[folder].key_state == R2D_SKELETON_EDITOR_KEY_CHANGED) && !view_holds(key, "draworder"),
              "a drag in the folder is a change of the folder");
    drawn_dragged(work, frame, "red", "gold", 0);
    (void)editor_stepped(key, "skel/hair.skeleton");
    const unsigned int button = R2D_SKELETONVIEW_ROW_BUTTONS + tree_row_found(REDDO2D_TREE_FOLDER, "hair");
    cli_check((pressed(work, frame, button) == (int)WORK_EDITED) &&
                  view_holds(key, "root.rotate(deg 0)\ndraworder root.hair/blue root.hair/lime\nend\n"),
              "the button of the folder keys the order of its slots alone");
    (void)editor_stepped(key, "skel/hair.skeleton");
    cli_check(
        (shown_read().tree[tree_row_found(REDDO2D_TREE_FOLDER, "hair")].key_state == R2D_SKELETON_EDITOR_KEY_KEYED) &&
            (shown_read().tree[group].key_state == R2D_SKELETON_EDITOR_KEY_CHANGED),
        "the change of the other slots waits for its key");
    const R2dSkeletonEditorShown shown = shown_read();
    cli_check((shown.sheet_rows == 3u) && (shown.sheet[2].keys == 1u) &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = shown.sheet[2].name, .other = "Draw Order: hair",
                             .cap = REDDO2D_CHAIN_BYTES),
              "the Dopesheet has a row for the folder");
    cli_check(EMBED_CALL(r2d_skeleton_key.changes, R2dSkeletonEditorCfg, .key = EMBED_NULL) &&
                  view_holds(key, "root.red.draworder(3)\n") &&
                  view_holds(key, "draworder root.hair/blue root.hair/lime\n"),
              "K keys the change that waits");
    (void)editor_stepped(key, "skel/hair.skeleton");
    drawn_dragged(work, frame, "hair/blue", "hair/lime", 0);
    cli_check(EMBED_CALL(r2d_skeleton_key.changes, R2dSkeletonEditorCfg, .key = EMBED_NULL) &&
                  view_holds(key, "root.red.draworder(3)\n") &&
                  view_holds(key, "draworder root.hair/lime root.hair/blue\n"),
              "K keys a change in a folder with keys as a key of the folder");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// the text `text` typed into the field `field` of the event on show in place of its text, and put with Enter. The
// answer is that of Enter
static int event_typed(Work *work, const WindowFrame *frame, unsigned int field, const char *text)
{
    (void)pressed(work, frame, R2D_SKELETONVIEW_EVENT + field);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)field_typed(work, frame, text);
    return key_typed(work, frame, "Enter");
}

// 1 where the field `field` of the event on show has the text `text`
static int event_shows(unsigned int field, const char *text)
{
    const R2dSkeletonEditorShown shown = shown_read();
    return shown.event.offered &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = shown.event.texts[field], .other = text, .cap = CHECK_COPY);
}

// The events of the tree. New Event puts a statement and picks it. Setup mode writes each field into the statement, and
// a default has no key there. Animate mode keys the values with the button of the event, K or Auto Key. A playback
// shows the name of the event for a moment, and its dot hides it
static void events_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    static const char s_bell[] = "skeleton bell\n"
                                 "x -8\n"
                                 "y -8\n"
                                 "size 16 16\n"
                                 "fps 2\n"
                                 "bone root\n"
                                 "event ring int 4\n"
                                 "animation toll\n"
                                 "time 0\n"
                                 "root.rotate(deg 0)\n"
                                 "time 1\n"
                                 "root.rotate(deg 90)\n"
                                 "end\n";
    file_written("skel/bell.skeleton", s_bell);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/bell.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/bell.skeleton", s_bell, 1ULL);
    (void)editor_stepped(key, "skel/bell.skeleton");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_ANIMATION, "toll"));
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_GROUP, "Events"));
    cli_check((shown_read().properties == R2D_SKELETON_PROPERTIES_EVENTS) &&
                  (pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES) == (int)WORK_EDITED) &&
                  view_holds(key, "event ring int 4\nevent event\nanimation toll\n") &&
                  (shown_read().picked_row == tree_row_found(REDDO2D_TREE_EVENT, "event")) &&
                  event_shows(R2D_SKELETON_EVENT_INTEGER, "0") && !shown_read().event.audible,
              "New Event puts an event after the last one, and its properties show");
    arm_undone(work, frame, key);
    cli_check(!view_holds(key, "event event\n"), "one undo takes the event back");

    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_EVENT, "ring"));
    cli_check(event_shows(R2D_SKELETON_EVENT_INTEGER, "4") && event_shows(R2D_SKELETON_EVENT_FLOAT, "0") &&
                  event_shows(R2D_SKELETON_EVENT_STRING, ""),
              "a press on an event shows its integer, its float and its string");
    cli_check((event_typed(work, frame, R2D_SKELETON_EVENT_STRING, "big bell") == (int)WORK_EDITED) &&
                  view_holds(key, "event ring int 4 string \"big bell\"\n") &&
                  event_shows(R2D_SKELETON_EVENT_STRING, "big bell"),
              "a string goes into the statement in quotes");
    cli_check((event_typed(work, frame, R2D_SKELETON_EVENT_INTEGER, "0") == (int)WORK_EDITED) &&
                  view_holds(key, "event ring string \"big bell\"\n"),
              "an integer at its default has no key");
    cli_check((event_typed(work, frame, R2D_SKELETON_EVENT_INTEGER, "16777217") == (int)WORK_EDITED) &&
                  view_holds(key, "event ring string \"big bell\" int 16777217\n"),
              "an integer past the whole numbers of a float keeps each digit");
    cli_check((event_typed(work, frame, R2D_SKELETON_EVENT_AUDIO, "bells/low") == (int)WORK_EDITED) &&
                  view_holds(key, "audio \"bells/low\"\n") && shown_read().event.audible &&
                  event_shows(R2D_SKELETON_EVENT_VOLUME, "1") && event_shows(R2D_SKELETON_EVENT_BALANCE, "0"),
              "an audio path gives the event a volume and a balance");
    cli_check((event_typed(work, frame, R2D_SKELETON_EVENT_VOLUME, "7") != (int)WORK_EDITED) &&
                  event_shows(R2D_SKELETON_EVENT_VOLUME, "1"),
              "a volume is 1 at most");
    (void)pressed(work, frame, R2D_SKELETONVIEW_EVENT + R2D_SKELETON_EVENT_STRING);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)field_typed(work, frame, "a\xc3\xa9");
    (void)key_typed(work, frame, "Backspace");
    cli_check(shown_read().field_length == 1u, "Backspace erases a whole character");
    (void)field_typed(work, frame, "\"");
    cli_check(shown_read().field_length == 1u, "a string takes no quote");
    (void)key_typed(work, frame, "Escape");
    drawn(raster, work, frame, palette);

    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_ANIMATE);
    (void)editor_stepped(key, "skel/bell.skeleton");
    const unsigned int row = tree_row_found(REDDO2D_TREE_EVENT, "ring");
    cli_check((shown_read().tree[row].key_state == R2D_SKELETON_EDITOR_KEY_NONE) &&
                  (shown_read().tree[row].viewport == R2D_SKELETON_TREE_DOT_ON),
              "animate mode shows a key button and a visibility dot next to the event");
    cli_check((event_typed(work, frame, R2D_SKELETON_EVENT_FLOAT, "2.5") != (int)WORK_EDITED) &&
                  event_shows(R2D_SKELETON_EVENT_FLOAT, "2.5") &&
                  (shown_read().tree[row].key_state == R2D_SKELETON_EDITOR_KEY_CHANGED),
              "a float in animate mode is a change that no key holds");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_ROW_BUTTONS + row) == (int)WORK_EDITED) &&
                  view_holds(key, "root.rotate(deg 0)\nevent ring int 16777217 float 2.5 string \"big bell\" volume 1 "
                                  "balance 0\ntime 1\n") &&
                  (shown_read().tree[row].key_state == R2D_SKELETON_EDITOR_KEY_KEYED),
              "the key button keys each value of the event");
    cli_check((shown_read().sheet_rows == 2u) && (shown_read().sheet[1].expands == 0u) &&
                  (shown_read().sheet[1].keys == 1u),
              "the Dopesheet has one row for the event, with no arrow");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    cli_check(event_shows(R2D_SKELETON_EVENT_FLOAT, "0"), "setup mode shows the defaults");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_ANIMATE);
    cli_check(event_shows(R2D_SKELETON_EVENT_FLOAT, "2.5"), "animate mode shows the values of the key");
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 1u);
    cli_check(event_shows(R2D_SKELETON_EVENT_FLOAT, "0"), "a frame with no key shows the defaults");
    (void)event_typed(work, frame, R2D_SKELETON_EVENT_INTEGER, "3");
    cli_check((k_typed(work, frame) == (int)WORK_EDITED) &&
                  view_holds(key, "time 0.5\nevent ring int 3 float 0 string \"big bell\" volume 1 balance 0\n"),
              "K keys the change of an event");
    arm_undone(work, frame, key);

    // a playback from the first frame meets the key there
    (void)EMBED_CALL(r2d_skeleton_editor.played, R2dSkeletonEditorCfg, .control = R2D_SKELETON_EDITOR_FIRST,
                     .now_ms = 1000ULL);
    (void)EMBED_CALL(r2d_skeleton_editor.played, R2dSkeletonEditorCfg, .control = R2D_SKELETON_EDITOR_PLAY,
                     .now_ms = 1000ULL);
    unsigned int named = 0u;
    for (unsigned int at = 0u; at < R2D_SKELETON_EVENT_NAMES; at += 1u)
    {
        named += (unsigned int)EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = shown_read().event.names[at],
                                          .other = "ring", .cap = REDDO2D_CHAIN_BYTES);
    }
    drawn(raster, work, frame, palette);
    cli_check(named == 1u, "a playback shows the name of the event that it meets");
    (void)EMBED_CALL(r2d_skeleton_editor.played, R2dSkeletonEditorCfg, .control = R2D_SKELETON_EDITOR_FIRST,
                     .now_ms = 1100ULL);
    cli_check(EMBED_CALL(r2d_skeleton_editor.deadline_ms, R2dSkeletonEditorCfg, .key = key) == 1600ULL,
              "the editor steps again as the name ends");
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key, .now_ms = 1600ULL);
    unsigned int left = 0u;
    for (unsigned int at = 0u; at < R2D_SKELETON_EVENT_NAMES; at += 1u)
    {
        left += (unsigned int)(shown_read().event.names[at][0] != '\0');
    }
    cli_check(left == 0u, "the name goes after a moment");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROW_CLIPS + tree_row_found(REDDO2D_TREE_EVENT, "ring"));
    (void)EMBED_CALL(r2d_skeleton_editor.played, R2dSkeletonEditorCfg, .control = R2D_SKELETON_EDITOR_PLAY,
                     .now_ms = 2000ULL);
    for (unsigned int at = 0u; at < R2D_SKELETON_EVENT_NAMES; at += 1u)
    {
        left += (unsigned int)(shown_read().event.names[at][0] != '\0');
    }
    cli_check((left == 0u) &&
                  (shown_read().tree[tree_row_found(REDDO2D_TREE_EVENT, "ring")].viewport == R2D_SKELETON_TREE_DOT_OFF),
              "an event with its dot off shows no name");
    (void)EMBED_CALL(r2d_skeleton_editor.played, R2dSkeletonEditorCfg, .control = R2D_SKELETON_EDITOR_FIRST,
                     .now_ms = 2000ULL);
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// The properties of a constraint of each kind, as Spine gives them. Setup mode writes them into the statement. Animate
// mode holds a value with a timeline as a change, and a key button and K key it
static void constraints_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    static const char s_winch[] =
        "skeleton winch\n"
        "x -8\n"
        "y -8\n"
        "size 48 32\n"
        "fps 2\n"
        "bone root\n"
        "bone root.arm length 10\n"
        "bone root.arm.hand x 10 length 8\n"
        "bone root.goal x 12 y 6\n"
        "bone root.tail x 4 length 6\n"
        "bone root.hook x 2 length 6\n"
        "slot root.line attachment line\n"
        "ik reach bones root.arm root.arm.hand target root.goal\n"
        "transform copy bones root.tail target root.goal mixRotate 0 mixX 0 mixScaleX 0 mixShearY 0\n"
        "path follow bones root.hook target root.line\n"
        "physics sway bone root.hook\n"
        "skin default\n"
        "attachment root.line.line path\n"
        "vertices 0 0 0 0 0 10 0 20 0 30 0 30\n"
        "end\n"
        "end\n"
        "animation pull\n"
        "time 0\n"
        "root.arm.rotate(deg 0)\n"
        "time 1\n"
        "root.arm.rotate(deg 90)\n"
        "end\n";
    file_written("skel/winch.skeleton", s_winch);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/winch.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/winch.skeleton", s_winch, 1ULL);
    (void)editor_stepped(key, "skel/winch.skeleton");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_ANIMATION, "pull"));
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);

    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_CONSTRAINT, "reach"));
    drawn(raster, work, frame, palette);
    cli_check(constraint_shows("Parent", "arm") && constraint_shows("Child", "hand") &&
                  constraint_shows("Target", "goal") && constraint_shows("Softness", "0") &&
                  constraint_shows("Mix", "100") && (constraint_row("Compress") == shown_read().constraint.rows) &&
                  (shown_read().constraint.row[constraint_row("Positive")].lit == 1u),
              "an ik of two bones shows its bones, its target, Positive, Softness and Mix, and no Compress");
    cli_check((constraint_typed(work, frame, "Mix", "50") == (int)WORK_EDITED) &&
                  view_holds(key, "target root.goal mix 0.5\n") && constraint_shows("Mix", "50"),
              "a mix on show is 100 times the mix of the statement");
    cli_check((constraint_typed(work, frame, "Mix", "900") == (int)WORK_EDITED) &&
                  view_holds(key, "ik reach bones root.arm root.arm.hand target root.goal\n") &&
                  constraint_shows("Mix", "100"),
              "a mix is 100 at most, and at its default it has no key");
    cli_check((constraint_pressed(work, frame, "Positive", 0u) == (int)WORK_EDITED) &&
                  view_holds(key, "target root.goal bendPositive false\n") &&
                  (shown_read().constraint.row[constraint_row("Positive")].lit == 0u),
              "Positive turns the bend of the ik");
    arm_undone(work, frame, key);
    cli_check(
        (constraint_pressed(work, frame, "Scale Y", R2D_SKELETONVIEW_CONSTRAINT_CHOICE + 2u) == (int)WORK_EDITED) &&
            view_holds(key, "target root.goal scaleY volume\n") &&
            (shown_read().constraint.row[constraint_row("Scale Y")].lit == REDDO2D_SCALE_VOLUME),
        "a press on Volume sets the scale of y of the ik");
    arm_undone(work, frame, key);
    (void)constraint_pressed(work, frame, "Target", 0u);
    Position cursor = {0ULL, 0ULL};
    (void)EMBED_CALL(r2d_text.cursor, R2dTextCfg, .key = key, .cursor = &cursor);
    cli_check((shown_read().constraint.rows == 0u) && shown_read().bone.offered && (cursor.line == 8ULL),
              "a press on the name of the target selects that bone");

    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_CONSTRAINT, "copy"));
    drawn(raster, work, frame, palette);
    cli_check((constraint_pressed(work, frame, "Match", 0u) == (int)WORK_EDITED) &&
                  view_holds(key, "mixShearY 0 x -8 y -6\n") && constraint_shows("Translate X Offset", "-8"),
              "Match sets the offsets to the place of the first bone from the target");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, "mixScaleX 0 mixShearY 0\n"), "one undo takes the offsets of Match back");
    (void)constraint_pressed(work, frame, "Link sliders", 0u);
    cli_check((constraint_typed(work, frame, "Rotate Mix", "40") == (int)WORK_EDITED) &&
                  view_holds(key, "mixRotate 0.4 mixX 0.4 mixScaleX 0.4 mixShearY 0.4 mixY 0.4 mixScaleY 0.4\n"),
              "Link sliders moves each mix with one of them");
    arm_undone(work, frame, key);
    (void)constraint_pressed(work, frame, "Link sliders", 0u);
    cli_check((constraint_typed(work, frame, "Translate X Mix", "20") == (int)WORK_EDITED) &&
                  view_holds(key, "mixRotate 0 mixX 0.2 mixScaleX 0 mixShearY 0 mixY 0\n"),
              "a mix of x alone leaves the mix of y as it is");
    arm_undone(work, frame, key);

    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_CONSTRAINT, "follow"));
    drawn(raster, work, frame, palette);
    const unsigned int modes = R2D_SKELETONVIEW_CONSTRAINT +
                               ((constraint_row("Spacing") + 1u) * R2D_SKELETONVIEW_CONSTRAINT_PARTS) +
                               R2D_SKELETONVIEW_CONSTRAINT_CHOICE;
    cli_check(constraint_shows("Bones", "hook") && constraint_shows("Target", "line") &&
                  (pressed(work, frame, modes + 2u) == (int)WORK_EDITED) &&
                  view_holds(key, "target root.line spacingMode percent\n"),
              "a press on Percent sets the mode of the spacing");
    cli_check((constraint_typed(work, frame, "Position", "50") == (int)WORK_EDITED) &&
                  view_holds(key, "spacingMode percent position 0.5\n") && constraint_shows("Position", "50"),
              "a position in percent is a share of the path in the statement");

    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_CONSTRAINT, "sway"));
    drawn(raster, work, frame, palette);
    cli_check(
        (constraint_typed(work, frame, "Gravity", "4") == (int)WORK_EDITED) &&
            (constraint_pressed(work, frame, "Gravity", R2D_SKELETONVIEW_CONSTRAINT_GLOBAL) == (int)WORK_EDITED) &&
            view_holds(key, "physics sway bone root.hook gravity 4 gravityGlobal true\n") &&
            (shown_read().constraint.row[constraint_row("Gravity")].global == 2u),
        "a physics constraint takes its gravity, and Global of it");
    cli_check(constraint_pressed(work, frame, "Gravity", R2D_SKELETONVIEW_CONSTRAINT_KEYING) != (int)WORK_EDITED,
              "setup mode has no key button");

    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_ANIMATE);
    (void)editor_stepped(key, "skel/winch.skeleton");
    drawn(raster, work, frame, palette);
    cli_check((constraint_pressed(work, frame, "Reset", R2D_SKELETONVIEW_CONSTRAINT_KEYING) == (int)WORK_EDITED) &&
                  view_holds(key, "root.arm.rotate(deg 0)\nsway.reset()\ntime 1\n") &&
                  (shown_read().constraint.row[constraint_row("Reset")].state == R2D_SKELETON_EDITOR_KEY_KEYED),
              "the key button of Reset puts a reset key");
    arm_undone(work, frame, key);
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_CONSTRAINT, "reach"));
    (void)editor_stepped(key, "skel/winch.skeleton");
    cli_check((shown_read().constraint.row[constraint_row("Mix")].state == R2D_SKELETON_EDITOR_KEY_NONE) &&
                  shown_read().constraint.row[constraint_row("Scale Y")].locked,
              "animate mode has a key button for the mix, and Scale Y takes no change");
    cli_check((constraint_typed(work, frame, "Mix", "25") != (int)WORK_EDITED) && constraint_shows("Mix", "25") &&
                  (shown_read().constraint.row[constraint_row("Mix")].state == R2D_SKELETON_EDITOR_KEY_CHANGED),
              "a mix in animate mode is a change that no key holds");
    cli_check((constraint_pressed(work, frame, "Mix", R2D_SKELETONVIEW_CONSTRAINT_KEYING) == (int)WORK_EDITED) &&
                  view_holds(key, "root.arm.rotate(deg 0)\nreach.mix(0.25 0 true false false)\ntime 1\n") &&
                  (shown_read().constraint.row[constraint_row("Mix")].state == R2D_SKELETON_EDITOR_KEY_KEYED),
              "the key button keys each value of the mix of an ik");
    (void)pressed(work, frame, R2D_SKELETONVIEW_MARKS + 1u);
    cli_check((shown_read().sheet_rows >= 3u) &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = shown_read().sheet[shown_read().sheet_rows - 1u].name,
                             .other = "IK: reach", .cap = REDDO2D_CHAIN_BYTES),
              "the Dopesheet has a row for the constraint under its bone");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    cli_check(constraint_shows("Mix", "100"), "setup mode shows the mix of the statement");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_ANIMATE);
    cli_check(constraint_shows("Mix", "25"), "animate mode shows the mix of the key");
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 1u);
    (void)constraint_typed(work, frame, "Mix", "75");
    cli_check((k_typed(work, frame) == (int)WORK_EDITED) &&
                  view_holds(key, "time 0.5\nreach.mix(0.75 0 true false false)\n"),
              "K keys the change of a constraint");
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 0u);
    (void)constraint_typed(work, frame, "Mix", "60");
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 1u);
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 0u);
    cli_check(constraint_shows("Mix", "25"), "a change of the frame on show loses a change that no key holds");
    drawn(raster, work, frame, palette);
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// The visibility dots of the animations: a press makes one active, and a press on the dot of the active one leaves none
static void dots_checked(Work *work, const WindowFrame *frame)
{
    static const char s_reel[] = "skeleton reel\nsize 16 16\nfps 2\nbone root length 4\n"
                                 "animation wave\ntime 0\nroot.rotate(deg 0)\ntime 1\nroot.rotate(deg 90)\nend\n"
                                 "animation swing\ntime 0\nroot.rotate(deg 0)\ntime 2\nroot.rotate(deg 9)\nend\n";
    file_written("skel/reel.skeleton", s_reel);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/reel.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/reel.skeleton", s_reel, 1ULL);
    (void)editor_stepped(key, "skel/reel.skeleton");
    const unsigned int wave = tree_row_found(REDDO2D_TREE_ANIMATION, "wave");
    const unsigned int swing = tree_row_found(REDDO2D_TREE_ANIMATION, "swing");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROW_BUTTONS + swing);
    const R2dSkeletonEditorShown on = shown_read();
    cli_check((on.tree[swing].dot == R2D_SKELETON_TREE_DOT_ON) && (on.tree[wave].dot == R2D_SKELETON_TREE_DOT_OFF) &&
                  (on.mode == R2D_SKELETON_EDITOR_ANIMATE) && (on.sheet_rows != 0u),
              "a press on the dot of an animation makes it the active one");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROW_BUTTONS + swing);
    (void)stepped_at(key, 0ULL);
    const R2dSkeletonEditorShown off = shown_read();
    cli_check((off.tree[swing].dot == R2D_SKELETON_TREE_DOT_OFF) && (off.tree[wave].dot == R2D_SKELETON_TREE_DOT_OFF) &&
                  (off.sheet_rows == 0u),
              "a press on the dot of the active animation leaves none active");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + wave);
    cli_check(shown_read().tree[wave].dot == R2D_SKELETON_TREE_DOT_ON, "a press on its name makes it active too");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// The place of the part `part` of the row with the label `label` of the grid of a transform
static int grid_part_found(Work *work, const WindowFrame *frame, const char *label, unsigned int part, int *x_out,
                           int *y_out)
{
    return part_found(work, frame,
                      R2D_SKELETONVIEW_CONSTRAINT + (constraint_row(label) * R2D_SKELETONVIEW_CONSTRAINT_PARTS) + part,
                      x_out, y_out);
}

// A drag of a wire from the part `from` of the row `label` to the part `to` of the row `end`. The answer of its move
static unsigned int grid_wired(Work *work, const WindowFrame *frame, const char *label, unsigned int from,
                               const char *end, unsigned int to)
{
    int x = 0;
    int y = 0;
    int last_x = 0;
    int last_y = 0;
    if (!grid_part_found(work, frame, label, from, &x, &y) || !grid_part_found(work, frame, end, to, &last_x, &last_y))
    {
        return WORK_PASSED;
    }
    (void)key_pressed(work, frame,
                      R2D_SKELETONVIEW_CONSTRAINT + (constraint_row(label) * R2D_SKELETONVIEW_CONSTRAINT_PARTS) + from,
                      x + 1, y + 1, 0u, 1u);
    const unsigned int answer = moved_to(work, frame, last_x + 1, last_y + 1, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    return answer;
}

// The grid of a transform constraint. A drag between two nodes puts a wire there or takes it away, and its numbers type
static void grid_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    static const char s_gantry[] = "skeleton gantry\n"
                                   "x -8\n"
                                   "y -8\n"
                                   "size 32 32\n"
                                   "bone root\n"
                                   "bone root.goal x 12 y 6\n"
                                   "bone root.tail x 4 length 6\n"
                                   "transform copy bones root.tail target root.goal mixRotate 0 mixX 0 mixScaleX 0 "
                                   "mixShearY 0\n";
    file_written("skel/gantry.skeleton", s_gantry);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/gantry.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/gantry.skeleton", s_gantry, 1ULL);
    (void)editor_stepped(key, "skel/gantry.skeleton");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    (void)row_pressed(work, frame, REDDO2D_TREE_CONSTRAINT, "copy");
    drawn(raster, work, frame, palette);
    const R2dSkeletonEditorShown shown = shown_read();
    cli_check((shown.constraint.grid != EMBED_NULL) && (shown.constraint.grid->wires[REDDO2D_PROPERTY_X] == 0u) &&
                  (shown.constraint.grid_texts[REDDO2D_PROPERTY_X * R2D_SKELETON_GRID_NUMBERS][0] == '\0'),
              "a transform with no mix has a grid with no wire, and its numbers show no text");
    cli_check((grid_wired(work, frame, "Translate X", 2u, "Rotate", 3u) == WORK_EDITED) &&
                  view_holds(key, "target root.goal mixX 0 mixScaleX 0 mixShearY 0 x.rotate \"0 0 360 3.6\"\n"),
              "a drag from a node of the target to one of the bones puts a map there, with its mix");
    drawn(raster, work, frame, palette);
    (void)constraint_pressed(work, frame, "Translate X", 1u);
    (void)field_typed(work, frame, "50");
    cli_check((key_typed(work, frame, "Enter") == (int)WORK_EDITED) &&
                  view_holds(key, "mixShearY 0 x.rotate \"0 0 360 7.2\"\n"),
              "the most of the target types, and the scale of the map follows it");
    cli_check((grid_wired(work, frame, "Scale Y", 3u, "Translate X", 2u) == WORK_EDITED) &&
                  view_holds(key, "x.scaleY \"0 0 1 0.02\"") && view_holds(key, "x.rotate \"0 0 360 7.2\""),
              "a drag from the bones to the target puts a second wire on one property");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, "mixX 0 mixScaleX 0 mixShearY 0 x.rotate \"0 0 360 7.2\"\n"),
              "one undo takes back the map and its mix");
    cli_check((grid_wired(work, frame, "Translate X", 2u, "Rotate", 3u) == WORK_EDITED) &&
                  view_holds(key, "target root.goal mixX 0 mixScaleX 0 mixShearY 0 mixRotate 0\n"),
              "the same drag takes the last wire away, and each mix is then 0");
    arm_undone(work, frame, key);
    cli_check((constraint_pressed(work, frame, "Clamp", 0u) == (int)WORK_EDITED) && view_holds(key, " clamp true"),
              "Clamp has a check of its own");
    arm_undone(work, frame, key);
    cli_check((constraint_pressed(work, frame, "Local Source", 0u) == (int)WORK_EDITED) &&
                  view_holds(key, " local true localTarget false") &&
                  (shown_read().constraint.row[constraint_row("Local Target")].lit == 0u),
              "Local Source leaves Local Target as it is");
    view_ended(key);
}

// The position handle of the selected path: its place, a drag of it in each mode, and a press with Ctrl
static void position_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    static const char s_flume[] = "skeleton flume\n"
                                  "x -8\n"
                                  "y -8\n"
                                  "size 16 16\n"
                                  "fps 10\n"
                                  "bone root\n"
                                  "bone root.arm x -6 length 2\n"
                                  "slot root.rail attachment rail\n"
                                  "skin default\n"
                                  "attachment root.rail.rail path\n"
                                  "vertices 4 -6 4 -6 4 -2 4 2 4 6 4 6\n"
                                  "end\n"
                                  "end\n"
                                  "path follow bones root.arm target root.rail mixRotate 0 mixX 0 position 0.5\n"
                                  "animation go\n"
                                  "time 0\n"
                                  "root.rotate(deg 0)\n"
                                  "time 1\n"
                                  "root.rotate(deg 0)\n"
                                  "end\n";
    file_written("skel/flume.skeleton", s_flume);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/flume.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/flume.skeleton", s_flume, 1ULL);
    (void)editor_stepped(key, "skel/flume.skeleton");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    (void)row_pressed(work, frame, REDDO2D_TREE_CONSTRAINT, "follow");
    (void)editor_stepped(key, "skel/flume.skeleton");
    cli_check(shown_read().position_count == 0u, "a path that is not the selection has no handle");
    (void)row_pressed(work, frame, REDDO2D_TREE_ATTACHMENT, "rail");
    (void)editor_stepped(key, "skel/flume.skeleton");
    const R2dSkeletonEditorShown shown = shown_read();
    // the frame begins at -8, and the middle of the path is at 4, 0
    cli_check((shown.position_count == 1u) && (shown.positions[0].places[0] > 11.99f) &&
                  (shown.positions[0].places[0] < 12.01f) && (shown.positions[0].places[1] > 7.99f) &&
                  (shown.positions[0].places[1] < 8.01f) && (shown.positions[0].open != 0),
              "the selected path has the handle of its constraint at the position");
    drawn(raster, work, frame, palette);
    const Rect box = arm_box(frame);
    cli_check(pixel_at(raster, arm_pixel(box, 4.0f), arm_row(box, 0.0f)) ==
                  (0xff000000u | (shown.bone_looks[1].color >> 8u)),
              "the handle has the color of the first bone of the constraint");
    cli_check((arm_pressed(work, frame, 4.0f, 0.0f, 0u) == WORK_TAKEN) &&
                  (arm_moved(work, frame, 6.0f, 3.0f) == WORK_EDITED) &&
                  view_holds(key, "target root.rail mixRotate 0 mixX 0 position 0.75\n"),
              "a drag puts the position at the place on the path nearest to the pointer");
    (void)arm_moved(work, frame, 4.0f, 12.0f);
    cli_check(view_holds(key, "mixX 0 position 1.5\n"), "past the end of an open path the position goes on in a line");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, "mixX 0 position 0.5\n"), "one undo takes back the whole drag");
    (void)arm_pressed(work, frame, 4.0f, 0.0f, MOD_CONTROL);
    (void)arm_moved(work, frame, 4.0f, 3.0f);
    cli_check(view_holds(key, "mixX 0 position 0.5\n"), "a press with Ctrl passes the handle");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_ANIMATION, "go"));
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)editor_stepped(key, "skel/flume.skeleton");
    (void)row_pressed(work, frame, REDDO2D_TREE_ATTACHMENT, "rail");
    (void)editor_stepped(key, "skel/flume.skeleton");
    (void)arm_pressed(work, frame, 4.0f, 0.0f, 0u);
    (void)arm_moved(work, frame, 4.0f, -3.0f);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    const R2dSkeletonEditorShown changed = shown_read();
    cli_check((changed.mode == R2D_SKELETON_EDITOR_ANIMATE) && view_holds(key, "mixX 0 position 0.5\n") &&
                  !view_holds(key, "follow.position") && (changed.position_count == 1u) &&
                  (changed.positions[0].places[1] > 4.99f) && (changed.positions[0].places[1] < 5.01f),
              "in animate mode a drag is a change that no key holds, and the handle shows it");
    (void)k_typed(work, frame);
    cli_check(view_holds(key, "follow.position(0.25)\n"), "K keys the position");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// Reset All of the physics constraints: one key for all of them at the frame on show
static void reset_checked(Work *work, const WindowFrame *frame)
{
    static const char s_chime[] = "skeleton chime\n"
                                  "x -8\n"
                                  "y -8\n"
                                  "size 16 16\n"
                                  "fps 10\n"
                                  "bone root length 4\n"
                                  "bone root.arm length 4\n"
                                  "bone root.leg length 4\n"
                                  "physics first bone root.arm rotate 1\n"
                                  "transform copy bones root.arm target root.leg order 1\n"
                                  "physics second bone root.leg rotate 1 order 2\n"
                                  "animation go\n"
                                  "time 0\n"
                                  "root.rotate(deg 0)\n"
                                  "time 1\n"
                                  "root.rotate(deg 0)\n"
                                  "end\n";
    file_written("skel/chime.skeleton", s_chime);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/chime.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/chime.skeleton", s_chime, 1ULL);
    (void)editor_stepped(key, "skel/chime.skeleton");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_ANIMATION, "go"));
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)editor_stepped(key, "skel/chime.skeleton");
    (void)row_pressed(work, frame, REDDO2D_TREE_CONSTRAINT, "first");
    cli_check((constraint_pressed(work, frame, "Reset", R2D_SKELETONVIEW_CONSTRAINT_KEYING) == (int)WORK_EDITED) &&
                  view_holds(key, "first.reset()\n") && !view_holds(key, "second.reset()") &&
                  (shown_read().constraint.row[constraint_row("Reset All")].state == R2D_SKELETON_EDITOR_KEY_NONE),
              "Reset keys the picked constraint alone");
    cli_check((constraint_pressed(work, frame, "Reset All", R2D_SKELETONVIEW_CONSTRAINT_KEYING) == (int)WORK_EDITED) &&
                  view_holds(key, "first.reset()\n") && view_holds(key, "physics reset()\n") &&
                  !view_holds(key, "second.reset()"),
              "Reset All puts one key for all the physics constraints");
    cli_check(shown_read().constraint.row[constraint_row("Reset All")].state == R2D_SKELETON_EDITOR_KEY_KEYED,
              "its key button is red where that key stands");
    arm_undone(work, frame, key);
    cli_check(!view_holds(key, "physics reset()"), "one undo takes it back");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// the setting Default curve put to `curve`, then a key of the turn of the arm at the frame `frame_at`: 1 where one went
// in
static int curve_keyed(unsigned int curve, unsigned int frame_at)
{
    EMBED_CALL(r2d_skeleton_size.put, R2dSkeletonSizeCfg, .at = R2D_SKELETON_SIZE_CURVE, .value = curve);
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = frame_at);
    return EMBED_CALL(r2d_skeleton_key.set, R2dSkeletonEditorCfg, .tool = REDDO2D_TOOL_ROTATE);
}

// The curve of a new key, as Spine gives it. Between two keys with a bezier the key splits the curve, and between two
// with a stepped one it takes a stepped one. Else it takes the setting Default curve
static void curves_checked(Work *work, const WindowFrame *frame)
{
    static const char s_gate[] = "skeleton gate\n"
                                 "x -8\ny -8\nsize 16 16\nfps 10\n"
                                 "bone root\n"
                                 "bone root.arm length 4\n"
                                 "animation swing\n"
                                 "time 0\n"
                                 "root.arm.rotate(deg 0) curve bezier 0.25 0 0.75 90\n"
                                 "time 1\n"
                                 "root.arm.rotate(deg 90)\n"
                                 "time 2\n"
                                 "root.arm.rotate(deg 0) curve stepped\n"
                                 "time 3\n"
                                 "root.arm.rotate(deg 30)\n"
                                 "end\n";
    file_written("skel/gate.skeleton", s_gate);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/gate.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/gate.skeleton", s_gate, 1ULL);
    (void)editor_stepped(key, "skel/gate.skeleton");
    (void)row_pressed(work, frame, REDDO2D_TREE_ANIMATION, "swing");
    (void)editor_stepped(key, "skel/gate.skeleton");
    (void)row_pressed(work, frame, REDDO2D_TREE_BONE, "arm");
    (void)editor_stepped(key, "skel/gate.skeleton");
    cli_check(curve_keyed(REDDO2D_CURVE_LINEAR, 5u) &&
                  view_holds(key, "time 0\nroot.arm.rotate(deg 0) curve bezier 0.125 0 0.3125 22.5\n"
                                  "time 0.5\nroot.arm.rotate(deg 45) curve bezier 0.6875 67.5 0.875 90\ntime 1\n"),
              "a new key on a bezier splits it, and the curve stays as it is");
    text_undone(key);
    cli_check(view_holds(key, s_gate), "one undo gives the whole curve back");
    cli_check(curve_keyed(REDDO2D_CURVE_LINEAR, 25u) &&
                  view_holds(key, "time 2.5\nroot.arm.rotate(deg 0) curve stepped\ntime 3\n"),
              "a new key between two keys with a stepped curve is stepped");
    text_undone(key);
    cli_check(curve_keyed(REDDO2D_CURVE_LINEAR, 15u) && view_holds(key, "time 1.5\nroot.arm.rotate(deg 45)\ntime 2\n"),
              "a new key on a line is linear with Default curve as it starts");
    text_undone(key);
    cli_check(curve_keyed(REDDO2D_CURVE_BEZIER, 15u) &&
                  view_holds(key, "time 1.5\nroot.arm.rotate(deg 45) curve bezier 1.6667 30 1.8333 15\ntime 2\n"),
              "with bezier as Default curve it takes the handles of a line");
    text_undone(key);
    (void)EMBED_CALL(r2d_skeleton_graph.curved, R2dSkeletonEditorCfg, .key = key, .curve = REDDO2D_CURVE_STEPPED);
    cli_check(curve_keyed(R2D_SKELETON_CURVE_LAST, 15u) &&
                  view_holds(key, "time 1.5\nroot.arm.rotate(deg 45) curve stepped\ntime 2\n"),
              "with last chosen it takes the curve that a button gave last");
    text_undone(key);
    EMBED_CALL(r2d_skeleton_size.put, R2dSkeletonSizeCfg, .at = R2D_SKELETON_SIZE_CURVE, .value = REDDO2D_CURVE_LINEAR);
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// Bone Order Up and Bone Order Down on the bones arm and idle, which the selection holds. They go past the bone goal
// together, and they stay the selection, as the step back shows. The root holds them on the way down
static void bones_ordered_checked(const char *key)
{
    static const char s_begun[] = "bone root.arm length 4\nbone root.idle x 3 length 2\nbone root.goal y 6\n";
    static const char s_upper[] = "bone root.goal y 6\nbone root.arm length 4\nbone root.idle x 3 length 2\nik reach";
    cli_check(!EMBED_CALL(r2d_skeleton_value.ordered, R2dSkeletonEditorCfg, .at = 1u) && view_holds(key, s_begun),
              "Bone Order Down does not take a bone before its parent");
    cli_check((EMBED_CALL(r2d_skeleton_value.ordered, R2dSkeletonEditorCfg, .at = 0u) == 1) && view_holds(key, s_upper),
              "Bone Order Up takes the selected bones past the next one");
    (void)stepped_at(key, 0ULL);
    cli_check(!EMBED_CALL(r2d_skeleton_value.ordered, R2dSkeletonEditorCfg, .at = 0u), "the last bones do not go up");
    cli_check((EMBED_CALL(r2d_skeleton_value.ordered, R2dSkeletonEditorCfg, .at = 1u) == 1) && view_holds(key, s_begun),
              "Bone Order Down takes the same bones back");
    text_undone(key);
    cli_check(view_holds(key, s_upper), "one undo takes back a step of both bones");
    text_undone(key);
    (void)stepped_at(key, 0ULL);
    cli_check(view_holds(key, s_begun), "the next undo takes back the first step");
}

// Key Constrained of Spine. A bone of an ik takes a key of the turn that the ik gives it, and a bone with no constraint
// takes none. A second one finds the key, and it changes nothing
static void constrained_checked(Work *work, const WindowFrame *frame)
{
    static const char s_crane[] = "skeleton crane\n"
                                  "x -8\ny -8\nsize 16 16\nfps 10\n"
                                  "bone root\n"
                                  "bone root.arm length 4\n"
                                  "bone root.idle x 3 length 2\n"
                                  "bone root.goal y 6\n"
                                  "ik reach bones root.arm target root.goal\n"
                                  "animation lift\n"
                                  "time 0\n"
                                  "root.goal.translate(px 0 0)\n"
                                  "time 1\n"
                                  "root.goal.translate(px 6 -6)\n"
                                  "end\n";
    file_written("skel/crane.skeleton", s_crane);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/crane.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/crane.skeleton", s_crane, 1ULL);
    (void)editor_stepped(key, "skel/crane.skeleton");
    (void)row_pressed(work, frame, REDDO2D_TREE_ANIMATION, "lift");
    (void)editor_stepped(key, "skel/crane.skeleton");
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 5u);
    bones_selected(work, frame, "arm", "idle");
    cli_check(EMBED_CALL(r2d_skeleton_key.constrained, R2dSkeletonEditorCfg, .key = key) &&
                  view_holds(key, "time 0.5\nroot.arm.rotate(deg 45)\ntime 1\n") && !view_holds(key, "root.idle."),
              "Key Constrained keys the turn that an ik gives, and no bone with no constraint");
    cli_check(!EMBED_CALL(r2d_skeleton_key.constrained, R2dSkeletonEditorCfg, .key = key),
              "a second one changes nothing");
    text_undone(key);
    cli_check(view_holds(key, s_crane), "one undo takes the key back");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    cli_check(!EMBED_CALL(r2d_skeleton_key.constrained, R2dSkeletonEditorCfg, .key = key), "setup mode has no key");
    // the number fields follow the mode at the next step
    (void)stepped_at(key, 0ULL);
    (void)shown_read();
    cli_check(EMBED_CALL(r2d_skeleton_value.flipped, R2dSkeletonEditorCfg, .at = 0u) &&
                  view_holds(key, "bone root.arm length 4 scaleX -1\nbone root.idle x 3 length 2 scaleX -1\n"),
              "Scale X Flip gives each selected bone the other sign of its scale");
    text_undone(key);
    (void)stepped_at(key, 0ULL);
    cli_check(view_holds(key, s_crane), "one undo takes the flip of both bones back");
    cli_check(EMBED_CALL(r2d_skeleton_value.flipped, R2dSkeletonEditorCfg, .at = 1u) &&
                  view_holds(key, "bone root.arm length 4 scaleY -1\n"),
              "Scale Y Flip works on y alone");
    text_undone(key);
    (void)stepped_at(key, 0ULL);
    bones_ordered_checked(key);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// the count of the curves on show in the Graph whose timeline is `timeline`, and of the others into `others`
static unsigned int curves_shown(unsigned int timeline, unsigned int *others)
{
    const R2dSkeletonEditorShown shown = shown_read();
    unsigned int count = 0u;
    *others = 0u;
    for (unsigned int at = 0u; at < shown.graph_rows; at += 1u)
    {
        const int own = (shown.graph[at].kind != REDDO2D_DOPESHEET_RECORD) && (shown.graph[at].shown != 0u) &&
                        (shown.graph[at].keys != 0u);
        count += (own && (shown.graph[at].timeline == timeline)) ? 1u : 0u;
        *others += (own && (shown.graph[at].timeline != timeline)) ? 1u : 0u;
    }
    return count;
}

// Sync with the Dopesheet as its mode. A key that the Dopesheet selects shows the curves of its timeline alone, and the
// Dopesheet keeps each of its rows
static void sync_sheet_checked(Work *work, const WindowFrame *frame)
{
    static const char s_sail[] = "skeleton sail\n"
                                 "x -8\ny -8\nsize 16 16\nfps 10\n"
                                 "bone root\n"
                                 "bone root.mast length 4\n"
                                 "animation tack\n"
                                 "time 0\n"
                                 "root.mast.rotate(deg 0)\n"
                                 "root.mast.translate(px 0 0)\n"
                                 "time 1\n"
                                 "root.mast.rotate(deg 30)\n"
                                 "root.mast.translate(px 4 2)\n"
                                 "end\n";
    file_written("skel/sail.skeleton", s_sail);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/sail.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/sail.skeleton", s_sail, 1ULL);
    (void)editor_stepped(key, "skel/sail.skeleton");
    (void)row_pressed(work, frame, REDDO2D_TREE_ANIMATION, "tack");
    (void)editor_stepped(key, "skel/sail.skeleton");
    (void)EMBED_CALL(r2d_skeleton_graph.tabbed, R2dSkeletonEditorCfg, .at = R2D_SKELETON_EDITOR_DOPESHEET);
    setting_put(R2D_SKELETON_SETTING_SYNC, 1);
    EMBED_CALL(r2d_skeleton_size.put, R2dSkeletonSizeCfg, .at = R2D_SKELETON_SIZE_SYNC,
               .value = R2D_SKELETON_SYNC_SHEET);
    // the keys of a timeline have a row of their own under the row of their bone, after the overview
    if (shown_read().sheet[1].expanded == 0u)
    {
        EMBED_CALL(r2d_skeleton_sheet.expanded, R2dSkeletonEditorCfg, .at = 1u);
    }
    const unsigned int keys = shown_read().key_count;
    unsigned int others = 0u;
    unsigned int turn = REDDO2D_NONE;
    unsigned int way = REDDO2D_NONE;
    const R2dSkeletonEditorShown shown = shown_read();
    for (unsigned int at = 0u; at < shown.key_count; at += 1u)
    {
        turn = (shown.keys[at].line == 10u) ? at : turn;
        way = (shown.keys[at].line == 11u) ? at : way;
    }
    (void)EMBED_CALL(r2d_skeleton_sheet.keyed, R2dSkeletonEditorCfg, .key = key, .at = turn);
    const unsigned int turns = curves_shown(REDDO2D_TIMELINE_ROTATE, &others);
    cli_check((turn != REDDO2D_NONE) && (turns == 1u) && (others == 0u) && (shown_read().key_count == keys),
              "a key of Rotate in the Dopesheet shows its curve alone in the Graph, and each key stays on show");
    (void)EMBED_CALL(r2d_skeleton_sheet.keyed, R2dSkeletonEditorCfg, .key = key, .at = way);
    const unsigned int ways = curves_shown(REDDO2D_TIMELINE_TRANSLATE, &others);
    cli_check((way != REDDO2D_NONE) && (ways == 2u) && (others == 0u), "a key of Translate shows its X and its Y");
    EMBED_CALL(r2d_skeleton_size.put, R2dSkeletonSizeCfg, .at = R2D_SKELETON_SIZE_SYNC,
               .value = R2D_SKELETON_SYNC_GRAPH);
    cli_check(shown_read().key_count < keys, "with the Graph as its mode the Dopesheet has the keys of those curves");
    setting_put(R2D_SKELETON_SETTING_SYNC, 0);
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// a press on the part `part` of the row `row` of the sequence
static int sequence_pressed(Work *work, const WindowFrame *frame, unsigned int row, unsigned int part)
{
    const int answer =
        pressed(work, frame, R2D_SKELETONVIEW_CONSTRAINT + (row * R2D_SKELETONVIEW_CONSTRAINT_PARTS) + part);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    return answer;
}

// the text `text` typed into the field of the row `row` of the sequence, and put
static int sequence_typed(Work *work, const WindowFrame *frame, unsigned int row, const char *text)
{
    (void)sequence_pressed(work, frame, row, 0u);
    (void)field_typed(work, frame, text);
    return key_typed(work, frame, "Enter");
}

// 1 where the row `row` of the sequence shows the text `text`
static int sequence_shows(unsigned int row, const char *text)
{
    const R2dSkeletonEditorShown shown = shown_read();
    return (row < shown.constraint.rows) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = shown.constraint.row[row].text, .other = text,
                      .cap = R2D_SKELETON_FIELD_BYTES);
}

// The sequence of a region, as the properties of Spine give it. The check finds the numbered images of the art. The
// range and Frame go into the statement. In animate mode a mode, FPS and Frame make a change that the viewport shows.
// K and the key button key it. A check that goes off takes the keys out
static void sequences_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    static const char s_art[] = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"8\" height=\"8\">"
                                "<g id=\"walk1\"><rect width=\"8\" height=\"8\" fill=\"#ff0000\"/></g>"
                                "<g id=\"walk2\"><rect width=\"8\" height=\"8\" fill=\"#00ff00\"/></g>"
                                "<g id=\"walk3\"><rect width=\"8\" height=\"8\" fill=\"#0000ff\"/></g></svg>";
    static const char s_strip[] = "skeleton strip\n"
                                  "x -8\n"
                                  "y -8\n"
                                  "size 16 16\n"
                                  "fps 10\n"
                                  "images strip.svg\n"
                                  "bone root\n"
                                  "slot root.body attachment walk2\n"
                                  "slot root.box attachment box\n"
                                  "skin default\n"
                                  "attachment root.body.walk2 region width 8 height 8\n"
                                  "attachment root.box.box region x 6 y 6 width 2 height 2\n"
                                  "rect -1 -1 2 2 color ffffffff\n"
                                  "end\n"
                                  "end\n"
                                  "animation go\n"
                                  "time 0\n"
                                  "root.rotate(deg 0)\n"
                                  "time 1\n"
                                  "root.rotate(deg 0)\n"
                                  "end\n";
    // the places of the rows: the check, the range, then the two rows of modes, FPS and Frame of animate mode
    enum
    {
        ROW_CHECK = 0,
        ROW_RANGE = 1,
        ROW_SETUP_FRAME = 2,
        ROW_MODES = 2,
        ROW_REVERSES = 3,
        ROW_FPS = 4,
        ROW_FRAME = 5
    };
    file_written("skel/strip.svg", s_art);
    file_written("skel/strip.skeleton", s_strip);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/strip.skeleton", key_text);
    // the bake reads the art beside the file, and so the store has the file by its whole path
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "skel/strip.skeleton", .joined = path);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked(path, s_strip, 1ULL);
    (void)editor_stepped(key, path);
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    (void)row_pressed(work, frame, REDDO2D_TREE_ATTACHMENT, "box");
    cli_check(shown_read().constraint.rows == 0u, "a region with shapes has no check Sequence");
    (void)row_pressed(work, frame, REDDO2D_TREE_ATTACHMENT, "walk2");
    cli_check((shown_read().constraint.rows == 1u) && (constraint_row("Sequence") == ROW_CHECK) &&
                  (shown_read().constraint.row[ROW_CHECK].lit == 0u),
              "a region with an image has the check Sequence, off");
    cli_check((sequence_pressed(work, frame, ROW_CHECK, 0u) == (int)WORK_EDITED) &&
                  view_holds(key, "walk2 region width 8 height 8 path walk count 3 setup 1\n") &&
                  sequence_shows(ROW_RANGE, "1-3") && sequence_shows(ROW_SETUP_FRAME, "1"),
              "the check finds the numbered images of the art, and the image on show stays");
    cli_check((sequence_typed(work, frame, ROW_SETUP_FRAME, "9") == (int)WORK_EDITED) &&
                  view_holds(key, "path walk count 3 setup 2\n") && sequence_shows(ROW_SETUP_FRAME, "2"),
              "Frame gives the image of the setup pose, the last one at most");
    cli_check((sequence_typed(work, frame, ROW_RANGE, "2-3") == (int)WORK_EDITED) &&
                  view_holds(key, "path walk count 2 setup 1 start 2\n") && sequence_shows(ROW_RANGE, "2-3"),
              "a new range keeps Frame inside its images");
    cli_check((sequence_typed(work, frame, ROW_RANGE, "3-2") == (int)WORK_TAKEN) &&
                  (sequence_typed(work, frame, ROW_RANGE, "2-") == (int)WORK_TAKEN) && sequence_shows(ROW_RANGE, "2-3"),
              "a range that ends before it starts, or with no end, changes nothing");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, "path walk count 3 setup 2\n") && sequence_shows(ROW_RANGE, "1-3"),
              "one undo takes the range back");

    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_ANIMATION, "go"));
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)editor_stepped(key, path);
    (void)row_pressed(work, frame, REDDO2D_TREE_ATTACHMENT, "walk2");
    cli_check((shown_read().constraint.rows == 6u) && (shown_read().constraint.row[ROW_RANGE].locked != 0) &&
                  (shown_read().constraint.row[ROW_RANGE].state == R2D_SKELETON_EDITOR_KEY_NONE) &&
                  (shown_read().constraint.row[ROW_MODES].lit == 0u) && sequence_shows(ROW_FPS, "10") &&
                  sequence_shows(ROW_FRAME, "2"),
              "animate mode has the key button, Hold, the FPS of the skeleton and Frame");
    (void)sequence_typed(work, frame, ROW_FRAME, "0");
    (void)sequence_pressed(work, frame, ROW_MODES, R2D_SKELETONVIEW_CONSTRAINT_CHOICE + 2u);
    (void)editor_stepped(key, path);
    drawn(raster, work, frame, palette);
    const Rect box = arm_box(frame);
    cli_check((shown_read().constraint.row[ROW_RANGE].state == R2D_SKELETON_EDITOR_KEY_CHANGED) &&
                  (shown_read().constraint.row[ROW_MODES].lit == 2u) && !view_holds(key, "root.body.sequence(") &&
                  (pixel_at(raster, arm_pixel(box, 2.0f), arm_row(box, -2.0f)) == 0xffff0000u),
              "Loop and Frame are a change that no key holds, and the viewport shows its image");
    (void)k_typed(work, frame);
    cli_check(view_holds(key, "root.body.sequence(walk2 loop 0 0.1)\n") &&
                  (shown_read().constraint.row[ROW_RANGE].state == R2D_SKELETON_EDITOR_KEY_KEYED),
              "K keys the change");
    (void)sequence_typed(work, frame, ROW_FPS, "12");
    (void)k_typed(work, frame);
    cli_check(view_holds(key, "root.body.sequence(walk2 loop 0 0.0833333333)\n") && sequence_shows(ROW_FPS, "12"),
              "FPS gives back the number that a key has from it");
    (void)sequence_typed(work, frame, ROW_FPS, "5");
    cli_check((sequence_pressed(work, frame, ROW_RANGE, R2D_SKELETONVIEW_CONSTRAINT_KEYING) == (int)WORK_EDITED) &&
                  view_holds(key, "root.body.sequence(walk2 loop 0 0.2)\n") && !view_holds(key, "loop 0 0.08"),
              "the key button keys the new FPS in the place of the key at the frame");
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 8u);
    (void)editor_stepped(key, path);
    cli_check((shown_read().constraint.row[ROW_RANGE].state == R2D_SKELETON_EDITOR_KEY_NONE) &&
                  (shown_read().constraint.row[ROW_MODES].lit == 2u) && sequence_shows(ROW_FRAME, "1"),
              "a later frame shows the mode of the last key, and the place that the loop has there");
    (void)sequence_pressed(work, frame, ROW_REVERSES, R2D_SKELETONVIEW_CONSTRAINT_CHOICE + 1u);
    (void)sequence_pressed(work, frame, ROW_RANGE, R2D_SKELETONVIEW_CONSTRAINT_KEYING);
    cli_check(view_holds(key, "time 0.8\nroot.body.sequence(walk2 loopReverse 1 0.2)\n") &&
                  (shown_read().constraint.row[ROW_REVERSES].lit == 1u) &&
                  (shown_read().constraint.row[ROW_MODES].lit >= R2D_SKELETON_CONSTRAINT_CHOICES),
              "a reverse mode keys at another frame, and it lights its word alone");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    (void)row_pressed(work, frame, REDDO2D_TREE_ATTACHMENT, "walk2");
    cli_check((sequence_pressed(work, frame, ROW_CHECK, 0u) == (int)WORK_EDITED) &&
                  view_holds(key, "walk2 region width 8 height 8 path walk3\n") && !view_holds(key, "sequence(") &&
                  view_holds(key, "root.rotate(deg 0)\n") && (shown_read().constraint.rows == 1u),
              "the check off gives the path its number back and takes the keys out");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, "loopReverse 1 0.2)\n") && view_holds(key, "path walk count 3 setup 2\n"),
              "one undo takes the sequence and its keys back");
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// the timelines whose dots are on in the Graph, a bit for each, and the row of the timeline `timeline` into `row_out`
static unsigned int graph_dots(unsigned int timeline, unsigned int *row_out)
{
    const R2dSkeletonEditorShown shown = shown_read();
    unsigned int dots = 0u;
    for (unsigned int row = 0u; row < shown.graph_rows; row += 1u)
    {
        const unsigned int line = shown.graph[row].timeline;
        const int own = line < 32u;
        dots |= (own && (shown.graph[row].shown != 0u)) ? (1u << line) : 0u;
        *row_out = (own && (line == timeline) && (shown.graph[row].part == 0u)) ? row : *row_out;
    }
    return dots;
}

// The dots of the Graph as in Spine. A press shows one property alone, with each of its curves. Ctrl or a right press
// adds a property
static void graph_dots_checked(Work *work, const WindowFrame *frame)
{
    static const char s_porch[] = "skeleton porch\nsize 32 32\nfps 10\nbone root length 10\n"
                                  "bone root.post length 8\nanimation sway\ntime 0\nroot.post.rotate(deg 0)\n"
                                  "root.post.translate(px 0 0)\nroot.post.scale(1 1)\ntime 1\n"
                                  "root.post.rotate(deg 9)\nroot.post.translate(px 3 5)\n"
                                  "root.post.scale(2 3)\ntime 2\nroot.post.rotate(deg 9)\nend\n";
    file_written("skel/porch.skeleton", s_porch);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/porch.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/porch.skeleton", s_porch, 1ULL);
    (void)editor_stepped(key, "skel/porch.skeleton");
    (void)pressed(work, frame, R2D_SKELETONVIEW_MODE + 1u);
    (void)pressed(work, frame, R2D_SKELETONVIEW_TAB + R2D_SKELETON_EDITOR_GRAPH);
    bones_selected(work, frame, "post", "");
    (void)editor_stepped(key, "skel/porch.skeleton");
    const unsigned int rotate = 1u << REDDO2D_TIMELINE_ROTATE;
    const unsigned int translate = 1u << REDDO2D_TIMELINE_TRANSLATE;
    const unsigned int scale = 1u << REDDO2D_TIMELINE_SCALE;
    unsigned int row = 0u;
    unsigned int turn = 0u;
    const unsigned int every = graph_dots(REDDO2D_TIMELINE_TRANSLATE, &row);
    (void)graph_dots(REDDO2D_TIMELINE_ROTATE, &turn);
    int x = 0;
    int y = 0;
    cli_check((every == (rotate | translate | scale)) && (row != 0u) && (turn != 0u) &&
                  part_found(work, frame, R2D_SKELETONVIEW_CURVES + row, &x, &y) &&
                  !part_found(work, frame, R2D_SKELETONVIEW_CURVES + row + 1u, &x, &y),
              "a property with two curves has one name, and each dot of a selected bone is on");
    (void)pressed(work, frame, R2D_SKELETONVIEW_DOTS + row);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check((graph_dots(REDDO2D_TIMELINE_TRANSLATE, &row) == translate) && (shown_read().graph[row].shown == 1u) &&
                  (shown_read().graph[row + 1u].shown == 1u),
              "a press on a dot shows its property alone, with each curve");
    (void)pressed_with(work, frame, R2D_SKELETONVIEW_DOTS + turn, MOD_CONTROL);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(graph_dots(REDDO2D_TIMELINE_TRANSLATE, &row) == (rotate | translate), "Ctrl adds a property");
    (void)right_pressed(work, frame, R2D_SKELETONVIEW_DOTS + row);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(graph_dots(REDDO2D_TIMELINE_TRANSLATE, &row) == rotate,
              "a right press turns the dot of a property, and each other dot stays");
    (void)pressed(work, frame, R2D_SKELETONVIEW_TAB + R2D_SKELETON_EDITOR_DOPESHEET);
    EMBED_CALL(r2d_skeleton_sheet.expanded, R2dSkeletonEditorCfg, .at = 1u);
    const R2dSkeletonEditorShown sheet = shown_read();
    const R2dSkeletonSheetRow *const turned = &sheet.sheet[2];
    cli_check((sheet.sheet_rows == 5u) && (turned->timeline == REDDO2D_TIMELINE_ROTATE) && (turned->keys == 3u) &&
                  (sheet.keys[turned->first].joins == 1u) && (sheet.keys[turned->first + 1u].joins == 0u) &&
                  (sheet.keys[sheet.sheet[0].first].joins == 0u),
              "a line joins two keys of a property whose values change, and the overview has no line");
    (void)pressed(work, frame, R2D_SKELETONVIEW_MODE);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
    view_ended(key);
}

// Pixel grid off and on, with a disc of 5 units at a zoom of 32. Two places on a diagonal lie 4.9 and 5.1 units from
// its middle, inside one pixel of the skeleton. The viewport draws the disc at the pixels of the window. Thus one place
// has the red of the disc and the other the ground. With Pixel grid on, the two show that one pixel of the skeleton
static void sharp_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    static const char s_disc[] =
        "skeleton disc\nx -8\ny -8\nsize 16 16\nfps 2\nbone root\nslot root.hand attachment disc\n"
        "skin default\nattachment root.hand.disc region\ncircle 0 0 5 color ff0000ff\nend\nend\n";
    file_written("skel/disc.skeleton", s_disc);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/disc.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/disc.skeleton", s_disc, 1ULL);
    (void)editor_stepped(key, "skel/disc.skeleton");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    EMBED_CALL(r2d_skeleton_camera.placed, R2dSkeletonEditorCfg, .zoom = 32.0f, .x = 8.0f, .y = 8.0f);
    const Rect box = arm_box(frame);
    drawn(raster, work, frame, palette);
    const Color inside = pixel_at(raster, box.x + 64 + 110, box.y + 64 + 110);
    const Color outside = pixel_at(raster, box.x + 64 + 116, box.y + 64 + 116);
    cli_check((inside == 0xffff0000u) && (outside != inside) && ((outside & 0x00ff0000u) < 0x00800000u),
              "the viewport draws a shape at the pixels of the window");
    setting_put(R2D_SKELETON_SETTING_PIXEL_GRID, 1);
    drawn(raster, work, frame, palette);
    const Color grid = pixel_at(raster, box.x + 64 + 110, box.y + 64 + 110);
    cli_check((grid == pixel_at(raster, box.x + 64 + 116, box.y + 64 + 116)) && (grid != inside),
              "with Pixel grid on, the viewport shows the pixels of the skeleton");
    setting_put(R2D_SKELETON_SETTING_PIXEL_GRID, 0);
    EMBED_CALL(r2d_skeleton_camera.placed, R2dSkeletonEditorCfg, .zoom = 0.0f);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    static CheckRoom room;
    if (!room_begun(&room, "skeleton_editor_keys_tree"))
    {
        return cli_on_check();
    }
    bone_keys_checked(&room.raster, &room.work, &room.frame, room.palette);
    slot_keys_checked(&room.raster, &room.work, &room.frame, room.palette);
    draw_order_checked(&room.raster, &room.work, &room.frame, room.palette);
    drawn_folders_checked(&room.work, &room.frame);
    events_checked(&room.raster, &room.work, &room.frame, room.palette);
    constraints_checked(&room.raster, &room.work, &room.frame, room.palette);
    sequences_checked(&room.raster, &room.work, &room.frame, room.palette);
    graph_dots_checked(&room.work, &room.frame);
    dots_checked(&room.work, &room.frame);
    position_checked(&room.raster, &room.work, &room.frame, room.palette);
    grid_checked(&room.raster, &room.work, &room.frame, room.palette);
    curves_checked(&room.work, &room.frame);
    constrained_checked(&room.work, &room.frame);
    sync_sheet_checked(&room.work, &room.frame);
    camera_checked(&room.raster, &room.work, &room.frame, room.palette);
    reset_checked(&room.work, &room.frame);
    sharp_checked(&room.raster, &room.work, &room.frame, room.palette);
    return room_ended(&room);
}
