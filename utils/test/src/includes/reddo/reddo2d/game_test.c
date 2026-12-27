// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_test.c: the check of the read of a game. The game of game_format.md reads whole with its head, its atlas, its
// map, its objects, its variables, its instance and its rules. An object finds its parent through its chain, and each
// value that it leaves out takes the value of its parent. The variables of an object follow those of its parent.
//
// Each rule holds its event and its object, its conditions and its action, and the rules sort by their event. A name of
// the object of an event is `self`. In an event of the game, the object of the action runs the line. A `tilemap` holds
// its map, its layer and its keys. Each refusal names its line
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/game.h"
#include "../../../../../../includes/window/gamepad.h"
#include "../../../ui/cli/cli_check.h"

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
                             "object actor depth 0 gravity 0.5 image_blend ff4080\n"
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
    if (EMBED_CALL(reddo2d_game.bytes, Reddo2dGameCfg, .counts = &counts) > EMBED_SIZEOF(s_cell))
    {
        return REDDO2D_NO_CELL;
    }
    EMBED_CALL(reddo2d_game.laid, Reddo2dGameCfg, .counts = &counts, .cell = s_cell, .game = &s_game);
    return EMBED_CALL(reddo2d_game.read, Reddo2dGameCfg, .text = text, .length = length_of(text), .game = &s_game,
                      .owner = g_view_owner, .line_out = line);
}

// whether the terminated texts are the same
static int same(const char *one, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one, .cap = 4096u, .other = other);
}

// whether the text at `at` begins with the terminated `word`
static int same_bytes(const char *at, const char *word)
{
    return EMBED_CALL(memor.cmp, MemoriaCfg, .src = at, .other = word, .bytes = length_of(word)) == 0;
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

// the value `value` of the instance `at` at the start of the game
static embed_i32 placed_of(unsigned int at, unsigned int value)
{
    return s_game.placements[at].value[value];
}

// An instance takes each value that its line does not give from its object
static void placements_checked(void)
{
    unsigned int line = 0u;
    cli_check(read_of("game g\nobject a depth 7 image_xscale 3 image_alpha 0.5\nobject a.b image_angle 30\n"
                      "instance a 1 2 image_xscale -2 image_yscale 0.5 image_angle 90 depth -4 visible false "
                      "active_self false\n"
                      "instance a.b 3 4 image_alpha 0.25 image_speed 2\n",
                      &line) == REDDO2D_READ,
              "the keys of an instance line read");
    cli_check((placed_of(0u, REDDO2D_PLACEMENT_IMAGE_XSCALE) == REDDO2D_FIXED(-2)) &&
                  (placed_of(0u, REDDO2D_PLACEMENT_IMAGE_YSCALE) == REDDO2D_FIXED(1) / 2) &&
                  (placed_of(0u, REDDO2D_PLACEMENT_IMAGE_ANGLE) == REDDO2D_FIXED(90)) &&
                  (placed_of(0u, REDDO2D_PLACEMENT_DEPTH) == REDDO2D_FIXED(-4)) &&
                  (placed_of(0u, REDDO2D_PLACEMENT_VISIBLE) == 0) && (placed_of(0u, REDDO2D_PLACEMENT_ACTIVE) == 0),
              "an instance keeps each value of its line");
    cli_check((placed_of(1u, REDDO2D_PLACEMENT_IMAGE_XSCALE) == REDDO2D_FIXED(3)) &&
                  (placed_of(1u, REDDO2D_PLACEMENT_IMAGE_ANGLE) == REDDO2D_FIXED(30)) &&
                  (placed_of(1u, REDDO2D_PLACEMENT_IMAGE_ALPHA) == REDDO2D_FIXED(1) / 4) &&
                  (placed_of(1u, REDDO2D_PLACEMENT_IMAGE_SPEED) == REDDO2D_FIXED(2)) &&
                  (placed_of(1u, REDDO2D_PLACEMENT_DEPTH) == REDDO2D_FIXED(7)) &&
                  (placed_of(1u, REDDO2D_PLACEMENT_VISIBLE) != 0) && (placed_of(1u, REDDO2D_PLACEMENT_ACTIVE) != 0),
              "each other value comes from its object, which has it from its parent");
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
    cli_check((actor->value[REDDO2D_OBJECT_IMAGE_BLEND] == 0x00ff4080) &&
                  (hero->value[REDDO2D_OBJECT_IMAGE_BLEND] == 0x00ff4080) &&
                  (player->value[REDDO2D_OBJECT_IMAGE_BLEND] == 0x00ffffff),
              "a tint keeps its color, a child takes the tint of its parent, and the default tint is white");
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
        pads += ((rule->event == REDDO2D_EVENT_PAD) && (rule->detail == GAMEPAD_LEFT) && (rule->state == REDDO2D_DOWN))
                    ? 1u
                    : 0u;
    }
    cli_check((keys == 3u) && (pads == 1u), "a key keeps its name, and a button of a pad its place");
}

// the game of the check of the values from variables, the multiply, the relative make, one pad and the health bar
static const char s_grown[] = "game g\n"
                              "object a\n"
                              "object b\n"
                              "variable a h 1\n"
                              "step.a self.hspeed.set(self.vspeed)\n"
                              "step.a self.x.multiply(-0.5)\n"
                              "collision.a.b self.hspeed.add(other.hspeed)\n"
                              "step.a self.h.below(b.x) self.destroy\n"
                              "pad.1.dpleft.down a.x.add(px 1)\n"
                              "pad.a.down a.x.add(px 1)\n"
                              "step.a instance.create(b relative px 8 -4)\n"
                              "step.a skeleton_bone_state_set(a.foot relative px 12 -3)\n"
                              "draw_gui.a draw_healthbar(self.h px 4 4 104 12)\n"
                              "draw_gui draw_healthbar(50 4 20 104 28)\n";

// the first rule whose action has the verb `verb`, EMBED_NULL where none
static const Reddo2dRule *verb_of(unsigned int verb)
{
    for (unsigned int at = 0u; at < s_game.count.rules; at += 1u)
    {
        if (s_game.rules[at].action.verb == verb)
        {
            return &s_game.rules[at];
        }
    }
    return EMBED_NULL;
}

