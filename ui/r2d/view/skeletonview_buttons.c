// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_buttons.c: the strip of buttons at the foot of the Graph, with the words of Spine. The curve buttons
// come first, then the preset buttons, the axes buttons with Snapping, the handle modes, and Store and Swap. A gap
// stands between two groups. A press on a button gives it to the Graph of the editor (skeleton_editor.h).
//
// The Favor slider stands in the bar at the top of the Graph, before Frame and Auto. Its mode button shows its mode,
// and a press steps to the next mode, or to the mode before with Shift. The slider and the heart of Spine follow.
//
// Lock, Refresh and Select of Spine stand in the bar of the Graph and of the Dopesheet, after the controls of the
// playback. Each acts on the view on show. Current follows the lock in the bar of the Dopesheet, and is lit while it is
// on. The frame field follows Current, then Loop Start and End with their boxes. A press on a field opens it.
//
// The strip at the foot of the Dopesheet holds the clipboard buttons Copy, Cut, Delete and Paste. Shift, Offset and
// Adjust follow them, each lit while it is on
#include "skeletonview_internal.h"

#include "../../../includes/window/input_event.h"

// the width of a tool of the toolbar: the square of its icon, with its text label after it where the toolbar shows them
EMBED_INLINE int skeletonview_tool_width(const SkeletonviewCtx *args)
{
    return args->pixels + (args->laid->labels ? EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = args->work,
                                                           .text = args->text)
                                              : 0);
}

// The main toolbar measured with its text labels as `labels` of the layout has them. Each part takes its width at the
// place 0, `pixels` high. The answer is the width of a number field, and 0 where the bar has no place for them
EMBED_INLINE int skeletonview_toolbar_measured(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    SkeletonviewLaid *const laid = args->laid_out;
    const int high = args->pixels;
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    const int animate = args->shown->mode == R2D_SKELETON_EDITOR_ANIMATE;
    const int button = animate ? high : 0;
    laid->posing = (Rect){0, 0,
                          EMBED_CALL(skeletonview_tool_width, SkeletonviewCtx, .work = work, .laid = laid,
                                     .pixels = high, .text = r2d_skeletonview_pose),
                          high};
    laid->creating = (Rect){0, 0,
                            EMBED_CALL(skeletonview_tool_width, SkeletonviewCtx, .work = work, .laid = laid,
                                       .pixels = high, .text = r2d_skeletonview_create),
                            high};
    laid->weighing = (Rect){0, 0,
                            EMBED_CALL(skeletonview_tool_width, SkeletonviewCtx, .work = work, .laid = laid,
                                       .pixels = high, .text = R2D_SKELETONVIEW_WEIGHTS_WORD),
                            high};
    laid->automatic = (Rect){
        0, 0,
        animate ? EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = r2d_skeletonview_auto) : 0,
        animate ? high : 0};
    const int column = (laid->creating.width > laid->posing.width) ? laid->creating.width : laid->posing.width;
    // the parts take their widths first, and the number fields then share the rest of the toolbar
    int used = (7 * pad) + column + (2 * gap) + laid->weighing.width + laid->automatic.width;
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_WORDS; at += 1u)
    {
        const int tool = at < R2D_SKELETONVIEW_TOOLS;
        const int width = tool ? EMBED_CALL(skeletonview_tool_width, SkeletonviewCtx, .work = work, .laid = laid,
                                            .pixels = high, .text = r2d_skeletonview_words[at])
                               : EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work,
                                            .text = r2d_skeletonview_words[at]);
        laid->words[at] = (Rect){0, 0, width, high};
        used += width + gap + (tool ? button : 0);
    }
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_TOOLS; at += 1u)
    {
        laid->keying[at] = (Rect){0, 0, button, button};
    }
    return EMBED_CALL(skeletonview_values_width, SkeletonviewCtx, .work = work, .laid = laid,
                      .pixels = laid->bar.width - used);
}

// the main toolbar moved right by its share of the room after it, as Toolbar position asks: none, half or all
EMBED_INLINE int skeletonview_toolbar_shift(const SkeletonviewCtx *args)
{
    // the setting is 2 at most
    const int share = (int)EMBED_CALL(r2d_skeleton_size.value, R2dSkeletonSizeCfg, .at = R2D_SKELETON_SIZE_TOOLBAR);
    const int room = args->laid->bar.x + args->laid->bar.width - args->x;
    return (room > 0) ? ((room * share) / 2) : 0;
}

