// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// import_test.c: the command Import Spine Skeleton of r2d (ui/r2d/r2d.c) on a tree of its own, with no window.
// A note of the import goes to the standard error and to the Console, with its file and its line. A binary of a version
// after 4.3 that does not read gives its place to the JSON beside it.
//
// An export with two atlases beside it and no folder of images gets its images from both, in ./images/. An export with
// no atlas gives a note of that.
//
// Import PSD takes a file of the writer of psd.h, with its options.
//
// The import starts its own program on the new skeleton. That program is this check, and with a word it ends at once
#include "../../../../../includes/formats/psd/psd.h"
#include "../../../../../includes/reddo/reddo2d/png_write.h"
#include "../../../../../ui/r2d/console.h"
#include "../../../../../ui/r2d/r2d.c"
#include "../cli/cli_check.h"

// the bytes of the texts that one command gives, and of a file of the check, at most
#define CHECK_SHOWN_BYTES 16384u
#define CHECK_FILE_BYTES 16384u

static char s_shown[CHECK_SHOWN_BYTES];
static VerbaLinea s_shown_line;
static char s_file[CHECK_FILE_BYTES];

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
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = part, .cap = CHECK_SHOWN_BYTES);
    return EMBED_CALL(cellul.has, CatenaFinitaCfg, .src = text, .cap = CHECK_SHOWN_BYTES, .other = part,
                      .other_len = length)
               ? 1
               : 0;
}

// the `size` bytes at `bytes` written to the file `name` of the tree
static void file_made(const char *name, const void *bytes, unsigned long long size)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_r2d.root, .relative = name, .joined = path);
    cli_check(platform_file_written(path, bytes, size), name);
}

// the file `name` of the tree read into s_file, which is empty where the file is not there
static void file_read(const char *name)
{
    char path[PATH_MAX_LEN];
    unsigned long long size = 0ULL;
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_r2d.root, .relative = name, .joined = path);
    const int filled = platform_file_read(path, s_file, EMBED_SIZEOF(s_file) - 1u, &size);
    s_file[filled ? size : 0ULL] = '\0';
}

// The file `name` of the tree imported by the command, with its texts into s_shown. The answer of the command
static int imported(const char *name)
{
    const char *const words[1u] = {name};
    s_shown_line = mmgr_line_over(s_shown, EMBED_SIZEOF(s_shown));
    EMBED_CALL(r2d_console.cleared, R2dConsoleCfg, .at = 0u);
    const int answer =
        EMBED_CALL(r2d_import_run, R2dCfg, .r2d = &s_r2d, .text = "import-spine", .words = words, .count = 1u);
    (void)mmgr_line_finish(&s_shown_line);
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

// a page of 2 by 1 pixels of the color `color`, written to the file `name` of the tree
static void page_made(const char *name, Color color)
{
    static unsigned char s_png[CHECK_FILE_BYTES];
    Color pixels[2] = {color, color};
    const Raster page = {.width = 2u, .height = 1u, .pixels = pixels};
    unsigned long long size = 0ULL;
    (void)EMBED_CALL(reddo2d_png.written, Reddo2dPngCfg, .width = 2u, .height = 1u, .raster = &page, .out = s_png,
                     .room = EMBED_SIZEOF(s_png), .size_out = &size, .owner = g_view_owner);
    file_made(name, s_png, size);
}

// a JSON of version 4.2 with no folder of images, whose two attachments name two images
static const char s_hero[] =
    "{\"skeleton\":{\"spine\":\"4.2.11\",\"x\":0,\"y\":0,\"width\":4,\"height\":4},"
    "\"bones\":[{\"name\":\"root\"}],\"slots\":[{\"name\":\"a\",\"bone\":\"root\"}],"
    "\"skins\":[{\"name\":\"default\",\"attachments\":{\"a\":{\"arm\":{\"width\":1,\"height\":1},"
    "\"leg\":{\"width\":1,\"height\":1}}}}]}";
static const char s_straight[] = "hero.png\nsize: 2, 1\narm\nbounds: 0, 0, 1, 1\n";
static const char s_pma[] = "hero-pma.png\nsize: 2, 1\npma: true\narm\nbounds: 0, 0, 1, 1\nleg\nbounds: 1, 0, 1, 1\n";

// an export with two atlases beside it, and none with its name
static void atlases_checked(void)
{
    char path[PATH_MAX_LEN];
    unsigned long long size = 0ULL;
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_r2d.root, .relative = "hero", .joined = path);
    cli_check(platform_folder_made(path), "the folder of the atlases");
    file_made("hero/hero-ess.json", s_hero, EMBED_SIZEOF(s_hero) - 1u);
    file_made("hero/hero.atlas", s_straight, EMBED_SIZEOF(s_straight) - 1u);
    file_made("hero/hero-pma.atlas", s_pma, EMBED_SIZEOF(s_pma) - 1u);
    page_made("hero/hero.png", 0xffff0000u);
    page_made("hero/hero-pma.png", 0xff0000ffu);
    cli_check((imported("hero/hero-ess.json") == 1) && !text_has(s_shown, "note: "),
              "an export with two atlases beside it imports with no note");
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_r2d.root, .relative = "hero/images/arm.png",
               .joined = path);
    const int arm = platform_file_size(path, &size);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_r2d.root, .relative = "hero/images/leg.png",
               .joined = path);
    cli_check(arm && platform_file_size(path, &size), "each image that the skeleton names is in the folder");
    file_read("hero/hero-ess.skeleton");
    cli_check(text_has(s_file, "end\nimages ./images/\n"), "the skeleton names the folder of its images");
}

