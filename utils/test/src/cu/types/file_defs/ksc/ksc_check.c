// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// ksc_check.c: the .ksc's reader and writer (ksc.h, kfile_lines.h) checked against what its users read of it, on a
// classification this check writes and on a part's own
//
//   rows       a row of a channel is read with its answer, its word as a number and its question; a who line is no row
//   replaced   the rows of a question are let go, the rows put go after the channel's last row, and the channel's
//              counts are taken again over the rows it then contains; traced, the rows let go that no row put gives
//              again are passed back
//   who        what is put goes after a who line of the code that put it, the who before it written again after it
//              where lines follow, and a who line left over no line is let go
//   a part's   every cost row of the part's .ksc named on the command line put again in its place, in the order the
//   file
//              lists them, leaves the file as it was under one who line of the code that put them
//
//     ksc_check <folder> [<a part's .ksc>]
//
// It runs in a query run (qry_run.sh): every file it writes is passed to the run's writer.
#include "../../../../../../../includes/file_defs/ksc/ksc.h"
#include "../../../../../../../includes/platform/platform.h"

#include "../../../../../../../includes/parsers/who.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "verba_scribo/verba_scribo.h"

static unsigned int s_checks = 0u;
static unsigned int s_failed = 0u;

// line `at` of `file`, read through a walk over its pages (kfile_lines.h), or "" where it does not read. The
// text stays until the next call
static const char *line_of(KfileLines *file, unsigned int at)
{
    static KfileLinesWalk s_walk;
    const char *const line = kfile_lines_line(file, &s_walk, at);
    kfile_lines_walk_end(&s_walk);
    return (line != NULL) ? line : "";
}

static void check_that(int passed, const char *what)
{
    s_checks += 1u;
    if (passed == 0)
    {
        s_failed += 1u;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  FAILED: ");
            mmgr_line_put(output_line, what);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
}

// the file joined as a check reads it and as it was before a write, and each of those with its who lines left out
static char s_text_bytes[QRY_WRITER_RING_BYTES / 4ULL];
static char s_before_bytes[QRY_WRITER_RING_BYTES / 4ULL];
static char s_text_rows_bytes[QRY_WRITER_RING_BYTES / 4ULL];
static char s_before_rows_bytes[QRY_WRITER_RING_BYTES / 4ULL];

// the `written` bytes at `bytes` ended, of `room`: `bytes`, or NULL where they did not fit
static const char *ended(char *bytes, size_t room, size_t written)
{
    if (!verba_finis.ok(&(VerbaFinisCfg){.cap = room, .at = written}))
    {
        return NULL;
    }
    verba_finis.finish(&(VerbaFinisCfg){.out = bytes, .cap = room, .at = written});
    return bytes;
}

// `file`'s lines joined, each ended by a newline, into the `room` bytes at `bytes`: `bytes`, or NULL where they did not
// fit
static const char *joined(KscFile *file, char *bytes, size_t room)
{
    size_t written = 0u;
    for (unsigned int at = 0u; at < file->lines; at += 1u)
    {
        written =
            verba_textus.put(&(VerbaTextusCfg){.out = bytes, .cap = room, .at = written, .text = line_of(file, at)});
        written = verba_littera.ch(&(VerbaLitteraCfg){.out = bytes, .cap = room, .at = written, .ch = '\n'});
    }
    return ended(bytes, room, written);
}

// `text` with its who lines left out, into the `room` bytes at `bytes`: `bytes`, or NULL where it did not fit
static const char *without_who(const char *text, char *bytes, size_t room)
{
    size_t written = 0u;
    for (const char *line = text; (line != NULL) && (*line != '\0');)
    {
        const char *const end =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '\n');
        const size_t length =
            (end != NULL) ? (size_t)(end - line)
                          : EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR);
        if (!EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "who ", .ci = EMBED_FALSE))
        {
            written = verba_textus.put_n(
                &(VerbaTextusCfg){.out = bytes, .cap = room, .at = written, .text = line, .text_len = length});
            written = verba_littera.ch(&(VerbaLitteraCfg){.out = bytes, .cap = room, .at = written, .ch = '\n'});
        }
        line = (end != NULL) ? (end + 1) : (line + length);
    }
    return ended(bytes, room, written);
}

// 1 where every cost row of `file` is under a who line whose code is `code`
static int cost_rows_under(KscFile *file, const char *code)
{
    static KscRow s_read;
    char whose[WHO_CODE_CHARACTERS + 8u];
    whose[0] = '\0';
    for (unsigned int at = 0u; at < file->lines; at += 1u)
    {
        if (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line_of(file, at), .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "who ", .ci = EMBED_FALSE))
        {
            {
                VerbaLinea buffer_line = mmgr_line_over(whose, sizeof(whose));
                mmgr_line_put(&buffer_line, line_of(file, at) + 4u);
                (void)mmgr_line_finish(&buffer_line);
            }
            continue;
        }
        if (ksc_row_read(line_of(file, at), "run", &s_read) &&
            (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = s_read.question, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "cost ", .ci = EMBED_FALSE)) &&
            (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = whose, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = code,
                         .ci = EMBED_FALSE)))
        {
            return 0;
        }
    }
    return 1;
}

