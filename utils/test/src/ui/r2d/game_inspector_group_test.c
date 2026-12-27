// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_inspector_group_test.c: the inspector over a selection of more than one instance. A value that differs shows a
// dash, and an edit goes to each selected instance as one step of the undo. The names, the state of the instances and
// the commands that move them to the view go to each of them too
#include "../../../../../ui/r2d/game/game_camera.h"
#include "../../../../../ui/r2d/game/game_editor.h"
#include "../../../../../ui/r2d/game/game_nested.h"
#include "game_picks_check.h"
#include "game_pool_check.h"

// the text of a value that differs
#define DASH "\xE2\x80\x94"

// the place of a key among the rows with that key: that of the instance, of its object and of its light
#define OF_INSTANCE 0u
#define OF_OBJECT 1u

// the row number `turn` of those with the key `key` into `row`. The answer is its place, R2D_GAME_EDITOR_NONE for none
static unsigned int row_find(const char *key, unsigned int turn, R2dGameEditorRow *row)
{
    unsigned int left = turn;
    for (unsigned int at = 0u; EMBED_CALL(r2d_game_editor.inspected, R2dGameEditorCfg, .index = at, .row_out = row);
         at += 1u)
    {
        const int is = cellul.eq(&(CatenaFinitaCfg){.src = row->key, .other = key, .cap = 64u}) != 0;
        if (is && (left == 0u))
        {
            return at;
        }
        left -= is ? 1u : 0u;
    }
    return R2D_GAME_EDITOR_NONE;
}

// 1 where that row has the value `value`
static int row_is(const char *key, unsigned int turn, const char *value)
{
    R2dGameEditorRow row;
    return (row_find(key, turn, &row) != R2D_GAME_EDITOR_NONE) &&
           (cellul.eq(&(CatenaFinitaCfg){.src = row.value, .other = value, .cap = EMBED_SIZEOF(row.value)}) != 0) &&
           (row.length == cellul.len(&(CatenaFinitaCfg){.src = value, .cap = EMBED_SIZEOF(row.value)}));
}

// the key `name` to the editor
static int keyed(const char *name)
{
    return EMBED_CALL(r2d_game_editor.keyed, R2dGameEditorCfg, .key = s_check.key, .name = name);
}

// what the editor shows
static R2dGameEditorShown shown_read(void)
{
    R2dGameEditorShown shown;
    const WorkCfg work = {.frame = &s_check.frame, .rect = s_check.frame.editor};
    (void)gameview_laid(&work, &shown);
    return shown;
}

// The field of that row opened, `erased` characters taken out of it, and `text` put in. Then the key Enter, and the
// step that reads the text. The answer is that of the key
static int row_entered(const char *key, unsigned int turn, unsigned int erased, const char *text)
{
    R2dGameEditorRow row;
    const unsigned int at = row_find(key, turn, &row);
    cli_check((at != R2D_GAME_EDITOR_NONE) && EMBED_CALL(r2d_game_editor.row_pressed, R2dGameEditorCfg, .index = at),
              key);
    for (unsigned int each = 0u; each < erased; each += 1u)
    {
        (void)keyed("Backspace");
    }
    if (text[0] != '\0')
    {
        (void)EMBED_CALL(r2d_game_editor.typed, R2dGameEditorCfg, .text = text,
                         .length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = R2D_GAME_EDITOR_VALUE_BYTES}));
    }
    const int answer = keyed("Enter");
    (void)editor_stepped();
    return answer;
}

// the command `name` run, and the step that reads its text
static void commanded(const char *name)
{
    cli_check(EMBED_CALL(r2d_game_camera.commanded, R2dGameEditorCfg, .name = name) == 1, name);
    (void)editor_stepped();
}

// one undo gives the text `text` back
static void undo_checked(const char *text)
{
    undone();
    cli_check(view_is(text), "one undo takes the whole edit back");
}

#define LINES_LIMBS LINE_LEFT LINE_RIGHT
#define LINES_REST LINES_LIMBS LINE_THREE LINE_LAMP

