// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_clean_test.c: the check of Clean Up. Each case has the body of an animation before it and after it. The
// pose of the animation is the same before and after, at each hundredth of a second up to its end and past it
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/dopesheet.h"
#include "../../../../../../includes/reddo/reddo2d/pose.h"
#include "../../../ui/cli/cli_check.h"
#include "edit_tree_pieces_check.h"

// the cell of the tables of the check, at the alignment of a double, and the bytes of a text
#define CHECK_CELL_DOUBLES (1u << 16u)
#define CHECK_TEXT 4096u
// the times of a walk of the pose, a hundredth of a second apart, and the numbers of a pose that the walk keeps
#define CHECK_TIMES 256u
#define CHECK_NUMBERS 64u
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;
static Reddo2dPose s_pose;
static char s_text[CHECK_TEXT];
static unsigned int s_length;
static float s_before[CHECK_TIMES][CHECK_NUMBERS];
static float s_after[CHECK_TIMES][CHECK_NUMBERS];

static const char s_head[] = "skeleton c\n"
                             "fps 10\n"
                             "bone root\n"
                             "bone root.arm x 4 rotation 30\n"
                             "bone root.hand x 9\n"
                             "slot root.a color ff0000ff attachment box\n"
                             "slot root.b\n"
                             "slot root.d\n"
                             "ik root.reach bones root.arm target root.hand mix 0.5\n"
                             "event step\n"
                             "skin default\n"
                             "attachment root.a.box boundingbox\n"
                             "vertices 0 0 4 0 4 4\n"
                             "end\n"
                             "attachment root.a.other boundingbox\n"
                             "vertices 0 0 2 0 2 2\n"
                             "end\n"
                             "end\n";

// the whole text of the check read into its skeleton. 1 where it reads
static int text_read(void)
{
    Reddo2dSkeletonCounts counts;
    unsigned int line = 0u;
    if ((EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = s_text, .length = s_length,
                    .counts_out = &counts) != REDDO2D_READ) ||
        (EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts) > EMBED_SIZEOF(s_cell)))
    {
        return 0;
    }
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = s_cell, .skeleton = &s_skeleton);
    return EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = s_text, .length = s_length,
                      .skeleton = &s_skeleton, .owner = g_view_owner, .line_out = &line) == REDDO2D_READ;
}

// the numbers of the pose now into `numbers`: its bones, its slots, its draw order, its constraint and its vertices
static void pose_kept(float *numbers)
{
    unsigned int at = 0u;
    for (unsigned int bone = 0u; bone < s_skeleton.count.bones; bone += 1u)
    {
        const Reddo2dPoseValues *const local = &s_pose.bones[bone].local;
        const float values[8] = {local->x,       local->y,       local->rotation, local->scale_x,
                                 local->scale_y, local->shear_x, local->shear_y,  (float)local->inherit};
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &numbers[at], .src = values, .bytes = EMBED_SIZEOF(values));
        at += 8u;
    }
    for (unsigned int slot = 0u; slot < s_skeleton.count.slots; slot += 1u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &numbers[at], .src = s_pose.slots[slot].color,
                   .bytes = 4u * EMBED_SIZEOF(float));
        // the places of an attachment and of a `slot` are a few, and a float holds them whole
        numbers[at + 4u] = (float)s_pose.slots[slot].attachment;
        numbers[at + 5u] = (float)s_pose.order[slot];
        at += 6u;
    }
    for (unsigned int value = 0u; value < 5u; value += 1u)
    {
        numbers[at + value] = s_pose.constraint[0][REDDO2D_IK_MIX + value];
    }
    static Reddo2dEditVertices s_vertices;
    const int taken = EMBED_CALL(reddo2d_edit.vertices_taken, Reddo2dEditCfg, .pose_read = &s_pose, .slot = 0u,
                                 .vertices_out = &s_vertices);
    for (unsigned int number = 0u; taken && (number < 6u); number += 1u)
    {
        numbers[at + 5u + number] = s_vertices.world[number];
    }
}

