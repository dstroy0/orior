// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// game_test.c: the check of the read of a game. The game of game_format.md reads whole with its head, its atlas, its
// map, its objects, its variables, its instance and its rules. An object finds its parent through its chain, and each
// value that it leaves out takes the value of its parent. The variables of an object follow those of its parent.
//
// Each rule holds its event and its object, its conditions and its action, and the rules sort by their event. A name of
// the object of an event is `self`. In an event of the game, the object of the action runs the line. Each refusal
// names its line
#include "../../../../../includes/platform/platform.h"
#include "../../../../../includes/reddo2d/game.h"
#include "../../../../../includes/window/gamepad.h"
#include "../../ui/cli/cli_check.h"

// the cell of the tables of the check, at the alignment of a double
#define CHECK_CELL_DOUBLES (1u << 17u)
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dGame s_game;

// the game of the check, the game of game_format.md
static const char s_text[] = "; the demo of the check\n"
                             "game demo\n"
                             "view 480 270\n"
                             "speed 50\n"
                             "atlas hero hero.atlas\n"
                             "map level1 level1.tmx\n"
                             "object actor depth 0 gravity 0.5\n"
                             "object hero.player sprite_index hero.idle\n"
                             "object actor.hero sprite_index hero.walk mask_index hero.box depth -2\n"
                             "variable hero.player health 3\n"
                             "variable actor lives 2\n"
                             "variable actor.hero health 5\n"
                             "variable actor.hero lives 4\n"
                             "object enemy sprite_index hero.enemy\n"
                             "instance hero.player 40 200\n"
                             "create.hero.player self.alarm.0.set(s 2)\n"
                             "key.Left.down hero.player.x.add(px -2)\n"
                             "key.Left.pressed hero.player.sprite_index.set(hero.walk)\n"
                             "key.Left.pressed hero.player.image_xscale.set(-1)\n"
                             "pad.dpleft.down hero.player.x.add(px -2)\n"
                             "collision.hero.player.enemy self.health.add(-1)\n"
                             "step.hero.player self.health.below(1) self.destroy\n"
                             "animation_end.hero.player self.sprite_index.set(hero.idle)\n"
                             "create view.follow(hero.player)\n"
                             "alarm.3.actor.hero instance.create(enemy px 8 -4)\n"
                             "step enemy.number.below(2) hero.player.direction.set(rad 1)\n";

// the length of a terminated text of the check, a few thousand bytes at most
static unsigned int length_of(const char *text)
{
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 16384u);
}

// the text read into the game of the check: the answer, with the line of a refusal into `line`
static unsigned int read_of(const char *text, unsigned int *line)
{
    Reddo2dGameCounts counts;
    *line = 0u;
    const unsigned int counted = EMBED_CALL(reddo2d_game.counted, Reddo2dGameCfg, .text = text,
                                            .length = length_of(text), .counts_out = &counts);
    if (counted != REDDO2D_READ)
    {
        return counted;
    }
    if (EMBED_CALL(reddo2d_game.bytes, Reddo2dGameCfg, .counts = &counts) > sizeof(s_cell))
    {
        return REDDO2D_NO_CELL;
    }
    EMBED_CALL(reddo2d_game.laid, Reddo2dGameCfg, .counts = &counts, .cell = s_cell, .game = &s_game);
    return EMBED_CALL(reddo2d_game.read, Reddo2dGameCfg, .text = text, .length = length_of(text), .game = &s_game,
                      .owner = g_cli_view_owner, .line_out = line);
}

// whether the terminated texts are the same
static int same(const char *one, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one, .other = other, .cap = 4096u);
}

// the object that `name` names
static const Reddo2dObject *object_of(const char *name)
{
    const unsigned int place = EMBED_CALL(reddo2d_game.found, Reddo2dGameCfg, .game_read = &s_game, .name = name);
    return &s_game.objects[REDDO2D_GAME_INDEX(place)];
}

