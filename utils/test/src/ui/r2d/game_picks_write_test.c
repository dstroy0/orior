// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_picks_write_test.c: the commands of the game editor on a selection of more than one instance. The eye, the hand
// and the isolation go to each selected row. Delete, Cut, Copy, Duplicate and Clear Parent write the lines of each top.
// The places among the siblings and a drag in the Hierarchy do that too. A top is a selected instance with no selected
// instance over it.
//
// Each write is one step of the undo. The selection goes with its instances, and a copy is the selection after it
#include "game_picks_check.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the room for the text of the game with the copies of the check
#define WRITE_TEXT 4096u

// the places of the instances that a copy adds, past those of the game
#define ADDED INSTANCES

// the text of a view copied into the text of the context, cut at its room
static void text_copied(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the text of the check
    char *const out = (char *)args->context;
    // a length below WRITE_TEXT is inside a size
    const size_t bytes = (args->length < (WRITE_TEXT - 1ULL)) ? (size_t)args->length : (WRITE_TEXT - 1u);
    memor.cpy(&(MemoriaCfg){.dst = out, .src = args->text, .bytes = bytes});
    out[bytes] = '\0';
}

// 1 where the whole text of the view is `text`
static int view_is(const char *text)
{
    char now[WRITE_TEXT] = {0};
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = s_check.key, .each = text_copied, .context = now);
    return cellul.eq(&(CatenaFinitaCfg){.src = now, .other = text, .cap = sizeof(now)}) != 0;
}

// The selected instances as bits, those that a copy added among them
static unsigned int wide_read(void)
{
    unsigned int bits = 0u;
    for (unsigned int at = 0u; at < (2u * INSTANCES); at += 1u)
    {
        bits |= (r2d_game_picks.has(&(R2dGamePicksCfg){.index = at}) ? 1u : 0u) << at;
    }
    return bits;
}

// 1 where the selection has the instances `bits`, those of a copy among them, and `active` is the active one
static int wide_are(unsigned int bits, unsigned int active)
{
    return (wide_read() == bits) && (selected_read() == active);
}

// the instances `bits` selected, with `active` as the active one of them
static void picked(unsigned int bits, unsigned int active)
{
    unsigned int mods = 0u;
    for (unsigned int at = 0u; at < INSTANCES; at += 1u)
    {
        if (((bits & BIT(at)) != 0u) && (at != active))
        {
            row_pressed(ROW_OF(at), mods);
            mods = MOD_CONTROL;
        }
    }
    row_pressed(ROW_OF(active), mods);
    cli_check(picks_are(bits, active), "the presses select the instances");
}

// the command `name` run, and the step that reads its text. 1 where it wrote
static int ran(const char *name)
{
    return (EMBED_CALL(r2d_game_selection.created, R2dGameEditorCfg, .name = name) == R2D_GAME_EDITOR_WRITTEN) &&
           editor_stepped();
}

// one undo gives the game of the check back
static void undo_checked(void)
{
    undone();
    cli_check(view_is(s_game), "one undo takes the whole write back");
}

// the hidden rows as bits, one for each row on show
static unsigned int hidden_read(void)
{
    unsigned int bits = 0u;
    R2dGameTreeRow row;
    for (unsigned int at = 0u; EMBED_CALL(r2d_game_tree.row, R2dGameTreeCfg, .at = at, .row_out = &row) != 0; at += 1u)
    {
        bits |= row.hidden << at;
    }
    return bits;
}

// the rows with a hand that is off as bits, one for each row on show
static unsigned int off_read(void)
{
    unsigned int bits = 0u;
    R2dGameTreeRow row;
    for (unsigned int at = 0u; EMBED_CALL(r2d_game_tree.row, R2dGameTreeCfg, .at = at, .row_out = &row) != 0; at += 1u)
    {
        bits |= row.off << at;
    }
    return bits;
}

// the key `name` to the editor
static void keyed(const char *name)
{
    cli_check(EMBED_CALL(r2d_game_editor.keyed, R2dGameEditorCfg, .key = s_check.key, .name = name) ==
                  R2D_GAME_EDITOR_TAKEN,
              name);
}

