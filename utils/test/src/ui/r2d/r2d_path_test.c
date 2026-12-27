// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_path_test.c: the check of the paths of an export, from the folder of the skeleton and whole again
#include "../../../../../includes/reddo/reddo2d/export_settings.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../cli/cli_check.h"

// the paths say nothing, and the check has no Console
void r2d_said(const R2dCfg *args)
{
    (void)args;
}

int r2d_refused(const R2dCfg *args)
{
    (void)args;
    return 1;
}

// 1 where the path `path` from the folder `folder` is `related`, and that path is `whole` again
static int path_goes(const char *path, const char *folder, const char *related, const char *whole)
{
    char made[REDDO2D_ART_PATH];
    char again[REDDO2D_ART_PATH];
    EMBED_CALL(r2d_path_related, R2dPathCfg, .path = path, .folder = folder, .name_out = made);
    const int fits = EMBED_CALL(r2d_path_whole, R2dPathCfg, .path = made, .folder = folder, .name_out = again);
    return fits && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = made, .other = related, .cap = EMBED_SIZEOF(made)) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = again, .other = whole, .cap = EMBED_SIZEOF(again));
}

// 1 where the record of an import into a skeleton in `folder` with the images `path` stands in `beside`, and its paths
// begin with `images`
static int path_recorded(const char *path, const char *folder, const char *beside, const char *images)
{
    char made[REDDO2D_ART_PATH];
    char begins[REDDO2D_CHAIN_BYTES];
    return EMBED_CALL(r2d_path_recorded, R2dPathCfg, .path = path, .folder = folder, .name_out = made,
                      .images_out = begins) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = made, .other = beside, .cap = EMBED_SIZEOF(made)) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = begins, .other = images, .cap = EMBED_SIZEOF(begins));
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    cli_check(path_recorded("", "D:/game/hero", "D:/game/hero", "./images/") &&
                  path_recorded("./art", "D:/game/hero", "D:/game/hero", "./art/") &&
                  path_recorded("art/", "D:/game/hero", "D:/game/hero", "art/"),
              "the record of an import stands beside the skeleton");
    cli_check(path_recorded("../art", "D:/game/hero", "D:/game/hero/../art", "") &&
                  path_recorded("D:/art", "D:/game/hero", "D:/art", ""),
              "with images outside of that folder, the record stands with them");
    cli_check(path_goes("D:/game/hero/export", "D:/game/hero", "export", "D:/game/hero/export"),
              "a path under the folder has no folder before it");
    cli_check(path_goes("D:/game/out/a/", "D:/game/hero/spine", "../../out/a/", "D:/game/hero/spine/../../out/a/"),
              "a path beside the folder goes up to the folder that both have");
    cli_check(path_goes("d:/Game/hero/export", "D:/game/hero", "export", "D:/game/hero/export"),
              "the paths of Windows have no case");
    cli_check(path_goes("/home/Game/a", "/home/game", "../Game/a", "/home/game/../Game/a"),
              "the paths of another system have a case");
    cli_check(path_goes("E:/out", "D:/game", "E:/out", "E:/out") && path_goes("D:/out", "D:/game", "D:/out", "D:/out"),
              "a path of another drive, and one with no folder in common, stays whole");
    cli_check(path_goes("D:/game/hero-2/a", "D:/game/hero", "../hero-2/a", "D:/game/hero/../hero-2/a"),
              "a folder whose name begins with the other name is another folder");
    cli_check(path_goes("D:/game/hero/", "D:/game/hero", "./", "D:/game/hero/./"), "the folder itself is a dot");
    cli_check(path_goes("export", "D:/game", "export", "D:/game/export"), "a path with no root stays as it is");
    return cli_on_check();
}
