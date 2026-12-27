// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_text_test.c: the check of the texts that r2d has open. Each write gives the text that it must, one undo takes a
// step back whole, and one redo puts it in again. The file on the disk stays as it is until a save, and a change by
// another program loses no edit
#include "../../../../../includes/base/system_calls/query_internal.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/r2d_text.h"
#include "../cli/cli_check.h"

// the check has no window that says a reason
void r2d_said(const R2dCfg *args)
{
    (void)args;
}

int r2d_refused(const R2dCfg *args)
{
    (void)args;
    return 1;
}

#define CHECK_TEXT 512u
// the lines of a text that one read of the pages does not hold, and the bytes of each line
#define CHECK_MANY (FILE_PAGE_READ_LINES + 5000u)
#define CHECK_LINE 8u

static char s_root[PATH_MAX_LEN];
static char s_now[CHECK_TEXT];
static char s_many[(CHECK_MANY * CHECK_LINE) + 1u];

static embed_word length_of(const char *text)
{
    return EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = EMBED_SIZEOF(s_many));
}

static void now_taken(const EachTextLengthCfg *args)
{
    // a text of the check is below CHECK_TEXT bytes, and the end of the text comes with it
    const embed_word bytes = (args->length < CHECK_TEXT) ? ((embed_word)args->length + 1u) : 0u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_now, .src = args->text, .bytes = bytes);
}

// 1 where the whole text `key` is `text`, and its marks count its lines
static int text_is(const char *key, const char *text)
{
    s_now[0] = '\0';
    (void)EMBED_CALL(r2d_text.whole, R2dTextCfg, .key = key, .each = now_taken);
    R2dTextMarks marks;
    const Position end = EMBED_CALL(r2d_text.end, R2dTextCfg, .text = text, .length = length_of(text));
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_now, .other = text, .cap = CHECK_TEXT) &&
           r2d_text_marks(key, &marks) && (marks.lines == (end.line + 1ULL));
}

static void file_opened(const char *name, const char *text, char *key)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = name, .joined = path);
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, EMBED_SIZEOF(why));
    cli_check(
        platform_file_written(path, text, length_of(text)) &&
            EMBED_CALL(r2d_text.opened, R2dTextCfg, .root = s_root, .path = name, .key_out = key, .err_msg = &err_msg),
        name);
}

static int stepped(const char *key, const char *name)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, EMBED_SIZEOF(why));
    return EMBED_CALL(r2d_text.stepped, R2dTextCfg, .key = key, .name = name, .err_msg = &err_msg);
}

static int cursor_is(const char *key, unsigned long long line, unsigned long long col)
{
    Position cursor = {~0ULL, ~0ULL};
    return EMBED_CALL(r2d_text.cursor, R2dTextCfg, .key = key, .cursor = &cursor) && (cursor.line == line) &&
           (cursor.col == col);
}

// A write: its span, its text, the whole text after it, and the cursor after it
typedef struct
{
    Position from;
    Position to;
    const char *put;
    const char *made;
    Position cursor;
    const char *what;
} CheckWrite;