void skeletonview_rows_laid(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    SkeletonviewLaid *const laid = args->laid_out;
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    const int high = bar - (2 * gap);
    const int animate = args->shown->mode == R2D_SKELETON_EDITOR_ANIMATE;
    const unsigned int labels = EMBED_CALL(r2d_skeleton_size.value, R2dSkeletonSizeCfg, .at = R2D_SKELETON_SIZE_LABELS);
    laid->labels = labels != R2D_SKELETON_LABELS_HIDDEN;
    int field = EMBED_CALL(skeletonview_toolbar_measured, SkeletonviewCtx, .work = work, .shown = args->shown,
                           .laid_out = laid, .pixels = high);
    if ((field == 0) && (labels == R2D_SKELETON_LABELS_AUTOMATIC))
    {
        // the toolbar does not fit with its text labels
        laid->labels = 0;
        field = EMBED_CALL(skeletonview_toolbar_measured, SkeletonviewCtx, .work = work, .shown = args->shown,
                           .laid_out = laid, .pixels = high);
    }
    const int top = laid->bar.y + gap;
    int x = laid->bar.x + pad;
    // The Pose tool stands first, apart from the tools by a word's padding more, as in the toolbar of Spine. Create
    // stands under it in setup mode, and the column keeps its width in animate mode
    const int column = (laid->creating.width > laid->posing.width) ? laid->creating.width : laid->posing.width;
    laid->posing.x = x;
    laid->creating = (Rect){x, top + high + gap, animate ? 0 : laid->creating.width, animate ? 0 : high};
    x += column + gap;
    laid->weighing.x = x;
    x += laid->weighing.width + gap + (2 * pad);
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_WORDS; at += 1u)
    {
        const int from = x;
        const int tool = at < R2D_SKELETONVIEW_TOOLS;
        laid->words[at].x = x;
        x += laid->words[at].width;
        if (tool)
        {
            laid->keying[at].x = x;
            const int fields =
                EMBED_CALL(skeletonview_values_column, SkeletonviewCtx, .work = work, .at = at, .pixels = field);
            x += laid->keying[at].width;
            x = (x > (from + fields)) ? x : (from + fields);
        }
        // the axes stand apart from the tools by a word's padding more
        x += gap + ((at + 1u == R2D_SKELETONVIEW_TOOLS) ? (2 * pad) : 0);
    }
    laid->automatic.x = x + (2 * pad);
    const int shift = EMBED_CALL(skeletonview_toolbar_shift, SkeletonviewCtx, .laid = laid,
                                 .x = laid->automatic.x + laid->automatic.width + pad);
    Rect *const parts[3] = {&laid->posing, &laid->weighing, &laid->automatic};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        parts[at]->x += shift;
        parts[at]->y = top;
    }
    laid->creating.x += shift;
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_WORDS; at += 1u)
    {
        laid->words[at].x += shift;
        laid->words[at].y = top;
    }
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_TOOLS; at += 1u)
    {
        laid->keying[at].x += shift;
        laid->keying[at].y = top;
    }
    EMBED_CALL(skeletonview_values_laid, SkeletonviewCtx, .work = work, .shown = args->shown, .laid_out = laid,
               .pixels = field);
    // Compensation stands under the axes
    const Rect axes = laid->words[R2D_SKELETONVIEW_TOOLS];
    int under = axes.x;
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_COMPENSATE_WORDS; at += 1u)
    {
        const int width =
            EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = r2d_skeletonview_compensate[at]);
        laid->compensating[at] = (Rect){under, axes.y + axes.height + gap, width, high};
        under += width + gap;
    }
    // a region changes in setup mode alone, and so Pixels stands there alone
    const int snapping =
        animate ? 0
                : EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = r2d_skeletonview_pixels);
    laid->pixels = (Rect){under, axes.y + axes.height + gap, snapping, animate ? 0 : high};
    x = laid->viewport.x + pad;
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_MODES; at += 1u)
    {
        const int width =
            EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = r2d_skeletonview_modes[at]);
        laid->modes[at] = (Rect){x, laid->viewport.y + gap, width, high};
        x += width;
    }
    const int warns = args->shown->problems.count != 0u;
    laid->problems = (Rect){laid->viewport.x + laid->viewport.width - high - pad, laid->viewport.y + gap,
                            warns ? high : 0, warns ? high : 0};
    // the controls of the playback stand in the bar of the Dopesheet, which Toolbar hides
    const int side = ((laid->sheet.height != 0) && (laid->head.height != 0)) ? high : 0;
    x = laid->sheet.x + pad;
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_CONTROLS; at += 1u)
    {
        laid->controls[at] = (Rect){x, laid->sheet.y + gap, side, side};
        x += side + gap;
    }
    // the tabs stand at the right of the strip of the controls, and Frame and Auto of the Graph before them
    const int graph = (side != 0) && (args->shown->tab == R2D_SKELETON_EDITOR_GRAPH);
    x = laid->sheet.x + laid->sheet.width - pad;
    for (unsigned int at = R2D_SKELETONVIEW_TABS; at > 0u; at -= 1u)
    {
        const int width = (side != 0) ? EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work,
                                                   .text = r2d_skeletonview_tabs[at - 1u])
                                      : 0;
        x -= width;
        laid->tabs[at - 1u] = (Rect){x, laid->sheet.y + gap, width, side};
    }
    x -= 2 * pad;
    for (unsigned int at = R2D_SKELETONVIEW_PLOT_WORDS; at > 0u; at -= 1u)
    {
        const int width = graph ? EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work,
                                             .text = r2d_skeletonview_plot_words[at - 1u])
                                : 0;
        x -= width;
        laid->plotting[at - 1u] = (Rect){x, laid->sheet.y + gap, width, graph ? side : 0};
    }
}

