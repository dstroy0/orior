// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// main.c: the window's program, a pump and a blit. The command line runs on the words that the program started with.
// Where it leaves a window to open, the view begins on a thread of the command line's. The window opens on the system
// at the place saved for the tree, else in the middle of the main monitor.
//
// Every event that the system gives goes to the view's ring. The program does each order that the view writes back, and
// shows a raster that an order passes over. The loop runs until the window closes, and the place goes into the store as
// it does.
#include "../../../includes/callback_cfg/callback_cfg.h"
#include "../../../includes/command_line/command_line.h"
#include "../../../includes/pool/pool.h"
#include "../../cli/src/machine/overseer.h"
#include "../../../includes/messages/messages.h"
#include "../../cli/src/scripts/scripts.h"
#include "../../../includes/window/system.h"
#include "thread.h"

// the window's size where the store has none, in the system's pixels
#define GUI_FIRST_WIDTH 1440u
#define GUI_FIRST_HEIGHT 920u

typedef struct
{
    const CliViewOrder *order;
    unsigned int surface;
    const VerbaLinea *err_msg;
} MainCtx;

static GuiSystem *s_system;
static GuiSystem *s_preferences;
static GuiSystem *s_dialog;
static GuiSystem *s_floated;

// each window's events come with the surface they are of
static const unsigned int s_main_surface = CLI_VIEW_MAIN;
static const unsigned int s_preferences_surface = CLI_VIEW_PREFERENCES;
static const unsigned int s_dialog_surface = CLI_VIEW_DIALOG;
static const unsigned int s_floated_surface = CLI_VIEW_FLOATED;

static void main_woken_elsewhere(void *context)
{
    (void)context;
    if (s_system != NULL)
    {
        EMBED_CALL(gui_system_table.wake, GuiSystemCfg, .system = s_system);
    }
}

static void main_sized(const GuiEachWidthHeightScaleCfg *args)
{
    cli_view_resize(&(CliViewResizeCfg){.surface = *(const unsigned int *)args->context,
                                        .width = args->width,
                                        .height = args->height,
                                        .scale = args->scale,
                                        .frame_ms = args->frame_ms,
                                        .sizing = args->sizing});
}

// An input of the system put on the ring of the view. The editor reads a key by its whole name, with its modifiers, as
// GUI_INPUT_KEY gives it. The game of the preview reads a key by its bare name, and the input of a pad. It takes them
// while it has the focus
static void main_input(const GuiEachInputCfg *args)
{
    const CliViewEvent event = {
        .type = CLI_VIEW_EVENT_INPUT, .surface = *(const unsigned int *)args->context, .input = *args->input};
    cli_view_event(&(CliViewThreadCfg){.event = &event});
}

static unsigned int main_hit(const GuiEachInputCfg *args)
{
    return cli_view_hit(
        &(CliViewThreadCfg){.surface = *(const unsigned int *)args->context, .x = args->input->x, .y = args->input->y});
}

// Preferences' window closed where it is open. A window that another owns goes before its owner does
static void main_preferences_close(void)
{
    if (s_preferences != NULL)
    {
        EMBED_CALL(gui_system_table.close, GuiSystemCfg, .system = s_preferences);
        EMBED_CALL(gui_system_table.free, GuiSystemCfg, .system = s_preferences);
        s_preferences = NULL;
    }
}

// the dialog's window closed where it is open. Its owner takes input again as it goes
static void main_dialog_close(void)
{
    if (s_dialog != NULL)
    {
        EMBED_CALL(gui_system_table.close, GuiSystemCfg, .system = s_dialog);
        EMBED_CALL(gui_system_table.free, GuiSystemCfg, .system = s_dialog);
        s_dialog = NULL;
    }
}

// the floated tool's window closed where it is open
static void main_floated_close(void)
{
    if (s_floated != NULL)
    {
        EMBED_CALL(gui_system_table.close, GuiSystemCfg, .system = s_floated);
        EMBED_CALL(gui_system_table.free, GuiSystemCfg, .system = s_floated);
        s_floated = NULL;
    }
}