// the values of the lines of two instances
static void values_checked(void)
{
    group_picked(BIT(ONE) | BIT(TWO), TWO);
    cli_check(row_is("x", OF_INSTANCE, DASH) && row_is("name", OF_INSTANCE, DASH), "a value that differs shows a dash");
    cli_check(row_is("y", OF_INSTANCE, "12") && row_is("object", OF_INSTANCE, "crate") &&
                  row_is("parent", OF_INSTANCE, "") && row_is("image_angle", OF_INSTANCE, ""),
              "a value that is alike shows as it is");
    cli_check((row_entered("x", OF_INSTANCE, 0u, "") == R2D_GAME_EDITOR_TAKEN) && view_is(s_game) &&
                  (shown_read().field_refusal == EMBED_NULL) && (shown_read().editing == R2D_GAME_EDITOR_NONE),
              "the field of a dash with no change writes nothing");
    cli_check(row_entered("x", OF_INSTANCE, 0u, "5") == R2D_GAME_EDITOR_WRITTEN, "an edit writes the text");
    cli_check(view_is(PICKS_HEAD "instance crate 5 12 name one\ninstance crate 5 12 name two\n" LINES_REST) &&
                  row_is("x", OF_INSTANCE, "5") && picks_are(BIT(ONE) | BIT(TWO), TWO),
              "it goes to each selected instance, and the selection stays");
    undo_checked(s_game);
    (void)row_entered("y", OF_INSTANCE, 1u, "0");
    cli_check(view_is(PICKS_HEAD "instance crate 8 10 name one\ninstance crate 24 10 name two\n" LINES_REST),
              "the field of an equal value begins with that value");
    undo_checked(s_game);
    cli_check((row_entered("x", OF_INSTANCE, 1u, "") == R2D_GAME_EDITOR_TAKEN) && view_is(s_game) &&
                  (shown_read().field_refusal != EMBED_NULL),
              "an empty place has a refusal, and no line changes");
    (void)keyed("Escape");
}

// a key that some of the lines have
static void keys_checked(void)
{
    group_picked(BIT(ONE) | BIT(TWO) | BIT(LEFT), ONE);
#define TURNED(one_, two_, left_)                                                                                      \
    PICKS_HEAD "instance crate 8 12 name one" one_ "\ninstance crate 24 12 name two" two_                              \
               "\ninstance crate 2 0 name left parent two" left_ "\n" LINE_RIGHT LINE_THREE LINE_LAMP
    (void)row_entered("image_angle", OF_INSTANCE, 0u, "90");
    cli_check(view_is(TURNED(" image_angle 90", " image_angle 90", " image_angle 90")),
              "a key that no line has goes to the end of each line, that of a selected child too");
    undo_checked(s_game);
    lines_replaced(LINE_FIRST, LINE_FIRST + 1u, "instance crate 8 12 name one image_angle 90\n");
    cli_check(row_is("image_angle", OF_INSTANCE, DASH), "a key of one line alone differs");
    (void)row_entered("image_angle", OF_INSTANCE, 0u, "45");
    cli_check(view_is(TURNED(" image_angle 45", " image_angle 45", " image_angle 45")),
              "an edit changes the key where it stands, and it adds the key to each other line");
    undo_checked(TURNED(" image_angle 90", "", ""));
    (void)row_entered("image_angle", OF_INSTANCE, 1u, "");
    cli_check(view_is(s_game), "a dash that Backspace empties takes the key out of each line");
    undone();
    undone();
    lines_replaced(LINE_FIRST, LINE_FIRST + 1u, "instance crate 8 12 name one image_angle 0\n");
    cli_check(row_is("image_angle", OF_INSTANCE, "0"), "a line with the value of the object is not different");
    undone();
    cli_check(view_is(s_game), "the undo gives the game of the check back");
}

