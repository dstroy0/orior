// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_key_mark_test.c: the check of the marks, the names and the rows of the keys of an animation, with no editor
#include "../../../../../includes/platform/platform.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_key_mark.h"
#include "../../../../../ui/r2d/skeleton/skeleton_run.h"
#include "../../../../../ui/r2d/skeleton/skeleton_sheet_row.h"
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

#define ROOM 8u

static const char s_text[] = "skeleton o\nfps 10\nbone root\nslot root.a\nevent step\nanimation walk\ntime 0\n"
                             "root.rotate(deg 5)\nroot.a.rgb(ff0000)\ntime 0.5\nroot.translatex(px 3)\nevent step\n"
                             "end\n";

static unsigned long long s_marks[ROOM];
static R2dSkeletonKeyName s_names[ROOM];

static int marked(unsigned int count, unsigned long long mark)
{
    int found = 0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        found = found || (s_marks[at] == mark);
    }
    return found;
}

static void keys_used(const Reddo2dSkeleton *skeleton, void *context)
{
    *(int *)context = 1;
    unsigned int names = 0u;
    const unsigned int count = EMBED_CALL(r2d_skeleton_key_mark.made, R2dSkeletonKeyMarkCfg, .skeleton_read = skeleton,
                                          .animation = 0u, .room = ROOM, .marks_out = s_marks, .names_out = s_names,
                                          .names_count_out = &names, .owner = g_view_owner);
    const unsigned int later = 5u * REDDO2D_DOPESHEET_PARTS;
    cli_check((count == 3u) && (names == 4u), "a key of a bone and of a color has a mark, and each key a name");
    cli_check(marked(count, R2D_SKELETON_BONE_MARK(0u, 0u, REDDO2D_TOOL_ROTATE, 0u)) &&
                  marked(count, R2D_SKELETON_BONE_MARK(0u, later, REDDO2D_TOOL_TRANSLATE, 1u)) &&
                  marked(count, R2D_SKELETON_SLOT_MARK(0u, 0u, REDDO2D_TIMELINE_RGB)),
              "a mark has the bone, the frame, the tool and the axis");
    cli_check((s_marks[0] < s_marks[1]) && (s_marks[1] < s_marks[2]), "the marks are in order");
    cli_check((EMBED_CALL(r2d_skeleton_key_mark.made, R2dSkeletonKeyMarkCfg, .skeleton_read = skeleton, .animation = 0u,
                          .room = 1u, .marks_out = s_marks, .names_out = s_names, .names_count_out = &names,
                          .owner = g_view_owner) == 1u) &&
                  (names == 1u),
              "a full table keeps the keys that fit");
}

static void names_checked(void)
{
    const R2dSkeletonKeyName before[4] = {{8u, 30ULL}, {9u, 10ULL}, {11u, 20ULL}, {12u, 40ULL}};
    const unsigned int lines[2] = {9u, 12u};
    R2dSkeletonKeySelected selected[4];
    const unsigned int count =
        EMBED_CALL(r2d_skeleton_key_mark.selected, R2dSkeletonKeyMarkCfg, .names_read = before, .names = 4u,
                   .lines_read = lines, .lines = 2u, .selected_out = selected, .owner = g_view_owner);
    cli_check((count == 2u) && (selected[0].name == 10ULL) && (selected[1].name == 40ULL),
              "the selected keys stand in the order of their names");
    // the key 10 goes down one line, and the key 40 has a new name at its line
    const R2dSkeletonKeyName after[4] = {{8u, 30ULL}, {10u, 10ULL}, {11u, 20ULL}, {12u, 50ULL}};
    unsigned int carried[4] = {0u};
    cli_check(
        (EMBED_CALL(r2d_skeleton_key_mark.carried, R2dSkeletonKeyMarkCfg, .selected_out = selected, .count = count,
                    .names_read = after, .names = 4u, .stays = 1, .lines_out = carried, .room = 4u) == 2u) &&
            (carried[0] == 10u) && (carried[1] == 12u),
        "a key keeps its selection by its name, or else by its line");
    selected[0].found = 0u;
    selected[1].found = 0u;
    cli_check(
        (EMBED_CALL(r2d_skeleton_key_mark.carried, R2dSkeletonKeyMarkCfg, .selected_out = selected, .count = count,
                    .names_read = after, .names = 4u, .stays = 0, .lines_out = carried, .room = 4u) == 1u) &&
            (carried[0] == 10u),
        "with another count of keys, a line keeps no selection");
}

static void rows_used(const Reddo2dSkeleton *skeleton, void *context)
{
    *(int *)context = 1;
    const Reddo2dDopesheetRow rows[2] = {{.kind = REDDO2D_DOPESHEET_RECORD,
                                          .target = REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, 0u),
                                          .timeline = REDDO2D_NONE,
                                          .line = 3u,
                                          .keys = 2u},
                                         {.kind = REDDO2D_DOPESHEET_RECORD,
                                          .target = REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_EVENT, 0u),
                                          .timeline = REDDO2D_NONE,
                                          .line = 5u,
                                          .first = 2u,
                                          .keys = 1u}};
    R2dSkeletonSheetRow made[2];
    EMBED_CALL(r2d_skeleton_sheet_row.made, R2dSkeletonSheetRowCfg, .skeleton_read = skeleton, .animation = 0u,
               .rows_read = rows, .count = 2u, .rows_out = made);
    cli_check((made[0].expands == 1u) && (made[1].expands == 0u) && (made[0].line == 3u) && (made[1].first == 2u),
              "a bone has rows under it, and an event has none");
    cli_check(
        EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = made[0].record, .other = "root", .cap = REDDO2D_CHAIN_BYTES) &&
            EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = made[1].record, .other = "step", .cap = REDDO2D_CHAIN_BYTES),
        "a row has the name of its record");
    const Reddo2dDopesheetKey keys[2] = {{.frame = 0u, .line = 8u}, {.frame = 5u, .part = 1u, .line = 11u}};
    const unsigned int lines[1] = {11u};
    R2dSkeletonSheetKey shown[2];
    EMBED_CALL(r2d_skeleton_sheet_row.keyed, R2dSkeletonSheetRowCfg, .skeleton_read = skeleton, .keys_read = keys,
               .count = 2u, .lines_read = lines, .lines = 1u, .keys_out = shown);
    cli_check((shown[0].selected == 0u) && (shown[1].selected == 1u) && (shown[1].frame == 5u) && (shown[1].part == 1u),
              "a key at a selected line is lit");
    cli_check((shown[0].item == 3u) && (made[0].item == 3u), "a key and a row have the line of their bone");
}

// the sample read, and `use` called with its skeleton
static void sample_used(void (*use)(const Reddo2dSkeleton *skeleton, void *context))
{
    int used = 0;
    (void)EMBED_CALL(r2d_skeleton_run.read, R2dSkeletonRunCfg, .text = s_text, .length = EMBED_SIZEOF(s_text) - 1u,
                     .use = use, .context = &used, .owner = g_view_owner);
    cli_check(used, "the text reads");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(1u << 26u);
    sample_used(keys_used);
    sample_used(rows_used);
    names_checked();
    return cli_on_check();
}
