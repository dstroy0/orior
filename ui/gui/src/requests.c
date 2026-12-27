// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// requests.c: the Requests view of the Comms pane. That is its head's choices, and its rows as the CLI lays them out,
// each drawn from the CLI's texts and numbers. Also its presses, passed to the CLI
#include "requests.h"

#include "../../../includes/program/command_line/command_line_base.h"
#include "../../cli/src/requests/requests.h"

typedef struct
{
    const GuiPaneCfg *pane;
    unsigned int which;
    unsigned int tone;
    const CliRequestsRow *row;
} RequestsPartCtx;

// the head: Send and Copy as curl in one row, the environments in the next
static int requests_head(const GuiPaneCfg *args)
{
    (void)args;
    return GUI_PANE_CHOICE + GUI_PANE_CHOICE;
}

static unsigned int requests_rows(const GuiPaneCfg *args)
{
    (void)args;
    return EMBED_CALL(cli_requests_pane.rows, CliRequestsPaneCfg, .at = 0u);
}

// the rectangle of the head's choice `which`. Send and Copy as curl take half the first row each, and the environments
// share the second
EMBED_INLINE Rect requests_choice_rect(const RequestsPartCtx *args)
{
    const GuiPaneCfg *const pane = args->pane;
    const Rect rect = pane->rect;
    const int row_height = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = pane, .x = GUI_PANE_CHOICE);
    if (args->which < CLI_REQUESTS_CHOICE_ENV)
    {
        const int half = rect.width / 2;
        return (args->which == CLI_REQUESTS_CHOICE_SEND) ? (Rect){rect.x, rect.y, half, row_height}
                                                         : (Rect){rect.x + half, rect.y, rect.width - half, row_height};
    }
    const unsigned int choices = EMBED_CALL(cli_requests_pane.choices, CliRequestsPaneCfg, .at = 0u);
    // the environments are few, far inside an int
    const int envs = (int)(choices - CLI_REQUESTS_CHOICE_ENV);
    const int place = (int)(args->which - CLI_REQUESTS_CHOICE_ENV);
    const int part = (envs > 0) ? rect.width / envs : rect.width;
    return (Rect){rect.x + (place * part), rect.y + row_height,
                  (place + 1 == envs) ? rect.width - (place * part) : part, row_height};
}

// the head drawn: each choice the CLI answers, on the hover's ground where it is lit or `pointed_action` is on it. The
// Comms pane gives `pointed_action` as the action of its own pane, less COMMS_FORWARD
static void requests_head_draw(const GuiPaneCfg *args)
{
    const unsigned int choices = EMBED_CALL(cli_requests_pane.choices, CliRequestsPaneCfg, .at = 0u);
    for (unsigned int at = 0u; at < choices; at += 1u)
    {
        CliRequestsRow choice;
        if (!EMBED_CALL(cli_requests_pane.choice, CliRequestsPaneCfg, .at = at, .row = &choice))
        {
            continue;
        }
        EMBED_CALL(gui_pane_field.choice_draw, GuiPaneFieldCfg, .pane = args,
                   .rect = EMBED_CALL(requests_choice_rect, RequestsPartCtx, .pane = args, .which = at),
                   .text = choice.text, .length = choice.text_length,
                   .pointed = choice.open || (args->pointed_action == at + 1u));
    }
}

// the action at x, y: the head's choice it is on, its place and one, 0 for none
static unsigned int requests_head_hit(const GuiPaneCfg *args)
{
    const unsigned int choices = EMBED_CALL(cli_requests_pane.choices, CliRequestsPaneCfg, .at = 0u);
    for (unsigned int at = 0u; at < choices; at += 1u)
    {
        if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                       .rect = EMBED_CALL(requests_choice_rect, RequestsPartCtx, .pane = args, .which = at),
                       .x = args->x, .y = args->y))
        {
            return at + 1u;
        }
    }
    return 0u;
}

