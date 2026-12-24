// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine_write_check.h: what the checks of the two exports to Spine share. It holds the ruleset of Spine 4.2, the
// samples, a skeleton with each kind of record, and the read of a skeleton. The JSON is in spine_write_test.c, and the
// binary in spine_pack_test.c
#ifndef REDDO2D_SPINE_WRITE_CHECK_H
#define REDDO2D_SPINE_WRITE_CHECK_H
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/spine.h"
#include "../../../../../../includes/reddo/reddo2d/spine_write.h"
#include "../../../ui/cli/cli_check.h"

// the ruleset of Spine 4.2, from the folder that the checks run in
#define CHECK_SPINE "../../includes/reddo/reddo2d/rulesets/spine4_2.rrs"

// the most bytes of the ruleset, of the cell of its tables, of a file, and of a text of an import
#define CHECK_RULES_BYTES 32768u
#define CHECK_CELL_BYTES 262144u
#define CHECK_FILE (4u << 20u)
#define CHECK_TEXT (64ULL << 20u)

static char s_rules_text[CHECK_RULES_BYTES];
static double s_rules_cell[CHECK_CELL_BYTES / sizeof(double)];
static Reddo2dRules s_rules;
static char s_file[CHECK_FILE];
static char s_root[PATH_MAX_LEN];

// A sample of Spine: its folder under build/spine_samples, its JSON, and the name of its skeleton
typedef struct
{
    const char *folder;
    const char *json;
    const char *name;
} CheckSample;

static const CheckSample s_samples[] = {{"3.5/spineboy", "spineboy.json", "spineboy35"},
                                        {"3.8/spineboy", "spineboy-pro.json", "spineboy38"},
                                        {"4.2/spineboy", "spineboy-pro.json", "spineboy42"},
                                        {"raptor", "raptor-pro.json", "raptor"},
                                        {"owl", "owl-pro.json", "owl"},
                                        {"mix-and-match", "mix-and-match-pro.json", "mix-and-match"},
                                        {"stretchyman", "stretchyman-pro.json", "stretchyman"}};

// A skeleton with each kind of record. Two bones and two `slot` records have the link `hand`. One `time` gives a curve
// that its keys share, and one key gives a curve of its own
static const char s_skeleton[] = "skeleton whole\n"
                                 "x -10\n"
                                 "y -25\n"
                                 "size 20 30\n"
                                 "fps 24\n"
                                 "images ./images/\n"
                                 "bone root\n"
                                 "bone root.left x 2 y 3 rotation 10 shearY 4 length 8\n"
                                 "bone root.left.hand x 5\n"
                                 "bone root.right x -2 inherit noScale color ff0000ff\n"
                                 "bone root.right.hand x 5 scaleX 2\n"
                                 "bone root.aim y 6\n"
                                 "slot root.left.hand.glove color ff000080 attachment glove\n"
                                 "slot root.right.hand.glove dark 102030 blend additive\n"
                                 "slot root.track\n"
                                 "slot root.mask\n"
                                 "ik reach order 0 bones root.left root.left.hand target root.aim bendPositive false\n"
                                 "transform copy order 1 bones root.right target root.aim rotation 5 y 2 mixRotate 0.5"
                                 " mixX 0.25 mixY 0.25\n"
                                 "path slide order 2 bones root.aim target root.track rotation 3 mixX 0.5 mixY 0.75\n"
                                 "physics sway order 3 bone root.right.hand rotate 1 inertia 0.5 damping 0.85\n"
                                 "event step int 3 string \"a b\"\n"
                                 "skin default\n"
                                 "attachment root.left.hand.glove.glove region path hero.glove x 1 y 2 rotation 30"
                                 " width 8 height 4\n"
                                 "attachment root.right.hand.glove.net mesh width 4 height 4 hull 3\n"
                                 "uvs 0 0 1 0 1 1\n"
                                 "triangles 0 1 2\n"
                                 "edges 0 1 1 2\n"
                                 "vertices 1 root.right.hand 0 1 1\n"
                                 "vertices 2 root.right 4 2 0.5 root.right.hand 4 3 0.5\n"
                                 "vertices 1 root.right.hand 4 4 1\n"
                                 "end\n"
                                 "attachment root.track.line path closed true\n"
                                 "lengths 10 20\n"
                                 "vertices 0 0 1 1 2 2 3 3 4 4 5 5\n"
                                 "end\n"
                                 "attachment root.mask.cut clipping end root.track\n"
                                 "vertices 0 0 4 0 4 4\n"
                                 "end\n"
                                 "attachment root.mask.spot point x 1 y 2 rotation 5\n"
                                 "end\n"
                                 "skin red bones root.aim ik reach\n"
                                 "attachment root.right.hand.glove.net linkedmesh parent net timelines false\n"
                                 "end\n"
                                 "animation move\n"
                                 "time 0 curve bezier 0.25 0 0.75 1\n"
                                 "root.left.translate(px 0 0)\n"
                                 "root.right.rotate(deg 0) curve bezier 0.1 0 0.4 20\n"
                                 "root.left.hand.glove.attachment(glove)\n"
                                 "root.left.hand.glove.rgba(ff0000ff)\n"
                                 "root.left.hand.glove.draworder(1)\n"
                                 "root.right.hand.glove.deform(net offset 1)\n"
                                 "vertices 2 3\n"
                                 "reach.mix(1 0 false false false)\n"
                                 "slide.position(0.5)\n"
                                 "sway.wind(2)\n"
                                 "event step float 0.5\n"
                                 "time 0.5\n"
                                 "root.left.translate(px 10 20)\n"
                                 "root.right.rotate(deg 40)\n"
                                 "root.left.hand.glove.attachment\n"
                                 "root.left.hand.glove.rgba(00ff00ff)\n"
                                 "root.right.hand.glove.deform(net)\n"
                                 "reach.mix(0.5 2 true false false)\n"
                                 "sway.reset\n"
                                 "end\n";

