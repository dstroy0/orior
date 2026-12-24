// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_sections.h: the sections of the inspector of the game editor, as the components of the Unity editor. Each
// statement of the selection is a section, and so is each layer of the map. A section has a head over its rows, with
// the first words of its statement or the name of its layer. Each call here keeps no state, and the state machine is in
// game_editor.c.
#ifndef R2D_GAME_SECTIONS_H
#define R2D_GAME_SECTIONS_H
#include "game_editor.h"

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

#endif
