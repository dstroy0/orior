// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// import_spine_test.c: the files that Import Spine Skeleton writes, and its refusals (ui/r2d/r2d_import_file.c), on a
// tree of its own with no window. The command takes more than one file, and one that does not read does not stop the
// next. The atlas of a skeleton that does not read cuts too.
//
// A second import writes over the files of the first one. A file that a person changed stays, and the new one goes
// beside it. Each page and each region that does not cut is a refusal of its own.
//
// The import starts its own program on the first new skeleton. That program is this check. With a word, it writes a
// file beside that skeleton and ends
#include "../../../../../includes/reddo/reddo2d/png_write.h"
#include "../../../../../ui/r2d/console.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../cli/cli_check.h"

// the bytes of the texts that one command gives, and of a file of the check, at most
#define CHECK_SHOWN_BYTES 16384u
#define CHECK_FILE_BYTES 16384u

// the end of the file that the program of this check writes beside the skeleton that it opens
#define CHECK_OPENED ".opened"

// the times that the check looks for that file, and the nanoseconds between two of them: 20 seconds
#define CHECK_OPENED_TIMES 400u
#define CHECK_OPENED_WAIT 50000000u

// The state that main.c of r2d defines. The script gui_test.sh links the sources of r2d without main.c
R2d g_r2d;

static char s_shown[CHECK_SHOWN_BYTES];
static VerbaLinea s_shown_line;
static char s_file[CHECK_FILE_BYTES];
static unsigned char s_png[CHECK_FILE_BYTES];

// the text kept after the texts before it
void r2d_said(const R2dCfg *args)
{
    mmgr_line_put(&s_shown_line, args->text);
}

// the refusal kept on a line of its own. The answer is 1, as main.c gives it
int r2d_refused(const R2dCfg *args)
{
    mmgr_line_put(&s_shown_line, "refused ");
    mmgr_line_put(&s_shown_line, args->text);
    mmgr_line_ch(&s_shown_line, '\n');
    return 1;
}

// whether the terminated `text` holds the terminated `part`
static int text_has(const char *text, const char *part)
{
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = part, .cap = CHECK_SHOWN_BYTES);
    return EMBED_CALL(cellul.has, CatenaFinitaCfg, .src = text, .cap = CHECK_SHOWN_BYTES, .other = part,
                      .other_len = length)
               ? 1
               : 0;
}

// whether the terminated texts are the same
static int same(const char *one, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one, .other = other, .cap = CHECK_FILE_BYTES);
}

// the whole path of the file `name` of the tree into `path`
static void path_whole(const char *name, char *path)
{
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = g_r2d.root, .relative = name, .joined = path);
}

// the `size` bytes at `bytes` written to the file `name` of the tree
static void bytes_made(const char *name, const void *bytes, unsigned long long size)
{
    char path[PATH_MAX_LEN];
    path_whole(name, path);
    cli_check(platform_file_written(path, bytes, size), name);
}

// the terminated `text` written to the file `name` of the tree
static void file_made(const char *name, const char *text)
{
    bytes_made(name, text, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = CHECK_FILE_BYTES));
}

// the folder `name` of the tree made
static void folder_made(const char *name)
{
    char path[PATH_MAX_LEN];
    path_whole(name, path);
    cli_check(platform_folder_made(path), name);
}

// whether the file `name` of the tree is there
static int file_there(const char *name)
{
    char path[PATH_MAX_LEN];
    unsigned long long size = 0ULL;
    path_whole(name, path);
    return platform_file_size(path, &size);
}

// the file `name` of the tree read into s_file, which is empty where the file is not there
static const char *file_read(const char *name)
{
    char path[PATH_MAX_LEN];
    unsigned long long size = 0ULL;
    path_whole(name, path);
    const int filled = platform_file_read(path, s_file, sizeof(s_file) - 1u, &size);
    s_file[filled ? size : 0ULL] = '\0';
    return s_file;
}

// a page of 4 by 1 pixels of the color `color`, written to the file `name` of the tree
static void page_made(const char *name, Color color)
{
    Color pixels[4] = {color, color, color, color};
    const Raster page = {.width = 4u, .height = 1u, .pixels = pixels};
    unsigned long long size = 0ULL;
    (void)EMBED_CALL(reddo2d_png.written, Reddo2dPngCfg, .width = 4u, .height = 1u, .raster = &page, .out = s_png,
                     .room = sizeof(s_png), .size_out = &size, .owner = g_view_owner);
    bytes_made(name, s_png, size);
}