// each write alone in a text of its own, then one undo and one redo
static void writes_checked(void)
{
    static const char s_start[] = "one\nt\xc3\xa9\xf0\x9f\x98\x80o\nthree\nfour";
    static const CheckWrite s_writes[] = {
        {{1ULL, 0ULL}, {2ULL, 0ULL}, "a\nb\n", "one\na\nb\nthree\nfour", {3ULL, 0ULL}, "whole lines"},
        {{1ULL, 0ULL}, {3ULL, 0ULL}, "", "one\nfour", {1ULL, 0ULL}, "whole lines that go out"},
        {{0ULL, 1ULL}, {0ULL, 2ULL}, "X", "oXe\nt\xc3\xa9\xf0\x9f\x98\x80o\nthree\nfour", {0ULL, 2ULL}, "a character"},
        {{1ULL, 2ULL},
         {1ULL, 4ULL},
         "\xc3\xa9",
         "one\nt\xc3\xa9\xc3\xa9o\nthree\nfour",
         {1ULL, 3ULL},
         "a character of two units"},
        {{0ULL, 2ULL}, {2ULL, 2ULL}, "-", "on-ree\nfour", {0ULL, 3ULL}, "a span over lines"},
        {{0ULL, 3ULL},
         {0ULL, 3ULL},
         "\nnew",
         "one\nnew\nt\xc3\xa9\xf0\x9f\x98\x80o\nthree\nfour",
         {1ULL, 3ULL},
         "a line end inside a line"},
        {{3ULL, 4ULL},
         {3ULL, 4ULL},
         "\nfive\n",
         "one\nt\xc3\xa9\xf0\x9f\x98\x80o\nthree\nfour\nfive\n",
         {5ULL, 0ULL},
         "lines after a last line with no line end"},
        {{3ULL, 0ULL},
         {4ULL, 0ULL},
         "end\n",
         "one\nt\xc3\xa9\xf0\x9f\x98\x80o\nthree\nend\n",
         {4ULL, 0ULL},
         "a last line that goes out"},
        {{9ULL, 9ULL},
         {9ULL, 9ULL},
         "!",
         "one\nt\xc3\xa9\xf0\x9f\x98\x80o\nthree\nfour!",
         {3ULL, 5ULL},
         "a place past the text"},
        {{0ULL, 0ULL}, {3ULL, 4ULL}, "", "", {0ULL, 0ULL}, "the whole text"}};
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_writes) / EMBED_SIZEOF(s_writes[0])); at += 1u)
    {
        const CheckWrite *const write = &s_writes[at];
        char key[NAME_MAX_LEN];
        file_opened("write.txt", s_start, key);
        cli_check(text_is(key, s_start) && !EMBED_CALL(r2d_text.modified, R2dTextCfg, .key = key), "the text opens");
        (void)EMBED_CALL(r2d_text.placed, R2dTextCfg, .key = key, .from = {2ULL, 1ULL});
        R2dTextMarks before;
        R2dTextMarks after;
        (void)r2d_text_marks(key, &before);
        const int taken = EMBED_CALL(r2d_text.replaced, R2dTextCfg, .key = key, .from = write->from, .to = write->to,
                                     .text = write->put, .length = length_of(write->put));
        cli_check(taken && text_is(key, write->made) && cursor_is(key, write->cursor.line, write->cursor.col) &&
                      EMBED_CALL(r2d_text.modified, R2dTextCfg, .key = key) && r2d_text_marks(key, &after) &&
                      (after.serial != before.serial),
                  write->what);
        cli_check(stepped(key, "undo") && text_is(key, s_start) && cursor_is(key, 2ULL, 1ULL) &&
                      !EMBED_CALL(r2d_text.modified, R2dTextCfg, .key = key),
                  "one undo gives the text and the cursor back");
        cli_check(stepped(key, "redo") && text_is(key, write->made) &&
                      cursor_is(key, write->cursor.line, write->cursor.col),
                  "one redo puts the write in again");
        EMBED_CALL(r2d_text.closed, R2dTextCfg, .key = key);
    }
}

// many edits of whole lines in one call, and the writes of a drag, are one step each
static void steps_checked(void)
{
    static const char s_start[] = "a\nb\nc\nd\ne\n";
    char key[NAME_MAX_LEN];
    file_opened("steps.txt", s_start, key);
    const FilePageEdit edits[] = {
        {0ULL, 1ULL, "A\nA2\n", 5ULL}, {1ULL, 1ULL, "in\n", 3ULL}, {2ULL, 4ULL, "", 0ULL}, {4ULL, 5ULL, "E\n", 2ULL}};
    cli_check(EMBED_CALL(r2d_text.lined, R2dTextCfg, .key = key, .edits_read = edits, .count = 4ULL) &&
                  text_is(key, "A\nA2\nin\nb\nE\n"),
              "each edit takes the lines of the text before the call");
    cli_check(stepped(key, "undo") && text_is(key, s_start), "one undo takes back each edit of the call");
    cli_check(stepped(key, "redo") && text_is(key, "A\nA2\nin\nb\nE\n") && stepped(key, "undo"),
              "one redo puts each of them in again");
    const FilePageEdit last[] = {{0ULL, 1ULL, "A\n", 2ULL}, {5ULL, 6ULL, "f\n", 2ULL}};
    cli_check(EMBED_CALL(r2d_text.lined, R2dTextCfg, .key = key, .edits_read = last, .count = 2ULL) &&
                  text_is(key, "A\nb\nc\nd\ne\nf\n") && stepped(key, "undo") && text_is(key, s_start),
              "an edit that reaches the last line goes in with the others, as one step");
    const FilePageEdit crossed[] = {{2ULL, 3ULL, "x\n", 2ULL}, {1ULL, 2ULL, "y\n", 2ULL}};
    cli_check(!EMBED_CALL(r2d_text.lined, R2dTextCfg, .key = key, .edits_read = crossed, .count = 2ULL) &&
                  text_is(key, s_start),
              "edits out of their order change nothing");
    for (unsigned int move = 0u; move < 3u; move += 1u)
    {
        static const char *const s_moves[] = {"1\n", "2\n", "3\n"};
        (void)EMBED_CALL(r2d_text.replaced, R2dTextCfg, .key = key, .from = {1ULL, 0ULL}, .to = {2ULL, 0ULL},
                         .text = s_moves[move], .length = 2ULL,
                         .drag = (move == 0u) ? R2D_TEXT_BEGUN : R2D_TEXT_JOINED);
    }
    cli_check(text_is(key, "a\n3\nc\nd\ne\n") && stepped(key, "undo") && text_is(key, s_start),
              "one undo takes back a whole drag");
    cli_check(stepped(key, "undo") && text_is(key, s_start), "an undo with no step before it changes nothing");
    char line[CHECK_TEXT];
    VerbaLinea out = mmgr_line_over(line, EMBED_SIZEOF(line));
    cli_check(EMBED_CALL(r2d_text.read, R2dTextCfg, .key = key, .first = 1ULL, .last = 2ULL, .out = &out) &&
                  (mmgr_line_finish(&out) == 3ULL) &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = line, .other = "b\nc", .cap = EMBED_SIZEOF(line)),
              "a read gives its lines, with no line end after the last one");
    out = mmgr_line_over(line, EMBED_SIZEOF(line));
    cli_check(!EMBED_CALL(r2d_text.read, R2dTextCfg, .key = key, .first = 5ULL, .last = 6ULL, .out = &out),
              "a read past the text says it");
    EMBED_CALL(r2d_text.closed, R2dTextCfg, .key = key);
    R2dTextMarks marks;
    cli_check(!r2d_text_marks(key, &marks) && !stepped(key, "undo"), "a closed text takes no call");
}

