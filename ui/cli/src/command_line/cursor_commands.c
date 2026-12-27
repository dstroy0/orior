// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cursor_commands.c: the commands that move the cursor of the view on display, each a row of one table with its
// function
#include "cursor_commands.h"

#include "../code/crumbs.h"
#include "../editor/change_shown.h"

#include "../../../../includes/develop/editor/view.h"
#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"

static unsigned int s_wish;
static int s_compares;

static int cursor_is(const char *one, const char *other)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = one, .other = other, .cap = LABEL_MAX_LEN});
}

// the key of the view on display into `key`, and the line of its cursor into `line`. 1, or 0 with a notice where no
// file is on display
static int cursor_view(char key[NAME_MAX_LEN], unsigned long long *line)
{
    const int displayed = editor_view_displayed();
    Position cursor = {0ULL, 0ULL};
    Position anchor = {0ULL, 0ULL};
    // the view on display is among the views where it is not negative
    if ((displayed < 0) || !editor_view_key(&(ViewAtCfg){.at = (unsigned int)displayed, .key_out = key}) ||
        !view_cursor(&(ViewCursorCfg){.key = key, .cursor = &cursor, .anchor = &anchor}))
    {
        notice_post(&(NoticesCfg){.text = command_line_message("editor.no-file"), .failed = 1});
        return 0;
    }
    *line = cursor.line;
    return 1;
}

// the input `input` given to the view `key`, which the window then takes at its cursor. 1, or 0 where the view refused
static int cursor_put(const char *key, const ViewInput *input)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if (!EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = input, .err_msg = &err_msg))
    {
        return 0;
    }
    s_wish |= CLI_CURSOR_WISH_PLACED;
    return 1;
}

// ---- the places ----

// The place `<line>:<col>` that the word `text` has at `at`, each number from 1, into `place`, and the byte past it
// into `end`. 1, or 0 where no place is there
static int cursor_place_read(const char *text, unsigned long long size, unsigned long long at, Position *place,
                             unsigned long long *end)
{
    unsigned long long line_end = at;
    const unsigned long long line =
        EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = text, .at = at, .size = size, .end = &line_end);
    if ((line_end == at) || (line_end >= size) || (text[line_end] != ':'))
    {
        return 0;
    }
    unsigned long long col_end = line_end + 1ULL;
    const unsigned long long col = EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = text, .at = line_end + 1ULL,
                                              .size = size, .end = &col_end);
    if ((col_end == line_end + 1ULL) || (line == 0ULL) || (col == 0ULL))
    {
        return 0;
    }
    *place = (Position){line - 1ULL, col - 1ULL};
    *end = col_end;
    return 1;
}

// The anchor and the place of the word `<line>:<col>[-<line>:<col>]`, the same place in both where it has one. 1, or 0
// where the word reads as neither
static int cursor_places_read(const char *word, Position *anchor, Position *place)
{
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = word, .cap = NAME_MAX_LEN});
    unsigned long long end = 0ULL;
    if (!cursor_place_read(word, size, 0ULL, anchor, &end))
    {
        return 0;
    }
    *place = *anchor;
    return (end == size) ||
           ((word[end] == '-') && cursor_place_read(word, size, end + 1ULL, place, &end) && (end == size));
}

// The cursor of the number in the first word put at the place of the second. Cursor 0 is the view's own, and a number
// one past the last adds a cursor. The view refuses a number past that
static int cursor_set(const CliViewCommandsCfg *args)
{
    char key[NAME_MAX_LEN];
    unsigned long long line = 0ULL;
    if (!cursor_view(key, &line))
    {
        return 0;
    }
    const char *const word = (args->count == 2u) ? args->words[0] : "";
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = word, .cap = NAME_MAX_LEN});
    unsigned long long end = 0ULL;
    const unsigned long long number =
        EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = word, .at = 0ULL, .size = size, .end = &end);
    ViewInput input = {.type = VIEW_CURSOR, .row = number};
    const int fits = (size != 0ULL) && (end == size) && (number <= (unsigned long long)VIEW_CURSORS) &&
                     cursor_places_read(args->words[1], &input.from, &input.to) && cursor_put(key, &input);
    return fits || EMBED_CALL(cli_view_commands.ask, CliViewCommandsCfg, .name = args->name);
}

