// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_pointer.c: the window's own pointer, which a command drives, and the shape of the pointer. It also finds
// what the pixel under the pointer is on.
#include "window_internal.h"

EMBED_INLINE unsigned int window_pointer_shape(const GuiWindowCtx *args);

// The input `input` put last on the queue of the inputs the window's own pointer drives. The view's thread takes them
// as the system's own after the step. Returns 1, or 0 where the queue is full
EMBED_INLINE int window_driven_put(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    if (window->driven_count >= WINDOW_DRIVEN)
    {
        return 0;
    }
    window->driven[window->driven_count] = *args->input;
    window->driven[window->driven_count].hand = args->hand;
    window->driven_count += 1u;
    return 1;
}

// the number the word `name` writes, a pixel or a count
int window_word_number(const GuiWindowCtx *args)
{
    unsigned long long end = 0ULL;
    // a pixel of the client and a count of notches are far inside what an int represents
    return (int)EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = args->name, .at = 0ULL, .size = POOL_BYTES,
                           .end = &end);
}

// the button the word `name` names: the middle, the right, or the left for any other word and for none
EMBED_INLINE unsigned int window_word_button(const GuiWindowCtx *args)
{
    if (args->name == NULL)
    {
        return BUTTON_LEFT;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "middle"))
    {
        return BUTTON_MIDDLE;
    }
    return EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "right") ? BUTTON_RIGHT : BUTTON_LEFT;
}

// The hand named `name`, counted from 1, 0 where there is none. A hand in use under that name answers. Else the first
// hand not in use answers, taken for the name where `make` is 1 and the name fits
EMBED_INLINE unsigned int window_hand_named(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    unsigned int free_hand = 0u;
    for (unsigned int at = 0u; at < WINDOW_HANDS; at += 1u)
    {
        const GuiHand *const hand = &window->hands[at];
        if (hand->used && EMBED_CALL(window_is, GuiWindowCtx, .name = hand->name, .key = args->name))
        {
            return at + 1u;
        }
        if (!hand->used && (free_hand == 0u))
        {
            free_hand = at + 1u;
        }
    }
    if (!args->make || (free_hand == 0u))
    {
        return 0u;
    }
    GuiHand *const hand = &window->hands[free_hand - 1u];
    VerbaLinea name = {hand->name, sizeof(hand->name), 0ULL};
    mmgr_line_put(&name, args->name);
    if (mmgr_line_finish(&name) == 0ULL)
    {
        return 0u;
    }
    hand->used = 1;
    hand->shown = 0;
    hand->x = 0;
    hand->y = 0;
    hand->shape = POINTER_ARROW;
    return free_hand;
}

// The hand `hand`, counted from 1, put at x, y in the shape the window is in there where `on`, or taken off the window.
// The view's thread moves its surface, and the frame draws nothing for it
void window_hand_track(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    if ((args->hand == 0u) || (args->hand > WINDOW_HANDS))
    {
        return;
    }
    GuiHand *const hand = &window->hands[args->hand - 1u];
    if (!hand->used)
    {
        return;
    }
    if (args->on)
    {
        hand->x = args->x;
        hand->y = args->y;
        hand->shape = EMBED_CALL(window_pointer_shape, GuiWindowCtx, .window_read = window, .x = args->x, .y = args->y);
    }
    hand->shown = args->on;
    window->pending = 1;
}

// Find the row of `table_read` in the pane `at` whose text is `name`. Put its rectangle into `rect_out` and return 1.
// If the row is out of view, scroll the pane to it first. Return 0 if no row has that text.
EMBED_INLINE int window_pane_row_named(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const GuiPaneTable *const table = args->table_read;
    GuiPane *const pane = &window->panes[args->at];
    const GuiPaneCfg shape = {.table = table,
                              .pane_read = pane,
                              .frame = &window->frame,
                              .glyphs = &window->glyphs,
                              .root = command_line_root()};
    const unsigned int count = (table->rows != NULL) ? table->rows(&shape) : 0u;
    const unsigned long long wanted = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = PATH_MAX_LEN});
    for (unsigned int row = 0u; row < count; row += 1u)
    {
        unsigned long long length = 0ULL;
        GuiPaneCfg each = shape;
        each.row = row;
        each.length_out = &length;
        const char *const text = gui_pane.row_text(&each);
        if ((text == NULL) || (length != wanted) ||
            (memor.cmp(&(MemoriaCfg){.src = text, .other = args->name, .bytes = length}) != 0))
        {
            continue;
        }
        const Rect region = gui_pane.region(&shape);
        const int top = gui_pane.rows_top(&shape);
        Rect rect = gui_pane.row_rect(&each);
        if ((rect.y < top) || (rect.y + rect.height > region.y + region.height))
        {
            pane->scroll = row;
            rect = gui_pane.row_rect(&each);
            window->pending = 1;
        }
        *args->rect_out = rect;
        return 1;
    }
    return 0;
}