static void grown_checked(void)
{
    unsigned int line = 0u;
    const unsigned int answer = read_of(s_grown, &line);
    cli_check(answer == REDDO2D_READ, "a game of values from variables, a relative make, one pad and a bar reads");
    if (answer != REDDO2D_READ)
    {
        return;
    }
    const unsigned int a = index_of("a");
    const unsigned int b = index_of("b");
    const Reddo2dRule *const set = verb_of(REDDO2D_VERB_SET);
    cli_check((set != EMBED_NULL) && (set->action.source == REDDO2D_SOURCE_SELF) && (set->action.source_object == a) &&
                  (set->action.source_variable == REDDO2D_VARIABLE_VSPEED),
              "a value of `self` names the variable of the object of the event");
    const Reddo2dRule *const multiply = verb_of(REDDO2D_VERB_MULTIPLY);
    cli_check((multiply != EMBED_NULL) && (multiply->action.source == REDDO2D_SOURCE_NUMBER) &&
                  (multiply->action.value[0] == -(REDDO2D_FIXED(1) / 2)),
              "a multiply takes a number with no unit");
    const Reddo2dRule *const bone = verb_of(REDDO2D_VERB_SKELETON_BONE_STATE_SET);
    cli_check((bone != EMBED_NULL) && (bone->action.place == REDDO2D_PLACE_RELATIVE) &&
                  (bone->action.value[0] == REDDO2D_FIXED(12)) && (bone->action.value[1] == REDDO2D_FIXED(-3)) &&
                  (bone->action.name[0] == 'a') && (bone->action.name[5] == 't') && (bone->action.name[6] == '\0'),
              "a bone state takes the chain of its bone and a relative place");
    const Reddo2dRule *const add = verb_of(REDDO2D_VERB_ADD);
    cli_check((add != EMBED_NULL) && (add->event == REDDO2D_EVENT_COLLISION) &&
                  (add->action.source == REDDO2D_SOURCE_OTHER) && (add->action.source_object == b),
              "a value of `other` in a collision names the variable of the other object");
    const Reddo2dRule *const below = rule_of(REDDO2D_EVENT_STEP, a);
    int conditioned = 0;
    for (unsigned int at = 0u; at < s_game.count.rules; at += 1u)
    {
        const Reddo2dRule *const rule = &s_game.rules[at];
        conditioned |= (rule->conditions == 1u) && (rule->condition[0].source == REDDO2D_SOURCE_OBJECT) &&
                       (rule->condition[0].source_object == b) &&
                       (rule->condition[0].source_variable == REDDO2D_VARIABLE_X);
    }
    cli_check((below != EMBED_NULL) && conditioned, "a condition takes a value of the first instance of an object");
    unsigned int one = 0u;
    unsigned int any = 0u;
    for (unsigned int at = 0u; at < s_game.count.rules; at += 1u)
    {
        const Reddo2dRule *const rule = &s_game.rules[at];
        one += ((rule->event == REDDO2D_EVENT_PAD) && (rule->pad == 1u) && (rule->detail == GAMEPAD_LEFT)) ? 1u : 0u;
        any += ((rule->event == REDDO2D_EVENT_PAD) && (rule->pad == REDDO2D_NONE) && (rule->detail == GAMEPAD_SOUTH))
                   ? 1u
                   : 0u;
    }
    cli_check((one == 1u) && (any == 1u), "a button takes one pad after its number, and any pad with no number");
    const Reddo2dRule *const create = verb_of(REDDO2D_VERB_INSTANCE_CREATE);
    cli_check((create != EMBED_NULL) && (create->action.place == REDDO2D_PLACE_RELATIVE) &&
                  (create->action.object == b) && (create->action.value[0] == REDDO2D_FIXED(8)) &&
                  (create->action.value[1] == REDDO2D_FIXED(-4)),
              "a relative make keeps its object and its offset");
    unsigned int bars = 0u;
    unsigned int sourced = 0u;
    for (unsigned int at = 0u; at < s_game.count.rules; at += 1u)
    {
        const Reddo2dAction *const action = &s_game.rules[at].action;
        const int bar = action->verb == REDDO2D_VERB_DRAW_HEALTHBAR;
        bars += (bar && (action->box[0] == REDDO2D_FIXED(4)) && (action->box[2] == REDDO2D_FIXED(104))) ? 1u : 0u;
        sourced += (bar && (action->source == REDDO2D_SOURCE_SELF) && (action->source_object == a)) ? 1u : 0u;
        sourced +=
            (bar && (action->source == REDDO2D_SOURCE_NUMBER) && (action->value[0] == REDDO2D_FIXED(50))) ? 1u : 0u;
    }
    cli_check((bars == 2u) && (sourced == 2u), "a bar keeps its corners, and its amount from a number or a variable");
    cli_check(read_of("game g\n; a b c d e f g h i j k l m n o p q r s t u v w x y z a b c d e f g h i j\nobject a\n",
                      &line) == REDDO2D_READ,
              "a comment of more words than a statement holds reads");
}

// a game of each kind of light, a blend style, and objects that carry a light and cast shadows
static const char s_lit[] =
    "game g\n"
    "atlas hero hero.atlas\n"
    "hdr_emulation_scale 2.5\n"
    "light_render_scale 0.25\n"
    "light_point glow 0 10\n"
    "light sun global color ffe0c0 intensity 0.5\n"
    "light torch spot outer_radius 80 inner_radius 20 inner_angle 40 outer_angle 60 direction 270 "
    "layers instances,front shadow_softness 0.5 cookie hero.cone shadow_color 203040 shadow_length 24 shadow_angle 45 "
    "shadow_side_softness 0.5 shadow_back_softness 0.25 shadow_alpha 0.5 rendering_layers 1,3\n"
    "light glow freeform falloff 10 overlap alpha_blend normals accurate cookie hero.cone volume_color 00ff00\n"
    "light_point glow -10 -10\n"
    "light_point glow 10 -10\n"
    "light room freeform\n"
    "light halo sprite sprite hero.halo order 2 blend_style 1\n"
    "blend_style 1 subtractive mask g inverted\n"
    "object lamp light torch light_y -8 shadow_caster collider_2d casting_option cast_and_self_shadow "
    "alpha_cutoff 0.5 caster_layers instances,front trim_edge 1.5 composite 3 rendering_layers 2 material unlit\n"
    "object lamp.child\n"
    "object wall shadow_caster sprite_renderer\n"
    "object skin shadow_caster sprite_skin\n"
    "caster_point stone 0 0\n"
    "object stone shadow_caster shape_editor casting_option self_shadow\n"
    "caster_point stone 8 0\n"
    "caster_point stone 8 8\n"
    "object stone.small\n";

// the light that `name` names
static const Reddo2dLight *light_of(const char *name)
{
    const unsigned int place = EMBED_CALL(reddo2d_game.found, Reddo2dGameCfg, .game_read = &s_game, .name = name);
    return &s_game.lights[REDDO2D_GAME_INDEX(place)];
}

// whether the point `at` of the freeform `light` is `x`, `y` in 16.16
static int light_point_is(const Reddo2dLight *light, unsigned int at, embed_i32 x, embed_i32 y)
{
    const Reddo2dLightPoint *const point = &s_game.light_points[light->point_first + at];
    return (at < light->points) && (point->x == x) && (point->y == y);
}

