// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_constraint_test.c: the check of the keys of a constraint. An `ik`, a `transform` and a `path` have one key
// for their mixes. A `path` has a key for its position and one for its spacing, and a `physics` one for each value. A
// key takes the place and the curve of the key that its timeline has at the frame
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/dopesheet.h"
#include "../../../ui/cli/cli_check.h"

// the cell of the tables of the check, at the alignment of a double
#define CHECK_CELL_DOUBLES (1u << 16u)
// the room of the keys of a take, and the bytes of its text
#define CHECK_KEYS 16u
#define CHECK_TEXT 2048u
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;

static const char s_head[] = "skeleton o\n"
                             "fps 10\n"
                             "bone root\n"
                             "bone root.leg length 4\n"
                             "bone hand\n"
                             "slot root.rail\n"
                             "ik reach bones root.leg target hand\n"
                             "transform follow bones root.leg target hand\n"
                             "path ride bones root.leg target root.rail\n"
                             "physics swing bone root.leg rotate 1 windGlobal true\n"
                             "physics other bone root.leg rotate 1 windGlobal true\n"
                             "slider glide animation rest\n"
                             "animation rest\nend\n"
                             "animation go\n";
// the places of the constraints of the head
#define CHECK_IK 0u
#define CHECK_TRANSFORM 1u
#define CHECK_PATH 2u
#define CHECK_PHYSICS 3u
#define CHECK_OTHER 4u
#define CHECK_SLIDER 5u
// the place of the animation go, after the one that the slider applies
#define CHECK_GO 1u

// The skeleton of the check read from the text `head`, `body` and an `end`, which goes into `whole`, CHECK_TEXT bytes.
// The answer is the length of the text, 0 where it does not read whole
static unsigned int body_read(const char *head, const char *body, char *whole)
{
    VerbaLinea joined = mmgr_line_over(whole, CHECK_TEXT);
    (void)mmgr_line_put(&joined, head);
    (void)mmgr_line_put(&joined, body);
    // the text of the check is far inside an unsigned int
    const unsigned int length = (unsigned int)joined.at;
    Reddo2dSkeletonCounts counts;
    unsigned int line = 0u;
    if ((EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = whole, .length = length,
                    .counts_out = &counts) != REDDO2D_READ) ||
        (EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts) > EMBED_SIZEOF(s_cell)))
    {
        return 0u;
    }
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = s_cell, .skeleton = &s_skeleton);
    const int read = EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = whole, .length = length,
                                .skeleton = &s_skeleton, .owner = g_view_owner, .line_out = &line) == REDDO2D_READ;
    return read ? length : 0u;
}

// A key of the constraint `constraint` on the timeline `timeline` with the values `amounts`, at the frame 4 of the body
// `body_text`. 1 where the body is then `wanted`, and reads whole
static int key_matches(const char *body_text, unsigned int constraint, unsigned int timeline, const double *amounts,
                       const char *wanted)
{
    char whole[CHECK_TEXT];
    char ended[CHECK_TEXT];
    VerbaLinea line = mmgr_line_over(ended, EMBED_SIZEOF(ended));
    (void)mmgr_line_put(&line, body_text);
    (void)mmgr_line_put(&line, "end\n");
    (void)mmgr_line_finish(&line);
    Reddo2dDopesheetEntry entries[CHECK_KEYS];
    Reddo2dDopesheetBody body;
    unsigned int count = 0u;
    const unsigned int length = body_read(s_head, ended, whole);
    if ((length == 0u) ||
        (EMBED_CALL(reddo2d_dopesheet.taken, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton, .animation = CHECK_GO,
                    .text = whole, .length = length, .body_out = &body, .entries_out = entries,
                    .entries_room = CHECK_KEYS, .entries_count_out = &count, .owner = g_view_owner) != REDDO2D_READ))
    {
        return 0;
    }
    static char s_text[2u * CHECK_TEXT];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_text, .src = whole + body.from, .bytes = body.bytes);
    unsigned int bytes = body.bytes;
    const int keyed = EMBED_CALL(reddo2d_dopesheet_constraint.keyed, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton,
                                 .animation = CHECK_GO, .constraint = constraint, .timeline = timeline,
                                 .amounts_read = amounts, .frame = 4u, .entries = entries, .entries_count = count,
                                 .entries_room = CHECK_KEYS, .entries_count_out = &count, .text_out = s_text,
                                 .length = bytes, .text_room = EMBED_SIZEOF(s_text), .length_out = &bytes);
    char text[CHECK_TEXT];
    VerbaLinea put = mmgr_line_over(text, EMBED_SIZEOF(text));
    unsigned int lines = 0u;
    const int written =
        keyed && EMBED_CALL(reddo2d_dopesheet.written, Reddo2dDopesheetCfg, .body = &body, .text = s_text,
                            .entries = entries, .entries_count = count, .write = REDDO2D_DOPESHEET_MOVED, .shift = 0.0,
                            .out = &put, .lines_out = &lines, .owner = g_view_owner);
    (void)mmgr_line_put(&put, "end\n");
    (void)mmgr_line_finish(&put);
    char again[CHECK_TEXT];
    return written && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .other = wanted, .cap = CHECK_TEXT) &&
           (body_read(s_head, text, again) != 0u);
}