// Find the control of the type `key` with the name `name`, as the pointer command's `to` names one. Put its
// rectangle into `rect_out` and return 1. Return 0 if the window has no such control.
//
// The types are a strip tool, a bar tool, a menu, an item, a tab, a window control, the grip, a row and an action. A
// tool and a tab go by name, and a menu by its title. An item goes by the command it runs, to the next control on the
// way to it. That is its menu's title, the row whose items hold it, or its own row.
//
// A window control is minimize, maximize or close. The grip is the foot panel's top line. A row of the side pane or the
// foot pane goes by its text, and a pane head's action by its label.
EMBED_INLINE int window_control_rect(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const WindowFrame *const frame = &window->frame;
    const char *const type = args->key;
    const char *const name = args->name;
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = type, .key = "tool"))
    {
        const unsigned int at = EMBED_CALL(window_tool_named, GuiWindowCtx, .name = name);
        if (at == g_tools_count)
        {
            return 0;
        }
        *args->rect_out = EMBED_CALL(window_side_menu.button, SideMenuCfg, .side_menu_read = &window->chrome.side_menu,
                                     .frame = frame, .at = at);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = type, .key = "bar"))
    {
        for (unsigned int which = 0u; which < g_top_menu_tools_count; which += 1u)
        {
            if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = g_top_menu_tools[which].name))
            {
                *args->rect_out = EMBED_CALL(window_top_menu.tool_rect, TopMenuCfg, .frame = frame, .which = which);
                return 1;
            }
        }
        return 0;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = type, .key = "item"))
    {
        return EMBED_CALL(gui_menubar_item.item_rect, GuiMenubarItemCfg, .menubar = &window->menubar,
                          .scale = frame->scale, .command = name, .rect_out = args->rect_out);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = type, .key = "menu"))
    {
        for (unsigned int at = 0u; at < window->menubar.titles; at += 1u)
        {
            const char *const title = menu_title_text(
                &(MenusCfg){.menu = menu_title_menu(&(MenusCfg){.at = window->menubar.title[at].menu})});
            if ((title != NULL) && EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = title))
            {
                *args->rect_out = window->menubar.title[at].rect;
                return 1;
            }
        }
        return 0;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = type, .key = "tab"))
    {
        for (unsigned int at = 0u; at < editor_view_count(); at += 1u)
        {
            unsigned long long length = 0ULL;
            const char *const tab = EMBED_CALL(gui_tabs.tab_name, GuiTabsCfg, .at = at, .length = &length);
            if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = tab))
            {
                *args->rect_out = EMBED_CALL(gui_tabs_glyphs.tab_rect, GuiTabsGlyphsCfg, .glyphs = &window->glyphs,
                                             .frame = frame, .at = at);
                return 1;
            }
        }
        return 0;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = type, .key = "control"))
    {
        static const char *const s_controls[CONTROL_NONE] = {
            [CONTROL_MINIMIZE] = "minimize", [CONTROL_MAXIMIZE] = "maximize", [CONTROL_CLOSE] = "close"};
        for (unsigned int which = 0u; which < CONTROL_NONE; which += 1u)
        {
            if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = s_controls[which]))
            {
                *args->rect_out = EMBED_CALL(window_controls.rect, ControlsCfg, .frame = frame, .which = which);
                return 1;
            }
        }
        return 0;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = type, .key = "grip"))
    {
        if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = frame->terminal))
        {
            return 0;
        }
        *args->rect_out = (Rect){frame->terminal.x, frame->terminal.y, frame->terminal.width, 1};
        return 1;
    }
    const int row = EMBED_CALL(window_is, GuiWindowCtx, .name = type, .key = "row");
    if (!row && !EMBED_CALL(window_is, GuiWindowCtx, .name = type, .key = "action"))
    {
        return 0;
    }
    // Try the side pane first, then the foot pane, then the pane of the side at the right.
    const GuiPaneTable *const tables[3] = {EMBED_CALL(window_pane_table, GuiWindowCtx, .window_read = window),
                                           EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = window),
                                           EMBED_CALL(window_right_table, GuiWindowCtx, .window_read = window)};
    const int indexes[3] = {window->chrome.side_menu.displayed, window->chrome.side_menu.foot,
                            window->chrome.side_menu.right};
    for (unsigned int part = 0u; part < 3u; part += 1u)
    {
        const GuiPaneTable *const table = tables[part];
        const int index = indexes[part];
        if ((table == NULL) || (index < 0))
        {
            continue;
        }
        // The tool shown is one of the tools.
        const unsigned int at = (unsigned int)index;
        if (row)
        {
            if (EMBED_CALL(window_pane_row_named, GuiWindowCtx, .window = window, .table_read = table, .at = at,
                           .name = name, .rect_out = args->rect_out))
            {
                return 1;
            }
            continue;
        }
        const unsigned int which = EMBED_CALL(gui_pane.action_named, GuiPaneCfg, .table = table, .name = name);
        if (which == 0u)
        {
            continue;
        }
        const Rect rect = EMBED_CALL(gui_pane.action_rect, GuiPaneCfg, .table = table, .pane_read = &window->panes[at],
                                     .frame = frame, .glyphs = (Glyphs *)&window->glyphs, .which = which,
                                     .root = command_line_root());
        if (rect.width != 0)
        {
            *args->rect_out = rect;
            return 1;
        }
    }
    return 0;
}

// Step each glide that is under way. Move its pointer toward its control by the distance its speed covers since the
// last step. Queue a move at the place it reaches. End the glide when it arrives.
void window_glide_step(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const unsigned long long now_ms = clock_milliseconds();
    for (unsigned int hand = 0u; hand <= WINDOW_HANDS; hand += 1u)
    {
        GuiGlide *const glide = &window->glide[hand];
        if (!glide->active)
        {
            continue;
        }
        const unsigned long long since_ms = (now_ms > glide->last_ms) ? (now_ms - glide->last_ms) : 0ULL;
        // A frame's milliseconds and a speed in pixels a second are small whole numbers.
        const float covered =
            ((float)glide->speed * (float)((since_ms < GLIDE_STALL_MS) ? since_ms : GLIDE_STALL_MS)) / 1000.0f;
        glide->last_ms = now_ms;
        // The glide's deadline brings the next step. A step owes a frame only where its move changes what shows
        if (covered <= 0.0f)
        {
            continue;
        }
        const float across = (float)glide->to_x - glide->x;
        const float down = (float)glide->to_y - glide->y;
        const float left = arith_hypot_f32(across, down);
        if (left <= covered)
        {
            glide->x = (float)glide->to_x;
            glide->y = (float)glide->to_y;
            glide->active = 0;
        }
        else
        {
            glide->x += (across * covered) / left;
            glide->y += (down * covered) / left;
        }
        // Round the place to the client's pixel.
        (void)EMBED_CALL(window_driven_put, GuiWindowCtx, .window = window, .hand = hand,
                         .input =
                             &(Input){.type = INPUT_MOVED, .x = (int)(glide->x + 0.5f), .y = (int)(glide->y + 0.5f)});
    }
}