// the index of the object that `name` names
static unsigned int index_of(const char *name)
{
    return REDDO2D_GAME_INDEX(EMBED_CALL(reddo2d_game.found, Reddo2dGameCfg, .game_read = &s_game, .name = name));
}

// the name of the variable in the place `slot` of the object `name`
static const char *variable_of(const char *name, unsigned int slot)
{
    return s_game.variables[object_of(name)->variable[slot]].name;
}

// the first rule of the event `event` whose object is `object`
static const Reddo2dRule *rule_of(unsigned int event, unsigned int object)
{
    for (unsigned int at = 0u; at < s_game.count.rules; at += 1u)
    {
        if ((s_game.rules[at].event == event) && (s_game.rules[at].object == object))
        {
            return &s_game.rules[at];
        }
    }
    return &s_game.rules[0];
}

static void head_checked(void)
{
    unsigned int line = 0u;
    cli_check(read_of(s_text, &line) == REDDO2D_READ, "the game of the format reads whole");
    cli_check(same(s_game.name, "demo") && (s_game.view_width == 480u) && (s_game.view_height == 270u) &&
                  (s_game.speed == 50u),
              "the head gives the name, the view and the speed");
    cli_check((s_game.count.atlases == 1u) && same(s_game.atlases[0].name, "hero") &&
                  same(s_game.atlases[0].path, "hero.atlas") && (s_game.count.maps == 1u) &&
                  same(s_game.maps[0].path, "level1.tmx"),
              "an atlas and a map keep their names and their paths");
    cli_check((s_game.count.placements == 1u) && (s_game.placements[0].object == index_of("hero.player")) &&
                  (s_game.placements[0].x == REDDO2D_FIXED(40)) && (s_game.placements[0].y == REDDO2D_FIXED(200)),
              "an instance finds its object and keeps its place in 16.16");
}

static void objects_checked(void)
{
    const Reddo2dObject *const actor = object_of("actor");
    const Reddo2dObject *const hero = object_of("actor.hero");
    const Reddo2dObject *const player = object_of("hero.player");
    cli_check((actor->parent == REDDO2D_NONE) && (hero->parent == index_of("actor")) &&
                  (player->parent == REDDO2D_NONE),
              "an object finds its parent through the longest front of its chain");
    cli_check((actor->value[REDDO2D_OBJECT_GRAVITY] == (REDDO2D_FIXED(1) / 2)) &&
                  (hero->value[REDDO2D_OBJECT_GRAVITY] == (REDDO2D_FIXED(1) / 2)) &&
                  (hero->value[REDDO2D_OBJECT_DEPTH] == REDDO2D_FIXED(-2)),
              "a value that an object leaves out takes the value of its parent");
    cli_check((player->value[REDDO2D_OBJECT_VISIBLE] == REDDO2D_FIXED(1)) &&
                  (player->value[REDDO2D_OBJECT_IMAGE_ALPHA] == REDDO2D_FIXED(1)) &&
                  (player->value[REDDO2D_OBJECT_GRAVITY_DIRECTION] == REDDO2D_FIXED(270)),
              "an object with no parent takes the defaults");
    cli_check(same(player->sprite, "hero.idle") && same(player->mask, "") && same(hero->mask, "hero.box"),
              "an object keeps its sprite and its mask");
    cli_check((player->variables == 1u) && same(variable_of("hero.player", 0u), "health"),
              "an object holds its own variable");
    cli_check((actor->variables == 1u) && (hero->variables == 2u) && same(variable_of("actor.hero", 0u), "lives") &&
                  same(variable_of("actor.hero", 1u), "health") &&
                  (s_game.variables[hero->variable[0]].value == REDDO2D_FIXED(4)),
              "the variables of an object follow those of its parent, and a name of its parent takes a new value");
}