// the count of the bytes of a text, and whether they are those of s_many
static void many_taken(const EachTextLengthCfg *args)
{
    int *const same = (int *)args->context;
    *same =
        (args->length == (CHECK_MANY * CHECK_LINE)) &&
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = args->text, .other = s_many, .bytes = (embed_word)args->length) == 0);
}

// a text with more lines than one read holds, whose lines go out in one edit
static void many_checked(void)
{
    for (unsigned int line = 0u; line < CHECK_MANY; line += 1u)
    {
        char *const at = s_many + ((embed_word)line * CHECK_LINE);
        unsigned int left = line;
        for (unsigned int digit = CHECK_LINE - 1u; digit > 0u; digit -= 1u)
        {
            at[digit - 1u] = (char)('0' + (left % 10u));
            left /= 10u;
        }
        at[CHECK_LINE - 1u] = '\n';
    }
    char key[NAME_MAX_LEN];
    file_opened("many.txt", s_many, key);
    int same = 0;
    (void)EMBED_CALL(r2d_text.whole, R2dTextCfg, .key = key, .each = many_taken, .context = &same);
    cli_check(same, "a text with more lines than one read holds comes whole");
    cli_check(EMBED_CALL(r2d_text.replaced, R2dTextCfg, .key = key, .from = {1ULL, 0ULL}, .to = {CHECK_MANY, 0ULL},
                         .text = "", .length = 0ULL) &&
                  text_is(key, "0000000\n"),
              "the lines go out in one edit");
    same = 0;
    const int back = stepped(key, "undo");
    (void)EMBED_CALL(r2d_text.whole, R2dTextCfg, .key = key, .each = many_taken, .context = &same);
    cli_check(back && same, "one undo gives each of them back");
    EMBED_CALL(r2d_text.closed, R2dTextCfg, .key = key);
}

// 1 where the file `name` of the check has the bytes `text` alone
static int file_is(const char *name, const char *text)
{
    char path[PATH_MAX_LEN];
    char got[CHECK_TEXT] = {0};
    unsigned long long bytes = 0ULL;
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = name, .joined = path);
    return platform_file_read(path, got, EMBED_SIZEOF(got) - 1u, &bytes) && (bytes == length_of(text)) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = got, .other = text, .cap = EMBED_SIZEOF(got));
}

// the file `name` written with `text`, as another program writes it
static void file_put(const char *name, const char *text)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = name, .joined = path);
    cli_check(platform_file_written(path, text, length_of(text)), "another program writes the file");
}

static int saved(const char *key)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, EMBED_SIZEOF(why));
    return EMBED_CALL(r2d_text.saved, R2dTextCfg, .key = key, .err_msg = &err_msg);
}