// the pose of the animation at each time of the check into `walk`
static void poses_walked(float walk[CHECK_TIMES][CHECK_NUMBERS])
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = walk, .val = 0, .bytes = EMBED_SIZEOF(s_before));
    for (unsigned int time = 0u; time < CHECK_TIMES; time += 1u)
    {
        EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = &s_skeleton, .pose = &s_pose, .skin = 0u);
        EMBED_CALL(reddo2d_pose.animated, Reddo2dPoseCfg, .pose = &s_pose, .animation = 0u,
                   .time = (double)time / 100.0);
        EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = &s_pose);
        pose_kept(walk[time]);
    }
}

// the byte of the line `line` of the text of the check from 1
static unsigned int line_byte(unsigned int line)
{
    unsigned int at = 0u;
    for (unsigned int passed = 1u; (passed < line) && (at < s_length); passed += 1u)
    {
        const char *const next =
            EMBED_CALL(memor.chr, MemoriaCfg, .src = s_text + at, .val = '\n', .bytes = s_length - at);
        // the line end lies inside the text of the check
        at = (next != EMBED_NULL) ? (unsigned int)(next - s_text) + 1u : s_length;
    }
    return at;
}

// the head of the check and `animations` as the text of the check, read. 1 where it reads
static int begun(const char *animations)
{
    VerbaLinea line = mmgr_line_over(s_text, EMBED_SIZEOF(s_text));
    mmgr_line_put(&line, s_head);
    mmgr_line_put(&line, animations);
    // a text of the check is under CHECK_TEXT
    s_length = (unsigned int)mmgr_line_finish(&line);
    return text_read();
}

// Whether Clean Up in the tables `tables` gave the skeleton of the check, which reads from the new text. The tables
// keep the lines of the text before it, and thus they take the new lines first
static int tables_same(Reddo2dSkeleton *tables)
{
    if ((tables->count.keys != s_skeleton.count.keys) || (tables->count.animations != s_skeleton.count.animations))
    {
        return 0;
    }
    for (unsigned int at = 0u; at < tables->count.animations; at += 1u)
    {
        tables->animations[at].line = s_skeleton.animations[at].line;
        tables->animations[at].end_line = s_skeleton.animations[at].end_line;
    }
    for (unsigned int at = 0u; at < tables->count.keys; at += 1u)
    {
        tables->keys[at].line = s_skeleton.keys[at].line;
    }
    return skeleton_same(tables, &s_skeleton);
}