static void rules_checked(void)
{
    const unsigned int player = index_of("hero.player");
    cli_check(s_game.count.rules == 11u, "each line of an event is a rule");
    unsigned int sorted = 1u;
    for (unsigned int at = 1u; at < s_game.count.rules; at += 1u)
    {
        sorted &= (s_game.rules[at - 1u].event <= s_game.rules[at].event) ? 1u : 0u;
    }
    cli_check(sorted == 1u, "the rules sort by their event");
    const Reddo2dRule *const create = rule_of(REDDO2D_EVENT_CREATE, player);
    cli_check((create->action.target == REDDO2D_TARGET_SELF) && (create->action.verb == REDDO2D_VERB_SET) &&
                  (create->action.variable == REDDO2D_VARIABLE_ALARM) && (create->action.unit == REDDO2D_UNIT_S) &&
                  (create->action.value[0] == REDDO2D_FIXED(2)),
              "an alarm sets through `alarm.<n>.set`, with the unit of its time");
    const Reddo2dRule *const step = rule_of(REDDO2D_EVENT_STEP, player);
    cli_check((step->conditions == 1u) && (step->condition[0].verb == REDDO2D_VERB_BELOW) &&
                  (step->condition[0].variable == REDDO2D_VARIABLE_OWN) && (step->action.verb == REDDO2D_VERB_DESTROY),
              "a step of an object holds its condition on its own variable, then its action");
    const Reddo2dRule *const hit = rule_of(REDDO2D_EVENT_COLLISION, player);
    cli_check((hit->other == index_of("enemy")) && (hit->action.target == REDDO2D_TARGET_SELF) &&
                  (hit->action.verb == REDDO2D_VERB_ADD) && (hit->action.value[0] == REDDO2D_FIXED(-1)),
              "a collision finds its two objects");
    const Reddo2dRule *const follow = rule_of(REDDO2D_EVENT_CREATE, REDDO2D_NONE);
    cli_check((follow->action.target == REDDO2D_TARGET_GAME) && (follow->action.verb == REDDO2D_VERB_VIEW_FOLLOW) &&
                  (follow->action.object == player) && (follow->subject == REDDO2D_NONE),
              "an action of the game names its object");
    const Reddo2dRule *const alarm = rule_of(REDDO2D_EVENT_ALARM, index_of("actor.hero"));
    cli_check((alarm->detail == 3u) && (alarm->action.verb == REDDO2D_VERB_INSTANCE_CREATE) &&
                  (alarm->action.object == index_of("enemy")) && (alarm->action.value[0] == REDDO2D_FIXED(8)) &&
                  (alarm->action.value[1] == REDDO2D_FIXED(-4)),
              "an alarm of an object creates an instance at its place");
    const Reddo2dRule *const steps = rule_of(REDDO2D_EVENT_STEP, REDDO2D_NONE);
    cli_check((steps->subject == player) && (steps->action.target == REDDO2D_TARGET_SELF) &&
                  (steps->condition[0].target == REDDO2D_TARGET_OBJECT) &&
                  (steps->condition[0].variable == REDDO2D_VARIABLE_NUMBER) &&
                  (steps->action.value[0] > REDDO2D_FIXED(57)) && (steps->action.value[0] < REDDO2D_FIXED(58)),
              "in an event of the game, the object of the action runs the line, and a turn in radians goes as degrees");
    unsigned int keys = 0u;
    unsigned int pads = 0u;
    for (unsigned int at = 0u; at < s_game.count.rules; at += 1u)
    {
        const Reddo2dRule *const rule = &s_game.rules[at];
        keys += ((rule->event == REDDO2D_EVENT_KEY) && same(rule->key, "Left")) ? 1u : 0u;
        pads +=
            ((rule->event == REDDO2D_EVENT_PAD) && (rule->detail == GUI_GAMEPAD_LEFT) && (rule->state == REDDO2D_DOWN))
                ? 1u
                : 0u;
    }
    cli_check((keys == 3u) && (pads == 1u), "a key keeps its name, and a button of a pad its place");
}

// whether the text is a refusal of `answer` at the line `line`
static int refused(const char *text, unsigned int answer, unsigned int line)
{
    unsigned int at = 0u;
    return (read_of(text, &at) == answer) && (at == line) && (s_game.count.objects == 0u);
}

