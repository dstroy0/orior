// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_sections.c: the sections of the inspector of the game editor (game_sections.h). The sections are a static table
// at a bound that the build proves, as the rows of the inspector are (game_inspector.c). Each kind has one section at
// most, thus the count of the kinds bounds the table. A row that stands alone is a head statement with no line
#include "game_sections.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// a section: its kind, the place of its first row, and the text of its head with its bytes
typedef struct
{
    unsigned int kind;
    unsigned int first;
    char text[R2D_GAME_SECTION_BYTES];
    unsigned int length;
} GameSection;

// The sections and their count, then the count of the rows of the inspector. Last, 1 for each kind whose section
// hides its rows
typedef struct
{
    GameSection sections[R2D_GAME_SECTION_KINDS];
    unsigned int count;
    unsigned int rows;
    unsigned char closed[R2D_GAME_SECTION_KINDS];
} GameSections;

static GameSections s_sections;

// 1 where the section has a head, else 0
static unsigned int sections_headed(const GameSection *section)
{
    return (section->kind != R2D_GAME_SECTION_NONE) ? 1u : 0u;
}

// 1 where the section has a head and hides its rows, else 0
static unsigned int sections_closed(const GameSection *section)
{
    return (sections_headed(section) != 0u) ? s_sections.closed[section->kind] : 0u;
}

// the count of the rows of the section at the place `index`, on show or not
static unsigned int sections_rows(unsigned int index)
{
    const unsigned int next =
        ((index + 1u) < s_sections.count) ? s_sections.sections[index + 1u].first : s_sections.rows;
    return next - s_sections.sections[index].first;
}

// the count of the lines on show of the section at the place `index`
static unsigned int sections_shown(unsigned int index)
{
    const GameSection *const section = &s_sections.sections[index];
    return sections_headed(section) + ((sections_closed(section) != 0u) ? 0u : sections_rows(index));
}

void r2d_game_sections_cleared(const R2dGameSectionsCfg *args)
{
    (void)args;
    s_sections.count = 0u;
    s_sections.rows = 0u;
}

void r2d_game_sections_added(const R2dGameSectionsCfg *args)
{
    if (s_sections.count >= R2D_GAME_SECTION_KINDS)
    {
        return;
    }
    GameSection *const section = &s_sections.sections[s_sections.count];
    section->kind = args->kind;
    section->first = args->row;
    section->length = (args->length < R2D_GAME_SECTION_BYTES) ? args->length : (R2D_GAME_SECTION_BYTES - 1u);
    if (section->length != 0u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = section->text, .src = args->text, .bytes = section->length);
    }
    section->text[section->length] = '\0';
    s_sections.count += 1u;
}

void r2d_game_sections_ended(const R2dGameSectionsCfg *args)
{
    s_sections.rows = args->row;
}

unsigned int r2d_game_sections_lines(const R2dGameSectionsCfg *args)
{
    (void)args;
    unsigned int lines = 0u;
    for (unsigned int index = 0u; index < s_sections.count; index += 1u)
    {
        lines += sections_shown(index);
    }
    return lines;
}

int r2d_game_sections_line(const R2dGameSectionsCfg *args)
{
    unsigned int left = args->at;
    unsigned int index = 0u;
    while ((index < s_sections.count) && (left >= sections_shown(index)))
    {
        left -= sections_shown(index);
        index += 1u;
    }
    if (index >= s_sections.count)
    {
        return 0;
    }
    const GameSection *const section = &s_sections.sections[index];
    const unsigned int headed = sections_headed(section);
    const int head = (headed != 0u) && (left == 0u);
    *args->line_out = (R2dGameSectionLine){.head = head ? 1u : 0u,
                                           .index = head ? index : (section->first + left - headed),
                                           .text = section->text,
                                           .length = section->length,
                                           .closed = sections_closed(section),
                                           .stepped = head ? 0u : headed};
    return 1;
}

void r2d_game_sections_turned(const R2dGameSectionsCfg *args)
{
    if ((args->index >= s_sections.count) || (sections_headed(&s_sections.sections[args->index]) == 0u))
    {
        return;
    }
    const unsigned char closed = (sections_closed(&s_sections.sections[args->index]) == 0u) ? 1u : 0u;
    s_sections.closed[s_sections.sections[args->index].kind] = closed;
    for (unsigned int index = 0u; args->every && (index < s_sections.count); index += 1u)
    {
        if (sections_headed(&s_sections.sections[index]) != 0u)
        {
            s_sections.closed[s_sections.sections[index].kind] = closed;
        }
    }
}

int r2d_game_sections_shows(const R2dGameSectionsCfg *args)
{
    unsigned int index = 0u;
    while (((index + 1u) < s_sections.count) && (s_sections.sections[index + 1u].first <= args->row))
    {
        index += 1u;
    }
    return (args->row < s_sections.rows) && (index < s_sections.count) &&
           (sections_closed(&s_sections.sections[index]) == 0u);
}