// Clean Up of the animations with a bit in `animations`, put into the text of the check. The count of the keys that
// went, or REDDO2D_NONE where the new text does not read
static unsigned int cleaned(unsigned long long animations)
{
    static char s_change[CHECK_TEXT];
    static char s_asked[CHECK_TEXT];
    static char s_whole[CHECK_TEXT];
    static unsigned char s_keys[CHECK_TEXT];
    static PlatformArray s_own;
    static double s_tables[PIECES_CELL_DOUBLES];
    Reddo2dSkeleton tables;
    EMBED_CALL(reddo2d_skeleton.copied, Reddo2dSkeletonCfg, .skeleton_read = &s_skeleton, .cell = s_tables,
               .skeleton = &tables);
    const int swept =
        EMBED_CALL(reddo2d_dopesheet_clean.cleaned, Reddo2dDopesheetCfg, .skeleton = &tables, .owner = g_view_owner);
    const unsigned long long picks[REDDO2D_ANIMATIONS / 64u] = {animations};
    unsigned int places[2] = {0u, 0u};
    unsigned int given = 0u;
    const PiecesLines lines = {.text = s_text, .length = s_length, .given = &given};
    VerbaLinea out = mmgr_line_over(s_change, EMBED_SIZEOF(s_change));
    VerbaLinea own;
    pieces_out_begun(&own, s_asked, EMBED_SIZEOF(s_asked));
    const unsigned int gone = EMBED_CALL(reddo2d_dopesheet_clean.unused, Reddo2dDopesheetCfg,
                                         .skeleton_read = &s_skeleton, .animations_read = picks, .unused_out = s_keys);
    PlatformArray *const pieces = pieces_begun();
    platform_array_begun(&s_own, EMBED_SIZEOF(Reddo2dSkeletonPiece), platform_owner_place(g_view_owner),
                         PLATFORM_TIER_MOVABLE);
    // the same Clean Up from the lines that it asks for
    const int asked = EMBED_CALL(reddo2d_edit_tree.cleaned, Reddo2dEditTreeCfg, .skeleton_read = &s_skeleton,
                                 .animations_read = picks, .lines = pieces_line_read, .context = &lines, .out = &own,
                                 .places_out = places, .pieces_out = &s_own, .owner = g_view_owner);
    const int made = EMBED_CALL(reddo2d_edit_tree.cleaned, Reddo2dEditTreeCfg, .skeleton_read = &s_skeleton,
                                .animations_read = picks, .text = s_text, .length = s_length, .out = &out,
                                .places_out = places, .pieces_out = pieces, .owner = g_view_owner);
    const int same = (asked == made) && (!made || pieces_same(pieces, s_change, &s_own, s_asked));
    platform_array_ended(&s_own);
    if (!same || (made != (gone != 0u)))
    {
        return REDDO2D_NONE;
    }
    if (gone == 0u)
    {
        return (out.at == 0u) ? 0u : REDDO2D_NONE;
    }
    VerbaLinea all = mmgr_line_over(s_whole, EMBED_SIZEOF(s_whole));
    const unsigned int to = line_byte(places[1]);
    (void)mmgr_line_put_n(&all, s_text, line_byte(places[0]));
    (void)mmgr_line_put_n(&all, s_change, out.at);
    (void)mmgr_line_put_n(&all, s_text + to, s_length - to);
    (void)mmgr_line_finish(&all);
    cli_check(pieces_follow(pieces, s_text, s_length, s_change, s_whole, REDDO2D_PIECES_GO),
              "the pieces put into the skeleton give that of the new text");
    // the new text is no longer than the text of the check
    s_length = (unsigned int)all.at;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_text, .src = s_whole, .bytes = s_length);
    const int read = text_read();
    // the call on the tables goes over each animation
    cli_check((animations != ~0ULL) || (swept && read && tables_same(&tables)),
              "Clean Up of the tables gives the keys of the new text");
    return read ? gone : REDDO2D_NONE;
}

// Clean Up of `before`. 1 where `after` stands in its place, `gone` keys went, each pose stays, and a second Clean Up
// finds no key
static int case_checked(const char *before, const char *after, unsigned int gone)
{
    if (!begun(before))
    {
        return 0;
    }
    const double duration = s_skeleton.animations[0].duration;
    poses_walked(s_before);
    const unsigned int went = cleaned(~0ULL);
    if (went != gone)
    {
        return 0;
    }
    poses_walked(s_after);
    const embed_word head = EMBED_SIZEOF(s_head) - 1u;
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = after, .cap = CHECK_TEXT);
    return ((s_length - head) == length) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_text + head, .other = after, .bytes = length) == 0) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_before, .other = s_after, .bytes = EMBED_SIZEOF(s_before)) ==
            0) &&
           (s_skeleton.animations[0].duration == duration) && (cleaned(~0ULL) == 0u);
}

