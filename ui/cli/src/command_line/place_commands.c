// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// place_commands.c: the commands that act on the file on display and on the place of its cursor. Each is a row
// of one table with its function
#include "place_commands.h"

#include "view_opens.h"

#include "../databases/db_pane.h"

#include "../../../../includes/develop/editor/document.h"
#include "../../../../includes/develop/editor/view.h"
#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/text/edits.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"

// one place that Back and Forward go to: a file of the tree, and the place of the cursor in it
typedef struct
{
    char path[PATH_MAX_LEN];
    Position place;
} PlaceKept;

// The places in a ring. `first` is the oldest in the ring and `count` is how many there are. `at` is the place of the
// view. `going` is 1 from the command to the open that it asks for, and `goes` is 1 during that open
static struct
{
    PlaceKept kept[CLI_PLACES_MAX];
    unsigned int first;
    unsigned int count;
    unsigned int at;
    int going;
    int goes;
} s_places;

// The pin of the Outline. `asked` is 1 from the command to the open of the file that it names, and `opens` is 1 during
// that open
static struct
{
    char path[PATH_MAX_LEN];
    int asked;
    int opens;
    int changed;
} s_pin;

// one run of SQL: the cursor and its anchor, and whether the whole text runs. `started` is what came of it
typedef struct
{
    Position cursor;
    Position anchor;
    const char *root;
    int whole;
    int started;
} PlaceSql;

static int place_is(const char *one, const char *other)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = one, .other = other, .cap = LABEL_MAX_LEN});
}

// the message `id` as the notice of a refusal. Always 0
static int place_refused(const char *id)
{
    notice_post(&(NoticesCfg){.text = command_line_message(id), .failed = 1});
    return 0;
}

// The cursor of the view on display and its anchor, with the key of the view into `key`. 1, or 0 where no view is on
// display
static int place_cursor(char key[NAME_MAX_LEN], Position *cursor, Position *anchor)
{
    const int displayed = editor_view_displayed();
    // the view on display is among the views where it is not negative
    return (displayed >= 0) && editor_view_key(&(ViewAtCfg){.at = (unsigned int)displayed, .key_out = key}) &&
           view_cursor(&(ViewCursorCfg){.key = key, .cursor = cursor, .anchor = anchor});
}

// the path of the file on display into `path`. 1, or 0 where no file is on display
static int place_path(char path[PATH_MAX_LEN])
{
    const int displayed = editor_view_displayed();
    // the view on display is among the views where it is not negative
    return (displayed >= 0) && view_path_at(&(ViewAtCfg){.at = (unsigned int)displayed, .path_out = path});
}

// ---- Back and Forward ----

static PlaceKept *place_slot(unsigned int at)
{
    return &s_places.kept[(s_places.first + at) % CLI_PLACES_MAX];
}

// the file on display and its cursor written into the place that the view is at. The place stays where there is none
static void place_written(void)
{
    char key[NAME_MAX_LEN];
    char path[PATH_MAX_LEN];
    Position cursor;
    Position anchor;
    if (place_cursor(key, &cursor, &anchor) && place_path(path))
    {
        PlaceKept *const slot = place_slot(s_places.at);
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = slot->path, .src = path, .cap = EMBED_SIZEOF(slot->path)});
        slot->place = cursor;
    }
}

void cli_place_commands_left(void)
{
    s_places.goes = s_places.going;
    s_places.going = 0;
    s_pin.opens = s_pin.asked;
    s_pin.asked = 0;
    if (s_places.goes)
    {
        return;
    }
    if (s_places.count == 0u)
    {
        s_places.count = 1u;
        s_places.at = 0u;
        place_slot(0u)->path[0] = '\0';
    }
    place_written();
}

// the pin on the file at `path`, empty for none
static void place_pinned(const char *path)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_pin.path, .src = path, .cap = EMBED_SIZEOF(s_pin.path)});
    s_pin.changed = 1;
}

void cli_place_commands_came(void)
{
    char path[PATH_MAX_LEN];
    if (s_pin.opens && place_path(path))
    {
        place_pinned(path);
    }
    s_pin.opens = 0;
    if (s_places.goes)
    {
        s_places.goes = 0;
        return;
    }
    // the places after the one that the view left go, and the oldest goes where the ring is full
    s_places.count = s_places.at + 1u;
    if (s_places.count == CLI_PLACES_MAX)
    {
        s_places.first = (s_places.first + 1u) % CLI_PLACES_MAX;
        s_places.count -= 1u;
    }
    s_places.at = s_places.count;
    s_places.count += 1u;
    place_slot(s_places.at)->path[0] = '\0';
    place_written();
}

static int place_gone(const CliViewCommandsCfg *args)
{
    const int forward = place_is(args->name, "forward");
    const int there = forward ? ((s_places.at + 1u) < s_places.count) : (s_places.at > 0u);
    if (!there)
    {
        return 0;
    }
    const unsigned int to = forward ? (s_places.at + 1u) : (s_places.at - 1u);
    const PlaceKept *const slot = place_slot(to);
    // a place with no file is none to go to
    if (slot->path[0] == '\0')
    {
        return 0;
    }
    place_written();
    s_places.at = to;
    s_places.going = cli_view_opens_place(slot->path, &slot->place);
    return s_places.going;
}