static void refusals_checked(void)
{
    cli_check(refused("object a\n", REDDO2D_NO_HEAD, 1u), "a statement before the head is a refusal at its line");
    cli_check(refused("game g\nspeed 0\n", REDDO2D_RANGE, 2u), "a speed of 0 is a refusal");
    cli_check(refused("game g\nobject a\nobject a\n", REDDO2D_TWICE, 3u), "a name that comes twice is a refusal");
    cli_check(refused("game g\nobject a size 2\n", REDDO2D_UNKNOWN, 2u), "an unknown key is a refusal");
    cli_check(refused("game g\nobject a image_xscale 2\n", REDDO2D_RANGE, 2u),
              "a scale other than 1 or -1 is a refusal");
    cli_check(refused("game g\nobject self.a\n", REDDO2D_UNKNOWN, 2u), "a word of the game for an object is a refusal");
    cli_check(refused("game g\nobject a.b\nobject a\n", REDDO2D_NAME_UNKNOWN, 2u),
              "an object before its parent is a refusal");
    cli_check(refused("game g\nobject a sprite_index b.c\n", REDDO2D_NAME_UNKNOWN, 2u),
              "a sprite of no atlas is a refusal");
    cli_check(refused("game g\nvariable a h 1\n", REDDO2D_NAME_UNKNOWN, 2u), "a variable of no object is a refusal");
    cli_check(refused("game g\nobject a\nvariable a x 1\n", REDDO2D_UNKNOWN, 3u),
              "a variable with the name of a variable of the world is a refusal");
    cli_check(refused("game g\nobject a\nvariable a h 1\nvariable a h 2\n", REDDO2D_TWICE, 4u),
              "a variable that comes twice on one object is a refusal");
    cli_check(refused("game g\nobject a\njump.a a.destroy\n", REDDO2D_UNKNOWN, 3u), "an unknown event is a refusal");
    cli_check(refused("game g\nobject a\nstep.b a.destroy\n", REDDO2D_NAME_UNKNOWN, 3u),
              "an event of no object is a refusal");
    cli_check(refused("game g\nobject a\nstep.a self.h.add(1)\n", REDDO2D_NAME_UNKNOWN, 3u),
              "a variable that the object does not have is a refusal");
    cli_check(refused("game g\nobject a\nstep.a other.destroy\n", REDDO2D_NAME_UNKNOWN, 3u),
              "`other` outside a collision is a refusal");
    cli_check(refused("game g\nobject a\nstep self.destroy\n", REDDO2D_NAME_UNKNOWN, 3u),
              "`self` in an event of the game with no object is a refusal");
    cli_check(refused("game g\nobject a\nstep.a self.x.add(deg 1)\n", REDDO2D_UNKNOWN, 3u),
              "a unit that the variable does not take is a refusal");
    cli_check(refused("game g\nobject a\nstep.a self.x.below(1)\n", REDDO2D_UNKNOWN, 3u),
              "a condition in the place of the action is a refusal");
    cli_check(refused("game g\nobject a\nstep.a\n", REDDO2D_WORD_COUNT, 3u),
              "a line with no action is a refusal");
    cli_check(refused("game g\nobject a\nkey.Left.held a.destroy\n", REDDO2D_UNKNOWN, 3u),
              "an unknown state of a key is a refusal");
    cli_check(refused("game g\nobject a\npad.z.down a.destroy\n", REDDO2D_UNKNOWN, 3u),
              "an unknown button is a refusal");
    cli_check(refused("game g\nobject a\nstep.a self.x.add(99999)\n", REDDO2D_RANGE, 3u),
              "a number past 16.16 is a refusal");
    cli_check(refused("game g\nobject a\ncreate room.goto(nowhere)\n", REDDO2D_NAME_UNKNOWN, 3u),
              "a room of no map is a refusal");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)cli_pool_made(CLI_POOL_BYTES);
    head_checked();
    objects_checked();
    rules_checked();
    refusals_checked();
    return cli_on_check();
}