void skeletonview_strip_laid(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    SkeletonviewLaid *const laid = args->laid_out;
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    const int high = bar - (2 * gap);
    // the strip of the Graph lays out in the tab Graph alone, and the strip of the Dopesheet in its own tab
    const int footed = (laid->foot.height >= bar) && (args->shown->tab == R2D_SKELETON_EDITOR_GRAPH);
    const int sheet_footed = (laid->foot.height >= bar) && (args->shown->tab == R2D_SKELETON_EDITOR_DOPESHEET);
    // the groups of the strip, each with the places of its buttons, its words and its count
    const struct
    {
        Rect *rects;
        const char *const *words;
        unsigned int count;
    } groups[5] = {{laid->curving, r2d_skeletonview_curve_words, R2D_SKELETONVIEW_CURVE_WORDS},
                   {laid->shaping, r2d_skeletonview_preset_words, R2D_SKELETONVIEW_PRESET_WORDS},
                   {laid->snapping, r2d_skeletonview_snap_words, R2D_SKELETONVIEW_SNAP_WORDS},
                   {laid->handling, r2d_skeletonview_handle_words, R2D_SKELETONVIEW_HANDLE_WORDS},
                   {laid->storing, r2d_skeletonview_store_words, R2D_SKELETONVIEW_STORE_WORDS}};
    int x = laid->foot.x + pad;
    for (unsigned int group = 0u; group < 5u; group += 1u)
    {
        for (unsigned int at = 0u; at < groups[group].count; at += 1u)
        {
            const int width = footed ? EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work,
                                                  .text = groups[group].words[at])
                                     : 0;
            groups[group].rects[at] = (Rect){x, laid->foot.y + gap, width, footed ? high : 0};
            x += width;
        }
        x += 2 * pad;
    }
    // the mode button takes the width of the widest mode, and the heart is a square
    int widest = 0;
    for (unsigned int at = 0u; footed && (at < R2D_SKELETONVIEW_FAVOR_WORDS); at += 1u)
    {
        const int width = EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work,
                                     .text = r2d_skeletonview_favor_words[at]);
        widest = (width > widest) ? width : widest;
    }
    const int slider =
        footed ? EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_FAVOR_WIDTH)
               : 0;
    // the group ends a gap before Frame, from the right: the heart, the slider and the mode button
    const Rect frame = laid->plotting[0];
    const int tall = footed ? frame.height : 0;
    const int heart = frame.x - (2 * pad) - tall;
    laid->favoring[2] = (Rect){heart, frame.y, tall, tall};
    laid->favoring[1] = (Rect){heart - pad - slider, frame.y, slider, tall};
    laid->favoring[0] = (Rect){heart - (2 * pad) - slider - widest, frame.y, widest, tall};
    // The lock is a square after the controls of the playback, and its words follow. They stand in the bar of the
    // Graph and of the Dopesheet, at the height of the controls
    const Rect last = laid->controls[R2D_SKELETONVIEW_CONTROLS - 1u];
    const int side = last.height;
    // while the Dopesheet follows the Graph, it hides its lock and its filter button
    const int unlocked = (args->shown->tab == R2D_SKELETON_EDITOR_DOPESHEET) &&
                         args->shown->view_settings[R2D_SKELETON_SETTING_SYNC] && !args->shown->sync_sheeted;
    const int lock = unlocked ? 0 : side;
    int place = last.x + last.width + (2 * pad);
    laid->locking[0] = (Rect){place, last.y, lock, lock};
    place += lock;
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_LOCK_WORDS; at += 1u)
    {
        const int width = (lock > 0) ? EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work,
                                                  .text = r2d_skeletonview_lock_words[at])
                                     : 0;
        laid->locking[at + 1u] = (Rect){place, last.y, width, lock};
        place += width;
    }
    // Current follows the lock in the bar of the Dopesheet alone, and the frame on show follows it
    const int sheet = (side > 0) && (args->shown->tab == R2D_SKELETON_EDITOR_DOPESHEET);
    laid->current =
        (Rect){place + (2 * pad), last.y,
               sheet ? EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = "Current") : 0,
               sheet ? side : 0};
    // The frame field follows Current, or the lock in the Graph. Loop Start and End follow it in the Dopesheet, each
    // with its box
    const int digits = EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = "00000");
    int field = laid->current.x + laid->current.width + (sheet ? (2 * pad) : 0);
    laid->fields[R2D_SKELETON_FIELD_FRAME] = (Rect){field, last.y, (side > 0) ? digits : 0, side};
    field += digits + (2 * pad);
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_LOOP_WORDS; at += 1u)
    {
        const int width = sheet ? EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work,
                                             .text = r2d_skeletonview_loop_words[at])
                                : 0;
        laid->looping[at] = (Rect){field, last.y, width, sheet ? side : 0};
        laid->fields[R2D_SKELETON_FIELD_START + at] =
            (Rect){field + width, last.y, sheet ? digits : 0, sheet ? side : 0};
        field += sheet ? (width + digits + pad) : 0;
    }
    // The clipboard buttons stand at the left of the strip at the foot of the Dopesheet, and Shift and Offset follow
    // them after a gap
    place = laid->foot.x + pad;
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_CLIP_WORDS; at += 1u)
    {
        const int width = sheet_footed ? EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work,
                                                    .text = r2d_skeletonview_clip_words[at])
                                       : 0;
        laid->clipping[at] = (Rect){place, laid->foot.y + gap, width, sheet_footed ? high : 0};
        place += width;
    }
    place += 2 * pad;
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_SHIFT_WORDS; at += 1u)
    {
        const int width = sheet_footed ? EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work,
                                                    .text = r2d_skeletonview_shift_words[at])
                                       : 0;
        laid->shifting[at] = (Rect){place, laid->foot.y + gap, width, sheet_footed ? high : 0};
        place += width;
    }
}