// the keys of a bone: the same value in sequence, the setup pose, the curves, and one key for the time
static void bones_checked(void)
{
    cli_check(case_checked("animation go\ntime 0\nroot.arm.rotate(deg 10)\ntime 0.5\nroot.arm.rotate(deg 10)\ntime 1\n"
                           "root.arm.rotate(deg 10)\ntime 1.5\nroot.arm.rotate(deg 40)\nend\n",
                           "animation go\ntime 0\nroot.arm.rotate(deg 10)\ntime 1\nroot.arm.rotate(deg 10)\n"
                           "time 1.5\nroot.arm.rotate(deg 40)\nend\n",
                           1u),
              "a key between two keys of its value goes, and the one before a change stays");
    cli_check(case_checked("animation go\ntime 0\nroot.arm.rotate(deg 0)\nroot.arm.scale(1 1)\ntime 0.5\n"
                           "root.arm.rotate(deg 0)\nroot.arm.translate(px 0 0)\ntime 1\nroot.arm.rotate(deg 40)\nend\n",
                           "animation go\ntime 0.5\nroot.arm.rotate(deg 0)\ntime 1\nroot.arm.rotate(deg 40)\nend\n",
                           3u),
              "a first key with the setup pose goes, and so does a timeline of the setup pose alone");
    cli_check(case_checked("animation go\ntime 0\nroot.arm.rotate(deg 10)\ntime 1\nroot.arm.rotate(deg 10)\ntime 2\n"
                           "root.arm.rotate(deg 10)\nend\n",
                           "animation go\ntime 0\nroot.arm.rotate(deg 10)\ntime 2\nroot.arm.rotate(deg 10)\nend\n", 1u),
              "one key at the end keeps the time of the animation");
    cli_check(case_checked("animation go\ntime 0\nroot.arm.rotate(deg 0)\nroot.arm.scale(1 1)\ntime 1\n"
                           "root.arm.rotate(deg 0)\nroot.arm.scale(1 1)\nevent step\nend\n",
                           "animation go\ntime 1\nevent step\nend\n", 4u),
              "an event stays and keeps the time");
    cli_check(case_checked("animation go\ntime 0 curve stepped\nroot.arm.rotate(deg 10)\ntime 0.5 curve stepped\n"
                           "root.arm.rotate(deg 10)\ntime 1\nroot.arm.rotate(deg 40)\nend\n",
                           "animation go\ntime 0 curve stepped\nroot.arm.rotate(deg 10)\ntime 1\n"
                           "root.arm.rotate(deg 40)\nend\n",
                           1u),
              "a stepped key with the value before it goes, also before a change");
    cli_check(case_checked("animation go\ntime 0\nroot.arm.rotate(deg 10)\ntime 0.5 curve stepped\n"
                           "root.arm.rotate(deg 10)\ntime 1\nroot.arm.rotate(deg 40)\nend\n",
                           "animation go\ntime 0\nroot.arm.rotate(deg 10)\ntime 0.5 curve stepped\n"
                           "root.arm.rotate(deg 10)\ntime 1\nroot.arm.rotate(deg 40)\nend\n",
                           0u),
              "a stepped key after a linear one stays where the value changes after it");
    cli_check(case_checked("animation go\ntime 0\nroot.arm.rotate(deg 10) curve bezier 0.1 30 0.4 30\ntime 0.5\n"
                           "root.arm.rotate(deg 10) curve bezier 0.6 10 0.9 10\ntime 1\nroot.arm.rotate(deg 10)\n"
                           "time 2\nroot.arm.rotate(deg 5)\nend\n",
                           "animation go\ntime 0\nroot.arm.rotate(deg 10) curve bezier 0.1 30 0.4 30\ntime 0.5\n"
                           "root.arm.rotate(deg 10) curve bezier 0.6 10 0.9 10\ntime 1\nroot.arm.rotate(deg 10)\n"
                           "time 2\nroot.arm.rotate(deg 5)\nend\n",
                           0u),
              "two keys of one value stay where the handles make a curve");
    cli_check(case_checked("animation go\ntime 0\nroot.arm.translate(px 3 0)\nroot.arm.translatex(px 0)\ntime 1\n"
                           "root.arm.translate(px 5 0)\nend\n",
                           "animation go\ntime 0\nroot.arm.translate(px 3 0)\nroot.arm.translatex(px 0)\ntime 1\n"
                           "root.arm.translate(px 5 0)\nend\n",
                           0u),
              "a key of the setup pose stays where it hides another timeline");
    cli_check(case_checked("animation go layered true\ntime 0\nroot.arm.rotate(deg 0)\ntime 0.5\n"
                           "root.arm.rotate(deg 0)\ntime 1\nroot.arm.rotate(deg 0)\nroot.a.alpha(1)\nend\n",
                           "animation go layered true\ntime 0\nroot.arm.rotate(deg 0)\ntime 1\nroot.a.alpha(1)\nend\n",
                           2u),
              "a layered animation keeps the first key of each timeline");
}