// the eyes, the hands and the isolation of each selected row
static void states_checked(void)
{
    static const unsigned int family = BIT(ROW_OF(TWO)) | BIT(ROW_OF(LEFT)) | BIT(ROW_OF(RIGHT));
    static const unsigned int every = BIT(PICKS_ROWS) - 1u;
    picked(BIT(ONE) | BIT(TWO), ONE);
    keyed("H");
    cli_check(hidden_read() == (BIT(ROW_OF(ONE)) | family), "the key H hides each selected row and the rows below it");
    EMBED_CALL(r2d_scene_visibility.eyed, R2dGameEditorCfg, .index = ROW_OF(ONE), .every = 1);
    cli_check(hidden_read() == family, "a press on an eye goes to its row alone");
    keyed("H");
    cli_check(hidden_read() == (BIT(ROW_OF(ONE)) | family), "the active row gives the new state to each other one");
    keyed("H");
    cli_check(hidden_read() == 0u, "the key H shows each of them again");
    keyed("L");
    cli_check(off_read() == (BIT(ROW_OF(ONE)) | family), "the key L locks each selected row and the rows below it");
    keyed("L");
    cli_check(off_read() == 0u, "and it takes each lock back");
    picked(BIT(TWO) | BIT(LEFT), TWO);
    keyed("H");
    cli_check(hidden_read() == family, "a selected child leaves the rows after it below its parent");
    keyed("H");
    cli_check(hidden_read() == 0u, "and the key H shows them again");
    picked(BIT(ONE) | BIT(LEFT), LEFT);
    keyed("Shift+H");
    cli_check(hidden_read() == (every & ~(BIT(ROW_OF(ONE)) | BIT(ROW_OF(LEFT)))),
              "an isolation leaves each selected row on show");
    keyed("Shift+H");
    cli_check(hidden_read() == 0u, "the end of the isolation shows each row");
    row_pressed(ROW_SUN, 0u);
    keyed("H");
    cli_check(hidden_read() == BIT(ROW_SUN), "a selected light goes alone");
    keyed("H");
}

// Delete takes the lines of the tops, with those below them
static void deleted_checked(void)
{
    picked(BIT(ONE) | BIT(LEFT) | BIT(THREE), LEFT);
    cli_check(ran("delete") && view_is(PICKS_HEAD LINE_TWO LINE_RIGHT LINE_LAMP),
              "Delete takes the line of each selected instance");
    cli_check((wide_read() == 0u) && (lit_at() == ROW_ROOM), "the room is the selection after it");
    undo_checked();
    picked(BIT(TWO) | BIT(LEFT), LEFT);
    cli_check(ran("delete") && view_is(PICKS_HEAD LINE_ONE LINE_THREE LINE_LAMP),
              "a selected child goes once, with its parent");
    undo_checked();
    picked(BIT(INSTANCES) - 1u, LAMP);
    cli_check(ran("delete") && view_is(PICKS_HEAD), "Delete takes each instance of the game");
    undo_checked();
}

// Copy, Cut, Paste and Duplicate of the tops
static void copied_checked(void)
{
    picked(BIT(ONE) | BIT(TWO) | BIT(LEFT), ONE);
    cli_check((EMBED_CALL(r2d_game_camera.commanded, R2dGameEditorCfg, .name = "copy") == 1) && view_is(s_game),
              "Copy writes no text");
    cli_check(ran("paste") && view_is(PICKS_HEAD PICKS_LINES "instance crate 8 12 name one_1\n"
                                                             "instance crate 24 12 name two_1\n"
                                                             "instance crate 2 0 name left_1 parent two_1\n"
                                                             "instance crate 4 0 name right_1 parent two_1\n"),
              "Paste puts each top at the level of the active one, with its children");
    cli_check(wide_are(BIT(ADDED) | BIT(ADDED + 1u), ADDED), "the tops of the copy are the selection");
    undo_checked();
    picked(BIT(ONE) | BIT(LEFT), ONE);
    cli_check(ran("duplicate") && view_is(PICKS_HEAD PICKS_LINES "instance crate 8 12 name one_1\n"
                                                                 "instance crate 2 0 name left_1 parent two\n"),
              "a duplicate stays below the parent of its own instance");
    cli_check(wide_are(BIT(ADDED) | BIT(ADDED + 1u), ADDED), "the duplicates are the selection");
    undo_checked();
    picked(BIT(LEFT) | BIT(THREE), THREE);
    cli_check(ran("cut") && view_is(PICKS_HEAD LINE_ONE LINE_TWO LINE_RIGHT LINE_LAMP),
              "Cut takes the line of each selected instance");
    row_pressed(ROW_OF(ONE), 0u);
    cli_check(ran("paste-as-child-world") && view_is(PICKS_HEAD LINE_ONE LINE_TWO LINE_RIGHT LINE_LAMP
                                                     "instance crate 18 0 name left parent one\n"
                                                     "instance crate 8 -8 name three parent one\n"),
              "Paste as Child keeps each of them where it was in the room");
    cli_check(wide_are(BIT(4u) | BIT(5u), 4u), "the children of the paste are the selection");
    undone();
    row_pressed(ROW_OF(ONE), 0u);
    cli_check(ran("paste-as-child-local") && view_is(PICKS_HEAD LINE_ONE LINE_TWO LINE_RIGHT LINE_LAMP
                                                     "instance crate 2 0 name left parent one\n"
                                                     "instance crate 16 4 name three parent one\n"),
              "and with the local place each of them keeps the values of its line");
    undone();
    undo_checked();
}

