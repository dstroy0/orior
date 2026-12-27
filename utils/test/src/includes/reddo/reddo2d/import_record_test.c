// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// import_record_test.c: the check of the record of an import. A second import writes over the file that the first one
// wrote. A file that a person changed stays, and the new bytes go beside it, on each import after that too. A person
// who puts the bytes of the record back gets the next import again.
//
// The record keeps the line of a file that an import does not put. A path with blanks and a file in a folder of its own
// read back. A damaged record is no record, and an import that stopped leaves the last record. A path that leaves the
// folder is a refusal, and each cell goes back.
//
// A file that already has the new bytes is no changed file, and it gets its line. The files of a set go out together
// under their `.new` names, and the lines of the files that stay keep their digests
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/import_record.h"
#include "../../../ui/cli/cli_check.h"

// the bytes of a file of the check at most, one more than two pieces of a digest
#define CHECK_BYTES 131073u
#define CHECK_TEXT 4096u

// the digits of a digest
#define CHECK_DIGEST "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"

static char s_folder[PATH_MAX_LEN];
static Reddo2dImportRecord s_record;
static char s_written[REDDO2D_ART_PATH];
static unsigned char s_bytes[CHECK_BYTES];
static char s_text[CHECK_TEXT];

// the bytes of a terminated text of the check
static embed_word length_of(const char *text)
{
    return EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = CHECK_TEXT);
}

// the whole path of the file `name` of the folder of the check, whose bytes last to the next call
static const char *path_of(const char *name)
{
    static char path[PATH_MAX_LEN];
    VerbaLinea line = mmgr_line_over(path, EMBED_SIZEOF(path));
    mmgr_line_put(&line, s_folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, name);
    (void)mmgr_line_finish(&line);
    return path;
}

// the file `name` of the folder read into the text of the check: 1, or 0 where it is not there
static int read_of(const char *name)
{
    unsigned long long got = 0ULL;
    const int read = platform_file_read(path_of(name), s_text, EMBED_SIZEOF(s_text) - 1u, &got);
    s_text[read ? got : 0ULL] = '\0';
    return read;
}

// whether the file `name` of the folder holds the terminated `text`
static int file_is(const char *name, const char *text)
{
    return read_of(name) && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_text, .other = text, .cap = CHECK_TEXT);
}

// the terminated `text` written into the file `name`, as a person writes it
static int person_wrote(const char *name, const char *text)
{
    return platform_file_written(path_of(name), text, length_of(text));
}

// an import of the check begun
static unsigned int begun(void)
{
    return EMBED_CALL(reddo2d_import_record.begun, Reddo2dImportRecordCfg, .record = &s_record, .folder = s_folder,
                      .name = "check", .kind = "sheet", .source = "a sheet.json", .bytes = "source", .size = 6u,
                      .owner = g_view_owner, .text_place = platform_place_g_view_owner);
}

// the terminated `text` put to the file `path`
static unsigned int put(const char *path, const char *text)
{
    return EMBED_CALL(reddo2d_import_record.put, Reddo2dImportRecordCfg, .record = &s_record, .path = path,
                      .bytes = text, .size = length_of(text), .owner = g_view_owner, .path_out = s_written);
}

// the terminated `text` put to the file `path` against the file `against` of the set that stays
static unsigned int put_against(const char *path, const char *against, const char *text)
{
    return EMBED_CALL(reddo2d_import_record.put, Reddo2dImportRecordCfg, .record = &s_record, .path = path,
                      .against = against, .bytes = text, .size = length_of(text), .owner = g_view_owner,
                      .path_out = s_written);
}

// whether a person changed the file `path`, where the import has the terminated `text` for it
static unsigned int changed_to(const char *path, const char *text)
{
    return EMBED_CALL(reddo2d_import_record.changed, Reddo2dImportRecordCfg, .record = &s_record, .path = path,
                      .bytes = text, .size = length_of(text), .owner = g_view_owner);
}

// whether a person changed the file `path`
static unsigned int changed(const char *path)
{
    return EMBED_CALL(reddo2d_import_record.changed, Reddo2dImportRecordCfg, .record = &s_record, .path = path,
                      .owner = g_view_owner);
}

// the import ended, with its record written where `whole` is 1
static unsigned int ended(int whole)
{
    return EMBED_CALL(reddo2d_import_record.ended, Reddo2dImportRecordCfg, .record = &s_record,
                      .path = whole ? path_of("check.import") : EMBED_NULL, .owner = g_view_owner);
}

