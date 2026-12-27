// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gui_scroll.c: the scroll of the editor's first split, the flick of the wheel and the autoscroll (gui_scroll.h)
#include "gui_scroll.h"
#include "window_texts.h"

static GuiScroll s_scroll;

const GuiScroll *gui_scroll_state(void)
{
    return &s_scroll;
}

void gui_scroll_begin(void)
{
    s_scroll.drag_top = ~0ULL;
    s_scroll.top_sent = ~0ULL;
}

void gui_scroll_stale(void)
{
    s_scroll.top_sent = ~0ULL;
}

void gui_scroll_stop(void)
{
    s_scroll.moving = 0;
}

void gui_scroll_adopt(const GuiScrollCfg *args)
{
    const ViewFrame *const frame = EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame;
    if ((frame == EMBED_NULL) || ((frame->top == s_scroll.top_sent) && (frame->left == s_scroll.left_sent)))
    {
        return;
    }
    s_scroll.down = (double)frame->top * (double)args->line;
    s_scroll.down_to = s_scroll.down;
    s_scroll.across = (double)frame->left * (double)args->cell;
    s_scroll.across_to = s_scroll.across;
    s_scroll.top_sent = frame->top;
    s_scroll.left_sent = frame->left;
    s_scroll.moving = 0;
    EMBED_CALL(gui_editor_set.scroll, GuiEditorSetCfg, .scroll_y = 0, .scroll_x = 0.0f);
}

void gui_scroll_to(const GuiScrollCfg *args)
{
    const ViewFrame *const frame = EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame;
    const unsigned long long widest = (frame != EMBED_NULL) ? frame->widest : 0ULL;
    const double max_across = (widest > args->columns) ? ((double)(widest - args->columns) * (double)args->cell) : 0.0;
    s_scroll.down_to = args->down;
    // a scroll that the code asks for ends a flick, and the wheel gives the next flick its speed after this call
    s_scroll.flick_down = 0.0;
    const double below_max = (args->across > max_across) ? max_across : args->across;
    s_scroll.across_to = (args->across < 0.0) ? 0.0 : below_max;
    if (!args->on)
    {
        s_scroll.down = s_scroll.down_to;
        s_scroll.across = s_scroll.across_to;
    }
    if (!s_scroll.moving)
    {
        s_scroll.stepped_ms = clock_milliseconds();
    }
    s_scroll.moving = 1;
}

void gui_scroll_wheel(const GuiScrollCfg *args)
{
    // the scroll's move ends any flick, and the turn's speed starts the next one where the flick is on
    const double flick_before = s_scroll.flick_down;
    GuiScrollCfg turned = *args;
    turned.on = 1;
    turned.down = s_scroll.down_to + args->down;
    turned.across = s_scroll.across_to + args->across;
    gui_scroll_to(&turned);
    const unsigned long long now_ms = clock_milliseconds();
    const unsigned long long gap_ms = now_ms - s_scroll.wheel_turned_ms;
    s_scroll.wheel_turned_ms = now_ms;
    // A turn in a run gives its speed over the time since the last turn, and the run's speed leans to it. A turn
    // after the gap starts a run of its own, its time the gap
    const int run = (gap_ms < GUI_FLICK_GAP_MS) && (gap_ms != 0ULL);
    const double speed = args->down / (double)(run ? gap_ms : GUI_FLICK_GAP_MS);
    const double leaned = run ? ((0.6 * speed) + (0.4 * flick_before)) : speed;
    const double size = (leaned < 0.0) ? -leaned : leaned;
    s_scroll.flick_down = (s_scroll.flick_on && !args->on && (size >= GUI_FLICK_START)) ? leaned : 0.0;
}

void gui_scroll_dragged(const GuiScrollCfg *args)
{
    s_scroll.drag_top = args->row;
}

