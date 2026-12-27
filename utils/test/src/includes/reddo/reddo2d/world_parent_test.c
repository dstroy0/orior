// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// world_parent_test.c: the check of the rules that read and change the parents of the instances. A rule reads and
// writes the local values of a child, and those of a row with no parent are its values of the room. A write in the step
// where the parent moves keeps the local value that the rule gave.
//
// `parent.set` keeps the place in the room, or the local values with the word `local`. It never makes a ring, and a row
// that is not in the world is no parent. An instance that comes as a child goes with its parent, and it ends with it
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/world.h"
#include "../../../ui/cli/cli_check.h"

// the cell of the tables of the game of the check, at the alignment of a double
#define CHECK_CELL_DOUBLES (1u << 16u)
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dGame s_game;
static Reddo2dWorld s_world;

// a square of 8 pixels round its origin
static const Reddo2dSprite s_sprites[1] = {{"a.box", 1u, 0, REDDO2D_FIXED(-4), REDDO2D_FIXED(-4), REDDO2D_FIXED(4),
                                            REDDO2D_FIXED(4), EMBED_NULL, EMBED_NULL, EMBED_NULL}};

// A body two times as wide with an arm in it, and a row with no parent. A press of A copies local values of the arm. B
// moves the body and gives the arm a local place in one step. C turns the arm, and D writes to the row with no parent.
// E takes the width of the body away, F gives the arm a local place in it, and G gives the width back
static const char s_locals[] = "game locals\nobject body\nobject arm\nobject free\n"
                               "instance body 100 100 name body image_xscale 2\ninstance arm 10 5 parent body\n"
                               "instance free 50 60\n"
                               "key.A.pressed free.x.set(arm.local_x)\nkey.A.pressed free.y.set(arm.local_yscale)\n"
                               "key.B.pressed body.x.add(4)\nkey.B.pressed arm.local_x.set(20)\n"
                               "key.B.pressed free.x.set(arm.local_x)\nkey.C.pressed arm.local_angle.set(90)\n"
                               "key.D.pressed free.local_x.set(px 33)\nkey.D.pressed free.local_angle.add(deg 30)\n"
                               "key.E.pressed body.image_xscale.set(0)\nkey.F.pressed arm.local_x.set(7)\n"
                               "key.G.pressed body.image_xscale.set(2)\n";

// a turn through a local value in a game with no parent
static const char s_alone[] = "game alone\nobject free\ninstance free 3 4\nkey.A.pressed free.local_angle.set(30)\n"
                              "key.A.pressed free.local_xscale.set(3)\nkey.B.pressed free.local_angle.add(20000)\n";
// a game that turns nothing and has no parent
static const char s_flat[] = "game flat\nobject free\ninstance free 3 4\n";

// A body two times as wide with an arm in it, a free row and a row at the top, in this order. A puts the free row into
// the body, and D does it with its local values. B moves the body, and C moves it and puts the free row into it. E and
// F take the arm out, and G asks for two rings. H puts the body into the free row and that row into the top, and it
// asks for a ring of four rows. I moves the top, and J ends the body
static const char s_parents[] =
    "game parents\nobject body\nobject arm\nobject free\nobject top\n"
    "instance body 100 100 name body image_xscale 2\ninstance arm 10 5 parent body\n"
    "instance free 50 60\ninstance top 0 0\n"
    "key.A.pressed free.parent.set(body)\nkey.B.pressed body.x.add(6)\n"
    "key.C.pressed body.x.add(6)\nkey.C.pressed free.parent.set(body)\n"
    "key.D.pressed free.parent.set(body local)\n"
    "key.E.pressed arm.parent.set(none)\nkey.F.pressed arm.parent.set(none local)\n"
    "key.G.pressed body.parent.set(arm)\nkey.G.pressed body.parent.set(body)\n"
    "key.H.pressed free.parent.set(top)\nkey.H.pressed body.parent.set(free)\nkey.H.pressed top.parent.set(arm)\n"
    "key.I.pressed top.x.add(5)\nkey.J.pressed body.destroy\n"
    "key.K.pressed body.x.add(6)\nkey.K.pressed free.parent.set(top local)\n"
    "key.L.pressed body.x.add(6)\nkey.L.pressed arm.parent.set(body local)\n"
    "key.M.pressed top.x.add(50)\nkey.M.pressed body.parent.set(top local)\n"
    "key.N.pressed free.destroy\nkey.N.pressed arm.parent.set(free)\n";

