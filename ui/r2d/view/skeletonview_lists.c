// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_lists.c: the floating Animations pane and the floating Skins pane of the skeleton view
// (skeletonview_panes.c), as the views of Spine with these names. Each one has the buttons New, Duplicate and Delete in
// its title and a list of the names.
//
// A press on a name makes that animation or that skin the active one. A double press opens Rename, and a right press
// selects the name in the tree. Each skin but `default` has a pin at the right edge of its name.
//
// The folders stand in the list as in the tree. A press selects a folder in the tree, and a right press expands or
// collapses it. The pin of a folder is that of each skin in it.
//
//
// The pinned skins stand in a second list at the foot of the Skins pane, and the top one wins. A drag of a name there
// changes their order, and a press on a pin takes it off
#include "skeletonview_internal.h"

// the width of a pane at the scale 1
#define LISTS_WIDTH 240

// the icons of the buttons of the title, in the order of R2D_SKELETONVIEW_LIST_NEW and those after it
static const char *const s_lists_buttons[R2D_SKELETONVIEW_LIST_BUTTONS] = {"plus", "copy", "trash"};

// the list of the pane `pane`: the animations or the skins
static unsigned int lists_of(unsigned int pane)
{
    return (pane == R2D_SKELETON_PANE_SKINS) ? R2D_SKELETON_LIST_SKINS : R2D_SKELETON_LIST_ANIMATIONS;
}

// The content of the pane `at` laid out: the buttons at the left of the close mark, and the names under the title
static void lists_laid(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    Rect *const parts = args->laid_out->panes[args->at];
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    const int width = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = LISTS_WIDTH);
    const int high = bar - (2 * gap);
    const int skins = args->at == R2D_SKELETON_PANE_SKINS;
    // the rows of a list are a few, far inside an int
    const int rows = (int)R2D_SKELETON_LIST_ROWS;
    const int height = skins ? ((2 * rows * high) + gap) : (rows * high);
    const Rect content = EMBED_CALL(skeletonview_pane_framed, SkeletonviewCtx, .work = work, .shown = args->shown,
                                    .laid_out = args->laid_out, .at = args->at, .rect = {0, 0, width, height});
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_LIST_BUTTONS; at += 1u)
    {
        const int from = (int)(R2D_SKELETONVIEW_LIST_BUTTONS - at) * high;
        parts[R2D_SKELETONVIEW_LIST_BUTTON + at] = (Rect){parts[2].x - from, parts[2].y, high, high};
    }
    const int name = skins ? (content.width - high) : content.width;
    const int lower = content.y + (rows * high) + gap;
    for (unsigned int at = 0u; at < R2D_SKELETON_LIST_ROWS; at += 1u)
    {
        const int down = (int)at * high;
        parts[R2D_SKELETONVIEW_LIST_NAME + at] = (Rect){content.x, content.y + down, name, high};
        if (skins)
        {
            parts[R2D_SKELETONVIEW_LIST_PIN + at] = (Rect){content.x + name, content.y + down, high, high};
            parts[R2D_SKELETONVIEW_LIST_PINNED + at] = (Rect){content.x, lower + down, name, high};
            parts[R2D_SKELETONVIEW_LIST_UNPIN + at] = (Rect){content.x + name, lower + down, high, high};
        }
    }
}

// The row `at` of the tree selected, with the cursor on its statement. The active animation and the active skin stay
static unsigned int lists_row_picked(const SkeletonviewCtx *args)
{
    const R2dSkeletonEditorShown *const shown = args->shown;
    if (shown->tree[args->at].kind == REDDO2D_TREE_FOLDER)
    {
        // a folder has no statement, and the selection ends before the pick
        const unsigned int ended = EMBED_CALL(skeletonview_selection_ended, SkeletonviewCtx, .shown = shown);
        EMBED_CALL(r2d_skeleton_editor.tree_picked, R2dSkeletonEditorCfg, .at = args->at);
        return ended;
    }
    // a row on show keeps its line past the pick
    const unsigned int line = shown->tree[args->at].line;
    EMBED_CALL(r2d_skeleton_editor.tree_picked, R2dSkeletonEditorCfg, .at = args->at);
    EMBED_CALL(skeletonview_cursor_put, SkeletonviewCtx, .key = shown->key, .line = line);
    EMBED_CALL(r2d_skeleton_vertices.shaped, R2dSkeletonEditorCfg, .key = shown->key, .line = line);
    return WORK_CURSOR;
}

