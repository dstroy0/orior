// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pane.h: a tool's pane, drawn and driven the same for every tool from one table a tool (pane.c). A side tool's pane is
// in the side. A footer tool whose table is a `foot` table has its pane in the panel at the work's foot. Each pane
// fades with the part it is in.
//
// The pane carries the group's title at its head. Under it, the tool's table supplies the pane's head, and what is
// under the head before the rows. It also supplies the rows as the CLI lists them, a row's height, how a row draws, and
// the current row. It also supplies what a press on a row opens, and what a press on the head does. Last, it supplies
// the read of its data as the events that change it come.
//
// The pane's own state is the row that the pointer is on, and the head's action that it is on. Also the rows scrolled
// off the top, with one state a tool
#ifndef GUI_WINDOW_PANE_H
#define GUI_WINDOW_PANE_H
#include "../../../includes/editor/document.h"
#include "../../../includes/window/frame.h"
#include "../../../includes/window/glyphs.h"
#include "../../../includes/window/icons.h"
#include "../../../includes/window/palette.h"
#include "../../../includes/window/side_menu.h"
#include "embed_dispatch_layout.h"

typedef struct GuiPaneCfg GuiPaneCfg;
typedef struct GuiPaneTable GuiPaneTable;
typedef struct GuiPanePartCfg GuiPanePartCfg;
typedef struct GuiPaneFieldCfg GuiPaneFieldCfg;

// no row, and the max tools that the side has a pane for. Also the sizes in the page's pixels: the side's head with the
// group's title, the line under it, the pane's head, and a row. Also a row's padding at the left, a guide's width, and
// the arrow's side. Also the text sizes of the group title, the pane head and a row
#define GUI_PANE_NONE (-1)
#define GUI_PANE_TOOLS SIDE_MENU_TOOLS_MAX
#define GUI_PANE_SIDE_HEAD 30
#define GUI_PANE_LINE 1
#define GUI_PANE_HEAD 22
#define GUI_PANE_ROW 22
#define GUI_PANE_PAD_LEFT 8
#define GUI_PANE_GUIDE 12
#define GUI_PANE_ARROW 5
#define GUI_PANE_SIDE_HEAD_SIZE 12u
#define GUI_PANE_HEAD_SIZE 12u
#define GUI_PANE_ROW_SIZE 13u
// a count pill's padding each side of its number, and the gap above and below it in its row. Then its number's text
// size
#define GUI_PANE_COUNT_PAD 6
#define GUI_PANE_COUNT_GAP 4
#define GUI_PANE_COUNT_SIZE 11u

// the sizes in the page's pixels of what a table's head shows under the pane's head. That is a field's row, the field's
// padding inside its row, and its text's padding inside its border. Also its corners' radius, the caret's width, a
// choice's row, and the text sizes of the field and of a choice
#define GUI_PANE_BOX 30
#define GUI_PANE_BOX_PAD 4
#define GUI_PANE_FIELD_PAD 8
#define GUI_PANE_RADIUS 5
#define GUI_PANE_CARET 2
#define GUI_PANE_CHOICE 24
#define GUI_PANE_FIELD_SIZE 12u
#define GUI_PANE_CHOICE_SIZE 12u

// the events a table reads its data on: its pane displayed, the view displayed or edited, and a file saved
#define GUI_PANE_DISPLAYED 1u
#define GUI_PANE_VIEW 2u
#define GUI_PANE_SAVED 3u

// the row number of the pane itself, off its rows, whose menu is the pane's own
#define GUI_PANE_OFF_ROWS 0xFFFFFFFFu

// The pane records, static state of pane.c. A pane number from 1 to GUI_PANE_RECORDS picks one, and 0 is no pane. A
// side tool's number is its place among the tools plus 1. The Definitions pane's number is GUI_PANE_DEFINITIONS
#define GUI_PANE_RECORDS (GUI_PANE_TOOLS + 1u)
#define GUI_PANE_DEFINITIONS GUI_PANE_RECORDS