// a PSD of 4 by 4 pixels with the layers `low` and `high`, written to the file `name` of the tree
static void psd_made(const char *name, const char *low, const char *high)
{
    static unsigned char s_psd[CHECK_FILE_BYTES];
    const char *const names[2] = {low, high};
    Color pixels[16];
    const Raster raster = {.width = 4u, .height = 4u, .pixels = pixels};
    for (unsigned int at = 0u; at < 16u; at += 1u)
    {
        pixels[at] = 0xff204060u;
    }
    unsigned int sizes[PSD_CHANNELS];
    unsigned long long size = 0ULL;
    unsigned long long channels = 0ULL;
    PsdCfg call = {.width = 4u,
                   .height = 4u,
                   .layers = 2u,
                   .names = 40u,
                   .raster = &raster,
                   .shown = 1u,
                   .sizes = sizes,
                   .size_out = &size};
    const unsigned long long start = formats_psd.start(&call);
    int whole = 1;
    for (unsigned int layer = 0u; layer < 2u; layer += 1u)
    {
        call.layer = layer;
        call.name = names[layer];
        call.out = s_psd + start + channels;
        call.room = EMBED_SIZEOF(s_psd) - start - channels;
        whole = whole && (formats_psd.layer(&call) == PSD_WRITTEN);
        channels += size;
        call.out = s_psd + formats_psd.place(&call);
        call.room = start;
        whole = whole && (formats_psd.record(&call) == PSD_WRITTEN);
    }
    call.bytes = channels;
    call.out = s_psd + start + channels;
    whole = whole && (formats_psd.end(&call) == PSD_WRITTEN);
    const unsigned long long bytes = start + channels + size;
    call.out = s_psd;
    cli_check(whole && (formats_psd.head(&call) == PSD_WRITTEN), "the PSD of the check");
    file_made(name, s_psd, bytes);
}

// the `count` words at `words` as those of Import PSD
static int psds_imported(const char *const *words, unsigned int count)
{
    s_shown_line = mmgr_line_over(s_shown, EMBED_SIZEOF(s_shown));
    const int answer =
        EMBED_CALL(r2d_import_run, R2dCfg, .r2d = &s_r2d, .text = "import-psd", .words = words, .count = count);
    (void)mmgr_line_finish(&s_shown_line);
    return answer;
}