static void lights_checked(void)
{
    unsigned int line = 0u;
    cli_check(read_of("game g\n", &line) == REDDO2D_READ, "a game with no light reads");
    const Reddo2dStyle *const style = s_game.style;
    cli_check((s_game.count.lights == 0u) && (s_game.styles_given == 0u) && (s_game.hdr_scale == 0) &&
                  (s_game.light_scale == 0) && (style[0].multiplicative == REDDO2D_FIXED(1)) &&
                  (style[0].additive == 0) && (style[0].channel == REDDO2D_CHANNEL_NONE) &&
                  (style[1].multiplicative == 0) && (style[1].additive == REDDO2D_FIXED(1)) &&
                  (style[2].channel == REDDO2D_CHANNEL_RED) && (style[3].additive == REDDO2D_FIXED(1)) &&
                  (style[3].channel == REDDO2D_CHANNEL_RED),
              "a game with no blend style has the four styles of Unity, and keeps no light");
    cli_check(read_of(s_lit, &line) == REDDO2D_READ, "a game of each kind of light reads whole");
    const unsigned int place = EMBED_CALL(reddo2d_game.found, Reddo2dGameCfg, .game_read = &s_game, .name = "torch");
    cli_check((s_game.count.lights == 5u) && (REDDO2D_GAME_KIND(place) == REDDO2D_GAME_LIGHT),
              "each light is a name of the kind of a light");
    const Reddo2dLight *const sun = light_of("sun");
    cli_check((sun->kind == REDDO2D_LIGHT_GLOBAL) && (sun->value[REDDO2D_LIGHT_COLOR] == 0x00ffe0c0) &&
                  (sun->value[REDDO2D_LIGHT_INTENSITY] == (REDDO2D_FIXED(1) / 2)),
              "a light keeps its color raw and its intensity in 16.16");
    cli_check((sun->value[REDDO2D_LIGHT_ALPHA] == REDDO2D_FIXED(1)) &&
                  (sun->value[REDDO2D_LIGHT_OUTER_RADIUS] == REDDO2D_FIXED(100)) &&
                  (sun->value[REDDO2D_LIGHT_OUTER_ANGLE] == REDDO2D_FIXED(360)) &&
                  (sun->value[REDDO2D_LIGHT_DIRECTION] == REDDO2D_FIXED(90)) &&
                  (sun->value[REDDO2D_LIGHT_FALLOFF] == REDDO2D_FIXED(50)) &&
                  (sun->value[REDDO2D_LIGHT_SHADOWS] == REDDO2D_FIXED(1)) &&
                  (sun->value[REDDO2D_LIGHT_SHADOW_STRENGTH] == ((REDDO2D_FIXED(1) * 3) / 4)) &&
                  (sun->value[REDDO2D_LIGHT_NORMALS] == 0) &&
                  (sun->value[REDDO2D_LIGHT_NORMAL_DISTANCE] == REDDO2D_FIXED(300)) && (sun->layers == 0xFu),
              "a key that a light leaves out takes the value of a new light of Unity");
    const Reddo2dLight *const torch = light_of("torch");
    cli_check((torch->kind == REDDO2D_LIGHT_SPOT) &&
                  (torch->layers == ((1u << REDDO2D_LAYER_INSTANCES) | (1u << REDDO2D_LAYER_FRONT))) &&
                  (torch->value[REDDO2D_LIGHT_INNER_RADIUS] == REDDO2D_FIXED(20)) &&
                  (torch->value[REDDO2D_LIGHT_INNER_ANGLE] == REDDO2D_FIXED(40)) &&
                  (torch->value[REDDO2D_LIGHT_DIRECTION] == REDDO2D_FIXED(270)) &&
                  (torch->value[REDDO2D_LIGHT_SHADOW_SOFTNESS] == (REDDO2D_FIXED(1) / 2)),
              "a spot light keeps its radii, its angles, its turn and its layers");
    cli_check(same(torch->cookie, "hero.cone") && (torch->value[REDDO2D_LIGHT_SHADOW_COLOR] == 0x00203040) &&
                  (torch->value[REDDO2D_LIGHT_VOLUME_COLOR] == 0x00ffffff) &&
                  (sun->value[REDDO2D_LIGHT_SHADOW_COLOR] == 0) &&
                  (sun->value[REDDO2D_LIGHT_VOLUME_COLOR] == 0x00ffe0c0) && (sun->cookie[0] == '\0'),
              "a light keeps its cookie and its shadow color, and its volume color is its color where its line names "
              "none");
    cli_check((torch->value[REDDO2D_LIGHT_SHADOW_LENGTH] == REDDO2D_FIXED(24)) &&
                  (torch->value[REDDO2D_LIGHT_SHADOW_ANGLE] == REDDO2D_FIXED(45)) &&
                  (torch->value[REDDO2D_LIGHT_SHADOW_AIMED] == REDDO2D_FIXED(1)) &&
                  (torch->value[REDDO2D_LIGHT_SHADOW_SIDE_SOFTNESS] == (REDDO2D_FIXED(1) / 2)) &&
                  (torch->value[REDDO2D_LIGHT_SHADOW_BACK_SOFTNESS] == (REDDO2D_FIXED(1) / 4)) &&
                  (torch->value[REDDO2D_LIGHT_SHADOW_ALPHA] == (REDDO2D_FIXED(1) / 2)) &&
                  (sun->value[REDDO2D_LIGHT_SHADOW_LENGTH] == 0) && (sun->value[REDDO2D_LIGHT_SHADOW_AIMED] == 0) &&
                  (sun->value[REDDO2D_LIGHT_SHADOW_SIDE_SOFTNESS] == REDDO2D_FIXED(1)) &&
                  (sun->value[REDDO2D_LIGHT_SHADOW_BACK_SOFTNESS] == 0) &&
                  (sun->value[REDDO2D_LIGHT_SHADOW_ALPHA] == REDDO2D_FIXED(1)),
              "a light keeps its shadow length, angle, side and back softness and alpha, and a light that names no "
              "angle is not aimed");
    const Reddo2dLight *const glow = light_of("glow");
    cli_check((glow->points == 3u) && light_point_is(glow, 0u, 0, REDDO2D_FIXED(10)) &&
                  light_point_is(glow, 2u, REDDO2D_FIXED(10), -REDDO2D_FIXED(10)) &&
                  (glow->value[REDDO2D_LIGHT_OVERLAP] == REDDO2D_FIXED(1)) &&
                  (glow->value[REDDO2D_LIGHT_NORMALS] == REDDO2D_FIXED(2)),
              "a freeform light takes its points in the order of the file, before its line or after it");
    cli_check(same(glow->cookie, "hero.cone") && (glow->value[REDDO2D_LIGHT_VOLUME_COLOR] == 0x0000ff00),
              "a freeform light keeps its cookie and the volume color of its line");
    const Reddo2dLight *const room = light_of("room");
    cli_check((room->points == 4u) && (s_game.light_points[room->point_first].x == -REDDO2D_FIXED(50)) &&
                  (s_game.light_points[room->point_first + 2u].y == REDDO2D_FIXED(50)),
              "a freeform light with no points is the square of Unity");
    const Reddo2dLight *const halo = light_of("halo");
    cli_check((halo->kind == REDDO2D_LIGHT_SPRITE) && same(halo->sprite, "hero.halo") &&
                  (halo->value[REDDO2D_LIGHT_ORDER] == REDDO2D_FIXED(2)) &&
                  (halo->value[REDDO2D_LIGHT_BLEND_STYLE] == REDDO2D_FIXED(1)),
              "a sprite light keeps its sprite, its order and its blend style");
    cli_check((style[1].multiplicative == 0) && (style[1].additive == -REDDO2D_FIXED(1)) &&
                  (style[1].channel == REDDO2D_CHANNEL_GREEN) && (style[1].inverted == 1u) &&
                  (style[0].multiplicative == REDDO2D_FIXED(1)) && (s_game.styles_given == 2u) &&
                  (s_game.hdr_scale == 0x28000) && (s_game.light_scale == 0x4000),
              "a blend style takes its mode, its mask and its inversion, and the others keep the styles of Unity. The "
              "HDR emulation scale and the light render scale read in 16.16");
    const unsigned int torch_index = REDDO2D_GAME_INDEX(place);
    const Reddo2dObject *const lamp = object_of("lamp");
    const Reddo2dObject *const child = object_of("lamp.child");
    const Reddo2dObject *const wall = object_of("wall");
    const embed_u32 front = (1u << REDDO2D_LAYER_INSTANCES) | (1u << REDDO2D_LAYER_FRONT);
    cli_check((lamp->lamp == torch_index) && (lamp->value[REDDO2D_OBJECT_LIGHT_Y] == -REDDO2D_FIXED(8)) &&
                  (lamp->value[REDDO2D_OBJECT_SHADOW_CASTER] == REDDO2D_FIXED(REDDO2D_CASTER_COLLIDER_2D)) &&
                  (lamp->value[REDDO2D_OBJECT_CASTING_OPTION] == REDDO2D_FIXED(REDDO2D_CASTING_CAST_AND_SELF)) &&
                  (lamp->value[REDDO2D_OBJECT_ALPHA_CUTOFF] == (REDDO2D_FIXED(1) / 2)) &&
                  (lamp->caster_layers == front),
              "an object finds its light, its place from the instance, its caster and the options of its caster");
    cli_check(same(child->light, "torch") && (child->lamp == torch_index) &&
                  (child->value[REDDO2D_OBJECT_SHADOW_CASTER] == REDDO2D_FIXED(REDDO2D_CASTER_COLLIDER_2D)) &&
                  (child->value[REDDO2D_OBJECT_CASTING_OPTION] == REDDO2D_FIXED(REDDO2D_CASTING_CAST_AND_SELF)) &&
                  (child->caster_layers == front),
              "an object takes the light, the caster and the options of the caster of its parent");
    cli_check((lamp->value[REDDO2D_OBJECT_TRIM_EDGE] == ((REDDO2D_FIXED(1) * 3) / 2)) &&
                  (lamp->value[REDDO2D_OBJECT_COMPOSITE] == REDDO2D_FIXED(3)) &&
                  (child->value[REDDO2D_OBJECT_COMPOSITE] == REDDO2D_FIXED(3)),
              "an object takes its trim edge and its composite, and its child takes them");
    cli_check((wall->lamp == REDDO2D_NONE) &&
                  (wall->value[REDDO2D_OBJECT_SHADOW_CASTER] == REDDO2D_FIXED(REDDO2D_CASTER_SPRITE_RENDERER)),
              "an object with no light has none");
    cli_check((wall->value[REDDO2D_OBJECT_CASTING_OPTION] == REDDO2D_FIXED(REDDO2D_CASTING_CAST)) &&
                  (wall->value[REDDO2D_OBJECT_ALPHA_CUTOFF] == (REDDO2D_FIXED(1) / 10)) &&
                  (wall->caster_layers == 0xFu) && (wall->caster_points == 0u) &&
                  (wall->value[REDDO2D_OBJECT_TRIM_EDGE] == 0) && (wall->value[REDDO2D_OBJECT_COMPOSITE] == 0),
              "a caster that gives no options casts, cuts at an alpha of 0.1 and shadows each layer, as Unity's do");
    cli_check(object_of("skin")->value[REDDO2D_OBJECT_SHADOW_CASTER] == REDDO2D_FIXED(REDDO2D_CASTER_SPRITE_SKIN),
              "an object takes the sprite skin as the source of its caster");
    const Reddo2dObject *const stone = object_of("stone");
    const Reddo2dObject *const small = object_of("stone.small");
    const Reddo2dCasterPoint *const point = &s_game.caster_points[stone->caster_first];
    cli_check((s_game.count.caster_points == 3u) && (stone->caster_points == 3u) && (point[0].x == 0) &&
                  (point[1].x == REDDO2D_FIXED(8)) && (point[1].y == 0) && (point[2].y == REDDO2D_FIXED(8)),
              "a shape caster takes its points in the order of the file, before its line or after it");
    cli_check((small->caster_first == stone->caster_first) && (small->caster_points == 3u) &&
                  (small->value[REDDO2D_OBJECT_CASTING_OPTION] == REDDO2D_FIXED(REDDO2D_CASTING_SELF)),
              "an object with no points takes the shape of its parent");
    cli_check((torch->rendering == ((1u << 1u) | (1u << 3u))) && (sun->rendering == REDDO2D_RENDERING_DEFAULT),
              "a light keeps its rendering layers, and a light that names none is on the Default layer");
    cli_check((lamp->rendering == (1u << 2u)) &&
                  (lamp->value[REDDO2D_OBJECT_MATERIAL] == REDDO2D_FIXED(REDDO2D_MATERIAL_UNLIT)) &&
                  (child->rendering == (1u << 2u)) && (wall->rendering == REDDO2D_RENDERING_DEFAULT) &&
                  (wall->value[REDDO2D_OBJECT_MATERIAL] == REDDO2D_FIXED(REDDO2D_MATERIAL_LIT)),
              "an object keeps its rendering layers and its material, its child takes its layers, and an object that "
              "names none is lit on the Default layer");
}