// The edit `lit` of R2D_SKELETON_TREE_* begun on the row `at` of the tree, which the edit selects first
static unsigned int lists_edited(const SkeletonviewCtx *args)
{
    if (args->at >= args->shown->rows)
    {
        return WORK_TAKEN;
    }
    (void)EMBED_CALL(lists_row_picked, SkeletonviewCtx, .work = args->work, .shown = args->shown, .laid = args->laid,
                     .at = args->at);
    R2dSkeletonEditorShown shown;
    EMBED_CALL(r2d_skeleton_editor.view, R2dSkeletonEditorCfg, .shown_out = &shown);
    // an edit of the tree is one of a few
    const unsigned int answer = EMBED_CALL(skeletonview_tree_edit_begun, SkeletonviewCtx, .work = args->work,
                                           .shown = &shown, .at = (unsigned int)args->lit);
    return (answer == WORK_TAKEN) ? WORK_CURSOR : answer;
}

// the button `at` of the title of the pane whose list is `lit`
static unsigned int lists_button_press(const SkeletonviewCtx *args)
{
    const R2dSkeletonEditorShown *const shown = args->shown;
    const int skins = args->lit == R2D_SKELETON_LIST_SKINS;
    if (args->at == R2D_SKELETONVIEW_LIST_NEW)
    {
        const unsigned int line =
            skins ? EMBED_CALL(r2d_skeleton_editor.skin_made, R2dSkeletonEditorCfg, .key = shown->key)
                  : EMBED_CALL(r2d_skeleton_animation.made, R2dSkeletonEditorCfg, .key = shown->key);
        if (line == 0u)
        {
            return WORK_TAKEN;
        }
        EMBED_CALL(skeletonview_cursor_put, SkeletonviewCtx, .key = shown->key, .line = line);
        return WORK_EDITED;
    }
    const unsigned long long edit =
        (args->at == R2D_SKELETONVIEW_LIST_DELETE) ? R2D_SKELETON_TREE_DELETE : R2D_SKELETON_TREE_DUPLICATE;
    return EMBED_CALL(lists_edited, SkeletonviewCtx, .work = args->work, .shown = shown, .laid = args->laid,
                      .at = shown->lists.active[skins ? R2D_SKELETON_LIST_SKINS : R2D_SKELETON_LIST_ANIMATIONS],
                      .lit = edit);
}

// the press on the name of the row `at` of the tree, in the list `lit`
static unsigned int lists_name_press(const SkeletonviewCtx *args)
{
    const R2dSkeletonEditorShown *const shown = args->shown;
    if (args->at >= shown->rows)
    {
        return WORK_TAKEN;
    }
    if (args->work->clicks >= 2u)
    {
        return EMBED_CALL(lists_edited, SkeletonviewCtx, .work = args->work, .shown = shown, .laid = args->laid,
                          .at = args->at, .lit = R2D_SKELETON_TREE_RENAME);
    }
    if (shown->tree[args->at].kind == REDDO2D_TREE_FOLDER)
    {
        return EMBED_CALL(lists_row_picked, SkeletonviewCtx, .work = args->work, .shown = shown, .laid = args->laid,
                          .at = args->at);
    }
    if (args->lit == R2D_SKELETON_LIST_SKINS)
    {
        (void)EMBED_CALL(r2d_skeleton_lists.skinned, R2dSkeletonEditorCfg, .at = args->at);
    }
    else if ((shown->mode != R2D_SKELETON_EDITOR_ANIMATE) ||
             (shown->lists.active[R2D_SKELETON_LIST_ANIMATIONS] != args->at))
    {
        (void)EMBED_CALL(r2d_skeleton_editor.animated, R2dSkeletonEditorCfg, .at = args->at);
    }
    return WORK_TAKEN;
}

// the row of the tree at the place `place` of the list `list`, REDDO2D_NONE past the rows on show
static unsigned int lists_row(const R2dSkeletonEditorShown *shown, unsigned int list, unsigned int place)
{
    return (place < R2D_SKELETON_LIST_ROWS) ? shown->lists.rows[list][place] : REDDO2D_NONE;
}

