// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// media_files_test.c: the check of the files of the Images node and of the Audio node. The folder of the check has
// images and sounds in it and in a folder of its own, and a file of another kind.
//
// Each list has the files of its kind in the order of their names, and stops at its most. The files that a skeleton
// uses have their bits, those of a sequence among them. A path from the root of a drive takes no folder before it. The
// groups of an SVG file are the files of the node. The tree has a row for each file. The path of a node goes into the
// head of the text, and an event of an audio file takes its name and its path
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/art.h"
#include "../../../../../../includes/reddo/reddo2d/edit.h"
#include "../../../../../../includes/reddo/reddo2d/tree.h"
#include "../../../ui/cli/cli_check.h"

#include "memoria_operor/memoria_operor.h"

// the cell of the tables of the check, at the alignment of a double, and the rows of a tree of the check
#define CHECK_CELL_DOUBLES (1u << 16u)
#define CHECK_ROWS 64u

static char s_root[PATH_MAX_LEN];
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;

static const char s_text[] =
    "skeleton t\nimages art\naudio sounds\nbone root\nslot root.a attachment head\nskin default\n"
    "attachment root.a.head region width 4 height 4\nattachment root.a.fist region path gun/fist width 4 height 4\n"
    "attachment root.a.spark region path spark- width 4 height 4 count 2 start 1 digits 2\nend\n"
    "event step audio step\nevent far audio gun/reload.ogg\nevent plain int 3\n";
static const char s_svg[] = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"8\" height=\"8\"><g id=\"leg\"><rect "
                            "width=\"4\" height=\"4\"/></g><g id=\"arm\"><rect width=\"2\" height=\"2\"/></g></svg>";

// the file `relative` of the folder of the check written with the `bytes` bytes at `text`
static void file_put(const char *relative, const char *text, unsigned long long bytes)
{
    char path[PATH_MAX_LEN];
    VerbaLinea line = mmgr_line_over(path, EMBED_SIZEOF(path));
    mmgr_line_put(&line, s_root);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, relative);
    cli_check((mmgr_line_finish(&line) != 0u) && platform_file_written(path, text, bytes),
              "a file of the check writes");
}

// the folder `relative` of the folder of the check made
static void folder_put(const char *relative)
{
    char path[PATH_MAX_LEN];
    VerbaLinea line = mmgr_line_over(path, EMBED_SIZEOF(path));
    mmgr_line_put(&line, s_root);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, relative);
    cli_check((mmgr_line_finish(&line) != 0u) && platform_folders_made(path, 0755u), "a folder of the check comes");
}

// the text of the check read into the skeleton of the check: 1 where it reads whole
static int skeleton_read(void)
{
    Reddo2dSkeletonCounts counts;
    const unsigned int length = (unsigned int)(EMBED_SIZEOF(s_text) - 1u);
    unsigned int line = 0u;
    if ((EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = s_text, .length = length,
                    .counts_out = &counts) != REDDO2D_READ) ||
        (EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts) > EMBED_SIZEOF(s_cell)))
    {
        return 0;
    }
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = s_cell, .skeleton = &s_skeleton);
    return EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = s_text, .length = length,
                      .skeleton = &s_skeleton, .owner = g_view_owner, .line_out = &line) == REDDO2D_READ;
}

// 1 where the files are the `count` names at `names`
static int files_are(const Reddo2dMediaFiles *files, const char *const *names, unsigned int count)
{
    int same = files->count == count;
    for (unsigned int at = 0u; same && (at < count); at += 1u)
    {
        same = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = files->names[at], .other = names[at],
                          .cap = REDDO2D_CHAIN_BYTES);
    }
    return same;
}

