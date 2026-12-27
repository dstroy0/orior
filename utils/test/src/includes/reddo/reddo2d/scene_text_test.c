// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// scene_text_test.c: the check of the texts of the draw of the GUI. The read takes a `font` line, the `draw_gui` event
// and its `draw_text` action, and refuses each misuse. The bake puts each glyph of the texts into the atlas once. The
// lay puts a word, and the value of a variable as GameMaker writes a number, at its place in the window. It gives the
// box of the texts where they change. A condition, and an instance that is not visible, keep a text from the lay.
//
// A bake at the scale 2 draws the texts at the pixels of the window. A health bar fills from its first corner by its
// amount, in a color from red to green. Last, the bake refuses a character that the font does not hold, and an atlas
// with no room
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/scene.h"
#include "../../../ui/cli/cli_check.h"

// the side of the view
#define CHECK_WIDTH 32u
#define CHECK_HEIGHT 24u

// the color where nothing draws
#define CHECK_BLACK 0xff000000u

static double s_cell[1u << 16u];
static unsigned char s_block[1u << 20u];
static Compositor s_compositor;
static Reddo2dGame s_game;
static Reddo2dWorld s_world;
static Reddo2dScene s_scene;
static FontProgram s_program;
static Color s_pixels[CHECK_WIDTH * CHECK_HEIGHT * 4u];

// a font of 8 pixels: the letter I and the figures of a value, each one stroke down its cell
static const char s_font_text[] = "font check\n"
                                  "em 1000\n"
                                  "baseline 800\n"
                                  "glyph letter-i U+0049\nline 250 100 250 800 w 200\nend\n"
                                  "glyph figure-zero U+0030\nline 250 100 250 800 w 200\nend\n"
                                  "glyph figure-one U+0031\nline 250 100 250 800 w 200\nend\n"
                                  "glyph figure-two U+0032\nline 250 100 250 800 w 200\nend\n"
                                  "glyph figure-three U+0033\nline 250 100 250 800 w 200\nend\n"
                                  "glyph figure-four U+0034\nline 250 100 250 800 w 200\nend\n"
                                  "glyph figure-five U+0035\nline 250 100 250 800 w 200\nend\n"
                                  "glyph figure-six U+0036\nline 250 100 250 800 w 200\nend\n"
                                  "glyph figure-seven U+0037\nline 250 100 250 800 w 200\nend\n"
                                  "glyph figure-eight U+0038\nline 250 100 250 800 w 200\nend\n"
                                  "glyph figure-nine U+0039\nline 250 100 250 800 w 200\nend\n"
                                  "glyph minus U+002D\nline 100 450 400 450 w 100\nend\n"
                                  "glyph point U+002E\nline 250 750 250 800 w 100\nend\n";

// a word of the game, the score of the hero, and a word where the score is below 0
static const char s_text[] = "game text\n"
                             "view 32 24\n"
                             "font check.pen 8\n"
                             "object hero\n"
                             "variable hero score 3\n"
                             "instance hero 0 0\n"
                             "draw_gui draw_text(I px 2 2)\n"
                             "draw_gui.hero draw_text(self.score px 2 12)\n"
                             "draw_gui.hero self.score.below(0) draw_text(I px 20 2)\n";

// the length of a terminated text of the check, a few thousand bytes at most
static unsigned int length_of(const char *text)
{
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 16384u);
}

// the game text `text` read: the answer, with the line of a refusal into `line`
static unsigned int game_of(const char *text, unsigned int *line)
{
    Reddo2dGameCounts counts;
    if ((EMBED_CALL(reddo2d_game.counted, Reddo2dGameCfg, .text = text, .length = length_of(text),
                    .counts_out = &counts) != REDDO2D_READ) ||
        (EMBED_CALL(reddo2d_game.bytes, Reddo2dGameCfg, .counts = &counts) > EMBED_SIZEOF(s_cell)))
    {
        return REDDO2D_NO_CELL;
    }
    EMBED_CALL(reddo2d_game.laid, Reddo2dGameCfg, .counts = &counts, .cell = s_cell, .game = &s_game);
    return EMBED_CALL(reddo2d_game.read, Reddo2dGameCfg, .text = text, .length = length_of(text), .game = &s_game,
                      .owner = g_view_owner, .line_out = line);
}

