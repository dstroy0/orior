// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_tree_edit.c: Duplicate, Rename and Delete of the selected nodes of the tree, as in Spine. Their three
// buttons stand at the right of the name in the Inspector. Mod and D, F2 and Delete do the same, and a double press on
// a row of the tree renames its node.
//
// The select buttons stand at the left of the three, one for each type of node that the selection belongs to or uses.
// They give the `slot` of an attachment, the bone of a `slot`, and the constraints and the skins of a bone. They give
// the bones and the target of a constraint, the source of a linked mesh and the linked meshes of a mesh too. A press
// selects those nodes.
//
//
// Each edit opens a pane in the middle of the viewport. The title and the name of the node stand in its top row. Rename
// has the field of the new name under it, and Delete has a line for what else goes. Then come the options that the
// nodes have a use for, then OK and Cancel. A duplicate with no option needs no pane. Delete needs none while Delete
// confirmation is off, and Shift then shows the pane.
//
// A press on an option turns it on or off, and an option is lit while it is on. OK or Enter makes the change. Cancel or
// Escape closes the pane
#include "skeletonview_internal.h"

#include "../../../includes/window/input_event.h"
#include "cellularum_laboro/cellularum_laboro.h"

// the keys of the edits, and the one that shows the pane of Delete while Delete confirmation is off
#define TREE_EDIT_KEYS 5u
#define TREE_EDIT_ASKED "Shift+Delete"

// the icons of the buttons and the titles of the panes, in the order of R2D_SKELETON_TREE_DUPLICATE
static const char *const s_tree_icons[R2D_SKELETONVIEW_TREE_BUTTON_COUNT + R2D_SKELETON_RELATED_TYPES] = {
    "copy", "pencil", "trash", "slot", "bone_bone", "bone_ik", "move", "path", "spring", "slider", "skin", "link"};
static const char *const s_tree_titles[R2D_SKELETON_TREE_ACTIONS] = {"", "Duplicate", "Rename", "Delete"};
// the words of the parts as Spine names them, the options in the order of R2D_SKELETON_TREE_OPTIONS
static const char *const s_tree_words[R2D_SKELETONVIEW_TREE_EDIT_PARTS] = {"",
                                                                           "",
                                                                           "Delete placeholders",
                                                                           "Rename slot",
                                                                           "Rename attachment",
                                                                           "Keep image path",
                                                                           "Duplicate keys",
                                                                           "Duplicate constraints",
                                                                           "Duplicate bones and targets",
                                                                           "Keep current attachment",
                                                                           "OK",
                                                                           "Cancel"};
_Static_assert((R2D_SKELETON_TREE_DUPLICATE == 1u) &&
                   (R2D_SKELETONVIEW_TREE_BUTTON_COUNT == (R2D_SKELETON_TREE_ACTIONS - 1u)),
               "skeletonview_tree_edit.c: each edit has a button, in the order of the edits");
_Static_assert((R2D_SKELETONVIEW_TREE_EDIT_OK == (R2D_SKELETONVIEW_TREE_EDIT_OPTION + R2D_SKELETON_TREE_OPTIONS)) &&
                   (R2D_SKELETONVIEW_TREE_EDIT_PARTS == (R2D_SKELETONVIEW_TREE_EDIT_OK + 2u)),
               "skeletonview_tree_edit.c: the options stand after the field, and OK and Cancel after the options");

// the buttons at the right of the name in the Inspector, none where the selection does not take their edits
static void tree_buttons_laid(const SkeletonviewCtx *args)
{
    SkeletonviewLaid *const laid = args->laid_out;
    const int bar =
        EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = R2D_SKELETONVIEW_BAR);
    const int pad =
        EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = R2D_SKELETONVIEW_PAD);
    const int side =
        EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = (int)R2D_SKELETONVIEW_ICON);
    const int fits = laid->inspector.height >= bar;
    int right = laid->inspector.x + laid->inspector.width - pad;
    for (unsigned int at = R2D_SKELETONVIEW_TREE_BUTTON_COUNT; at > 0u; at -= 1u)
    {
        // the edits count from 1, and the buttons from 0
        const int takes = fits && (((args->shown->tree_edit.actions >> at) & 1u) != 0u);
        laid->tree_buttons[at - 1u] =
            takes ? (Rect){right - side, laid->inspector.y + ((bar - side) / 2), side, side} : (Rect){0, 0, 0, 0};
        right -= side + pad;
    }
    for (unsigned int at = R2D_SKELETON_RELATED_TYPES; at > 0u; at -= 1u)
    {
        const int takes = fits && (((args->shown->tree_edit.related >> (at - 1u)) & 1u) != 0u);
        laid->tree_buttons[R2D_SKELETONVIEW_TREE_BUTTON_COUNT + at - 1u] =
            takes ? (Rect){right - side, laid->inspector.y + ((bar - side) / 2), side, side} : (Rect){0, 0, 0, 0};
        right -= takes ? (side + pad) : 0;
    }
}