// the keys of a `slot`, a constraint and the draw order, and the vertices of a deform
static void slots_checked(void)
{
    cli_check(case_checked("animation go\ntime 0\nroot.a.attachment(box)\nroot.a.rgba(ff0000ff)\ntime 0.5\n"
                           "root.a.attachment(other)\nroot.a.rgba(00ff00ff)\ntime 1\nroot.a.attachment(other)\n"
                           "root.a.rgba(00ff00ff)\ntime 1.5\nroot.a.attachment()\nroot.a.rgba(0000ffff)\nend\n",
                           "animation go\ntime 0\nroot.a.rgba(ff0000ff)\ntime 0.5\nroot.a.attachment(other)\n"
                           "root.a.rgba(00ff00ff)\ntime 1\nroot.a.rgba(00ff00ff)\ntime 1.5\nroot.a.attachment()\n"
                           "root.a.rgba(0000ffff)\nend\n",
                           2u),
              "an attachment key goes where the slot shows that attachment, and a color key as one of a bone");
    cli_check(case_checked("animation go\ntime 0\nroot.a.deform(box)\ntime 0.5\nroot.a.deform(box offset 2)\n"
                           "vertices 1 1\ntime 1\nroot.a.deform(box offset 1)\nvertices 0 1 1\ntime 1.5\n"
                           "root.a.deform(box offset 2)\nvertices 1 1\nend\n",
                           "animation go\ntime 0\nroot.a.deform(box)\ntime 0.5\nroot.a.deform(box offset 2)\n"
                           "vertices 1 1\ntime 1.5\nroot.a.deform(box offset 2)\nvertices 1 1\nend\n",
                           1u),
              "a deform key goes with its vertices, and an offset of 0 counts as none");
    cli_check(case_checked("animation go\ntime 0\nroot.a.draworder(1)\ntime 0.5\nroot.a.draworder(1)\n"
                           "root.arm.rotate(deg 5)\ntime 1\nroot.b.draworder(-1)\ntime 1.5\nroot.d.draworder(-2)\n"
                           "time 2\nroot.arm.rotate(deg 5)\nend\n",
                           "animation go\ntime 0\nroot.a.draworder(1)\ntime 0.5\nroot.arm.rotate(deg 5)\ntime 1.5\n"
                           "root.d.draworder(-2)\ntime 2\nroot.arm.rotate(deg 5)\nend\n",
                           2u),
              "the draw order keys of a time go where they give the order before them");
    cli_check(case_checked("animation go\ntime 0\ndraworder root.b root.a\ntime 0.5\ndraworder root.b root.a\n"
                           "root.arm.rotate(deg 5)\ntime 1\ndraworder root.a root.b\ntime 2\n"
                           "root.arm.rotate(deg 5)\nend\n",
                           "animation go\ntime 0\ndraworder root.b root.a\ntime 0.5\nroot.arm.rotate(deg 5)\n"
                           "time 1\ndraworder root.a root.b\ntime 2\nroot.arm.rotate(deg 5)\nend\n",
                           1u),
              "a key of a folder goes where it gives the order of the key before it");
    cli_check(case_checked("animation go\ntime 0\nroot.reach.mix(0.5)\nroot.arm.inherit(normal)\ntime 0.5\n"
                           "root.reach.mix(0.5)\ntime 1\nroot.reach.mix(1)\nroot.arm.inherit(noScale)\ntime 1.5\n"
                           "root.arm.inherit(noScale)\nroot.reach.mix(1)\nend\n",
                           "animation go\ntime 0.5\nroot.reach.mix(0.5)\ntime 1\nroot.reach.mix(1)\n"
                           "root.arm.inherit(noScale)\ntime 1.5\nroot.reach.mix(1)\nend\n",
                           3u) ||
                  case_checked("animation go\ntime 0\nroot.reach.mix(0.5)\nroot.arm.inherit(normal)\ntime 0.5\n"
                               "root.reach.mix(0.5)\ntime 1\nroot.reach.mix(1)\nroot.arm.inherit(noScale)\ntime 1.5\n"
                               "root.arm.inherit(noScale)\nroot.reach.mix(1)\nend\n",
                               "animation go\ntime 0.5\nroot.reach.mix(0.5)\ntime 1\nroot.reach.mix(1)\n"
                               "root.arm.inherit(noScale)\ntime 1.5\nroot.arm.inherit(noScale)\nend\n",
                               3u),
              "the keys of an ik and of an inherit go as the others do");
}