// the view of r2d put on the file `name` of the tree, with the text `text` in the file
static void package_viewed(const char *name, const char *text)
{
    char why_text[ERR_MSG_MAX_LEN];
    VerbaLinea why = mmgr_line_over(why_text, EMBED_SIZEOF(why_text));
    file_made(name, text, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = CHECK_FILE_BYTES));
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_r2d.root, .relative = name, .joined = s_r2d.path);
    s_r2d.viewed = EMBED_CALL(r2d_text.opened, R2dTextCfg, .root = s_r2d.root, .path = name, .key_out = s_r2d.view_key,
                              .err_msg = &why);
    cli_check(s_r2d.viewed, "the skeleton of the package opens");
}

static void view_text_put(const EachTextLengthCfg *args)
{
    // the texts of the check are short, and fit a size
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_file, .src = args->text, .bytes = (embed_word)args->length);
    s_file[args->length] = '\0';
}

// the text of the view read into s_file
static void view_read(void)
{
    s_file[0] = '\0';
    (void)EMBED_CALL(r2d_text.whole, R2dTextCfg, .key = s_r2d.view_key, .each = view_text_put);
}

// Import PSD: a skeleton beside the file, and an image for each layer. The options change the images
static void psds_checked(void)
{
    char path[PATH_MAX_LEN];
    unsigned long long size = 0ULL;
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_r2d.root, .relative = "art", .joined = path);
    cli_check(platform_folder_made(path), "the folder of the PSD");
    psd_made("art/knight.psd", "body", "Layer 1 [slot:head]");
    cli_check((psds_imported((const char *const[]){"art/knight.psd"}, 1u) == 1) &&
                  text_has(s_shown, "Images: 2 written, 0 already there\n") &&
                  text_has(s_shown, "Imported art/knight.skeleton\n"),
              "a PSD imports as a skeleton beside it");
    file_read("art/knight.skeleton");
    cli_check(text_has(s_file, "slot root.body attachment body\nslot root.head attachment \"Layer 1\"\n") &&
                  text_has(s_file, "body region x 0 y 0 width 6 height 6\n"),
              "the skeleton has a slot for each layer, and each image has a padding of 1");
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_r2d.root, .relative = "art/images/Layer 1.png",
               .joined = path);
    cli_check(platform_file_size(path, &size), "the images are in the folder beside the skeleton");
    static const char *const s_options[6] = {"art/knight.psd", "--scale", "0.5", "--pad", "0", "--no-trim"};
    cli_check(psds_imported(s_options, 6u) == 1, "Import PSD takes its options after the files");
    file_read("art/knight.skeleton");
    cli_check(text_has(s_file, "body region x 0 y 0 width 2 height 2\n"), "the options change the images");
    static const char *const s_odd[3][3] = {
        {"art/knight.psd", "--scale", "big"}, {"art/knight.psd", "--pad", "-1"}, {"art/knight.psd", "--trim", "1"}};
    int refused = 1;
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        refused = refused && (psds_imported(s_odd[at], 3u) == 0) && text_has(s_shown, "Usage: r2d import-psd <psd>");
    }
    cli_check(refused && (psds_imported(s_odd[0], 2u) == 0), "an option that does not read shows the usage");
    // the skeleton of the view takes the import, and an undo takes it back
    static const char s_open[] = "skeleton open\nsize 8 8\nimages ./parts\nbone root\nslot root.body attachment body\n"
                                 "skin default\nattachment root.body.body region x 7 y 7 width 1 height 1\nend\n";
    package_viewed("art/open.skeleton", s_open);
    cli_check(EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = s_r2d.view_key) &&
                  (psds_imported((const char *const[]){"art/knight.psd", "--into"}, 2u) == 1) &&
                  text_has(s_shown, "Images: 2 written") && !text_has(s_shown, "Imported "),
              "Import PSD goes into the open skeleton, and starts no other one");
    view_read();
    cli_check(text_has(s_file, "slot root.body attachment body\nslot root.head attachment \"Layer 1\"\nskin default\n"
                               "attachment root.body.body region x 7 y 7 width 1 height 1\n") &&
                  text_has(s_file, "attachment \"root.head.Layer 1\" region x 0 y 0 width 6 height 6\nend\n"),
              "the skeleton gets the new slot, and its own attachment stays");
    cli_check(text_has(s_file, "images ./parts\npsd knight.psd\nbone root\n"),
              "the skeleton names its PSD file from its own folder");
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_r2d.root, .relative = "art/parts/body.png",
               .joined = path);
    cli_check(platform_file_size(path, &size), "the images go into the folder that the skeleton names");
    cli_check(psds_imported((const char *const[]){"art/knight.psd", "--into", "--replace"}, 3u) == 1,
              "a second import can replace");
    view_read();
    cli_check(text_has(s_file, "attachment root.body.body region x 0 y 0 width 6 height 6\n"),
              "with Replace, the attachment is that of the PSD");
    char why_text[ERR_MSG_MAX_LEN];
    VerbaLinea why = mmgr_line_over(why_text, EMBED_SIZEOF(why_text));
    (void)EMBED_CALL(r2d_text.stepped, R2dTextCfg, .key = s_r2d.view_key, .name = "undo", .err_msg = &why);
    (void)EMBED_CALL(r2d_text.stepped, R2dTextCfg, .key = s_r2d.view_key, .name = "undo", .err_msg = &why);
    view_read();
    cli_check(EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_file, .other = s_open, .cap = CHECK_FILE_BYTES),
              "each import is one step of undo");
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = s_r2d.view_key);
    EMBED_CALL(r2d_text.closed, R2dTextCfg, .key = s_r2d.view_key);
    s_r2d.viewed = 0;
    psd_made("art/twin.psd", "arm", "arm");
    cli_check((psds_imported((const char *const[]){"art/twin.psd"}, 1u) == 0) &&
                  text_has(s_shown, "refused art/twin.psd: layer arm: a name"),
              "a refusal names the layer");
    file_made("art/none.psd", "GIF89a", 6u);
    cli_check((psds_imported((const char *const[]){"art/none.psd"}, 1u) == 0) &&
                  text_has(s_shown, "refused art/none.psd: "),
              "a file that is no PSD is a refusal");
}