void skeletonview_tree_edit_laid(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    SkeletonviewLaid *const laid = args->laid_out;
    const R2dSkeletonTreeEditShown *const shown = &args->shown->tree_edit;
    tree_buttons_laid(args);
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_TREE_EDIT_PARTS; at += 1u)
    {
        laid->tree_edit_parts[at] = (Rect){0, 0, 0, 0};
    }
    if ((shown->action == R2D_SKELETON_TREE_NONE) || (shown->action >= R2D_SKELETON_TREE_ACTIONS))
    {
        return;
    }
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    const int high = bar - (2 * gap);
    const int renames = shown->action == R2D_SKELETON_TREE_RENAME;
    const int noted = shown->note[0] != '\0';
    const int least =
        EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_TREE_EDIT_WIDTH);
    const int titled =
        EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = s_tree_titles[shown->action]) +
        EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = shown->name);
    const int noting = EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = shown->note);
    int widest = (titled > least) ? titled : least;
    widest = (noting > widest) ? noting : widest;
    // the row of the field and that of the line of Delete come first
    int rows = renames + noted;
    for (unsigned int at = 0u; at < R2D_SKELETON_TREE_OPTIONS; at += 1u)
    {
        // a bit of the offers is 0 or 1
        const int offered = (int)((shown->offers >> at) & 1u);
        const int width = EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work,
                                     .text = s_tree_words[R2D_SKELETONVIEW_TREE_EDIT_OPTION + at]);
        widest = ((offered != 0) && (width > widest)) ? width : widest;
        rows += offered;
    }
    const Rect view = laid->viewport;
    // a long name ends at the edge of the viewport
    const int most = view.width - (2 * pad);
    widest = ((widest > most) && (most > least)) ? most : widest;
    const int width = widest + (2 * pad);
    const int height = ((2 + rows) * high) + ((1 + rows) * gap) + (2 * pad);
    const int left = view.x + ((view.width - width) / 2);
    const int top = view.y + ((view.height - height) / 2);
    // a viewport smaller than the pane shows its top left
    const int x = (left > view.x) ? left : view.x;
    const int y = (top > view.y) ? top : view.y;
    laid->tree_edit_parts[0] = (Rect){x, y, width, height};
    int row_y = y + pad + high + gap;
    if (renames)
    {
        laid->tree_edit_parts[R2D_SKELETONVIEW_TREE_EDIT_FIELD] = (Rect){x + pad, row_y, widest, high};
    }
    row_y += (renames + noted) * (high + gap);
    for (unsigned int at = 0u; at < R2D_SKELETON_TREE_OPTIONS; at += 1u)
    {
        const int offered = ((shown->offers >> at) & 1u) != 0u;
        laid->tree_edit_parts[R2D_SKELETONVIEW_TREE_EDIT_OPTION + at] =
            offered ? (Rect){x + pad, row_y, widest, high} : (Rect){0, 0, 0, 0};
        row_y += offered * (high + gap);
    }
    const int side = EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work,
                                .text = s_tree_words[R2D_SKELETONVIEW_TREE_EDIT_OK + 1u]);
    const int right = x + width - pad - side;
    laid->tree_edit_parts[R2D_SKELETONVIEW_TREE_EDIT_OK] = (Rect){right - gap - side, row_y, side, high};
    laid->tree_edit_parts[R2D_SKELETONVIEW_TREE_EDIT_OK + 1u] = (Rect){right, row_y, side, high};
}

