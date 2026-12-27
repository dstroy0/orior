// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// view_size_test.c: the check of the size of the view in a world. A rule sets the size of the view or adds to it. The
// size before the step stays for the draw, and a size keeps from 1 pixel to the most of a view. The view follows its
// instance and stops at the room with the new size. The `outside_view` event reads the new size too.
//
// The digest holds the size only where a rule of the game can change it. Thus a game with no such rule gives the hash
// that the check holds. A new room shows its size at once. Last come the refusals of the two actions
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/world.h"
#include "../../../ui/cli/cli_check.h"

// the start and the factor of a FNV-1a hash of 64 bits
#define SIZE_START 0xcbf29ce484222325ULL
#define SIZE_FACTOR 0x100000001b3ULL

// the hash of the digests of 30 steps of the game that changes no size of its view
#define SIZE_HASH 13855365190318981683ULL

// the cell of the tables of the game, at the alignment of a double
static double s_cell[1u << 16u];
static Reddo2dGame s_game;
static Reddo2dWorld s_world;
static Reddo2dMap s_one;
static Reddo2dMap s_two;

// a game with a view that moves and no rule for its size
static const char s_still[] = "game still\n"
                              "view 320 180\n"
                              "object eye\n"
                              "instance eye 160 90\n"
                              "create view.set(px 4 6)\n"
                              "step.eye self.x.add(1)\n";

// a game that takes half the size of its view as it starts, and changes that size in each step
static const char s_zoom[] = "game zoom\n"
                             "view 320 180\n"
                             "object eye\n"
                             "instance eye 160 90\n"
                             "create.eye view.size.set(px 160 90)\n"
                             "step.eye view.size.add(px -100 10)\n";

// a game whose view follows an instance with a view of 100 by 60 pixels
static const char s_follow[] = "game follow\n"
                               "view 320 180\n"
                               "object eye\n"
                               "instance eye 160 90\n"
                               "create view.follow(eye)\n"
                               "create view.size.set(px 100 60)\n";

// A game whose instance at 200, 90 is out of a view of 160 by 90 pixels. The other instance is in a view at 30000, 0
// whose right side is past 32767 pixels
static const char s_outside[] = "game outside\n"
                                "view 320 180\n"
                                "object eye\n"
                                "object far\n"
                                "instance eye 200 40\n"
                                "instance far 30010 40\n"
                                "outside_view.eye self.depth.set(7)\n"
                                "outside_view.far self.depth.set(7)\n"
                                "key.A.down view.size.set(px 160 90)\n"
                                "key.B.down view.size.set(px 4096 90)\n"
                                "key.B.down view.set(px 30000 0)\n";

// a game of two rooms, and the object of the second one sets the size of the view
static const char s_rooms[] = "game rooms\n"
                              "view 64 48\n"
                              "map one one.tmx\n"
                              "map two two.tmx\n"
                              "object door\n"
                              "object eye\n"
                              "step.door room.goto(two)\n"
                              "create.eye view.size.set(px 32 24)\n";
static const char s_one_text[] = "<map width=\"8\" height=\"8\" tilewidth=\"16\" tileheight=\"16\">\n"
                                 " <objectgroup><object type=\"door\" x=\"8\" y=\"8\"/></objectgroup>\n"
                                 "</map>\n";
static const char s_two_text[] = "<map width=\"8\" height=\"8\" tilewidth=\"16\" tileheight=\"16\">\n"
                                 " <objectgroup><object type=\"eye\" x=\"8\" y=\"8\"/></objectgroup>\n"
                                 "</map>\n";