// A freeform light of 20 points, and a second light whose points come between them
static const char s_many_points[] =
    "game g\nlight many freeform\nlight second freeform\n"
    "light_point many 0 0\nlight_point many 1 1\nlight_point many 2 0\nlight_point many 3 1\n"
    "light_point second 0 0\nlight_point second 5 0\nlight_point second 5 5\n"
    "light_point many 4 0\nlight_point many 5 1\nlight_point many 6 0\nlight_point many 7 1\n"
    "light_point many 8 0\nlight_point many 9 1\nlight_point many 10 0\nlight_point many 11 1\n"
    "light_point many 12 0\nlight_point many 13 1\nlight_point many 14 0\nlight_point many 15 1\n"
    "light_point many 16 0\nlight_point many 17 1\nlight_point many 18 0\nlight_point many 19 1\n";

// whether the text is a refusal of `answer` at the line `line`
static int refused(const char *text, unsigned int answer, unsigned int line)
{
    unsigned int at = 0u;
    return (read_of(text, &at) == answer) && (at == line) && (s_game.count.objects == 0u);
}

// The names of the instances of a game, and the parents that they name. A name can come after its use in a line, and a
// name in quotes can have a blank
static void parents_checked(void)
{
    unsigned int line = 0u;
    cli_check(read_of("game g\nobject a\ninstance a 10 20 name body\ninstance a 5 0 parent body name \"left arm\"\n"
                      "instance a 1 1 depth 3 parent \"left arm\"\ninstance a 2 2 name \"\"\n",
                      &line) == REDDO2D_READ,
              "a line of three instances, each in the one before it, reads");
    const Reddo2dPlacement *const placements = s_game.placements;
    cli_check((placements[0].parent == REDDO2D_NONE) && (placements[1].parent == 0u) && (placements[2].parent == 1u) &&
                  (placements[3].parent == REDDO2D_NONE),
              "each instance has the place of its parent");
    cli_check(same(placements[0].name, "body") && same(placements[1].name, "left arm") &&
                  same(placements[2].name, "") && same(placements[3].name, "") &&
                  (placements[2].value[REDDO2D_PLACEMENT_DEPTH] == REDDO2D_FIXED(3)),
              "an instance keeps its name beside its values");
    cli_check(refused("game g\nobject a\ninstance a 0 0 parent b\ninstance a 0 0 name b\n", REDDO2D_NAME_UNKNOWN, 3u),
              "a parent on a later line is a refusal at the line of its child");
    cli_check(refused("game g\nobject a\ninstance a 0 0 name b\ninstance a 0 0 name c\ninstance a 0 0 name b\n",
                      REDDO2D_TWICE, 5u),
              "a name that comes twice is a refusal at the second line");
    cli_check(refused("game g\nobject a\ninstance a 0 0 name b parent b\n", REDDO2D_NAME_UNKNOWN, 3u) &&
                  refused("game g\nobject a\ninstance a 0 0\ninstance a 0 0 parent a\n", REDDO2D_NAME_UNKNOWN, 4u) &&
                  refused("game g\nobject a\ninstance a 0 0 name \"\"\ninstance a 0 0 parent \"\"\n",
                          REDDO2D_NAME_UNKNOWN, 4u),
              "an instance is no parent of its own, and neither an object nor an instance with no name is one");
}

// the action of the first rule of a collision of two objects `a` and `b`
static const Reddo2dAction *met_action(void)
{
    return &rule_of(REDDO2D_EVENT_COLLISION, index_of("a"))->action;
}

