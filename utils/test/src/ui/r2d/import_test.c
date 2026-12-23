// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// import_test.c: the command Import Spine Skeleton of r2d (ui/r2d/r2d_import.c) on a tree of its own, with no window.
// A note of the import goes to the standard error and to the Console, with its file and its line. A binary of a version
// after 4.3 that does not read gives its place to the JSON beside it.
//
// The import starts its own program on the new skeleton. That program is this check, and with a word it ends at once
#include "../../../../../ui/r2d/console.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../cli/cli_check.h"

// the bytes of the texts that one command gives, and of a file of the check, at most
#define CHECK_SAID_BYTES 16384u
#define CHECK_FILE_BYTES 16384u

// The state that main.c of r2d defines. The script gui_test.sh links the sources of r2d without main.c
R2d g_r2d;

static char s_said[CHECK_SAID_BYTES];
static VerbaLinea s_said_line;
static char s_file[CHECK_FILE_BYTES];

// the text kept after the texts before it
void r2d_said(const R2dCfg *args)
{
    mmgr_line_put(&s_said_line, args->text);
}

// the refusal kept on a line of its own. The answer is 1, as main.c gives it
int r2d_refused(const R2dCfg *args)
{
    mmgr_line_put(&s_said_line, "refused ");
    mmgr_line_put(&s_said_line, args->text);
    mmgr_line_ch(&s_said_line, '\n');
    return 1;
}

// whether the terminated `text` holds the terminated `part`
static int text_has(const char *text, const char *part)
{
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = part, .cap = CHECK_SAID_BYTES);
    return EMBED_CALL(cellul.has, CatenaFinitaCfg, .src = text, .cap = CHECK_SAID_BYTES, .other = part,
                      .other_len = length)
               ? 1
               : 0;
}

// the `size` bytes at `bytes` written to the file `name` of the tree
static void file_made(const char *name, const void *bytes, unsigned long long size)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = g_r2d.root, .relative = name, .joined = path);
    cli_check(platform_file_written(path, bytes, size), name);
}

// the file `name` of the tree read into s_file, which is empty where the file is not there
static void file_read(const char *name)
{
    char path[PATH_MAX_LEN];
    unsigned long long size = 0ULL;
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = g_r2d.root, .relative = name, .joined = path);
    const int filled = platform_file_read(path, s_file, sizeof(s_file) - 1u, &size);
    s_file[filled ? size : 0ULL] = '\0';
}

// The file `name` of the tree imported by the command, with its texts into s_said. The answer of the command
static int imported(const char *name)
{
    const char *const words[1u] = {name};
    s_said_line = mmgr_line_over(s_said, sizeof(s_said));
    EMBED_CALL(r2d_console.cleared, R2dConsoleCfg, .at = 0u);
    const int answer =
        EMBED_CALL(r2d_import_run, R2dCfg, .r2d = &g_r2d, .text = "import-spine", .words = words, .count = 1u);
    (void)mmgr_line_finish(&s_said_line);
    return answer;
}

// A JSON of a version after 4.3, with two members on its second line that the import does not know
static const char s_late[] =
    "{\"skeleton\":{\"spine\":\"5.0.00-beta\"},\n"
    "\"bones\":[{\"name\":\"root\",\"mood\":1,\"glow\":2},{\"name\":\"arm\",\"parent\":\"root\",\"mood\":3}]}";

// a JSON whose second line has a number that does not read
static const char s_odd[] = "{\"skeleton\":{\"spine\":\"5.0.00\"},\n\"bones\":[{\"name\":\"root\",\"x\":\"wide\"}]}";

// the head of a binary of version 5.0 that ends after its version
static const unsigned char s_head[] = {0, 0, 0, 0, 0, 0, 0, 0, 7, '5', '.', '0', '.', '0', '0'};

// a JSON of version 3.7, whose head has a size and no place, with a region round 10, 50
static const char s_early[] =
    "{\"skeleton\":{\"spine\":\"3.7.94\",\"width\":4,\"height\":4},\"bones\":[{\"name\":\"root\",\"x\":10}],"
    "\"slots\":[{\"name\":\"body\",\"bone\":\"root\",\"attachment\":\"art\"}],"
    "\"skins\":{\"default\":{\"body\":{\"art\":{\"y\":50,\"width\":40,\"height\":100}}}}}";

int program_main(int word_count, char **words)
{
    (void)words;
    if (word_count > 1)
    {
        // the import started this program on the skeleton
        return 0;
    }
    (void)pool_made(POOL_BYTES);
    cli_check_folder("import_tree", g_r2d.root);
    file_made("late.json", s_late, sizeof(s_late) - 1u);
    cli_check(imported("late.json") == 1, "a JSON of a version after 4.3 imports");
    file_read("late.skeleton");
    cli_check(text_has(s_file, "bone root.arm\n"), "the skeleton of the JSON is beside it");
    cli_check(text_has(s_said, "late.json:1: note: the version is not one that the import knows, and it reads as 4.3: "
                               "5.0.00-beta\n"),
              "a version that the import does not know gives a note with its file and its line");
    cli_check(text_has(s_said, "late.json:2: note: a member that the import does not know: mood\n"
                               "late.json:2: note: a member that the import does not know: glow\n") &&
                  !text_has(s_said, "refused"),
              "a member that the import does not know gives one note, in the order of the file");
    const R2dConsoleRow *row = NULL;
    cli_check((EMBED_CALL(r2d_console.rows, R2dConsoleCfg, .at = 0u) == 3u) &&
                  EMBED_CALL(r2d_console.row, R2dConsoleCfg, .at = 0u, .row_out = &row) &&
                  (row->type == R2D_CONSOLE_LOG) && text_has(row->text, "late.json:1: note: "),
              "each note is a log of the Console");
    file_made("both.skel", s_head, sizeof(s_head));
    file_made("both.json", s_late, sizeof(s_late) - 1u);
    cli_check(imported("both.skel") == 1,
              "a binary of a version after 4.3 that does not read takes the JSON beside it");
    file_read("both.skeleton");
    cli_check(text_has(s_file, "skeleton both\n") && text_has(s_file, "bone root.arm\n") &&
                  text_has(s_said, "both.skel: note: ") && text_has(s_said, "both.json:2: note: "),
              "the skeleton is that of the JSON, and a note names both files");
    file_made("one.skel", s_head, sizeof(s_head));
    cli_check((imported("one.skel") == 0) && text_has(s_said, "refused one.skel: "),
              "a binary that does not read with no JSON beside it is a refusal");
    file_read("one.skeleton");
    cli_check(s_file[0] == '\0', "a refusal writes no skeleton");
    file_made("odd.skel", s_head, sizeof(s_head));
    file_made("odd.json", s_odd, sizeof(s_odd) - 1u);
    cli_check((imported("odd.skel") == 0) && text_has(s_said, "refused odd.json:2: "),
              "a JSON beside a binary that does not read either is a refusal at its own line");
    file_made("early.json", s_early, sizeof(s_early) - 1u);
    cli_check(imported("early.json") == 1, "a JSON of version 3.7 imports");
    file_read("early.skeleton");
    cli_check(text_has(s_file, "skeleton early\nsize 4 4\n") && text_has(s_file, "\nx -10\ny -100\nsize 40 100\n"),
              "the box of the setup pose gives the place and the size of a head with no place");
    return cli_on_check();
}
