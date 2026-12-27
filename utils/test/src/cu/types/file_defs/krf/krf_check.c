// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// krf_check.c: the .krf's reader and writer (krf.h, kfile_lines.h) checked against what its users read of it, on a file
// of removals this check writes
//
//   query      the run's name, query<n>-<datetime>, is read from the run's own .qry
//   beside     the .krf beside a k-file is the same path with its extension .krf, whichever way the path is written
//   removed    a removal starts the file with its head where there is none, puts a row of the k-file's type, the
//              run's name, the reason and the row's own text under a who line, and a later removal goes after it
//   rows       a removed row is read with its four parts; the head and a who line are no rows
//
//     krf_check <folder>
//
// It runs in a query run (qry_run.sh): every file it writes is passed to the run's writer.
#include "../../../../../../../includes/file_defs/krf/krf.h"
#include "../../../../../../../includes/platform/platform.h"

#include "../../../../../../../includes/text/parsers/who.h"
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
    return (line != EMBED_NULL) ? line : "";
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

// the file joined as a check reads it
static char s_text_bytes[QRY_WRITER_RING_BYTES / 2ULL];

// `file`'s lines joined, each ended by a newline, into s_text_bytes: s_text_bytes, or EMBED_NULL where they did not fit
static const char *joined(KrfFile *file)
{
    embed_word written = 0u;
    for (unsigned int at = 0u; at < file->lines; at += 1u)
    {
        written = verba_textus.put(&(VerbaTextusCfg){
            .out = s_text_bytes, .cap = EMBED_SIZEOF(s_text_bytes), .at = written, .text = line_of(file, at)});
        written = verba_littera.ch(
            &(VerbaLitteraCfg){.out = s_text_bytes, .cap = EMBED_SIZEOF(s_text_bytes), .at = written, .ch = '\n'});
    }
    if (!verba_finis.ok(&(VerbaFinisCfg){.cap = EMBED_SIZEOF(s_text_bytes), .at = written}))
    {
        return EMBED_NULL;
    }
    verba_finis.finish(&(VerbaFinisCfg){.out = s_text_bytes, .cap = EMBED_SIZEOF(s_text_bytes), .at = written});
    return s_text_bytes;
}

static KrfFile s_file;