// ---- the breadcrumbs ----

// the cursor at the declaration that the word names, a row of the breadcrumbs' menu
static int cursor_symbol(const CliViewCommandsCfg *args)
{
    char key[NAME_MAX_LEN];
    unsigned long long line = 0ULL;
    Position place = {0ULL, 0ULL};
    if (!cursor_view(key, &line))
    {
        return 0;
    }
    if ((args->count == 0u) || !EMBED_CALL(cli_crumbs.go, CliCrumbsCfg, .text = args->words[0], .place_out = &place))
    {
        return EMBED_CALL(cli_view_commands.ask, CliViewCommandsCfg, .name = args->name);
    }
    return cursor_put(key, &(ViewInput){.type = VIEW_POSITION, .row = place.line, .column = place.col});
}

static int cursor_crumbs(const CliViewCommandsCfg *args)
{
    const int on = EMBED_CALL(cli_view_commands.switched, CliViewCommandsCfg, .words = args->words,
                              .count = args->count, .on = EMBED_CALL(cli_crumbs.displayed, CliCrumbsCfg, .at = 0u));
    EMBED_CALL(cli_crumbs.displayed_set, CliCrumbsCfg, .on = on);
    s_wish |= CLI_CURSOR_WISH_CRUMBS;
    return 1;
}

// ---- the changes ----

// the notice that there is no change to show. Always 0
static int cursor_unchanged(void)
{
    notice_post(&(NoticesCfg){.text = command_line_message("change-peek.no-change-displayed"), .failed = 1});
    return 0;
}

static int cursor_change(const CliViewCommandsCfg *args)
{
    (void)args;
    char key[NAME_MAX_LEN];
    unsigned long long line = 0ULL;
    if (!cursor_view(key, &line))
    {
        return 0;
    }
    if (!cli_change_shown_at(key, line))
    {
        return cursor_unchanged();
    }
    return 1;
}

// the change after the cursor or before it, on display with the cursor on its first line
static int cursor_change_step(const CliViewCommandsCfg *args)
{
    const int next = cursor_is(args->name, "next-change");
    if (s_compares)
    {
        s_wish |= next ? CLI_CURSOR_WISH_NEXT : CLI_CURSOR_WISH_PREVIOUS;
        return 1;
    }
    char key[NAME_MAX_LEN];
    unsigned long long line = 0ULL;
    if (!cursor_view(key, &line))
    {
        return 0;
    }
    if (!cli_change_shown_step(key, line, next ? 1 : -1, &line))
    {
        return cursor_unchanged();
    }
    return cursor_put(key, &(ViewInput){.type = VIEW_POSITION, .row = line});
}

// ---- the table ----

void cli_cursor_commands_compares(int on)
{
    s_compares = on;
}

unsigned int cli_cursor_commands_wish_taken(void)
{
    const unsigned int wish = s_wish;
    s_wish = 0u;
    return wish;
}

int cli_cursor_commands_command(const CliViewCommandsCfg *args)
{
    static const struct
    {
        const char *name;
        int (*run)(const CliViewCommandsCfg *args);
    } s_commands[] = {
        {"breadcrumbs", cursor_crumbs},      {"change-peek", cursor_change},          {"cursor", cursor_set},
        {"next-change", cursor_change_step}, {"previous-change", cursor_change_step}, {"symbol-go", cursor_symbol},
    };
    for (unsigned int at = 0u; at < EMBED_SIZEOF(s_commands) / EMBED_SIZEOF(s_commands[0]); at += 1u)
    {
        if (cursor_is(args->name, s_commands[at].name))
        {
            *args->ran_out = s_commands[at].run(args);
            return 1;
        }
    }
    return 0;
}