// the command `command` of the menu File on the path `path`, as the door gives it, or as the picker does with `asking`
static int filed(const char *command, const char *path, int asking)
{
    const char *const words[1u] = {path};
    s_shown_line = mmgr_line_over(s_shown, EMBED_SIZEOF(s_shown));
    const int answer = EMBED_CALL(r2d_files_run, R2dCfg, .r2d = &s_r2d, .text = command, .words = words, .count = 1u,
                                  .asking = asking);
    (void)mmgr_line_finish(&s_shown_line);
    return answer;
}

// New Project, Open Project and Save As. Each starts this program on its file
static void files_checked(void)
{
    static const char s_made[] =
        "skeleton skeleton\nx -256\ny -256\nsize 512 512\nfps 24\nbone root\nskin default\nend\n";
    EMBED_CALL(r2d_skeleton_size.put, R2dSkeletonSizeCfg, .at = R2D_SKELETON_SIZE_FPS, .value = 24u);
    cli_check(filed("new-project", "fresh", 0) == 1, "New Project makes a skeleton at a path with no end");
    file_read("fresh.skeleton");
    cli_check(EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_file, .other = s_made, .cap = CHECK_FILE_BYTES),
              "a new skeleton has a root bone and the frames a second of the setting");
    file_made("kept.skeleton", "skeleton kept\n", 14u);
    cli_check((filed("new-project", "kept.skeleton", 0) == 0) && text_has(s_shown, "is there already"),
              "a word of the door does not go over a file");
    file_read("kept.skeleton");
    cli_check(text_has(s_file, "skeleton kept\n"), "the file stays as it was");
    char whole[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_r2d.root, .relative = "kept.skeleton", .joined = whole);
    cli_check(filed("new-project", whole, 1) == 1,
              "the whole path of the picker goes over the file that a person chose");
    file_read("kept.skeleton");
    cli_check(text_has(s_file, "bone root\n"), "and the file is the new skeleton");
    cli_check((filed("open-project", "fresh.skeleton", 0) == 1) && (filed("open-project", whole, 1) == 1) &&
                  (filed("open-project", "none.skeleton", 0) == 0) && (filed("open-project", "late.json", 0) == 0),
              "Open Project takes a skeleton that is there, and no other file");
    cli_check(filed("save", "fresh.skeleton", 0) == REACH_NONE, "another command is not one of these");
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_r2d.root, .relative = "fresh.skeleton",
               .joined = s_r2d.path);
    char why_text[ERR_MSG_MAX_LEN];
    VerbaLinea why = mmgr_line_over(why_text, EMBED_SIZEOF(why_text));
    s_r2d.viewed = EMBED_CALL(r2d_text.opened, R2dTextCfg, .root = s_r2d.root, .path = "fresh.skeleton",
                              .key_out = s_r2d.view_key, .err_msg = &why);
    cli_check(
        s_r2d.viewed &&
            EMBED_CALL(r2d_text.replaced, R2dTextCfg, .key = s_r2d.view_key, .text = "; a line\n", .length = 9u) &&
            (filed("save-as", "other", 0) == 1),
        "Save As writes a text with a change to another file");
    file_read("other.skeleton");
    cli_check(text_has(s_file, "; a line\nskeleton skeleton\n"), "the new file has the change");
    file_read("fresh.skeleton");
    cli_check(EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_file, .other = s_made, .cap = CHECK_FILE_BYTES),
              "the old file stays as its last save left it");
    EMBED_CALL(r2d_text.closed, R2dTextCfg, .key = s_r2d.view_key);
    s_r2d.viewed = 0;
}