// The window's own pointer, or a hand, driven by the words of the interface's `pointer` command. `--as` and a name
// first drive the hand of that name, made where there is none. Without them the words drive the window's own
// pointer. Each input goes on the queue the view's thread takes as the system's own, in the order the words give.
//
// The words are one of these:
// - x y: a move to the client's pixel x, y.
// - press, release or click, and a button: the button pressed, let go, or both where the pointer is. The word names
//   the left, middle or right button, and the left one where the words give none.
// - drag and places, x y each: the left button pressed where the pointer is, and a move to each place. Then the
//   button goes up at the last place.
// - wheel, down or up, and a count: the wheel turned that many notches where the pointer is, one where no count is.
// - to, a type and a name: a move to the middle of the control that the name finds. Add --speed and pixels a second
//   for a speed other than the glide's own. The pointer goes there one frame at a time, or at once if the speed is 0.
//
//   The types are a strip `tool`, a `bar` tool, a `menu`, a `tab`, a window `control`, the foot panel's `grip`, a
//   `row` and an `action`. A tool and a tab go by name, and a menu by its title. A control is minimize, maximize or
//   close. A `row` of the side pane or the foot pane goes by its text, and the pane scrolls the row into view. An
//   `action` of a pane head goes by its label: Start, Stop, field.
// - off: a hand taken away, its surface off the screen and its name free.
//
// The result is 1, or 0 where the words are none of these, or no hand is free for a new name. It is also 0 where the
// queue cannot take all of the inputs
int window_pointer_drive(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const char *const *words = args->words;
    unsigned int count = args->count;
    unsigned int hand = 0u;
    if ((count >= 2u) && EMBED_CALL(window_is, GuiWindowCtx, .name = words[0], .key = "--as"))
    {
        hand = EMBED_CALL(window_hand_named, GuiWindowCtx, .window = window, .name = words[1], .make = 1);
        if (hand == 0u)
        {
            return 0;
        }
        words += 2;
        count -= 2u;
    }
    if (count == 0u)
    {
        return 0;
    }
    if (hand == 0u)
    {
        window->pointer_own = 1;
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = words[0], .key = "off"))
    {
        window->hands[hand - 1u].used = 0;
        window->hands[hand - 1u].shown = 0;
        window->pending = 1;
        return 1;
    }
    // the pointer is where the last input on the queue puts it, as the view's thread has not taken it yet
    const Input *last = NULL;
    for (unsigned int at = window->driven_count; (at > 0u) && (last == NULL); at -= 1u)
    {
        last = (window->driven[at - 1u].hand == hand) ? &window->driven[at - 1u] : NULL;
    }
    // the place a hand is at where nothing drove it yet: the pointer's for the first hand, the hand's own for the rest
    const int resting_x = (hand == 0u) ? window->pointer.x : window->hands[hand - 1u].x;
    const int resting_y = (hand == 0u) ? window->pointer.y : window->hands[hand - 1u].y;
    const int x = (last != NULL) ? last->x : resting_x;
    const int y = (last != NULL) ? last->y : resting_y;
    const char *const verb = words[0];
    const char *const named = (count > 1u) ? words[1] : NULL;
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = verb, .key = "to"))
    {
        if (count < 2u)
        {
            return 0;
        }
        // Join the name's words before --speed with spaces. Read the speed after it.
        char name[PATH_MAX_LEN];
        VerbaLinea line = {name, sizeof(name), 0ULL};
        unsigned int speed = GLIDE_SPEED;
        for (unsigned int at = 2u; at < count; at += 1u)
        {
            if (EMBED_CALL(window_is, GuiWindowCtx, .name = words[at], .key = "--speed"))
            {
                // A speed is a small whole number of pixels a second.
                speed = (at + 1u < count)
                            ? (unsigned int)EMBED_CALL(window_word_number, GuiWindowCtx, .name = words[at + 1u])
                            : speed;
                break;
            }
            if (at > 2u)
            {
                mmgr_line_ch(&line, ' ');
            }
            mmgr_line_put(&line, words[at]);
        }
        (void)mmgr_line_finish(&line);
        Rect rect = {0, 0, 0, 0};
        if (!EMBED_CALL(window_control_rect, GuiWindowCtx, .window = window, .key = named, .name = name,
                        .rect_out = &rect))
        {
            return 0;
        }
        const int to_x = rect.x + (rect.width / 2);
        const int to_y = rect.y + (rect.height / 2);
        if (speed == 0u)
        {
            return EMBED_CALL(window_driven_put, GuiWindowCtx, .window = window, .hand = hand,
                              .input = &(Input){.type = INPUT_MOVED, .x = to_x, .y = to_y});
        }
        window->glide[hand] = (GuiGlide){1, to_x, to_y, speed, clock_milliseconds(), (float)x, (float)y};
        window->pending = 1;
        return 1;
    }
    const int press = EMBED_CALL(window_is, GuiWindowCtx, .name = verb, .key = "press");
    const int release = EMBED_CALL(window_is, GuiWindowCtx, .name = verb, .key = "release");
    if (press || release || EMBED_CALL(window_is, GuiWindowCtx, .name = verb, .key = "click"))
    {
        if ((window->driven_count + 3u) > WINDOW_DRIVEN)
        {
            return 0;
        }
        const unsigned int button = EMBED_CALL(window_word_button, GuiWindowCtx, .name = named);
        if (!release)
        {
            (void)EMBED_CALL(window_driven_put, GuiWindowCtx, .window = window, .hand = hand,
                             .input = &(Input){.type = INPUT_DOWN, .x = x, .y = y, .button = button});
        }
        if (!press)
        {
            (void)EMBED_CALL(window_driven_put, GuiWindowCtx, .window = window, .hand = hand,
                             .input = &(Input){.type = INPUT_UP, .x = x, .y = y, .button = button});
        }
        if (!press && (button == BUTTON_RIGHT))
        {
            // the release of the right button is the menu's gesture, after the release, as Windows gives it
            (void)EMBED_CALL(window_driven_put, GuiWindowCtx, .window = window, .hand = hand,
                             .input = &(Input){.type = INPUT_MENU, .x = x, .y = y, .button = button});
        }
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = verb, .key = "drag"))
    {
        const unsigned int places = (count - 1u) / 2u;
        if ((places == 0u) || (((count - 1u) % 2u) != 0u) || ((window->driven_count + places + 2u) > WINDOW_DRIVEN))
        {
            return 0;
        }
        (void)EMBED_CALL(window_driven_put, GuiWindowCtx, .window = window, .hand = hand,
                         .input = &(Input){.type = INPUT_DOWN, .x = x, .y = y, .button = BUTTON_LEFT});
        int to_x = x;
        int to_y = y;
        for (unsigned int place = 0u; place < places; place += 1u)
        {
            to_x = EMBED_CALL(window_word_number, GuiWindowCtx, .name = words[1u + (2u * place)]);
            to_y = EMBED_CALL(window_word_number, GuiWindowCtx, .name = words[2u + (2u * place)]);
            (void)EMBED_CALL(window_driven_put, GuiWindowCtx, .window = window, .hand = hand,
                             .input = &(Input){.type = INPUT_MOVED, .x = to_x, .y = to_y});
        }
        return EMBED_CALL(window_driven_put, GuiWindowCtx, .window = window, .hand = hand,
                          .input = &(Input){.type = INPUT_UP, .x = to_x, .y = to_y, .button = BUTTON_LEFT});
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = verb, .key = "wheel"))
    {
        const int up = (named != NULL) && EMBED_CALL(window_is, GuiWindowCtx, .name = named, .key = "up");
        if (!up && ((named == NULL) || !EMBED_CALL(window_is, GuiWindowCtx, .name = named, .key = "down")))
        {
            return 0;
        }
        const int notches = (count > 2u) ? EMBED_CALL(window_word_number, GuiWindowCtx, .name = words[2]) : 1;
        const int rows = up ? -notches : notches;
        return EMBED_CALL(window_driven_put, GuiWindowCtx, .window = window, .hand = hand,
                          .input = WHEEL_INPUT(x, y, rows, rows * WHEEL_UNITS, 0));
    }
    if (count < 2u)
    {
        return 0;
    }
    return EMBED_CALL(window_driven_put, GuiWindowCtx, .window = window, .hand = hand,
                      .input = &(Input){.type = INPUT_MOVED,
                                        .x = EMBED_CALL(window_word_number, GuiWindowCtx, .name = words[0]),
                                        .y = EMBED_CALL(window_word_number, GuiWindowCtx, .name = words[1])});
}