static void images_checked(Reddo2dMediaFiles *files)
{
    static const char *const s_names[] = {"gun/fist.png", "head.PNG", "spark-01.png", "spark-02.png", "spark-03.png"};
    cli_check((EMBED_CALL(reddo2d_media_files.read, Reddo2dMediaFilesCfg, .kind = REDDO2D_MEDIA_IMAGES,
                          .folder = s_root, .path = "./art/", .most = REDDO2D_MEDIA_LIMIT, .files = files,
                          .owner = g_view_owner) == REDDO2D_READ) &&
                  files_are(files, s_names, 5u) && (files->more == 0u),
              "Images lists the PNG files of the folder and of its folders, in the order of their names");
    unsigned long long used = ~0ULL;
    cli_check((EMBED_CALL(reddo2d_art.used, Reddo2dArtCfg, .skeleton_read = &s_skeleton,
                          .names_read = (const char (*)[REDDO2D_CHAIN_BYTES])files->names, .count = files->count,
                          .used_out = &used, .owner = g_view_owner) == REDDO2D_READ) &&
                  (used == 0xfULL),
              "an image has its bit where an attachment draws it, and a sequence draws each of its images");
    unsigned long long missing[REDDO2D_ART_WORDS] = {~0ULL};
    (void)EMBED_CALL(reddo2d_art.used, Reddo2dArtCfg, .skeleton_read = &s_skeleton,
                     .names_read = (const char (*)[REDDO2D_CHAIN_BYTES])files->names, .count = files->count,
                     .used_out = &used, .missing_out = missing, .owner = g_view_owner);
    cli_check(missing[0] == 0ULL, "with each image in the folder, no attachment is without its image");
    (void)EMBED_CALL(reddo2d_art.used, Reddo2dArtCfg, .skeleton_read = &s_skeleton,
                     .names_read = (const char (*)[REDDO2D_CHAIN_BYTES])files->names, .count = 2u, .used_out = &used,
                     .missing_out = missing, .owner = g_view_owner);
    unsigned long long spark = 0ULL;
    for (unsigned int at = 0u; at < s_skeleton.count.attachments; at += 1u)
    {
        const int own = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_skeleton.attachments[at].name, .other = "spark",
                                   .cap = REDDO2D_CHAIN_BYTES);
        spark |= (own ? 1ULL : 0ULL) << (at % 64u);
    }
    cli_check((missing[0] == spark) && (used == 0x3ULL),
              "an attachment has its bit where the files do not have its image");
    Reddo2dMediaFiles few;
    cli_check(
        (EMBED_CALL(reddo2d_media_files.read, Reddo2dMediaFilesCfg, .kind = REDDO2D_MEDIA_IMAGES, .folder = s_root,
                    .path = "art", .most = 2u, .files = &few, .owner = g_view_owner) == REDDO2D_READ) &&
            (few.count == 2u) && (few.more == 1u),
        "a list stops at its most, and says that the folder has more files");
    EMBED_CALL(reddo2d_media_files.ended, Reddo2dMediaFilesCfg, .files = &few, .owner = g_view_owner);
}

static void groups_checked(void)
{
    static const char *const s_names[] = {"arm", "leg"};
    Reddo2dMediaFiles files;
    cli_check((EMBED_CALL(reddo2d_media_files.read, Reddo2dMediaFilesCfg, .kind = REDDO2D_MEDIA_IMAGES,
                          .folder = s_root, .path = "art.svg", .most = REDDO2D_MEDIA_LIMIT, .files = &files,
                          .owner = g_view_owner) == REDDO2D_READ) &&
                  files_are(&files, s_names, 2u),
              "the groups of an SVG file are the files of Images");
    EMBED_CALL(reddo2d_media_files.ended, Reddo2dMediaFilesCfg, .files = &files, .owner = g_view_owner);
}