// The rules that give an instance a parent, make a child, or name a local value
static void children_checked(void)
{
    unsigned int line = 0u;
    cli_check((read_of("game g\nobject a\nobject b\ncollision.a.b self.parent.set(other)\n", &line) == REDDO2D_READ) &&
                  (met_action()->verb == REDDO2D_VERB_PARENT_SET) && (met_action()->target == REDDO2D_TARGET_SELF) &&
                  (met_action()->source == REDDO2D_SOURCE_OTHER) && (met_action()->place == REDDO2D_PLACE_ROOM),
              "an instance takes the other one of a collision as its parent");
    cli_check((read_of("game g\nobject a\nobject b\nobject c\ncollision.a.b c.parent.set(self local)\n", &line) ==
               REDDO2D_READ) &&
                  (met_action()->target == REDDO2D_TARGET_OBJECT) && (met_action()->object == index_of("c")) &&
                  (met_action()->source == REDDO2D_SOURCE_SELF) && (met_action()->place == REDDO2D_PLACE_CHILD),
              "each instance of an object takes `self` as its parent, with its local values");
    cli_check(
        (read_of("game g\nobject a\nobject b\nobject c\ncollision.a.b self.parent.set(c)\n", &line) == REDDO2D_READ) &&
            (met_action()->source == REDDO2D_SOURCE_OBJECT) && (met_action()->source_object == index_of("c")) &&
            (read_of("game g\nobject a\nobject b\ncollision.a.b self.parent.set(none)\n", &line) == REDDO2D_READ) &&
            (met_action()->source == REDDO2D_SOURCE_NUMBER),
        "a parent is the first instance of an object, or none");
    cli_check((read_of("game g\nobject a\nobject b\ncollision.a.b instance.create(b child px 3 -4)\n", &line) ==
               REDDO2D_READ) &&
                  (met_action()->place == REDDO2D_PLACE_CHILD) && (met_action()->value[0] == REDDO2D_FIXED(3)) &&
                  (met_action()->value[1] == REDDO2D_FIXED(-4)),
              "a new instance comes as a child at its place inside `self`");
    cli_check(
        (read_of("game g\nobject a\nobject b\ncollision.a.b self.local_angle.add(rad 1)\n", &line) == REDDO2D_READ) &&
            (met_action()->variable == REDDO2D_VARIABLE_LOCAL_ANGLE) &&
            (read_of("game g\nobject a\nobject b\ncollision.a.b self.local_y.set(px 2)\n", &line) == REDDO2D_READ) &&
            (met_action()->variable == REDDO2D_VARIABLE_LOCAL_Y),
        "a local turn takes degrees or radians, and a local place takes pixels");
    cli_check(refused("game g\nobject a\nstep.a self.parent.set()\n", REDDO2D_WORD_COUNT, 3u) &&
                  refused("game g\nobject a\nstep.a self.parent.set(none local 1)\n", REDDO2D_WORD_COUNT, 3u) &&
                  refused("game g\nobject a\nstep.a self.parent.set(none far)\n", REDDO2D_UNKNOWN, 3u) &&
                  refused("game g\nobject a\nstep.a self.parent.set(px 1)\n", REDDO2D_UNKNOWN, 3u),
              "a parent is one word, with `local` after it or nothing");
    cli_check(refused("game g\nobject a\nstep.a self.parent.set(b)\n", REDDO2D_NAME_UNKNOWN, 3u) &&
                  refused("game g\nobject a\nstep.a self.parent.set(other)\n", REDDO2D_NAME_UNKNOWN, 3u) &&
                  refused("game g\nobject a\nstep.a self.parent.set(none) self.destroy\n", REDDO2D_UNKNOWN, 3u),
              "a parent is an object of the game, `other` is that of a collision, and a parent is no condition");
    cli_check(refused("game g\nobject a\nstep instance.create(a child px 1 2)\n", REDDO2D_UNKNOWN, 3u) &&
                  refused("game g\nobject a\nstep.a skeleton_bone_state_set(b child px 1 2)\n", REDDO2D_UNKNOWN, 3u) &&
                  refused("game g\nobject a\nstep.a self.local_x.set(deg 2)\n", REDDO2D_UNKNOWN, 3u) &&
                  refused("game g\nobject a\nvariable a local_x 2\n", REDDO2D_UNKNOWN, 3u),
              "a child needs an instance, a bone goes to no child, and a local value is a variable of the world");
}

// the codes of the variables that the world keeps have room for one more below the codes of the alarms
_Static_assert(REDDO2D_VARIABLE_ALARM > (REDDO2D_VARIABLE_PHY_ANGULAR_VELOCITY + 1u),
               "a new variable of the world must have a code");

// the last alarm keeps the last code below the codes of the variables of an object
static void codes_checked(void)
{
    unsigned int line = 0u;
    cli_check(read_of("game g\nobject o\nvariable o power 1\nstep.o self.alarm.7.set(2)\nalarm.7.o self.power.add(1)\n",
                      &line) == REDDO2D_READ,
              "a rule of the last alarm reads");
    cli_check(rule_of(REDDO2D_EVENT_STEP, index_of("o"))->action.variable == (REDDO2D_VARIABLE_ALARM + 7u),
              "the last alarm has the last code before the variables of an object");
    cli_check(rule_of(REDDO2D_EVENT_ALARM, index_of("o"))->action.variable == REDDO2D_VARIABLE_OWN,
              "the first variable of an object has the code after the alarms");
}

// a scale takes each number of 16.16, and a turn takes degrees
static void turns_checked(void)
{
    unsigned int line = 0u;
    cli_check(read_of("game g\nobject a image_xscale 2 image_yscale -0.5 image_angle 45\nobject a.b\n"
                      "step.a self.image_angle.add(deg 5)\n",
                      &line) == REDDO2D_READ,
              "a scale is any number, and a turn is in degrees");
    cli_check((object_of("a")->value[REDDO2D_OBJECT_IMAGE_XSCALE] == REDDO2D_FIXED(2)) &&
                  (object_of("a")->value[REDDO2D_OBJECT_IMAGE_YSCALE] == -32768) &&
                  (object_of("a")->value[REDDO2D_OBJECT_IMAGE_ANGLE] == REDDO2D_FIXED(45)),
              "the scales and the turn read in 16.16");
    cli_check(object_of("a.b")->value[REDDO2D_OBJECT_IMAGE_ANGLE] == REDDO2D_FIXED(45),
              "an object takes the turn of its parent");
    cli_check(rule_of(REDDO2D_EVENT_STEP, index_of("a"))->action.variable == REDDO2D_VARIABLE_IMAGE_ANGLE,
              "a rule names the turn and takes its degrees");
}

static void refusals_checked(void)
{
    cli_check(refused("object a\n", REDDO2D_NO_HEAD, 1u), "a statement before the head is a refusal at its line");
    cli_check(refused("game g\nspeed 0\n", REDDO2D_RANGE, 2u), "a speed of 0 is a refusal");
    cli_check(refused("game g\nobject a\nobject a\n", REDDO2D_TWICE, 3u), "a name that comes twice is a refusal");
    cli_check(refused("game g\nobject a size 2\n", REDDO2D_UNKNOWN, 2u), "an unknown key is a refusal");
    cli_check(refused("game g\nobject a pushbox -1\n", REDDO2D_RANGE, 2u), "a pushbox below 0 is a refusal");
    cli_check(refused("game g\nobject a image_xscale 40000\n", REDDO2D_RANGE, 2u), "a scale past 16.16 is a refusal");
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
    cli_check(refused("game g\nobject a\nstep.a\n", REDDO2D_WORD_COUNT, 3u), "a line with no action is a refusal");
    cli_check(refused("game g\nobject a\nkey.Left.held a.destroy\n", REDDO2D_UNKNOWN, 3u),
              "an unknown state of a key is a refusal");
    cli_check(refused("game g\nobject a\npad.z.down a.destroy\n", REDDO2D_UNKNOWN, 3u),
              "an unknown button is a refusal");
    cli_check(refused("game g\nobject a\nstep.a self.x.add(99999)\n", REDDO2D_RANGE, 3u),
              "a number past 16.16 is a refusal");
    cli_check(refused("game g\nobject a\ncreate room.goto(nowhere)\n", REDDO2D_NAME_UNKNOWN, 3u),
              "a room of no map is a refusal");
    cli_check(refused("game g\nobject a\nstep.a self.x.add(other.x)\n", REDDO2D_NAME_UNKNOWN, 3u),
              "a value of `other` outside a collision is a refusal");
    cli_check(refused("game g\nobject a\nstep.a self.x.add(px self.y)\n", REDDO2D_UNKNOWN, 3u),
              "a value from a variable with a unit is a refusal");
    cli_check(refused("game g\nobject a\nstep.a self.x.set(self.sprite_index)\n", REDDO2D_UNKNOWN, 3u),
              "a value from a sprite is a refusal");
    cli_check(refused("game g\nobject a\nstep.a self.x.multiply(px 2)\n", REDDO2D_UNKNOWN, 3u),
              "a multiply with a unit is a refusal");
    cli_check(refused("game g\nobject a\ncreate skeleton_bone_state_set(a.foot 1 2)\n", REDDO2D_UNKNOWN, 3u),
              "a bone state in an event with no instance is a refusal");
    cli_check(refused("game g\nobject a\ninstance a 1\n", REDDO2D_WORD_COUNT, 3u) &&
                  refused("game g\nobject a\ninstance a 1 2 hspeed 3\n", REDDO2D_UNKNOWN, 3u) &&
                  refused("game g\nobject a\ninstance a 1 2 image_angle\n", REDDO2D_WORD_COUNT, 3u) &&
                  refused("game g\nobject a\ninstance a 1 2 image_angle x\n", REDDO2D_NUMBER, 3u) &&
                  refused("game g\nobject a\ninstance a 1 2 depth 1 depth 2\n", REDDO2D_TWICE, 3u) &&
                  refused("game g\nobject a\ninstance a 1 2 image_alpha 1.5\n", REDDO2D_RANGE, 3u),
              "a wrong key of an instance is a refusal at its line");
    cli_check(refused("game g\nobject a\ncreate instance.create(a relative 1 2)\n", REDDO2D_UNKNOWN, 3u),
              "a relative make in an event with no instance is a refusal");
    cli_check(refused("game g\nobject a\npad.9.dpleft.down a.destroy\n", REDDO2D_UNKNOWN, 3u),
              "a pad past the count of the pads is a refusal");
    cli_check(refused("game g\nobject a\ndraw_gui draw_healthbar(101 0 0 1 1)\n", REDDO2D_RANGE, 3u),
              "a bar past 100 is a refusal");
    cli_check(refused("game g\nobject a\nstep.a draw_healthbar(1 0 0 1 1)\n", REDDO2D_UNKNOWN, 3u),
              "a bar outside the draw of the GUI is a refusal");
}

