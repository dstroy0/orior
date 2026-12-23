// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// console_test.c: the rows of the Console of r2d, with no window. A text puts a row, and the same text raises the count
// of its row. A full table lets the oldest row go, and a text past the bound of a row ends with three dots
#include "../../../../../ui/r2d/console.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../cli/cli_check.h"

// The state that main.c of r2d defines. The script gui_test.sh links the sources of r2d without main.c
R2d g_r2d;

// The rows give no text of r2d, and thus a text is a failure
void r2d_said(const R2dCfg *args)
{
    cli_check(0, args->text);
}

// The rows refuse nothing of r2d, and thus a refusal is a failure. The answer is 1, as main.c gives it
int r2d_refused(const R2dCfg *args)
{
    cli_check(0, args->text);
    return 1;
}

// the terminated `text` put into the Console
static void put(const char *text)
{
    EMBED_CALL(r2d_console.put, R2dConsoleCfg, .text = text,
               .length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR}));
}

// the count of the rows
static unsigned int rows(void)
{
    return EMBED_CALL(r2d_console.rows, R2dConsoleCfg, .at = 0u);
}

// whether the row at the place `at` has the text `text` and came `times` times
static int row_is(unsigned int at, const char *text, unsigned int times)
{
    const R2dConsoleRow *row = NULL;
    return EMBED_CALL(r2d_console.row, R2dConsoleCfg, .at = at, .row_out = &row) &&
           cellul.eq(&(CatenaFinitaCfg){.src = row->text, .other = text, .cap = R2D_CONSOLE_BYTES}) &&
           (row->length == cellul.len(&(CatenaFinitaCfg){.src = text, .cap = R2D_CONSOLE_BYTES})) &&
           (row->times == times);
}

// the text `row <number>` into the `room` bytes at `text`
static void numbered(char *text, size_t room, unsigned int number)
{
    VerbaLinea line = mmgr_line_over(text, room);
    mmgr_line_put(&line, "row ");
    mmgr_line_decimal(&line, number, 1u);
    (void)mmgr_line_finish(&line);
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    const R2dConsoleRow *row = NULL;
    cli_check((rows() == 0u) && (EMBED_CALL(r2d_console.last, R2dConsoleCfg, .at = 0u) == R2D_CONSOLE_ROWS),
              "a new Console has no row");
    put("");
    put("\nsecond line");
    cli_check(rows() == 0u, "an empty line puts no row");
    put("a.game:3: a name\r\nmore\n");
    put("b.game:1: a name");
    cli_check((rows() == 2u) && row_is(0u, "a.game:3: a name", 1u) && row_is(1u, "b.game:1: a name", 1u),
              "a row has the first line of its text");
    put("a.game:3: a name");
    cli_check((rows() == 2u) && row_is(0u, "a.game:3: a name", 2u) &&
                  (EMBED_CALL(r2d_console.last, R2dConsoleCfg, .at = 0u) == 0u),
              "the same text raises the count of its row, and that row came last");
    cli_check(!EMBED_CALL(r2d_console.row, R2dConsoleCfg, .at = 2u, .row_out = &row), "no row comes after the last");
    EMBED_CALL(r2d_console.put, R2dConsoleCfg, .text = "b.game:1: a name", .length = 16u, .type = R2D_CONSOLE_LOG);
    cli_check(
        (rows() == 3u) && row_is(1u, "b.game:1: a name", 1u) && row_is(2u, "b.game:1: a name", 1u) &&
            EMBED_CALL(r2d_console.row, R2dConsoleCfg, .at = 1u, .row_out = &row) && (row->type == R2D_CONSOLE_ERROR) &&
            EMBED_CALL(r2d_console.row, R2dConsoleCfg, .at = 2u, .row_out = &row) && (row->type == R2D_CONSOLE_LOG),
        "a log and an error with the same text are two rows");
    EMBED_CALL(r2d_console.cleared, R2dConsoleCfg, .at = 0u);
    cli_check(rows() == 0u, "Clear takes out each row");
    char text[R2D_CONSOLE_BYTES + 8u];
    for (unsigned int number = 0u; number < (R2D_CONSOLE_ROWS + 2u); number += 1u)
    {
        numbered(text, sizeof(text), number);
        put(text);
    }
    cli_check((rows() == R2D_CONSOLE_ROWS) && row_is(0u, "row 2", 1u) && row_is(R2D_CONSOLE_ROWS - 1u, "row 129", 1u),
              "a full Console lets its oldest rows go");
    EMBED_CALL(r2d_console.cleared, R2dConsoleCfg, .at = 0u);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = text, .val = 'a', .bytes = sizeof(text));
    EMBED_CALL(r2d_console.put, R2dConsoleCfg, .text = text, .length = R2D_CONSOLE_BYTES - 1u);
    EMBED_CALL(r2d_console.put, R2dConsoleCfg, .text = text, .length = R2D_CONSOLE_BYTES);
    cli_check(EMBED_CALL(r2d_console.row, R2dConsoleCfg, .at = 0u, .row_out = &row) &&
                  (row->length == R2D_CONSOLE_BYTES - 1u) && (row->text[R2D_CONSOLE_BYTES - 2u] == 'a'),
              "a text at the bound of a row stays whole");
    cli_check(EMBED_CALL(r2d_console.row, R2dConsoleCfg, .at = 1u, .row_out = &row) &&
                  (row->length == R2D_CONSOLE_BYTES - 1u) && (row->text[R2D_CONSOLE_BYTES - 5u] == 'a') &&
                  (row->text[R2D_CONSOLE_BYTES - 4u] == '.') && (row->text[R2D_CONSOLE_BYTES - 2u] == '.'),
              "a text past the bound of a row ends with three dots");
    return cli_on_check();
}
