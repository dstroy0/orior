// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_preferences.c: the floating Preferences of the skeleton view. The pane floats over each other part of
// the view, and the view keeps it inside its edges. Its title and a close mark stand in its top row. Under them stand
// the Dopesheet and then the tree, each with its view settings in the words of Spine.
//
// A drag of the title moves the pane, and a press on the close mark closes it. A press on a setting turns it on or
// off, and a setting is lit while it is on. A press on the ground of the pane does nothing
#include "skeletonview_internal.h"

// the title of the pane, and the name of each view whose settings it holds
static const char s_preferences_title[] = "Preferences";
static const char *const s_preferences_sections[R2D_SKELETONVIEW_PREFERENCE_SECTIONS] = {"Dopesheet", "Tree"};

// the words of the settings, as Spine names them, in the order of R2D_SKELETON_SETTING_*
static const char *const s_preferences_words[R2D_SKELETONVIEW_PREFERENCE_ROWS] = {"Toolbar",
                                                                                  "Rows",
                                                                                  "Sync",
                                                                                  "Show all skin attachments",
                                                                                  "Hide skin names",
                                                                                  "Hide skin bones and constraints",
                                                                                  "Hide viewport skin bones"};

// the first setting of the section after the Dopesheet, the first setting of the tree
#define PREFERENCES_TREE_FIRST R2D_SKELETON_SETTING_SKIN_ATTACHMENTS
_Static_assert(R2D_SKELETONVIEW_PREFERENCE_ROWS == R2D_SKELETON_SETTINGS,
               "skeletonview_preferences.c: the pane has a row for each view setting of the editor");

void skeletonview_preferences_laid(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    SkeletonviewLaid *const laid = args->laid_out;
    const R2dSkeletonEditorShown *const shown = args->shown;
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_PREFERENCE_PARTS; at += 1u)
    {
        laid->pane_parts[at] = (Rect){0, 0, 0, 0};
    }
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_PREFERENCE_SECTIONS; at += 1u)
    {
        laid->pane_sections[at] = (Rect){0, 0, 0, 0};
    }
    if (!shown->preferences_open)
    {
        return;
    }
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    const int high = bar - (2 * gap);
    int widest = EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = s_preferences_title) + high;
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_PREFERENCE_SECTIONS; at += 1u)
    {
        const int section =
            EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = s_preferences_sections[at]);
        widest = (section > widest) ? section : widest;
    }
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_PREFERENCE_ROWS; at += 1u)
    {
        const int width =
            EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = s_preferences_words[at]);
        widest = (width > widest) ? width : widest;
    }
    const Rect view = work->rect;
    // the rows of the pane are few, and the pane is a few hundred pixels at most
    const int width = widest + (2 * pad);
    const int height =
        ((1 + (int)R2D_SKELETONVIEW_PREFERENCE_SECTIONS + (int)R2D_SKELETONVIEW_PREFERENCE_ROWS) * high) + (2 * pad) +
        ((int)R2D_SKELETONVIEW_PREFERENCE_SECTIONS * gap);
    // a place of the pane is a few thousand pixels, far inside a float and an int
    const int placed_x = view.x + (int)shown->preferences_place[0];
    const int placed_y = view.y + (int)shown->preferences_place[1];
    // the pane starts at the top right of the viewport, under the mode switch
    const int wanted_x = shown->preferences_placed ? placed_x : (laid->viewport.x + laid->viewport.width - width - pad);
    const int wanted_y = shown->preferences_placed ? placed_y : (laid->viewport.y + bar);
    const int right = view.x + view.width - width;
    const int foot = view.y + view.height - height;
    const int x = (wanted_x > right) ? right : ((wanted_x < view.x) ? view.x : wanted_x);
    const int y = (wanted_y > foot) ? foot : ((wanted_y < view.y) ? view.y : wanted_y);
    laid->pane_parts[0] = (Rect){x, y, width, height};
    laid->pane_parts[1] = (Rect){x + pad, y + pad, width - (2 * pad) - high, high};
    laid->pane_parts[2] = (Rect){x + width - pad - high, y + pad, high, high};
    // each section stands over its settings, with a gap above it
    int row_y = y + pad + high;
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_PREFERENCE_ROWS; at += 1u)
    {
        const unsigned int section = (at < PREFERENCES_TREE_FIRST) ? 0u : 1u;
        if ((at == 0u) || (at == PREFERENCES_TREE_FIRST))
        {
            laid->pane_sections[section] = (Rect){x + pad, row_y + gap, width - (2 * pad), high};
            row_y += gap + high;
        }
        laid->pane_parts[3u + at] = (Rect){x + pad, row_y, width - (2 * pad), high};
        row_y += high;
    }
}