// the press or the right press on the part `at` of the list `lit`
static unsigned int lists_press(const SkeletonviewCtx *args, int right)
{
    const R2dSkeletonEditorShown *const shown = args->shown;
    // a list is one of a few
    const unsigned int list = (unsigned int)args->lit;
    const unsigned int part = args->at;
    if (part < R2D_SKELETONVIEW_LIST_NAME)
    {
        return right ? WORK_TAKEN
                     : EMBED_CALL(lists_button_press, SkeletonviewCtx, .work = args->work, .shown = shown,
                                  .laid = args->laid, .at = part - R2D_SKELETONVIEW_LIST_BUTTON, .lit = args->lit);
    }
    const unsigned int place = part - R2D_SKELETONVIEW_LIST_NAME;
    // a part is of a name or of a pin, in the list or among the pinned skins
    const unsigned int group = place / R2D_SKELETON_LIST_ROWS;
    const unsigned int entry = place % R2D_SKELETON_LIST_ROWS;
    const int pinned = group >= 2u;
    const int pin = (group % 2u) != 0u;
    const unsigned int row = lists_row(shown, pinned ? R2D_SKELETON_LIST_PINS : list, entry);
    if (row >= shown->rows)
    {
        return WORK_TAKEN;
    }
    if (right && (shown->tree[row].kind == REDDO2D_TREE_FOLDER))
    {
        EMBED_CALL(r2d_skeleton_fold.turned, R2dSkeletonEditorCfg, .at = row);
        return WORK_TAKEN;
    }
    if (right)
    {
        return EMBED_CALL(lists_row_picked, SkeletonviewCtx, .work = args->work, .shown = shown, .laid = args->laid,
                          .at = row);
    }
    if (pin)
    {
        (void)EMBED_CALL(r2d_skeleton_lists.pinned, R2dSkeletonEditorCfg, .at = row);
        return WORK_TAKEN;
    }
    if (pinned)
    {
        EMBED_CALL(r2d_skeleton_lists.held, R2dSkeletonEditorCfg,
                   .at = shown->lists.first[R2D_SKELETON_LIST_PINS] + entry);
        return WORK_TAKEN;
    }
    return EMBED_CALL(lists_name_press, SkeletonviewCtx, .work = args->work, .shown = shown, .laid = args->laid,
                      .at = row, .lit = args->lit);
}

// the names of the parts from `at` on, and their pins, as one box
static Rect lists_box(const Rect *parts, unsigned int at)
{
    // the rows of a list are a few, far inside an int
    return (Rect){parts[at].x, parts[at].y, parts[at].width, parts[at].height * (int)R2D_SKELETON_LIST_ROWS};
}

// The wheel over the pane `at`. The pinned skins take it over their names, and the list takes it elsewhere
static int lists_wheel(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Rect *const parts = args->laid->panes[args->at];
    const Rect pins = lists_box(parts, R2D_SKELETONVIEW_LIST_PINNED);
    const int over = (args->at == R2D_SKELETON_PANE_SKINS) &&
                     EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = pins, .x = work->x, .y = work->y);
    EMBED_CALL(r2d_skeleton_lists.scrolled, R2dSkeletonEditorCfg,
               .at = over ? R2D_SKELETON_LIST_PINS : lists_of(args->at), .rows = work->rows);
    return 1;
}

// the pin icon in `rect`, in `color`
static void lists_pin_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    // an icon's side is far inside an int and stays positive at any scale
    const unsigned int side = (unsigned int)EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work,
                                                       .pixels = (int)R2D_SKELETONVIEW_ICON);
    const RasterMask *const mask = (work->icons != NULL)
                                       ? EMBED_CALL(window_icons.icon, IconsCfg, .icons = work->icons, .name = "pin",
                                                    .size = side, .stroke = ICON_STROKE * (float)side / ICON_UNITS)
                                       : NULL;
    if (mask != NULL)
    {
        EMBED_CALL(raster_xy_color.mask_bits, RasterXYColorCfg, .raster = work->raster, .mask_bits = mask,
                   .x = args->rect.x + ((args->rect.width - (int)side) / 2),
                   .y = args->rect.y + ((args->rect.height - (int)side) / 2), .color = args->color, .clip = work->rect);
    }
}

