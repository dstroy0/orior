// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// kdm_check.c: the .kdm's reader and writer (kdm.h, kfile_lines.h) and the block rule (klang.h) checked against what
// their users read of them, on a .kdm this check writes and on a part's own
//
//   rows       a row is read with its five fields, and a descent's with its verdict; a comment, the head of the rows,
//              a who line and a line of a block are no row
//   blocks     a block of a language ends at its own closer alone: a closer of another language, a parenthesis and a
//              closer of a block inside it of the same language end nothing; a block never closed is none
//   section    the section written again goes after a who line of the code that wrote it, and the tail is as the
//              file stored it, the who in force over it written again before it
//   pipes      the pipes and their comment let go and put again at the end, after a who line of the code that put them
//   whole      a file written whole again retains the who of each line it contained, and a line it did not goes under
//   the
//              writer's (kfile_lines_written_by)
//   put        a file passed to the run is read as the run stores it and is not on the disk while the run runs; once
//              the run ends it is in its place (chain_check.sh); a file the run reads from the disk is the run's after,
//              read from memory
//   a part's   the section of the part's .kdm named on the command line written again as it contains it leaves the file
//   as file       it was, a who line after its first line
//
//     kdm_check <folder> [<a part's .kdm>]
//
// It runs in a query run (qry_run.sh): every file it writes is passed to the run's writer.
#include "../../../../../../../includes/file_defs/kdm/kdm.h"
#include "../../../../../../../includes/file_defs/klang/klang.h"
#include "../../../../../../../includes/platform/platform.h"

#include "../../../../../../../includes/text/parsers/who.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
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

// the file joined as a check reads it, and as it was before a write
static char s_text_bytes[QRY_WRITER_RING_BYTES / 2ULL];
static char s_before_bytes[QRY_WRITER_RING_BYTES / 2ULL];

// `file`'s lines from `from` joined, each ended by a newline, into the `room` bytes at `bytes`: `bytes`, or EMBED_NULL
// where they did not fit
static const char *joined(KdmFile *file, unsigned int from, char *bytes, embed_word room)
{
    embed_word written = 0u;
    for (unsigned int at = from; at < file->lines; at += 1u)
    {
        written =
            verba_textus.put(&(VerbaTextusCfg){.out = bytes, .cap = room, .at = written, .text = line_of(file, at)});
        written = verba_littera.ch(&(VerbaLitteraCfg){.out = bytes, .cap = room, .at = written, .ch = '\n'});
    }
    if (!verba_finis.ok(&(VerbaFinisCfg){.cap = room, .at = written}))
    {
        return EMBED_NULL;
    }
    verba_finis.finish(&(VerbaFinisCfg){.out = bytes, .cap = room, .at = written});
    return bytes;
}

// 1 where the block of `lang` found in `text` contains `inside`
static int block_contains(const char *text, const char *lang, const char *inside)
{
    KlangBlock block;
    return klang_block_find(text,
                            EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR),
                            0u, lang, &block) &&
           ((block.text_end - block.text) ==
            EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = inside, .cap = PLATFORM_TEXT_TO_TERMINATOR)) &&
           (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = &text[block.text], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = inside, .ci = EMBED_FALSE));
}

// the tail every check below writes after the rows: a block of the ruleset's language with a block of it inside, a
// comment and a pipe
#define KDM_CHECK_TAIL                                                                                                 \
    "__krs__(\n"                                                                                                       \
    "fixed zero = RZ\n"                                                                                                \
    "form word_add to left right = IADD3 {to}, {left}, {right}, RZ ;\n"                                                \
    "__krs__(\n"                                                                                                       \
    "form inner = NOP\n"                                                                                               \
    ")__krs__\n"                                                                                                       \
    ")__krs__\n"                                                                                                       \
    "\n"                                                                                                               \
    "# the pipes\n"                                                                                                    \
    "pipe IMAD IMAD.MOV 4 2\n"