float skeletonview_favor_place(const SkeletonviewCtx *args)
{
    const Rect track = args->laid->favoring[1];
    const int half = track.width / 2;
    // a place on the screen is far inside the range of a float
    return (half > 0) ? ((float)(args->work->x - (track.x + half)) / (float)half) : 0.0f;
}

// The press of `work` on Lock, Refresh, Select or Key shown. Select puts the cursor of the text on the first record on
// show. WORK_PASSED for another part
static unsigned int skeletonview_lock_press(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const unsigned int part = work->index - R2D_SKELETONVIEW_LOCKING;
    if (part == 0u)
    {
        EMBED_CALL(r2d_skeleton_rows.locked, R2dSkeletonEditorCfg, .key = EMBED_NULL);
        return WORK_TAKEN;
    }
    if (part == 1u)
    {
        EMBED_CALL(r2d_skeleton_rows.refreshed, R2dSkeletonEditorCfg, .key = EMBED_NULL);
        return WORK_TAKEN;
    }
    if (part == 3u)
    {
        return EMBED_CALL(r2d_skeleton_key.shown, R2dSkeletonEditorCfg, .key = EMBED_NULL) ? WORK_EDITED : WORK_TAKEN;
    }
    if (part != 2u)
    {
        return WORK_PASSED;
    }
    const unsigned long long line = EMBED_CALL(r2d_skeleton_rows.selected, R2dSkeletonEditorCfg, .key = EMBED_NULL);
    if (line == 0ULL)
    {
        return WORK_TAKEN;
    }
    R2dSkeletonEditorShown shown;
    SkeletonviewLaid laid;
    EMBED_CALL(skeletonview_read, SkeletonviewCtx, .work = work, .shown_out = &shown, .laid_out = &laid);
    EMBED_CALL(skeletonview_line_picked, SkeletonviewCtx, .shown = &shown, .line = line);
    EMBED_CALL(skeletonview_cursor_put, SkeletonviewCtx, .key = shown.key, .line = line);
    return WORK_CURSOR;
}