// the path of the file of the name `name`, the mark `mark` and the end `end` in the folder of the check into `path`
static void path_marked(const char *name, const char *mark, const char *end, char *path)
{
    VerbaLinea line = mmgr_line_over(path, PATH_MAX_LEN);
    mmgr_line_put(&line, s_root);
    mmgr_line_put(&line, "/");
    mmgr_line_put(&line, name);
    mmgr_line_put(&line, mark);
    mmgr_line_put(&line, end);
    (void)mmgr_line_finish(&line);
}

// The `size` bytes at `text` read as a skeleton into `skeleton`, through a cell that goes back into `cell`. The answer
// is the answer of the read, with the line of a refusal into `line`
static unsigned int skeleton_read_back(const char *text, unsigned int size, Reddo2dSkeleton *skeleton, void **cell,
                                       unsigned int *line)
{
    Reddo2dSkeletonCounts counts;
    *line = 0u;
    *cell = NULL;
    const unsigned int counted =
        EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = text, .length = size, .counts_out = &counts);
    if (counted != REDDO2D_READ)
    {
        return counted;
    }
    // the counts are inside their bounds, as the count checks, and their bytes fit a size
    *cell = g_platform_guard->temporary_buf_alloc(
        (size_t)EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts), g_view_owner);
    if (*cell == NULL)
    {
        return REDDO2D_NO_CELL;
    }
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = *cell, .skeleton = skeleton);
    return EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = text, .length = size, .skeleton = skeleton,
                      .owner = g_view_owner, .line_out = line);
}

// whether two texts hold the same bytes
static int texts_same(PlatformText *one, PlatformText *other)
{
    const unsigned long long size = platform_text_size(one);
    return (size == platform_text_size(other)) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = platform_text_bytes(one), .other = platform_text_bytes(other),
                       .bytes = (size_t)size) == 0);
}

// the ruleset of Spine 4.2 read into s_rules
static void rules_begun(void)
{
    unsigned long long size = 0ULL;
    unsigned int line = 0u;
    const int read = platform_file_read(CHECK_SPINE, s_rules_text, sizeof(s_rules_text), &size);
    // the read takes CHECK_RULES_BYTES bytes at most, which an unsigned int holds
    const unsigned int length = (unsigned int)size;
    unsigned int answer = read ? EMBED_CALL(reddo2d_rules.counted, Reddo2dRulesCfg, .text = s_rules_text,
                                            .length = length, .rules = &s_rules)
                               : REDDO2D_UNREAD;
    const int fits = (answer == REDDO2D_READ) &&
                     (EMBED_CALL(reddo2d_rules.bytes, Reddo2dRulesCfg, .rules_read = &s_rules) <= sizeof(s_rules_cell));
    if (fits)
    {
        EMBED_CALL(reddo2d_rules.laid, Reddo2dRulesCfg, .rules = &s_rules, .cell = s_rules_cell);
        answer = EMBED_CALL(reddo2d_rules.read, Reddo2dRulesCfg, .text = s_rules_text, .length = length,
                            .rules = &s_rules, .line_out = &line);
    }
    cli_check(fits && (answer == REDDO2D_READ), "the ruleset of Spine 4.2 reads");
}

#endif