// the rows of the objects and of the lights
static void shared_checked(void)
{
    R2dGameEditorRow row;
    group_picked(BIT(ONE) | BIT(TWO), ONE);
    (void)row_entered("image_alpha", OF_OBJECT, 0u, "0.5");
    cli_check(view_is("game picks\nview 32 24\natlas dot dot.skeleton\n"
                      "light sun global color ffffff intensity 1\n"
                      "light glow spot color ffffff intensity 1 outer_radius 8\n"
                      "object crate sprite_index dot.dot.move image_alpha 0.5\n"
                      "object lamp sprite_index dot.dot.move light glow\n" PICKS_LINES),
              "the line of an object that two instances share changes once");
    undo_checked(s_game);
    group_picked(BIT(ONE) | BIT(LAMP), LAMP);
    cli_check(row_is("object", OF_INSTANCE, DASH) && row_is("sprite_index", OF_INSTANCE, "dot.dot.move") &&
                  row_is("light", OF_INSTANCE, DASH),
              "the rows of two objects compare their lines");
    cli_check(row_find("intensity", OF_INSTANCE, &row) == R2D_GAME_EDITOR_NONE,
              "the light has no rows where an instance has no light");
    (void)row_entered("image_alpha", OF_OBJECT, 0u, "0.5");
    cli_check(view_is("game picks\nview 32 24\natlas dot dot.skeleton\n"
                      "light sun global color ffffff intensity 1\n"
                      "light glow spot color ffffff intensity 1 outer_radius 8\n"
                      "object crate sprite_index dot.dot.move image_alpha 0.5\n"
                      "object lamp sprite_index dot.dot.move light glow image_alpha 0.5\n" PICKS_LINES),
              "an edit goes to the line of each object");
    undo_checked(s_game);
    lines_replaced(LINE_FIRST - 1u, LINE_FIRST + 1u,
                   "object lamp sprite_index dot.dot.move light glow\nobject torch sprite_index dot.dot.move light "
                   "sun\ninstance torch 8 12 name one\n");
    // the lines of the view have one more line now, and the rows of the Hierarchy have one more light
    cli_check(row_is("intensity", OF_INSTANCE, "1") && row_is("outer_radius", OF_INSTANCE, DASH),
              "two lights show the rows of the active one, and the values that differ");
    (void)row_entered("intensity", OF_INSTANCE, 1u, "2");
    cli_check(view_is("game picks\nview 32 24\natlas dot dot.skeleton\n"
                      "light sun global color ffffff intensity 2\n"
                      "light glow spot color ffffff intensity 2 outer_radius 8\n"
                      "object crate sprite_index dot.dot.move\n"
                      "object lamp sprite_index dot.dot.move light glow\n"
                      "object torch sprite_index dot.dot.move light sun\n"
                      "instance torch 8 12 name one\n" LINE_TWO LINES_REST),
              "an edit goes to the line of each light");
    undone();
    undone();
    cli_check(view_is(s_game), "the undo gives the game of the check back");
}

// a letter of a long name
#define L16 "abcdefghijklmnop"
#define L64 L16 L16 L16 L16