// one whole import of `text` to `path`: 1 where each call reads
static int imported(const char *path, const char *text)
{
    const int read = (begun() == REDDO2D_READ) && (put(path, text) == REDDO2D_READ);
    return (ended(1) == REDDO2D_READ) && read;
}

// whether the last put wrote the file `path`
static int written_is(const char *path)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_written, .other = path, .cap = REDDO2D_ART_PATH);
}

static void rules_checked(void)
{
    cli_check(imported("a.txt", "one") && file_is("a.txt", "one") && written_is("a.txt"),
              "the first import writes a file that is not there");
    cli_check(read_of("check.import") &&
                  EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = s_text, .other = "import sheet a sheet.json ",
                             .cap = EMBED_SIZEOF(s_text)) &&
                  EMBED_CALL(cellul.has, CatenaFinitaCfg, .src = s_text, .cap = EMBED_SIZEOF(s_text),
                             .other = "\nfile a.txt ", .other_len = 12u),
              "the record holds the importer, the source and each file");
    cli_check(imported("a.txt", "two") && file_is("a.txt", "two") && (s_record.kept == 0u),
              "a second import writes over the file that no person changed");
    cli_check(person_wrote("a.txt", "mine") && imported("a.txt", "three") && file_is("a.txt", "mine") &&
                  file_is("a.new.txt", "three") && written_is("a.new.txt") && (s_record.kept == 1u),
              "a file that a person changed stays, and the new bytes go beside it");
    cli_check(imported("a.txt", "four") && file_is("a.txt", "mine") && file_is("a.new.txt", "four") &&
                  (s_record.kept == 1u),
              "the next import finds the same");
    cli_check(person_wrote("a.txt", "two") && imported("a.txt", "five") && file_is("a.txt", "five") &&
                  (s_record.kept == 0u),
              "a file with the bytes of the record takes the import again");
    cli_check(platform_file_removed(path_of("a.txt")) && imported("a.txt", "six") && file_is("a.txt", "six"),
              "a file that a person removed comes back");
}

static void changed_checked(void)
{
    cli_check((begun() == REDDO2D_READ) && (changed("a.txt") == 0u) && (changed("none.txt") == 0u) &&
                  person_wrote("a.txt", "mine") && (changed("a.txt") == 1u) && file_is("a.txt", "mine") &&
                  (s_record.kept == 0u),
              "the question of a changed file writes nothing");
    cli_check((put("b.txt", "b") == REDDO2D_READ) && (ended(1) == REDDO2D_READ), "an import puts another file alone");
    cli_check(person_wrote("a.txt", "six") && imported("a.txt", "seven") && file_is("a.txt", "seven") &&
                  (s_record.kept == 0u),
              "the record keeps the line of a file that an import does not put");
}

static void paths_checked(void)
{
    cli_check(imported("art/deep/a sheet", "one") && imported("art/deep/a sheet", "two") &&
                  file_is("art/deep/a sheet", "two") && (s_record.kept == 0u),
              "a path with a blank goes into folders of its own, and reads back");
    cli_check(person_wrote("art/deep/a sheet", "mine") && imported("art/deep/a sheet", "three") &&
                  file_is("art/deep/a sheet.new", "three"),
              "a name with no end takes `.new` after it");
    cli_check(person_wrote("hero.back.tmx", "mine") && imported("hero.back.tmx", "one") &&
                  file_is("hero.back.new.tmx", "one") && file_is("hero.back.tmx", "mine"),
              "a file that no import wrote stays, and `.new` goes before the last end");
    unsigned int refused = 0u;
    static const char *const s_outside[] = {"",        "../a.txt", "art/../../a.txt", "/a.txt", "\\a.txt", "c:a.txt",
                                            "art\\..", "art/",     "a\nb.txt",        "a.txt\r"};
    const unsigned int count = (unsigned int)(EMBED_SIZEOF(s_outside) / EMBED_SIZEOF(s_outside[0]));
    cli_check(begun() == REDDO2D_READ, "an import begins for the paths outside");
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        refused += ((put(s_outside[at], "out") == REDDO2D_UNKNOWN) && (changed(s_outside[at]) == 1u)) ? 1u : 0u;
    }
    cli_check((refused == count) && (put("art/..a..b.txt", "in") == REDDO2D_READ) && (ended(1) == REDDO2D_READ),
              "a path that leaves the folder is a refusal, and a name with dots in it is not");
}