static const char *const s_written = "kdm part\n"
                                     "# a comment of the section\n"
                                     "# operator\tnodes\tchain\tcost\truns\n"
                                     "add\t1\tadd(w0, w1)\t-\t0\n"
                                     "sub\t1\tsub(w0, w1)\t3/1\t4\t1\n" KDM_CHECK_TAIL;

static KdmFile s_file;

int program_main(int count, char **words)
{
    if (count < 2)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "kdm_check <folder> [<a part's .kdm>]");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 2;
    }
    char path[1024];
    {
        VerbaLinea buffer_line = mmgr_line_over(path, EMBED_SIZEOF(path));
        mmgr_line_put(&buffer_line, words[1]);
        mmgr_line_put(&buffer_line, "/kdm_check.kdm");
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
    check_that(kdm_read(&s_file, path) && (s_file.lines == 15u), "a .kdm is read, a line each");
    static KdmRow s_row;
    check_that(kdm_row_read(line_of(&s_file, 3), &s_row) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_row.operation, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = "add", .ci = EMBED_FALSE)) &&
                   (s_row.nodes == 1u) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_row.chain, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = "add(w0, w1)", .ci = EMBED_FALSE)) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_row.cost, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = "-", .ci = EMBED_FALSE)) &&
                   (s_row.runs == 0u) && (s_row.verdict == -1),
               "a row is read with its five fields and no verdict");
    check_that(kdm_row_read(line_of(&s_file, 4), &s_row) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_row.cost, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = "3/1", .ci = EMBED_FALSE)) &&
                   (s_row.runs == 4u) && (s_row.verdict == 1),
               "a descent's row is read with its verdict");
    check_that(!kdm_row_read(line_of(&s_file, 0), &s_row) && !kdm_row_read(line_of(&s_file, 1), &s_row) &&
                   !kdm_row_read(line_of(&s_file, 2), &s_row) && !kdm_row_read(line_of(&s_file, 6), &s_row) &&
                   !kdm_row_read("who -", &s_row),
               "the first line, a comment, the head of the rows, a line of a block and a who line are no rows");
    check_that(kdm_tail_at(&s_file) == 5u, "the tail starts after the last row");

    unsigned int first = 0u;
    unsigned int past = 0u;
    check_that(kfile_lines_block_lines(&s_file, "krs", 0u, &first, &past) && (first == 6u) && (past == 11u),
               "a block's lines run to its own closer, past the closer of the block inside it");
    check_that(block_contains("a __gsm__( x )__krs__ ) y )__gsm__ b", "gsm", " x )__krs__ ) y "),
               "a closer of another language and a parenthesis end no block");
    check_that(block_contains("__c__(f(x))__c__", "c", "f(x)"), "a block ends at its closer alone");
    check_that(block_contains("__krs__(a __krs__(b)__krs__ c)__krs__ d", "krs", "a __krs__(b)__krs__ c"),
               "a block inside a block of the same language is counted");
    KlangBlock block;
    check_that(!klang_block_find("__krs__( never closed", 21u, 0u, "krs", &block) &&
                   !klang_block_find("__gsm__(x)__gsm__", 17u, 0u, "krs", &block),
               "a block never closed is none, and a block of another language is no block of this one");

    const char *const section[4] = {"# a new comment", "# operator\tnodes\tchain\tcost\truns",
                                    "add\t1\tadd(w0, w1)\t2/1\t3", "sub\t1\tsub(w0, w1)\t-\t0"};
    const Who wrote = WHO_HERE;
    check_that(kdm_section_written_by(&s_file, "part", section, 4u, wrote), "the section is written again");
    char code[WHO_CODE_CHARACTERS + 1u];
    who_code(wrote, code, EMBED_SIZEOF(code));
    char expected[2048];
    {
        VerbaLinea expected_line = mmgr_line_over(expected, EMBED_SIZEOF(expected));
        mmgr_line_put(&expected_line, "kdm part\nwho ");
        mmgr_line_put(&expected_line, code);
        mmgr_line_put(&expected_line, "\n"
                                      "# a new comment\n"
                                      "# operator\tnodes\tchain\tcost\truns\n"
                                      "add\t1\tadd(w0, w1)\t2/1\t3\n"
                                      "sub\t1\tsub(w0, w1)\t-\t0\n"
                                      "who -\n" KDM_CHECK_TAIL);
        (void)mmgr_line_finish(&expected_line);
    }
    const char *text = joined(&s_file, 0u, s_text_bytes, EMBED_SIZEOF(s_text_bytes));
    check_that((text != EMBED_NULL) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = expected, .ci = EMBED_FALSE)),
               "the section goes after a who line of the code that wrote it, and the tail is as it was, the who in "
               "force over it, none, written again before it");
    Who there;
    check_that(kfile_lines_who_at(&s_file, 4u, &there) && (there.source == wrote.source) && (there.line == wrote.line),
               "the who in force over the rows is the code that wrote them");
    check_that(!kfile_lines_who_at(&s_file, 8u, &there), "and over the tail no who is in force, as before");

    const Who again = WHO_HERE;
    check_that(kdm_section_written_by(&s_file, "part", section, 4u, again), "the section is written again once more");
    who_code(again, code, EMBED_SIZEOF(code));
    {
        VerbaLinea expected_line = mmgr_line_over(expected, EMBED_SIZEOF(expected));
        mmgr_line_put(&expected_line, "kdm part\nwho ");
        mmgr_line_put(&expected_line, code);
        mmgr_line_put(&expected_line, "\n"
                                      "# a new comment\n"
                                      "# operator\tnodes\tchain\tcost\truns\n"
                                      "add\t1\tadd(w0, w1)\t2/1\t3\n"
                                      "sub\t1\tsub(w0, w1)\t-\t0\n"
                                      "who -\n" KDM_CHECK_TAIL);
        (void)mmgr_line_finish(&expected_line);
    }
    text = joined(&s_file, 0u, s_text_bytes, EMBED_SIZEOF(s_text_bytes));
    check_that((text != EMBED_NULL) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = expected, .ci = EMBED_FALSE)),
               "and the who line before the tail is retained as the tail's own, not written twice");

    const char *const comment[1] = {"# the pipes"};
    const char *const pipes[1] = {"pipe IADD3 IADD3 8 1"};
    const Who piped = WHO_HERE;
    check_that(kdm_pipes_replaced_by(&s_file, comment, 1u, pipes, 1u, piped), "the pipes are replaced");
    who_code(piped, code, EMBED_SIZEOF(code));
    {
        VerbaLinea buffer_line = mmgr_line_over(expected, EMBED_SIZEOF(expected));
        mmgr_line_put(&buffer_line, ")__krs__\nwho ");
        mmgr_line_put(&buffer_line, code);
        mmgr_line_put(&buffer_line, "\n\n# the pipes\npipe IADD3 IADD3 8 1\n");
        (void)mmgr_line_finish(&buffer_line);
    }
    text = joined(&s_file, s_file.lines - 5u, s_text_bytes, EMBED_SIZEOF(s_text_bytes));
    check_that((text != EMBED_NULL) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = expected, .ci = EMBED_FALSE)) &&
                   (s_file.lines == 18u),
               "the pipes and their comment let go and put again at the end, after a who line of the code that put "
               "them");
    unsigned int pipe_lines = 0u;
    for (unsigned int at = 0u; at < s_file.lines; at += 1u)
    {
        pipe_lines += (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line_of(&s_file, at),
                                  .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "pipe ", .ci = EMBED_FALSE))
                          ? 1u
                          : 0u;
    }
    check_that(pipe_lines == 1u, "and the pipe before them is let go");
    check_that(kdm_write(&s_file, path) == 1, "the .kdm is written through the run's writer");
    check_that(kdm_read(&s_file, path) && (s_file.lines == 18u), "and read back, line for line");
    kdm_free(&s_file);

    // a file written whole again: each line it contained retains its who, and a line it did not goes under the writer's
    const char *const part_lines[4] = {"kdm part", "# a comment", "add\t1\tadd(w0, w1)\t-\t0",
                                       "sub\t1\tsub(w0, w1)\t-\t0"};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        kfile_lines_line_add(&s_file, part_lines[at]);
    }
    const Who whole = WHO_HERE;
    check_that(kfile_lines_written_by(&s_file, 1u, part_lines, 4u, whole) && (s_file.lines == 4u),
               "a file written again as it was is the same lines, no who line put");
    const char *const changed[4] = {"kdm part", "# a comment", "add\t1\tadd(w0, w1)\t2/1\t3",
                                    "sub\t1\tsub(w0, w1)\t-\t0"};
    check_that(kfile_lines_written_by(&s_file, 1u, changed, 4u, whole), "a file is written again with a line changed");
    who_code(whole, code, EMBED_SIZEOF(code));
    {
        VerbaLinea buffer_line = mmgr_line_over(expected, EMBED_SIZEOF(expected));
        mmgr_line_put(&buffer_line, "kdm part\n# a comment\nwho ");
        mmgr_line_put(&buffer_line, code);
        mmgr_line_put(&buffer_line, "\nadd\t1\tadd(w0, w1)\t2/1\t3\nwho -\nsub\t1\tsub(w0, w1)\t-\t0\n");
        (void)mmgr_line_finish(&buffer_line);
    }
    text = joined(&s_file, 0u, s_text_bytes, EMBED_SIZEOF(s_text_bytes));
    check_that((text != EMBED_NULL) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = expected, .ci = EMBED_FALSE)),
               "the changed line goes under a who line of the writer's, and the line after it retains none, as before");
    const Who later_whole = WHO_HERE;
    check_that(kfile_lines_written_by(&s_file, 1u, changed, 4u, later_whole), "and is written again by another");
    text = joined(&s_file, 0u, s_text_bytes, EMBED_SIZEOF(s_text_bytes));
    check_that((text != EMBED_NULL) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = expected, .ci = EMBED_FALSE)),
               "the line it contained retains the who that wrote it, not the later writer's");
    kdm_free(&s_file);

    // a file the run writes is the run's while the run runs: read as the run stores it, not on the disk, and in its
    // place once the run ends, which chain_check.sh looks for. Its text names this run's .qry, which no other run's
    // file names
    char put_path[1024];
    {
        VerbaLinea buffer_line = mmgr_line_over(put_path, EMBED_SIZEOF(put_path));
        mmgr_line_put(&buffer_line, words[1]);
        mmgr_line_put(&buffer_line, "/kdm_check_put.kdm");
        (void)mmgr_line_finish(&buffer_line);
    }
    char put_text[1200];
    {
        VerbaLinea buffer_line = mmgr_line_over(put_text, EMBED_SIZEOF(put_text));
        mmgr_line_put(&buffer_line, "kdm put\n# ");
        mmgr_line_put(&buffer_line, qry_member_path());
        mmgr_line_put(&buffer_line, "\n");
        (void)mmgr_line_finish(&buffer_line);
    }
    check_that(qry_member_filed(put_path, put_text,
                                EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = put_text,
                                           .cap = PLATFORM_TEXT_TO_TERMINATOR)) != 0ULL,
               "a file is passed to the run");
    const unsigned char *put_bytes = EMBED_NULL;
    unsigned long long put_size = 0ULL;
    check_that(qry_member_file_blob(put_path, &put_bytes, &put_size) &&
                   (put_size ==
                    EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = put_text, .cap = PLATFORM_TEXT_TO_TERMINATOR)) &&
                   (EMBED_CALL(memor.cmp, MemoriaCfg, .src = put_bytes, .other = put_text,
                               .bytes = (embed_word)put_size) == 0),
               "and read back as the run stores it");
    unsigned long long disk_size = 0ULL;
    const unsigned char *const disk_bytes = platform_file_mapped(put_path, &disk_size);
    const int on_disk =
        (disk_bytes != EMBED_NULL) &&
        (disk_size == EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = put_text, .cap = PLATFORM_TEXT_TO_TERMINATOR)) &&
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = disk_bytes, .other = put_text, .bytes = (embed_word)disk_size) == 0);
    if (disk_bytes != EMBED_NULL)
    {
        platform_file_unmapped(disk_bytes, disk_size);
    }
    check_that(!on_disk, "and not on the disk while the run runs");

    // a k-file that the run writes goes from its pages into a stream of the .qry. The record `@<name>` names that
    // stream, and no record of the plain name holds a blob of the file
    char paged_path[1024];
    {
        VerbaLinea buffer_line = mmgr_line_over(paged_path, EMBED_SIZEOF(paged_path));
        mmgr_line_put(&buffer_line, words[1]);
        mmgr_line_put(&buffer_line, "/kdm_check_paged.kdm");
        (void)mmgr_line_finish(&buffer_line);
    }
    kfile_lines_line_add(&s_file, "kdm paged");
    kfile_lines_line_add(&s_file, "# a line from the pages");
    check_that(kdm_write(&s_file, paged_path), "a k-file is written into the run");
    kdm_free(&s_file);
    char paged_name[QRY_NAME_MAX_LEN + 1u];
    char paged_marked[QRY_NAME_MAX_LEN + 2u];
    const int paged_named = qry_member_file_name(paged_path, paged_name, EMBED_SIZEOF(paged_name));
    {
        VerbaLinea buffer_line = mmgr_line_over(paged_marked, EMBED_SIZEOF(paged_marked));
        mmgr_line_ch(&buffer_line, '@');
        mmgr_line_put(&buffer_line, paged_name);
        (void)mmgr_line_finish(&buffer_line);
    }
    const QryRecord *paged_record = EMBED_NULL;
    check_that(paged_named && qry_member_latest(paged_marked, &paged_record, EMBED_NULL),
               "and the run holds a record `@<name>` that names its stream");
    check_that(paged_named && !qry_member_latest(paged_name, &paged_record, EMBED_NULL),
               "and no record of the plain name holds a blob of it");
    check_that(kdm_read(&s_file, paged_path) && (s_file.lines == 2u) &&
                   EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = line_of(&s_file, 1u),
                              .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "# a line from the pages",
                              .ci = EMBED_FALSE),
               "and reads back as the stream holds it");
    kdm_free(&s_file);

    if (count >= 3)
    {
        check_that(kdm_read(&s_file, words[2]) && (s_file.lines != 0u), "a part's .kdm reads");
        // read once from the disk, the file is the run's: every read of it after is from memory
        char part_name[QRY_NAME_MAX_LEN + 1u];
        const unsigned char *part_bytes = EMBED_NULL;
        unsigned long long part_size = 0ULL;
        check_that(qry_member_file_name(words[2], part_name, EMBED_SIZEOF(part_name)) &&
                       qry_member_blob(part_name, &part_bytes, &part_size, EMBED_NULL) && (part_size != 0ULL),
                   "and once read from the disk, the run stores it, and reads it from memory after");
#if defined(_WIN32)
        // On Windows, a path parts at `\` as it does at `/`. The part's path with `\` in place of each `/` names the
        // same file in the run
        char back[1024];
        embed_word back_at = 0u;
        for (const char *walk = words[2];;)
        {
            const embed_word part = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = walk,
                                               .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "/");
            if ((back_at + part + 1u) >= EMBED_SIZEOF(back))
            {
                back_at = 0u;
                break;
            }
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = back + back_at, .src = walk, .bytes = part);
            back_at += part;
            walk += part;
            back[back_at] = (*walk == '/') ? '\\' : '\0';
            if (*walk == '\0')
            {
                break;
            }
            back_at += 1u;
            walk += 1;
        }
        char back_name[QRY_NAME_MAX_LEN + 1u];
        check_that((back_at != 0u) && qry_member_file_name(back, back_name, EMBED_SIZEOF(back_name)) &&
                       EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = back_name, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                  .other = part_name, .ci = EMBED_FALSE),
                   "and its path with `\\` in place of each `/` names the same file in the run");