// the read of the game text `text`: its answer, which must be `answer`, at the line `line`
static int refused(const char *text, unsigned int answer, unsigned int line)
{
    unsigned int at = 0u;
    return (game_of(text, &at) == answer) && (at == line);
}

// The compositor of the check begun with an atlas of `glyphs` glyphs, its surface open. Then the call makes the scene
// of the game, and the glyphs of its texts bake at the scale 1. The answer is the answer of the bake, with its line
// into `line`
static unsigned int baked(embed_u32 glyphs, unsigned int *line)
{
    const CompositorLimitsCfg limits = {64u, 64u, 64u, 4u, 8u, 64u, 1u, glyphs, 64u};
    unsigned int answer = EMBED_CALL(compositor_compositor.init, CompositorInitCfg, .compositor = &s_compositor,
                                     .limits = limits, .block = s_block, .bytes = EMBED_SIZEOF(s_block))
                              ? REDDO2D_READ
                              : REDDO2D_NO_CELL;
    answer = ((answer == REDDO2D_READ) &&
              EMBED_CALL(compositor_surface.open, CompositorSurfaceCfg, .compositor = &s_compositor, .surface = 0u,
                         .width = CHECK_WIDTH, .height = CHECK_HEIGHT, .clear = CHECK_BLACK, .retained = 0u))
                 ? REDDO2D_READ
                 : REDDO2D_NO_CELL;
    answer = (answer == REDDO2D_READ) ? EMBED_CALL(reddo2d_scene.made, Reddo2dSceneCfg, .scene = &s_scene,
                                                   .game_read = &s_game, .owner = g_view_owner, .line_out = line)
                                      : answer;
    return (answer == REDDO2D_READ) ? EMBED_CALL(reddo2d_scene.texts, Reddo2dSceneCfg, .scene = &s_scene,
                                                 .game_read = &s_game, .program = &s_program, .size = s_game.font_size,
                                                 .compositor = &s_compositor, .owner = g_view_owner, .line_out = line)
                                    : answer;
}

// The world drawn and composed, then its texts laid at the scale `scale` and shown over a raster at that scale. The box
// of the texts that changed goes into `box`. The answer is the count of the texts and the commands that do not go
static unsigned int drawn(unsigned int scale, CompositorRect *box)
{
    unsigned int refused_count =
        EMBED_CALL(reddo2d_scene.drawn, Reddo2dSceneCfg, .scene = &s_scene, .owner = g_view_owner,
                   .world_read = &s_world, .compositor = &s_compositor, .surface = 0u, .alpha = REDDO2D_FIXED(1));
    for (unsigned int at = 0u; at < (CHECK_WIDTH * CHECK_HEIGHT * 4u); at += 1u)
    {
        s_pixels[at] = CHECK_BLACK;
    }
    // a scale of the check is 2 at most, far inside an int
    const CompositorRect clip = {0, 0, (embed_i32)(CHECK_WIDTH * scale), (embed_i32)(CHECK_HEIGHT * scale)};
    Raster raster = {CHECK_WIDTH * scale, CHECK_HEIGHT * scale, s_pixels, EMBED_NULL, 0ULL, 0ULL, {0, 0, 0, 0}};
    refused_count += EMBED_CALL(reddo2d_scene.laid, Reddo2dSceneCfg, .scene = &s_scene, .owner = g_view_owner,
                                .world_read = &s_world, .compositor = &s_compositor, .scale = scale, .left = 0,
                                .top = 0, .clip = clip, .box_out = box);
    refused_count += EMBED_CALL(reddo2d_scene.shown, Reddo2dSceneCfg, .scene = &s_scene, .compositor = &s_compositor,
                                .raster = &raster, .clip = clip);
    return refused_count;
}

