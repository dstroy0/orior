// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_pack.c: the word `pack` of r2d, which packs a folder of images as the command line of Spine does (export.h). The
// word is `r2d pack <images> <folder> <name|settings> [<name>] [--project <skeleton>]`.
//
// The third argument is the path of a settings file where a file is at that path. The atlas then has the name `<name>`,
// or that of the settings file. Else the argument is the name of the atlas, and the packer has the settings that Spine
// starts from. A `pack.json` in a folder of images changes the settings for that folder.
// Each `--project` gives a skeleton, and the images that its meshes show keep the boxes of those meshes.
//
// The word `unpack` is `r2d unpack <atlas> <folder> [<pages>] [--unpremultiply]`. It writes each image of the atlas
// into the folder (atlas_unpack.h). The pages are in the folder `<pages>`, or beside the atlas. The work of the two
// words is that of the two panes of r2d (skeleton_packer.h).
//
// The two words open no window. A refusal goes to the standard error with the path of its file, the line and the reason
#include "../../includes/command_line/command_line_base_calls.h"
#include "../../includes/reddo/reddo2d/answer.h"
#include "../../includes/reddo/reddo2d/export_settings.h"
#include "r2d.h"
#include "skeleton/skeleton_packer.h"

// the owner of the cells of the pack, the owner of r2d
#define R2D_PACK_OWNER g_r2d_owner
// the arguments of an unpack at most, the two words of the program among them
#define R2D_UNPACK_ARGUMENTS 5u
// the skeletons of a pack at most
#define R2D_PACK_PROJECTS 64u
// the arguments before the first option, the two words of the program among them
#define R2D_PACK_ARGUMENTS 6u

// the words of a pack: the images, the folder, the name or the settings, and the name, NULL for each that is not there.
// Then come the skeletons and their count
typedef struct
{
    const char *words[R2D_PACK_ARGUMENTS];
    const char *projects[R2D_PACK_PROJECTS];
    unsigned int projects_count;
} R2dPackWords;

// the arguments of the word put into `words`. 1, or 0 where they are not those of a pack
static int pack_words_read(const R2dWordsCfg *args, R2dPackWords *words)
{
    unsigned int count = 0u;
    for (int at = 0; at < args->count; at += 1)
    {
        const char *const word = args->words[at];
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word, .other = "--project", .cap = sizeof("--project")))
        {
            at += 1;
            if ((at >= args->count) || (words->projects_count >= R2D_PACK_PROJECTS))
            {
                return 0;
            }
            words->projects[words->projects_count] = args->words[at];
            words->projects_count += 1u;
        }
        else if (count < R2D_PACK_ARGUMENTS)
        {
            words->words[count] = word;
            count += 1u;
        }
        else
        {
            return 0;
        }
    }
    return count >= (R2D_PACK_ARGUMENTS - 1u);
}

// the refusal `answer` at the line `line` of the file at `path` said. The answer is 1
static int pack_refused(const char *path, unsigned int answer, unsigned int line)
{
    char said[PATH_MAX_LEN + ERR_MSG_MAX_LEN];
    VerbaLinea refusal = mmgr_line_over(said, sizeof(said));
    mmgr_line_put(&refusal, path);
    if (line != 0u)
    {
        mmgr_line_ch(&refusal, ':');
        mmgr_line_decimal(&refusal, line, 1u);
    }
    mmgr_line_put(&refusal, ": ");
    mmgr_line_put(&refusal, EMBED_CALL(reddo2d_answer.reason, Reddo2dAnswerCfg, .answer = answer));
    mmgr_line_ch(&refusal, '\n');
    (void)mmgr_line_finish(&refusal);
    EMBED_CALL(r2d_said, R2dCfg, .text = said);
    return 1;
}

int r2d_unpacked(const R2dWordsCfg *args)
{
    static const char s_option[] = "--unpremultiply";
    const char *words[R2D_UNPACK_ARGUMENTS] = {NULL};
    unsigned int count = 0u;
    unsigned int straight = 0u;
    int right = 1;
    for (int at = 0; at < args->count; at += 1)
    {
        const char *const word = args->words[at];
        const int option =
            EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word, .other = s_option, .cap = sizeof(s_option)) != 0;
        straight |= option ? 1u : 0u;
        right = right && (option || (count < R2D_UNPACK_ARGUMENTS));
        if (!option && right)
        {
            words[count] = word;
            count += 1u;
        }
    }
    if (!right || (count < (R2D_UNPACK_ARGUMENTS - 1u)))
    {
        EMBED_CALL(r2d_said, R2dCfg, .text = command_line_message("r2d.unpack-usage"));
        EMBED_CALL(r2d_said, R2dCfg, .text = "\n");
        return 2;
    }
    char refused[REDDO2D_ART_PATH] = {0};
    unsigned int line = 0u;
    const unsigned int answer = EMBED_CALL(r2d_skeleton_packer.unpacked, R2dSkeletonPackerCfg, .path = words[2],
                                           .out = words[3], .pages = words[4], .straight = straight,
                                           .refused_out = refused, .line_out = &line, .owner = R2D_PACK_OWNER);
    return (answer == REDDO2D_READ) ? 0 : pack_refused(refused, answer, line);
}

int r2d_packed(const R2dWordsCfg *args)
{
    // a run of r2d packs one folder
    static R2dPackWords s_words;
    static Reddo2dExportSettings s_settings;
    static Reddo2dSheet s_sheet;
    if (!pack_words_read(args, &s_words))
    {
        EMBED_CALL(r2d_said, R2dCfg, .text = command_line_message("r2d.pack-usage"));
        EMBED_CALL(r2d_said, R2dCfg, .text = "\n");
        return 2;
    }
    const char *const images = s_words.words[2];
    const char *const out = s_words.words[3];
    const char *const given = s_words.words[4];
    char name[REDDO2D_CHAIN_BYTES] = {0};
    unsigned int line = 0u;
    unsigned long long size = 0ULL;
    EMBED_CALL(reddo2d_export_settings.begun, Reddo2dExportSettingsCfg, .settings = &s_settings);
    const int filed = !platform_folder_is(given) && platform_file_size(given, &size);
    if (filed)
    {
        const unsigned int answer =
            EMBED_CALL(r2d_skeleton_packer.loaded, R2dSkeletonPackerCfg, .path = given, .packer = &s_settings.packer,
                       .owner = R2D_PACK_OWNER, .line_out = &line);
        if (answer != REDDO2D_READ)
        {
            return pack_refused(given, answer, line);
        }
    }
    if (filed && !EMBED_CALL(r2d_path_stemmed, R2dPathCfg, .path = given, .name_out = name))
    {
        return pack_refused(given, REDDO2D_TEXT_LONG, 0u);
    }
    const char *const named = (s_words.words[5] != NULL) ? s_words.words[5] : (filed ? name : given);
    char refused[REDDO2D_ART_PATH] = {0};
    const unsigned int answer = EMBED_CALL(
        r2d_skeleton_packer.packed, R2dSkeletonPackerCfg, .path = images, .out = out, .name = named,
        .packer_read = &s_settings.packer, .projects_read = s_words.projects, .projects = s_words.projects_count,
        .refused_out = refused, .sheet = &s_sheet, .owner = R2D_PACK_OWNER, .line_out = &line);
    return (answer == REDDO2D_READ) ? 0 : pack_refused(refused, answer, line);
}