// a body that ends as it touches the free row, and that asks to be its parent after its end
static const char s_ends[] =
    "game ends\natlas a a.atlas\nobject body sprite_index a.box\nobject free sprite_index a.box\n"
    "instance body 100 100\ninstance free 102 100\n"
    "collision.body.free self.destroy\ncollision.body.free other.parent.set(self)\n";

// A body that moves and fires a shot as its child in one step, after a press of A. A shot moves in its create event. B
// moves the body. C ends it, and it asks for one more child as it ends
static const char s_shots[] = "game shots\nobject body\nvariable body fires 0\nobject arm\nobject shot\n"
                              "instance body 100 100 name body image_xscale 2\ninstance arm 10 5 parent body\n"
                              "key.A.pressed body.fires.set(1)\nstep.body self.fires.equal(1) self.x.add(6)\n"
                              "step.body self.fires.equal(1) instance.create(shot child px 3 4)\n"
                              "step.body self.fires.set(0)\ncreate.shot self.local_y.add(1)\n"
                              "destroy.body instance.create(shot child px 0 0)\n"
                              "object mark\ninstance mark 0 0\ncreate.shot mark.x.add(1)\n"
                              "key.B.pressed body.x.add(10)\nkey.C.pressed body.destroy\n";

// two games whose rules alone can give an instance a parent
static const char s_sets[] =
    "game sets\nobject a\nobject b\ninstance a 0 0\ninstance b 5 5\nkey.A.pressed b.parent.set(a)\n";
static const char s_makes[] =
    "game makes\nobject a\nobject b\ninstance a 0 0\nalarm.0.a instance.create(b child 1 1)\n";

// the length of a terminated text of the check, a few thousand bytes at most
static unsigned int length_of(const char *text)
{
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 16384u);
}

// whether the text reads into the game of the check, and the world begins from it
static int begun(const char *text)
{
    Reddo2dGameCounts counts;
    unsigned int line = 0u;
    if ((EMBED_CALL(reddo2d_game.counted, Reddo2dGameCfg, .text = text, .length = length_of(text),
                    .counts_out = &counts) != REDDO2D_READ) ||
        (EMBED_CALL(reddo2d_game.bytes, Reddo2dGameCfg, .counts = &counts) > EMBED_SIZEOF(s_cell)))
    {
        return 0;
    }
    EMBED_CALL(reddo2d_game.laid, Reddo2dGameCfg, .counts = &counts, .cell = s_cell, .game = &s_game);
    return (EMBED_CALL(reddo2d_game.read, Reddo2dGameCfg, .text = text, .length = length_of(text), .game = &s_game,
                       .owner = g_view_owner, .line_out = &line) == REDDO2D_READ) &&
           (EMBED_CALL(reddo2d_world.begun, Reddo2dWorldCfg, .world = &s_world, .game = &s_game, .sprites = s_sprites,
                       .sprites_count = 1u, .room_width = 256u, .room_height = 256u) == REDDO2D_READ);
}

// one step of the world with the key `key` down
static void pressed(const char *key)
{
    EMBED_CALL(reddo2d_world.keyed, Reddo2dWorldCfg, .world = &s_world, .name = key, .down = 1u);
    (void)EMBED_CALL(reddo2d_world.stepped, Reddo2dWorldCfg, .world = &s_world);
    EMBED_CALL(reddo2d_world.keyed, Reddo2dWorldCfg, .world = &s_world, .name = key, .down = 0u);
}