// A pane: the row that the pointer is on, GUI_PANE_NONE for none, and the head's action that it is on, 0 for none. Also
// how many rows a scroll moved off the pane's top. Also whether the pane's head has the keys, as it does from a press
// on its field until a press elsewhere or Escape
typedef struct
{
    int pointed;
    unsigned int action;
    unsigned int scroll;
    int keys;
} GuiPane;

// What a row pressed opens: the file's path in the tree, and the place in it where `placed`. A file that git holds in
// conflict is `conflicted`, and it opens in the merge's view in place of a tab
typedef struct
{
    const char *path;
    Position place;
    int placed;
    int conflicted;
} GuiPaneOpen;

// A pane's table, the one of the tool `tool`. It is in the panel at the work's foot where `foot`, in the definitions'
// column at the right where `right`, and else in the side. It holds the pane head's title, NULL where the table draws
// no pane head of its own, and how many rows the CLI lists. Also a row's height in the page's pixels, GUI_PANE_ROW
// where NULL.
//
// Then the page pixels under the head before the rows, none where NULL. The call `head_draw` draws them in `rect`, cut
// to `clip`. The call `head_hit` gives the action at x, y in them, 0 for none, and `action` runs it as `which` for the
// tree at `root`.
//
// Then the row `row` drawn in `rect` cut to `clip`, and the current row for `cursor_line`, GUI_PANE_NONE where none or
// NULL. Also the row `row` pressed, 1 with what it opens into `open_out`. Also the data read anew on `event` for the
// tree at `root` and the view `key` at `path`.
//
// While the pane has the keys, `length` bytes of `text` typed and the key `name` pressed, each 1 where taken. Each is
// NULL where the table takes none. Then the menu of the row `row`, or of the pane itself where `row` is
// GUI_PANE_OFF_ROWS, built as the menus' own rows. That is 1 where it has any, NULL where the table has no menu.
//
// An action that runs the tree's code saves every view first through `save_all` with `context`. An action that takes
// the keys sets them on the pane `pane_number`. An action that runs a command of the menus runs it through
// `command_run` with `context`, with its `count` `words`, and that call gives 1 where the command ran
struct GuiPaneTable
{
    const char *tool;
    int foot;
    const char *(*title)(const GuiPaneCfg *args);
    unsigned int (*rows)(const GuiPaneCfg *args);
    int (*row_height)(const GuiPaneCfg *args);
    int (*head)(const GuiPaneCfg *args);
    void (*head_draw)(const GuiPaneCfg *args);
    unsigned int (*head_hit)(const GuiPaneCfg *args);
    void (*action)(const GuiPaneCfg *args);
    void (*row_draw)(const GuiPaneCfg *args);
    int (*current)(const GuiPaneCfg *args);
    int (*press)(const GuiPaneCfg *args);
    void (*read)(const GuiPaneCfg *args);
    int (*text)(const GuiPaneCfg *args);
    int (*key)(const GuiPaneCfg *args);
    int (*menu)(const GuiPaneCfg *args);
    const char *(*row_text)(const GuiPaneCfg *args);
    unsigned int (*action_named)(const GuiPaneCfg *args);
    // 1 where the group title's row shows the dot of the remote link after the title (dots.h)
    int remote_dot;
    int right;
};

