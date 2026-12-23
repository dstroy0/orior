// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_sections_test.c: the sections of the inspector of the game editor, with no window and no game. Three rows of an
// object stand under a head, one row stands alone, and two rows of a light stand under a head.
//
// A closed section hides its rows and keeps its head. Its state stays for the next section of its kind
#include "../../../../../ui/r2d/game/game_sections.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../cli/cli_check.h"

// The state that main.c of r2d defines. The script gui_test.sh links the sources of r2d without main.c
R2d g_r2d;

// The sections give no text of r2d, and thus a text is a failure
void r2d_said(const R2dCfg *args)
{
    cli_check(0, args->text);
}

// The sections refuse nothing of r2d, and thus a refusal is a failure. The answer is 1, as main.c gives it
int r2d_refused(const R2dCfg *args)
{
    cli_check(0, args->text);
    return 1;
}

// the sections of the check made again, as a new selection makes them
static void sections_made(void)
{
    EMBED_CALL(r2d_game_sections.cleared, R2dGameSectionsCfg, .at = 0u);
    EMBED_CALL(r2d_game_sections.added, R2dGameSectionsCfg, .kind = R2D_GAME_SECTION_OBJECT, .row = 0u,
               .text = "object hero", .length = 11u);
    EMBED_CALL(r2d_game_sections.added, R2dGameSectionsCfg, .kind = R2D_GAME_SECTION_NONE, .row = 3u);
    EMBED_CALL(r2d_game_sections.added, R2dGameSectionsCfg, .kind = R2D_GAME_SECTION_LIGHT, .row = 4u,
               .text = "light sun", .length = 9u);
    EMBED_CALL(r2d_game_sections.ended, R2dGameSectionsCfg, .row = 6u);
}

// the count of the lines on show
static unsigned int lines_seen(void)
{
    return EMBED_CALL(r2d_game_sections.lines, R2dGameSectionsCfg, .at = 0u);
}

// whether the line at the place `at` is the head `text` of the section `index`
static int head_is(unsigned int at, unsigned int index, const char *text)
{
    R2dGameSectionLine line;
    return EMBED_CALL(r2d_game_sections.line, R2dGameSectionsCfg, .at = at, .line_out = &line) && (line.head == 1u) &&
           (line.index == index) &&
           cellul.eq(&(CatenaFinitaCfg){.src = line.text, .other = text, .cap = R2D_GAME_SECTION_BYTES}) &&
           (line.length == cellul.len(&(CatenaFinitaCfg){.src = text, .cap = R2D_GAME_SECTION_BYTES}));
}

// whether the line at the place `at` is the row `index`, under a head where `stepped` is 1
static int row_is(unsigned int at, unsigned int index, unsigned int stepped)
{
    R2dGameSectionLine line;
    return EMBED_CALL(r2d_game_sections.line, R2dGameSectionsCfg, .at = at, .line_out = &line) && (line.head == 0u) &&
           (line.index == index) && (line.stepped == stepped);
}

// whether the row `row` is on show
static int row_shows(unsigned int row)
{
    return EMBED_CALL(r2d_game_sections.shows, R2dGameSectionsCfg, .row = row);
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    R2dGameSectionLine line;
    sections_made();
    cli_check(lines_seen() == 8u, "two heads and six rows are on show");
    cli_check(head_is(0u, 0u, "object hero") && row_is(1u, 0u, 1u) && row_is(3u, 2u, 1u),
              "the rows of the object stand under its head");
    cli_check(row_is(4u, 3u, 0u), "a row with no kind stands alone");
    cli_check(head_is(5u, 2u, "light sun") && row_is(6u, 4u, 1u) && row_is(7u, 5u, 1u),
              "the rows of the light stand under its head");
    cli_check(!EMBED_CALL(r2d_game_sections.line, R2dGameSectionsCfg, .at = 8u, .line_out = &line),
              "no line comes after the last row");
    EMBED_CALL(r2d_game_sections.turned, R2dGameSectionsCfg, .index = 0u);
    cli_check((lines_seen() == 5u) && head_is(0u, 0u, "object hero") && row_is(1u, 3u, 0u) && !row_shows(2u) &&
                  row_shows(3u),
              "a closed section hides its rows and keeps its head");
    sections_made();
    cli_check(lines_seen() == 5u, "the next section of a closed kind is closed");
    EMBED_CALL(r2d_game_sections.turned, R2dGameSectionsCfg, .index = 1u);
    cli_check(lines_seen() == 5u, "a row that stands alone does not close");
    EMBED_CALL(r2d_game_sections.turned, R2dGameSectionsCfg, .index = 2u, .every = 1);
    cli_check((lines_seen() == 3u) && !row_shows(0u) && !row_shows(5u), "with every, each section closes");
    EMBED_CALL(r2d_game_sections.turned, R2dGameSectionsCfg, .index = 0u, .every = 1);
    cli_check((lines_seen() == 8u) && row_shows(0u) && row_shows(5u), "with every, each section opens");
    cli_check(!row_shows(6u), "a row past the last is not on show");
    EMBED_CALL(r2d_game_sections.cleared, R2dGameSectionsCfg, .at = 0u);
    cli_check((lines_seen() == 0u) && !row_shows(0u), "with no section, no line is on show");
    return cli_on_check();
}