// the first row of the world whose object is `object`, REDDO2D_NONE where none
static unsigned int row_of(const char *object)
{
    const unsigned int index =
        REDDO2D_GAME_INDEX(EMBED_CALL(reddo2d_game.found, Reddo2dGameCfg, .game_read = &s_game, .name = object));
    for (unsigned int row = 0u; row < s_world.count; row += 1u)
    {
        if (s_world.object[row] == index)
        {
            return row;
        }
    }
    return REDDO2D_NONE;
}

// whether the first row of `object` is at `x`, `y` of the room, in pixels
static int stands_at(const char *object, double x, double y)
{
    const unsigned int row = row_of(object);
    return (row != REDDO2D_NONE) && (s_world.x[row] == REDDO2D_FIXED(x)) && (s_world.y[row] == REDDO2D_FIXED(y));
}

// whether the first row of `object` was at `x`, `y` of the room before the step, in pixels
static int stood_at(const char *object, double x, double y)
{
    const unsigned int row = row_of(object);
    return (row != REDDO2D_NONE) && (s_world.xprevious[row] == REDDO2D_FIXED(x)) &&
           (s_world.yprevious[row] == REDDO2D_FIXED(y));
}

// whether the first row of `object` is at `x`, `y` inside its parent, in pixels
static int local_at(const char *object, double x, double y)
{
    const unsigned int row = row_of(object);
    return (row != REDDO2D_NONE) && (s_world.local[0][row] == REDDO2D_FIXED(x)) &&
           (s_world.local[1][row] == REDDO2D_FIXED(y));
}

// whether the parent of the first row of `child` is the first row of `up`, or no row for a `up` that is EMBED_NULL
static int child_of(const char *child, const char *up)
{
    const unsigned int row = row_of(child);
    return (row != REDDO2D_NONE) && (s_world.parent[row] == ((up != EMBED_NULL) ? row_of(up) : REDDO2D_NONE));
}

// whether a value is `number` in 16.16, or 2 parts of 65536 from it at most
static int near(embed_i32 value, embed_i32 number)
{
    const embed_i64 apart = (embed_i64)value - (embed_i64)number;
    return (apart <= 2) && (apart >= -2);
}

static void locals_checked(void)
{
    cli_check(begun(s_locals), "the world of the local values begins");
    pressed("A");
    cli_check(stands_at("free", 10, 1), "a rule reads the local place and the local scale of a child");
    pressed("B");
    cli_check(stands_at("body", 104, 100) && stands_at("arm", 144, 105) && local_at("arm", 20, 5),
              "a local place that a rule gives stays as its parent moves in the same step");
    cli_check(stands_at("free", 20, 1), "a rule reads the local place that the rule before it gave");
    pressed("C");
    const unsigned int arm = row_of("arm");
    cli_check(near(s_world.local[4][arm], REDDO2D_FIXED(90)) && near(s_world.image_angle[arm], REDDO2D_FIXED(90)) &&
                  near(s_world.image_xscale[arm], REDDO2D_FIXED(1)) &&
                  near(s_world.image_yscale[arm], REDDO2D_FIXED(2)),
              "a local turn turns the child inside its wide parent");
    pressed("D");
    cli_check(stands_at("free", 33, 1) && (s_world.image_angle[row_of("free")] == REDDO2D_FIXED(30)),
              "the local values of a row with no parent are its values of the room");
    EMBED_CALL(reddo2d_world.put, Reddo2dWorldCfg, .world = &s_world, .row = arm, .variable = REDDO2D_VARIABLE_LOCAL_X,
               .value = REDDO2D_FIXED(30));
    cli_check(stands_at("arm", 164, 105) && stood_at("arm", 164, 105),
              "a write of an editor to a local place has no way between");
}