// The first pixel of the image `name` of the tree, 0 where the file is not there or does not read
static Color image_color(const char *name)
{
    char path[PATH_MAX_LEN];
    unsigned long long size = 0ULL;
    Raster raster = {.pixels = NULL};
    path_whole(name, path);
    Color color = 0u;
    if (platform_file_read(path, s_png, sizeof(s_png), &size) &&
        (EMBED_CALL(reddo2d_png_art.read, Reddo2dPngArtCfg, .bytes = s_png, .size = size, .raster_out = &raster,
                    .owner = g_view_owner) == REDDO2D_READ))
    {
        color = raster.pixels[0];
    }
    if (raster.pixels != NULL)
    {
        g_platform_guard->buf_release(raster.pixels, g_view_owner);
    }
    return color;
}

// The `count` files at `words` imported by one command, with its texts into s_shown. The answer of the command
static int files_imported(const char *const *words, unsigned int count)
{
    s_shown_line = mmgr_line_over(s_shown, sizeof(s_shown));
    EMBED_CALL(r2d_console.cleared, R2dConsoleCfg, .at = 0u);
    const int answer =
        EMBED_CALL(r2d_import_run, R2dCfg, .r2d = &g_r2d, .text = "import-spine", .words = words, .count = count);
    (void)mmgr_line_finish(&s_shown_line);
    return answer;
}

// the file `name` imported alone, as above
static int file_imported(const char *name)
{
    const char *const words[1u] = {name};
    return files_imported(words, 1u);
}

// whether the program of this check opened the skeleton `name`, after a wait for it
static int skeleton_opened(const char *name)
{
    char opened[PATH_MAX_LEN];
    VerbaLinea line = mmgr_line_over(opened, sizeof(opened));
    mmgr_line_put(&line, name);
    mmgr_line_put(&line, CHECK_OPENED);
    (void)mmgr_line_finish(&line);
    // no thread writes this word, and thus each wait on it ends at its time
    embed_atomic_word still;
    EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &still, .value = 0u);
    for (unsigned int at = 0u; !file_there(opened) && (at < CHECK_OPENED_TIMES); at += 1u)
    {
        (void)EMBED_CALL(embed_turnstile_table.word_wait, EmbedWordWaitCfg, .word = &still, .old_value = 0u,
                         .nanoseconds = CHECK_OPENED_WAIT);
    }
    return file_there(opened);
}

// A skeleton of version 4.2 whose bone `arm` is at `x_`. Its two attachments name the images `arm` and `leg`
#define CHECK_SKELETON(x_)                                                                                             \
    "{\"skeleton\":{\"spine\":\"4.2.11\",\"x\":0,\"y\":0,\"width\":4,\"height\":4,\"images\":\"./images/\"},"          \
    "\"bones\":[{\"name\":\"root\"},{\"name\":\"arm\",\"parent\":\"root\",\"x\":" x_ "}],"                             \
    "\"slots\":[{\"name\":\"a\",\"bone\":\"root\"}],"                                                                  \
    "\"skins\":[{\"name\":\"default\",\"attachments\":{\"a\":{\"arm\":{\"width\":1,\"height\":1},"                     \
    "\"leg\":{\"width\":1,\"height\":1}}}}]}"

// a skeleton whose second line has a number that does not read, and whose head names the folder `art`
static const char s_damaged[] = "{\"skeleton\":{\"spine\":\"4.2.11\",\"images\":\"./art/\"},\n"
                                "\"bones\":[{\"name\":\"root\",\"x\":\"wide\"}]}";
static const char s_atlas[] = "page.png\nsize: 4, 1\narm\nbounds: 0, 0, 1, 1\nleg\nbounds: 1, 0, 1, 1\n";

// The head of a binary of version 5.0 that ends after its version
static const unsigned char s_head[] = {0, 0, 0, 0, 0, 0, 0, 0, 7, '5', '.', '0', '.', '0', '0'};