// Clean Up of two of three animations as one run of the text, with the animation between them as it was
static void several_checked(void)
{
#define CHECK_TWICE "time 0\nroot.arm.rotate(deg 0)\ntime 1\nroot.arm.rotate(deg 5)\ntime 2\nroot.arm.rotate(deg 5)\n"
#define CHECK_ONCE "time 0\nroot.arm.rotate(deg 0)\ntime 1\nroot.arm.rotate(deg 5)\n"
    const int read = begun("animation one\n" CHECK_ONCE "root.arm.scale(1 1)\nend\nanimation two\n" CHECK_ONCE
                           "root.arm.scale(1 1)\nend\nanimation three\n" CHECK_ONCE "root.arm.scale(1 1)\nend\n");
    const unsigned int gone = read ? cleaned(5ULL) : REDDO2D_NONE;
    static const char s_wanted[] = "animation one\n" CHECK_ONCE "end\nanimation two\n" CHECK_ONCE
                                   "root.arm.scale(1 1)\nend\nanimation three\n" CHECK_ONCE "end\n";
    const embed_word head = EMBED_SIZEOF(s_head) - 1u;
    cli_check((gone == 2u) && ((s_length - head) == (EMBED_SIZEOF(s_wanted) - 1u)) &&
                  (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_text + head, .other = s_wanted,
                              .bytes = EMBED_SIZEOF(s_wanted) - 1u) == 0),
              "Clean Up of two animations is one run, and the animation between them stays");
    cli_check(begun("animation still\nend\n") && (cleaned(1ULL) == 0u),
              "an animation with no key has nothing to clean");
    cli_check(!begun("animation go layered often\nend\n") && !begun("animation go layered\nend\n") &&
                  begun("animation go start 0 layered false\nend\n") && (s_skeleton.animations[0].layered == 0u) &&
                  begun("animation go layered true start 0\nend\n") && (s_skeleton.animations[0].layered == 1u),
              "an animation takes layered with true or false, before or after its start");
}

// 1 where the text `before` at the fps `fps` is the text `after`
static int rated_as(const char *before, double fps, const char *after)
{
    static char s_out[CHECK_TEXT];
    s_length = (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = before, .cap = CHECK_TEXT);
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_text, .src = before, .cap = CHECK_TEXT);
    VerbaLinea out = mmgr_line_over(s_out, EMBED_SIZEOF(s_out));
    unsigned int lines[2] = {0u, 0u};
    const int made =
        text_read() && EMBED_CALL(reddo2d_dopesheet_rate.rated, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton,
                                  .text = s_text, .length = s_length, .fps = fps, .out = &out, .lines_out = lines);
    (void)mmgr_line_finish(&out);
    return made && (lines[0] == 1u) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_out, .other = after, .cap = CHECK_TEXT);
}