static const char *const s_written = "ksc part\n"
                                     "count run      answers  3\n"
                                     "count run      nothing  0\n"
                                     "run answers 00000001 query 1 2 3 4 5 6\n"
                                     "run answers 00000005 stall IADD3 IMAD\n"
                                     "run answers 00000007 stall LDG STG\n"
                                     "field stall 105 4\n";

static KscFile s_file;

int program_main(int count, char **words)
{
    if (count < 2)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "ksc_check <folder> [<a part's .ksc>]");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 2;
    }
    char path[1024];
    {
        VerbaLinea buffer_line = mmgr_line_over(path, sizeof(path));
        mmgr_line_put(&buffer_line, words[1]);
        mmgr_line_put(&buffer_line, "/ksc_check.ksc");
        (void)mmgr_line_finish(&buffer_line);
    }
    if (qry_member_filed(
            path, s_written,
            EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_written, .cap = PLATFORM_TEXT_TO_TERMINATOR)) == 0ULL)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put(output_line, path);
            mmgr_line_put(output_line, " could not be written: no run's writer runs, or it is outside the tree");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 2;
    }
    check_that(ksc_read(&s_file, path) && (s_file.lines == 7u), "a .ksc is read, a line each");
    static KscRow s_row;
    check_that(ksc_row_read(line_of(&s_file, 4), "run", &s_row) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_row.answer, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = "answers", .ci = EMBED_FALSE)) &&
                   (s_row.value == 5ULL) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_row.question, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = "stall IADD3 IMAD", .ci = EMBED_FALSE)),
               "a row is read with its answer, its word as a number and its question");
    check_that(!ksc_row_read(line_of(&s_file, 1), "run", &s_row) && !ksc_row_read(line_of(&s_file, 6), "run", &s_row),
               "a count and a field are no rows");

    const char *const stalls[2] = {"run answers 00000004 stall IADD3 IMAD", "run nothing 00000000 stall FFMA FADD"};
    const Who put = WHO_HERE;
    check_that(ksc_rows_replaced_by(&s_file, "run", "stall", stalls, 2u, put), "a question's rows are replaced");
    char code[WHO_CODE_CHARACTERS + 1u];
    who_code(put, code, sizeof(code));
    char expected[1024];
    {
        VerbaLinea buffer_line = mmgr_line_over(expected, sizeof(expected));
        mmgr_line_put(&buffer_line, "ksc part\ncount run      answers  2\ncount run      nothing  1\nrun answers "
                                    "00000001 query 1 2 3 4 5 6\nwho ");
        mmgr_line_put(&buffer_line, code);
        mmgr_line_put(&buffer_line, "\nrun answers 00000004 stall IADD3 IMAD\nrun nothing 00000000 stall FFMA "
                                    "FADD\nwho -\nfield stall 105 4\n");
        (void)mmgr_line_finish(&buffer_line);
    }
    const char *text = joined(&s_file, s_text_bytes, sizeof(s_text_bytes));
    check_that(
        (text != NULL) && (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                      .other = expected, .ci = EMBED_FALSE)),
        "the rows put after the channel's last row retained, under a who line of the code that put them, the who "
        "before them, none, written again after them, and the channel's counts taken again");
    check_that(ksc_row_read(line_of(&s_file, 4), "run", &s_row) == 0, "a who line is no row");
    Who there;
    check_that(kfile_lines_who_at(&s_file, 5u, &there) && (there.source == put.source) && (there.line == put.line),
               "the who in force over the rows put is the code that put them");
    check_that(!kfile_lines_who_at(&s_file, 8u, &there), "and past them no who is in force, as before");

    const char *const again[1] = {"run answers 00000009 stall LDG STG"};
    const Who later = WHO_HERE;
    check_that(ksc_rows_replaced_by(&s_file, "run", "stall", again, 1u, later), "the rows are replaced again");
    text = joined(&s_file, s_text_bytes, sizeof(s_text_bytes));
    char later_code[WHO_CODE_CHARACTERS + 1u];
    who_code(later, later_code, sizeof(later_code));
    {
        VerbaLinea buffer_line = mmgr_line_over(expected, sizeof(expected));
        mmgr_line_put(&buffer_line, "ksc part\ncount run      answers  2\ncount run      nothing  0\nrun answers "
                                    "00000001 query 1 2 3 4 5 6\nwho ");
        mmgr_line_put(&buffer_line, later_code);
        mmgr_line_put(&buffer_line, "\nrun answers 00000009 stall LDG STG\nwho -\nfield stall 105 4\n");
        (void)mmgr_line_finish(&buffer_line);
    }
    check_that((text != NULL) && (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text,
                                             .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = expected, .ci = EMBED_FALSE)),
               "and the who line left over no line by the rows let go is let go");
    check_that(ksc_write(&s_file, path) == 1, "the .ksc is written through the run's writer");
    check_that(ksc_read(&s_file, path) && (s_file.lines == 8u), "and read back, line for line");
    ksc_free(&s_file);

    // the rows let go that no row put gives again, passed back for a .krf to store
    static KscFile s_traced;
    ksc_line_add(&s_traced, "ksc part");
    ksc_line_add(&s_traced, "run answers 00000005 stall IADD3 IMAD");
    ksc_line_add(&s_traced, "run answers 00000007 stall LDG STG");
    const char *const traced_rows[2] = {"run answers 00000005 stall IADD3 IMAD", "run answers 00000009 stall FFMA"};
    KfileLineTable removed = {0};
    check_that(ksc_rows_replaced_traced_by(&s_traced, "run", "stall", traced_rows, 2u, WHO_HERE, &removed),
               "a question's rows are replaced with the rows let go traced");
    check_that((removed.lines == 1u) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = removed.line[0], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = "run answers 00000007 stall LDG STG", .ci = EMBED_FALSE)),
               "the row let go that no row put gives again is passed back, as the file stored it");
    kfile_line_table_free(&removed);
    check_that(ksc_rows_replaced_traced_by(&s_traced, "run", "stall", traced_rows, 2u, WHO_HERE, &removed) &&
                   (removed.lines == 0u),
               "and none where every row let go is put again");
    kfile_line_table_free(&removed);
    ksc_free(&s_traced);

    if (count >= 3)
    {
        check_that(ksc_read(&s_file, words[2]) && (s_file.lines != 0u), "a part's .ksc reads");
        const char *const before = joined(&s_file, s_before_bytes, sizeof(s_before_bytes));
        const unsigned int lines = s_file.lines;
        const Who costs = WHO_HERE;
        unsigned int replaced = 0u;
        static char s_rows[4096][128];
        unsigned int rows = 0u;
        for (unsigned int at = 0u; (at < lines) && (rows < 4096u); at += 1u)
        {
            if (ksc_row_read(line_of(&s_file, at), "run", &s_row) &&
                (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = s_row.question, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "cost ", .ci = EMBED_FALSE)))
            {
                {
                    VerbaLinea buffer_line = mmgr_line_over(s_rows[rows], sizeof(s_rows[rows]));
                    mmgr_line_put(&buffer_line, line_of(&s_file, at));
                    (void)mmgr_line_finish(&buffer_line);
                }
                rows += 1u;
            }
        }
        for (unsigned int at = 0u; at < rows; at += 1u)
        {
            char query_text[64];
            ksc_row_read(s_rows[at], "run", &s_row);
            // the words a cost row's question begins with, the form's: `cost`, its low word and its high word, sixteen
            // hex digits each, a space between
            {
                VerbaLinea buffer_line = mmgr_line_over(query_text, sizeof(query_text));
                mmgr_line_put_max(&buffer_line, s_row.question, (size_t)(38));
                (void)mmgr_line_finish(&buffer_line);
            }
            const char *const one[1] = {s_rows[at]};
            replaced += ksc_rows_replaced_by(&s_file, "run", query_text, one, 1u, costs) ? 1u : 0u;
        }
        who_code(costs, code, sizeof(code));
        const char *const after = joined(&s_file, s_text_bytes, sizeof(s_text_bytes));
        // the rows as they were, the who lines aside, and every cost row under the who that put it again
        const char *const before_rows = without_who(before, s_before_rows_bytes, sizeof(s_before_rows_bytes));
        const char *const after_rows = without_who(after, s_text_rows_bytes, sizeof(s_text_rows_bytes));
        const int same = (before_rows != NULL) && (after_rows != NULL) &&
                         (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = before_rows, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                     .other = after_rows, .ci = EMBED_FALSE));
        const int under = (after != NULL) && cost_rows_under(&s_file, code);
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put(output_line, words[2]);
            mmgr_line_put(output_line, ": ");
            mmgr_line_decimal(output_line, lines, 1u);
            mmgr_line_put(output_line, " lines, ");
            mmgr_line_decimal(output_line, replaced, 1u);
            mmgr_line_put(output_line, " cost rows put again in their places, ");
            mmgr_line_put(output_line, (same && under) ? "as it was under one who line" : "DIFFERING");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        check_that((rows != 0u) && (replaced == rows) && same && under,
                   "a part's cost rows put again in the order it lists them leave it as it was under one who line");
        ksc_free(&s_file);
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "ksc_check: ");
        mmgr_line_decimal(output_line, s_checks, 1u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, s_failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (s_failed == 0u) ? 0 : 1;
}
