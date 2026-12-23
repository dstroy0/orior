// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_sections.h: the sections of the inspector of the game editor, as the components of the Unity editor. Each
// statement of the selection is a section, and so is each layer of the map. A section has a head over its rows, with
// the first words of its statement or the name of its layer.
//
// A head opens and closes its rows. Its state goes with the kind of the statement and not with the selection. Thus a
// closed section of a light stays closed for each light. The inspector fills the sections (game_inspector.c), and the
// view of the game draws their lines (game_sections.c)
#ifndef R2D_GAME_SECTIONS_H
#define R2D_GAME_SECTIONS_H
#include "../../../includes/reddo/reddo2d/play.h"

typedef struct R2dGameSectionsCfg R2dGameSectionsCfg;

// The kinds of a section. A head statement of the game has the kind R2D_GAME_SECTION_HEAD plus its REDDO2D_HEAD_* code.
// A layer has the kind R2D_GAME_SECTION_LAYER plus its place in the map
#define R2D_GAME_SECTION_INSTANCE 0u
#define R2D_GAME_SECTION_OBJECT 1u
#define R2D_GAME_SECTION_LIGHT 2u
#define R2D_GAME_SECTION_POINT 3u
#define R2D_GAME_SECTION_HEAD 4u
#define R2D_GAME_SECTION_LAYER (R2D_GAME_SECTION_HEAD + REDDO2D_HEAD_GAME)
#define R2D_GAME_SECTION_KINDS (R2D_GAME_SECTION_LAYER + REDDO2D_MAP_LAYERS)
// the kind of a row that stands alone, with no head over it
#define R2D_GAME_SECTION_NONE 0xFFFFFFFFu

// the bytes of the text of a head: a statement, a gap and a name, with the 0 at the end
#define R2D_GAME_SECTION_BYTES (REDDO2D_CHAIN_BYTES + 32u)

// A line of the inspector. `head` is 1 for the head of a section, and 0 for a row. `index` is the place of the section
// or of the row. A head has its text and its bytes, and `closed` is 1 where its rows do not show. `stepped` is 1 for a
// row under a head
typedef struct
{
    unsigned int head;
    unsigned int index;
    const char *text;
    unsigned int length;
    unsigned int closed;
    unsigned int stepped;
} R2dGameSectionLine;

// each section taken out, before the inspector reads its rows again
void r2d_game_sections_cleared(const R2dGameSectionsCfg *args);
// A section of the kind `kind` from the row `row` to the row before that of the next section. Its head has the `length`
// bytes at `text`, cut at R2D_GAME_SECTION_BYTES
void r2d_game_sections_added(const R2dGameSectionsCfg *args);
// the end of the last section: `row` is the count of the rows of the inspector
void r2d_game_sections_ended(const R2dGameSectionsCfg *args);
// the count of the lines on show: each head, and each row whose section is open
unsigned int r2d_game_sections_lines(const R2dGameSectionsCfg *args);
// the line at the place `at` of those on show into `line_out`. 1, or 0 past them
int r2d_game_sections_line(const R2dGameSectionsCfg *args);
// The section at the place `index` closed or opened, the other of its two states. With `every`, each section takes the
// same state
void r2d_game_sections_turned(const R2dGameSectionsCfg *args);
// 1 where the row `row` is on show, else 0
int r2d_game_sections_shows(const R2dGameSectionsCfg *args);

struct R2dGameSectionsCfg
{
    unsigned int kind;
    unsigned int row;
    const char *text;
    unsigned int length;
    unsigned int at;
    unsigned int index;
    int every;
    R2dGameSectionLine *line_out;
};

typedef struct
{
    void (*cleared)(const R2dGameSectionsCfg *args);
    void (*added)(const R2dGameSectionsCfg *args);
    void (*ended)(const R2dGameSectionsCfg *args);
    unsigned int (*lines)(const R2dGameSectionsCfg *args);
    int (*line)(const R2dGameSectionsCfg *args);
    void (*turned)(const R2dGameSectionsCfg *args);
    int (*shows)(const R2dGameSectionsCfg *args);
} R2dGameSectionsNs;
EMBED_TABLE_LAYOUT(R2dGameSectionsNs, cleared, added, ended, lines, line, turned, shows);
EMBED_TABLE_STORAGE R2dGameSectionsNs r2d_game_sections EMBED_UNUSED = {
    .cleared = r2d_game_sections_cleared,
    .added = r2d_game_sections_added,
    .ended = r2d_game_sections_ended,
    .lines = r2d_game_sections_lines,
    .line = r2d_game_sections_line,
    .turned = r2d_game_sections_turned,
    .shows = r2d_game_sections_shows,
};

#endif