// Clear Parent and the places among the siblings
static void placed_checked(void)
{
    picked(BIT(ONE) | BIT(LEFT) | BIT(RIGHT), LEFT);
    cli_check(!EMBED_CALL(r2d_game_selection.barred, R2dGameEditorCfg, .name = "clear-parent"),
              "Clear Parent has a use where one selected instance has a parent");
    cli_check(ran("clear-parent") &&
                  view_is(PICKS_HEAD LINE_ONE LINE_TWO LINE_THREE LINE_LAMP "instance crate 26 12 name left\n"
                                                                            "instance crate 28 12 name right\n"),
              "Clear Parent takes each child out, and an instance with no parent stays in its place");
    cli_check(wide_are(BIT(ONE) | BIT(4u) | BIT(5u), 4u), "the selection goes with its instances");
    undo_checked();
    row_pressed(ROW_OF(THREE), 0u);
    row_pressed(ROW_OF(ONE), MOD_CONTROL);
    cli_check(EMBED_CALL(r2d_game_selection.barred, R2dGameEditorCfg, .name = "clear-parent") &&
                  EMBED_CALL(r2d_game_selection.barred, R2dGameEditorCfg, .name = "set-as-last-sibling"),
              "with no parent of a selected instance, those commands have no use");
#define LINE_THIRD "instance crate 16 4 name three parent one\n"
#define LINE_GLOW "instance lamp 16 20 name lamp parent one\n"
    lines_replaced(LINE_FIRST + 4u, LINE_FIRST + 6u, LINE_THIRD LINE_GLOW);
    (void)EMBED_CALL(r2d_game_selection.chosen, R2dGameEditorCfg, .index = ROW_ROOM);
    (void)EMBED_CALL(r2d_game_selection.chosen, R2dGameEditorCfg, .index = 3u);
    (void)EMBED_CALL(r2d_game_selection.chosen, R2dGameEditorCfg, .index = 7u, .how = R2D_GAME_PICK_TURNED);
    cli_check(wide_are(BIT(LEFT) | BIT(THREE), LEFT), "one child of each parent is selected");
    cli_check(ran("set-as-last-sibling") &&
                  view_is(PICKS_HEAD LINE_ONE LINE_TWO LINE_RIGHT LINE_LEFT LINE_GLOW LINE_THIRD),
              "each of them goes after its own siblings");
    cli_check(wide_are(BIT(3u) | BIT(5u), 3u), "and the selection goes with them");
    cli_check(ran("set-as-first-sibling") &&
                  view_is(PICKS_HEAD LINE_ONE LINE_TWO LINE_LEFT LINE_RIGHT LINE_THIRD LINE_GLOW),
              "each of them goes before its own siblings");
    cli_check(!ran("set-as-first-sibling"), "a second time writes nothing");
    (void)EMBED_CALL(r2d_game_selection.chosen, R2dGameEditorCfg, .index = 8u, .how = R2D_GAME_PICK_TURNED);
    cli_check(wide_are(BIT(LEFT) | BIT(RIGHT) | BIT(THREE), RIGHT), "each child of the second parent is selected");
    cli_check(ran("set-as-last-sibling") &&
                  view_is(PICKS_HEAD LINE_ONE LINE_TWO LINE_LEFT LINE_RIGHT LINE_GLOW LINE_THIRD),
              "where each child of a parent is selected, those stay");
    undone();
    undone();
    undone();
    undo_checked();
#undef LINE_THIRD
#undef LINE_GLOW
}

