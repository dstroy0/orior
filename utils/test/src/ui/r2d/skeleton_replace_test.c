// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_replace_test.c: the check of the matches and of the new names of Find and replace, with no editor
#include "../../../../../includes/platform/platform.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_replace.h"
#include "../cli/cli_check.h"
#include "skeleton_lines_check.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

void r2d_said(const R2dCfg *args)
{
    cli_check(0, args->text);
}

int r2d_refused(const R2dCfg *args)
{
    cli_check(0, args->text);
    return 1;
}

static const char s_text[] = "skeleton o\nfps 10\nbone root\nbone root.arm\nbone root.arm.hand\nbone root.Army\n"
                             "slot root.arm.sleeve\nevent hits/hit\n";

// the settings of the pane, its checks, the images that the art does not have, and what a find gives
static R2dSkeletonReplaceSettings s_settings;
static unsigned long long s_off[R2D_SKELETON_REPLACE_WORDS];
static unsigned long long s_missing[REDDO2D_ATTACHMENTS / 64u];
static R2dSkeletonReplaceMatches s_matches;

// the settings with the texts `find` and `with` and the bits `options`, for the bones alone, and each check on
static void settled(const char *find, const char *with, unsigned int options)
{
    s_settings = (R2dSkeletonReplaceSettings){.options = options, .types = 1u << REDDO2D_FIND_BONES};
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_settings.find, .src = find, .cap = R2D_SKELETON_FIELD_LONG);
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_settings.with, .src = with, .cap = R2D_SKELETON_FIELD_LONG);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_off, .val = 0, .bytes = EMBED_SIZEOF(s_off));
}

// The matches of the settings found, with the nodes `nodes` as the selection. With `puts` at 1, the answer has the run
// of the replace too
static R2dSkeletonReplaceRead found(const unsigned int *nodes, unsigned int count, int puts)
{
    R2dSkeletonReplaceRead read = {.run = {.owner = g_view_owner, .key = s_text, .lines = text_lines},
                                   .settings = &s_settings,
                                   .off = s_off,
                                   .missing = s_missing,
                                   .puts = puts,
                                   .nodes = nodes,
                                   .count = count,
                                   .skin = REDDO2D_NONE,
                                   .matches = &s_matches};
    cli_check(EMBED_CALL(r2d_skeleton_run.read, R2dSkeletonRunCfg, .text = s_text, .length = EMBED_SIZEOF(s_text) - 1u,
                         .use = r2d_skeleton_replace_read, .context = &read, .owner = g_view_owner),
              "the sample reads");
    return read;
}

// 1 where the row `at` has the name `name` and the new name `made`
static int shows(unsigned int at, const char *name, const char *made)
{
    return (at < s_matches.rows) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_matches.row[at].name, .other = name,
                      .cap = REDDO2D_CHAIN_BYTES) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_matches.row[at].made, .other = made,
                      .cap = REDDO2D_CHAIN_BYTES);
}

static void finds_checked(void)
{
    settled("arm", "leg", 0u);
    (void)found(EMBED_NULL, 0u, 0);
    cli_check((s_matches.count == 2u) && (s_matches.checked == 2u) && shows(0u, "arm", "leg") &&
                  shows(1u, "Army", "legy"),
              "a find with no Match case takes both cases");
    settled("arm", "leg", 1u << R2D_SKELETON_REPLACE_CASE);
    (void)found(EMBED_NULL, 0u, 0);
    cli_check((s_matches.count == 1u) && shows(0u, "arm", "leg"), "Match case takes the case of the text alone");
    settled("a", "o", 0u);
    (void)found(EMBED_NULL, 0u, 0);
    cli_check((s_matches.count == 3u) && shows(1u, "hand", "hond"), "a find takes a part of a name");
    settled("", "o", 0u);
    (void)found(EMBED_NULL, 0u, 0);
    cli_check(s_matches.count == 0u, "an empty find has no match");
    settled("arm", "leg", 0u);
    s_settings.scope = R2D_SKELETON_REPLACE_SELECTION;
    const unsigned int picked = REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, 1u);
    (void)found(&picked, 1u, 0);
    cli_check((s_matches.count == 1u) && (s_matches.node[0] == picked), "the scope Tree selection takes its nodes");
    s_settings.scope = R2D_SKELETON_REPLACE_SKIN;
    (void)found(EMBED_NULL, 0u, 0);
    cli_check(s_matches.count == 0u, "a skeleton with no active skin has no match in the scope Current skin");
}