// the names, where each instance needs a name of its own
static void names_checked(void)
{
    group_picked(BIT(ONE) | BIT(TWO), TWO);
    (void)row_entered("name", OF_INSTANCE, 0u, "box");
    cli_check(view_is(PICKS_HEAD "instance crate 8 12 name box_1\ninstance crate 24 12 name box\n"
                                 "instance crate 2 0 name left parent box\n"
                                 "instance crate 4 0 name right parent box\n" LINE_THREE LINE_LAMP),
              "the active one gets the name, and each other one gets a number after it");
    cli_check(picks_are(BIT(ONE) | BIT(TWO), TWO), "the selection stays");
    undo_checked(s_game);
    cli_check(picks_are(BIT(ONE) | BIT(TWO), TWO), "and the undo of the names keeps it too");
    lines_replaced(LINE_FIRST + 4u, LINE_FIRST + 5u, "instance crate 16 4 name box_4\n");
    group_picked(BIT(ONE) | BIT(TWO), ONE);
    (void)row_entered("name", OF_INSTANCE, 0u, "box");
    cli_check(view_is(PICKS_HEAD "instance crate 8 12 name box\ninstance crate 24 12 name box_5\n"
                                 "instance crate 2 0 name left parent box_5\n"
                                 "instance crate 4 0 name right parent box_5\n"
                                 "instance crate 16 4 name box_4\n" LINE_LAMP),
              "the number goes past those of the other instances");
    undone();
    undone();
    group_picked(BIT(ONE) | BIT(TWO), ONE);
    cli_check((row_entered("name", OF_INSTANCE, 0u, "three") == R2D_GAME_EDITOR_TAKEN) && view_is(s_game) &&
                  (shown_read().field_refusal != EMBED_NULL),
              "the name of an instance that is not selected has a refusal");
    (void)keyed("Escape");
    cli_check((row_entered("name", OF_INSTANCE, 1u, "") == R2D_GAME_EDITOR_TAKEN) && view_is(s_game) &&
                  (shown_read().field_refusal != EMBED_NULL),
              "a selected parent cannot lose its name");
    (void)keyed("Escape");
    cli_check(
        (row_entered("name", OF_INSTANCE, 0u, L64 L64 L64 L16 L16 L16 "abcdefghijklmn") == R2D_GAME_EDITOR_TAKEN) &&
            view_is(s_game) && (shown_read().field_refusal != EMBED_NULL),
        "a name whose number goes past the bound has a refusal");
    (void)keyed("Escape");
    group_picked(BIT(ONE) | BIT(THREE), ONE);
    (void)row_entered("name", OF_INSTANCE, 1u, "");
    cli_check(view_is(PICKS_HEAD "instance crate 8 12\n" LINE_TWO LINES_LIMBS "instance crate 16 4\n" LINE_LAMP),
              "two instances with no child lose their names");
    undo_checked(s_game);
    group_picked(BIT(ONE) | BIT(THREE), ONE);
    cli_check(EMBED_CALL(r2d_game_camera.commanded, R2dGameEditorCfg, .name = "rename") == 1, "Rename opens a field");
    cli_check(cellul.eq(&(CatenaFinitaCfg){.src = shown_read().field, .other = "one", .cap = 16u}) != 0,
              "the field has the name of the active instance");
    (void)EMBED_CALL(r2d_game_editor.typed, R2dGameEditorCfg, .text = "ly", .length = 2u);
    cli_check((keyed("Enter") == R2D_GAME_EDITOR_WRITTEN) && editor_stepped() &&
                  view_is(PICKS_HEAD "instance crate 8 12 name onely\n" LINE_TWO LINES_REST),
              "Rename goes to the active instance alone");
    undo_checked(s_game);
}

// Toggle Active State, which gives the new state of the active instance to each one
static void state_checked(void)
{
#define STATED(one_, three_)                                                                                           \
    PICKS_HEAD "instance crate 8 12 name one" one_ "\n" LINE_TWO LINES_LIMBS "instance crate 16 4 name three" three_   \
               "\n" LINE_LAMP
    group_picked(BIT(ONE) | BIT(THREE), ONE);
    commanded("toggle-active-state");
    cli_check(view_is(STATED(" active_self false", " active_self false")), "each selected instance gets the state");
    commanded("toggle-active-state");
    cli_check(view_is(s_game), "the state of the object takes the key out of each line");
    lines_replaced(LINE_FIRST + 4u, LINE_FIRST + 5u, "instance crate 16 4 name three active_self false\n");
    commanded("toggle-active-state");
    cli_check(view_is(STATED(" active_self false", " active_self false")),
              "the active instance gives its new state to one that has it now");
    commanded("toggle-active-state");
    cli_check(view_is(s_game), "and the next run gives each of them the other state");
    lines_replaced(LINE_FIRST - 1u, LINE_FIRST, "object lamp sprite_index dot.dot.move light glow active_self false\n");
    group_picked(BIT(ONE) | BIT(LAMP), ONE);
#define SLEEPER                                                                                                        \
    "game picks\nview 32 24\natlas dot dot.skeleton\nlight sun global color ffffff intensity 1\n"                      \
    "light glow spot color ffffff intensity 1 outer_radius 8\nobject crate sprite_index dot.dot.move\n"                \
    "object lamp sprite_index dot.dot.move light glow active_self false\n"
    commanded("toggle-active-state");
    cli_check(view_is(SLEEPER "instance crate 8 12 name one active_self false\n" LINE_TWO LINES_REST),
              "an instance whose object has the state needs no key");
    commanded("toggle-active-state");
    cli_check(
        view_is(SLEEPER LINE_ONE LINE_TWO LINES_LIMBS LINE_THREE "instance lamp 16 20 name lamp active_self true\n"),
        "and it gets a key for the other state");
    undone();
    undone();
    undone();
}