// 1 where the command `name` has a use
static int offered(const char *name)
{
    return !EMBED_CALL(r2d_game_selection.barred, R2dGameEditorCfg, .name = name);
}

// a name of 220 bytes, 20 in each part
#define NAME_PART "abcdefghijabcdefghij"
#define NAME_LONG                                                                                                      \
    NAME_PART NAME_PART NAME_PART NAME_PART NAME_PART NAME_PART NAME_PART NAME_PART NAME_PART NAME_PART NAME_PART

// a line of an instance with no name
#define LINE_BARE "instance crate 1 1\n"

// Each of the lines that a write moves gets the long name of its new parent
static void long_checked(void)
{
    lines_replaced(LINE_FIRST + 5u, LINE_FIRST + 6u, "instance lamp 16 20 name " NAME_LONG "\n");
    lines_replaced(LINE_FIRST + 6u, LINE_FIRST + 6u, LINE_BARE LINE_BARE LINE_BARE LINE_BARE LINE_BARE LINE_BARE);
    row_pressed(ROW_OF(LAMP), 0u);
    cli_check(EMBED_CALL(r2d_game_camera.commanded, R2dGameEditorCfg, .name = "select-all") == 1, "select-all");
    cli_check(ran("make-parent"), "a write has room for the long name of a parent in each line that it moves");
    undone();
    undone();
    undo_checked();
}

// the instances that a write takes with the instance `index` as the head of the others, as bits
static unsigned int headed_read(unsigned int index)
{
    unsigned char tops[INSTANCES];
    unsigned int bits = 0u;
    r2d_game_picks.tops(&(R2dGamePicksCfg){.index = index, .heads = 1, .count = INSTANCES, .tops_out = tops});
    for (unsigned int at = 0u; at < INSTANCES; at += 1u)
    {
        bits |= (unsigned int)tops[at] << at;
    }
    return bits;
}

// Make Parent and Create Empty Parent
static void parents_checked(void)
{
    picked(BIT(ONE) | BIT(LEFT) | BIT(THREE), THREE);
    cli_check(offered("make-parent") && ran("make-parent") &&
                  view_is(PICKS_HEAD LINE_TWO LINE_RIGHT LINE_THREE
                          "instance crate -8 8 name one parent three\n"
                          "instance crate 10 8 name left parent three\n" LINE_LAMP),
              "Make Parent puts each other selected instance below the active one");
    cli_check(wide_are(BIT(2u) | BIT(3u) | BIT(4u), 2u), "the selection stays, with the parent as the active one");
    undo_checked();
    picked(BIT(ONE) | BIT(TWO) | BIT(LEFT), TWO);
    cli_check(ran("make-parent") && view_is(PICKS_HEAD LINE_TWO LINE_LEFT LINE_RIGHT
                                            "instance crate -16 0 name one parent two\n" LINE_THREE LINE_LAMP),
              "a child that the active one has already keeps its place");
    undo_checked();
    row_pressed(ROW_OF(ONE), 0u);
    cli_check(!offered("make-parent"), "one instance alone is no parent");
    picked(BIT(TWO) | BIT(LEFT), TWO);
    cli_check(!offered("make-parent"), "where each other one is a child of the active one, the command has no use");
    cli_check((headed_read(TWO) == BIT(LEFT)) && (headed_read(ONE) == 0u),
              "a head takes the other selected instances, and one that is not selected takes none");
    picked(BIT(TWO) | BIT(LEFT), LEFT);
    cli_check(!offered("make-parent"), "an instance does not go below its own child");
    picked(BIT(ONE) | BIT(THREE), ONE);
    cli_check(offered("create-empty-parent") && ran("create-empty-parent") &&
                  view_is(PICKS_HEAD "object game_object\n"
                                     "instance game_object 12 8 name game_object\n"
                                     "instance crate -4 4 name one parent game_object\n" LINE_TWO LINE_LEFT LINE_RIGHT
                                     "instance crate 4 -4 name three parent game_object\n" LINE_LAMP),
              "Create Empty Parent stands at the mean of the selected instances, and each stays where it is");
    cli_check(wide_are(BIT(0u), 0u), "the new parent is the selection");
    undo_checked();
    picked(BIT(LEFT) | BIT(RIGHT), RIGHT);
    cli_check(ran("create-empty-parent") &&
                  view_is(PICKS_HEAD LINE_ONE LINE_TWO
                          "object game_object\n"
                          "instance game_object 3 0 parent two name game_object\n"
                          "instance crate -1 0 name left parent game_object\n"
                          "instance crate 1 0 name right parent game_object\n" LINE_THREE LINE_LAMP),
              "the parent of two children goes below the parent that they had");
    undo_checked();
    picked(BIT(TWO) | BIT(LEFT) | BIT(THREE), TWO);
    cli_check(offered("create-empty-parent"), "a selected child of a selected instance goes with it");
    picked(BIT(ONE) | BIT(LEFT), ONE);
    cli_check(!offered("create-empty-parent") && !ran("create-empty-parent"),
              "instances of two levels get no parent together");
}