static void large_checked(void)
{
    for (unsigned int at = 0u; at < CHECK_BYTES; at += 1u)
    {
        // the low byte of a count
        s_bytes[at] = (unsigned char)((at * 31u) >> 3u);
    }
    static const unsigned int s_sizes[] = {0u, 65535u, 65536u, 65537u, 131072u, CHECK_BYTES};
    unsigned int same = 0u;
    for (unsigned int size = 0u; size < 6u; size += 1u)
    {
        for (unsigned int turn = 0u; turn < 2u; turn += 1u)
        {
            const int read = (begun() == REDDO2D_READ) &&
                             (EMBED_CALL(reddo2d_import_record.put, Reddo2dImportRecordCfg, .record = &s_record,
                                         .path = "large.png", .bytes = s_bytes, .size = s_sizes[size],
                                         .owner = g_view_owner, .path_out = s_written) == REDDO2D_READ);
            same += ((ended(1) == REDDO2D_READ) && read && (s_record.kept == 0u)) ? 1u : 0u;
        }
    }
    cli_check(same == 12u, "the digest of a file on the disk is that of its bytes, at each count of pieces");
}

// The files of a record of 300 files, each found again
static void many_checked(void)
{
    unsigned int wrote = 0u;
    for (unsigned int turn = 0u; turn < 2u; turn += 1u)
    {
        cli_check(begun() == REDDO2D_READ, "an import of 300 files begins");
        for (unsigned int at = 0u; at < 300u; at += 1u)
        {
            char path[32];
            VerbaLinea line = mmgr_line_over(path, EMBED_SIZEOF(path));
            mmgr_line_put(&line, "many/");
            mmgr_line_decimal(&line, (at * 7u) % 300u, 1u);
            mmgr_line_put(&line, ".txt");
            (void)mmgr_line_finish(&line);
            wrote += ((put(path, (turn == 0u) ? "one" : "two") == REDDO2D_READ) && written_is(path)) ? 1u : 0u;
        }
        cli_check((ended(1) == REDDO2D_READ) && (s_record.kept == 0u), "an import of 300 files ends");
    }
    cli_check((wrote == 600u) && file_is("many/299.txt", "two"), "each of 300 files finds its line");
}

static void damaged_checked(void)
{
    cli_check(imported("d.txt", "one") && (s_record.kept == 0u), "a record is there to damage");
    // no head, a head and a line with a damaged digest, a line of no file, and one path twice
    static const char *const s_damaged[] = {"",
                                            "mine",
                                            "import sheet a.json 00\n",
                                            "import sheet a.json " CHECK_DIGEST "\nfile d.txt 00\n",
                                            "import sheet a.json " CHECK_DIGEST "\nfiled.txt " CHECK_DIGEST "\n",
                                            "import sheet a.json " CHECK_DIGEST "\nfile d.txt " CHECK_DIGEST
                                            "\nfile d.txt " CHECK_DIGEST "\n"};
    const unsigned int count = (unsigned int)(EMBED_SIZEOF(s_damaged) / EMBED_SIZEOF(s_damaged[0]));
    unsigned int held = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        held += (person_wrote("check.import", s_damaged[at]) && imported("d.txt", "two") && file_is("d.txt", "one") &&
                 file_is("d.new.txt", "two") && (s_record.kept == 1u))
                    ? 1u
                    : 0u;
    }
    cli_check(held == count, "a damaged record is no record, and each file that is there stays");
}

static void stopped_checked(void)
{
    cli_check(platform_file_removed(path_of("d.txt")) && imported("d.txt", "one") && read_of("check.import"),
              "a record is there before an import that stops");
    static char last[CHECK_TEXT];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = last, .src = s_text, .bytes = EMBED_SIZEOF(last));
    cli_check((begun() == REDDO2D_READ) && (put("e.txt", "one") == REDDO2D_READ) && (ended(0) == REDDO2D_READ) &&
                  file_is("check.import", last),
              "an import that stopped leaves the last record");
    static char folder[REDDO2D_ART_PATH + 1u];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = folder, .val = 'a', .bytes = REDDO2D_ART_PATH);
    const unsigned int answer =
        EMBED_CALL(reddo2d_import_record.begun, Reddo2dImportRecordCfg, .record = &s_record, .folder = folder,
                   .name = "check", .kind = "sheet", .source = "a.json", .bytes = EMBED_NULL, .size = 0u,
                   .owner = g_view_owner, .text_place = platform_place_g_view_owner);
    cli_check((answer == REDDO2D_TEXT_LONG) && (ended(0) == REDDO2D_READ),
              "a folder past its bound is a refusal, and the end is right after it");
    cli_check((begun() == REDDO2D_READ) && (put("f.txt", "one") == REDDO2D_READ) &&
                  (EMBED_CALL(reddo2d_import_record.ended, Reddo2dImportRecordCfg, .record = &s_record,
                              .path = path_of("none/check.import"), .owner = g_view_owner) == REDDO2D_UNWRITTEN),
              "a record that does not write is a refusal");
}