// The press of `work` on the Favor group: the mode button, the slider, or the heart. WORK_PASSED for another part
static unsigned int skeletonview_favor_press(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const unsigned int part = work->index - R2D_SKELETONVIEW_FAVORING;
    if (part == 0u)
    {
        R2dSkeletonEditorShown shown;
        SkeletonviewLaid laid;
        EMBED_CALL(skeletonview_read, SkeletonviewCtx, .work = work, .shown_out = &shown, .laid_out = &laid);
        const unsigned int step = ((work->mods & MOD_SHIFT) != 0u) ? (R2D_SKELETONVIEW_FAVOR_WORDS - 1u) : 1u;
        EMBED_CALL(r2d_skeleton_favor.moded, R2dSkeletonEditorCfg,
                   .at = (shown.graph_favor_mode + step) % R2D_SKELETONVIEW_FAVOR_WORDS);
        return WORK_TAKEN;
    }
    if (part == 1u)
    {
        R2dSkeletonEditorShown shown;
        SkeletonviewLaid laid;
        EMBED_CALL(skeletonview_read, SkeletonviewCtx, .work = work, .shown_out = &shown, .laid_out = &laid);
        // the knob jumps to the press, and the keys follow at once
        return (EMBED_CALL(r2d_skeleton_favor.grabbed, R2dSkeletonEditorCfg, .key = EMBED_NULL) &&
                EMBED_CALL(r2d_skeleton_favor.moved, R2dSkeletonEditorCfg,
                           .x = EMBED_CALL(skeletonview_favor_place, SkeletonviewCtx, .work = work, .laid = &laid)))
                   ? WORK_EDITED
                   : WORK_TAKEN;
    }
    if (part == 2u)
    {
        EMBED_CALL(r2d_skeleton_favor.centered, R2dSkeletonEditorCfg, .key = EMBED_NULL);
        return WORK_TAKEN;
    }
    return EMBED_CALL(skeletonview_lock_press, SkeletonviewCtx, .work = work);
}

// the press on the clipboard buttons, after the strip and before the Favor group
static unsigned int skeletonview_clip_press(const SkeletonviewCtx *args);