static void main_closing(void *context)
{
    (void)context;
    main_dialog_close();
    main_floated_close();
    main_preferences_close();
    CliWindowPosition place;
    EMBED_CALL(gui_system_position.place, GuiSystemPositionCfg, .system_read = s_system, .position_out = &place);
    cli_view_place_store(&(CliViewThreadCfg){.root = cli_command_line_root(), .place = &place});
    EMBED_CALL(gui_system_pointer.close, GuiSystemPointerCfg, .shown = 0);
    EMBED_CALL(gui_system_table.close, GuiSystemCfg, .system = s_system);
    s_system = NULL;
}

static void main_preferences_nothing(void *context)
{
    (void)context;
}

// the system asks to close Preferences' window: the view gets a note, and an order after closes it
static void main_preferences_closing(void *context)
{
    (void)context;
    const CliViewEvent event = {.type = CLI_VIEW_EVENT_CLOSING, .surface = CLI_VIEW_PREFERENCES};
    cli_view_event(&(CliViewThreadCfg){.event = &event});
}

static void main_preferences_displayed(const GuiEachDisplayedCfg *args)
{
    (void)args;
}

// the system asks to close the dialog's window: the view gets a note, and an order after closes it
static void main_dialog_closing(void *context)
{
    (void)context;
    const CliViewEvent event = {.type = CLI_VIEW_EVENT_CLOSING, .surface = CLI_VIEW_DIALOG};
    cli_view_event(&(CliViewThreadCfg){.event = &event});
}

// the system asks to close the floated tool's window: the view gets a note, and an order after closes it
static void main_floated_closing(void *context)
{
    (void)context;
    const CliViewEvent event = {.type = CLI_VIEW_EVENT_CLOSING, .surface = CLI_VIEW_FLOATED};
    cli_view_event(&(CliViewThreadCfg){.event = &event});
}

static void main_displayed(const GuiEachDisplayedCfg *args)
{
    const CliViewEvent event = {.type = CLI_VIEW_EVENT_DISPLAYED, .flag = args->displayed};
    cli_view_event(&(CliViewThreadCfg){.event = &event});
}

// a change of the system's wish for less motion or of its scheme: the view gets both as they are now
static void main_motion(void *context)
{
    (void)context;
    const CliViewEvent event = {
        .type = CLI_VIEW_EVENT_MOTION,
        .flag = EMBED_CALL(gui_system_position.motion_reduce, GuiSystemPositionCfg, .system_read = s_system)};
    cli_view_event(&(CliViewThreadCfg){.event = &event});
    const CliViewEvent scheme = {
        .type = CLI_VIEW_EVENT_SCHEME,
        .flag = EMBED_CALL(gui_system_position.scheme_light, GuiSystemPositionCfg, .system_read = s_system)};
    cli_view_event(&(CliViewThreadCfg){.event = &scheme});
}