// a command with three files, whose first one does not read
static void files_checked(void)
{
    folder_made("two");
    file_made("two/bad.json", s_damaged);
    file_made("two/good.json", CHECK_SKELETON("1"));
    file_made("two/last.json", CHECK_SKELETON("2"));
    file_made("two/page.atlas", s_atlas);
    page_made("two/page.png", 0xffff0000u);
    const char *const words[3u] = {"two/bad.json", "two/good.json", "two/last.json"};
    cli_check((files_imported(words, 3u) == 0) && text_has(s_shown, "refused two/bad.json:2: "),
              "a command with a file that does not read answers 0, with the line of that file");
    cli_check(!file_there("two/bad.skeleton") && text_has(file_read("two/good.skeleton"), "bone root.arm x 1\n") &&
                  text_has(file_read("two/last.skeleton"), "bone root.arm x 2\n"),
              "a file that does not read does not stop the next ones");
    cli_check(text_has(s_shown, "Imported two/good.skeleton\n") && text_has(s_shown, "Imported two/last.skeleton\n"),
              "each import names the skeleton that it writes");
    cli_check(image_color("two/art/arm.png") == 0xffff0000u,
              "the atlas of a skeleton that does not read cuts into the folder that its head names");
    cli_check(skeleton_opened("two/good.skeleton") && !file_there("two/last.skeleton" CHECK_OPENED),
              "r2d opens the first skeleton that it writes");
    cli_check((files_imported(words, 0u) == 0) && text_has(s_shown, "Usage: r2d import-spine <json|skel>..."),
              "a command with no file gives its use");
}

// the files of an import that does not read
static void damaged_checked(void)
{
    folder_made("none");
    file_made("none/hero.json", "{\"skeleton\":");
    file_made("none/hero.atlas", s_atlas);
    page_made("none/page.png", 0xff00ff00u);
    cli_check((file_imported("none/hero.json") == 0) && text_has(s_shown, "refused none/hero.json:1: ") &&
                  (image_color("none/images/leg.png") == 0xff00ff00u),
              "the atlas of a skeleton whose head does not read cuts into ./images/");
    cli_check(text_has(file_read("none/hero.import"), "import spine none/hero.json ") &&
                  text_has(s_file, "\nfile images/leg.png ") && !text_has(s_file, "hero.skeleton"),
              "the record holds the images of that cut alone");
    folder_made("bare");
    bytes_made("bare/hero.skel", s_head, sizeof(s_head));
    cli_check((file_imported("bare/hero.skel") == 0) && text_has(s_shown, "refused bare/hero.skel: byte 15: ") &&
                  !file_there("bare/hero.import"),
              "a binary that does not read names its byte, and an import that writes nothing leaves no record");
    // a JSON at the bound of a file, which the system makes from its last byte alone
    folder_made("large");
    bytes_made("large/hero.skel", s_head, sizeof(s_head));
    file_made("large/hero.json", "{");
    char large[PATH_MAX_LEN];
    path_whole("large/hero.json", large);
    cli_check(platform_file_written_at(large, REDDO2D_FILE_BYTES - 1ULL, "}", 1ULL), "large/hero.json");
    cli_check((file_imported("large/hero.skel") == 0) && text_has(s_shown, "refused large/hero.json: ") &&
                  !text_has(s_shown, "refused large/hero.json: byte"),
              "a JSON that takes the place of a binary and does not read names no byte of that binary");
    cli_check((file_imported("bare/gone.json") == 0) && text_has(s_shown, "refused bare/gone.json: ") &&
                  !file_there("bare/images"),
              "a file that is not there is a refusal alone");
}