// the pixels of the last show that are not black, in the box of `width` by `height` at `x`, `y`, at the scale `scale`
static unsigned int lit_in(unsigned int scale, unsigned int x, unsigned int y, unsigned int width, unsigned int height)
{
    unsigned int lit = 0u;
    for (unsigned int row = y; row < (y + height); row += 1u)
    {
        for (unsigned int column = x; column < (x + width); column += 1u)
        {
            lit += (s_pixels[(row * CHECK_WIDTH * scale) + column] != CHECK_BLACK) ? 1u : 0u;
        }
    }
    return lit;
}

static void read_checked(void)
{
    unsigned int line = 0u;
    cli_check((game_of(s_text, &line) == REDDO2D_READ) && (s_game.font_size == 8u) && (s_game.font_line == 3u) &&
                  (s_game.count.rules == 3u),
              "a game reads its font and size, and the texts of its draw of the GUI");
    // the rules of the game come after the rules of an object in their event
    const Reddo2dRule *const word = &s_game.rules[2];
    cli_check((s_game.count.rules == 3u) && (word->event == REDDO2D_EVENT_DRAW_GUI) && (word->object == REDDO2D_NONE) &&
                  (word->action.verb == REDDO2D_VERB_DRAW_TEXT) && (word->action.variable == REDDO2D_NONE) &&
                  (word->action.name[0] == 'I') && (word->action.value[0] == REDDO2D_FIXED(2)),
              "a text of the game takes its word and its place");
    cli_check((s_game.count.rules == 3u) && (s_game.rules[0].action.variable == REDDO2D_VARIABLE_OWN),
              "a text of `self` takes the variable of the object of its event");
    cli_check(refused("game g\nfont f.pen 8\nstep draw_text(I px 0 0)\n", REDDO2D_UNKNOWN, 3u),
              "a text draws in the draw of the GUI alone");
    cli_check(refused("game g\nfont f.pen 8\ndraw_gui game.end\n", REDDO2D_UNKNOWN, 3u),
              "the draw of the GUI changes nothing in the world");
    cli_check(refused("game g\ndraw_gui draw_text(I px 0 0)\n", REDDO2D_NAME_UNKNOWN, 2u),
              "a text of a game with no font names nothing");
    cli_check(refused("game g\nfont f.pen 8\ndraw_gui draw_text(self.x px 0 0)\n", REDDO2D_NAME_UNKNOWN, 3u),
              "the draw of the GUI of the game has no `self`");
    cli_check(refused("game g\nfont f.pen 8\nobject o\ndraw_gui.o draw_text(self.sprite_index px 0 0)\n",
                      REDDO2D_UNKNOWN, 4u),
              "a sprite is no number to draw");
    cli_check(refused("game g\nfont f.pen 8\ndraw_gui draw_text(px 0 0)\n", REDDO2D_UNKNOWN, 3u),
              "a text takes no unit before its value");
    cli_check(refused("game g\nfont f.pen 8\ndraw_gui draw_text(I 0)\n", REDDO2D_WORD_COUNT, 3u),
              "a text takes its value and its place");
    cli_check(refused("game g\nfont f.pen 8\nfont f.pen 8\n", REDDO2D_TWICE, 3u), "a game has one font");
    cli_check(refused("game g\nfont f.pen 3\n", REDDO2D_RANGE, 2u), "the size of a font is 4 pixels at least");
    cli_check(refused("game g\nobject draw_text\n", REDDO2D_UNKNOWN, 2u), "an object must not take the name of a text");
}

