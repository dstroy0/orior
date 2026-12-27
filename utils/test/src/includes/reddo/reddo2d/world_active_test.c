// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// world_active_test.c: the check of the instances that are not active. An instance that is not active stays in the
// world with its values. It runs no event, it does not move, its alarms wait, and it touches nothing. Each instance
// below it is not active either, and each keeps its own `active_self`.
//
// The create event of an instance waits until the instance is active for the first time. An instance that never was
// active ends with no destroy event. `number` counts the active instances alone. A rule that names an object reaches
// its active instances, and a rule that writes `active_self` reaches each of them
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/world.h"
#include "../../../ui/cli/cli_check.h"

// the cell of the tables of the game of the check, at the alignment of a double
#define CHECK_CELL_DOUBLES (1u << 16u)
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dGame s_game;
static Reddo2dWorld s_world;

// a square of 8 pixels round its origin, of 4 frames
static const Reddo2dSprite s_sprites[1] = {{"a.box", 4u, REDDO2D_FIXED(1), REDDO2D_FIXED(-4), REDDO2D_FIXED(-4),
                                            REDDO2D_FIXED(4), REDDO2D_FIXED(4), EMBED_NULL, EMBED_NULL, EMBED_NULL}};

// A mark that counts the events of the others, and a door that is not active at the start. The door moves, falls,
// turns its frames and has an alarm. A makes it active, and B makes it not active. C ends it
static const char s_door[] =
    "game door\natlas a a.atlas\nobject mark\nvariable mark creates 0\nvariable mark destroys 0\n"
    "variable mark steps 0\nvariable mark alarms 0\nvariable mark touches 0\nvariable mark counted 0\n"
    "object door sprite_index a.box hspeed 2 gravity 1\nobject wall sprite_index a.box\n"
    "instance mark 0 0\ninstance door 20 20 active_self false\ninstance wall 20 20\n"
    "create.door mark.creates.add(1)\ncreate.door self.alarm.0.set(3)\ndestroy.door mark.destroys.add(1)\n"
    "step.door mark.steps.add(1)\nalarm.0.door mark.alarms.add(1)\ncollision.door.wall mark.touches.add(1)\n"
    "collision.wall.door mark.touches.add(1)\nstep.mark door.number.equal(1) self.counted.set(1)\n"
    "step.mark door.number.equal(0) self.counted.set(0)\n"
    "key.A.pressed door.active_self.set(true)\nkey.B.pressed door.active_self.set(false)\nkey.C.pressed door.destroy\n"
    "key.D.pressed door.x.add(100)\nkey.E.pressed mark.x.set(door.x)\n";

// A body with an arm in it and a hand in the arm. A and B write the `active_self` of the body, and C and D that of the
// arm. E takes the hand out of the arm, and F puts the free row into the arm. G ends the body
static const char s_tree[] =
    "game tree\nobject mark\nvariable mark creates 0\nvariable mark destroys 0\n"
    "object body\nobject arm\nobject hand\nobject free\n"
    "instance mark 0 0\ninstance body 100 100 name body active_self false\ninstance arm 10 5 parent body name arm\n"
    "instance hand 1 1 parent arm\ninstance free 50 60\n"
    "create.hand mark.creates.add(1)\ndestroy.hand mark.destroys.add(1)\n"
    "key.A.pressed body.active_self.set(true)\nkey.B.pressed body.active_self.set(false)\n"
    "key.C.pressed arm.active_self.set(true)\nkey.D.pressed arm.active_self.set(false)\n"
    "key.E.pressed hand.parent.set(none)\nkey.F.pressed free.parent.set(arm)\nkey.G.pressed body.destroy\n";

// A body whose arm is not active, and which A ends
static const char s_silent[] =
    "game silent\nobject mark\nvariable mark destroys 0\nobject body\nobject arm\ninstance mark 0 0\n"
    "instance body 100 100 name body\ninstance arm 10 5 parent body active_self false\n"
    "destroy.arm mark.destroys.add(1)\ndestroy.body mark.destroys.add(10)\nkey.A.pressed body.destroy\n";

