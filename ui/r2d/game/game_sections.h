// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_sections.h: the sections of the inspector of the game editor, as the components of the Unity editor. Each
// statement of the selection is a section, and so is each layer of the map. A section has a head over its rows, with
// the first words of its statement or the name of its layer. Each call here keeps no state, and the state machine is in
// game_editor.c.
#ifndef R2D_GAME_SECTIONS_H
#define R2D_GAME_SECTIONS_H
#include "game_editor.h"
#include "game_hierarchy.h"

// a section: its kind, the place of its first row, and the text of its head with its bytes
typedef struct
{
    unsigned int kind;
    unsigned int first;
    char text[R2D_GAME_SECTION_BYTES];
    unsigned int length;
} GameSection;

// 1 where the section has a head, else 0
unsigned int game_sections_headed(const GameSection *section);

// The sections and their count, then the count of the rows of the inspector. Last, 1 for each kind whose section hides
// its rows
typedef struct
{
    const GameSection *sections;
    unsigned int count;
    unsigned int rows;
    const unsigned char *closed;
} GameSectionsView;

// 1 where the section `section` of `view` has a head and hides its rows, else 0
unsigned int game_sections_closed(const GameSectionsView *view, const GameSection *section);

// the count of the lines on show of all the sections of `view`
unsigned int game_sections_lines(const GameSectionsView *view);

// The line `at` of those on show of `view` into `line_out`. 0 where `view` has no such line, else 1
int game_sections_line(const GameSectionsView *view, unsigned int at, R2dGameSectionLine *line_out);

// 1 where the row `row` of the inspector is in a section of `view` that shows its rows, else 0
int game_sections_shows(const GameSectionsView *view, unsigned int row);

#endif
