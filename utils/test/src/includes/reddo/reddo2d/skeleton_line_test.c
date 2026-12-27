// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_line_test.c: the check of the finds of an edit in a skeleton. They find the record whose statement is at a
// line, a line of the text, and the skins that name a record.
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/skeleton_line.h"
#include "../../../ui/cli/cli_check.h"

static Reddo2dBone s_bones[2];
static Reddo2dAttachment s_attachments[2];
static Reddo2dAnimation s_animations[1];
static Reddo2dSkin s_skins[3];
static unsigned int s_links[3];
static Reddo2dSkeleton s_skeleton;
static const char s_text[] = "one\n\nthree\nlast";
#define TEXT_END (s_text + EMBED_SIZEOF(s_text) - 1u)

// the record of the kind `kind` at the line `line`
static unsigned int found_at(unsigned int kind, unsigned long long line)
{
    return EMBED_CALL(reddo2d_skeleton_line.found, Reddo2dSkeletonLineCfg, .skeleton_read = &s_skeleton, .kind = kind,
                      .line = line);
}

// the place in the text of the line that is `lines` lines after its start, REDDO2D_NONE past the last one
static unsigned int passed_to(unsigned long long lines)
{
    const char *const at = EMBED_CALL(reddo2d_skeleton_line.passed, Reddo2dSkeletonLineCfg, .text = s_text,
                                      .end = TEXT_END, .lines = lines);
    // the text of the check is a few bytes
    return (at != EMBED_NULL) ? (unsigned int)(at - s_text) : REDDO2D_NONE;
}

// the place in the text of the end of the line at `from`
static unsigned int stops_at(unsigned int from)
{
    // the text of the check is a few bytes
    return (unsigned int)(EMBED_CALL(reddo2d_skeleton_line.stop, Reddo2dSkeletonLineCfg, .text = s_text + from,
                                     .end = TEXT_END) -
                          s_text);
}

static void skeleton_made(void)
{
    s_bones[0].line = 3u;
    s_bones[1].line = 4u;
    s_attachments[0].line = 8u;
    s_attachments[1].line = 9u;
    s_animations[0].line = 12u;
    s_links[0] = REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, 1u);
    s_links[1] = REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_CONSTRAINT, 1u);
    s_links[2] = REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, 1u);
    s_skins[0].links = 1u;
    s_skins[1].first_link = 1u;
    s_skins[1].links = 1u;
    s_skins[2].first_link = 1u;
    s_skins[2].links = 2u;
    s_skeleton.bones = s_bones;
    s_skeleton.attachments = s_attachments;
    s_skeleton.animations = s_animations;
    s_skeleton.skins = s_skins;
    s_skeleton.links = s_links;
    s_skeleton.count.bones = 2u;
    s_skeleton.count.attachments = 2u;
    s_skeleton.count.animations = 1u;
    s_skeleton.count.skins = 3u;
}

static void names_checked(void);