static unsigned int placed_at(double seconds, double fps)
{
    return EMBED_CALL(reddo2d_dopesheet_rate.placed, Reddo2dDopesheetCfg, .seconds = seconds, .fps = fps);
}

// The place of a time in parts of a frame. A time of three places close to a frame has the place of that frame
static void placed_checked(void)
{
    cli_check((placed_at(0.0, 30.0) == 0u) && (placed_at(-1.0, 30.0) == 0u) && (placed_at(1.0, 30.0) == 3000u) &&
                  (placed_at(0.333, 30.0) == 1000u) && (placed_at(0.0167, 60.0) == 100u) &&
                  (placed_at(0.017, 60.0) == 100u),
              "a time that a text rounds has the place of its frame");
    cli_check((placed_at(1.0003, 30.0) == 3001u) && (placed_at(0.5002, 60.0) == 3001u) &&
                  (placed_at(0.325, 10.0) == 325u),
              "a time between two frames has a place between them");
}

// Timeline FPS: each key stays on its frame, and the handles of a bezier keep their places between the keys
static void rate_checked(void)
{
    static const char s_tens[] = "skeleton c\n"
                                 "fps 10\n"
                                 "bone root\n"
                                 "animation nod start 0.1\n"
                                 "  time 0\n"
                                 "root.rotate(deg 0) curve bezier 0.1 0 0.2 40 automatic\n"
                                 "time 0.3 curve bezier 0.25 0 0.75 1\n"
                                 "root.rotate(deg 40)\n"
                                 "time 0.45\n"
                                 "root.rotate(deg 0)\n"
                                 "end\n";
    static const char s_twenties[] = "skeleton c\n"
                                     "fps 20\n"
                                     "bone root\n"
                                     "animation nod start 0.05\n"
                                     "  time 0\n"
                                     "root.rotate(deg 0) curve bezier 0.05 0 0.1 40 automatic\n"
                                     "time 0.15 curve bezier 0.25 0 0.75 1\n"
                                     "root.rotate(deg 40)\n"
                                     "time 0.225\n"
                                     "root.rotate(deg 0)\n"
                                     "end\n";
    cli_check(rated_as(s_tens, 20.0, s_twenties), "each time of the text goes with the fps, and each share stays");
    cli_check(rated_as(s_twenties, 10.0, s_tens), "the fps before gives the text before");
    cli_check(rated_as("skeleton c\nbone root\nanimation nod\ntime 0.1\nroot.rotate(deg 0)\nend\n", 15.0,
                       "skeleton c\nfps 15\nbone root\nanimation nod\ntime 0.2\nroot.rotate(deg 0)\nend\n"),
              "a text with no fps has 30, and takes the statement");
    cli_check(rated_as("skeleton c\nfps 30\nbone root\nanimation nod\ntime 0.033\nroot.rotate(deg 0)\nend\n", 10.0,
                       "skeleton c\nfps 10\nbone root\nanimation nod\ntime 0.1\nroot.rotate(deg 0)\nend\n"),
              "a rounded time goes to its whole frame");
    cli_check(!rated_as(s_tens, 0.0, s_tens), "an fps of 0 is a refusal");
}