// the side_menu `side_menu_read` gives each pane its part, as its tool docks. It lasts as long as the panes. With none,
// a foot table's pane is in the panel and every other pane is in the side
void gui_pane_side_menu_set(const GuiPaneCfg *args);
// the pane `pane_number` points at no row and no action, scrolled to its top
void gui_pane_init(const GuiPaneCfg *args);
// the pane `pane_number`, to read. NULL for no pane
const GuiPane *gui_pane_state(const GuiPaneCfg *args);
// the pane `pane_number` has the keys where `keys_on`. No pane changes for number 0
void gui_pane_keys_set(const GuiPaneCfg *args);
// the pane `pane_number` scrolled `scroll_rows` rows off its top. No pane changes for number 0
void gui_pane_scroll_set(const GuiPaneCfg *args);
// the pane `pane_number` points at the row `pointed_row`. No pane changes for number 0
void gui_pane_pointed_set(const GuiPaneCfg *args);
// the pane `pane_number` points at the head's action `which`. No pane changes for number 0
void gui_pane_action_set(const GuiPaneCfg *args);
// the table of the tool `tool`, NULL where the tool has no pane
const GuiPaneTable *gui_pane_table_of(const GuiPaneCfg *args);
// the rectangle the table's pane is in: the frame's side, or its terminal panel for a foot table
Rect gui_pane_region(const GuiPaneCfg *args);
// the top of the table's rows in its region, under the group's title, the pane's head, and what the table shows under
// it
int gui_pane_rows_top(const GuiPaneCfg *args);
// the height of the row `row` in pixels
int gui_pane_row_height(const GuiPaneCfg *args);
// the rectangle of the row `row` at the scroll of the pane `pane_number`
Rect gui_pane_row_rect(const GuiPaneCfg *args);
// the row at x, y: 1 with its number into `row_pointer`, else 0
int gui_pane_hit(const GuiPaneCfg *args);
// the head's action at x, y, 0 for none
unsigned int gui_pane_head_hit(const GuiPaneCfg *args);
// Return the text of the row `row` and put its byte count into `length_out`. Return NULL if the table names no rows.
// Return the head action with the label `name`, or 0 if the table has none. Return the rectangle of the action
// `which` in the head. The rectangle is empty if the head has no pixel of it.
const char *gui_pane_row_text(const GuiPaneCfg *args);
unsigned int gui_pane_action_named(const GuiPaneCfg *args);
Rect gui_pane_action_rect(const GuiPaneCfg *args);
// the pointer moved to x, y: the row and the action it is on marked: 1 where either changed
int gui_pane_move(const GuiPaneCfg *args);
// the wheel turned `rows` rows, down where positive: the rows scrolled, no further than the last fills the pane: 1
// where the scroll changed
int gui_pane_wheel(const GuiPaneCfg *args);
// the side drawn: its edge, and `title`, the group's, at its head. Where `table` is not NULL, also its pane. That is
// the line, the pane's head with the arrow open and the table's title, and what the table shows under it. Then the rows
// on the editor's ground inside the work's inside. The pointed row is on the line's ground, and the current row on the
// idle selection's
void gui_pane_draw(const GuiPaneCfg *args);
// a guide down each of `depth` levels from the row `rect`'s left padding, cut to `clip`: the x past them
int gui_pane_guides(const GuiPaneCfg *args);
// an arrow `side` pixels across at x, y, down where `open` and right where not, drawn whole inside `clip` or not at
// all, in `color`
void gui_pane_arrow_draw(const GuiPaneCfg *args);
// the row `row` pressed: 1 with what it opens into `open_out`
int gui_pane_press(const GuiPaneCfg *args);
// the head's action `which` run for the tree at `root`
void gui_pane_action(const GuiPaneCfg *args);
// the table's data read anew on `event`
void gui_pane_read(const GuiPaneCfg *args);
// the `length` bytes of `text` typed while the pane `pane_number` has the keys: 1 where the table took them
int gui_pane_text(const GuiPaneCfg *args);
// the key `name` pressed while the pane `pane_number` has the keys: 1 where the table took it
int gui_pane_key(const GuiPaneCfg *args);
// the menu of the row `row`, built as the menus' own rows: 1 where it has any
int gui_pane_menu(const GuiPaneCfg *args);
struct GuiPaneCfg
{
    unsigned int pane_number;
    int keys_on;
    unsigned int scroll_rows;
    int pointed_row;
    unsigned int pointed_action;
    const GuiPaneTable *table;
    const WindowFrame *frame;
    const char *tool;
    unsigned int row;
    int rows;
    int x;
    int y;
    unsigned int *row_pointer;
    Raster *raster;
    const Palette *palette;
    const char *title;
    const char *tree;
    Rect rect;
    Rect clip;
    unsigned int depth;
    int side;
    int open;
    Color color;
    unsigned long long cursor_line;
    unsigned int which;
    GuiPaneOpen *open_out;
    unsigned long long *length_out;
    const char *root;
    const char *key;
    const char *path;
    unsigned int event;
    void (*save_all)(void *context);
    void (*file_reread)(void *context, const char *path);
    int (*command_run)(void *context, const char *name, const char *const *words, unsigned int count);
    void *context;
    const char *text;
    unsigned long long length;
    const char *name;
    const SideMenu *side_menu_read;
};