// A choice taken. Each runs its command through the window, which runs every command. Send sends the request that the
// shown view's cursor is in, and Copy as curl puts its curl line on the clipboard. An environment's choice switches to
// that environment by its number, 0 for none
static void requests_action(const GuiPaneCfg *args)
{
    if ((args->which == 0u) || (args->command_run == EMBED_NULL))
    {
        return;
    }
    const unsigned int choice = args->which - 1u;
    if ((choice == CLI_REQUESTS_CHOICE_SEND) || (choice == CLI_REQUESTS_CHOICE_CURL))
    {
        (void)args->command_run(args->context, (choice == CLI_REQUESTS_CHOICE_SEND) ? "send-request" : "copy-as-curl",
                                EMBED_NULL, 0u);
        return;
    }
    char number_text[16];
    VerbaLinea number = {number_text, EMBED_SIZEOF(number_text), 0ULL};
    mmgr_line_decimal(&number, (unsigned long long)(choice - CLI_REQUESTS_CHOICE_ENV), 1u);
    if (mmgr_line_finish(&number) == 0ULL)
    {
        return;
    }
    const char *const words[1] = {number_text};
    (void)args->command_run(args->context, "switch-environment", words, 1u);
}

// the color of a row's `tone`
EMBED_INLINE Color requests_tone_color(const RequestsPartCtx *args)
{
    const Palette *const palette = args->pane->palette;
    switch (args->tone)
    {
    case CLI_REQUESTS_TONE_GOOD:
        return palette->signal;
    case CLI_REQUESTS_TONE_MOVED:
        return palette->warning;
    case CLI_REQUESTS_TONE_FAILED:
        return palette->error;
    case CLI_REQUESTS_TONE_QUIET:
        return palette->text_3;
    default:
        return palette->text;
    }
}

// the x an answer's box ends at, from the row's left padding
EMBED_INLINE int requests_box_end(const RequestsPartCtx *args)
{
    const GuiPaneCfg *const pane = args->pane;
    return EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = pane, .x = TREE_ROW_PAD) +
           EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = pane, .x = GUI_REQUESTS_BOX) +
           EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = pane, .x = GUI_REQUESTS_BOX_GAP);
}

