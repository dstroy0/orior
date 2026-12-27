// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// debug_test.c: the Debug pane's check through its table's hooks, against a session of the check's own. The session's
// requests answer fixed data. The Debug tool has a foot table in the panel at the work's foot. With no session, the
// rows are the notice, and the pane draws in the panel and not in the side. The steps hit where the module shows them,
// and a step that does not show takes no box. A choice shows its view, and the rows follow it.
//
// After a stop, a frame in the tree opens at its line, and a frame outside the tree does not. An arrow opens a
// variable, and a press beside it does not. The field takes the keys. Text and Enter add a watch, and Escape lets the
// keys go. A step that the pointer presses reaches its request, and the console's lines scroll under the wheel
#include "../../../../../includes/develop/debug/debug_pane.h"
#include "../../../../../includes/window/block.h"
#include "../../../../../ui/gui/src/debug.h"
#include "../cli/cli_check.h"

#define CHECK_ROOT "/check/tree"
#define CHECK_HEIGHT 260

// what the check's adapter was last asked to step
static char s_how[32];

static void sessions_written(const DebugOutErrMsgIdStepCfg *args)
{
    mmgr_line_put(args->out, "[{\"id\":1,\"name\":\"prog.py\",\"tool\":\"debugpy\",\"language\":\"python\","
                             "\"step_back\":false}]");
}

static int threads_written(const DebugOutErrMsgIdStepCfg *args)
{
    mmgr_line_put(args->out, "[{\"id\":7,\"name\":\"main\"}]");
    return 1;
}

static int stack_written(const DebugOutErrMsgIdThreadCfg *args)
{
    mmgr_line_put(args->out, "[{\"id\":100,\"name\":\"inner\",\"path\":");
    args->named(&(DebugPathWrittenCfg){.context = args->context, .path = CHECK_ROOT "/src/prog.py", .out = args->out});
    mmgr_line_put(args->out, ",\"line\":11,\"col\":0,\"ip\":null},{\"id\":101,\"name\":\"outer\",\"path\":");
    args->named(&(DebugPathWrittenCfg){.context = args->context, .path = "/usr/lib/other.py", .out = args->out});
    mmgr_line_put(args->out, ",\"line\":3,\"col\":0,\"ip\":null}]");
    return 1;
}

static int scopes_written(const DebugOutErrMsgCfg *args)
{
    mmgr_line_put(args->out, "[{\"name\":\"Locals\",\"reference\":10,\"expensive\":false}]");
    return 1;
}

static int variables_written(const DebugOutCfg *args)
{
    if (args->reference == 10LL)
    {
        mmgr_line_put(args->out, "[{\"name\":\"items\",\"value\":\"[1, 2]\",\"type\":\"list\",\"reference\":30,"
                                 "\"memory\":null}]");
        return 1;
    }
    mmgr_line_put(args->out, "[{\"name\":\"0\",\"value\":\"1\",\"type\":\"int\",\"reference\":0,\"memory\":null},"
                             "{\"name\":\"1\",\"value\":\"2\",\"type\":\"int\",\"reference\":0,\"memory\":null}]");
    return 1;
}

static int evaluated(const DebugOutErrMsgCfg *args)
{
    (void)args->expression;
    mmgr_line_put(args->out, "{\"name\":\"count\",\"value\":\"3\",\"type\":\"int\",\"reference\":0,\"memory\":null}");
    return 1;
}

static int stepped(const DebugOutErrMsgIdThreadHowCfg *args)
{
    VerbaLinea how = {s_how, EMBED_SIZEOF(s_how), 0ULL};
    mmgr_line_put(&how, args->how);
    (void)mmgr_line_finish(&how);
    return 1;
}

static int stepped_across(const DebugRootOutErrMsgCfg *args)
{
    (void)args;
    return 1;
}

static void stopped(const DebugCfg *args)
{
    (void)args;
}

static const DebugPaneRequestsNs s_requests = {
    .sessions = sessions_written,
    .threads = threads_written,
    .stack = stack_written,
    .scopes = scopes_written,
    .variables = variables_written,
    .evaluate = evaluated,
    .step = stepped,
    .step_across = stepped_across,
    .stop = stopped,
};

// the command `name` that the pane hands to the window, run as the window runs a step of the bar
static int command_ran(void *context, const char *name, const char *const *words, unsigned int count)
{
    (void)context;
    (void)words;
    (void)count;
    return EMBED_CALL(debug_pane_bar.step_run, DebugPaneBarCfg, .root = CHECK_ROOT, .name = name);
}