// the `x` pixels of the page at the pane's frame's scale
int gui_pane_part_scaled(const GuiPanePartCfg *args);
// the width of `length` bytes of `text` in `face` at `size` page pixels
float gui_pane_part_text_width(const GuiPanePartCfg *args);
// the text drawn from `x_f32`, in `color` faded with the part that the pane is in: the x after it. Where `clipped`, its
// baseline centers in `clip`, cut to `clip` inside the pane's clip. Else it centers in the pane's row, cut to the
// pane's clip
float gui_pane_part_text_draw(const GuiPanePartCfg *args);
// the share of its colors that the part the pane is in reached, which FRAME_FADED takes
int gui_pane_part_share(const GuiPanePartCfg *args);
// The number `count` in a pill at the right end of the row `clip`, `x` page pixels in from its right, its ground in
// `color`. A file's row in a pane that groups lines under files shows how many it holds this way. The pill's left,
// where the row's text stops
int gui_pane_part_count_draw(const GuiPanePartCfg *args);
struct GuiPanePartCfg
{
    const GuiPaneCfg *pane;
    int x;
    unsigned int face;
    unsigned int size;
    float x_f32;
    const char *text;
    unsigned long long length;
    Color color;
    Rect clip;
    int clipped;
    unsigned long long count;
};

typedef struct
{
    int (*scaled)(const GuiPanePartCfg *args);
    float (*text_width)(const GuiPanePartCfg *args);
    float (*text_draw)(const GuiPanePartCfg *args);
    int (*share)(const GuiPanePartCfg *args);
    int (*count_draw)(const GuiPanePartCfg *args);
} GuiPanePartNs;
EMBED_TABLE_LAYOUT(GuiPanePartNs, scaled, text_width, text_draw, share, count_draw);
EMBED_TABLE_STORAGE GuiPanePartNs gui_pane_part EMBED_UNUSED = {
    .scaled = gui_pane_part_scaled,
    .text_width = gui_pane_part_text_width,
    .text_draw = gui_pane_part_text_draw,
    .share = gui_pane_part_share,
    .count_draw = gui_pane_part_count_draw,
};

// what a table shows in its head: a box `rect` with its corners rounded by `radius` page pixels, drawn in `color`. Its
// inside, one page pixel in from its border, is in `inside`, and the code cuts each to the pane's clip
void gui_pane_box_draw(const GuiPaneFieldCfg *args);
// a button `rect` drawn as a pane of glass, its corners rounded by `radius` in the page's pixels. The tint `inside` is
// its tint, or the glass's pane tint where the caller gives none. The color `color` is its lip, one page pixel wide.
// The code cuts each to the pane's clip and fades it as the pane is
void gui_pane_button_draw(const GuiPaneFieldCfg *args);
// the rectangle of a field in the field's row at `y`, inside the row's padding
Rect gui_pane_field_rect(const GuiPaneFieldCfg *args);
// the field `rect` drawn on the editor's ground, inside a border in signal while it has the `keys`. It shows `length`
// bytes of `text`, or a quieter `placeholder` while the text is empty, with the text cut before `right`. The caret goes
// after the text while the field has the keys
void gui_pane_field_draw(const GuiPaneFieldCfg *args);
// the choice drawn in its row `rect`: a box on the line's ground, or on the hover's where `pointed`, with `length`
// bytes of `text`
void gui_pane_choice_draw(const GuiPaneFieldCfg *args);
struct GuiPaneFieldCfg
{
    const GuiPaneCfg *pane;
    int y;
    Rect rect;
    int radius;
    Color color;
    Color inside;
    int right;
    const char *text;
    unsigned long long length;
    const char *placeholder;
    int keys;
    int pointed;
};

