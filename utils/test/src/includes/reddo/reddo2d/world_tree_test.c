// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// world_tree_test.c: the check of the parents of the instances of a world. A child moves, turns and scales with its
// parent, and it keeps its local values. A child that moves by itself changes its local place alone. A way round and
// back gives each child its place again, with no drift.
//
// The end of a parent ends its children, each with one destroy event. A parent and its child keep each other as rows
// before them go. A solid parent at a wall keeps its child at its place. Two rows of one tree do not push each other.
//
// A write of an editor moves the children at once, and a ragdoll goes along whole. A game with no parent runs no pass,
// and its digest does not hold the parents
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/world.h"
#include "../../../ui/cli/cli_check.h"

// the cell of the tables of the game of the check, at the alignment of a double
#define CHECK_CELL_DOUBLES (1u << 16u)
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dGame s_game;
static Reddo2dWorld s_world;

// a grid of 16 by 16 tiles of 16 pixels with a wall at column 10, by rows and by columns
#define CHECK_TILES 16u
static unsigned char s_grid[CHECK_TILES * CHECK_TILES];
static unsigned char s_grid_down[CHECK_TILES * CHECK_TILES];
static PhysicsTiles s_tiles;

// a square of 8 pixels round its origin
static const Reddo2dSprite s_sprites[1] = {{"a.box", 1u, 0, REDDO2D_FIXED(-4), REDDO2D_FIXED(-4), REDDO2D_FIXED(4),
                                            REDDO2D_FIXED(4), EMBED_NULL, EMBED_NULL, EMBED_NULL}};

// A body with an arm in it. The body moves right by 2 pixels in each step
static const char s_moves[] = "game moves\natlas a a.atlas\n"
                              "object body sprite_index a.box hspeed 2\nobject arm sprite_index a.box\n"
                              "instance body 100 100 name body\ninstance arm 10 0 parent body\n";

// A body at rest that turns by a half degree in each step where Right is down, and by 90 degrees at a press of Left.
// The arm of the arm is on a line of two parents
static const char s_turns[] = "game turns\natlas a a.atlas\n"
                              "object body sprite_index a.box\nobject arm sprite_index a.box\nobject hand\n"
                              "instance body 100 100 name body\ninstance arm 10 0 parent body name arm\n"
                              "instance hand 5 0 parent arm image_angle 30\n"
                              "key.Right.down body.image_angle.add(0.5)\nkey.Left.pressed body.image_angle.add(90)\n";

// an arm that moves down by itself in a body that moves right
static const char s_both[] = "game both\natlas a a.atlas\n"
                             "object body sprite_index a.box hspeed 2\nobject arm sprite_index a.box vspeed 1\n"
                             "instance body 100 100 name body\ninstance arm 10 0 parent body\n";

// an arm that moves down by itself in a body that turns by 90 degrees at a press of Left
static const char s_spins[] = "game spins\natlas a a.atlas\n"
                              "object body sprite_index a.box\nobject arm sprite_index a.box vspeed 1\n"
                              "instance body 100 100 name body\ninstance arm 10 0 parent body\n"
                              "key.Left.pressed body.image_angle.add(90)\n";

// A body that faces left with an arm that has a turn, and a wide body with an arm that has a turn. A press of Up gives
// the first body a scale of 3 on both axes. A row of dust before them goes at a press of Left. The skewed arm goes at a
// press of Down, and at a press of Right a new row comes in its place
static const char s_scales[] = "game scales\natlas a a.atlas\n"
                               "object body sprite_index a.box\nobject wide sprite_index a.box\n"
                               "object arm sprite_index a.box\nobject slant sprite_index a.box\n"
                               "object dust\nobject late sprite_index a.box\ninstance dust 0 0\n"
                               "instance body 100 100 name body image_xscale -1\n"
                               "instance arm 10 5 parent body image_angle 30 image_yscale 2\n"
                               "instance wide 200 100 name wide image_xscale 2\n"
                               "instance slant 10 5 parent wide image_angle 45\n"
                               "key.Up.pressed body.image_xscale.set(3)\nkey.Up.pressed body.image_yscale.set(3)\n"
                               "key.Left.pressed dust.destroy\nkey.Down.pressed slant.destroy\n"
                               "key.Right.pressed instance.create(late px 1 2)\n";