int skeletonview_tree_edit_hit(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    // a part of the pane stands over its ground, and so the search goes from the last part to the ground
    for (unsigned int at = R2D_SKELETONVIEW_TREE_EDIT_PARTS; at > 0u; at -= 1u)
    {
        if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = args->laid->tree_edit_parts[at - 1u],
                       .x = work->x, .y = work->y))
        {
            *work->index_out = R2D_SKELETONVIEW_TREE_EDIT + at - 1u;
            return 1;
        }
    }
    for (unsigned int at = 0u; at < (R2D_SKELETONVIEW_TREE_BUTTON_COUNT + R2D_SKELETON_RELATED_TYPES); at += 1u)
    {
        if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = args->laid->tree_buttons[at], .x = work->x,
                       .y = work->y))
        {
            *work->index_out = R2D_SKELETONVIEW_TREE_BUTTONS + at;
            return 1;
        }
    }
    return 0;
}

// OK on the pane of the view `key`: the change put. The cursor of the text goes to the first selected statement, and
// the tree shows its row
static unsigned int tree_edit_taken(const WorkCfg *work, const char *key)
{
    const unsigned int line = EMBED_CALL(r2d_skeleton_tree.put, R2dSkeletonEditorCfg, .key = key);
    if (line == 0u)
    {
        return WORK_TAKEN;
    }
    EMBED_CALL(skeletonview_cursor_put, SkeletonviewCtx, .key = key, .line = line);
    EMBED_CALL(r2d_skeleton_vertices.shaped, R2dSkeletonEditorCfg, .key = key, .line = line);
    R2dSkeletonEditorShown shown;
    SkeletonviewLaid laid;
    EMBED_CALL(skeletonview_read, SkeletonviewCtx, .work = work, .shown_out = &shown, .laid_out = &laid);
    EMBED_CALL(skeletonview_row_followed, SkeletonviewCtx, .work = work, .shown = &shown, .laid = &laid);
    return WORK_EDITED;
}

unsigned int skeletonview_tree_edit_begun(const SkeletonviewCtx *args)
{
    const char *const key = args->shown->key;
    const int opened = EMBED_CALL(r2d_skeleton_tree.opened, R2dSkeletonEditorCfg, .key = key, .at = args->at);
    R2dSkeletonEditorShown shown;
    EMBED_CALL(r2d_skeleton_editor.view, R2dSkeletonEditorCfg, .shown_out = &shown);
    const char *const name = args->work->name;
    const int asked = ((args->work->mods & MOD_SHIFT) != 0u) ||
                      ((name != EMBED_NULL) &&
                       EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = TREE_EDIT_ASKED, .cap = 16ULL));
    const int confirms = asked || shown.view_settings[R2D_SKELETON_SETTING_CONFIRM];
    const int asks = (shown.tree_edit.action == R2D_SKELETON_TREE_DUPLICATE)
                         ? (shown.tree_edit.offers != 0u)
                         : (confirms || (shown.tree_edit.action != R2D_SKELETON_TREE_DELETE));
    return (opened && !asks) ? tree_edit_taken(args->work, key) : WORK_TAKEN;
}

// the nodes of the type `at` that the selection belongs to or uses, selected in the view `key`, with the cursor at the
// first
static unsigned int tree_related(const WorkCfg *work, const char *key, unsigned int at)
{
    const unsigned int line = EMBED_CALL(r2d_skeleton_tree.linked, R2dSkeletonEditorCfg, .key = key, .at = at);
    if (line == 0u)
    {
        return WORK_TAKEN;
    }
    EMBED_CALL(skeletonview_cursor_put, SkeletonviewCtx, .key = key, .line = line);
    EMBED_CALL(r2d_skeleton_vertices.shaped, R2dSkeletonEditorCfg, .key = key, .line = line);
    R2dSkeletonEditorShown shown;
    SkeletonviewLaid laid;
    EMBED_CALL(skeletonview_read, SkeletonviewCtx, .work = work, .shown_out = &shown, .laid_out = &laid);
    EMBED_CALL(skeletonview_row_followed, SkeletonviewCtx, .work = work, .shown = &shown, .laid = &laid);
    return WORK_CURSOR;
}