// What the pixel at x, y is on, written into `hit`: its hit, and its place among the rows. In the editor, it is its row
// and cell
void window_hit_read(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    GuiWindowHit *const input = args->hit;
    const int x = args->x;
    const int y = args->y;
    input->hit = CLI_HIT_NONE;
    input->x = x;
    input->y = y;
    if (EMBED_CALL(gui_suggest_x.row_at, GuiSuggestXCfg, .suggest_read = &window->suggest, .x = x, .y = y,
                   .at = &input->index))
    {
        input->hit = CLI_HIT_SUGGEST_ROW;
        return;
    }
    if (EMBED_CALL(gui_suggest_x.holds, GuiSuggestXCfg, .suggest_read = &window->suggest, .x = x, .y = y))
    {
        input->hit = CLI_HIT_SUGGEST_LIST;
        return;
    }
    if (EMBED_CALL(gui_hover_x.holds, GuiHoverXCfg, .hover_read = &window->hover, .x = x, .y = y))
    {
        input->hit = CLI_HIT_HOVER_BOX;
        return;
    }
    if (EMBED_CALL(gui_signature_x.holds, GuiSignatureXCfg, .signature_read = &window->signature, .x = x, .y = y))
    {
        input->hit = CLI_HIT_SIGNATURE_BOX;
        return;
    }
    if (EMBED_CALL(gui_change_peek.hit, GuiChangePeekCfg, .x = x, .y = y, .action_out = &input->index))
    {
        input->hit = CLI_HIT_CHANGE_PEEK;
        return;
    }
    if (EMBED_CALL(gui_reference_peek.hit, GuiReferencePeekCfg, .x = x, .y = y, .action_out = &input->level,
                   .row_out = &input->index))
    {
        input->hit = CLI_HIT_REFERENCE_PEEK;
        return;
    }
    input->hit =
        EMBED_CALL(gui_menubar_x.hit, GuiMenubarXCfg, .menubar_read = &window->menubar, .scale = window->frame.scale,
                   .x = x, .y = y, .level = &input->level, .index = &input->index);
    if (input->hit != CLI_HIT_NONE)
    {
        return;
    }
    // a tool of the bar's, before the controls
    input->index = EMBED_CALL(window_top_menu.tools_hit, TopMenuCfg, .frame = &window->frame, .x = x, .y = y);
    if (input->index < g_top_menu_tools_count)
    {
        input->hit = CLI_HIT_BAR_TOOL;
        return;
    }
    // a button of the reader's toolbar, in its row under the titles
    input->index = EMBED_CALL(gui_reader_bar.hit, GuiReaderBarCfg, .frame = &window->frame, .x = x, .y = y);
    if (input->index < EMBED_CALL(reader_menus.toolbar_count, ReaderMenusCfg, .at = 0u))
    {
        input->hit = CLI_HIT_READER_TOOL;
        return;
    }
    input->index = 0u;
    if (EMBED_CALL(wordmark_frame.holds, WordmarkFrameCfg, .wordmark_read = &window->chrome.wordmark,
                   .frame = &window->frame, .x = x, .y = y, .now_ms = clock_milliseconds()))
    {
        input->hit = CLI_HIT_WORDMARK;
        return;
    }
    // the rest of the name's pane takes a press to no view
    if (window->chrome.wordmark.exists &&
        EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = window->frame.work, .x = x, .y = y))
    {
        return;
    }
    if (EMBED_CALL(side_menu_frame.hit, SideMenuFrameCfg, .side_menu_read = &window->chrome.side_menu,
                   .frame = &window->frame, .x = x, .y = y, .at_pointer = &input->index))
    {
        input->hit = CLI_HIT_TOOL;
        return;
    }
    // the status bar takes every press on it, those on none of its pressable items to nothing
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = window->frame.status, .x = x, .y = y))
    {
        const GuiStatus status = EMBED_CALL(window_status_read, GuiWindowCtx, .window_read = window);
        input->hit =
            EMBED_CALL(gui_statusbar_x.hit, GuiStatusbarXCfg, .status = &status, .glyphs = (Glyphs *)&window->glyphs,
                       .icons = (Icons *)&window->icons, .frame = &window->frame, .x = x, .y = y);
        // a crumb as the bar positioned it, off the bar's own items
        if ((input->hit == CLI_HIT_NONE) &&
            EMBED_CALL(gui_crumbs.hit, GuiCrumbsCfg, .x = x, .y = y, .index_out = &input->index))
        {
            input->hit = CLI_HIT_STATUS_CRUMB;
        }
        return;
    }
    // The panel at the foot takes every press on it. It goes to the footer tool's pane head's action or row where one
    // is in it, else to the terminal's parts. A press on none of them does nothing
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = window->frame.terminal, .x = x, .y = y))
    {
        const GuiPaneTable *const foot = EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = window);
        if (foot == NULL)
        {
            input->hit = EMBED_CALL(gui_terminal.hit, GuiTerminalCfg, .terminal_read = &window->terminal,
                                    .frame = &window->frame, .glyphs = (Glyphs *)&window->glyphs, .x = x, .y = y,
                                    .index = &input->index, .row = &input->row, .column = &input->column);
            return;
        }
        const GuiPane *const pane = EMBED_CALL(window_foot_pane_read, GuiWindowCtx, .window_read = window);
        input->index = EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = foot, .pane_read = pane,
                                  .frame = &window->frame, .glyphs = (Glyphs *)&window->glyphs, .x = x, .y = y);
        if (input->index != 0u)
        {
            input->hit = CLI_HIT_FOOT_ACTION;
        }
        else if (EMBED_CALL(gui_pane.hit, GuiPaneCfg, .table = foot, .pane_read = pane, .frame = &window->frame, .x = x,
                            .y = y, .row_pointer = &input->index))
        {
            input->hit = CLI_HIT_FOOT_ROW;
        }
        return;
    }
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = window->frame.side, .x = x, .y = y))
    {
        // the pane's head's action where the pixel is on one, else its row
        const GuiPaneTable *const table = EMBED_CALL(window_pane_table, GuiWindowCtx, .window_read = window);
        if (table == NULL)
        {
            return;
        }
        const GuiPane *const pane = EMBED_CALL(window_pane_read, GuiWindowCtx, .window_read = window);
        input->index = EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = table, .pane_read = pane,
                                  .frame = &window->frame, .glyphs = (Glyphs *)&window->glyphs, .x = x, .y = y);
        if (input->index != 0u)
        {
            input->hit = CLI_HIT_PANE_ACTION;
        }
        else if (EMBED_CALL(gui_pane.hit, GuiPaneCfg, .table = table, .pane_read = pane, .frame = &window->frame,
                            .x = x, .y = y, .row_pointer = &input->index))
        {
            input->hit = CLI_HIT_PANE_ROW;
        }
        return;
    }
    // the Definitions pane's column takes every press on it. A press on its head is the head's action, and a press on
    // a row is the row's
    const GuiPaneTable *const definitions = EMBED_CALL(window_definitions_table, GuiWindowCtx, .window_read = window);
    if ((definitions != NULL) &&
        EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = window->frame.definitions, .x = x, .y = y))
    {
        input->index =
            EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = definitions, .pane_read = &window->definitions_pane,
                       .frame = &window->frame, .glyphs = (Glyphs *)&window->glyphs, .x = x, .y = y);
        if (input->index != 0u)
        {
            input->hit = CLI_HIT_DEFINITIONS_ACTION;
        }
        else if (EMBED_CALL(gui_pane.hit, GuiPaneCfg, .table = definitions, .pane_read = &window->definitions_pane,
                            .frame = &window->frame, .x = x, .y = y, .row_pointer = &input->index))
        {
            input->hit = CLI_HIT_DEFINITIONS_ROW;
        }
        return;
    }
    // the side at the right takes every press on it while a tool's pane is in it. A press on its head is the head's
    // action, and a press on a row is the row's
    const GuiPaneTable *const right = EMBED_CALL(window_right_table, GuiWindowCtx, .window_read = window);
    if ((right != NULL) &&
        EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = window->frame.right, .x = x, .y = y))
    {
        const GuiPane *const pane = EMBED_CALL(window_right_pane_read, GuiWindowCtx, .window_read = window);
        input->index = EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = right, .pane_read = pane,
                                  .frame = &window->frame, .glyphs = (Glyphs *)&window->glyphs, .x = x, .y = y);
        if (input->index != 0u)
        {
            input->hit = CLI_HIT_RIGHT_ACTION;
        }
        else if (EMBED_CALL(gui_pane.hit, GuiPaneCfg, .table = right, .pane_read = pane, .frame = &window->frame,
                            .x = x, .y = y, .row_pointer = &input->index))
        {
            input->hit = CLI_HIT_RIGHT_ROW;
        }
        return;
    }
    int closing = 0;
    int grouped = 0;
    if (EMBED_CALL(gui_tabs_glyphs_frame_count.hit, GuiTabsGlyphsFrameCountCfg, .glyphs = (Glyphs *)&window->glyphs,
                   .frame = &window->frame, .x = x, .y = y, .at_pointer = &input->index, .closing = &closing,
                   .grouped = &grouped))
    {
        input->hit = grouped ? CLI_HIT_TAB_GROUP : (closing ? CLI_HIT_TAB_CLOSE : CLI_HIT_TAB);
        return;
    }
    // the view over the editor takes every pixel of the editor and the map while it is there
    const unsigned int work = EMBED_CALL(window_work.hit, WorkCfg,
                                         .work_read = EMBED_CALL(window_work_here, GuiWindowCtx, .window_read = window),
                                         .frame = &window->frame, .glyphs = (Glyphs *)&window->glyphs, .x = x, .y = y);
    if (work != WORK_OUTSIDE)
    {
        input->hit = CLI_HIT_WORK;
        input->index = work;
        return;
    }
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = window->frame.preview, .x = x, .y = y))
    {
        input->hit = CLI_HIT_PREVIEW;
        return;
    }
    if (window->editor.frame == NULL)
    {
        return;
    }
    const unsigned int size = (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                       .pixels = GUI_CODE_SIZE, .scale = window->frame.scale);
    const float cell =
        EMBED_CALL(glyphs_face_character.cell, GlyphsFaceLetterCfg, .glyphs = (Glyphs *)&window->glyphs, .size = size);
    // the sticky rows are over the editor's top, and a press on them is theirs before the rows under them
    if (EMBED_CALL(gui_editor_position_cell_scale.sticky_at, GuiEditorPositionCellScaleCfg,
                   .editor_read = &window->editor, .place = window->frame.editor, .cell = cell,
                   .scale = window->frame.scale, .x = x, .y = y, .row = &input->row))
    {
        input->hit = CLI_HIT_STICKY;
    }
    else if (EMBED_CALL(gui_editor_position_cell_scale.cell_at, GuiEditorPositionCellScaleCfg,
                        .editor_read = &window->editor, .place = window->frame.editor, .cell = cell,
                        .scale = window->frame.scale, .x = x, .y = y, .row = &input->row, .column = &input->column))
    {
        input->hit = CLI_HIT_EDITOR;
    }
    else if (EMBED_CALL(gui_editor_position_cell_scale.row_at, GuiEditorPositionCellScaleCfg,
                        .editor_read = &window->editor, .place = window->frame.editor, .cell = cell,
                        .scale = window->frame.scale, .x = x, .y = y, .row = &input->row))
    {
        input->hit = CLI_HIT_GUTTER;
    }
}