static void folders_checked(void)
{
    settled("hit", "kick", 0u);
    s_settings.types = 1u << REDDO2D_FIND_EVENTS;
    (void)found(EMBED_NULL, 0u, 0);
    cli_check((s_matches.count == 1u) && shows(0u, "hits/hit", "hits/kick"), "a find leaves the folders of a name");
    settled("hit", "kick", 1u << R2D_SKELETON_REPLACE_FOLDERS);
    s_settings.types = 1u << REDDO2D_FIND_EVENTS;
    (void)found(EMBED_NULL, 0u, 0);
    cli_check((s_matches.count == 1u) && shows(0u, "hits/hit", "kicks/kick"), "Show folders takes them too");
    settled("^", "low/", 1u << R2D_SKELETON_REPLACE_REGEX);
    s_settings.types = 1u << REDDO2D_FIND_EVENTS;
    (void)found(EMBED_NULL, 0u, 0);
    cli_check(shows(0u, "hits/hit", "hits/low/hit"), "the start of a name is after its folders");
    settled("hit", "", 0u);
    s_settings.types = 1u << REDDO2D_FIND_EVENTS;
    (void)found(EMBED_NULL, 0u, 0);
    cli_check((s_matches.rows == 1u) && !s_matches.row[0].fits, "folders with no name after them do not fit");
}

static void patterns_checked(void)
{
    settled("(a)(r)", "$2$1", 1u << R2D_SKELETON_REPLACE_REGEX);
    (void)found(EMBED_NULL, 0u, 0);
    cli_check(shows(0u, "arm", "ram"), "a regular expression puts its groups");
    settled("(a)", "\\$1", 1u << R2D_SKELETON_REPLACE_REGEX);
    (void)found(EMBED_NULL, 0u, 0);
    cli_check(shows(0u, "arm", "$1rm"), "a backslash takes the character after it as it is");
    settled("(", "o", 1u << R2D_SKELETON_REPLACE_REGEX);
    (void)found(EMBED_NULL, 0u, 0);
    cli_check(s_matches.wrong && (s_matches.count == 0u) && (s_matches.rows == 0u),
              "an expression that does not read has no match");
    settled("(", "o", 0u);
    (void)found(EMBED_NULL, 0u, 0);
    cli_check(!s_matches.wrong && (s_matches.count == 0u), "with no Regular expression, a bracket is a character");
    settled("o", "u", 1u << R2D_SKELETON_REPLACE_FIRST);
    (void)found(EMBED_NULL, 0u, 0);
    cli_check(shows(0u, "root", "ruot"), "First occurence replaces one match of each name");
}

static void replaces_checked(void)
{
    settled("arm", "leg", 1u << R2D_SKELETON_REPLACE_CASE);
    R2dSkeletonReplaceRead read = found(EMBED_NULL, 0u, 1);
    const int made = (read.run.cell != EMBED_NULL) && (read.run.line != 0u);
    cli_check(made && (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = read.run.cell, .cap = read.run.bytes,
                                  .other = "root.leg.hand", .other_len = 13u) != EMBED_NULL),
              "a replace writes the new name in the chains under it");
    if (read.run.cell != EMBED_NULL)
    {
        g_platform_guard->buf_release(read.run.cell, g_view_owner);
    }
    settled("arm", "leg", 0u);
    s_off[0] = 1ULL;
    unsigned int nodes[3] = {0u, 0u, 0u};
    (void)found(EMBED_NULL, 0u, 0);
    cli_check((s_matches.count == 2u) && (s_matches.checked == 1u) && !s_matches.row[0].on && !s_matches.row[0].changes,
              "a match with its check off keeps its name");
    cli_check((r2d_skeleton_replace_nodes(&s_matches, s_off, nodes) == 1u) &&
                  (nodes[0] == REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, 3u)),
              "the nodes of the matches are those with a check");
    settled("Army", "arm", 0u);
    (void)found(EMBED_NULL, 0u, 0);
    cli_check((s_matches.count == 1u) && s_matches.row[0].changes && !s_matches.row[0].fits,
              "a name that another bone has cannot go");
    read = found(EMBED_NULL, 0u, 1);
    cli_check(read.run.cell == EMBED_NULL, "a replace with no name that can go writes nothing");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(1u << 26u);
    finds_checked();
    patterns_checked();
    folders_checked();
    replaces_checked();
    return cli_on_check();
}