// the place of the `size` bytes at `part` in the archive `zip` of `length` bytes, and `length` where it has none
static unsigned long long zip_place(const unsigned char *zip, unsigned long long length, const char *part,
                                    embed_word size)
{
    unsigned long long at = 0ULL;
    while (((at + size) <= length) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = zip + at, .other = part, .bytes = size) != 0))
    {
        at += 1ULL;
    }
    return ((at + size) <= length) ? at : length;
}

// 1 where the archive has a record of the name `name`
static int zip_has(const unsigned char *zip, unsigned long long length, const char *name)
{
    static const char s_mark[4] = {'P', 'K', 1, 2};
    const embed_word named = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PATH_MAX_LEN);
    unsigned long long at = zip_place(zip, length, s_mark, EMBED_SIZEOF(s_mark));
    int found = 0;
    while (!found && ((at + 46u) < length))
    {
        const embed_word own = (embed_word)zip[at + 28u] | ((embed_word)zip[at + 29u] << 8u);
        found = (own == named) &&
                (EMBED_CALL(memor.cmp, MemoriaCfg, .src = zip + at + 46u, .other = name, .bytes = own) == 0);
        const unsigned long long next = at + 46u + own;
        at = (EMBED_CALL(memor.cmp, MemoriaCfg, .src = zip + next, .other = s_mark, .bytes = EMBED_SIZEOF(s_mark)) == 0)
                 ? next
                 : length;
    }
    return found;
}