typedef struct
{
    void (*box_draw)(const GuiPaneFieldCfg *args);
    void (*button_draw)(const GuiPaneFieldCfg *args);
    Rect (*field_rect)(const GuiPaneFieldCfg *args);
    void (*field_draw)(const GuiPaneFieldCfg *args);
    void (*choice_draw)(const GuiPaneFieldCfg *args);
} GuiPaneFieldNs;
EMBED_TABLE_LAYOUT(GuiPaneFieldNs, box_draw, button_draw, field_rect, field_draw, choice_draw);
EMBED_TABLE_STORAGE GuiPaneFieldNs gui_pane_field EMBED_UNUSED = {
    .box_draw = gui_pane_box_draw,
    .button_draw = gui_pane_button_draw,
    .field_rect = gui_pane_field_rect,
    .field_draw = gui_pane_field_draw,
    .choice_draw = gui_pane_choice_draw,
};

typedef struct
{
    void (*init)(const GuiPaneCfg *args);
    const GuiPaneTable *(*table_of)(const GuiPaneCfg *args);
    int (*rows_top)(const GuiPaneCfg *args);
    int (*row_height)(const GuiPaneCfg *args);
    Rect (*row_rect)(const GuiPaneCfg *args);
    int (*hit)(const GuiPaneCfg *args);
    unsigned int (*head_hit)(const GuiPaneCfg *args);
    const char *(*row_text)(const GuiPaneCfg *args);
    unsigned int (*action_named)(const GuiPaneCfg *args);
    Rect (*action_rect)(const GuiPaneCfg *args);
    int (*move)(const GuiPaneCfg *args);
    int (*wheel)(const GuiPaneCfg *args);
    void (*draw)(const GuiPaneCfg *args);
    int (*guides)(const GuiPaneCfg *args);
    void (*arrow_draw)(const GuiPaneCfg *args);
    int (*press)(const GuiPaneCfg *args);
    void (*action)(const GuiPaneCfg *args);
    void (*read)(const GuiPaneCfg *args);
    int (*text)(const GuiPaneCfg *args);
    int (*key)(const GuiPaneCfg *args);
    int (*menu)(const GuiPaneCfg *args);
    Rect (*region)(const GuiPaneCfg *args);
    void (*side_menu_set)(const GuiPaneCfg *args);
} GuiPaneNs;
EMBED_TABLE_LAYOUT(GuiPaneNs, init, table_of, rows_top, row_height, row_rect, hit, head_hit, row_text, action_named,
                   action_rect, move, wheel, draw, guides, arrow_draw, press, action, read, text, key, menu, region,
                   side_menu_set);
EMBED_TABLE_STORAGE GuiPaneNs gui_pane EMBED_UNUSED = {
    .init = gui_pane_init,
    .table_of = gui_pane_table_of,
    .rows_top = gui_pane_rows_top,
    .row_height = gui_pane_row_height,
    .row_rect = gui_pane_row_rect,
    .hit = gui_pane_hit,
    .head_hit = gui_pane_head_hit,
    .row_text = gui_pane_row_text,
    .action_named = gui_pane_action_named,
    .action_rect = gui_pane_action_rect,
    .move = gui_pane_move,
    .wheel = gui_pane_wheel,
    .draw = gui_pane_draw,
    .guides = gui_pane_guides,
    .arrow_draw = gui_pane_arrow_draw,
    .press = gui_pane_press,
    .action = gui_pane_action,
    .read = gui_pane_read,
    .text = gui_pane_text,
    .key = gui_pane_key,
    .menu = gui_pane_menu,
    .region = gui_pane_region,
    .side_menu_set = gui_pane_side_menu_set,
};

typedef struct
{
    const GuiPane *(*state)(const GuiPaneCfg *args);
    void (*keys_set)(const GuiPaneCfg *args);
    void (*scroll_set)(const GuiPaneCfg *args);
    void (*pointed_set)(const GuiPaneCfg *args);
    void (*action_set)(const GuiPaneCfg *args);
} GuiPaneRecordNs;
EMBED_TABLE_LAYOUT(GuiPaneRecordNs, state, keys_set, scroll_set, pointed_set, action_set);
EMBED_TABLE_STORAGE GuiPaneRecordNs gui_pane_record EMBED_UNUSED = {
    .state = gui_pane_state,
    .keys_set = gui_pane_keys_set,
    .scroll_set = gui_pane_scroll_set,
    .pointed_set = gui_pane_pointed_set,
    .action_set = gui_pane_action_set,
};

#endif