// An object that is not active, with two objects below it, the last one active. A creates an instance of the first, and
// B writes the `active_self` of each instance of the three
static const char s_objects[] =
    "game objects\nobject mark\nvariable mark creates 0\nobject ghost active_self false\nobject ghost.child\n"
    "object ghost.awake active_self true\ninstance mark 0 0\ninstance ghost.child 1 1\ninstance ghost.awake 2 2\n"
    "create.ghost mark.creates.add(1)\ncreate.ghost.child mark.creates.add(10)\ncreate.ghost.awake "
    "mark.creates.add(100)\n"
    "key.A.pressed instance.create(ghost 5 5)\nkey.B.pressed ghost.active_self.set(true)\n";

// A body with an arm in it, and a free row past them that moves. With A, the arm stops its body and then leaves it.
// With B, it leaves with its local values. With C, the body stops and then takes the free row in. With D, the arm ends
// in the step where its body stops
static const char s_events[] =
    "game events\nobject body\nvariable body asks 0\nobject arm\nvariable arm asks 0\nobject free hspeed 3\nobject "
    "hand\n"
    "instance body 100 100 name body\ninstance arm 10 5 parent body\ninstance free 50 60\n"
    "instance hand 1 1 parent body\n"
    "key.A.pressed arm.asks.set(1)\nkey.B.pressed arm.asks.set(2)\nkey.C.pressed body.asks.set(1)\n"
    "step.arm self.asks.above(0) body.active_self.set(false)\nstep.arm self.asks.equal(1) self.parent.set(none)\n"
    "step.arm self.asks.equal(2) self.parent.set(none local)\n"
    "step.body self.asks.equal(1) self.active_self.set(false)\nstep.body self.asks.equal(1) free.parent.set(self)\n"
    "key.D.pressed arm.destroy\nkey.D.pressed body.active_self.set(false)\n";

// Two boxes that push each other apart, where the first one is not active. The view follows the first active box. A
// makes the first box active
static const char s_pushes[] = "game pushes\nview 64 64\natlas a a.atlas\nobject box sprite_index a.box pushbox 8\n"
                               "instance box 40 100 active_self false\ninstance box 42 100\n"
                               "create view.follow(box)\nkey.A.pressed box.active_self.set(true)\n";

// a doll with a ragdoll, which is not active
static const char s_dolls[] = "game dolls\natlas a a.atlas\nobject doll sprite_index a.box ragdoll true\n"
                              "instance doll 40 100 active_self false\n";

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

// one step of the world
static void stepped(void)
{
    (void)EMBED_CALL(reddo2d_world.stepped, Reddo2dWorldCfg, .world = &s_world);
}