static int line_put(const char *key, unsigned long long line, const char *text)
{
    return EMBED_CALL(r2d_text.replaced, R2dTextCfg, .key = key, .from = {line, 0ULL}, .to = {line + 1ULL, 0ULL},
                      .text = text, .length = length_of(text));
}

// the count of the files that a text puts beside its own
static void beside_counted(void *context, const char *name, int folder)
{
    unsigned int *const count = (unsigned int *)context;
    (void)folder;
    *count += EMBED_CALL(cellul.has, CatenaFinitaCfg, .src = name, .cap = NAME_MAX_LEN, .other = R2D_TEXT_BESIDE,
                         .other_cap = EMBED_SIZEOF(R2D_TEXT_BESIDE), .other_len = EMBED_SIZEOF(R2D_TEXT_BESIDE) - 1u)
                  ? 1u
                  : 0u;
}

static unsigned int files_beside(void)
{
    unsigned int count = 0u;
    (void)platform_folder_listed(s_root, beside_counted, &count);
    return count;
}

// a save writes the text to its file, and undo goes on past it
static void saves_checked(void)
{
    char key[NAME_MAX_LEN];
    file_opened("saved.txt", "a\nb\nc\n", key);
    cli_check(line_put(key, 1ULL, "B\n") && file_is("saved.txt", "a\nb\nc\n") && saved(key) &&
                  file_is("saved.txt", "a\nB\nc\n") && !EMBED_CALL(r2d_text.modified, R2dTextCfg, .key = key),
              "an edit leaves the file as it is, and a save writes it");
    cli_check(files_beside() == 0u, "a saved text has no file beside its own");
    cli_check(!r2d_text_refreshed() && text_is(key, "a\nB\nc\n"), "the save of the text itself reads nothing again");
    cli_check(line_put(key, 0ULL, "A\n") && saved(key) && file_is("saved.txt", "A\nB\nc\n"), "a second save goes too");
    cli_check(stepped(key, "undo") && stepped(key, "undo") && text_is(key, "a\nb\nc\n") &&
                  EMBED_CALL(r2d_text.modified, R2dTextCfg, .key = key) && saved(key) &&
                  file_is("saved.txt", "a\nb\nc\n"),
              "undo goes back past the saves, and that text saves");
    cli_check(stepped(key, "redo") && text_is(key, "a\nB\nc\n"), "redo goes on after a save");
    EMBED_CALL(r2d_text.closed, R2dTextCfg, .key = key);
    cli_check((files_beside() == 0u) && file_is("saved.txt", "a\nb\nc\n"),
              "a text that closes leaves its file alone and no file beside it");
}

// another program changes the file of an open text
static void shared_checked(void)
{
    char key[NAME_MAX_LEN];
    file_opened("shared.txt", "a\nb\nc\n", key);
    file_put("shared.txt", "one line\na\nb\nc\n");
    cli_check(r2d_text_refreshed() && text_is(key, "one line\na\nb\nc\n") && !r2d_text_refreshed(),
              "a text with no edit reads its file again one time");
    file_put("shared.txt", "two lines\nmore\na\nb\n");
    cli_check(!line_put(key, 1ULL, "X\n") && text_is(key, "two lines\nmore\na\nb\n") &&
                  !EMBED_CALL(r2d_text.modified, R2dTextCfg, .key = key),
              "an edit made for the old lines does not go in, and the text has the new ones");
    cli_check(line_put(key, 1ULL, "X\n") && text_is(key, "two lines\nX\na\nb\n"), "the next edit goes in");
    file_put("shared.txt", "other\n");
    cli_check(!r2d_text_refreshed() && text_is(key, "two lines\nX\na\nb\n"),
              "a text with an edit keeps each of its lines where another program changes the file");
    cli_check(!saved(key) && file_is("shared.txt", "other\n") && saved(key) &&
                  file_is("shared.txt", "two lines\nX\na\nb\n"),
              "the first save tells of the other program, and the next one writes over the file");
    EMBED_CALL(r2d_text.closed, R2dTextCfg, .key = key);
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "shared.txt", .joined = path);
    file_opened("shared.txt", "a\nb\n", key);
    cli_check(line_put(key, 0ULL, "A\n") && platform_file_removed(path) && saved(key) &&
                  file_is("shared.txt", "A\nb\n"),
              "a text with an edit saves where its file went");
    EMBED_CALL(r2d_text.closed, R2dTextCfg, .key = key);
    cli_check(files_beside() == 0u, "no file stays beside");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check_folder("r2d_text_tree", s_root);
    writes_checked();
    steps_checked();
    many_checked();
    saves_checked();
    shared_checked();
    return cli_on_check();
}