static void keys_checked(void)
{
    static const double s_mixes[6] = {0.5, 2.0, 1.0, 0.0, 1.0, -0.25};
    static const char s_start[] = "time 0\nroot.rotate(deg 0)\n";
    cli_check(key_matches(s_start, CHECK_IK, REDDO2D_TIMELINE_MIX, s_mixes,
                          "time 0\nroot.rotate(deg 0)\ntime 0.4\nreach.mix(0.5 2 true false true)\nend\n"),
              "a key of an ik holds its mix, its softness, its bend, its compress and its stretch");
    cli_check(key_matches(s_start, CHECK_TRANSFORM, REDDO2D_TIMELINE_MIX, s_mixes,
                          "time 0\nroot.rotate(deg 0)\ntime 0.4\nfollow.mix(0.5 2 1 0 1 -0.25)\nend\n"),
              "a key of a transform holds its six mixes");
    cli_check(key_matches(s_start, CHECK_PATH, REDDO2D_TIMELINE_MIX, s_mixes,
                          "time 0\nroot.rotate(deg 0)\ntime 0.4\nride.mix(0.5 2 1)\nend\n") &&
                  key_matches(s_start, CHECK_PATH, REDDO2D_TIMELINE_POSITION, s_mixes,
                              "time 0\nroot.rotate(deg 0)\ntime 0.4\nride.position(0.5)\nend\n") &&
                  key_matches(s_start, CHECK_PATH, REDDO2D_TIMELINE_SPACING, s_mixes,
                              "time 0\nroot.rotate(deg 0)\ntime 0.4\nride.spacing(0.5)\nend\n"),
              "a path has a key for its mixes, one for its position and one for its spacing");
    cli_check(key_matches(s_start, CHECK_PHYSICS, REDDO2D_TIMELINE_MIX, s_mixes,
                          "time 0\nroot.rotate(deg 0)\ntime 0.4\nswing.mix(0.5)\nend\n") &&
                  key_matches(s_start, CHECK_PHYSICS, REDDO2D_TIMELINE_GRAVITY, s_mixes,
                              "time 0\nroot.rotate(deg 0)\ntime 0.4\nswing.gravity(0.5)\nend\n") &&
                  key_matches(s_start, CHECK_PHYSICS, REDDO2D_TIMELINE_RESET, s_mixes,
                              "time 0\nroot.rotate(deg 0)\ntime 0.4\nswing.reset()\nend\n"),
              "a physics constraint has a key for each value, and a reset with no value");
    cli_check(key_matches(s_start, CHECK_PHYSICS, REDDO2D_TIMELINE_WIND, s_mixes,
                          "time 0\nroot.rotate(deg 0)\ntime 0.4\nphysics wind(0.5)\nend\n") &&
                  key_matches("time 0.4\nphysics wind(7) curve stepped\n", CHECK_OTHER, REDDO2D_TIMELINE_WIND, s_mixes,
                              "time 0.4\nphysics wind(0.5) curve stepped\nend\n") &&
                  (s_skeleton.keys[0].target == REDDO2D_SKELETON_GLOBAL(REDDO2D_TIMELINE_WIND)),
              "the constraints with a global value share one key, which has the kind and no name");
    cli_check(key_matches(s_start, REDDO2D_NONE, REDDO2D_TIMELINE_RESET, s_mixes,
                          "time 0\nroot.rotate(deg 0)\ntime 0.4\nphysics reset()\nend\n") &&
                  !key_matches(s_start, REDDO2D_NONE, REDDO2D_TIMELINE_WIND, s_mixes, ""),
              "a reset of all the physics constraints has one key, and another value needs its constraint");
    static const double s_seconds[1] = {4.0 / 30.0};
    cli_check(key_matches(s_start, CHECK_SLIDER, REDDO2D_TIMELINE_TIME, s_seconds,
                          "time 0\nroot.rotate(deg 0)\ntime 0.4\nglide.time(0.133333333)\nend\n") &&
                  key_matches(s_start, CHECK_SLIDER, REDDO2D_TIMELINE_MIX, s_mixes,
                              "time 0\nroot.rotate(deg 0)\ntime 0.4\nglide.mix(0.5)\nend\n"),
              "a slider has a key for its time, with nine digits, and one for its mix");
    cli_check(key_matches("time 0.4\nride.position(9) curve stepped\nride.spacing(8)\nroot.rotate(deg 0)\n", CHECK_PATH,
                          REDDO2D_TIMELINE_POSITION, s_mixes,
                          "time 0.4\nride.position(0.5) curve stepped\nride.spacing(8)\nroot.rotate(deg 0)\nend\n"),
              "a new key takes the place and the curve of the key at its frame, and the other timeline keeps its key");
    cli_check(!key_matches(s_start, CHECK_IK, REDDO2D_TIMELINE_POSITION, s_mixes, "") &&
                  !key_matches(s_start, CHECK_PATH, REDDO2D_TIMELINE_WIND, s_mixes, "") &&
                  !key_matches(s_start, CHECK_PATH, REDDO2D_TIMELINE_ROTATE, s_mixes, "") &&
                  !key_matches(s_start, CHECK_SLIDER + 1u, REDDO2D_TIMELINE_MIX, s_mixes, ""),
              "a timeline of another kind takes no key, and neither does a constraint that is not there");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    keys_checked();
    return cli_on_check();
}