// the place of the instance `at` in the room, in whole pixels
static int room_is(unsigned int at, int x, int y)
{
    Reddo2dTransform frame = {0};
    (void)game_nested_frame(&(GameNestedCfg){.index = at, .frame_out = &frame});
    return (frame.x == (x * 65536)) && (frame.y == (y * 65536));
}

// Move To View and Align With View, which move the group by one way
static void viewed_checked(void)
{
    group_picked(BIT(ONE) | BIT(THREE), ONE);
    long long x = 0LL;
    long long y = 0LL;
    (void)shown_read();
    cli_check(EMBED_CALL(game_camera_middle, GameCameraCfg, .x_out = &x, .y_out = &y), "the Scene has a middle");
    const int middle[2] = {(int)x, (int)y};
    commanded("move-to-view");
    cli_check(room_is(ONE, middle[0], middle[1]) && room_is(THREE, middle[0] + 8, middle[1] - 8),
              "the gizmo goes to the middle of the Scene, and each instance goes by the same way");
    undo_checked(s_game);
    lines_replaced(LINE_FIRST + 4u, LINE_FIRST + 5u, "instance crate 16 4 name three image_angle 90\n");
    commanded("align-with-view");
    R2dGameEditorRow row;
    cli_check(room_is(ONE, middle[0], middle[1]) && room_is(THREE, middle[0] + 8, middle[1] - 8) &&
                  (row_find("image_angle", OF_INSTANCE, &row) != R2D_GAME_EDITOR_NONE) && (row.mixed == 0u),
              "Align With View gives each one the turn 0 too");
    undone();
    group_picked(BIT(ONE) | BIT(THREE), THREE);
    commanded("move-to-view");
    cli_check(room_is(THREE, middle[0], middle[1]) && room_is(ONE, middle[0] - 8, middle[1] + 8) &&
                  row_is("image_angle", OF_INSTANCE, DASH),
              "Move To View puts the active one at the middle on both axes, and each turn stays");
    undone();
    undone();
    cli_check(view_is(s_game), "the undo gives the game of the check back");
}

// the rows and the edits while the game plays
static void play_checked(void)
{
    group_picked(BIT(ONE) | BIT(THREE), ONE);
    EMBED_CALL(r2d_game_play.played, R2dGameEditorCfg, .key = s_check.key);
    (void)editor_stepped();
    cli_check(row_is("y", OF_INSTANCE, DASH), "a value of the world that differs shows a dash");
    (void)row_entered("y", OF_INSTANCE, 0u, "9");
    cli_check(room_is(ONE, 8, 9) && room_is(THREE, 16, 9) && view_is(s_game),
              "an edit goes to each instance in the world, and the text stays");
    cli_check(row_is("y", OF_INSTANCE, "9"), "the row then shows the value of both");
    commanded("toggle-active-state");
    cli_check(!game_nested_active(&(GameNestedCfg){.index = ONE}) &&
                  !game_nested_active(&(GameNestedCfg){.index = THREE}) &&
                  game_nested_active(&(GameNestedCfg){.index = TWO}),
              "the state goes to each selected instance in the world");
    commanded("toggle-active-state");
    cli_check(game_nested_active(&(GameNestedCfg){.index = ONE}) &&
                  game_nested_active(&(GameNestedCfg){.index = THREE}),
              "and the next run gives it back");
    EMBED_CALL(r2d_game_play.played, R2dGameEditorCfg, .key = s_check.key);
    (void)editor_stepped();
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    if (!picks_begun("game_inspector_group"))
    {
        return cli_on_check();
    }
    values_checked();
    keys_checked();
    shared_checked();
    names_checked();
    state_checked();
    viewed_checked();
    play_checked();
    EMBED_CALL(r2d_game_editor.closed, R2dGameEditorCfg, .key = s_check.key);
    return cli_on_check();
}