// The pointer's shape for what the system's hit map gives a pixel `at`. It is a resize arrow on the border and on its
// corners, and the hand on a control. POINTER_SHAPES is for the client and the caption, which the window shapes
EMBED_INLINE unsigned int window_pointer_border_shape(const GuiWindowCtx *args)
{
    static const unsigned char s_shapes[HIT_CLOSE + 1u] = {
        [HIT_CLIENT] = POINTER_SHAPES,
        [HIT_CAPTION] = POINTER_SHAPES,
        [HIT_LEFT] = POINTER_RESIZE_EW,
        [HIT_RIGHT] = POINTER_RESIZE_EW,
        [HIT_TOP] = POINTER_RESIZE_NS,
        [HIT_BOTTOM] = POINTER_RESIZE_NS,
        [HIT_TOP_LEFT] = POINTER_RESIZE_NWSE,
        [HIT_BOTTOM_RIGHT] = POINTER_RESIZE_NWSE,
        [HIT_TOP_RIGHT] = POINTER_RESIZE_NESW,
        [HIT_BOTTOM_LEFT] = POINTER_RESIZE_NESW,
        [HIT_MINIMIZE] = POINTER_HAND,
        [HIT_MAXIMIZE] = POINTER_HAND,
        [HIT_CLOSE] = POINTER_HAND,
    };
    return (args->at <= HIT_CLOSE) ? s_shapes[args->at] : POINTER_SHAPES;
}