// the steps of the pane until no request goes on or waits, for 10 s at most
static void pane_settled(void)
{
    const unsigned long long until = clock_milliseconds() + 10000ULL;
    while (EMBED_CALL(debug_pane_view.waits, DebugPaneViewCfg, .at = 0u) && (clock_milliseconds() < until))
    {
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 1u);
        (void)EMBED_CALL(debug_pane_view.step, DebugPaneViewCfg, .root = CHECK_ROOT, .now_ms = 1ULL);
    }
}

// the event `event` with `body` of the check's session passed to the pane's sink and read
static void event_read(const char *event, const char *body)
{
    const DebugSink sink = EMBED_CALL(debug_pane_view.sink, DebugPaneViewCfg, .root = CHECK_ROOT);
    sink.emit(&(DebugEventCfg){.context = sink.context,
                               .session = 1ULL,
                               .event = event,
                               .body = body,
                               .size = cellul.len(&(CatenaFinitaCfg){.src = body, .cap = 1ULL << 16u})});
    (void)EMBED_CALL(debug_pane_view.step, DebugPaneViewCfg, .root = CHECK_ROOT, .now_ms = 1ULL);
    pane_settled();
}

// whether any pixel of `rect` in the raster differs from `ground`
static int rect_touched(const Raster *raster, Rect rect, Color ground)
{
    for (int y = rect.y; y < rect.y + rect.height; y += 1)
    {
        for (int x = rect.x; x < rect.x + rect.width; x += 1)
        {
            // the rectangle is inside the raster
            if (raster->pixels[((unsigned int)y * raster->width) + (unsigned int)x] != ground)
            {
                return 1;
            }
        }
    }
    return 0;
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check(EMBED_CALL(window_block_size.init, BlockSizeCfg, .pages = window_block_pages(),
                         .width = CLI_CHECK_MONITOR_WIDTH, .height = CLI_CHECK_MONITOR_HEIGHT),
              "the block is reserved for the monitor");
    char error_text[1024];
    VerbaLinea why = {error_text, EMBED_SIZEOF(error_text), 0ULL};
    if (!EMBED_CALL(window_glyphs.init, GlyphsCfg, .faces = window_glyph_faces(), .err_msg = &why))
    {
        (void)mmgr_line_finish(&why);
        cli_check(0, error_text);
        return cli_on_check();
    }
    const Palette *const palette = EMBED_CALL(palette_scheme.palette, PaletteCfg, .scheme = SCHEME_DARK);
    WindowFrame frame = {0};
    EMBED_CALL(frame_scale.layout, FrameScaleCfg, .frame = &frame, .width = 1440u, .height = 920u, .scale = 100);
    EMBED_CALL(frame_displayed.side, FrameDisplayedCfg, .frame = &frame, .displayed = 1);
    EMBED_CALL(frame_displayed.terminal, FrameDisplayedCfg, .frame = &frame, .height = CHECK_HEIGHT, .away = 0);
    Raster raster;
    cli_check(EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &raster, .width = 1440u, .height = 920u),
              "the raster is taken");
    EMBED_CALL(debug_pane_view.begin, DebugPaneViewCfg, .root = CHECK_ROOT, .requests = &s_requests);

    const GuiPaneTable *const table = gui_debug_pane_table();
    cli_check(EMBED_CALL(gui_pane.table_of, GuiPaneCfg, .tool = "debug") == table, "the Debug tool has the table");
    cli_check(table->foot, "the Debug table is a foot table");
    const Rect region = EMBED_CALL(gui_pane.region, GuiPaneCfg, .table = table, .frame = &frame);
    cli_check((region.y == frame.terminal.y) && (region.height == frame.terminal.height) && (region.height > 0),
              "the Debug pane is in the panel at the work's foot");
    cli_check(table->rows(&(GuiPaneCfg){.table = table}) == 1u, "with no session Frames has its notice alone");

    const GuiPane *const pane = EMBED_CALL(gui_pane_record.state, GuiPaneCfg, .pane_number = 1u);
    EMBED_CALL(gui_pane.init, GuiPaneCfg, .pane_number = 1u);
    const Color ground = 0xFF102030u;
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = (Rect){0, 0, 1440, 920},
               .color = ground);
    EMBED_CALL(gui_pane.draw, GuiPaneCfg, .table = table, .pane_number = 1u, .frame = &frame, .raster = &raster,
               .palette = palette, .title = "Debug", .tree = "");
    cli_check(rect_touched(&raster, frame.terminal, ground), "the Debug pane draws inside the panel");
    cli_check(!rect_touched(&raster, frame.side, ground), "the Debug pane draws nothing in the side");

    // the head: the bar's row, the views' row and the field's row under the panel's title
    const int head_y = frame.terminal.y + GUI_PANE_SIDE_HEAD + GUI_PANE_LINE;
    const int top_menu_y = head_y + (GUI_PANE_CHOICE / 2);
    const int views_y = head_y + GUI_PANE_CHOICE + (GUI_PANE_CHOICE / 2);
    const int field_y = head_y + GUI_PANE_CHOICE + GUI_PANE_CHOICE + (GUI_PANE_BOX / 2);
    const int step_x = frame.terminal.x + TREE_ROW_PAD + (GUI_DEBUG_STEP / 2);
    const int pitch = GUI_DEBUG_STEP + GUI_DEBUG_STEP_GAP;
    cli_check(EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = table, .pane_number = 1u, .frame = &frame, .x = step_x,
                         .y = top_menu_y) == GUI_DEBUG_STEP_FIRST + DEBUG_STEP_CONTINUE,
              "the bar's first box is Continue");
    cli_check(EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = table, .pane_number = 1u, .frame = &frame,
                         .x = step_x + (5 * pitch), .y = top_menu_y) == GUI_DEBUG_STEP_FIRST + DEBUG_STEP_RESTART,
              "the steps backward not displayed take no box, Restart located sixth");
    cli_check(EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = table, .pane_number = 1u, .frame = &frame,
                         .x = frame.terminal.x + GUI_DEBUG_VIEW + (GUI_DEBUG_VIEW / 2),
                         .y = views_y) == GUI_DEBUG_VIEW_FIRST + DEBUG_VIEW_VARIABLES,
              "the second choice is Variables");
    cli_check(EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = table, .pane_number = 1u, .frame = &frame,
                         .x = frame.terminal.x + 40, .y = field_y) == 0u,
              "Frames has no field to press");

    event_read("stopped", "{\"reason\":\"breakpoint\",\"threadId\":7}");
    cli_check(table->rows(&(GuiPaneCfg){.table = table}) == 2u, "a stop lists the stopped thread's two frames");
    GuiPaneOpen open = {EMBED_NULL, {0ULL, 0ULL}, 0};
    cli_check(
        EMBED_CALL(gui_pane.press, GuiPaneCfg, .table = table, .row = 0u, .root = CHECK_ROOT, .open_out = &open) &&
            cellul.eq(&(CatenaFinitaCfg){.src = open.path, .other = "src/prog.py", .cap = 64ULL}) && open.placed &&
            (open.place.line == 11ULL),
        "a frame in the tree opens its file at its line");
    cli_check(!EMBED_CALL(gui_pane.press, GuiPaneCfg, .table = table, .row = 1u, .root = CHECK_ROOT, .open_out = &open),
              "a frame outside the tree opens nothing");
    EMBED_CALL(gui_pane.draw, GuiPaneCfg, .table = table, .pane_number = 1u, .frame = &frame, .raster = &raster,
               .palette = palette, .title = "Debug", .tree = "");
    cli_check(EMBED_CALL(gui_pane.press, GuiPaneCfg, .table = table, .row = 0u, .root = CHECK_ROOT, .open_out = &open),
              "the first frame chosen again");

    EMBED_CALL(gui_pane.action, GuiPaneCfg, .table = table, .pane_number = 1u,
               .which = GUI_DEBUG_VIEW_FIRST + DEBUG_VIEW_VARIABLES, .root = CHECK_ROOT);
    cli_check(EMBED_CALL(debug_pane_view.view, DebugPaneViewCfg, .at = 0u) == DEBUG_VIEW_VARIABLES,
              "the choice shows Variables");
    pane_settled();
    cli_check(table->rows(&(GuiPaneCfg){.table = table}) == 2u, "Variables lists the open scope and its variable");
    const Rect items =
        EMBED_CALL(gui_pane.row_rect, GuiPaneCfg, .table = table, .frame = &frame, .pane_number = 1u, .row = 1u);
    (void)EMBED_CALL(gui_pane.press, GuiPaneCfg, .table = table, .frame = &frame, .pane_number = 1u, .row = 1u,
                     .x = items.x + items.width - 20, .root = CHECK_ROOT, .open_out = &open);
    cli_check(table->rows(&(GuiPaneCfg){.table = table}) == 2u, "a press beside a variable's arrow opens nothing");
    (void)EMBED_CALL(gui_pane.press, GuiPaneCfg, .table = table, .frame = &frame, .pane_number = 1u, .row = 1u,
                     .x = items.x + TREE_ROW_PAD + TREE_ROW_STEP + 4, .root = CHECK_ROOT, .open_out = &open);
    pane_settled();
    cli_check(table->rows(&(GuiPaneCfg){.table = table}) == 4u, "a press on a variable's arrow opens its children");

    cli_check(EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = table, .pane_number = 1u, .frame = &frame,
                         .x = frame.terminal.x + 40, .y = field_y) == GUI_DEBUG_FIELD,
              "Variables has its field to press");
    EMBED_CALL(gui_pane.action, GuiPaneCfg, .table = table, .pane_number = 1u, .which = GUI_DEBUG_FIELD,
               .root = CHECK_ROOT);
    cli_check(pane->keys, "a press on the field takes the keys");
    cli_check(
        EMBED_CALL(gui_pane.text, GuiPaneCfg, .table = table, .pane_number = 1u, .text = "count", .length = 5ULL) &&
            EMBED_CALL(gui_pane.key, GuiPaneCfg, .table = table, .pane_number = 1u, .name = "Enter",
                       .root = CHECK_ROOT),
        "text typed and Enter go to the field");
    pane_settled();
    cli_check(table->rows(&(GuiPaneCfg){.table = table}) == 5u, "the watch entered is over the scopes");
    EMBED_CALL(gui_pane.draw, GuiPaneCfg, .table = table, .pane_number = 1u, .frame = &frame, .raster = &raster,
               .palette = palette, .title = "Debug", .tree = "");
    cli_check(EMBED_CALL(gui_pane.key, GuiPaneCfg, .table = table, .pane_number = 1u, .name = "Escape") && !pane->keys,
              "Escape lets the keys go");

    EMBED_CALL(gui_pane.action, GuiPaneCfg, .table = table, .pane_number = 1u,
               .which = GUI_DEBUG_STEP_FIRST + DEBUG_STEP_OVER, .root = CHECK_ROOT, .command_run = command_ran);
    pane_settled();
    cli_check(cellul.eq(&(CatenaFinitaCfg){.src = s_how, .other = "next", .cap = 32ULL}),
              "Step Over pressed reaches the adapter as next");

    EMBED_CALL(gui_pane.action, GuiPaneCfg, .table = table, .pane_number = 1u,
               .which = GUI_DEBUG_VIEW_FIRST + DEBUG_VIEW_CONSOLE, .root = CHECK_ROOT);
    char lines[2048];
    VerbaLinea body = {lines, EMBED_SIZEOF(lines), 0ULL};
    mmgr_line_put(&body, "{\"category\":\"stderr\",\"output\":\"");
    for (unsigned int at = 0u; at < 40u; at += 1u)
    {
        mmgr_line_put(&body, "line ");
        mmgr_line_decimal(&body, at, 1u);
        mmgr_line_put(&body, "\\n");
    }
    mmgr_line_put(&body, "\"}");
    (void)mmgr_line_finish(&body);
    event_read("output", lines);
    cli_check(table->rows(&(GuiPaneCfg){.table = table}) == 40u, "the console lists each line of the output");
    EMBED_CALL(gui_pane.draw, GuiPaneCfg, .table = table, .pane_number = 1u, .frame = &frame, .raster = &raster,
               .palette = palette, .title = "Debug", .tree = "");
    cli_check(EMBED_CALL(gui_pane.wheel, GuiPaneCfg, .table = table, .pane_number = 1u, .frame = &frame, .rows = 3) &&
                  (pane->scroll == 3u),
              "the wheel scrolls the console's lines");

    raster.pixels = EMBED_NULL;
    raster.width = 0u;
    raster.height = 0u;
    EMBED_CALL(window_glyphs.free, GlyphsCfg);
    EMBED_CALL(window_block_size.free, BlockSizeCfg);
    return cli_on_check();
}