// a solid body that moves right to the wall, with an arm that is not solid
static const char s_walls[] = "game walls\natlas a a.atlas\n"
                              "object body sprite_index a.box solid true hspeed 6\nobject arm sprite_index a.box\n"
                              "instance body 100 100 name body\ninstance arm 0 -20 parent body\n";

// A body with an arm and a hand, and a counter of the ends. A row of dust comes before them. A press of Down ends the
// body, and a press of Up ends the dust. A press of Left ends the arm alone
static const char s_ends[] = "game ends\natlas a a.atlas\n"
                             "object dust\nobject counter\nobject body sprite_index a.box\nobject part\n"
                             "object part.arm\nobject part.hand\nvariable counter ends 0\n"
                             "instance dust 0 0\ninstance counter 0 0\ninstance body 100 100 name body\n"
                             "instance part.arm 10 0 parent body name arm\ninstance part.hand 5 0 parent arm\n"
                             "destroy.part counter.ends.add(1)\ndestroy.body counter.ends.add(10)\n"
                             "key.Down.pressed body.destroy\nkey.Up.pressed dust.destroy\n"
                             "key.Left.pressed part.arm.destroy\nkey.Right.pressed body.x.add(px 7)\n";

// The body moves as it comes, and the first arm moves the body once more as it comes. The second arm comes after both.
// A body that ends as it comes has no children
static const char s_creates[] = "game creates\natlas a a.atlas\n"
                                "object body\nobject one\nobject two\nobject brief\nobject orphan\n"
                                "instance body 100 100 name body\ninstance one 10 0 parent body\n"
                                "instance two 20 0 parent body\ninstance brief 0 0 name brief\n"
                                "instance orphan 0 0 parent brief\n"
                                "create.body self.x.add(px 5)\ncreate.one body.x.add(px 3)\n"
                                "create.one self.y.add(px 1)\ncreate.brief self.destroy\n"
                                "create body.y.add(px 4)\n";

// two rows of one tree whose pushboxes are over each other, and one row of no tree over both
static const char s_pushes[] = "game pushes\natlas a a.atlas\n"
                               "object body sprite_index a.box pushbox 8\nobject arm sprite_index a.box pushbox 8\n"
                               "object crowd sprite_index a.box pushbox 8\n"
                               "instance body 100 100 name body\ninstance arm 2 0 parent body\n"
                               "instance crowd 200 100\nkey.Up.pressed crowd.x.set(px 104)\n";

// the same places with a parent, with another parent, and with none
static const char s_plain[] = "game digest\natlas a a.atlas\nobject body\nobject arm\ninstance body 0 0 name far\n"
                              "instance body 100 100 name body\ninstance arm 110 100\n";
static const char s_nested[] = "game digest\natlas a a.atlas\nobject body\nobject arm\ninstance body 0 0 name far\n"
                               "instance body 100 100 name body\ninstance arm 10 0 parent body\n";
static const char s_moved[] = "game digest\natlas a a.atlas\nobject body\nobject arm\ninstance body 0 0 name far\n"
                              "instance body 100 100 name body\ninstance arm 110 100 parent far\n";

// the length of a terminated text of the check, a few hundred bytes at most
static unsigned int length_of(const char *text)
{
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 16384u);
}

// whether the text reads into the game of the check, and the world begins from it with the tiles `tiles`
static int begun(const char *text, const PhysicsTiles *tiles)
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
                       .sprites_count = 1u, .tiles = tiles, .room_width = 256u, .room_height = 256u) == REDDO2D_READ);
}