static void drawn_checked(void)
{
    unsigned int line = 0u;
    cli_check((game_of(s_text, &line) == REDDO2D_READ) && (baked(64u, &line) == REDDO2D_READ),
              "the glyphs of the texts bake into the atlas");
    cli_check((s_scene.reddo_end - s_scene.reddo_first == 1u) && (s_scene.text_count[s_scene.reddo_first] == 1u) &&
                  (s_scene.text_baseline == REDDO2D_FIXED(6)),
              "the word of the game is a run of one glyph, with the baseline of the font at its size");
    cli_check((s_scene.figure_entry[0] != COMPOSITOR_NO_GLYPH) && (s_scene.figure_entry[11] != COMPOSITOR_NO_GLYPH) &&
                  (s_scene.figure_advance[0] > 0),
              "the figures of a value bake where a text draws a variable");
    cli_check(EMBED_CALL(reddo2d_world.begun, Reddo2dWorldCfg, .world = &s_world, .game = &s_game, .line_out = &line) ==
                  REDDO2D_READ,
              "the world of the check begins");
    CompositorRect box = {0, 0, 0, 0};
    const CompositorGlyph *const laid = s_scene.laid_glyphs;
    const embed_i32 baseline = s_scene.text_baseline;
    cli_check((drawn(1u, &box) == 0u) && (s_scene.laid_runs == 2u) && (s_scene.laid_glyphs_count == 2u) &&
                  (laid[0].x == REDDO2D_FIXED(2)) && (laid[0].y == (REDDO2D_FIXED(2) + baseline)) &&
                  (laid[1].y == (REDDO2D_FIXED(12) + baseline)),
              "the word of the game lays first, then the score of the hero, each at its place in the window");
    cli_check((box.width > 0) && (box.height > 0) && (box.x <= 2) && (box.y <= 2),
              "the texts of a first frame give the box that they cover");
    cli_check((lit_in(1u, 2u, 2u, 4u, 8u) != 0u) && (lit_in(1u, 20u, 2u, 4u, 8u) == 0u),
              "a glyph puts its pixels, and a text whose condition does not hold puts none");
    (void)drawn(1u, &box);
    cli_check((box.width == 0) && (box.height == 0), "texts that do not change give an empty box");
    s_world.variable[0][0] = REDDO2D_FIXED(3) / 2;
    (void)drawn(1u, &box);
    cli_check((s_scene.laid_glyphs_count == 5u) && (box.width > 0),
              "a value with a fraction has two figures after its point, and its change gives a box");
    s_world.variable[0][0] = REDDO2D_FIXED(-12);
    (void)drawn(1u, &box);
    const CompositorGlyph *const figures = &laid[1];
    cli_check((s_scene.laid_runs == 3u) && (figures[0].entry == s_scene.figure_entry[10]) &&
                  (figures[1].entry == s_scene.figure_entry[1]) && (figures[2].entry == s_scene.figure_entry[2]) &&
                  (figures[1].x == (figures[0].x + s_scene.figure_advance[10])),
              "a whole value below 0 has its sign and no point, and the condition that holds lays its text");
    s_world.flags[0] &= ~REDDO2D_VISIBLE;
    (void)drawn(1u, &box);
    cli_check(s_scene.laid_runs == 1u, "an instance that is not visible lays no text");
    s_world.flags[0] |= REDDO2D_VISIBLE | REDDO2D_INACTIVE;
    (void)drawn(1u, &box);
    cli_check(s_scene.laid_runs == 1u, "an instance that is not active lays no text");
    cli_check((EMBED_CALL(reddo2d_scene.texts, Reddo2dSceneCfg, .scene = &s_scene, .game_read = &s_game,
                          .program = &s_program, .size = s_game.font_size, .scale = 2u, .compositor = &s_compositor,
                          .owner = g_view_owner, .line_out = &line) == REDDO2D_READ) &&
                  (s_scene.text_scale == 2u) && (s_scene.text_baseline == REDDO2D_FIXED(13)),
              "the texts bake again at the scale of the window, at their size times the scale");
    cli_check((drawn(2u, &box) == 0u) && (laid[0].x == REDDO2D_FIXED(4)) &&
                  (laid[0].y == (REDDO2D_FIXED(4) + REDDO2D_FIXED(13))) && (lit_in(2u, 4u, 4u, 8u, 16u) != 0u) &&
                  (lit_in(2u, 2u, 2u, 2u, 2u) == 0u),
              "a text at the scale 2 lays at twice its place and draws at the pixels of the window");
}