// 1 where the drag of the row of the instance `from` to that of `to` has a use
static int drag_takes(unsigned int from, unsigned int to, unsigned int side)
{
    return r2d_game_nest.takes(&(R2dGameNestCfg){.from = ROW_OF(from), .to = ROW_OF(to), .side = side});
}

// the drag of the row of the instance `from` to that of `to` written, and the step that reads its text
static int dropped(unsigned int from, unsigned int to, unsigned int side)
{
    return r2d_game_nest.dropped(&(R2dGameNestCfg){.from = ROW_OF(from), .to = ROW_OF(to), .side = side}) &&
           editor_stepped();
}

// a drag of one of the selected rows takes each top
static void dragged_checked(void)
{
    picked(BIT(ONE) | BIT(LEFT), LEFT);
    cli_check(dropped(ONE, THREE, R2D_GAME_NEST_ONTO) &&
                  view_is(PICKS_HEAD LINE_TWO LINE_RIGHT LINE_THREE "instance crate -8 8 name one parent three\n"
                                                                    "instance crate 10 8 name left parent three\n"
                                                                    "instance lamp 16 20 name lamp\n"),
              "a drag onto a row puts each selected instance below it, and each stays where it is in the room");
    cli_check(wide_are(BIT(3u) | BIT(4u), 4u), "the selection goes with them, and the active one stays active");
    undo_checked();
    picked(BIT(ONE) | BIT(THREE), ONE);
    EMBED_CALL(r2d_game_tree.turned, R2dGameTreeCfg, .at = ROW_OF(TWO));
    // the two limbs are off show, and thus the row of the second instance is the last one that keeps its place
    cli_check(dropped(ONE, TWO, R2D_GAME_NEST_ONTO) &&
                  (EMBED_CALL(r2d_game_tree.seen, R2dGameTreeCfg, .at = 0u) == PICKS_ROWS),
              "a drag onto a row with a closed arrow opens it, and the selected instances show");
    undo_checked();
    picked(BIT(ONE) | BIT(LEFT), ONE);
    cli_check(dropped(LEFT, LAMP, R2D_GAME_NEST_BEFORE) && view_is(PICKS_HEAD LINE_TWO LINE_RIGHT LINE_THREE LINE_ONE
                                                                   "instance crate 26 12 name left\n" LINE_LAMP),
              "a drag between two rows puts each of them there, in the order of their lines");
    undo_checked();
    picked(BIT(ONE) | BIT(TWO), ONE);
    cli_check(!drag_takes(ONE, THREE, R2D_GAME_NEST_BEFORE), "a drag to the place that they have has no use");
    cli_check(!drag_takes(ONE, TWO, R2D_GAME_NEST_ONTO) && !drag_takes(ONE, LEFT, R2D_GAME_NEST_ONTO),
              "a selected instance and those below it take none of the others");
    cli_check(!drag_takes(TWO, ONE, R2D_GAME_NEST_PAST), "a drag between two of them has no use");
    picked(BIT(ONE) | BIT(THREE), ONE);
    cli_check(dropped(ONE, TWO, R2D_GAME_NEST_BEFORE) &&
                  view_is(PICKS_HEAD LINE_ONE LINE_THREE LINE_TWO LINE_LEFT LINE_RIGHT LINE_LAMP),
              "where one of them has the place already, the other one goes to it");
    undo_checked();
    picked(BIT(ONE) | BIT(THREE), ONE);
    cli_check(dropped(ONE, THREE, R2D_GAME_NEST_BEFORE) &&
                  view_is(PICKS_HEAD LINE_TWO LINE_LEFT LINE_RIGHT LINE_ONE LINE_THREE LINE_LAMP),
              "a drag to the top of a selected row puts the others beside it");
    undo_checked();
    picked(BIT(ONE) | BIT(LEFT), ONE);
    cli_check(dropped(THREE, ONE, R2D_GAME_NEST_BEFORE) &&
                  view_is(PICKS_HEAD LINE_THREE LINE_ONE LINE_TWO LINE_LEFT LINE_RIGHT LINE_LAMP),
              "a drag of a row that is not selected takes that row alone");
    cli_check(wide_are(BIT(0u), 0u), "and it becomes the selection");
    undo_checked();
}