// the row drawn as its type. A group goes with its arrow, and a header or what the call sent one guide in. The body and
// a comparison's lines go in the code face, a comparison's with its sign first. An answer goes with its box, and any
// other in its tone's color
static void requests_row_draw(const GuiPaneCfg *args)
{
    CliRequestsRow row;
    if (!EMBED_CALL(cli_requests_pane.row, CliRequestsPaneCfg, .at = args->row, .row = &row))
    {
        return;
    }
    const Palette *const palette = args->palette;
    const Rect rect = args->rect;
    const int pad = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args, .x = TREE_ROW_PAD);
    const int share = EMBED_CALL(gui_pane_part.share, GuiPanePartCfg, .pane = args);
    int x = rect.x + pad;
    unsigned int face = FACE_HEAD;
    Color color = EMBED_CALL(requests_tone_color, RequestsPartCtx, .pane = args, .tone = row.tone);
    switch (row.type)
    {
    case CLI_REQUESTS_ROW_GROUP: {
        const int arrow = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args, .x = TREE_ROW_ARROW);
        EMBED_CALL(window_tree_rows.arrow, TreeRowsCfg, .raster = args->raster, .x = x,
                   .y = rect.y + ((rect.height - arrow) / 2), .side = arrow, .open = row.open,
                   .color = FRAME_FADED(palette->text_2, share), .clip = args->clip);
        x += arrow + pad;
        color = palette->text_2;
        break;
    }
    case CLI_REQUESTS_ROW_HEADER:
    case CLI_REQUESTS_ROW_SENT:
        x = EMBED_CALL(gui_pane.guides, GuiPaneCfg, .raster = args->raster, .palette = palette, .frame = args->frame,
                       .table = args->table, .rect = rect, .clip = args->clip, .depth = 1u);
        face = FACE_CODE;
        color = palette->text_2;
        break;
    case CLI_REQUESTS_ROW_BODY:
        face = FACE_CODE;
        break;
    case CLI_REQUESTS_ROW_SIGN: {
        face = FACE_CODE;
        const char sign[1] = {row.sign};
        // the x after the sign is inside the row, far inside what an int represents
        x = (int)EMBED_CALL(gui_pane_part.text_draw, GuiPanePartCfg, .pane = args, .face = FACE_CODE_BOLD,
                            .size = GUI_REQUESTS_SIZE, .x_f32 = (float)x, .text = sign, .length = 1ULL,
                            .color = color) +
            pad;
        color = (row.sign == ' ') ? palette->text_2 : color;
        break;
    }
    case CLI_REQUESTS_ROW_ANSWER: {
        const int side = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args, .x = GUI_REQUESTS_BOX);
        EMBED_CALL(gui_pane_field.box_draw, GuiPaneFieldCfg, .pane = args,
                   .rect = (Rect){x, rect.y + ((rect.height - side) / 2), side, side}, .radius = 2,
                   .color = row.checked ? palette->signal : palette->line,
                   .inside = row.checked ? palette->signal : palette->editor_background);
        x = rect.x + EMBED_CALL(requests_box_end, RequestsPartCtx, .pane = args);
        face = FACE_CODE;
        color = row.displayed ? palette->text : palette->text_2;
        break;
    }
    case CLI_REQUESTS_ROW_COMPARE:
        color = row.inert ? palette->text_3 : palette->text;
        break;
    default:
        break;
    }
    (void)EMBED_CALL(gui_pane_part.text_draw, GuiPanePartCfg, .pane = args, .face = face, .size = GUI_REQUESTS_SIZE,
                     .x_f32 = (float)x, .text = row.text, .length = row.text_length, .color = color);
}

// the row pressed: a group opened or closed, an answer's box checked or the answer displayed, and the two answers
// checked compared; nothing opens
static int requests_press(const GuiPaneCfg *args)
{
    CliRequestsRow row;
    if (!EMBED_CALL(cli_requests_pane.row, CliRequestsPaneCfg, .at = args->row, .row = &row))
    {
        return 0;
    }
    switch (row.type)
    {
    case CLI_REQUESTS_ROW_GROUP:
        EMBED_CALL(cli_requests_pane.toggle, CliRequestsPaneCfg, .at = args->row);
        return 0;
    case CLI_REQUESTS_ROW_ANSWER: {
        const Rect rect = (args->frame != EMBED_NULL)
                              ? EMBED_CALL(gui_pane.row_rect, GuiPaneCfg, .table = args->table, .frame = args->frame,
                                           .pane_number = args->pane_number, .row = args->row)
                              : (Rect){0, 0, 0, 0};
        const int on_box = (args->frame != EMBED_NULL) &&
                           (args->x < rect.x + EMBED_CALL(requests_box_end, RequestsPartCtx, .pane = args));
        if (on_box)
        {
            EMBED_CALL(cli_requests_pane.check, CliRequestsPaneCfg, .at = args->row);
        }
        else
        {
            EMBED_CALL(cli_requests_pane.show, CliRequestsPaneCfg, .at = args->row);
        }
        return 0;
    }
    case CLI_REQUESTS_ROW_COMPARE:
        if (!row.inert)
        {
            (void)EMBED_CALL(cli_requests_pane.compare, CliRequestsPaneCfg, .at = args->row);
        }
        return 0;
    default:
        return 0;
    }
}

static const GuiPaneTable s_pane_table = {
    .tool = "comms",
    .foot = 1,
    .rows = requests_rows,
    .head = requests_head,
    .head_draw = requests_head_draw,
    .head_hit = requests_head_hit,
    .action = requests_action,
    .row_draw = requests_row_draw,
    .press = requests_press,
};

const GuiPaneTable *gui_requests_pane_table(void)
{
    return &s_pane_table;
}