// Package Project. The archive has the skeleton with its unsaved change, and the images and the sounds of its folders.
// Its top is the folder that holds all of them
static void packages_checked(void)
{
    static unsigned char s_zip[CHECK_FILE_BYTES];
    static const char s_near[] = "skeleton near\nimages ./images/\naudio ./sounds\nbone root\n";
    static const char s_up[] = "skeleton up\nimages ../art\nbone root\n";
    char path[PATH_MAX_LEN];
    unsigned long long size = 0ULL;
    static const char *const s_folders[7] = {
        "pack", "pack/near", "pack/near/images", "pack/near/images/arm", "pack/near/sounds", "pack/art", "pack/up"};
    for (unsigned int at = 0u; at < 7u; at += 1u)
    {
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_r2d.root, .relative = s_folders[at], .joined = path);
        cli_check(platform_folder_made(path), s_folders[at]);
    }
    page_made("pack/near/images/head.png", 0xffff0000u);
    page_made("pack/near/images/arm/hand.png", 0xff00ff00u);
    file_made("pack/near/images/notes.txt", "no", 2u);
    file_made("pack/near/sounds/step.wav", "RIFF", 4u);
    page_made("pack/art/leg.png", 0xff0000ffu);
    package_viewed("pack/near/near.skeleton", s_near);
    cli_check(EMBED_CALL(r2d_text.replaced, R2dTextCfg, .key = s_r2d.view_key, .text = "; a line\n", .length = 9u) &&
                  (filed("package-project", "pack/near", 0) == 1) && text_has(s_shown, "near.zip, files: 4\n"),
              "Package Project writes a ZIP file and says its files");
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_r2d.root, .relative = "pack/near.zip", .joined = path);
    cli_check(platform_file_read(path, s_zip, EMBED_SIZEOF(s_zip), &size) && zip_has(s_zip, size, "near.skeleton") &&
                  zip_has(s_zip, size, "images/head.png") && zip_has(s_zip, size, "images/arm/hand.png") &&
                  zip_has(s_zip, size, "sounds/step.wav") && !zip_has(s_zip, size, "images/notes.txt"),
              "the package has the skeleton, its images and its sounds, each at its path");
    cli_check((filed("package-project", "pack/near.zip", 0) == 0) && text_has(s_shown, "is there already"),
              "a word of the door does not go over a package");
    cli_check(filed("package-project", path, 1) == 1, "the picker goes over the file that a person chose");
    file_read("pack/near/near.skeleton");
    cli_check(EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_file, .other = s_near, .cap = CHECK_FILE_BYTES),
              "the file of the skeleton stays as its last save left it");
    EMBED_CALL(r2d_text.closed, R2dTextCfg, .key = s_r2d.view_key);
    package_viewed("pack/up/up.skeleton", s_up);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_r2d.root, .relative = "pack/up.zip", .joined = path);
    cli_check((filed("package-project", "pack/up.zip", 0) == 1) &&
                  platform_file_read(path, s_zip, EMBED_SIZEOF(s_zip), &size) &&
                  zip_has(s_zip, size, "up/up.skeleton") && zip_has(s_zip, size, "art/leg.png"),
              "images beside the folder of the skeleton move the top of the package up");
    EMBED_CALL(r2d_text.closed, R2dTextCfg, .key = s_r2d.view_key);
    package_viewed("pack/up/drive.skeleton", "skeleton drive\nimages C:/art/\nbone root\n");
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_r2d.root, .relative = "pack/drive.zip", .joined = path);
    cli_check((filed("package-project", "pack/drive.zip", 0) == 0) && text_has(s_shown, "from the root of a drive") &&
                  !platform_file_size(path, &size),
              "images at a path from the root of a drive are a refusal, which writes no file");
    EMBED_CALL(r2d_text.closed, R2dTextCfg, .key = s_r2d.view_key);
    package_viewed("pack/up/none.skeleton", "skeleton none\nimages ./gone/\nbone root\n");
    cli_check((filed("package-project", "pack/none.zip", 0) == 1) && text_has(s_shown, "none.zip, files: 1\n"),
              "a skeleton whose folder of images is not there goes alone");
    EMBED_CALL(r2d_text.closed, R2dTextCfg, .key = s_r2d.view_key);
    s_r2d.viewed = 0;
    s_r2d.game = 1;
    cli_check(filed("package-project", "pack/game.zip", 0) == 0, "a game has no package");
    s_r2d.game = 0;
}