#endif
        const char *const before = joined(&s_file, 0u, s_before_bytes, EMBED_SIZEOF(s_before_bytes));
        const unsigned int lines = s_file.lines;
        const unsigned int tail = kdm_tail_at(&s_file);
        // the section's lines, each after the first to the tail, copied out of the file before the write
        static char s_copied_bytes[QRY_WRITER_RING_BYTES / 2ULL];
        embed_word copied = 0u;
        unsigned int section_lines = 0u;
        for (unsigned int at = 1u; at < tail; at += 1u)
        {
            copied = verba_textus.put(&(VerbaTextusCfg){.out = s_copied_bytes,
                                                        .cap = EMBED_SIZEOF(s_copied_bytes),
                                                        .at = copied,
                                                        .text = line_of(&s_file, at)});
            copied = verba_littera.ch(&(VerbaLitteraCfg){
                .out = s_copied_bytes, .cap = EMBED_SIZEOF(s_copied_bytes), .at = copied, .ch = '\n'});
            section_lines += 1u;
        }
        const char **cut = EMBED_NULL;
        unsigned int cuts = 0u;
        const Who part = WHO_HERE;
        const int written = verba_finis.ok(&(VerbaFinisCfg){.cap = EMBED_SIZEOF(s_copied_bytes), .at = copied}) &&
                            kfile_lines_cut(s_copied_bytes, copied, &cut, &cuts) && (cuts == section_lines) &&
                            kdm_section_written_by(&s_file, "", cut, cuts, part);
        who_code(part, code, EMBED_SIZEOF(code));
        const char *const after = joined(&s_file, 0u, s_text_bytes, EMBED_SIZEOF(s_text_bytes));
        char head[64];
        {
            VerbaLinea buffer_line = mmgr_line_over(head, EMBED_SIZEOF(head));
            mmgr_line_put(&buffer_line, "who ");
            mmgr_line_put(&buffer_line, code);
            mmgr_line_put(&buffer_line, "\n");
            (void)mmgr_line_finish(&buffer_line);
        }
        const embed_word first_line = (before != EMBED_NULL)
                                          ? (EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = before,
                                                        .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "\n") +
                                             1u)
                                          : 0u;
        const int same =
            written && (after != EMBED_NULL) && (before != EMBED_NULL) &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = after, .other = before, .bytes = first_line) == 0) &&
            (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = after + first_line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = head, .ci = EMBED_FALSE)) &&
            (EMBED_CALL(cellul.eq, CatenaFinitaCfg,
                        .src = after + first_line +
                               EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = head, .cap = PLATFORM_TEXT_TO_TERMINATOR),
                        .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = before + first_line, .ci = EMBED_FALSE));
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put(output_line, words[2]);
            mmgr_line_put(output_line, ": ");
            mmgr_line_decimal(output_line, lines, 1u);
            mmgr_line_put(output_line, " lines, a section of ");
            mmgr_line_decimal(output_line, section_lines, 1u);
            mmgr_line_put(output_line, " written again, ");
            mmgr_line_put(output_line, same ? "as it was with a who line after its first" : "DIFFERING");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        check_that(same, "a part's section written again as it contains it leaves it as it was, a who line after its "
                         "first");
        platform_cell_released(cut, platform_place_g_program_owner);
        kdm_free(&s_file);
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "kdm_check: ");
        mmgr_line_decimal(output_line, s_checks, 1u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, s_failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (s_failed == 0u) ? 0 : 1;
}