// the record at the line `line`, and the record or the target of a key there
static void records_checked(void)
{
    static Reddo2dKey s_keys[2];
    s_keys[0] = (Reddo2dKey){.line = 14u, .target = REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, 1u)};
    s_keys[1] = (Reddo2dKey){.line = 16u, .target = REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, 0u)};
    s_skeleton.keys = s_keys;
    s_animations[0].keys = 2u;
    const Reddo2dSkeletonLineCfg bone = {.skeleton_read = &s_skeleton, .line = 4ULL};
    const Reddo2dSkeletonLineCfg attachment = {.skeleton_read = &s_skeleton, .line = 8ULL};
    const Reddo2dSkeletonLineCfg key = {.skeleton_read = &s_skeleton, .line = 14ULL};
    cli_check((reddo2d_skeleton_line.record(&bone) == REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, 1u)) &&
                  (reddo2d_skeleton_line.record(&attachment) == REDDO2D_NONE) &&
                  (reddo2d_skeleton_line.record(&key) == REDDO2D_NONE),
              "a line gives the record of its statement, of each kind with a chain");
    cli_check((reddo2d_skeleton_line.target(&key) == REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, 1u)) &&
                  (reddo2d_skeleton_line.target(&bone) == REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, 1u)) &&
                  (reddo2d_skeleton_line.target(&attachment) == REDDO2D_NONE),
              "the line of a key gives the target of the key");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    skeleton_made();
    cli_check((found_at(REDDO2D_SKELETON_BONE, 4ULL) == 1u) && (found_at(REDDO2D_LINE_ATTACHMENT, 8ULL) == 0u) &&
                  (found_at(REDDO2D_SKELETON_ANIMATION, 12ULL) == 0u),
              "a record has its place by the line of its statement");
    cli_check((found_at(REDDO2D_SKELETON_BONE, 8ULL) == REDDO2D_NONE) &&
                  (found_at(REDDO2D_SKELETON_SLOT, 3ULL) == REDDO2D_NONE),
              "a line of another kind gives no record");
    cli_check((found_at(REDDO2D_SKELETON_BONE, 0ULL) == REDDO2D_NONE) &&
                  (found_at(REDDO2D_LINE_ATTACHMENT + 1u, 3ULL) == REDDO2D_NONE),
              "the line 0 and a kind past the kinds give no record");
    cli_check((passed_to(0ULL) == 0u) && (passed_to(1ULL) == 4u) && (passed_to(2ULL) == 5u) && (passed_to(3ULL) == 11u),
              "a line starts after the line ends before it");
    cli_check(passed_to(4ULL) == REDDO2D_NONE, "a line past the last one has no start");
    cli_check((stops_at(0u) == 3u) && (stops_at(4u) == 4u) && (stops_at(11u) == 15u),
              "a line stops at its line end, and the last one at the end of the text");
    cli_check(EMBED_CALL(reddo2d_skeleton_line.stop, Reddo2dSkeletonLineCfg, .text = EMBED_NULL, .end = TEXT_END) ==
                  TEXT_END,
              "no line stops at the end of the text");
    cli_check((EMBED_CALL(reddo2d_skeleton_line.skins, Reddo2dSkeletonLineCfg, .skeleton_read = &s_skeleton,
                          .kind = REDDO2D_SKELETON_BONE, .place = 1u) == 5ULL) &&
                  (EMBED_CALL(reddo2d_skeleton_line.skins, Reddo2dSkeletonLineCfg, .skeleton_read = &s_skeleton,
                              .kind = REDDO2D_SKELETON_CONSTRAINT, .place = 1u) == 6ULL) &&
                  (EMBED_CALL(reddo2d_skeleton_line.skins, Reddo2dSkeletonLineCfg, .skeleton_read = &s_skeleton,
                              .kind = REDDO2D_SKELETON_BONE, .place = 0u) == 0ULL),
              "each skin that names a record has its bit");
    records_checked();
    names_checked();
    return cli_on_check();
}

// the text whose records the check of the names finds
static const char s_named[] = "skeleton o\nfps 10\nbone root\nbone root.arm\nslot root.hand\n";
// a cell for the tables of that text
static unsigned long long s_named_cell[8192];

// the place of the record `name` of the kind `kind`
static unsigned int named_at(const Reddo2dSkeleton *skeleton, unsigned int kind, const char *name)
{
    return EMBED_CALL(reddo2d_skeleton_line.named, Reddo2dSkeletonLineCfg, .skeleton_read = skeleton, .kind = kind,
                      .name = name);
}

static void names_checked(void)
{
    Reddo2dSkeletonCounts counts;
    Reddo2dSkeleton skeleton;
    unsigned int line = 0u;
    (void)pool_made(1u << 24u);
    (void)EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = s_named,
                     .length = EMBED_SIZEOF(s_named) - 1u, .counts_out = &counts);
    const int fits =
        EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts) <= EMBED_SIZEOF(s_named_cell);
    cli_check(fits, "the cell of the check has room for the tables");
    if (!fits)
    {
        return;
    }
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = s_named_cell,
               .skeleton = &skeleton);
    cli_check(EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = s_named,
                         .length = EMBED_SIZEOF(s_named) - 1u, .skeleton = &skeleton, .owner = g_view_owner,
                         .line_out = &line) == REDDO2D_READ,
              "the text of the names reads as a skeleton");
    cli_check((named_at(&skeleton, REDDO2D_SKELETON_BONE, "root.arm") == 1u) &&
                  (named_at(&skeleton, REDDO2D_SKELETON_SLOT, "root.hand") == 0u),
              "a record has its place by its name");
    cli_check((named_at(&skeleton, REDDO2D_SKELETON_BONE, "root.hand") == REDDO2D_NONE) &&
                  (named_at(&skeleton, REDDO2D_SKELETON_BONE, "root.leg") == REDDO2D_NONE) &&
                  (named_at(&skeleton, REDDO2D_SKELETON_BONE, "") == REDDO2D_NONE),
              "a name of another kind, a lost name and an empty name give no record");
}