// The box of the name of the row `at` of the tree in the part `rect`, stepped in by its depth. With `lit` at 1 the list
// has folders, and each name leaves the room of an arrow. A folder draws its arrow there
static Rect lists_name_box(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const R2dSkeletonTreeRow *const row = &args->shown->tree[args->at];
    if (args->lit == 0ULL)
    {
        return args->rect;
    }
    const int step = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_PANE_GUIDE);
    const int side = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_PANE_ARROW);
    // a record stands one deep under its group, and a depth is a few steps, far inside an int
    const int in = (row->depth > 1u) ? ((int)(row->depth - 1u) * step) : 0;
    if (row->kind == REDDO2D_TREE_FOLDER)
    {
        EMBED_CALL(gui_pane.arrow_draw, GuiPaneCfg, .raster = work->raster,
                   .x = args->rect.x + in + ((step - side) / 2), .y = args->rect.y + ((args->rect.height - side) / 2),
                   .side = side, .open = row->closed == 0u, .color = work->palette->text_2, .clip = work->rect);
    }
    const int over = in + step;
    return (Rect){args->rect.x + over, args->rect.y, (args->rect.width > over) ? (args->rect.width - over) : 0,
                  args->rect.height};
}

// The names of the list `lit` in the parts from `at` on. The active one is lit, and so is the pin that a drag holds. A
// picked folder is lit too
static void lists_names_draw(const SkeletonviewCtx *args)
{
    const R2dSkeletonEditorShown *const shown = args->shown;
    const R2dSkeletonListsShown *const lists = &shown->lists;
    // a list is one of a few
    const unsigned int list = (unsigned int)args->lit;
    const int pins = list == R2D_SKELETON_LIST_PINS;
    const int skins = list != R2D_SKELETON_LIST_ANIMATIONS;
    const Rect *const parts =
        args->laid->panes[skins ? R2D_SKELETON_PANE_SKINS : R2D_SKELETON_PANE_ANIMATIONS] + args->at;
    // the list of the names has an entry for each record, and thus more entries in this list are its folders
    const unsigned int names = skins ? R2D_SKELETON_LIST_SKIN_NAMES : R2D_SKELETON_LIST_ANIMATION_NAMES;
    int foldered = 0;
    for (unsigned int entry = 0u; !pins && (entry < R2D_SKELETON_LIST_ROWS); entry += 1u)
    {
        const unsigned int row = lists_row(shown, list, entry);
        foldered = foldered || ((row < shown->rows) &&
                                ((shown->tree[row].kind == REDDO2D_TREE_FOLDER) || (shown->tree[row].depth > 1u)));
    }
    foldered = foldered || (!pins && (lists->count[list] > lists->count[names]));
    for (unsigned int entry = 0u; entry < R2D_SKELETON_LIST_ROWS; entry += 1u)
    {
        const unsigned int row = lists_row(shown, list, entry);
        if (row >= shown->rows)
        {
            continue;
        }
        const int held = pins && (lists->held == (lists->first[list] + entry + 1u));
        const int folder = shown->tree[row].kind == REDDO2D_TREE_FOLDER;
        const int active = !pins && ((lists->active[skins ? R2D_SKELETON_LIST_SKINS : list] == row) ||
                                     (folder && (shown->picked_row == row)));
        // a pinned skin shows its folders with its name, as it stands alone
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = args->work,
                   .rect = EMBED_CALL(lists_name_box, SkeletonviewCtx, .work = args->work, .shown = shown,
                                      .rect = parts[entry], .at = row, .lit = foldered ? 1ULL : 0ULL),
                   .text = shown->tree[row].name + (pins ? 0u : shown->tree[row].hidden),
                   .lit = (held || active) ? 1ULL : 0ULL);
        // the skin `default` has no visibility dot, and so it has no pin
        if (skins && (folder || (shown->tree[row].dot != R2D_SKELETON_TREE_DOT_NONE)))
        {
            const int on = pins || (((lists->pinned >> entry) & 1u) != 0u);
            EMBED_CALL(lists_pin_draw, SkeletonviewCtx, .work = args->work,
                       .rect = parts[R2D_SKELETON_LIST_ROWS + entry],
                       .color = on ? args->work->palette->dot_stopping : args->work->palette->text_2);
        }
    }
}

// the wells of the lists of the pane `at`, its buttons and its names
static void lists_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Rect *const parts = args->laid->panes[args->at];
    const int skins = args->at == R2D_SKELETON_PANE_SKINS;
    const unsigned int list = lists_of(args->at);
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_LIST_BUTTONS; at += 1u)
    {
        EMBED_CALL(skeletonview_control_draw, SkeletonviewCtx, .work = work,
                   .rect = parts[R2D_SKELETONVIEW_LIST_BUTTON + at], .text = s_lists_buttons[at], .lit = 0ULL);
    }
    for (unsigned int well = 0u; well < (skins ? 2u : 1u); well += 1u)
    {
        const unsigned int first = (well == 0u) ? R2D_SKELETONVIEW_LIST_NAME : R2D_SKELETONVIEW_LIST_PINNED;
        Rect box = lists_box(parts, first);
        box.width += skins ? parts[R2D_SKELETONVIEW_LIST_PIN].width : 0;
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = box, .color = work->palette->well);
        EMBED_CALL(lists_names_draw, SkeletonviewCtx, .work = work, .shown = args->shown, .laid = args->laid,
                   .at = first, .lit = (well == 0u) ? list : R2D_SKELETON_LIST_PINS);
    }
}