static void light_refusals_checked(void)
{
    cli_check(refused("game g\nlight a lamp\n", REDDO2D_UNKNOWN, 2u), "an unknown kind of light is a refusal");
    cli_check(refused("game g\nlight a\n", REDDO2D_WORD_COUNT, 2u), "a light with no kind is a refusal");
    cli_check(refused("game g\nlight a spot inner_radius 200\n", REDDO2D_RANGE, 2u),
              "an inner radius past the outer radius is a refusal");
    cli_check(refused("game g\nlight a spot inner_angle 90 outer_angle 45\n", REDDO2D_RANGE, 2u),
              "an inner angle past the outer angle is a refusal");
    cli_check(refused("game g\nlight a spot outer_angle 400\n", REDDO2D_RANGE, 2u), "an angle past 360 is a refusal");
    cli_check(refused("game g\nlight a spot blend_style 4\n", REDDO2D_RANGE, 2u),
              "a blend style past the styles is a refusal");
    cli_check(refused("game g\nlight a spot order 0.5\n", REDDO2D_RANGE, 2u),
              "an order that is not whole is a refusal");
    cli_check(refused("game g\nlight a spot alpha 2\n", REDDO2D_RANGE, 2u), "an alpha past 1 is a refusal");
    cli_check(refused("game g\nlight a spot intensity -1\n", REDDO2D_RANGE, 2u), "an intensity below 0 is a refusal");
    cli_check(refused("game g\nlight a spot layers far,far\n", REDDO2D_TWICE, 2u), "a layer named twice is a refusal");
    cli_check(refused("game g\nlight a spot layers hud\n", REDDO2D_UNKNOWN, 2u),
              "a layer outside the layers of the world is a refusal");
    cli_check(refused("game g\nlight a spot layers far,\n", REDDO2D_UNKNOWN, 2u), "an empty layer is a refusal");
    cli_check(refused("game g\nlight a spot overlap over\n", REDDO2D_UNKNOWN, 2u), "an unknown overlap is a refusal");
    cli_check(refused("game g\nlight a global\nlight b spot\nlight c global layers near\n", REDDO2D_TWICE, 4u),
              "a second global light of one blend style on one layer is a refusal at its line");
    cli_check(refused("game g\nlight a global layers far\nlight b global blend_style 1 layers far\n"
                      "light c global layers near,front blend_style 0\nlight d global layers front\n",
                      REDDO2D_TWICE, 5u),
              "global lights apart in blend style or layers are read, and the first that shares both is a refusal");
    cli_check(refused("game g\nlight a spot\nlight_point a 0 0\n", REDDO2D_UNKNOWN, 3u),
              "a point of a light that is not freeform is a refusal");
    cli_check(refused("game g\nlight a freeform\nlight_point a 0 0\n", REDDO2D_RANGE, 2u),
              "a freeform light of fewer than 3 points is a refusal at its line");
    cli_check(refused("game g\nlight_point b 0 0\n", REDDO2D_NAME_UNKNOWN, 2u), "a point of no light is a refusal");
    unsigned int line = 0u;
    const Reddo2dLight *const many = (read_of(s_many_points, &line) == REDDO2D_READ) ? light_of("many") : EMBED_NULL;
    const Reddo2dLight *const second = (many != EMBED_NULL) ? light_of("second") : EMBED_NULL;
    cli_check((many != EMBED_NULL) && (many->points == 20u) && light_point_is(many, 0u, 0, 0) &&
                  light_point_is(many, 19u, REDDO2D_FIXED(19), REDDO2D_FIXED(1)) && (second->points == 3u) &&
                  light_point_is(second, 1u, REDDO2D_FIXED(5), 0),
              "a freeform light takes each of its points, past 16, and the points of two lights stay apart");
    cli_check(refused("game g\nlight a freeform\nlight_point a 0\n", REDDO2D_WORD_COUNT, 3u),
              "a point with no y is a refusal");
    const Reddo2dLight *const mesh =
        (read_of("game g\nlight m mesh\nlight_point m 0 0\nlight_point m 4 0\nlight_point m 0 4\n"
                 "light_point m 8 8\nlight_point m 9 8\nlight_point m 8 9\n",
                 &line) == REDDO2D_READ)
            ? light_of("m")
            : EMBED_NULL;
    cli_check((mesh != EMBED_NULL) && (mesh->kind == REDDO2D_LIGHT_MESH) && (mesh->points == 6u) &&
                  light_point_is(mesh, 1u, REDDO2D_FIXED(4), 0) &&
                  light_point_is(mesh, 5u, REDDO2D_FIXED(8), REDDO2D_FIXED(9)),
              "a mesh light takes its points in the order of the file, three for each triangle");
    cli_check(refused("game g\nlight m mesh\nlight_point m 0 0\nlight_point m 4 0\nlight_point m 0 4\n"
                      "light_point m 8 8\n",
                      REDDO2D_RANGE, 2u),
              "a mesh light whose points are not whole triangles is a refusal at its line");
    cli_check(refused("game g\nlight m mesh\n", REDDO2D_RANGE, 2u), "a mesh light with no points is a refusal");
    cli_check(refused("game g\nlight a sprite\n", REDDO2D_NAME_UNKNOWN, 2u),
              "a sprite light with no sprite is a refusal");
    cli_check(refused("game g\natlas b b.atlas\nlight a spot sprite b.c\n", REDDO2D_UNKNOWN, 3u),
              "a sprite on a light of another kind is a refusal");
    cli_check(refused("game g\natlas b b.atlas\nlight a global cookie b.c\n", REDDO2D_UNKNOWN, 3u),
              "a cookie on a light that is not a spot, a freeform or a mesh light is a refusal");
    cli_check(refused("game g\nlight a spot cookie b.c\n", REDDO2D_NAME_UNKNOWN, 2u),
              "a cookie that names a sprite of no atlas is a refusal");
    cli_check(refused("game g\nlight a spot shadow_color 1234567\n", REDDO2D_NUMBER, 2u),
              "a shadow color past 6 hex digits is a refusal");
    cli_check(refused("game g\nlight a spot volume_color 12345g\n", REDDO2D_NUMBER, 2u),
              "a volume color with a letter past the hex digits is a refusal");
    cli_check(refused("game g\nlight a spot shadow_length -1\n", REDDO2D_RANGE, 2u),
              "a shadow length below 0 is a refusal");
    cli_check(refused("game g\nlight a spot shadow_alpha 1.5\n", REDDO2D_RANGE, 2u),
              "a shadow alpha past 1 is a refusal");
    cli_check(refused("game g\nlight a spot shadow_back_softness -0.5\n", REDDO2D_RANGE, 2u),
              "a back softness below 0 is a refusal");
    cli_check(refused("game g\nlight a sprite sprite b.c\n", REDDO2D_NAME_UNKNOWN, 2u),
              "a sprite light of no atlas is a refusal");
    cli_check(refused("game g\nblend_style 4 additive\n", REDDO2D_RANGE, 2u), "a style past the styles is a refusal");
    cli_check(refused("game g\nblend_style 0 additive\nblend_style 0 multiply\n", REDDO2D_TWICE, 3u),
              "a style that comes twice is a refusal");
    cli_check(refused("game g\nblend_style 0 darken\n", REDDO2D_UNKNOWN, 2u), "an unknown mode is a refusal");
    cli_check(refused("game g\nblend_style 0 additive inverted\n", REDDO2D_UNKNOWN, 2u),
              "an inversion with no mask is a refusal");
    cli_check(refused("game g\nblend_style 0 additive mask x\n", REDDO2D_UNKNOWN, 2u),
              "an unknown channel is a refusal");
    cli_check(refused("game g\nblend_style 0 additive mask\n", REDDO2D_UNKNOWN, 2u),
              "a mask with no channel is a refusal");
    cli_check(refused("game g\nobject a light b\n", REDDO2D_NAME_UNKNOWN, 2u), "an object of no light is a refusal");
    cli_check(refused("game g\nobject a shadow_caster wall\n", REDDO2D_UNKNOWN, 2u), "an unknown caster is a refusal");
    cli_check(refused("game g\nobject a casting_option shade\n", REDDO2D_UNKNOWN, 2u),
              "an unknown casting option is a refusal");
    cli_check(refused("game g\nobject a alpha_cutoff 2\n", REDDO2D_RANGE, 2u), "an alpha cutoff past 1 is a refusal");
    cli_check(refused("game g\nobject a trim_edge -1\n", REDDO2D_RANGE, 2u), "a trim edge below 0 is a refusal");
    cli_check(refused("game g\nobject a composite 1.5\n", REDDO2D_RANGE, 2u),
              "a composite that is not a whole number is a refusal");
    cli_check(refused("game g\nobject a composite -1\n", REDDO2D_RANGE, 2u), "a composite below 0 is a refusal");
    cli_check(refused("game g\nobject a caster_layers hud\n", REDDO2D_UNKNOWN, 2u),
              "a caster layer outside the layers of the world is a refusal");
    cli_check(refused("game g\nobject a caster_layers far,far\n", REDDO2D_TWICE, 2u),
              "a caster layer named twice is a refusal");
    cli_check(refused("game g\nobject a shadow_caster collider_2d\ncaster_point a 0 0\n", REDDO2D_UNKNOWN, 3u),
              "a point of a caster that is not a shape is a refusal");
    cli_check(refused("game g\nobject a shadow_caster shape_editor\ncaster_point a 0 0\ncaster_point a 1 0\n",
                      REDDO2D_RANGE, 2u),
              "a shape caster of 1 or 2 points is a refusal at its line");
    cli_check(refused("game g\ncaster_point b 0 0\n", REDDO2D_NAME_UNKNOWN, 2u), "a point of no object is a refusal");
    cli_check(refused("game g\nobject a shadow_caster shape_editor\ncaster_point a 0\n", REDDO2D_WORD_COUNT, 3u),
              "a caster point with no y is a refusal");
    cli_check(refused("game g\nlight a spot rendering_layers 32\n", REDDO2D_RANGE, 2u),
              "a rendering layer past the 32 layers is a refusal");
    cli_check(refused("game g\nobject a rendering_layers 0,0\n", REDDO2D_TWICE, 2u),
              "a rendering layer named twice is a refusal");
    cli_check(refused("game g\nobject a rendering_layers 1,\n", REDDO2D_UNKNOWN, 2u),
              "an empty rendering layer is a refusal");
    cli_check(refused("game g\nobject a rendering_layers 1.5\n", REDDO2D_RANGE, 2u),
              "a rendering layer that is not whole is a refusal");
    cli_check(refused("game g\nobject a material shiny\n", REDDO2D_UNKNOWN, 2u), "an unknown material is a refusal");
    cli_check(refused("game g\nhdr_emulation_scale 0.5\n", REDDO2D_RANGE, 2u),
              "an HDR emulation scale below 1 is a refusal");
    cli_check(refused("game g\nhdr_emulation_scale 2\nhdr_emulation_scale 3\n", REDDO2D_TWICE, 3u),
              "a second HDR emulation scale is a refusal");
    cli_check(refused("game g\nhdr_emulation_scale\n", REDDO2D_WORD_COUNT, 2u),
              "an HDR emulation scale with no number is a refusal");
    cli_check(refused("game g\nlight_render_scale 0.05\n", REDDO2D_RANGE, 2u) &&
                  refused("game g\nlight_render_scale 1.5\n", REDDO2D_RANGE, 2u),
              "a light render scale below 1/16 or past 1 is a refusal");
    cli_check(refused("game g\nlight_render_scale 1\nlight_render_scale 0.5\n", REDDO2D_TWICE, 3u),
              "a second light render scale is a refusal");
}