int program_main(int count, char **words)
{
    if (count < 2)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "krf_check <folder>");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 2;
    }
    char query[KRF_QUERY];
    check_that(
        krf_query_named(query, EMBED_SIZEOF(query)) &&
            (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = query, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "query", .ci = EMBED_FALSE)) &&
            (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = query, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = ".qry",
                        .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE) == EMBED_NULL),
        "the run's name is read from its .qry, query<n>-<datetime>, without the extension");

    char beside[1024];
    krf_path_beside("a/b/sm_86.ksc", beside, EMBED_SIZEOF(beside));
    check_that(EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = beside, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                          .other = "a/b/sm_86.krf", .ci = EMBED_FALSE),
               "the .krf beside a k-file is its path with the extension .krf");
    krf_path_beside("a.b\\c\\sass.krs", beside, EMBED_SIZEOF(beside));
    check_that(EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = beside, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                          .other = "a.b\\c\\sass.krf", .ci = EMBED_FALSE),
               "whichever way the path is written, the last extension alone");
    krf_path_beside("sm_86", beside, EMBED_SIZEOF(beside));
    check_that(EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = beside, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                          .other = "sm_86.krf", .ci = EMBED_FALSE),
               "and added where the path has none");

    // a file of this run's own, named by the run, fresh where the folder contains the files of earlier runs
    char path[1024];
    {
        VerbaLinea buffer_line = mmgr_line_over(path, EMBED_SIZEOF(path));
        mmgr_line_put(&buffer_line, words[1]);
        mmgr_line_put(&buffer_line, "/krf_check_");
        mmgr_line_put(&buffer_line, query);
        mmgr_line_put(&buffer_line, ".krf");
        (void)mmgr_line_finish(&buffer_line);
    }
    const char *const first[1] = {"run answers 00000010 probe place"};
    const Who put = WHO_HERE;
    check_that(krf_removed_by(path, "ksc", "replaced", first, 1u, put), "a removal is stored in a .krf of the part");
    check_that(krf_read(&s_file, path) && (s_file.lines == 3u),
               "the file starts with its head, a who line and the row");
    char code[WHO_CODE_CHARACTERS + 1u];
    who_code(put, code, EMBED_SIZEOF(code));
    char expected[2048];
    {
        VerbaLinea buffer_line = mmgr_line_over(expected, EMBED_SIZEOF(expected));
        mmgr_line_put(&buffer_line, "krf krf_check_");
        mmgr_line_put(&buffer_line, query);
        mmgr_line_put(&buffer_line, "\nwho ");
        mmgr_line_put(&buffer_line, code);
        mmgr_line_put(&buffer_line, "\nremoved ksc ");
        mmgr_line_put(&buffer_line, query);
        mmgr_line_put(&buffer_line, " replaced run answers 00000010 probe place\n");
        (void)mmgr_line_finish(&buffer_line);
    }
    const char *text = joined(&s_file);
    check_that((text != EMBED_NULL) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = expected, .ci = EMBED_FALSE)),
               "the head names the part from the path, and the row its type, the run, the reason and the text");
    static KrfRow s_row;
    check_that(krf_row_read(line_of(&s_file, 2), &s_row) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_row.type, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = "ksc", .ci = EMBED_FALSE)) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_row.query, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = query, .ci = EMBED_FALSE)) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_row.reason, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = "replaced", .ci = EMBED_FALSE)) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_row.row, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = "run answers 00000010 probe place", .ci = EMBED_FALSE)),
               "a removed row is read with its four parts");
    check_that(!krf_row_read(line_of(&s_file, 0), &s_row) && !krf_row_read(line_of(&s_file, 1), &s_row),
               "the head and a who line are no rows");
    krf_free(&s_file);

    const char *const later_rows[2] = {"fixed record = R1",
                                       "form word_add to left right = IADD {to}, {left}, {right}\\n"};
    const Who later = WHO_HERE;
    check_that(krf_removed_by(path, "krs", "refused", later_rows, 2u, later), "a later removal is stored after it");
    check_that(krf_read(&s_file, path) && (s_file.lines == 6u), "under a who line of its own");
    char later_code[WHO_CODE_CHARACTERS + 1u];
    who_code(later, later_code, EMBED_SIZEOF(later_code));
    {
        VerbaLinea buffer_line = mmgr_line_over(expected, EMBED_SIZEOF(expected));
        mmgr_line_put(&buffer_line, "krf krf_check_");
        mmgr_line_put(&buffer_line, query);
        mmgr_line_put(&buffer_line, "\nwho ");
        mmgr_line_put(&buffer_line, code);
        mmgr_line_put(&buffer_line, "\nremoved ksc ");
        mmgr_line_put(&buffer_line, query);
        mmgr_line_put(&buffer_line, " replaced run answers 00000010 probe place\nwho ");
        mmgr_line_put(&buffer_line, later_code);
        mmgr_line_put(&buffer_line, "\nremoved krs ");
        mmgr_line_put(&buffer_line, query);
        mmgr_line_put(&buffer_line, " refused fixed record = R1\nremoved krs ");
        mmgr_line_put(&buffer_line, query);
        mmgr_line_put(&buffer_line, " refused form word_add to left right = IADD {to}, {left}, {right}\\n\n");
        (void)mmgr_line_finish(&buffer_line);
    }
    text = joined(&s_file);
    check_that((text != EMBED_NULL) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = expected, .ci = EMBED_FALSE)),
               "the earlier rows located as they were");
    check_that(krf_row_read(line_of(&s_file, 5), &s_row) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_row.type, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = "krs", .ci = EMBED_FALSE)) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_row.reason, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = "refused", .ci = EMBED_FALSE)) &&
                   (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = s_row.row, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = "form word_add", .ci = EMBED_FALSE)),
               "and a form's line is read back whole");
    krf_free(&s_file);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "krf_check: ");
        mmgr_line_decimal(output_line, s_checks, 1u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, s_failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (s_failed == 0u) ? 0 : 1;
}