int gui_scroll_drag_send(const GuiScrollCfg *args)
{
    if (s_scroll.drag_top == ~0ULL)
    {
        return 0;
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const ViewInput put = {.type = VIEW_SCROLL, .top = s_scroll.drag_top};
    (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = args->key, .input = &put, .err_msg = &err_msg);
    s_scroll.drag_top = ~0ULL;
    return 1;
}

int gui_scroll_step(const GuiScrollCfg *args)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const unsigned long long now_ms = clock_milliseconds();
    const unsigned long long since_ms = now_ms - s_scroll.stepped_ms;
    s_scroll.stepped_ms = now_ms;
    // the time is WINDOW_SCROLL_STEP_MAX_MS at most, and a double holds it whole
    const double span = (double)((since_ms < WINDOW_SCROLL_STEP_MAX_MS) ? since_ms : WINDOW_SCROLL_STEP_MAX_MS);
    // Once the wheel's turns stop for the gap, a flick moves where the scroll goes by its speed. Friction takes its
    // speed away, and below the stop speed it ends
    if ((s_scroll.flick_down != 0.0) && ((now_ms - s_scroll.wheel_turned_ms) > GUI_FLICK_GAP_MS))
    {
        s_scroll.down_to += s_scroll.flick_down * span;
        s_scroll.flick_down *= arith_exp(-span / GUI_FLICK_FRICTION_MS);
        const double size = (s_scroll.flick_down < 0.0) ? -s_scroll.flick_down : s_scroll.flick_down;
        s_scroll.flick_down = (size < GUI_FLICK_STOP) ? 0.0 : s_scroll.flick_down;
    }
    // the scroll is where it goes at once while the eased scroll is off
    const double share =
        s_scroll.smooth ? EMBED_CALL(window_scroll_ease.share, ScrollEaseCfg, .since_ms = since_ms) : 1.0;
    const double line = (double)args->line;
    const double rows_before = arith_floor(s_scroll.down / line);
    const int down_moves = EMBED_CALL(window_scroll_ease.toward, ScrollEaseCfg, .position = &s_scroll.down,
                                      .to = s_scroll.down_to, .share = share);
    const int across_moves = EMBED_CALL(window_scroll_ease.toward, ScrollEaseCfg, .position = &s_scroll.across,
                                        .to = s_scroll.across_to, .share = share);
    // a flick that waits for the gap, or goes on, asks for the next step
    s_scroll.moving = down_moves || across_moves || (s_scroll.flick_down != 0.0);
    // the rows crossed are few each frame, far inside what a long long represents
    const long long crossed = (long long)(arith_floor(s_scroll.down / line) - rows_before);
    // the cell column is not negative, the scroll across kept at 0 and more
    const unsigned long long left = (unsigned long long)(s_scroll.across / (double)args->cell);
    const int slides = left != s_scroll.left_sent;
    const unsigned long long top_before = editor_view_top(&(ViewAtCfg){.key = args->key});
    *args->left_out = left;
    if (crossed != 0LL)
    {
        const ViewInput rows = {.type = VIEW_WHEEL, .wheel_rows = crossed, .top = VIEW_WHEEL_UNBOUND};
        (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = args->key, .input = &rows, .err_msg = &err_msg);
    }
    if (slides)
    {
        const ViewInput slid = {.type = VIEW_SLIDE, .column = left};
        (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = args->key, .input = &slid, .err_msg = &err_msg);
        s_scroll.left_sent = left;
    }
    if (crossed != 0LL)
    {
        const unsigned long long top_after = editor_view_top(&(ViewAtCfg){.key = args->key});
        s_scroll.top_sent = top_after;
        if (top_after == top_before)
        {
            // the text ends this way: the scroll stops on the line it was at
            s_scroll.down = rows_before * line;
            s_scroll.down_to = s_scroll.down;
            s_scroll.flick_down = 0.0;
            s_scroll.moving = across_moves;
        }
    }
    return (crossed != 0LL) || slides;
}