unsigned int skeletonview_tree_edit_press(const SkeletonviewCtx *args)
{
    const unsigned int index = args->work->index;
    if ((index >= R2D_SKELETONVIEW_RELATED_BUTTONS) &&
        (index < (R2D_SKELETONVIEW_RELATED_BUTTONS + R2D_SKELETON_RELATED_TYPES)))
    {
        return tree_related(args->work, args->shown->key, index - R2D_SKELETONVIEW_RELATED_BUTTONS);
    }
    if ((index >= R2D_SKELETONVIEW_TREE_BUTTONS) &&
        (index < (R2D_SKELETONVIEW_TREE_BUTTONS + R2D_SKELETONVIEW_TREE_BUTTON_COUNT)))
    {
        // the edits count from 1, and the buttons from 0
        return EMBED_CALL(skeletonview_tree_edit_begun, SkeletonviewCtx, .work = args->work, .shown = args->shown,
                          .at = index - R2D_SKELETONVIEW_TREE_BUTTONS + 1u);
    }
    if ((index < R2D_SKELETONVIEW_TREE_EDIT) ||
        (index >= (R2D_SKELETONVIEW_TREE_EDIT + R2D_SKELETONVIEW_TREE_EDIT_PARTS)))
    {
        return WORK_PASSED;
    }
    const unsigned int part = index - R2D_SKELETONVIEW_TREE_EDIT;
    if (part == R2D_SKELETONVIEW_TREE_EDIT_OK)
    {
        return tree_edit_taken(args->work, args->shown->key);
    }
    if (part > R2D_SKELETONVIEW_TREE_EDIT_OK)
    {
        EMBED_CALL(r2d_skeleton_tree.closed, R2dSkeletonEditorCfg, .key = EMBED_NULL);
    }
    else if (part >= R2D_SKELETONVIEW_TREE_EDIT_OPTION)
    {
        EMBED_CALL(r2d_skeleton_tree.turned, R2dSkeletonEditorCfg, .key = args->shown->key,
                   .at = part - R2D_SKELETONVIEW_TREE_EDIT_OPTION);
    }
    else if (args->shown->tree_edit.action == R2D_SKELETON_TREE_RENAME)
    {
        // a press on the ground gives the field its focus again, as in Spine
        EMBED_CALL(r2d_skeleton_field.opened, R2dSkeletonEditorCfg, .at = R2D_SKELETON_FIELD_RENAME);
    }
    return WORK_TAKEN;
}

// the edit that the key `name` begins, R2D_SKELETON_TREE_NONE for none
static unsigned int tree_edit_named(const char *name)
{
    static const char *const s_keys[TREE_EDIT_KEYS] = {"Mod+D", "F2", "Delete", "Backspace", TREE_EDIT_ASKED};
    static const unsigned int s_actions[TREE_EDIT_KEYS] = {R2D_SKELETON_TREE_DUPLICATE, R2D_SKELETON_TREE_RENAME,
                                                           R2D_SKELETON_TREE_DELETE, R2D_SKELETON_TREE_DELETE,
                                                           R2D_SKELETON_TREE_DELETE};
    unsigned int action = R2D_SKELETON_TREE_NONE;
    for (unsigned int at = 0u; at < TREE_EDIT_KEYS; at += 1u)
    {
        const int same = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = s_keys[at], .cap = 16ULL);
        action = same ? s_actions[at] : action;
    }
    return action;
}

unsigned int skeletonview_tree_edit_key(const SkeletonviewCtx *args)
{
    R2dSkeletonEditorShown shown;
    EMBED_CALL(r2d_skeleton_editor.view, R2dSkeletonEditorCfg, .shown_out = &shown);
    // the open field of another part takes its keys first
    if ((shown.tree_edit.action == R2D_SKELETON_TREE_NONE) ||
        (shown.field_open && (shown.field != R2D_SKELETON_FIELD_RENAME)))
    {
        return WORK_PASSED;
    }
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->work->name, .other = "Enter", .cap = 16ULL))
    {
        (void)EMBED_CALL(r2d_skeleton_field.key, R2dSkeletonEditorCfg, .name = args->work->name);
        return tree_edit_taken(args->work, shown.key);
    }
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->work->name, .other = "Escape", .cap = 16ULL))
    {
        EMBED_CALL(r2d_skeleton_tree.closed, R2dSkeletonEditorCfg, .key = EMBED_NULL);
        return WORK_TAKEN;
    }
    return WORK_PASSED;
}

