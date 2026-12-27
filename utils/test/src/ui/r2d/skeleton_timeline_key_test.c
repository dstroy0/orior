// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_timeline_key_test.c: the check of the sorted keys of one timeline, with no editor
#include "../../../../../includes/platform/platform.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_timeline_key.h"
#include "../cli/cli_check.h"

void r2d_said(const R2dCfg *args)
{
    cli_check(0, args->text);
}

int r2d_refused(const R2dCfg *args)
{
    cli_check(0, args->text);
    return 1;
}

// the keys of two records, out of their order: the record, the frame, the place in the text and the value
static R2dSkeletonTimelineKey s_keys[5] = {
    {2u, 20u, 0u, 1u}, {1u, 5u, 1u, 2u}, {2u, 10u, 2u, 3u}, {2u, 10u, 3u, 4u}, {1u, 0u, 4u, 5u}};

// the value of the last key of `target` up to `frame`, 0 for none
static unsigned int value_at(unsigned int target, unsigned int frame)
{
    const R2dSkeletonTimelineKey *const key =
        EMBED_CALL(r2d_skeleton_timeline_key.last, R2dSkeletonTimelineKeyCfg, .keys_read = s_keys, .count = 5u,
                   .target = target, .frame = frame);
    return (key != EMBED_NULL) ? key->value : 0u;
}

// 1 where `target` has a key in the `parts` parts from `frame`
static int keyed_at(unsigned int target, unsigned int frame, unsigned int parts)
{
    return EMBED_CALL(r2d_skeleton_timeline_key.held, R2dSkeletonTimelineKeyCfg, .keys_read = s_keys, .count = 5u,
                      .target = target, .frame = frame, .parts = parts);
}

static void keys_checked(void)
{
    cli_check(EMBED_CALL(r2d_skeleton_timeline_key.sorted, R2dSkeletonTimelineKeyCfg, .keys = s_keys, .count = 5u,
                         .owner = g_view_owner) == 5u,
              "the sort keeps each key");
    cli_check((value_at(1u, 0u) == 5u) && (value_at(1u, 4u) == 5u) && (value_at(1u, 5u) == 2u) &&
                  (value_at(1u, 900u) == 2u),
              "a record has the value of its last key up to the frame");
    cli_check(value_at(2u, 10u) == 4u, "of two keys at one frame, the later one of the text gives the value");
    cli_check((value_at(2u, 9u) == 0u) && (value_at(0u, 9u) == 0u) && (value_at(3u, 9u) == 0u),
              "a record with no key before the frame has none");
    cli_check(keyed_at(2u, 10u, 1u) && keyed_at(1u, 2u, 4u) && !keyed_at(1u, 2u, 3u) && !keyed_at(1u, 6u, 90u),
              "a key counts in the parts from the frame alone");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(1u << 26u);
    keys_checked();
    return cli_on_check();
}