// An import that stopped after its first file leaves that file with no line. The next import has the same bytes for it
static void same_checked(void)
{
    cli_check((begun() == REDDO2D_READ) && (put("g.txt", "one") == REDDO2D_READ) && (ended(0) == REDDO2D_READ) &&
                  imported("g.txt", "one") && (s_record.kept == 0u) && written_is("g.txt") && !read_of("g.new.txt"),
              "a file that has the new bytes is no changed file after an import that stopped");
    cli_check(imported("g.txt", "two") && file_is("g.txt", "two") && (s_record.kept == 0u),
              "the file that had the new bytes has its line, and the next import writes over it");
    cli_check(person_wrote("g.txt", "mine") && (begun() == REDDO2D_READ) && (changed_to("g.txt", "mine") == 0u) &&
                  (changed_to("g.txt", "other") == 1u) && (changed_to("g.txt", "min") == 1u) &&
                  (changed("g.txt") == 1u) && (ended(0) == REDDO2D_READ),
              "the question of a changed file takes the new bytes too");
}

// A set of two files. A person changed one of them, and the import puts both beside the files that stay
static void set_checked(void)
{
    cli_check((begun() == REDDO2D_READ) && (put("set/hero.atlas", "page") == REDDO2D_READ) &&
                  (put("set/hero.png", "pixels") == REDDO2D_READ) && (ended(1) == REDDO2D_READ),
              "an import puts a set of two files");
    static char named[REDDO2D_ART_PATH];
    const unsigned int answer =
        EMBED_CALL(reddo2d_import_record.renamed, Reddo2dImportRecordCfg, .path = "set/hero.png", .path_out = named);
    cli_check((answer == REDDO2D_READ) && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = named,
                                                     .other = "set/hero.new.png", .cap = REDDO2D_ART_PATH),
              "a file of a set has its new name before the import puts it");
    int whole = 1;
    for (unsigned int turn = 0u; turn < 2u; turn += 1u)
    {
        whole &= person_wrote("set/hero.atlas", "mine") && (begun() == REDDO2D_READ) &&
                 (changed_to("set/hero.atlas", "page 2") == 1u) && (changed_to("set/hero.png", "pixels 2") == 0u) &&
                 (put_against("set/hero.new.atlas", "set/hero.atlas", "page 2") == REDDO2D_READ) &&
                 written_is("set/hero.new.atlas") &&
                 (put_against("set/hero.new.png", "set/hero.png", "pixels 2") == REDDO2D_READ) &&
                 (s_record.kept == 2u) && (ended(1) == REDDO2D_READ);
    }
    cli_check(whole && file_is("set/hero.atlas", "mine") && file_is("set/hero.png", "pixels") &&
                  file_is("set/hero.new.atlas", "page 2") && file_is("set/hero.new.png", "pixels 2"),
              "a set with one changed file goes beside it whole, on each import after that too");
    cli_check(person_wrote("set/hero.atlas", "page") && (begun() == REDDO2D_READ) &&
                  (changed_to("set/hero.atlas", "page 3") == 0u) && (changed_to("set/hero.png", "pixels 3") == 0u) &&
                  (ended(0) == REDDO2D_READ),
              "each file of a set that stays keeps its line");
    cli_check((begun() == REDDO2D_READ) && (put_against("../out.png", "set/hero.png", "out") == REDDO2D_UNKNOWN) &&
                  (s_record.kept == 0u) && (ended(0) == REDDO2D_READ),
              "a file beside a set stays in the folder too");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check_folder("import_record", s_folder);
    const embed_word before = mmgr_owner_in_use(g_view_owner);
    rules_checked();
    changed_checked();
    paths_checked();
    large_checked();
    many_checked();
    damaged_checked();
    stopped_checked();
    same_checked();
    set_checked();
    cli_check(mmgr_owner_in_use(g_view_owner) == before, "each cell of a record goes back, after a refusal too");
    return cli_on_check();
}