static void flat_checked(void)
{
    cli_check(begun(s_locals), "the world of the flat parent begins");
    pressed("E");
    cli_check(stands_at("arm", 100, 105) && local_at("arm", 10, 5), "a parent with no width keeps the local place");
    pressed("F");
    pressed("G");
    cli_check(stands_at("arm", 114, 105) && local_at("arm", 7, 5),
              "a local place given inside a parent with no width shows as the width comes back");
    cli_check(begun(s_alone) && (s_world.nested == 0u) && (s_world.turns == 1u),
              "a rule of a local turn can turn an instance in a game with no parent");
    pressed("A");
    cli_check((s_world.image_angle[0] == REDDO2D_FIXED(30)) && (s_world.image_xscale[0] == REDDO2D_FIXED(3)) &&
                  near(s_world.turn_cosine[0], 56756) && near(s_world.turn_sine[0], 32768) && stands_at("free", 3, 4),
              "a local turn and a local scale of a row with no parent are those of the room");
    cli_check(begun(s_alone), "the world of the whole turns begins");
    pressed("B");
    pressed("B");
    cli_check(s_world.image_angle[0] == REDDO2D_FIXED(40), "a local turn past 32 bits loses whole turns alone");
    cli_check(begun(s_flat) && (s_world.turns == 0u), "a game that turns nothing begins");
    EMBED_CALL(reddo2d_world.put, Reddo2dWorldCfg, .world = &s_world, .row = 0u,
               .variable = REDDO2D_VARIABLE_LOCAL_ANGLE, .value = REDDO2D_FIXED(30));
    cli_check((s_world.turns == 1u) && (s_world.image_angle[0] == REDDO2D_FIXED(30)),
              "a write of an editor to a local turn can turn an instance");
}

static void sets_checked(void)
{
    cli_check(begun(s_parents), "the world of the parents begins");
    pressed("A");
    cli_check(stands_at("free", 50, 60) && local_at("free", -25, -40) && child_of("free", "body") &&
                  (s_world.image_xscale[row_of("free")] == REDDO2D_FIXED(1)) &&
                  (s_world.children[row_of("body")] == 2u),
              "a row that gets a parent stays at its place in the room");
    pressed("B");
    cli_check(stands_at("free", 56, 60) && stands_at("arm", 126, 105), "the row then goes with its parent");
    pressed("D");
    cli_check(stands_at("free", 56, 60), "the parent that a row has changes nothing");
    pressed("J");
    cli_check((s_world.count == 1u) && (row_of("top") == 0u), "the end of the parent ends the row too");
    cli_check(begun(s_parents), "the world of the moved parent begins");
    pressed("C");
    cli_check(stands_at("free", 50, 60) && local_at("free", -28, -40) && stands_at("arm", 126, 105) &&
                  stood_at("arm", 120, 105),
              "a parent that moved before in the step takes the row at its new place");
    cli_check(begun(s_parents), "the world of the local place begins");
    pressed("D");
    cli_check(stands_at("free", 200, 160) && stood_at("free", 200, 160) && local_at("free", 50, 60) &&
                  (s_world.image_xscale[row_of("free")] == REDDO2D_FIXED(2)),
              "with local, a row keeps its local values and has no way between");
    cli_check(begun(s_parents), "the world of the two trees begins");
    pressed("K");
    cli_check(child_of("free", "top") && stands_at("arm", 126, 105) && stood_at("arm", 120, 105),
              "a row that jumps into one tree leaves the way of the step to the rows of another tree");
}

// what a jump of a row does to the rows below it and to its ragdoll
static void jumps_checked(void)
{
    static const Reddo2dLive live = {0};
    cli_check(begun(s_parents), "the world of the jumps begins");
    pressed("L");
    cli_check(stands_at("arm", 126, 105) && stood_at("arm", 120, 105),
              "with local, the parent that a row has keeps the way of the step");
    pressed("M");
    cli_check(stands_at("body", 156, 100) && stands_at("arm", 176, 105) && stood_at("arm", 176, 105),
              "a row that jumps takes the rows below it along, with no way between");
    PhysicsRagdoll *const ragdoll = &s_world.ragdolls[0];
    ragdoll->count = 1u;
    ragdoll->x[0] = REDDO2D_FIXED(177);
    ragdoll->y[0] = REDDO2D_FIXED(105);
    ragdoll->x_previous[0] = REDDO2D_FIXED(175);
    ragdoll->y_previous[0] = REDDO2D_FIXED(105);
    s_world.ragdoll[row_of("arm")] = 0u;
    s_world.ragdoll_live[0] = &live;
    pressed("F");
    cli_check(stands_at("arm", 10, 5) && (ragdoll->x[0] == REDDO2D_FIXED(11)) && (ragdoll->y[0] == REDDO2D_FIXED(5)) &&
                  (ragdoll->x_previous[0] == REDDO2D_FIXED(9)),
              "the ragdoll of a row that jumps goes along whole and keeps its speed");
    s_world.ragdoll[row_of("arm")] = REDDO2D_NONE;
}