// a press on the row at the place `at` with no release
static WorkCfg row_kept(unsigned int at, unsigned int mods)
{
    const Rect body = tree_body();
    // a row of the check is far inside an int
    WorkCfg event = {.work_read = &s_check.work,
                     .work = &s_check.work,
                     .frame = &s_check.frame,
                     .glyphs = &s_check.glyphs,
                     .x = body.x + body.width - 8,
                     .y = body.y + ((int)at * GUI_PANE_ROW) + (GUI_PANE_ROW / 2),
                     .mods = mods};
    event.index = window_work.hit(&event);
    (void)window_work.press(&event);
    return event;
}

// a press on a selected row keeps the selection until its release, as a drag can follow it
static void press_checked(void)
{
    picked(BIT(ONE) | BIT(LEFT), LEFT);
    WorkCfg event = row_kept(ROW_OF(ONE), 0u);
    cli_check(picks_are(BIT(ONE) | BIT(LEFT), LEFT), "a press on a selected row keeps the selection");
    window_work.released(&event);
    cli_check(picks_are(BIT(ONE), ONE), "its release selects the row alone");
    picked(BIT(ONE) | BIT(LEFT), LEFT);
    event = row_kept(ROW_OF(ONE), 0u);
    event.y += 3 * GUI_PANE_ROW;
    (void)window_work.moved(&event);
    event.y += GUI_PANE_ROW;
    (void)window_work.moved(&event);
    window_work.released(&event);
    cli_check(editor_stepped() && wide_are(BIT(3u) | BIT(4u), 4u), "a drag from that press takes the whole selection");
    undo_checked();
    picked(BIT(ONE) | BIT(LEFT), LEFT);
    event = row_kept(ROW_OF(ONE), 0u);
    event.y += 3 * GUI_PANE_ROW;
    (void)window_work.moved(&event);
    event.y -= 3 * GUI_PANE_ROW;
    (void)window_work.moved(&event);
    window_work.released(&event);
    cli_check(picks_are(BIT(ONE) | BIT(LEFT), LEFT), "a drag back to its row keeps the selection");
    picked(BIT(ONE) | BIT(LEFT), LEFT);
    event = row_kept(ROW_OF(THREE), 0u);
    cli_check(picks_are(BIT(THREE), THREE), "a press on another row selects it at once");
    window_work.released(&event);
    picked(BIT(ONE) | BIT(LEFT), LEFT);
    event = row_kept(ROW_OF(THREE), MOD_CONTROL);
    window_work.released(&event);
    cli_check(picks_are(BIT(ONE) | BIT(LEFT) | BIT(THREE), THREE), "a release of a press with Control changes nothing");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    if (!picks_begun("game_picks_write_tree"))
    {
        return cli_on_check();
    }
    states_checked();
    deleted_checked();
    copied_checked();
    placed_checked();
    parents_checked();
    long_checked();
    dragged_checked();
    press_checked();
    EMBED_CALL(r2d_game_editor.closed, R2dGameEditorCfg, .key = s_check.key);
    cli_check((wide_read() == 0u) && (mmgr_owner_in_use(g_game_editor_owner) == 0u),
              "a close clears the selection and gives each cell back");
    return cli_on_check();
}