int skeletonview_preferences_hit(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const SkeletonviewLaid *const laid = args->laid;
    // a part of the pane stands over its ground, and so the search goes from the last part to the ground
    for (unsigned int at = R2D_SKELETONVIEW_PREFERENCE_PARTS; at > 0u; at -= 1u)
    {
        if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = laid->pane_parts[at - 1u], .x = work->x,
                       .y = work->y))
        {
            *work->index_out = R2D_SKELETONVIEW_PREFERENCES + at - 1u;
            return 1;
        }
    }
    return 0;
}

unsigned int skeletonview_preferences_press(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const unsigned int index = work->index;
    if ((index < R2D_SKELETONVIEW_PREFERENCES) ||
        (index >= R2D_SKELETONVIEW_PREFERENCES + R2D_SKELETONVIEW_PREFERENCE_PARTS))
    {
        return WORK_PASSED;
    }
    const unsigned int part = index - R2D_SKELETONVIEW_PREFERENCES;
    const Rect pane = args->laid->pane_parts[0];
    if (part == 1u)
    {
        // the grip is the place of the press in the pane, a few hundred pixels at most
        EMBED_CALL(r2d_skeleton_preferences.held, R2dSkeletonEditorCfg, .x = (float)(work->x - pane.x),
                   .y = (float)(work->y - pane.y));
    }
    else if (part == 2u)
    {
        EMBED_CALL(r2d_skeleton_preferences.turned, R2dSkeletonEditorCfg, .key = NULL);
    }
    else if (part >= 3u)
    {
        EMBED_CALL(r2d_skeleton_sheet.setting_turned, R2dSkeletonEditorCfg, .at = part - 3u);
    }
    return WORK_TAKEN;
}

int skeletonview_preferences_dragged(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const R2dSkeletonEditorShown *const shown = args->shown;
    if (!shown->preferences_held)
    {
        return 0;
    }
    // a place in the view is a few thousand pixels, far inside a float
    return EMBED_CALL(r2d_skeleton_preferences.placed, R2dSkeletonEditorCfg,
                      .x = (float)(work->x - work->rect.x) - shown->preferences_grip[0],
                      .y = (float)(work->y - work->rect.y) - shown->preferences_grip[1]);
}

void skeletonview_preferences_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const SkeletonviewLaid *const laid = args->laid;
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = laid->pane_parts[0]))
    {
        return;
    }
    EMBED_CALL(skeletonview_panel_draw, SkeletonviewCtx, .work = work, .rect = laid->pane_parts[0]);
    const Rect title = laid->pane_parts[1];
    EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = title, .x = title.x,
               .text = s_preferences_title, .length = sizeof(s_preferences_title) - 1u, .color = palette->text);
    EMBED_CALL(skeletonview_control_draw, SkeletonviewCtx, .work = work, .rect = laid->pane_parts[2], .text = "close",
               .lit = 0ULL);
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_PREFERENCE_SECTIONS; at += 1u)
    {
        const Rect section = laid->pane_sections[at];
        const char *const words = s_preferences_sections[at];
        EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = section, .x = section.x, .text = words,
                   .length = EMBED_CALL(skeletonview_word_length, SkeletonviewCtx, .text = words),
                   .color = palette->text_2);
    }
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_PREFERENCE_ROWS; at += 1u)
    {
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = laid->pane_parts[3u + at],
                   .text = s_preferences_words[at], .lit = (unsigned long long)(args->shown->view_settings[at] != 0));
    }
}
