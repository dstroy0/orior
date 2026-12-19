// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_buttons.c: the strip of buttons at the foot of the Graph, with the words of Spine. The curve buttons
// come first, then the preset buttons, the axes buttons with Snapping, the handle modes, and Store and Swap. A gap
// stands between two groups. A press on a button gives it to the Graph of the editor (skeleton_editor.h)
#include "skeletonview_internal.h"

// the curve buttons of the Graph, as Spine names its curves, in the order of REDDO2D_CURVE_*
const char *const gui_skeletonview_curve_words[GUI_SKELETONVIEW_CURVE_WORDS] = {"Linear", "Stepped", "Bezier"};
// the preset buttons of the Graph, as Spine names them, in the order of REDDO2D_DOPESHEET_AUTOMATIC and on
const char *const gui_skeletonview_preset_words[GUI_SKELETONVIEW_PRESET_WORDS] = {"Automatic", "Separate", "Flat",
                                                                                  "Bounce",    "Ease out", "Ease in"};
// the axes buttons in the order of the bits of CLI_SKELETON_GRAPH_LEFT_RIGHT and on, then Snapping
const char *const gui_skeletonview_snap_words[GUI_SKELETONVIEW_SNAP_WORDS] = {"Left/right", "Up/down", "Snapping"};
// the handle modes, in the order of the modes of the editor
const char *const gui_skeletonview_handle_words[GUI_SKELETONVIEW_HANDLE_WORDS] = {"Value", "Shape"};
const char *const gui_skeletonview_store_words[GUI_SKELETONVIEW_STORE_WORDS] = {"Store", "Swap"};

void skeletonview_strip_laid(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    SkeletonviewLaid *const laid = args->laid_out;
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_BAR);
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_PAD);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_GAP);
    const int high = bar - (2 * gap);
    const int footed = laid->foot.height >= bar;
    // the groups of the strip, each with the places of its buttons, its words and its count
    const struct
    {
        Rect *rects;
        const char *const *words;
        unsigned int count;
    } groups[5] = {{laid->curving, gui_skeletonview_curve_words, GUI_SKELETONVIEW_CURVE_WORDS},
                   {laid->shaping, gui_skeletonview_preset_words, GUI_SKELETONVIEW_PRESET_WORDS},
                   {laid->snapping, gui_skeletonview_snap_words, GUI_SKELETONVIEW_SNAP_WORDS},
                   {laid->handling, gui_skeletonview_handle_words, GUI_SKELETONVIEW_HANDLE_WORDS},
                   {laid->storing, gui_skeletonview_store_words, GUI_SKELETONVIEW_STORE_WORDS}};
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
}

unsigned int skeletonview_strip_press(const SkeletonviewCtx *args)
{
    const unsigned int index = args->work->index;
    // The place of the press in each group. A press before a group wraps to a large place, past the group
    const unsigned int curve = index - GUI_SKELETONVIEW_CURVING;
    const unsigned int preset = index - GUI_SKELETONVIEW_SHAPING;
    const unsigned int snap = index - GUI_SKELETONVIEW_SNAPPING;
    const unsigned int mode = index - GUI_SKELETONVIEW_HANDLING;
    const unsigned int store = index - GUI_SKELETONVIEW_STORING;
    if (curve < GUI_SKELETONVIEW_CURVE_WORDS)
    {
        return EMBED_CALL(cli_skeleton_graph.curved, CliSkeletonEditorCfg, .curve = curve) ? WORK_EDITED : WORK_TAKEN;
    }
    if (preset < GUI_SKELETONVIEW_PRESET_WORDS)
    {
        return EMBED_CALL(cli_skeleton_graph.shaped, CliSkeletonEditorCfg, .preset = preset) ? WORK_EDITED : WORK_TAKEN;
    }
    if (snap < GUI_SKELETONVIEW_SNAP_WORDS - 1u)
    {
        EMBED_CALL(cli_skeleton_graph.axis_turned, CliSkeletonEditorCfg, .at = snap);
        return WORK_TAKEN;
    }
    if (snap == GUI_SKELETONVIEW_SNAP_WORDS - 1u)
    {
        EMBED_CALL(cli_skeleton_graph.snapping_turned, CliSkeletonEditorCfg, .key = NULL);
        return WORK_TAKEN;
    }
    if (mode < GUI_SKELETONVIEW_HANDLE_WORDS)
    {
        EMBED_CALL(cli_skeleton_graph.handle_moded, CliSkeletonEditorCfg, .at = mode);
        return WORK_TAKEN;
    }
    if (store == 0u)
    {
        (void)EMBED_CALL(cli_skeleton_graph.stored, CliSkeletonEditorCfg, .key = NULL);
        return WORK_TAKEN;
    }
    if (store == 1u)
    {
        return EMBED_CALL(cli_skeleton_graph.swapped, CliSkeletonEditorCfg, .key = NULL) ? WORK_EDITED : WORK_TAKEN;
    }
    return WORK_PASSED;
}