static void audio_checked(Reddo2dMediaFiles *files)
{
    static const char *const s_names[] = {"gun/reload.mp3", "gun/reload.ogg", "idle.wav", "step.wav"};
    char path[PATH_MAX_LEN];
    VerbaLinea line = mmgr_line_over(path, EMBED_SIZEOF(path));
    mmgr_line_put(&line, s_root);
    mmgr_line_put(&line, "/sounds");
    (void)mmgr_line_finish(&line);
    const int absolute = EMBED_CALL(reddo2d_art.rooted, Reddo2dArtCfg, .images = path);
    cli_check((EMBED_CALL(reddo2d_media_files.read, Reddo2dMediaFilesCfg, .kind = REDDO2D_MEDIA_AUDIO,
                          .folder = absolute ? "elsewhere" : s_root, .path = absolute ? path : "sounds",
                          .most = REDDO2D_MEDIA_LIMIT, .files = files, .owner = g_view_owner) == REDDO2D_READ) &&
                  files_are(files, s_names, 4u),
              "Audio lists the WAV, MP3 and OGG files of its folder");
    unsigned long long used = ~0ULL;
    EMBED_CALL(reddo2d_media_files.sounded, Reddo2dMediaFilesCfg, .files_read = files, .skeleton_read = &s_skeleton,
               .used_out = &used);
    cli_check(used == 0xaULL, "a sound has its bit where an event plays it, with the end of its name or with none");
    unsigned long long missing[REDDO2D_MEDIA_EVENT_WORDS] = {~0ULL};
    const Reddo2dMediaFiles first = {.names = files->names, .count = 2u};
    EMBED_CALL(reddo2d_media_files.sounded, Reddo2dMediaFilesCfg, .files_read = files, .skeleton_read = &s_skeleton,
               .used_out = &used, .missing_out = missing);
    cli_check(missing[0] == 0ULL, "with each sound in the folder, no event is without its sound");
    EMBED_CALL(reddo2d_media_files.sounded, Reddo2dMediaFilesCfg, .files_read = &first, .skeleton_read = &s_skeleton,
               .used_out = &used, .missing_out = missing);
    cli_check(missing[0] == 1ULL, "an event has its bit where the files do not have its sound");
    cli_check((EMBED_CALL(reddo2d_media_files.found, Reddo2dMediaFilesCfg, .kind = REDDO2D_MEDIA_AUDIO,
                          .files_read = files, .name = "gun/reload", .length = 10u) == 0u) &&
                  (EMBED_CALL(reddo2d_media_files.found, Reddo2dMediaFilesCfg, .kind = REDDO2D_MEDIA_AUDIO,
                              .files_read = files, .name = "gone", .length = 4u) == REDDO2D_NONE),
              "a name with no end finds the first of its files in the order of Spine, and a name of none finds none");
}

static void refusals_checked(void)
{
    Reddo2dMediaFiles files;
    cli_check(
        (EMBED_CALL(reddo2d_media_files.read, Reddo2dMediaFilesCfg, .kind = REDDO2D_MEDIA_AUDIO, .folder = s_root,
                    .path = "", .most = REDDO2D_MEDIA_LIMIT, .files = &files, .owner = g_view_owner) == REDDO2D_READ) &&
            (files.count == 0u),
        "a node with no path has no files");
    cli_check((EMBED_CALL(reddo2d_media_files.read, Reddo2dMediaFilesCfg, .kind = REDDO2D_MEDIA_AUDIO, .folder = s_root,
                          .path = "gone", .most = REDDO2D_MEDIA_LIMIT, .files = &files,
                          .owner = g_view_owner) == REDDO2D_NAME_UNKNOWN) &&
                  (files.count == 0u),
              "a folder that is not there is a refusal with no files");
}

static void rows_checked(const Reddo2dMediaFiles *images, const Reddo2dMediaFiles *audio)
{
    Reddo2dTreeRow rows[CHECK_ROWS];
    const Reddo2dTreeCfg tree = {.skeleton_read = &s_skeleton,
                                 .rows_out = rows,
                                 .room = CHECK_ROWS,
                                 .deepest = 8u,
                                 .images_read = images,
                                 .audio_read = audio};
    const unsigned int count = reddo2d_tree.rows(&tree);
    const unsigned int last = images->count + audio->count + 2u;
    cli_check((reddo2d_tree.counted(&tree) >= count) && (count > last), "the room of the tree holds the files");
    Reddo2dTreeCfg named = tree;
    named.row = &rows[count - 1u];
    cli_check((rows[count - last].kind == REDDO2D_TREE_GROUP) && (rows[count - last].place == REDDO2D_TREE_IMAGES) &&
                  (rows[count - last + 1u].kind == REDDO2D_TREE_IMAGE) &&
                  (rows[count - 1u].kind == REDDO2D_TREE_SOUND) && (rows[count - 1u].depth == 1u) &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = reddo2d_tree.name(&named), .other = "step.wav",
                             .cap = REDDO2D_CHAIN_BYTES),
              "Images and Audio come last in the tree, each with its files under it");
}