// Preferences' window opened in the middle of the main window at the size asked, no taller than the main window. The
// view gets its size with the scale it is at, or a note that the system refused it
static void main_preferences_open(const MainCtx *args)
{
    static const GuiSystemEvents s_events = {main_sized,
                                             main_input,
                                             main_preferences_nothing,
                                             main_preferences_closing,
                                             main_hit,
                                             main_preferences_displayed,
                                             main_preferences_nothing};
    CliWindowPosition over;
    EMBED_CALL(gui_system_position.place, GuiSystemPositionCfg, .system_read = s_system, .position_out = &over);
    const unsigned int height = (args->order->height < over.height) ? args->order->height : over.height;
    // a window's sides are far inside what an int represents
    const CliWindowPosition place = {over.x + (((int)over.width - (int)args->order->width) / 2),
                                     over.y + (((int)over.height - (int)height) / 2), args->order->width, height, 0};
    char error_text[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea why = {error_text, sizeof(error_text), 0ULL};
    s_preferences = EMBED_CALL(gui_system_position_title.owner_open, GuiSystemPositionTitleCfg, .owner = s_system,
                               .place = &place, .title = cli_message("menu.preferences"), .events = &s_events,
                               .context = (void *)&s_preferences_surface, .err_msg = &why);
    if (s_preferences == NULL)
    {
        const CliViewEvent refused = {.type = CLI_VIEW_EVENT_REFUSED, .surface = CLI_VIEW_PREFERENCES};
        cli_view_event(&(CliViewThreadCfg){.event = &refused});
        return;
    }
    cli_view_resize(&(CliViewResizeCfg){
        .surface = CLI_VIEW_PREFERENCES,
        .width = args->order->width,
        .height = height,
        .scale = EMBED_CALL(gui_system_position.scale, GuiSystemPositionCfg, .system_read = s_preferences)});
}

// The dialog's window opened modal in the middle of the window that owns it, at the size asked and no larger than the
// owner. Its size goes to the view with the scale it is at, or the view hears that the system refused it
static void main_dialog_open(const MainCtx *args)
{
    static const GuiSystemEvents s_events = {main_sized,
                                             main_input,
                                             main_preferences_nothing,
                                             main_dialog_closing,
                                             main_hit,
                                             main_preferences_displayed,
                                             main_preferences_nothing};
    GuiSystem *const owner =
        ((args->order->owner == CLI_VIEW_PREFERENCES) && (s_preferences != NULL)) ? s_preferences : s_system;
    CliWindowPosition over;
    EMBED_CALL(gui_system_position.place, GuiSystemPositionCfg, .system_read = owner, .position_out = &over);
    const unsigned int width = (args->order->width < over.width) ? args->order->width : over.width;
    const unsigned int height = (args->order->height < over.height) ? args->order->height : over.height;
    // a window's sides are far inside what an int represents
    const CliWindowPosition place = {over.x + (((int)over.width - (int)width) / 2),
                                     over.y + (((int)over.height - (int)height) / 2), width, height, 0};
    char error_text[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea why = {error_text, sizeof(error_text), 0ULL};
    s_dialog = EMBED_CALL(gui_system_position_title.owner_open, GuiSystemPositionTitleCfg, .owner = owner,
                          .place = &place, .title = "orior", .events = &s_events, .context = (void *)&s_dialog_surface,
                          .err_msg = &why, .modal = 1);
    if (s_dialog == NULL)
    {
        const CliViewEvent refused = {.type = CLI_VIEW_EVENT_REFUSED, .surface = CLI_VIEW_DIALOG};
        cli_view_event(&(CliViewThreadCfg){.event = &refused});
        return;
    }
    cli_view_resize(&(CliViewResizeCfg){
        .surface = CLI_VIEW_DIALOG,
        .width = width,
        .height = height,
        .scale = EMBED_CALL(gui_system_position.scale, GuiSystemPositionCfg, .system_read = s_dialog)});
}

// The floated tool's window opened at the right of the main window at the size asked, no taller than the main window.
// It goes inside the main window's right edge where the monitor has no room past it. The view gets its size with the
// scale it is at, or a note that the system refused it
static void main_floated_open(const MainCtx *args)
{
    static const GuiSystemEvents s_events = {main_sized,
                                             main_input,
                                             main_preferences_nothing,
                                             main_floated_closing,
                                             main_hit,
                                             main_preferences_displayed,
                                             main_preferences_nothing};
    CliWindowPosition over;
    EMBED_CALL(gui_system_position.place, GuiSystemPositionCfg, .system_read = s_system, .position_out = &over);
    const unsigned int height = (args->order->height < over.height) ? args->order->height : over.height;
    // a window's sides are far inside what an int represents
    const CliWindowPosition place = {over.x + (int)over.width - (int)args->order->width,
                                     over.y + (((int)over.height - (int)height) / 2), args->order->width, height, 0};
    char error_text[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea why = {error_text, sizeof(error_text), 0ULL};
    s_floated =
        EMBED_CALL(gui_system_position_title.owner_open, GuiSystemPositionTitleCfg, .owner = s_system, .place = &place,
                   .title = "orior", .events = &s_events, .context = (void *)&s_floated_surface, .err_msg = &why);
    if (s_floated == NULL)
    {
        const CliViewEvent refused = {.type = CLI_VIEW_EVENT_REFUSED, .surface = CLI_VIEW_FLOATED};
        cli_view_event(&(CliViewThreadCfg){.event = &refused});
        return;
    }
    cli_view_resize(&(CliViewResizeCfg){
        .surface = CLI_VIEW_FLOATED,
        .width = args->order->width,
        .height = height,
        .scale = EMBED_CALL(gui_system_position.scale, GuiSystemPositionCfg, .system_read = s_floated)});
}

// the system that shows `surface`, NULL where its window no longer is
static GuiSystem *main_system_of(const MainCtx *args)
{
    if (args->surface == CLI_VIEW_PREFERENCES)
    {
        return s_preferences;
    }
    if (args->surface == CLI_VIEW_FLOATED)
    {
        return s_floated;
    }
    return (args->surface == CLI_VIEW_DIALOG) ? s_dialog : s_system;
}

// a raster shown on its surface, and the view told once it shows. A surface that is no longer there has nothing to show
// it on
static void main_present(const MainCtx *args)
{
    const GuiSystem *const system = EMBED_CALL(main_system_of, MainCtx, .surface = args->order->surface);
    if ((system != NULL) && (args->order->type == CLI_VIEW_ORDER_PRESENT))
    {
        EMBED_CALL(gui_system_raster.present, GuiSystemRasterCfg, .system = system, .raster = &args->order->raster,
                   .border_active = args->order->border_active, .border_inactive = args->order->border_inactive);
    }
    else if (system != NULL)
    {
        EMBED_CALL(gui_system_raster.present_part, GuiSystemRasterCfg, .system = system, .raster = &args->order->raster,
                   .part = args->order->part, .border_active = args->order->border_active,
                   .border_inactive = args->order->border_inactive);
    }
    const CliViewEvent displayed = {.type = CLI_VIEW_EVENT_PRESENTED, .surface = args->order->surface};
    cli_view_event(&(CliViewThreadCfg){.event = &displayed});
}

// A pointer's surface moved to the place that the order gives in the client of its surface. Where the order brings a
// picture, the call copies it first, and tells the view that it took the picture. A surface that is no longer there
// takes its pointer off the screen
static void main_pointer_put(const MainCtx *args)
{
    const CliViewOrder *const order = args->order;
    const GuiSystem *const system = EMBED_CALL(main_system_of, MainCtx, .surface = order->surface);
    // a picture's sides are a few dozen pixels, not negative
    EMBED_CALL(gui_system_pointer.put, GuiSystemPointerCfg, .at = order->pointer, .system_read = system,
               .picture = order->raster.pixels, .width = (unsigned int)order->part.width,
               .height = (unsigned int)order->part.height, .x = order->part.x, .y = order->part.y,
               .shown = order->shown && (system != NULL));
    if (order->raster.pixels != NULL)
    {
        const CliViewEvent taken = {
            .type = CLI_VIEW_EVENT_POINTER_TAKEN, .surface = order->surface, .pointer = order->pointer};
        cli_view_event(&(CliViewThreadCfg){.event = &taken});
    }
}

// every order that waits done, until the window closes under one
static void main_woken(void *context)
{
    (void)context;
    CliViewOrder order;
    while ((s_system != NULL) && cli_view_order(&(CliViewThreadCfg){.order = &order}))
    {
        switch (order.type)
        {
        case CLI_VIEW_ORDER_PRESENT:
        case CLI_VIEW_ORDER_PRESENT_PART:
            EMBED_CALL(main_present, MainCtx, .order = &order);
            break;
        case CLI_VIEW_ORDER_ACT:
            EMBED_CALL(gui_system_table.act, GuiSystemCfg, .system = s_system, .act = order.act);
            break;
        case CLI_VIEW_ORDER_PREFERENCES_OPEN:
            EMBED_CALL(main_preferences_open, MainCtx, .order = &order);
            break;
        case CLI_VIEW_ORDER_PREFERENCES_CLOSE: {
            main_preferences_close();
            const CliViewEvent closed = {.type = CLI_VIEW_EVENT_CLOSED, .surface = CLI_VIEW_PREFERENCES};
            cli_view_event(&(CliViewThreadCfg){.event = &closed});
            break;
        }
        case CLI_VIEW_ORDER_DIALOG_OPEN:
            EMBED_CALL(main_dialog_open, MainCtx, .order = &order);
            break;
        case CLI_VIEW_ORDER_DIALOG_CLOSE:
            main_dialog_close();
            break;
        case CLI_VIEW_ORDER_FLOATED_OPEN:
            EMBED_CALL(main_floated_open, MainCtx, .order = &order);
            break;
        case CLI_VIEW_ORDER_FLOATED_CLOSE: {
            main_floated_close();
            const CliViewEvent closed = {.type = CLI_VIEW_EVENT_CLOSED, .surface = CLI_VIEW_FLOATED};
            cli_view_event(&(CliViewThreadCfg){.event = &closed});
            break;
        }
        case CLI_VIEW_ORDER_POINTER:
            EMBED_CALL(main_pointer_put, MainCtx, .order = &order);
            break;
        case CLI_VIEW_ORDER_ICON:
            EMBED_CALL(gui_system_title_icon.icon, GuiSystemTitleIconCfg, .system = s_system,
                       .title_icon = &order.raster, .taskbar_icon = &order.raster_large);
            break;
        default:
            break;
        }
    }
}

// a line of the errors, with `orior: ` before the text
static void main_err(const MainCtx *args)
{
    char text[CLI_ERR_MSG_MAX_LEN + 8u];
    VerbaLinea line = {text, sizeof(text), 0ULL};
    mmgr_line_put(&line, "orior: ");
    mmgr_line_put_n(&line, args->err_msg->out, mmgr_line_ok(args->err_msg) ? args->err_msg->at : 0ULL);
    mmgr_line_ch(&line, '\n');
    EMBED_CALL(query_errors_internal.terminal_write, QueryErrorsCtx, .errors = 1, .text = text,
               .length = mmgr_line_ok(&line) ? line.at : 0ULL);
}

// the window's pool at the budget that its setting asks for, View's Memory Budget
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return cli_pool_budget_bytes();
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    int window = 0;
    const int code = cli_command_line_window(&(CliCommandLineWindowCfg){.window = &window});
    if (!window)
    {
        return code;
    }
    char error_text[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea why = {error_text, sizeof(error_text), 0ULL};
    unsigned int display_width = 0u;
    unsigned int display_height = 0u;
    EMBED_CALL(gui_system_width.display_max, GuiSystemWidthCfg, .width = &display_width, .height = &display_height);
    const CliViewBeginCfg begin = {main_woken_elsewhere, NULL, display_width, display_height, &why};
    if (!cli_view_begin(&begin))
    {
        EMBED_CALL(main_err, MainCtx, .err_msg = &why);
        return 1;
    }
    CliWindowArea areas[GUI_MONITORS];
    const unsigned int count =
        EMBED_CALL(cli_system_areas.areas, GuiSystemAreasCfg, .areas = areas, .max = GUI_MONITORS);
    CliWindowPosition place;
    if (!cli_view_place_saved(
            &(CliViewThreadCfg){.root = cli_command_line_root(), .areas = areas, .count = count, .place = &place}))
    {
        // the first size, in the middle of the main monitor where there is one
        place = (CliWindowPosition){0, 0, GUI_FIRST_WIDTH, GUI_FIRST_HEIGHT, 0};
        if (count > 0u)
        {
            // the window's size is far inside what an int represents
            place.x = areas[0].x + (((int)areas[0].width - (int)GUI_FIRST_WIDTH) / 2);
            place.y = areas[0].y + (((int)areas[0].height - (int)GUI_FIRST_HEIGHT) / 2);
        }
    }
    static const GuiSystemEvents s_events = {main_sized, main_input,     main_woken, main_closing,
                                             main_hit,   main_displayed, main_motion};
    s_system = EMBED_CALL(gui_system_position_title.open, GuiSystemPositionTitleCfg, .place = &place, .title = "orior",
                          .events = &s_events, .context = (void *)&s_main_surface, .err_msg = &why);
    if (s_system == NULL)
    {
        EMBED_CALL(main_err, MainCtx, .err_msg = &why);
        cli_scripts_end();
        cli_view_end();
        cli_overseer_end();
        return 1;
    }
    main_motion(NULL);
    // the pads read for the game of the preview, which takes them while it has the focus. A system with no pads gives
    // none, and the editor goes on
    (void)EMBED_CALL(gui_system_gamepads.pads, GuiSystemPadsCfg, .system = s_system, .on = 1,
                     .owner = g_gui_pads_owner);
    // the orders written before the window was, whose wakes went nowhere
    main_woken(NULL);
    // the call keeps the record here, to give it back after the loop. A close of the window inside the loop lets go of
    // s_system, and leaves the record for the loop to read until it returns
    GuiSystem *const system = s_system;
    EMBED_CALL(gui_system_table.run, GuiSystemCfg, .system = system);
    EMBED_CALL(gui_system_table.free, GuiSystemCfg, .system = system);
    // each script plugin's host stores its state and stops first. The overseer's records go back after the view's end,
    // once every server and session that reports to it stops
    cli_scripts_end();
    cli_view_end();
    cli_overseer_end();
    return 0;
}