void skeletonview_animations_laid(const SkeletonviewCtx *args)
{
    EMBED_CALL(lists_laid, SkeletonviewCtx, .work = args->work, .shown = args->shown, .laid_out = args->laid_out,
               .at = R2D_SKELETON_PANE_ANIMATIONS);
}

unsigned int skeletonview_animations_press(const SkeletonviewCtx *args)
{
    return lists_press(&(SkeletonviewCtx){.work = args->work,
                                          .shown = args->shown,
                                          .laid = args->laid,
                                          .at = args->at,
                                          .lit = R2D_SKELETON_LIST_ANIMATIONS},
                       0);
}

unsigned int skeletonview_animations_right_press(const SkeletonviewCtx *args)
{
    return lists_press(&(SkeletonviewCtx){.work = args->work,
                                          .shown = args->shown,
                                          .laid = args->laid,
                                          .at = args->at,
                                          .lit = R2D_SKELETON_LIST_ANIMATIONS},
                       1);
}

int skeletonview_animations_wheel(const SkeletonviewCtx *args)
{
    return EMBED_CALL(lists_wheel, SkeletonviewCtx, .work = args->work, .laid = args->laid,
                      .at = R2D_SKELETON_PANE_ANIMATIONS);
}

void skeletonview_animations_draw(const SkeletonviewCtx *args)
{
    EMBED_CALL(lists_draw, SkeletonviewCtx, .work = args->work, .shown = args->shown, .laid = args->laid,
               .at = R2D_SKELETON_PANE_ANIMATIONS);
}

void skeletonview_skins_laid(const SkeletonviewCtx *args)
{
    EMBED_CALL(lists_laid, SkeletonviewCtx, .work = args->work, .shown = args->shown, .laid_out = args->laid_out,
               .at = R2D_SKELETON_PANE_SKINS);
}

unsigned int skeletonview_skins_press(const SkeletonviewCtx *args)
{
    return lists_press(&(SkeletonviewCtx){.work = args->work,
                                          .shown = args->shown,
                                          .laid = args->laid,
                                          .at = args->at,
                                          .lit = R2D_SKELETON_LIST_SKINS},
                       0);
}

unsigned int skeletonview_skins_right_press(const SkeletonviewCtx *args)
{
    return lists_press(&(SkeletonviewCtx){.work = args->work,
                                          .shown = args->shown,
                                          .laid = args->laid,
                                          .at = args->at,
                                          .lit = R2D_SKELETON_LIST_SKINS},
                       1);
}

int skeletonview_skins_wheel(const SkeletonviewCtx *args)
{
    return EMBED_CALL(lists_wheel, SkeletonviewCtx, .work = args->work, .laid = args->laid,
                      .at = R2D_SKELETON_PANE_SKINS);
}

int skeletonview_skins_dragged(const SkeletonviewCtx *args)
{
    const R2dSkeletonListsShown *const lists = &args->shown->lists;
    const Rect first = args->laid->panes[R2D_SKELETON_PANE_SKINS][R2D_SKELETONVIEW_LIST_PINNED];
    if ((lists->held == 0u) || (first.height <= 0))
    {
        return 0;
    }
    // the pointer over the first name holds the pin at the first entry on show, which is a small whole number
    const int down = args->work->y - first.y;
    const unsigned int entry = (down > 0) ? (unsigned int)(down / first.height) : 0u;
    const unsigned int last = R2D_SKELETON_LIST_ROWS - 1u;
    return EMBED_CALL(r2d_skeleton_lists.moved, R2dSkeletonEditorCfg,
                      .at = lists->first[R2D_SKELETON_LIST_PINS] + ((entry < last) ? entry : last));
}

void skeletonview_skins_draw(const SkeletonviewCtx *args)
{
    EMBED_CALL(lists_draw, SkeletonviewCtx, .work = args->work, .shown = args->shown, .laid = args->laid,
               .at = R2D_SKELETON_PANE_SKINS);
}