// The compass of the autoscroll for the pointer at x, y. It is at rest inside the rest pixels each way. Else it is the
// compass with the arrow lit the way the pointer lies from the press point.
//
// A way is one of eight. A distance across less than 0.414 of the distance down is north or south. That figure is the
// tangent of an eighth of a half turn. The same test the other way gives east or west, and any other way is a diagonal
EMBED_INLINE unsigned int window_autoscroll_compass(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    const int across = EMBED_CALL(window_autoscroll_past, GuiWindowCtx, .x = args->x - window->autoscroll_x);
    const int down = EMBED_CALL(window_autoscroll_past, GuiWindowCtx, .x = args->y - window->autoscroll_y);
    if ((across == 0) && (down == 0))
    {
        return POINTER_MOVE;
    }
    // a pointer's distance from the press point is a few thousand pixels at the most, far inside an int
    const long long wide = (across < 0) ? -(long long)across : (long long)across;
    const long long tall = (down < 0) ? -(long long)down : (long long)down;
    if ((wide * 1000LL) <= (tall * 414LL))
    {
        return (down < 0) ? POINTER_GLIDE_N : POINTER_GLIDE_S;
    }
    if ((tall * 1000LL) <= (wide * 414LL))
    {
        return (across < 0) ? POINTER_GLIDE_W : POINTER_GLIDE_E;
    }
    if (down < 0)
    {
        return (across < 0) ? POINTER_GLIDE_NW : POINTER_GLIDE_NE;
    }
    return (across < 0) ? POINTER_GLIDE_SW : POINTER_GLIDE_SE;
}

