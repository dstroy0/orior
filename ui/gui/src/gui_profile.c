// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gui_profile.c: the Profile pane at the work's foot: its head with the status line and Stop, and its rows. The call
// lays out each from what the Profile pane module answers, and composes nothing here
#include "profile.h"

#include "../../../includes/text/messages/messages.h"
#include "../../cli/src/debug/profile_pane.h"

typedef struct
{
    const GuiPaneCfg *pane;
    const CliProfilePaneRow *row;
    unsigned int at;
    int x;
    Color color;
} ProfileCtx;

// the head's row, and the Stop button at its right
EMBED_INLINE Rect profile_head_rect(const ProfileCtx *args)
{
    const GuiPaneCfg *const pane = args->pane;
    return (Rect){pane->rect.x, pane->rect.y, pane->rect.width,
                  EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = pane, .x = GUI_PANE_CHOICE)};
}

EMBED_INLINE Rect profile_stop_rect(const ProfileCtx *args)
{
    const GuiPaneCfg *const pane = args->pane;
    const Rect head = EMBED_CALL(profile_head_rect, ProfileCtx, .pane = pane);
    const int pad = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = pane, .x = TREE_ROW_PAD);
    const int width = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = pane, .x = GUI_PROFILE_STOP_WIDTH);
    const int one = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = pane, .x = 1);
    return (Rect){head.x + head.width - pad - width, head.y + one, width, head.height - (2 * one)};
}

static int profile_head(const GuiPaneCfg *args)
{
    (void)args;
    return GUI_PANE_CHOICE;
}

// the head drawn: the status line, and Stop at the right while a profile runs, lit where the pointer is on it
static void profile_head_draw(const GuiPaneCfg *args)
{
    const Palette *const palette = args->palette;
    CliProfilePaneStatus status;
    EMBED_CALL(cli_profile_pane.status, CliProfilePaneCfg, .status_out = &status);
    const Rect head = EMBED_CALL(profile_head_rect, ProfileCtx, .pane = args);
    const Rect stop = EMBED_CALL(profile_stop_rect, ProfileCtx, .pane = args);
    const int pad = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args, .x = TREE_ROW_PAD);
    const int right = status.running ? stop.x - pad : head.x + head.width - pad;
    (void)EMBED_CALL(gui_pane_part.text_draw, GuiPanePartCfg, .pane = args, .clipped = 1, .face = FACE_HEAD,
                     .size = GUI_PROFILE_STATUS_SIZE, .x_f32 = (float)(head.x + pad), .text = status.text,
                     .length = status.length, .color = status.failed ? palette->mark[0] : palette->text_3,
                     .clip = (Rect){head.x + pad, head.y, right - head.x - pad, head.height});
    if (!status.running)
    {
        return;
    }
    const int pointed =
        EMBED_CALL(gui_pane_record.state, GuiPaneCfg, .pane_number = args->pane_number)->action == GUI_PROFILE_STOP;
    EMBED_CALL(gui_pane_field.button_draw, GuiPaneFieldCfg, .pane = args, .rect = stop, .radius = GUI_PANE_RADIUS,
               .color = pointed ? palette->hover : palette->line);
    (void)EMBED_CALL(
        gui_pane_part.text_draw, GuiPanePartCfg, .pane = args, .clipped = 1, .face = FACE_HEAD,
        .size = GUI_PANE_CHOICE_SIZE,
        .x_f32 =
            (float)(stop.x + EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args, .x = GUI_PANE_FIELD_PAD)),
        .text = command_line_message("profile.stop"),
        .length = cellul.len(&(CatenaFinitaCfg){.src = command_line_message("profile.stop"), .cap = 256ULL}),
        .color = palette->text_2, .clip = stop);
}

// the action at x, y: Stop while a profile runs
static unsigned int profile_head_hit(const GuiPaneCfg *args)
{
    CliProfilePaneStatus status;
    EMBED_CALL(cli_profile_pane.status, CliProfilePaneCfg, .status_out = &status);
    return (status.running &&
            EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                       .rect = EMBED_CALL(profile_stop_rect, ProfileCtx, .pane = args), .x = args->x, .y = args->y))
               ? GUI_PROFILE_STOP
               : 0u;
}

// an action taken: Stop runs Stop Profiling through the window, which runs every command
static void profile_action(const GuiPaneCfg *args)
{
    if ((args->which == GUI_PROFILE_STOP) && (args->command_run != EMBED_NULL))
    {
        (void)args->command_run(args->context, "stop-profile", EMBED_NULL, 0u);
    }
}

static unsigned int profile_rows(const GuiPaneCfg *args)
{
    return EMBED_CALL(cli_profile_pane.rows, CliProfilePaneCfg, .root = args->root);
}