void gui_scroll_placed(const GuiScrollCfg *args)
{
    const double line = (double)args->line;
    // each part is less than a line or a cell, far inside an int and a float
    EMBED_CALL(gui_editor_set.scroll, GuiEditorSetCfg,
               .scroll_y = (int)(s_scroll.down - (arith_floor(s_scroll.down / line) * line)),
               .scroll_x = (float)(s_scroll.across - ((double)args->left * (double)args->cell)));
}

void gui_scroll_smooth_set(const GuiScrollCfg *args)
{
    s_scroll.smooth = args->on;
}

void gui_scroll_flick_set(const GuiScrollCfg *args)
{
    s_scroll.flick_on = args->on;
}

void gui_scroll_flick_follow(void)
{
    s_scroll.flick_down = s_scroll.flick_on ? s_scroll.flick_down : 0.0;
}

int gui_autoscroll_past(const GuiScrollCfg *args)
{
    const int distance = args->x;
    if (distance > GUI_AUTOSCROLL_REST_PIXELS)
    {
        return distance - GUI_AUTOSCROLL_REST_PIXELS;
    }
    return (distance < -GUI_AUTOSCROLL_REST_PIXELS) ? (distance + GUI_AUTOSCROLL_REST_PIXELS) : 0;
}

void gui_autoscroll_start(const GuiScrollCfg *args)
{
    s_scroll.autoscroll = 1;
    s_scroll.autoscroll_x = args->x;
    s_scroll.autoscroll_y = args->y;
    s_scroll.autoscroll_pointer_x = args->x;
    s_scroll.autoscroll_pointer_y = args->y;
    s_scroll.autoscroll_dragged = 0;
    s_scroll.autoscroll_stepped_ms = clock_milliseconds();
}

void gui_autoscroll_move(const GuiScrollCfg *args)
{
    s_scroll.autoscroll_pointer_x = args->x;
    s_scroll.autoscroll_pointer_y = args->y;
    if ((EMBED_CALL(gui_autoscroll_past, GuiScrollCfg, .x = args->y - s_scroll.autoscroll_y) != 0) ||
        (EMBED_CALL(gui_autoscroll_past, GuiScrollCfg, .x = args->x - s_scroll.autoscroll_x) != 0))
    {
        s_scroll.autoscroll_dragged = 1;
    }
}

void gui_autoscroll_release(void)
{
    s_scroll.autoscroll = s_scroll.autoscroll && !s_scroll.autoscroll_dragged;
}

int gui_autoscroll_end(void)
{
    const int ran = s_scroll.autoscroll;
    s_scroll.autoscroll = 0;
    return ran;
}

int gui_autoscroll_step(const GuiScrollCfg *args)
{
    if (!s_scroll.autoscroll)
    {
        return 0;
    }
    if (EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame == EMBED_NULL)
    {
        s_scroll.autoscroll = 0;
        return 0;
    }
    const unsigned long long now_ms = clock_milliseconds();
    const unsigned long long since_ms = now_ms - s_scroll.autoscroll_stepped_ms;
    s_scroll.autoscroll_stepped_ms = now_ms;
    const int past_down =
        EMBED_CALL(gui_autoscroll_past, GuiScrollCfg, .x = s_scroll.autoscroll_pointer_y - s_scroll.autoscroll_y);
    const int past_across =
        EMBED_CALL(gui_autoscroll_past, GuiScrollCfg, .x = s_scroll.autoscroll_pointer_x - s_scroll.autoscroll_x);
    if ((past_down == 0) && (past_across == 0))
    {
        return 0;
    }
    const double seconds = (double)since_ms / 1000.0;
    const double down = s_scroll.down_to + ((double)past_down * GUI_AUTOSCROLL_PIXELS_A_SECOND * seconds);
    GuiScrollCfg glided = *args;
    glided.on = 1;
    glided.down = (down < 0.0) ? 0.0 : down;
    glided.across = s_scroll.across_to + ((double)past_across * GUI_AUTOSCROLL_PIXELS_A_SECOND * seconds);
    gui_scroll_to(&glided);
    return 1;
}