// Return 1 if the pixel at x, y is on the terminal's top edge, which drags its height. The edge is the panel's top
// line and the grip's reach on each side of it.
int window_terminal_grip(const GuiWindowCtx *args)
{
    const WindowFrame *const frame = &args->window_read->frame;
    const int reach =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = TERMINAL_GRIP, .scale = frame->scale);
    return !EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = frame->terminal) &&
           EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                      .rect = (Rect){frame->terminal.x, frame->terminal.y - reach, frame->terminal.width, 2 * reach},
                      .x = args->x, .y = args->y);
}

// Return 1 if the pixel at x, y is on the left edge of the preview beside the text, which drags its width. The edge is
// the preview's left line and the grip's reach on each side of it.
int window_preview_grip(const GuiWindowCtx *args)
{
    const WindowFrame *const frame = &args->window_read->frame;
    const int reach =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = PREVIEW_GRIP, .scale = frame->scale);
    return (frame->preview_mode == FRAME_PREVIEW_BESIDE) &&
           !EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = frame->preview) &&
           EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                      .rect = (Rect){frame->preview.x - reach, frame->preview.y, 2 * reach, frame->preview.height},
                      .x = args->x, .y = args->y);
}

// The pointer's shape on the main window at x, y. The compass while the autoscroll runs, and the shape of the
// border, a corner or a control where the pixel is on one. Then a drag's own shape. The arrow left and right shows
// while a drag moves a table's column line, and the beam while a drag moves the editor's choice.
//
// Else it is the text beam where a press puts the caret. The arrow up and down stands on the terminal's top edge, and
// the arrow left and right on the preview's left edge. It is the hand on a part a press acts on, and elsewhere the
// arrow, with the hourglass while the busy circle shows
EMBED_INLINE unsigned int window_pointer_shape(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    if (window->autoscroll)
    {
        return EMBED_CALL(window_autoscroll_compass, GuiWindowCtx, .window_read = window, .x = args->x, .y = args->y);
    }
    const Input at = {.type = INPUT_MOVED, .x = args->x, .y = args->y};
    const unsigned int border =
        EMBED_CALL(window_pointer_border_shape, GuiWindowCtx,
                   .at = EMBED_CALL(cli_window_input.hit, GuiWindowInputCfg, .window_read = window, .input = &at));
    if (border != POINTER_SHAPES)
    {
        return border;
    }
    if (window->column_drag != 0u)
    {
        return POINTER_RESIZE_EW;
    }
    if (window->dragging)
    {
        return POINTER_TEXT;
    }
    if (window->terminal_gripped ||
        EMBED_CALL(window_terminal_grip, GuiWindowCtx, .window_read = window, .x = args->x, .y = args->y))
    {
        return POINTER_RESIZE_NS;
    }
    if (window->preview_gripped ||
        EMBED_CALL(window_preview_grip, GuiWindowCtx, .window_read = window, .x = args->x, .y = args->y))
    {
        return POINTER_RESIZE_EW;
    }
    GuiWindowHit hit = {CLI_HIT_NONE, 0u, 0u, 0ULL, 0ULL};
    EMBED_CALL(window_hit_read, GuiWindowCtx, .window_read = window, .x = args->x, .y = args->y, .hit = &hit);
    // each hit's shape, the arrow for a hit not named
    static const unsigned char s_hit_shapes[CLI_HIT_REFERENCE_PEEK + 1u] = {
        [CLI_HIT_EDITOR] = POINTER_TEXT,
        [CLI_HIT_TERMINAL] = POINTER_TEXT,
        [CLI_HIT_QUICK_BOX] = POINTER_TEXT,
        [CLI_HIT_TERMINAL_PANEL] = POINTER_RESIZE_NS,
        [CLI_HIT_MENU_TITLE] = POINTER_HAND,
        [CLI_HIT_MENU_ROW] = POINTER_HAND,
        [CLI_HIT_TAB] = POINTER_HAND,
        [CLI_HIT_TAB_CLOSE] = POINTER_HAND,
        [CLI_HIT_TOOL] = POINTER_HAND,
        [CLI_HIT_PANE_ROW] = POINTER_HAND,
        [CLI_HIT_PANE_ACTION] = POINTER_HAND,
        [CLI_HIT_SUGGEST_ROW] = POINTER_HAND,
        [CLI_HIT_WORDMARK] = POINTER_HAND,
        [CLI_HIT_TERMINAL_TAB] = POINTER_HAND,
        [CLI_HIT_TERMINAL_TAB_CLOSE] = POINTER_HAND,
        [CLI_HIT_TERMINAL_NEW] = POINTER_HAND,
        [CLI_HIT_TERMINAL_SPLIT] = POINTER_HAND,
        [CLI_HIT_STATUS_NOTICE] = POINTER_HAND,
        [CLI_HIT_STATUS_SILENCE] = POINTER_HAND,
        [CLI_HIT_STATUS_FOCUS] = POINTER_HAND,
        [CLI_HIT_FOOT_ROW] = POINTER_HAND,
        [CLI_HIT_FOOT_ACTION] = POINTER_HAND,
        [CLI_HIT_QUICK_ROW] = POINTER_HAND,
        [CLI_HIT_STATUS_CRUMB] = POINTER_HAND,
        [CLI_HIT_CHANGE_PEEK] = POINTER_HAND,
        [CLI_HIT_STICKY] = POINTER_HAND,
        [CLI_HIT_BAR_TOOL] = POINTER_HAND,
        [CLI_HIT_DEFINITIONS_ROW] = POINTER_HAND,
        [CLI_HIT_DEFINITIONS_ACTION] = POINTER_HAND,
        [CLI_HIT_RIGHT_ROW] = POINTER_HAND,
        [CLI_HIT_RIGHT_ACTION] = POINTER_HAND,
        [CLI_HIT_TAB_GROUP] = POINTER_HAND,
        [CLI_HIT_READER_TOOL] = POINTER_HAND,
        [CLI_HIT_REFERENCE_PEEK] = POINTER_HAND,
    };
    const unsigned int shape = (hit.hit <= CLI_HIT_REFERENCE_PEEK) ? s_hit_shapes[hit.hit] : POINTER_ARROW;
    return ((shape == POINTER_ARROW) && window->busy.displayed) ? POINTER_BUSY : shape;
}