// a second import after a new export, first with the files of the import as they are, then with changes of a person
static void again_checked(void)
{
    folder_made("again");
    file_made("again/hero.json", CHECK_SKELETON("1"));
    file_made("again/hero.atlas", s_atlas);
    page_made("again/page.png", 0xffff0000u);
    cli_check((file_imported("again/hero.json") == 1) &&
                  same(s_shown, "Images: 2 written, 0 already there\nImported again/hero.skeleton\n"),
              "an import names its skeleton and counts its images");
    cli_check(text_has(file_read("again/hero.import"), "import spine again/hero.json ") &&
                  text_has(s_file, "\nfile images/arm.png ") && text_has(s_file, "\nfile images/leg.png ") &&
                  text_has(s_file, "\nfile hero.skeleton "),
              "the record of the import has each file that it wrote");
    file_made("again/hero.json", CHECK_SKELETON("2"));
    page_made("again/page.png", 0xff00ff00u);
    cli_check((file_imported("again/hero.json") == 1) &&
                  text_has(file_read("again/hero.skeleton"), "bone root.arm x 2\n") &&
                  (image_color("again/images/arm.png") == 0xff00ff00u) && !file_there("again/hero.new.skeleton"),
              "a second import writes over the files that no person changed");
    file_made("again/hero.skeleton", "; mine\n");
    page_made("again/images/arm.png", 0xff0000ffu);
    file_made("again/hero.json", CHECK_SKELETON("3"));
    page_made("again/page.png", 0xffffff00u);
    cli_check((file_imported("again/hero.json") == 1) && same(file_read("again/hero.skeleton"), "; mine\n") &&
                  text_has(file_read("again/hero.new.skeleton"), "bone root.arm x 3\n"),
              "a skeleton that a person changed stays, and the new one goes beside it");
    cli_check(same(s_shown, "Images: 1 written, 1 already there\nYou changed again/hero.skeleton, so it stays. "
                            "The new import is in again/hero.new.skeleton\n"),
              "the import names both skeletons, and counts the image that stays");
    cli_check((image_color("again/images/arm.png") == 0xff0000ffu) &&
                  (image_color("again/images/arm.new.png") == 0xffffff00u) &&
                  (image_color("again/images/leg.png") == 0xffffff00u),
              "an image that a person changed stays, and the new one goes beside it");
    const R2dConsoleRow *row = NULL;
    cli_check((EMBED_CALL(r2d_console.rows, R2dConsoleCfg, .at = 0u) == 2u) &&
                  EMBED_CALL(r2d_console.row, R2dConsoleCfg, .at = 1u, .row_out = &row) &&
                  (row->type == R2D_CONSOLE_LOG) && text_has(row->text, "You changed again/hero.skeleton"),
              "each text of the import is a log of the Console");
    folder_made("old");
    file_made("old/hero.json", CHECK_SKELETON("4"));
    file_made("old/hero.skeleton", "; of an import with no record\n");
    cli_check((file_imported("old/hero.json") == 1) &&
                  same(file_read("old/hero.skeleton"), "; of an import with no record\n") &&
                  text_has(file_read("old/hero.new.skeleton"), "bone root.arm x 4\n"),
              "a skeleton with no record stays");
}

// an atlas with a page that is not there, a page that does not read, and two regions that do not fit
static void refusals_checked(void)
{
    folder_made("pages");
    file_made("pages/hero.json", CHECK_SKELETON("1"));
    file_made("pages/hero.atlas", "gone.png\nsize: 4, 1\nfar\nbounds: 0, 0, 1, 1\nfarther\nbounds: 1, 0, 1, 1\n\n"
                                  "odd.png\nsize: 4, 1\nhand\nbounds: 0, 0, 1, 1\n\n"
                                  "page.png\nsize: 4, 1\nwalk\nindex: 0\nbounds: 9, 0, 1, 1\n"
                                  "past\nbounds: 9, 0, 1, 1\narm\nbounds: 0, 0, 1, 1\nleg\nbounds: 1, 0, 1, 1\n");
    file_made("pages/odd.png", "this is no image, and it has more bytes than a head");
    page_made("pages/page.png", 0xffff0000u);
    cli_check((file_imported("pages/hero.json") == 0) && (image_color("pages/images/arm.png") == 0xffff0000u) &&
                  (image_color("pages/images/leg.png") == 0xffff0000u),
              "a page and a region that do not cut do not stop the others");
    static const char *const s_refused[4] = {
        "/pages/gone.png: ", "/pages/odd.png: ", "/pages/hero.atlas:15: ", "/pages/hero.atlas:18: "};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_refused[at], .cap = CHECK_SHOWN_BYTES);
        const char *const first = EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = s_shown, .cap = CHECK_SHOWN_BYTES,
                                             .other = s_refused[at], .other_len = length);
        cli_check((first != NULL) && !text_has(first + length, s_refused[at]), s_refused[at]);
    }
    cli_check(skeleton_opened("pages/hero.skeleton"), "a skeleton opens where its atlas does not cut whole");
}

// the program that the import starts on the skeleton `name`: it writes its file beside that skeleton
static void opened_put(const char *name)
{
    char path[PATH_MAX_LEN];
    VerbaLinea line = mmgr_line_over(path, sizeof(path));
    char root[PATH_MAX_LEN];
    if (EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = R2D_SETTING_ROOT,
                   .value_out = root, .capacity = sizeof(root)))
    {
        mmgr_line_put(&line, root);
        mmgr_line_ch(&line, '/');
        mmgr_line_put(&line, name);
        mmgr_line_put(&line, CHECK_OPENED);
        (void)mmgr_line_finish(&line);
        (void)platform_file_written(path, name, 1u);
    }
}

int program_main(int word_count, char **words)
{
    if (word_count > 1)
    {
        opened_put(words[1]);
        return 0;
    }
    (void)pool_made(POOL_BYTES);
    cli_check_folder("import_spine_tree", g_r2d.root);
    files_checked();
    damaged_checked();
    again_checked();
    refusals_checked();
    return cli_on_check();
}