static void outs_checked(void)
{
    cli_check(begun(s_parents), "the world of the free arm begins");
    pressed("E");
    pressed("B");
    cli_check(stands_at("arm", 120, 105) && child_of("arm", EMBED_NULL) && (s_world.children[row_of("body")] == 0u),
              "a row that loses its parent stays, and no longer goes with it");
    pressed("J");
    cli_check(s_world.count == 3u, "the row stays as the parent that it had ends");
    cli_check(begun(s_parents), "the world of the local arm begins");
    pressed("F");
    cli_check(stands_at("arm", 10, 5) && stood_at("arm", 10, 5) && child_of("arm", EMBED_NULL) &&
                  (s_world.image_xscale[row_of("arm")] == REDDO2D_FIXED(1)),
              "with local, a row that loses its parent takes its local values as those of the room");
}

static void rings_checked(void)
{
    cli_check(begun(s_parents), "the world of the rings begins");
    pressed("G");
    cli_check(child_of("body", EMBED_NULL) && child_of("arm", "body"),
              "a row is no child of itself or of a row below it");
    pressed("H");
    cli_check(child_of("free", "top") && child_of("body", "free") && child_of("arm", "body") &&
                  child_of("top", EMBED_NULL),
              "a line of four rows does not close to a ring");
    pressed("I");
    cli_check(stands_at("top", 5, 0) && stands_at("free", 55, 60) && stands_at("body", 105, 100) &&
                  stands_at("arm", 125, 105),
              "each row goes with the row above it, also where it comes before that row");
    cli_check(begun(s_ends), "the world of the end begins");
    pressed("A");
    pressed("A");
    cli_check((s_world.count == 1u) && child_of("free", EMBED_NULL) && stands_at("free", 102, 100),
              "a row that is not in the world is no parent");
    cli_check(begun(s_parents), "the world of the object with no instance begins");
    pressed("N");
    cli_check((row_of("free") == REDDO2D_NONE) && child_of("arm", "body"),
              "a parent object with no instance changes nothing");
}

static void shots_checked(void)
{
    cli_check(begun(s_shots), "the world of the shots begins");
    pressed("A");
    cli_check(child_of("shot", "body") && stands_at("shot", 112, 105) && local_at("shot", 3, 5) &&
                  (s_world.image_xscale[row_of("shot")] == REDDO2D_FIXED(2)),
              "an instance comes as a child at its place inside `self`, which moved before in the step");
    cli_check(stood_at("arm", 120, 105) && stands_at("arm", 126, 105) && stood_at("shot", 112, 104),
              "the other children keep the way of the step");
    pressed("B");
    cli_check(stands_at("shot", 122, 105), "the new child goes with its parent");
    pressed("C");
    cli_check((s_world.count == 1u) && (s_world.refused == 0u) && stands_at("mark", 1, 0),
              "the new child ends with its parent, and a row that ends gets no child");
    cli_check(begun(s_sets) && (s_world.nested == 1u) && (s_world.turns == 1u),
              "a game whose rule sets a parent has the pass");
    cli_check(begun(s_makes) && (s_world.nested == 1u), "a game whose rule makes a child has the pass");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    locals_checked();
    flat_checked();
    sets_checked();
    jumps_checked();
    outs_checked();
    rings_checked();
    shots_checked();
    return cli_on_check();
}