// Stepped: a pose between two keys holds the first of them, with a curve of its own too
static void stepped_checked(void)
{
    static const char s_nod[] = "skeleton c\n"
                                "fps 10\n"
                                "bone root\n"
                                "animation nod\n"
                                "time 0\n"
                                "root.rotate(deg 10) curve bezier 0.1 10 0.2 40\n"
                                "root.translate(px 4 0)\n"
                                "time 0.4\n"
                                "root.rotate(deg 40)\n"
                                "root.translate(px 8 0)\n"
                                "end\n";
    s_length = (unsigned int)EMBED_SIZEOF(s_nod) - 1u;
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_text, .src = s_nod, .cap = CHECK_TEXT);
    const int read = text_read();
    float turns[3] = {0.0f, 0.0f, 0.0f};
    float places[3] = {0.0f, 0.0f, 0.0f};
    const double times[3] = {0.2, 0.2, 0.4};
    for (unsigned int at = 0u; read && (at < 3u); at += 1u)
    {
        EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = &s_skeleton, .pose = &s_pose,
                   .skin = REDDO2D_NONE);
        EMBED_CALL(reddo2d_pose.animated, Reddo2dPoseCfg, .pose = &s_pose, .animation = 0u, .time = times[at],
                   .stepped = (at > 0u) ? 1u : 0u);
        turns[at] = s_pose.bones[0].local.rotation;
        places[at] = s_pose.bones[0].local.x;
    }
    cli_check(read && (turns[0] > 10.0f) && (places[0] == 6.0f), "a pose between two keys takes a part of each");
    cli_check((turns[1] == 10.0f) && (places[1] == 4.0f) && (turns[2] == 40.0f) && (places[2] == 8.0f),
              "with `stepped` each key holds up to the next one");
}

// 1 where a line joins the key `at` of the animation to the key `next`
static int joined(unsigned int at, unsigned int next)
{
    return EMBED_CALL(reddo2d_dopesheet_clean.joined, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton,
                      .from_read = &s_skeleton.keys[at], .to_read = &s_skeleton.keys[next]);
}

// A line joins two keys where the pose changes from the one to the other
static void joined_checked(void)
{
    static const char s_joins[] = "animation nod\n"
                                  "time 0\n"
                                  "root.rotate(deg 10)\n"
                                  "root.a.attachment(box)\n"
                                  "time 1\n"
                                  "root.rotate(deg 10)\n"
                                  "root.a.attachment(box)\n"
                                  "time 2\n"
                                  "root.rotate(deg 40)\n"
                                  "end\n";
    const unsigned int head = (unsigned int)EMBED_SIZEOF(s_head) - 1u;
    s_length = head + (unsigned int)EMBED_SIZEOF(s_joins) - 1u;
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_text, .src = s_head, .cap = CHECK_TEXT);
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_text + head, .src = s_joins, .cap = CHECK_TEXT - head);
    const int read = text_read();
    unsigned int turns[3] = {0u};
    unsigned int shows[2] = {0u};
    unsigned int turn = 0u;
    unsigned int show = 0u;
    for (unsigned int at = 0u; read && (at < s_skeleton.count.keys); at += 1u)
    {
        const unsigned int timeline = s_skeleton.keys[at].timeline;
        if ((timeline == REDDO2D_TIMELINE_ROTATE) && (turn < 3u))
        {
            turns[turn] = at;
            turn += 1u;
        }
        if ((timeline == REDDO2D_TIMELINE_ATTACHMENT) && (show < 2u))
        {
            shows[show] = at;
            show += 1u;
        }
    }
    cli_check(read && (turn == 3u) && (show == 2u), "the keys of the joins read");
    cli_check(!joined(turns[0], turns[1]) && joined(turns[1], turns[2]),
              "a line joins two keys with two values, and no line joins two keys with one value");
    cli_check(!joined(shows[0], shows[1]), "no line joins keys that have no transition");
}

int program_main(int count, char **words)
{
    (void)count;
    (void)words;
    bones_checked();
    slots_checked();
    several_checked();
    placed_checked();
    rate_checked();
    stepped_checked();
    joined_checked();
    cli_check((s_pieces_put != 0u) && (s_pieces_left == 0u), "no Clean Up needs a read of the whole text");
    return cli_on_check();
}