// the game text `text` read: the answer
static unsigned int game_of(const char *text)
{
    // a text of the check has a few hundred bytes
    const unsigned int length =
        (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    Reddo2dGameCounts counts;
    unsigned int line = 0u;
    if ((EMBED_CALL(reddo2d_game.counted, Reddo2dGameCfg, .text = text, .length = length, .counts_out = &counts) !=
         REDDO2D_READ) ||
        (EMBED_CALL(reddo2d_game.bytes, Reddo2dGameCfg, .counts = &counts) > EMBED_SIZEOF(s_cell)))
    {
        return REDDO2D_NO_CELL;
    }
    EMBED_CALL(reddo2d_game.laid, Reddo2dGameCfg, .counts = &counts, .cell = s_cell, .game = &s_game);
    return EMBED_CALL(reddo2d_game.read, Reddo2dGameCfg, .text = text, .length = length, .game = &s_game,
                      .owner = g_view_owner, .line_out = &line);
}

// the world begun from the game text `text`, in a room of 640 by 360 pixels. 1, or 0 for a refusal
static int world_of(const char *text)
{
    unsigned int line = 0u;
    return (game_of(text) == REDDO2D_READ) &&
           (EMBED_CALL(reddo2d_world.begun, Reddo2dWorldCfg, .world = &s_world, .game = &s_game, .room_width = 640u,
                       .room_height = 360u, .line_out = &line) == REDDO2D_READ);
}

// one step of the world of the check
static void stepped(void)
{
    (void)EMBED_CALL(reddo2d_world.stepped, Reddo2dWorldCfg, .world = &s_world);
}

// a game with no rule for the size of its view keeps the digest of each step
static void digest_checked(void)
{
    cli_check(world_of(s_still), "a game with no rule for the size of its view begins");
    unsigned long long hash = SIZE_START;
    for (unsigned int step = 0u; step < 30u; step += 1u)
    {
        stepped();
        unsigned char digest[REDDO2D_DIGEST_BYTES];
        EMBED_CALL(reddo2d_world.digest, Reddo2dWorldCfg, .world_read = &s_world, .digest_out = digest);
        for (unsigned int at = 0u; at < REDDO2D_DIGEST_BYTES; at += 1u)
        {
            hash = (hash ^ digest[at]) * SIZE_FACTOR;
        }
    }
    char text[64];
    VerbaLinea said = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&said, "  the hash of the still view is ");
    mmgr_line_decimal(&said, hash, 1u);
    mmgr_line_ch(&said, '\n');
    const embed_word length = mmgr_line_finish(&said);
    (void)platform_line_out_put(text, (unsigned long long)length);
    cli_check(hash == SIZE_HASH, "its steps have the digests that the check holds");
}

// 1 where the view of the world has the size `width` by `height` in whole pixels
static int sized(int width, int height)
{
    return (s_world.view_width == REDDO2D_FIXED(width)) && (s_world.view_height == REDDO2D_FIXED(height));
}

// 1 where the view had the size `width` by `height` in whole pixels before the step
static int sized_before(int width, int height)
{
    return (s_world.view_wprevious == REDDO2D_FIXED(width)) && (s_world.view_hprevious == REDDO2D_FIXED(height));
}

// the size that the rules of a game set and change
static void sizes_checked(void)
{
    cli_check(world_of(s_zoom), "a game with a size for its view begins");
    cli_check(sized(160, 90) && sized_before(160, 90),
              "a create event sets the size of the view, and the first draw has it");
    stepped();
    cli_check(sized(60, 100) && sized_before(160, 90),
              "a step adds to the size, and the size before it stays for the draw");
    stepped();
    cli_check(sized(1, 110) && sized_before(60, 100), "a size keeps to 1 pixel at least");
    for (unsigned int step = 0u; step < 400u; step += 1u)
    {
        stepped();
    }
    cli_check(sized(1, REDDO2D_VIEW_MOST), "and it keeps to the most of a view");
    unsigned char one[REDDO2D_DIGEST_BYTES];
    unsigned char other[REDDO2D_DIGEST_BYTES];
    EMBED_CALL(reddo2d_world.digest, Reddo2dWorldCfg, .world_read = &s_world, .digest_out = one);
    s_world.view_width += 1;
    EMBED_CALL(reddo2d_world.digest, Reddo2dWorldCfg, .world_read = &s_world, .digest_out = other);
    cli_check(EMBED_CALL(memor.cmp, MemoriaCfg, .src = one, .other = other, .bytes = EMBED_SIZEOF(one)) != 0,
              "the size is in the digest of a game that changes it");
}

// the view with its new size round the instance that it follows, and inside the room
static void follow_checked(void)
{
    cli_check(world_of(s_follow), "a game whose view follows an instance begins");
    stepped();
    cli_check((s_world.view_x == REDDO2D_FIXED(110)) && (s_world.view_y == REDDO2D_FIXED(60)),
              "the instance is in the middle of the view of 100 by 60");
    s_world.x[0] = REDDO2D_FIXED(630);
    s_world.y[0] = REDDO2D_FIXED(355);
    stepped();
    cli_check((s_world.view_x == REDDO2D_FIXED(540)) && (s_world.view_y == REDDO2D_FIXED(300)),
              "that view stops at the right and at the bottom of the room");
    s_world.view_width = REDDO2D_FIXED(REDDO2D_VIEW_MOST);
    s_world.x[0] = REDDO2D_FIXED(-32768);
    stepped();
    cli_check(s_world.view_x == 0, "a view wider than the room starts at the left of the room");
}

