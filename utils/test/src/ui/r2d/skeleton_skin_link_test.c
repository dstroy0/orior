// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_skin_link_test.c: the check of the statements that Add to Skin and Remove write, with no editor
#include "../../../../../includes/platform/platform.h"
#include "../../../../../includes/reddo/reddo2d/tree.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_run.h"
#include "../../../../../ui/r2d/skeleton/skeleton_skin_link.h"
#include "../cli/cli_check.h"
#include "skeleton_lines_check.h"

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

// the text after the last press
static char s_put[1024];

// The press `read` made and put into the text of the check, with the count of its statements as the answer. The cursor
// goes to the line `line`
static unsigned int pressed(R2dSkeletonSkinLink *read, unsigned int line)
{
    read->run = (R2dSkeletonRun){.key = s_text, .lines = text_lines, .owner = g_view_owner};
    const int made =
        EMBED_CALL(r2d_skeleton_run.read, R2dSkeletonRunCfg, .text = s_text, .length = EMBED_SIZEOF(s_text) - 1u,
                   .use = r2d_skeleton_skin_link_made, .context = read, .owner = g_view_owner);
    VerbaLinea out = mmgr_line_over(s_put, EMBED_SIZEOF(s_put));
    const unsigned int count = (made && (read->run.line == line)) ? (unsigned int)read->run.pieces.count : 0u;
    if (count != 0u)
    {
        lines_pieces_put(&read->run, s_text, &out);
    }
    (void)mmgr_line_finish(&out);
    if (read->run.pieces.element != 0ULL)
    {
        EMBED_CALL(r2d_skeleton_run.ended, R2dSkeletonRunCfg, .run = &read->run);
    }
    if (read->run.cell != EMBED_NULL)
    {
        g_platform_guard->buf_release(read->run.cell, g_view_owner);
    }
    return count;
}

// whether the text after the last press is `text`
static int gives(const char *text)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_put, .other = text, .cap = EMBED_SIZEOF(s_put)) !=
           EMBED_FALSE;
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(1u << 26u);
    R2dSkeletonSkinLink read = {.kind = REDDO2D_TREE_BONE, .place = 2u, .skin = 1u, .adds = 1};
    cli_check((pressed(&read, 5u) == 2u) &&
                  gives("skeleton o\nfps 10\nbone root\nbone root.cape skin true\nbone root.arm skin true\n"
                        "skin default\nend\nskin red bones root.cape root.arm\nend\nskin blue bones root.cape\nend\n"),
              "an add writes the active skin and the key of the bone");
    read = (R2dSkeletonSkinLink){.kind = REDDO2D_TREE_BONE, .place = 1u, .skin = 1u, .adds = 1};
    cli_check((pressed(&read, 0u) == 0u) && gives(""), "a skin that names the bone already takes no add");
    read = (R2dSkeletonSkinLink){.kind = REDDO2D_TREE_BONE, .place = 1u, .skin = REDDO2D_NONE, .removes = 2ULL};
    cli_check((pressed(&read, 8u) == 1u) &&
                  gives("skeleton o\nfps 10\nbone root\nbone root.cape skin true\nbone root.arm\n"
                        "skin default\nend\nskin red\nend\nskin blue bones root.cape\nend\n"),
              "a removal from one skin leaves the key, as another skin names the bone");
    read = (R2dSkeletonSkinLink){.kind = REDDO2D_TREE_BONE, .place = 1u, .skin = REDDO2D_NONE, .removes = 6ULL};
    cli_check((pressed(&read, 4u) == 3u) && gives("skeleton o\nfps 10\nbone root\nbone root.cape\nbone root.arm\n"
                                                  "skin default\nend\nskin red\nend\nskin blue\nend\n"),
              "a removal from the last skin takes the key too");
    read = (R2dSkeletonSkinLink){.kind = REDDO2D_TREE_BONE, .place = 9u, .skin = 1u, .adds = 1};
    cli_check((pressed(&read, 0u) == 0u) && gives(""), "a lost bone takes no press");
    return cli_on_check();
}