// ---- the runs of SQL ----

// the byte of `length` bytes of `text` where `place` is
static unsigned long long place_byte(const char *text, unsigned long long length, Position place)
{
    unsigned long long at = 0ULL;
    for (unsigned long long line = 0ULL; (line < place.line) && (at < length); line += 1ULL)
    {
        const char *const end = cellul.chr(&(CatenaFinitaCfg){.src = text + at, .cap = length - at, .byte = '\n'});
        // Explicit cast takes a distance that is never negative, as the end is at or after the text
        at = (end != EMBED_NULL) ? (unsigned long long)(end - text) + 1ULL : length;
    }
    const char *const end = cellul.chr(&(CatenaFinitaCfg){.src = text + at, .cap = length - at, .byte = '\n'});
    const unsigned long long size = (end != EMBED_NULL) ? (unsigned long long)(end - text) - at : length - at;
    // a column is far inside what an unsigned int counts
    return at + EMBED_CALL(edits_line.text_byte_get, EditsLineCfg, .line = text + at, .size = size,
                           .col = (unsigned int)place.col);
}

// The SQL of the run sent to the connection of the Database pane. It is the whole text, or the choice where the view
// has one. Else it is the statement at the cursor, from the `;` before it to the `;` after it
static void place_sql_read(const EachTextLengthCfg *args)
{
    PlaceSql *const run = args->context;
    const char *const text = args->text;
    unsigned long long from = 0ULL;
    unsigned long long to = args->length;
    if (!run->whole)
    {
        const unsigned long long cursor = place_byte(text, args->length, run->cursor);
        const unsigned long long anchor = place_byte(text, args->length, run->anchor);
        from = (anchor < cursor) ? anchor : cursor;
        to = (anchor < cursor) ? cursor : anchor;
        if (from == to)
        {
            const char *const before = cellul.chr_last(&(CatenaFinitaCfg){.src = text, .cap = from, .byte = ';'});
            const char *const after =
                cellul.chr(&(CatenaFinitaCfg){.src = text + from, .cap = args->length - from, .byte = ';'});
            // Explicit casts take distances from the start of the text, which are never negative
            from = (before != EMBED_NULL) ? (unsigned long long)(before - text) + 1ULL : 0ULL;
            to = (after != EMBED_NULL) ? (unsigned long long)(after - text) : args->length;
        }
    }
    // the blanks at the two ends stay out
    from += cellul.span(&(CatenaFinitaCfg){.src = text + from, .cap = to - from, .other = TEXT_WHITE});
    to -= (to > from) ? cellul.span_last(&(CatenaFinitaCfg){.src = text + from, .cap = to - from, .other = TEXT_WHITE})
                      : 0ULL;
    run->started = (to > from) && EMBED_CALL(cli_db_pane.run, CliDbPaneCfg, .statement = text + from, .size = to - from,
                                             .answered = 0, .root = run->root);
}

static int place_sql(const CliViewCommandsCfg *args)
{
    char key[NAME_MAX_LEN];
    PlaceSql run = {.root = args->root, .whole = place_is(args->name, "run-sql-file")};
    if (!place_cursor(key, &run.cursor, &run.anchor))
    {
        return place_refused("sql.no-file");
    }
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = place_sql_read, .context = &run);
    return run.started || place_refused("sql.busy");
}

// ---- the pin of the Outline ----

// The Outline stays on the file on display with no word, and on the file of the word, which opens first. The word
// `none` ends the pin
static int place_pin(const CliViewCommandsCfg *args)
{
    if (args->count != 0u)
    {
        if (place_is(args->words[0], "none"))
        {
            place_pinned("");
            return 1;
        }
        s_pin.asked = cli_view_opens_file(args->words[0]);
        return s_pin.asked;
    }
    char path[PATH_MAX_LEN];
    if (!place_path(path))
    {
        return 0;
    }
    place_pinned(path);
    return 1;
}

const char *cli_place_commands_pinned(void)
{
    return s_pin.path;
}

void cli_place_commands_pin_ended(void)
{
    s_pin.path[0] = '\0';
}

int cli_place_commands_pin_taken(void)
{
    const int changed = s_pin.changed;
    s_pin.changed = 0;
    return changed;
}

int cli_place_commands_command(const CliViewCommandsCfg *args)
{
    static const struct
    {
        const char *name;
        int (*run)(const CliViewCommandsCfg *args);
    } s_commands[] = {
        {"back", place_gone},        {"forward", place_gone},      {"outline-pin", place_pin},
        {"run-sql-file", place_sql}, {"run-statement", place_sql},
    };
    for (unsigned int at = 0u; at < EMBED_SIZEOF(s_commands) / EMBED_SIZEOF(s_commands[0]); at += 1u)
    {
        if (place_is(args->name, s_commands[at].name))
        {
            *args->ran_out = s_commands[at].run(args);
            return 1;
        }
    }
    return 0;
}