// 1 where the name `value` of the statement `word` in `text` gives `want` in the place of the lines from `from` up to
// `to`, or no change where `want` is EMBED_NULL
static int head_is(const char *text, const char *word, const char *value, const char *want, unsigned int from,
                   unsigned int to)
{
    char put[256] = {0};
    VerbaLinea out = mmgr_line_over(put, EMBED_SIZEOF(put) - 1u);
    unsigned int lines[2] = {0u, 0u};
    // each text of the check is under 256 bytes
    const unsigned int length = (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 256u);
    const int made = EMBED_CALL(reddo2d_edit_head.put, Reddo2dEditCfg, .text = text, .length = length, .key_word = word,
                                .value_word = value, .out = &out, .lines_out = lines);
    return (want == EMBED_NULL)
               ? !made
               : (made && (lines[0] == from) && (lines[1] == to) &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = put, .other = want, .cap = EMBED_SIZEOF(put)));
}

static void edits_checked(void)
{
    static const char s_plain[] = "; a note\nskeleton t\nbone root\n";
    static const char s_given[] = "skeleton t\naudio sounds\nbone root\n";
    cli_check(head_is(s_plain, "images", "my art", "skeleton t\nimages \"my art\"\n", 2u, 3u),
              "a new path goes after the statement `skeleton`, and a blank gives it quotes");
    cli_check(head_is(s_given, "audio", "D:/sounds", "audio D:/sounds\n", 2u, 3u),
              "a path takes the place of the old one");
    cli_check(head_is(s_given, "audio", "", "", 2u, 3u), "an empty path takes the statement out");
    cli_check(head_is(s_given, "audio", "sounds", EMBED_NULL, 0u, 0u) &&
                  head_is(s_given, "images", "", EMBED_NULL, 0u, 0u),
              "the same path changes nothing, and so does an empty path with no statement");
    char put[128] = {0};
    VerbaLinea out = mmgr_line_over(put, EMBED_SIZEOF(put) - 1u);
    unsigned int before = 0u;
    cli_check(EMBED_CALL(reddo2d_edit_event.made, Reddo2dEditCfg, .skeleton_read = &s_skeleton,
                         .value_word = "gun/reload.mp3", .out = &out, .lines_out = &before) &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = put, .other = "event gun/reload audio gun/reload.mp3\n",
                             .cap = EMBED_SIZEOF(put)),
              "an event of an audio file has the name of the file and its path");
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    (void)pool_made(POOL_BYTES);
    cli_check_folder("media_files", s_root);
    static const char *const s_files[] = {"art/head.PNG",          "art/spark-01.png",     "art/spark-02.png",
                                          "art/spark-03.png",      "art/gun/fist.png",     "art/notes.txt",
                                          "sounds/step.wav",       "sounds/idle.wav",      "sounds/gun/reload.mp3",
                                          "sounds/gun/reload.ogg", "sounds/gun/reload.txt"};
    folder_put("art/gun");
    folder_put("sounds/gun");
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_files) / EMBED_SIZEOF(s_files[0])); at += 1u)
    {
        file_put(s_files[at], "x", 1ULL);
    }
    file_put("art.svg", s_svg, EMBED_SIZEOF(s_svg) - 1u);
    cli_check(skeleton_read(), "the skeleton of the check reads whole");
    const unsigned long long held = mmgr_owner_in_use(g_view_owner);
    Reddo2dMediaFiles images;
    Reddo2dMediaFiles audio;
    images_checked(&images);
    groups_checked();
    audio_checked(&audio);
    refusals_checked();
    rows_checked(&images, &audio);
    edits_checked();
    EMBED_CALL(reddo2d_media_files.ended, Reddo2dMediaFilesCfg, .files = &audio, .owner = g_view_owner);
    EMBED_CALL(reddo2d_media_files.ended, Reddo2dMediaFilesCfg, .files = &images, .owner = g_view_owner);
    cli_check(mmgr_owner_in_use(g_view_owner) == held, "each list gives its cell back");
    return cli_on_check();
}