unsigned int skeletonview_tree_edit_hotkey(const SkeletonviewCtx *args)
{
    const unsigned int action = tree_edit_named(args->work->name);
    if (action == R2D_SKELETON_TREE_NONE)
    {
        return WORK_PASSED;
    }
    R2dSkeletonEditorShown shown;
    EMBED_CALL(r2d_skeleton_editor.view, R2dSkeletonEditorCfg, .shown_out = &shown);
    // Edit Path and Edit Mesh have the selection, and a selected key of the Dopesheet takes Delete before a node does
    const int edits = (shown.path_editing | shown.mesh.editing) != 0u;
    if (edits || ((shown.tree_edit.actions & (1u << action)) == 0u))
    {
        return WORK_TAKEN;
    }
    return EMBED_CALL(skeletonview_tree_edit_begun, SkeletonviewCtx, .work = args->work, .shown = &shown, .at = action);
}

// the buttons of the Inspector drawn in the second text color
static void tree_buttons_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const unsigned int buttons = R2D_SKELETONVIEW_TREE_BUTTON_COUNT + R2D_SKELETON_RELATED_TYPES;
    for (unsigned int at = 0u; (EMBED_CALL(window_icons.ready, IconsCfg)) && (at < buttons); at += 1u)
    {
        const Rect button = args->laid->tree_buttons[at];
        if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = button))
        {
            continue;
        }
        // the side of a button is far inside an int and stays positive at any scale
        const RasterMask *const icon =
            EMBED_CALL(window_icons.icon, IconsCfg, .name = s_tree_icons[at], .size = (unsigned int)button.width,
                       .stroke = ICON_STROKE * (float)button.width / ICON_UNITS);
        if (icon != EMBED_NULL)
        {
            EMBED_CALL(raster_xy_color.mask_bits, RasterXYColorCfg, .raster = work->raster, .mask_bits = icon,
                       .x = button.x, .y = button.y, .color = work->palette->text_2, .clip = args->laid->inspector);
        }
    }
}

void skeletonview_tree_edit_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const SkeletonviewLaid *const laid = args->laid;
    const R2dSkeletonEditorShown *const shown = args->shown;
    const R2dSkeletonTreeEditShown *const edit = &shown->tree_edit;
    tree_buttons_draw(args);
    const Rect pane = laid->tree_edit_parts[0];
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = pane))
    {
        return;
    }
    EMBED_CALL(skeletonview_panel_draw, SkeletonviewCtx, .work = work, .rect = pane);
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    const int high = laid->tree_edit_parts[R2D_SKELETONVIEW_TREE_EDIT_OK].height;
    const char *const titled = s_tree_titles[edit->action];
    const Rect title = {pane.x + pad, pane.y + pad, pane.width - (2 * pad), high};
    EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = title, .x = title.x, .text = titled,
               .length = EMBED_CALL(skeletonview_word_length, SkeletonviewCtx, .text = titled), .color = palette->text);
    EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = title,
               .x = title.x + EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = titled),
               .text = edit->name, .length = EMBED_CALL(skeletonview_word_length, SkeletonviewCtx, .text = edit->name),
               .color = palette->text_2);
    if (edit->note[0] != '\0')
    {
        const Rect note = {title.x, title.y + high + gap, title.width, high};
        EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = note, .x = note.x, .text = edit->note,
                   .length = EMBED_CALL(skeletonview_word_length, SkeletonviewCtx, .text = edit->note),
                   .color = palette->text_2);
    }
    const Rect field = laid->tree_edit_parts[R2D_SKELETONVIEW_TREE_EDIT_FIELD];
    if (!EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = field))
    {
        const int open = shown->field_open && (shown->field == R2D_SKELETON_FIELD_RENAME);
        const unsigned long long length =
            open ? (unsigned long long)shown->field_length
                 : EMBED_CALL(skeletonview_word_length, SkeletonviewCtx, .text = edit->typed);
        // an open field is 1 or 0
        EMBED_CALL(skeletonview_box_draw, SkeletonviewCtx, .work = work, .shown = shown, .rect = field,
                   .text = open ? shown->field_text : edit->typed, .length = length, .lit = (unsigned long long)open);
    }
    for (unsigned int at = R2D_SKELETONVIEW_TREE_EDIT_OPTION; at < R2D_SKELETONVIEW_TREE_EDIT_PARTS; at += 1u)
    {
        const Rect part = laid->tree_edit_parts[at];
        if (!EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = part))
        {
            // an option is a bit of the options, and the bits past them are 0
            EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = part, .text = s_tree_words[at],
                       .lit = (unsigned long long)((edit->options >> (at - R2D_SKELETONVIEW_TREE_EDIT_OPTION)) & 1u));
        }
    }
}
