// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_sections.c: the calls of game_sections.h, with the steps that only they take
#include "game_sections.h"
#include "../../../includes/base/arith/arith.h"
#include "../../../includes/base/system_calls/query_internal.h"
#include "../../../includes/develop/editor/document.h"
#include "../../../includes/develop/editor/view.h"
#include "../../../includes/graphics/compositor/compositor.h"
#include "../../../includes/graphics/compositor/compositor_internal.h"
#include "../../../includes/program/command_line/command_line_base.h"
#include "../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../includes/program/command_line/commands.h"
#include "../../../includes/reddo/reddo2d/answer.h"
#include "../../../includes/reddo/reddo2d/game.h"
#include "../../../includes/reddo/reddo2d/play.h"
#include "../../../includes/reddo/reddo2d/runner.h"
#include "../../../includes/reddo/reddo2d/statement.h"
#include "../../../includes/reddo/reddo2d/transform.h"
#include "../../../includes/reddo/reddo2d/world.h"
#include "../../../includes/text/messages/messages.h"
#include "../../../includes/text/text.h"
#include "../../../includes/window/image.h"
#include "../../../includes/window/input_event.h"
#include "../console.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_dispatch_layout.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"
#include "verba_scribo/verba_scribo.h"

// 1 where the section has a head, else 0
unsigned int game_sections_headed(const GameSection *section)
{
    return (section->kind != R2D_GAME_SECTION_NONE) ? 1u : 0u;
}

unsigned int game_sections_closed(const GameSectionsView *view, const GameSection *section)
{
    return (game_sections_headed(section) != 0u) ? view->closed[section->kind] : 0u;
}

// the count of the rows of the section at the place `index` of `view`, on show or not
static unsigned int sections_rows(const GameSectionsView *view, unsigned int index)
{
    const unsigned int next = ((index + 1u) < view->count) ? view->sections[index + 1u].first : view->rows;
    return next - view->sections[index].first;
}

// the count of the lines on show of the section at the place `index` of `view`
static unsigned int sections_shown(const GameSectionsView *view, unsigned int index)
{
    const GameSection *const section = &view->sections[index];
    return game_sections_headed(section) +
           ((game_sections_closed(view, section) != 0u) ? 0u : sections_rows(view, index));
}

unsigned int game_sections_lines(const GameSectionsView *view)
{
    unsigned int lines = 0u;
    for (unsigned int index = 0u; index < view->count; index += 1u)
    {
        lines += sections_shown(view, index);
    }
    return lines;
}

int game_sections_line(const GameSectionsView *view, unsigned int at, R2dGameSectionLine *line_out)
{
    unsigned int left = at;
    unsigned int index = 0u;
    while ((index < view->count) && (left >= sections_shown(view, index)))
    {
        left -= sections_shown(view, index);
        index += 1u;
    }
    if (index >= view->count)
    {
        return 0;
    }
    const GameSection *const section = &view->sections[index];
    const unsigned int headed = game_sections_headed(section);
    const int head = (headed != 0u) && (left == 0u);
    *line_out = (R2dGameSectionLine){.head = head ? 1u : 0u,
                                     .index = head ? index : (section->first + left - headed),
                                     .text = section->text,
                                     .length = section->length,
                                     .closed = game_sections_closed(view, section),
                                     .stepped = head ? 0u : headed};
    return 1;
}

int game_sections_shows(const GameSectionsView *view, unsigned int row)
{
    unsigned int index = 0u;
    while (((index + 1u) < view->count) && (view->sections[index + 1u].first <= row))
    {
        index += 1u;
    }
    return (row < view->rows) && (index < view->count) && (game_sections_closed(view, &view->sections[index]) == 0u);
}