// a bar of the health of the hero from left to right, and a bar of a quarter from right to left
static const char s_bars_text[] = "game bars\n"
                                  "view 32 24\n"
                                  "font check.pen 8\n"
                                  "object hero\n"
                                  "variable hero health 50\n"
                                  "instance hero 0 0\n"
                                  "draw_gui.hero draw_healthbar(self.health px 2 2 21 5)\n"
                                  "draw_gui draw_healthbar(25 px 30 10 11 13)\n";

// the count of the pixels of the last show of the color `color`, in the box of `width` by `height` at `x`, `y`
static unsigned int colored_in(Color color, unsigned int x, unsigned int y, unsigned int width, unsigned int height)
{
    unsigned int count = 0u;
    for (unsigned int row = y; row < (y + height); row += 1u)
    {
        for (unsigned int column = x; column < (x + width); column += 1u)
        {
            count += (s_pixels[(row * CHECK_WIDTH) + column] == color) ? 1u : 0u;
        }
    }
    return count;
}

static void bars_checked(void)
{
    unsigned int line = 0u;
    cli_check((game_of(s_bars_text, &line) == REDDO2D_READ) && (baked(64u, &line) == REDDO2D_READ) &&
                  (EMBED_CALL(reddo2d_world.begun, Reddo2dWorldCfg, .world = &s_world, .game = &s_game,
                              .line_out = &line) == REDDO2D_READ),
              "the game of the bars reads, and its world begins");
    CompositorRect box = {0, 0, 0, 0};
    // the color of a bar at half, from red to green
    const Color half = 0xff7f8000u;
    cli_check((drawn(1u, &box) == 0u) && (s_scene.laid_bars_count == 2u) &&
                  (colored_in(half, 2u, 2u, 10u, 4u) == 40u) && (colored_in(half, 12u, 2u, 10u, 4u) == 0u) &&
                  (box.x <= 2) && (box.width >= 29),
              "a bar at half fills half of its box from its first corner, and the bars give the box that they cover");
    // the color of a bar at a quarter
    const Color quarter = 0xffbf4000u;
    cli_check((colored_in(quarter, 26u, 10u, 5u, 4u) == 20u) && (colored_in(quarter, 11u, 10u, 15u, 4u) == 0u),
              "a bar whose first corner is on the right fills from the right");
    (void)drawn(1u, &box);
    cli_check((box.width == 0) && (box.height == 0), "bars that do not change give an empty box");
    s_world.variable[0][0] = REDDO2D_FIXED(100);
    (void)drawn(1u, &box);
    cli_check((colored_in(0xff00ff00u, 2u, 2u, 20u, 4u) == 80u) && (box.width > 0),
              "a full bar is green across its box, and its change gives a box");
}

static void refusals_checked(void)
{
    unsigned int line = 0u;
    cli_check((game_of("game g\nfont f.pen 8\ndraw_gui draw_text(Q px 0 0)\n", &line) == REDDO2D_READ) &&
                  (baked(64u, &line) == REDDO2D_NAME_UNKNOWN) && (line == 3u),
              "a character that the font does not hold stops the bake at the line of its text");
    cli_check((game_of(s_text, &line) == REDDO2D_READ) && (baked(4u, &line) == REDDO2D_TABLE_FULL) && (line == 8u),
              "an atlas with no room for the figures stops the bake at the line of the first value");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    unsigned int line = 0u;
    const unsigned int read =
        EMBED_CALL(font_program.read, FontProgramCfg, .text = s_font_text, .size = EMBED_SIZEOF(s_font_text) - 1u,
                   .owner = g_view_owner, .program_out = &s_program, .line_out = &line);
    cli_check(read == FONT_READ, "the font of the check reads");
    read_checked();
    drawn_checked();
    bars_checked();
    refusals_checked();
    EMBED_CALL(font_program.release, FontProgramCfg, .program = &s_program);
    return cli_on_check();
}