// the statements of the camera: the crop of the frame, the snap to the grid and the filter
static void camera_checked(void)
{
    unsigned int line = 0u;
    cli_check((read_of("game g\n", &line) == REDDO2D_READ) && (s_game.crop_frame == REDDO2D_CROP_WINDOWBOX) &&
                  (s_game.grid_snapping == REDDO2D_SNAPPING_NONE) && (s_game.filter_mode == REDDO2D_FILTER_RETRO_AA) &&
                  (s_game.head[REDDO2D_HEAD_CROP].line == 0u),
              "a game with no camera statement keeps the whole scale in a window box");
    cli_check((read_of("game g\ncrop_frame stretch_fill\ngrid_snapping pixel_snapping\nfilter_mode point\n", &line) ==
               REDDO2D_READ) &&
                  (s_game.crop_frame == 4u) && (s_game.grid_snapping == 1u) && (s_game.filter_mode == 1u) &&
                  (s_game.head[REDDO2D_HEAD_CROP].line == 2u) && (s_game.head[REDDO2D_HEAD_CROP].at == 7u) &&
                  (s_game.head[REDDO2D_HEAD_SNAPPING].line == 3u) && (s_game.head[REDDO2D_HEAD_FILTER].line == 4u),
              "each camera statement reads its word and keeps its place");
    cli_check((read_of("game g\ncrop_frame none\ngrid_snapping upscale_render_texture\nfilter_mode retro_aa\n",
                       &line) == REDDO2D_READ) &&
                  (s_game.crop_frame == REDDO2D_CROP_NONE) && (s_game.grid_snapping == REDDO2D_SNAPPING_UPSCALE) &&
                  (s_game.filter_mode == REDDO2D_FILTER_RETRO_AA),
              "the first word of each table reads too");
    cli_check(refused("game g\ncrop_frame wide\n", REDDO2D_UNKNOWN, 2u) &&
                  refused("game g\ngrid_snapping on\n", REDDO2D_UNKNOWN, 2u) &&
                  refused("game g\nfilter_mode linear\n", REDDO2D_UNKNOWN, 2u),
              "a word that the table of the statement does not hold is a refusal");
    cli_check(refused("game g\ncrop_frame none\ncrop_frame none\n", REDDO2D_TWICE, 3u), "a crop comes once");
    cli_check(refused("game g\nfilter_mode\n", REDDO2D_WORD_COUNT, 2u) &&
                  refused("game g\ngrid_snapping none none\n", REDDO2D_WORD_COUNT, 2u),
              "a camera statement takes one word");
}

// A spot light with three keys that name variables, one of them a variable that the world keeps. An object and its
// child carry it, and the child has one more variable of its own
static const char s_bound_text[] = "game g\n"
                                   "light torch spot intensity power outer_radius reach alpha image_alpha\n"
                                   "object lamp light torch\n"
                                   "variable lamp power 2\n"
                                   "variable lamp reach 40\n"
                                   "object lamp.child\n"
                                   "variable lamp.child spare 1\n";