unsigned int skeletonview_strip_press(const SkeletonviewCtx *args)
{
    const unsigned int index = args->work->index;
    // The place of the press in each group. A press before a group wraps to a large place, past the group
    const unsigned int curve = index - R2D_SKELETONVIEW_CURVING;
    const unsigned int preset = index - R2D_SKELETONVIEW_SHAPING;
    const unsigned int snap = index - R2D_SKELETONVIEW_SNAPPING;
    const unsigned int mode = index - R2D_SKELETONVIEW_HANDLING;
    const unsigned int store = index - R2D_SKELETONVIEW_STORING;
    if (curve < R2D_SKELETONVIEW_CURVE_WORDS)
    {
        return EMBED_CALL(r2d_skeleton_graph.curved, R2dSkeletonEditorCfg, .curve = curve) ? WORK_EDITED : WORK_TAKEN;
    }
    if (preset < R2D_SKELETONVIEW_PRESET_WORDS)
    {
        return EMBED_CALL(r2d_skeleton_graph.shaped, R2dSkeletonEditorCfg, .preset = preset) ? WORK_EDITED : WORK_TAKEN;
    }
    if (snap < R2D_SKELETONVIEW_SNAP_WORDS - 1u)
    {
        EMBED_CALL(r2d_skeleton_graph.axis_turned, R2dSkeletonEditorCfg, .at = snap);
        return WORK_TAKEN;
    }
    if (snap == R2D_SKELETONVIEW_SNAP_WORDS - 1u)
    {
        EMBED_CALL(r2d_skeleton_graph.snapping_turned, R2dSkeletonEditorCfg, .key = EMBED_NULL);
        return WORK_TAKEN;
    }
    if (mode < R2D_SKELETONVIEW_HANDLE_WORDS)
    {
        EMBED_CALL(r2d_skeleton_graph.handle_moded, R2dSkeletonEditorCfg, .at = mode);
        return WORK_TAKEN;
    }
    if (store == 0u)
    {
        (void)EMBED_CALL(r2d_skeleton_graph.stored, R2dSkeletonEditorCfg, .key = EMBED_NULL);
        return WORK_TAKEN;
    }
    if (store == 1u)
    {
        return EMBED_CALL(r2d_skeleton_graph.swapped, R2dSkeletonEditorCfg, .key = EMBED_NULL) ? WORK_EDITED
                                                                                               : WORK_TAKEN;
    }
    if (index == R2D_SKELETONVIEW_SHIFTING)
    {
        EMBED_CALL(r2d_skeleton_sheet.shift_turned, R2dSkeletonEditorCfg, .key = EMBED_NULL);
        return WORK_TAKEN;
    }
    if (index == R2D_SKELETONVIEW_SHIFTING + 1u)
    {
        EMBED_CALL(r2d_skeleton_sheet.offset_turned, R2dSkeletonEditorCfg, .key = EMBED_NULL);
        return WORK_TAKEN;
    }
    if (index == R2D_SKELETONVIEW_SHIFTING + 2u)
    {
        EMBED_CALL(r2d_skeleton_sheet.adjust_turned, R2dSkeletonEditorCfg, .key = EMBED_NULL);
        return WORK_TAKEN;
    }
    return EMBED_CALL(skeletonview_clip_press, SkeletonviewCtx, .work = args->work);
}

// The press of `work` on Copy, Cut, Delete or Paste of the bar of the Dopesheet. WORK_PASSED for another part
static unsigned int skeletonview_clip_press(const SkeletonviewCtx *args)
{
    const unsigned int index = args->work->index;
    if ((index >= R2D_SKELETONVIEW_FIELD) && (index < R2D_SKELETONVIEW_FIELD + R2D_SKELETON_FIELDS))
    {
        EMBED_CALL(r2d_skeleton_field.opened, R2dSkeletonEditorCfg, .at = index - R2D_SKELETONVIEW_FIELD);
        return WORK_TAKEN;
    }
    if ((index >= R2D_SKELETONVIEW_LOOPING) && (index < R2D_SKELETONVIEW_LOOPING + R2D_SKELETONVIEW_LOOP_WORDS))
    {
        EMBED_CALL(r2d_skeleton_field.loop_set, R2dSkeletonEditorCfg, .at = index - R2D_SKELETONVIEW_LOOPING);
        return WORK_TAKEN;
    }
    if (args->work->index == R2D_SKELETONVIEW_CURRENT)
    {
        EMBED_CALL(r2d_skeleton_sheet.current_turned, R2dSkeletonEditorCfg, .key = EMBED_NULL);
        return WORK_TAKEN;
    }
    const unsigned int clip = args->work->index - R2D_SKELETONVIEW_CLIPPING;
    if (clip == 0u)
    {
        (void)EMBED_CALL(r2d_skeleton_clip.copied, R2dSkeletonEditorCfg, .key = EMBED_NULL);
        return WORK_TAKEN;
    }
    if (clip == 1u)
    {
        return EMBED_CALL(r2d_skeleton_clip.cut, R2dSkeletonEditorCfg, .key = EMBED_NULL) ? WORK_EDITED : WORK_TAKEN;
    }
    if (clip == 2u)
    {
        return EMBED_CALL(r2d_skeleton_sheet.deleted, R2dSkeletonEditorCfg, .at = R2D_SKELETON_EDITOR_SHEET_KEYS)
                   ? WORK_EDITED
                   : WORK_TAKEN;
    }
    if (clip == 3u)
    {
        return EMBED_CALL(r2d_skeleton_clip.pasted, R2dSkeletonEditorCfg, .key = EMBED_NULL) ? WORK_EDITED : WORK_TAKEN;
    }
    return EMBED_CALL(skeletonview_favor_press, SkeletonviewCtx, .work = args->work);
}