int program_main(int word_count, char **words)
{
    (void)words;
    if (word_count > 1)
    {
        // the import started this program on the skeleton
        return 0;
    }
    (void)pool_made(POOL_BYTES);
    cli_check_folder("import_tree", s_r2d.root);
    file_made("late.json", s_late, EMBED_SIZEOF(s_late) - 1u);
    cli_check(imported("late.json") == 1, "a JSON of a version after 4.3 imports");
    file_read("late.skeleton");
    cli_check(text_has(s_file, "bone root.arm\n"), "the skeleton of the JSON is beside it");
    cli_check(text_has(s_shown, "late.json:1: note: the version is not one that the import knows, and it reads as 4.3: "
                                "5.0.00-beta\n"),
              "a version that the import does not know gives a note with its file and its line");
    cli_check(text_has(s_shown, "late.json:2: note: a member that the import does not know: mood\n"
                                "late.json:2: note: a member that the import does not know: glow\n") &&
                  !text_has(s_shown, "refused"),
              "a member that the import does not know gives one note, in the order of the file");
    const R2dConsoleRow *row = EMBED_NULL;
    cli_check(text_has(s_shown, "late.json: note: no atlas is beside the export\n"),
              "an export with no atlas beside it gives a note");
    cli_check((EMBED_CALL(r2d_console.rows, R2dConsoleCfg, .at = 0u) == 5u) &&
                  EMBED_CALL(r2d_console.row, R2dConsoleCfg, .at = 0u, .row_out = &row) &&
                  (row->type == R2D_CONSOLE_LOG) && text_has(row->text, "late.json:1: note: "),
              "each note is a log of the Console, and so is the name of the skeleton");
    file_made("both.skel", s_head, EMBED_SIZEOF(s_head));
    file_made("both.json", s_late, EMBED_SIZEOF(s_late) - 1u);
    cli_check(imported("both.skel") == 1,
              "a binary of a version after 4.3 that does not read takes the JSON beside it");
    file_read("both.skeleton");
    cli_check(text_has(s_file, "skeleton both\n") && text_has(s_file, "bone root.arm\n") &&
                  text_has(s_shown, "both.skel: note: ") && text_has(s_shown, "both.json:2: note: "),
              "the skeleton is that of the JSON, and a note names both files");
    file_made("one.skel", s_head, EMBED_SIZEOF(s_head));
    cli_check((imported("one.skel") == 0) && text_has(s_shown, "refused one.skel: "),
              "a binary that does not read with no JSON beside it is a refusal");
    file_read("one.skeleton");
    cli_check(s_file[0] == '\0', "a refusal writes no skeleton");
    file_made("odd.skel", s_head, EMBED_SIZEOF(s_head));
    file_made("odd.json", s_odd, EMBED_SIZEOF(s_odd) - 1u);
    cli_check((imported("odd.skel") == 0) && text_has(s_shown, "refused odd.json:2: "),
              "a JSON beside a binary that does not read either is a refusal at its own line");
    file_made("early.json", s_early, EMBED_SIZEOF(s_early) - 1u);
    cli_check(imported("early.json") == 1, "a JSON of version 3.7 imports");
    file_read("early.skeleton");
    cli_check(text_has(s_file, "skeleton early\nsize 4 4\n") && text_has(s_file, "\nx -10\ny -100\nsize 40 100\n"),
              "the box of the setup pose gives the place and the size of a head with no place");
    atlases_checked();
    files_checked();
    packages_checked();
    psds_checked();
    return cli_on_check();
}