// `steps` steps of the world, with the key `key` down from the first of them where it is not EMBED_NULL, then up
static void stepped(unsigned int steps, const char *key)
{
    if (key != EMBED_NULL)
    {
        EMBED_CALL(reddo2d_world.keyed, Reddo2dWorldCfg, .world = &s_world, .name = key, .down = 1u);
    }
    for (unsigned int step = 0u; step < steps; step += 1u)
    {
        (void)EMBED_CALL(reddo2d_world.stepped, Reddo2dWorldCfg, .world = &s_world);
    }
    if (key != EMBED_NULL)
    {
        EMBED_CALL(reddo2d_world.keyed, Reddo2dWorldCfg, .world = &s_world, .name = key, .down = 0u);
    }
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

// whether the first row of `object` is at `x`, `y` inside its parent, in pixels
static int local_at(const char *object, double x, double y)
{
    const unsigned int row = row_of(object);
    return (row != REDDO2D_NONE) && (s_world.local[0][row] == REDDO2D_FIXED(x)) &&
           (s_world.local[1][row] == REDDO2D_FIXED(y));
}

// whether two values differ by `most` at most
static int near(embed_i32 one, embed_i32 other, embed_i64 most)
{
    const embed_i64 apart = (embed_i64)one - (embed_i64)other;
    return (apart <= most) && (apart >= -most);
}

static void moves_checked(void)
{
    cli_check(begun(s_moves, EMBED_NULL) && stands_at("body", 100, 100) && stands_at("arm", 110, 100),
              "a child starts at its place inside its parent");
    cli_check((s_world.nested == 1u) && (s_world.parent[row_of("arm")] == row_of("body")) &&
                  (s_world.parent[row_of("body")] == REDDO2D_NONE),
              "each row has the row of its parent");
    stepped(50u, EMBED_NULL);
    cli_check(stands_at("body", 200, 100) && stands_at("arm", 210, 100) && local_at("arm", 10, 0),
              "a child goes with its parent and keeps its local place");
    cli_check(s_world.xprevious[row_of("arm")] == REDDO2D_FIXED(208), "a child has its place before the step");
    cli_check(begun(s_both, EMBED_NULL), "the world of the two motions begins");
    stepped(10u, EMBED_NULL);
    cli_check(stands_at("arm", 130, 110) && local_at("arm", 10, 10),
              "a child that moves by itself moves with its parent too");
}

static void turns_checked(void)
{
    cli_check(begun(s_turns, EMBED_NULL) && stands_at("hand", 115, 100),
              "a line of parents gives the place of its last row");
    stepped(1u, "Left");
    cli_check(stands_at("arm", 100, 90) && stands_at("hand", 100, 85) &&
                  (s_world.image_angle[row_of("arm")] == REDDO2D_FIXED(90)) &&
                  (s_world.image_angle[row_of("hand")] == REDDO2D_FIXED(120)) &&
                  near(s_world.turn_cosine[row_of("hand")], -32768, 1) &&
                  (s_world.rise_cosine[row_of("hand")] == s_world.turn_cosine[row_of("hand")]) &&
                  (s_world.rise_sine[row_of("hand")] == s_world.turn_sine[row_of("hand")]),
              "a parent that turns takes its children round itself, and each turns with it");
    cli_check(begun(s_turns, EMBED_NULL), "the world of the turns begins again");
    stepped(720u, "Right");
    cli_check((s_world.image_angle[row_of("body")] == REDDO2D_FIXED(360)) && stands_at("arm", 110, 100) &&
                  stands_at("hand", 115, 100) && local_at("arm", 10, 0) && local_at("hand", 5, 0),
              "a whole turn in 720 steps gives each child its place again");
    cli_check(begun(s_spins, EMBED_NULL), "the world of the spin begins");
    stepped(4u, EMBED_NULL);
    stepped(1u, "Left");
    // the arm moves down by 1 before the pass, and the quarter turn takes the way down to the right
    cli_check(stands_at("arm", 105, 90) && local_at("arm", 10, 5),
              "a child that moves in the step of a turn has its own motion first");
}

static void scales_checked(void)
{
    cli_check(begun(s_scales, EMBED_NULL), "the world of the scales begins");
    const unsigned int arm = row_of("arm");
    cli_check(stands_at("arm", 90, 105) && (s_world.image_xscale[arm] == REDDO2D_FIXED(-1)) &&
                  (s_world.image_yscale[arm] == REDDO2D_FIXED(2)) && (s_world.image_angle[arm] == REDDO2D_FIXED(-30)) &&
                  (s_world.image_shear[arm] == 0),
              "a child of a parent that faces left faces left");
    const unsigned int slant = row_of("slant");
    cli_check(stands_at("slant", 220, 105) && near(s_world.image_angle[slant], 1740967, 66) &&
                  near(s_world.image_shear[slant], 2416306, 66),
              "a child with a turn in a wide parent has a skew");
    PhysicsBox box = {0};
    EMBED_CALL(reddo2d_world.boxed, Reddo2dWorldCfg, .world_read = &s_world, .row = slant, .x = 0, .y = 0,
               .box_out = &box);
    // the corners go 8 times the cosine of 45 degrees out, and two times that across
    cli_check(near(box.right, 741455, 32) && near(box.left, -741455, 32) && near(box.bottom, 370728, 32) &&
                  near(box.top, -370728, 32),
              "the box of the mask holds each corner of the skewed square");
    const embed_i32 rise[2] = {s_world.rise_cosine[slant], s_world.rise_sine[slant]};
    s_world.inverse_mass[arm] = 77;
    s_world.inverse_mass[slant] = 77;
    stepped(1u, "Left");
    cli_check((row_of("slant") == (slant - 1u)) && (s_world.rise_cosine[slant - 1u] == rise[0]) &&
                  (s_world.rise_sine[slant - 1u] == rise[1]) && near(s_world.image_shear[slant - 1u], 2416306, 66),
              "a skewed row keeps its skew as a row before it goes");
    stepped(1u, "Up");
    cli_check((s_world.inverse_mass[row_of("arm")] == 0) && (s_world.inverse_mass[row_of("slant")] == 77),
              "a new size of a child takes its mass from its mask again");
    cli_check(stands_at("arm", 130, 115) && (s_world.image_xscale[row_of("arm")] == REDDO2D_FIXED(3)) &&
                  (s_world.image_yscale[row_of("arm")] == REDDO2D_FIXED(6)) &&
                  (s_world.image_angle[row_of("arm")] == REDDO2D_FIXED(30)),
              "a new scale of the parent scales the place and the size of its child");
    stepped(1u, "Down");
    stepped(1u, "Right");
    const unsigned int late = row_of("late");
    cli_check((late == (slant - 1u)) && (s_world.image_shear[late] == 0) && (s_world.rise_cosine[late] == 65536) &&
                  (s_world.rise_sine[late] == 0),
              "a new row in the place of a skewed one has no skew");
}

static void walls_checked(void)
{
    for (unsigned int row = 0u; row < CHECK_TILES; row += 1u)
    {
        s_grid[(row * CHECK_TILES) + 10u] = 1u;
        s_grid_down[(10u * CHECK_TILES) + row] = 1u;
    }
    s_tiles = (PhysicsTiles){.solid = s_grid,
                             .solid_down = s_grid_down,
                             .columns = CHECK_TILES,
                             .rows = CHECK_TILES,
                             .width = REDDO2D_FIXED(16),
                             .height = REDDO2D_FIXED(16)};
    cli_check(begun(s_walls, &s_tiles), "the world of the wall begins");
    stepped(20u, EMBED_NULL);
    cli_check(stands_at("body", 156, 100) && stands_at("arm", 156, 80) && local_at("arm", 0, -20),
              "a wall that stops the parent stops its child with it");
}

static void ends_checked(void)
{
    cli_check(begun(s_ends, EMBED_NULL), "the world of the ends begins");
    stepped(1u, "Up");
    stepped(1u, "Right");
    cli_check((row_of("dust") == REDDO2D_NONE) && (s_world.parent[row_of("part.arm")] == row_of("body")) &&
                  (s_world.parent[row_of("part.hand")] == row_of("part.arm")) && stands_at("part.hand", 122, 100),
              "a parent and its child keep each other as a row before them goes");
    stepped(1u, "Down");
    cli_check((s_world.count == 1u) && (s_world.variable[0][row_of("counter")] == REDDO2D_FIXED(12)),
              "the end of a parent ends each row below it, each with one destroy event");
    const unsigned int part =
        REDDO2D_GAME_INDEX(EMBED_CALL(reddo2d_game.found, Reddo2dGameCfg, .game_read = &s_game, .name = "part"));
    cli_check(s_world.number[part] == 0u, "the number of an object leaves out the children that ended");
    cli_check(begun(s_ends, EMBED_NULL), "the world of the ends begins again");
    stepped(1u, "Left");
    stepped(1u, "Right");
    cli_check((s_world.count == 3u) && stands_at("body", 107, 100) &&
                  (s_world.variable[0][row_of("counter")] == REDDO2D_FIXED(2)),
              "the end of a child ends the rows below it and leaves its parent");
    stepped(1u, "Down");
    cli_check(s_world.variable[0][row_of("counter")] == REDDO2D_FIXED(12), "a parent with no children left ends alone");
}

static void creates_checked(void)
{
    cli_check(begun(s_creates, EMBED_NULL), "the world of the creates begins");
    cli_check(stands_at("body", 108, 104) && stands_at("one", 118, 105) && stands_at("two", 128, 104),
              "a parent that moves as it comes, or as the game begins, takes each child along");
    cli_check(local_at("one", 10, 1) && local_at("two", 20, 0), "a child keeps the local place of its line");
    cli_check(row_of("orphan") == REDDO2D_NONE, "a parent that ends as it comes has no children");
}

static void pushes_checked(void)
{
    cli_check(begun(s_pushes, EMBED_NULL), "the world of the pushes begins");
    stepped(3u, EMBED_NULL);
    cli_check(stands_at("body", 100, 100) && stands_at("arm", 102, 100), "two rows of one tree do not push each other");
    stepped(1u, "Up");
    cli_check(!stands_at("crowd", 104, 100), "a row of another tree is pushed");
}

// the ragdoll of the arm: two points, set by hand
static void puts_checked(void)
{
    static const Reddo2dLive live = {0};
    cli_check(begun(s_turns, EMBED_NULL), "the world of the writes begins");
    const unsigned int body = row_of("body");
    const unsigned int arm = row_of("arm");
    PhysicsRagdoll *const ragdoll = &s_world.ragdolls[0];
    ragdoll->count = 1u;
    ragdoll->x[0] = REDDO2D_FIXED(111);
    ragdoll->y[0] = REDDO2D_FIXED(100);
    ragdoll->x_previous[0] = REDDO2D_FIXED(109);
    ragdoll->y_previous[0] = REDDO2D_FIXED(100);
    s_world.ragdoll[arm] = 0u;
    s_world.ragdoll_live[0] = &live;
    EMBED_CALL(reddo2d_world.put, Reddo2dWorldCfg, .world = &s_world, .row = body, .variable = REDDO2D_VARIABLE_X,
               .value = REDDO2D_FIXED(150));
    cli_check(stands_at("arm", 160, 100) && stands_at("hand", 165, 100) &&
                  (s_world.xprevious[arm] == REDDO2D_FIXED(160)),
              "a write of an editor moves each row below at once, with no way between");
    cli_check((ragdoll->x[0] == REDDO2D_FIXED(161)) && (ragdoll->x_previous[0] == REDDO2D_FIXED(159)),
              "the ragdoll of a child goes along whole and keeps its speed");
    EMBED_CALL(reddo2d_world.put, Reddo2dWorldCfg, .world = &s_world, .row = arm, .variable = REDDO2D_VARIABLE_Y,
               .value = REDDO2D_FIXED(103));
    cli_check(local_at("arm", 10, 3) && stands_at("hand", 165, 103) && stands_at("body", 150, 100),
              "a write to a child changes its local place and moves the rows below it");
    s_world.ragdoll[arm] = REDDO2D_NONE;
    s_world.ragdoll_live[0] = EMBED_NULL;
}

// whether the digest of the world begun from `one` and that of the world begun from `other` are the same
static int digests_same(const char *one, const char *other)
{
    unsigned char digest[2][32];
    const char *const texts[2] = {one, other};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        if (!begun(texts[at], EMBED_NULL))
        {
            return 0;
        }
        EMBED_CALL(reddo2d_world.digest, Reddo2dWorldCfg, .world_read = &s_world, .digest_out = digest[at]);
    }
    return EMBED_CALL(memor.cmp, MemoriaCfg, .src = digest[0], .other = digest[1], .bytes = 32u) == 0;
}

static void digests_checked(void)
{
    cli_check(begun(s_plain, EMBED_NULL) && (s_world.nested == 0u) && (s_world.turns == 0u),
              "a game with no parent runs no pass");
    cli_check(begun(s_nested, EMBED_NULL) && (s_world.turns == 1u), "a game with a parent can turn an instance");
    cli_check(digests_same(s_nested, s_nested) && !digests_same(s_moved, s_nested),
              "the digest holds the parents of a game that has them");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    moves_checked();
    turns_checked();
    scales_checked();
    walls_checked();
    ends_checked();
    creates_checked();
    pushes_checked();
    puts_checked();
    digests_checked();
    return cli_on_check();
}