// The main window's pointer put at x, y in the shape it is in there where `on`, or taken off the window at its last
// place. A pointer that changed owes a draw of its move alone
void window_pointer_track(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const int x = args->on ? args->x : window->pointer.x;
    const int y = args->on ? args->y : window->pointer.y;
    const unsigned int shape =
        args->on ? EMBED_CALL(window_pointer_shape, GuiWindowCtx, .window_read = window, .x = x, .y = y)
                 : window->pointer.shape;
    // the view's thread moves the pointer's own surface to the place: the frame draws nothing for it
    (void)EMBED_CALL(pointer_place_table.place, PointerPlaceCfg, .pointer = &window->pointer, .x = x, .y = y,
                     .shape = shape, .shown = args->on);
}

static int window_pointer_surface_called(const GuiWindowPointerCfg *args)
{
    Pointer *const pointer = args->pointer;
    const Input *const input = args->input;
    if (input->type == INPUT_LEFT)
    {
        return EMBED_CALL(pointer_place_table.place, PointerPlaceCfg, .pointer = pointer, .x = pointer->x,
                          .y = pointer->y, .shape = pointer->shape, .shown = 0);
    }
    const int placed = (input->type == INPUT_MOVED) || (input->type == INPUT_DOWN) || (input->type == INPUT_UP) ||
                       (input->type == INPUT_WHEEL);
    if (!placed)
    {
        return 0;
    }
    const unsigned int border = EMBED_CALL(window_pointer_border_shape, GuiWindowCtx, .at = args->hit);
    return EMBED_CALL(pointer_place_table.place, PointerPlaceCfg, .pointer = pointer, .x = input->x, .y = input->y,
                      .shape = (border != POINTER_SHAPES) ? border : POINTER_ARROW, .shown = 1);
}

int gui_window_pointer_surface(const GuiWindowPointerCfg *args)
{
    window_frames_taken();
    const int answer = window_pointer_surface_called(args);
    window_frames_given();
    return answer;
}

// whether Shift is down on the input
int window_shift(const GuiWindowCtx *args)
{
    return (args->input->mods & MOD_SHIFT) != 0u;
}

// The right button pressed or the wheel turned at x, y. Away from the open menus it closes them, as menu.js closes them
// on any press or wheel outside them. On a menu, or on the bar's titles while the bar's menu is open, it does nothing
void window_menus_away(const GuiWindowCtx *args)
{
    if (menus_levels() == 0u)
    {
        return;
    }
    GuiWindowHit pressed = {CLI_HIT_NONE, 0u, 0u, 0ULL, 0ULL};
    EMBED_CALL(window_hit_read, GuiWindowCtx, .window_read = args->window, .x = args->x, .y = args->y, .hit = &pressed);
    if ((pressed.hit != CLI_HIT_MENU_ROW) && ((pressed.hit != CLI_HIT_MENU_TITLE) || (menus_open_title() < 0)))
    {
        EMBED_CALL(window_menus_close, GuiWindowCtx, .window = args->window);
    }
}

// The press a terminal's part names, its place among the terminal's hits, which go in the order the window's go. It is
// 0 for a press on none of the terminal's parts
unsigned int window_terminal_hit(const GuiWindowCtx *args)
{
    const unsigned int hit = args->hit->hit;
    return ((hit >= CLI_HIT_TERMINAL) && (hit <= CLI_HIT_TERMINAL_PANEL))
               ? (TERMINAL_HIT_PANE + (hit - CLI_HIT_TERMINAL))
               : 0u;
}

// the view displayed scrolled to put the line `row` of `hit` at its top
void window_view_scroll(const GuiWindowCtx *args)
{
    const ViewInput scrolled = {.type = VIEW_SCROLL, .top = args->hit->row};
    EMBED_CALL(window_view_input, GuiWindowCtx, .window = args->window, .view_input = &scrolled, .edited = 0);
}