static void bound_lights_checked(void)
{
    unsigned int line = 0u;
    cli_check(read_of(s_bound_text, &line) == REDDO2D_READ, "a light whose keys name variables reads");
    const Reddo2dLight *const torch = light_of("torch");
    cli_check((torch->binds == 3u) && (torch->bound_key[0] == REDDO2D_LIGHT_ALPHA) &&
                  (torch->bound_key[1] == REDDO2D_LIGHT_INTENSITY) &&
                  (torch->bound_key[2] == REDDO2D_LIGHT_OUTER_RADIUS) &&
                  (torch->value[REDDO2D_LIGHT_INTENSITY] == REDDO2D_FIXED(1)) &&
                  (torch->value[REDDO2D_LIGHT_OUTER_RADIUS] == REDDO2D_FIXED(100)),
              "a light keeps each key that names a variable in the order of its values, and the default of each");
    const Reddo2dObject *const lamp = object_of("lamp");
    const Reddo2dObject *const child = object_of("lamp.child");
    cli_check((lamp->light_variable[0] == REDDO2D_VARIABLE_IMAGE_ALPHA) &&
                  (lamp->light_variable[1] == REDDO2D_VARIABLE_OWN) &&
                  (lamp->light_variable[2] == (REDDO2D_VARIABLE_OWN + 1u)) &&
                  (child->light_variable[1] == REDDO2D_VARIABLE_OWN) &&
                  (child->light_variable[2] == (REDDO2D_VARIABLE_OWN + 1u)),
              "each object that carries the light finds each variable among its own and those that the world keeps");
    cli_check(refused("game g\nlight sun global intensity power\n", REDDO2D_NUMBER, 2u),
              "a global light, which no instance carries, with a key that names a variable is a refusal");
    cli_check(refused("game g\nlight torch spot intensity power\nobject lamp light torch\n", REDDO2D_NAME_UNKNOWN, 3u),
              "an object whose light names a variable that the object does not have is a refusal at its line");
    cli_check(refused("game g\nlight torch spot alpha a intensity b inner_radius c outer_radius d falloff e\n",
                      REDDO2D_TABLE_FULL, 2u),
              "a light with keys that name variables past the bound is a refusal");
}

// A map with a comment after it, then the keys of its layer `back wall` on the line 4. The line 5 gives no key
static const char s_tilemaps_text[] =
    "game g\n"
    "map one a.tmx\n"
    "; the layer of the wall\n"
    "tilemap one \"back wall\" animation_frame_rate 2 tile_anchor_y 1 sort_order bottom_left material unlit "
    "rendering_layers 1 detect_chunk_culling_bounds manual chunk_culling_bounds_x 32\n"
    "tilemap one floor\n";

static void tilemaps_checked(void)
{
    unsigned int line = 0u;
    cli_check((read_of(s_tilemaps_text, &line) == REDDO2D_READ) && (s_game.count.tilemaps == 2u),
              "a game with two tilemap statements reads");
    const Reddo2dTilemap *const wall = &s_game.tilemaps[0];
    cli_check((wall->map == 0u) && same(wall->layer, "back wall") && (wall->line == 4u) &&
                  same_bytes(s_tilemaps_text + wall->at, "tilemap one \"back wall\""),
              "a tilemap statement holds the place of its map, the name of its layer, and its line");
    cli_check(
        (wall->value[REDDO2D_TILEMAP_ANIMATION_FRAME_RATE] == REDDO2D_FIXED(2)) &&
            (wall->value[REDDO2D_TILEMAP_TILE_ANCHOR_X] == 32768) &&
            (wall->value[REDDO2D_TILEMAP_TILE_ANCHOR_Y] == REDDO2D_FIXED(1)) &&
            (wall->value[REDDO2D_TILEMAP_SORT_ORDER] == REDDO2D_FIXED(REDDO2D_SORT_BOTTOM_LEFT)) &&
            (wall->value[REDDO2D_TILEMAP_MATERIAL] == REDDO2D_FIXED(REDDO2D_MATERIAL_UNLIT)) &&
            (wall->value[REDDO2D_TILEMAP_DETECT_CHUNK_CULLING_BOUNDS] == REDDO2D_FIXED(REDDO2D_CHUNK_CULLING_MANUAL)) &&
            (wall->value[REDDO2D_TILEMAP_CHUNK_CULLING_BOUNDS_X] == REDDO2D_FIXED(32)) &&
            (wall->value[REDDO2D_TILEMAP_CHUNK_CULLING_BOUNDS_Y] == 0) && (wall->rendering == 2u),
        "a tilemap statement reads with its keys, and a key that the line does not give has its default");
    const Reddo2dTilemap *const ground = &s_game.tilemaps[1];
    cli_check(
        (ground->value[REDDO2D_TILEMAP_ANIMATION_FRAME_RATE] == REDDO2D_FIXED(1)) &&
            (ground->value[REDDO2D_TILEMAP_TILE_ANCHOR_X] == 32768) &&
            (ground->value[REDDO2D_TILEMAP_TILE_ANCHOR_Y] == 32768) &&
            (ground->value[REDDO2D_TILEMAP_SORT_ORDER] == REDDO2D_FIXED(REDDO2D_SORT_TOP_LEFT)) &&
            (ground->value[REDDO2D_TILEMAP_MATERIAL] == REDDO2D_FIXED(REDDO2D_MATERIAL_LIT)) &&
            (ground->value[REDDO2D_TILEMAP_DETECT_CHUNK_CULLING_BOUNDS] == REDDO2D_FIXED(REDDO2D_CHUNK_CULLING_AUTO)) &&
            (ground->rendering == REDDO2D_RENDERING_DEFAULT) && (ground->given == 0u) && (ground->line == 5u),
        "a tilemap statement with no key has each default");
    cli_check(((wall->given >> REDDO2D_TILEMAP_SORT_ORDER) & 1u) != 0u,
              "a tilemap statement marks the keys that its line gives");
}

static void tilemap_refusals_checked(void)
{
    cli_check(refused("game g\nmap one a.tmx\ntilemap two back\n", REDDO2D_NAME_UNKNOWN, 3u) &&
                  refused("game g\natlas one a.atlas\ntilemap one back\n", REDDO2D_NAME_UNKNOWN, 3u),
              "a tilemap of no map is a refusal at its line");
    cli_check(refused("game g\nmap one a.tmx\ntilemap one\n", REDDO2D_WORD_COUNT, 3u) &&
                  refused("game g\nmap one a.tmx\ntilemap one back tile_anchor_x\n", REDDO2D_WORD_COUNT, 3u),
              "a tilemap with no layer, or a key with no value, is a refusal");
    cli_check(refused("game g\nmap one a.tmx\ntilemap one back sort_order middle\n", REDDO2D_UNKNOWN, 3u) &&
                  refused("game g\nmap one a.tmx\ntilemap one back wobble 1\n", REDDO2D_UNKNOWN, 3u),
              "a sort order and a key with no meaning are refusals");
    cli_check(refused("game g\nmap one a.tmx\ntilemap one back animation_frame_rate -1\n", REDDO2D_RANGE, 3u) &&
                  refused("game g\nmap one a.tmx\ntilemap one back chunk_culling_bounds_x -1\n", REDDO2D_RANGE, 3u) &&
                  refused("game g\nmap one a.tmx\ntilemap one back chunk_culling_bounds_y -1\n", REDDO2D_RANGE, 3u),
              "a rate and a bound below 0 are refusals");
    cli_check(refused("game g\nmap one a.tmx\ntilemap one back rendering_layers 32\n", REDDO2D_RANGE, 3u) &&
                  refused("game g\nmap one a.tmx\ntilemap one back tile_anchor_x 40000\n", REDDO2D_RANGE, 3u),
              "a rendering layer past the 32 layers and an anchor past 16.16 are refusals");
    cli_check(refused("game g\nmap one a.tmx\ntilemap one back tile_anchor_x 1 tile_anchor_x 0\n", REDDO2D_TWICE, 3u),
              "a key of a tilemap that comes twice is a refusal");
    cli_check(refused("tilemap one back\ngame g\n", REDDO2D_NO_HEAD, 1u), "a tilemap before the head is a refusal");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    head_checked();
    objects_checked();
    rules_checked();
    grown_checked();
    codes_checked();
    turns_checked();
    refusals_checked();
    lights_checked();
    light_refusals_checked();
    camera_checked();
    bound_lights_checked();
    tilemaps_checked();
    tilemap_refusals_checked();
    placements_checked();
    parents_checked();
    children_checked();
    return cli_on_check();
}