// the event of an instance out of the view reads the size of the view
static void outside_checked(void)
{
    cli_check(world_of(s_outside), "a game with an event out of its view begins");
    stepped();
    cli_check((s_world.depth[0] == 0) && (s_world.depth[1] == REDDO2D_FIXED(7)),
              "an instance at 200 is in a view of 320 pixels");
    EMBED_CALL(reddo2d_world.keyed, Reddo2dWorldCfg, .world = &s_world, .name = "A", .down = 1u);
    stepped();
    cli_check(s_world.depth[0] == REDDO2D_FIXED(7), "and it is out of a view of 160 pixels");
    s_world.depth[1] = 0;
    EMBED_CALL(reddo2d_world.keyed, Reddo2dWorldCfg, .world = &s_world, .name = "A", .down = 0u);
    EMBED_CALL(reddo2d_world.keyed, Reddo2dWorldCfg, .world = &s_world, .name = "B", .down = 1u);
    stepped();
    cli_check(s_world.depth[1] == 0, "a view whose right side is past 32767 pixels holds an instance inside it");
}

// the map text `text` read into `map` and finished: 1, or 0 for a refusal
static int map_of(const char *text, Reddo2dMap *map)
{
    unsigned int line = 0u;
    const unsigned int length =
        (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    return (EMBED_CALL(reddo2d_map.read, Reddo2dMapCfg, .text = text, .length = length, .map = map,
                       .owner = g_view_owner, .line_out = &line) == REDDO2D_READ) &&
           (EMBED_CALL(reddo2d_map.finished, Reddo2dMapCfg, .map = map, .owner = g_view_owner, .line_out = &line) ==
            REDDO2D_READ);
}

// a new room shows the size that its own objects set, with no way from the size of the room before it
static void room_checked(void)
{
    static const Reddo2dMap *const maps[2] = {&s_one, &s_two};
    unsigned int line = 0u;
    const int begins = (game_of(s_rooms) == REDDO2D_READ) && map_of(s_one_text, &s_one) && map_of(s_two_text, &s_two) &&
                       (EMBED_CALL(reddo2d_world.begun, Reddo2dWorldCfg, .world = &s_world, .game = &s_game,
                                   .maps = maps, .line_out = &line) == REDDO2D_READ);
    cli_check(begins && sized(64, 48) && sized_before(64, 48), "the first room has the size of the view of its game");
    stepped();
    cli_check((s_world.room == 1u) && sized(32, 24) && sized_before(32, 24),
              "the next room shows the size of its create event at once");
    EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_one, .owner = g_view_owner);
    EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &s_two, .owner = g_view_owner);
}

// the answer of a game whose create event has the action `action`
static unsigned int answer_of(const char *action)
{
    char text[256];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&line, "game sizes\nobject eye\ncreate ");
    mmgr_line_put(&line, action);
    mmgr_line_ch(&line, '\n');
    (void)mmgr_line_finish(&line);
    return game_of(text);
}

// the values that the two actions take and refuse
static void answers_checked(void)
{
    cli_check((answer_of("view.size.set(px 0 90)") == REDDO2D_RANGE) &&
                  (answer_of("view.size.set(px 90 0)") == REDDO2D_RANGE),
              "a size of 0 is out of the range");
    cli_check((answer_of("view.size.set(px 4097 90)") == REDDO2D_RANGE) &&
                  (answer_of("view.size.set(px 4096 1)") == REDDO2D_READ),
              "a size goes from 1 to 4096");
    cli_check((answer_of("view.size.add(px -4097 0)") == REDDO2D_RANGE) &&
                  (answer_of("view.size.add(px -4096 4096)") == REDDO2D_READ),
              "a change of a size goes from -4096 to 4096");
    cli_check((answer_of("view.size.set(px 90)") == REDDO2D_WORD_COUNT) &&
                  (answer_of("view.size.set(deg 90 90)") == REDDO2D_UNKNOWN),
              "a size has two numbers in pixels");
    cli_check((answer_of("view.set(px -10 0)") == REDDO2D_READ) && (s_game.view_sized == 0u) &&
                  (answer_of("view.size.add(px 1 1)") == REDDO2D_READ) && (s_game.view_sized == 1u),
              "the game names whether one of its rules changes the size");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    digest_checked();
    sizes_checked();
    follow_checked();
    outside_checked();
    room_checked();
    answers_checked();
    return cli_on_check();
}
