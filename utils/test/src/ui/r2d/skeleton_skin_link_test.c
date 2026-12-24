// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_skin_link_test.c: the check of the statements that Add to Skin and Remove write, with no editor
#include "../../../../../includes/platform/platform.h"
#include "../../../../../includes/reddo/reddo2d/tree.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_run.h"
#include "../../../../../ui/r2d/skeleton/skeleton_skin_link.h"
#include "../cli/cli_check.h"

#include "cellularum_laboro/cellularum_laboro.h"

void r2d_said(const R2dCfg *args)
{
    cli_check(0, args->text);
}

int r2d_refused(const R2dCfg *args)
{
    cli_check(0, args->text);
    return 1;
}

static const char s_text[] = "skeleton o\nfps 10\nbone root\nbone root.cape skin true\nbone root.arm\n"
                             "skin default\nend\nskin red bones root.cape\nend\nskin blue bones root.cape\nend\n";

// the cell of the statements of a press
static char s_cell[4u * R2D_SKELETON_SKIN_LINK_BYTES];

// the statements of the press `read` made, with their count as the answer
static unsigned int pressed(R2dSkeletonSkinLink *read)
{
    read->text = s_text;
    read->length = (unsigned int)(sizeof(s_text) - 1u);
    read->cell = s_cell;
    read->room = r2d_skeleton_skin_link_room(read);
    const int made = (read->room <= 4u) &&
                     EMBED_CALL(r2d_skeleton_run.read, R2dSkeletonRunCfg, .text = s_text, .length = sizeof(s_text) - 1u,
                                .use = r2d_skeleton_skin_link_made, .context = read, .owner = g_view_owner);
    return made ? read->count : 0u;
}

// 1 where the statement `at` of the press goes to the line `line` from 0 with the text `said`
static int writes(const R2dSkeletonSkinLink *read, unsigned int at, unsigned long long line, const char *said)
{
    const R2dSkeletonSkinLinkLine *const one = &read->lines[at];
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = said, .cap = R2D_SKELETON_SKIN_LINK_BYTES);
    return (one->line == line) && (one->length == length) &&
           EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = one->put, .cap = one->length, .other = said,
                      .other_len = length);
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(1u << 26u);
    R2dSkeletonSkinLink read = {.kind = REDDO2D_TREE_BONE, .place = 2u, .skin = 1u, .adds = 1};
    cli_check((pressed(&read) == 2u) && writes(&read, 0u, 7ULL, "skin red bones root.cape root.arm") &&
                  writes(&read, 1u, 4ULL, "bone root.arm skin true"),
              "an add writes the active skin and the key of the bone");
    read = (R2dSkeletonSkinLink){.kind = REDDO2D_TREE_BONE, .place = 1u, .skin = 1u, .adds = 1};
    cli_check(pressed(&read) == 0u, "a skin that names the bone already takes no add");
    read = (R2dSkeletonSkinLink){.kind = REDDO2D_TREE_BONE, .place = 1u, .skin = REDDO2D_NONE, .removes = 2ULL};
    cli_check((pressed(&read) == 1u) && writes(&read, 0u, 7ULL, "skin red"),
              "a removal from one skin leaves the key, as another skin names the bone");
    read = (R2dSkeletonSkinLink){.kind = REDDO2D_TREE_BONE, .place = 1u, .skin = REDDO2D_NONE, .removes = 6ULL};
    cli_check((pressed(&read) == 3u) && writes(&read, 1u, 9ULL, "skin blue") &&
                  writes(&read, 2u, 3ULL, "bone root.cape"),
              "a removal from the last skin takes the key too");
    read = (R2dSkeletonSkinLink){.kind = REDDO2D_TREE_BONE, .place = 9u, .skin = 1u, .adds = 1};
    cli_check(pressed(&read) == 0u, "a lost bone takes no press");
    return cli_on_check();
}