// one step of the world with the key `key` down
static void pressed(const char *key)
{
    EMBED_CALL(reddo2d_world.keyed, Reddo2dWorldCfg, .world = &s_world, .name = key, .down = 1u);
    stepped();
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

// whether the first row of `object` is in the world and active
static int active(const char *object)
{
    const unsigned int row = row_of(object);
    return (row != REDDO2D_NONE) && REDDO2D_ACTIVE(s_world.flags[row]);
}

// the variable `slot` of the mark, a whole number. The mark is the first row
static int marked(unsigned int slot)
{
    return (int)(s_world.variable[slot][0] / REDDO2D_FIXED(1));
}

static void waits_checked(void)
{
    cli_check(begun(s_door), "the world of the door begins");
    const unsigned int door = row_of("door");
    cli_check(!active("door") && active("wall") && (s_world.count == 3u), "an instance comes not active");
    cli_check(marked(0u) == 0, "the create event of an instance that is not active waits");
    for (unsigned int step = 0u; step < 5u; step += 1u)
    {
        stepped();
    }
    cli_check((s_world.x[door] == REDDO2D_FIXED(20)) && (s_world.y[door] == REDDO2D_FIXED(20)) &&
                  (s_world.vspeed[door] == 0),
              "an instance that is not active does not move or fall");
    cli_check(s_world.image_index[door] == 0, "an instance that is not active stays at its frame");
    cli_check((marked(2u) == 0) && (marked(4u) == 0), "it runs no step event, and it touches nothing");
    cli_check(marked(5u) == 0, "number leaves it out");
    pressed("D");
    pressed("E");
    cli_check((s_world.x[door] == REDDO2D_FIXED(20)) && (s_world.x[0] == 0),
              "a rule that names an object does not reach its instances that are not active");
    pressed("A");
    cli_check(active("door") && (marked(0u) == 1) && (marked(2u) == 1) && (marked(4u) == 2),
              "a rule makes it active, and its create event runs before its first step");
    cli_check((s_world.x[door] == REDDO2D_FIXED(22)) && (marked(5u) == 1), "it moves and it counts from that step");
}

static void pauses_checked(void)
{
    cli_check(begun(s_door), "the world of the pauses begins");
    const unsigned int door = row_of("door");
    pressed("A");
    const embed_i32 x = s_world.x[door];
    const embed_i32 alarm = s_world.alarm[0][door];
    const embed_i32 index = s_world.image_index[door];
    pressed("B");
    stepped();
    stepped();
    cli_check(!active("door") && (s_world.x[door] == x) && (s_world.alarm[0][door] == alarm - 1) &&
                  (s_world.image_index[door] == index) && (marked(2u) == 1) && (marked(3u) == 0),
              "an instance that stops waits with its place, its alarm and its frame");
    pressed("A");
    cli_check((marked(0u) == 1) && (marked(2u) == 2), "an instance that is active again has no second create event");
    for (unsigned int step = 0u; step < 3u; step += 1u)
    {
        stepped();
    }
    cli_check(marked(3u) == 1, "its alarm goes on from where it was");
    pressed("B");
    pressed("C");
    cli_check((row_of("door") == door) && (marked(1u) == 0), "destroy of an object leaves those that are not active");
    EMBED_CALL(reddo2d_world.put, Reddo2dWorldCfg, .world = &s_world, .row = door, .variable = REDDO2D_VARIABLE_ACTIVE,
               .value = REDDO2D_FIXED(1));
    cli_check(active("door"), "a write of an editor makes an instance active");
    pressed("C");
    cli_check((row_of("door") == REDDO2D_NONE) && (marked(1u) == 1), "the active instance goes with its destroy event");
}

static void tree_checked(void)
{
    cli_check(begun(s_tree), "the world of the tree begins");
    cli_check(!active("body") && !active("arm") && !active("hand") && active("free"),
              "each instance below one that is not active is not active");
    pressed("A");
    cli_check(active("body") && active("arm") && active("hand") && (marked(0u) == 1),
              "each instance below goes active with it, with its create event");
    pressed("D");
    cli_check(active("body") && !active("arm") && !active("hand"), "an arm that stops takes its hand along");
    pressed("B");
    pressed("A");
    cli_check(active("body") && !active("arm") && !active("hand"), "the arm keeps its own active as its body changes");
    pressed("F");
    cli_check(active("free") && (s_world.children[row_of("arm")] == 1u),
              "a rule finds no arm that is not active for a parent");
    pressed("C");
    cli_check(active("arm") && active("hand"), "the arm goes active again");
}

static void parents_checked(void)
{
    cli_check(begun(s_tree), "the world of the parents begins");
    pressed("A");
    pressed("F");
    pressed("B");
    cli_check(!active("free") && (s_world.parent[row_of("free")] == row_of("arm")),
              "a row that got a parent stops with it");
    cli_check(s_world.number[s_world.object[row_of("free")]] == 0u, "the count of its object follows");
    cli_check(begun(s_tree), "the world of the end begins");
    pressed("A");
    pressed("E");
    pressed("B");
    cli_check(active("hand") && !active("arm"), "a row that left its parent stays active");
    cli_check(begun(s_tree), "the world of the written body begins");
    EMBED_CALL(reddo2d_world.put, Reddo2dWorldCfg, .world = &s_world, .row = row_of("body"),
               .variable = REDDO2D_VARIABLE_ACTIVE, .value = REDDO2D_FIXED(1));
    cli_check(marked(0u) == 1, "a write of an editor runs the create event of the rows below too");
    pressed("G");
    cli_check((s_world.count == 2u) && (marked(1u) == 1), "the tree ends with its destroy events");
    cli_check(begun(s_silent), "the world of the silent end begins");
    pressed("A");
    cli_check((s_world.count == 1u) && (marked(0u) == 10) && (s_world.number[1] == 0u) && (s_world.number[2] == 0u),
              "an instance that never was active ends with no destroy event, and it leaves the counts at 0");
}

static void objects_checked(void)
{
    cli_check(begun(s_objects), "the world of the objects begins");
    cli_check(!active("ghost.child") && active("ghost.awake") && (marked(0u) == 100),
              "an instance takes active from its object, and an object from its parent");
    cli_check((s_world.number[1] == 1u) && (s_world.number[2] == 0u) && (s_world.number[3] == 1u),
              "the count of an object has its active instances alone from the start");
    pressed("A");
    cli_check(!active("ghost") && (s_world.count == 4u) && (marked(0u) == 100),
              "a rule creates an instance of an object that is not active, with no create event");
    pressed("B");
    cli_check(active("ghost") && active("ghost.child") && (marked(0u) == 111),
              "a rule makes each instance of an object and of its children active");
}

// the count of the instances of `object` that a condition of a rule reads
static unsigned int counted(const char *object)
{
    return s_world.number[REDDO2D_GAME_INDEX(
        EMBED_CALL(reddo2d_game.found, Reddo2dGameCfg, .game_read = &s_game, .name = object))];
}

// a parent that stops in the event that also changes a parent
static void events_checked(void)
{
    cli_check(begun(s_events), "the world of the events begins");
    pressed("A");
    cli_check(!active("body") && active("arm") && (s_world.parent[row_of("arm")] == REDDO2D_NONE),
              "a row that leaves the parent that stopped in the same event is active");
    cli_check(s_world.x[row_of("free")] == REDDO2D_FIXED(53), "a row after one that is not active moves");
    cli_check(begun(s_events), "the world of the local values begins");
    pressed("B");
    cli_check(!active("body") && active("arm"), "with local too, a row that leaves such a parent is active");
    cli_check(begun(s_events), "the world of the taken row begins");
    pressed("C");
    cli_check(!active("body") && !active("free") && (counted("free") == 0u) &&
                  (s_world.parent[row_of("free")] == row_of("body")),
              "a row that goes into a parent that stopped in the same event stops too");
    cli_check(begun(s_events), "the world of the ended arm begins");
    pressed("D");
    cli_check((row_of("arm") == REDDO2D_NONE) && (counted("arm") == 0u) && (counted("body") == 0u),
              "a row that ended in the step leaves the count one time");
}

// what an instance that is not active leaves alone: the push of two boxes, the view, its blend and its ragdoll
static void others_checked(void)
{
    cli_check(begun(s_pushes), "the world of the pushes begins");
    stepped();
    cli_check((s_world.x[0] == REDDO2D_FIXED(40)) && (s_world.x[1] == REDDO2D_FIXED(42)),
              "an instance that is not active pushes nothing");
    cli_check(s_world.view_x == REDDO2D_FIXED(10), "the view follows the first active instance of its object");
    s_world.blend_ticks[0] = 5;
    s_world.blend_ticks[1] = 5;
    stepped();
    cli_check((s_world.blend_ticks[0] == 5) && (s_world.blend_ticks[1] == 4),
              "the blend of an instance that is not active waits");
    pressed("A");
    cli_check((s_world.x[0] < REDDO2D_FIXED(40)) && (s_world.x[1] > REDDO2D_FIXED(42)),
              "the active boxes push each other apart");
    static Reddo2dLiveRig rig;
    static Reddo2dLive live;
    static Reddo2dSprite sprite;
    rig.points = 1u;
    live.rig = &rig;
    sprite = s_sprites[0];
    sprite.live = &live;
    cli_check(begun(s_dolls) && (s_world.ragdoll[0] == 0u), "the world of the ragdoll begins");
    s_world.sprites = &sprite;
    s_world.ragdoll_live[0] = &live;
    stepped();
    cli_check(s_world.ragdoll_live[0] == EMBED_NULL,
              "the ragdoll of an instance that is not active starts again after it");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    waits_checked();
    pauses_checked();
    tree_checked();
    parents_checked();
    objects_checked();
    events_checked();
    others_checked();
    return cli_on_check();
}