// the row's text `at`, its name, its file and line, or its counts, drawn from x in `color` and cut to the row: the x
// after it
EMBED_INLINE float profile_text_draw(const ProfileCtx *args)
{
    const CliProfilePaneRow *const row = args->row;
    return EMBED_CALL(gui_pane_part.text_draw, GuiPanePartCfg, .pane = args->pane, .clipped = 1, .face = FACE_CODE,
                      .size = GUI_PROFILE_ROW_SIZE, .x_f32 = (float)args->x,
                      .text = (args->at == 0u) ? row->text : ((args->at == 1u) ? row->second : row->third),
                      .length = (args->at == 0u) ? row->text_length
                                                 : ((args->at == 1u) ? row->second_length : row->third_length),
                      .color = args->color, .clip = args->pane->clip);
}

// the row drawn at its depth: a notice quieter, else the name, its file and line after it, and its counts at the right
static void profile_row_draw(const GuiPaneCfg *args)
{
    const Palette *const palette = args->palette;
    CliProfilePaneRow row;
    if (!EMBED_CALL(cli_profile_pane.row, CliProfilePaneCfg, .at = args->row, .row = &row))
    {
        return;
    }
    const int x =
        EMBED_CALL(gui_pane.guides, GuiPaneCfg, .table = args->table, .raster = args->raster, .palette = palette,
                   .frame = args->frame, .rect = args->rect, .clip = args->clip, .depth = row.depth);
    if (row.type == CLI_PROFILE_ROW_NOTICE)
    {
        (void)EMBED_CALL(profile_text_draw, ProfileCtx, .pane = args, .row = &row, .at = 0u, .x = x,
                         .color = palette->text_3);
        return;
    }
    const int gap = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args, .x = GUI_PROFILE_GAP);
    const float after = EMBED_CALL(profile_text_draw, ProfileCtx, .pane = args, .row = &row, .at = 0u, .x = x,
                                   .color = (row.type == CLI_PROFILE_ROW_ZOOM) ? palette->text_2 : palette->text);
    // the file and line after the name, its pixel the next whole one
    (void)EMBED_CALL(profile_text_draw, ProfileCtx, .pane = args, .row = &row, .at = 1u, .x = (int)after + gap,
                     .color = palette->text_3);
    const float width = EMBED_CALL(gui_pane_part.text_width, GuiPanePartCfg, .pane = args, .face = FACE_CODE,
                                   .size = GUI_PROFILE_ROW_SIZE, .text = row.third, .length = row.third_length);
    const int pad = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args, .x = TREE_ROW_PAD);
    // the text's width is far inside what an int represents
    (void)EMBED_CALL(profile_text_draw, ProfileCtx, .pane = args, .row = &row, .at = 2u,
                     .x = args->rect.x + args->rect.width - pad - (int)width, .color = palette->text_2);
}

// the pressed row: a function's file opened at its line, where the file is in the tree
static int profile_press(const GuiPaneCfg *args)
{
    // the path outlives the call, read into the pane's own bytes
    static CliProfilePaneRow s_pressed;
    if (!EMBED_CALL(cli_profile_pane.row, CliProfilePaneCfg, .at = args->row, .row = &s_pressed) ||
        (s_pressed.type == CLI_PROFILE_ROW_NOTICE) || !s_pressed.placed)
    {
        return 0;
    }
    *args->open_out = (GuiPaneOpen){s_pressed.path, {s_pressed.line, 0ULL}, 1};
    return 1;
}

// the menu of the row `row`, or of the pane past its rows
static int profile_menu(const GuiPaneCfg *args)
{
    return EMBED_CALL(cli_profile_pane.menu, CliProfilePaneCfg, .at = args->row, .root = args->root);
}

// Return the text of the row `row` and put its byte count into `length_out`. Return EMBED_NULL if there is no such row.
static const char *profile_row_text(const GuiPaneCfg *args)
{
    static CliProfilePaneRow s_named;
    if (!EMBED_CALL(cli_profile_pane.row, CliProfilePaneCfg, .at = args->row, .row = &s_named))
    {
        *args->length_out = 0ULL;
        return EMBED_NULL;
    }
    *args->length_out = s_named.text_length;
    return s_named.text;
}

// Return the head action with the label `name`: Stop. Return 0 if there is none.
static unsigned int profile_action_named(const GuiPaneCfg *args)
{
    return cellul.eq(
               &(CatenaFinitaCfg){.src = args->name, .other = command_line_message("profile.stop"), .cap = 256ULL})
               ? GUI_PROFILE_STOP
               : 0u;
}

static const GuiPaneTable s_pane_table = {
    .remote_dot = 1,
    .row_text = profile_row_text,
    .action_named = profile_action_named,
    .tool = "profile",
    .foot = 1,
    .rows = profile_rows,
    .head = profile_head,
    .head_draw = profile_head_draw,
    .head_hit = profile_head_hit,
    .action = profile_action,
    .row_draw = profile_row_draw,
    .press = profile_press,
    .menu = profile_menu,
};

const GuiPaneTable *gui_profile_pane_table(void)
{
    return &s_pane_table;
}
