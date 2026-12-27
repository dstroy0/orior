// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_change_test.c: the check of the changes of the setup of a skeleton, with no editor. Each check puts the run
// of a change into a text, and it compares the text after the change
#include "../../../../../includes/platform/platform.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_change.h"
#include "../../../../../ui/r2d/skeleton/skeleton_skin_copy.h"
#include "../cli/cli_check.h"
#include "skeleton_lines_check.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the bytes of a text of this check at most
#define TEXT_BYTES 1024u

void r2d_said(const R2dCfg *args)
{
    cli_check(0, args->text);
}

int r2d_refused(const R2dCfg *args)
{
    cli_check(0, args->text);
    return 1;
}

static const char s_bones[] =
    "skeleton o\nfps 30\nbone root\nbone root.arm x 4\nslot root.arm.hand attachment fist\n"
    "skin default\nattachment root.arm.hand.fist region\nrect 0 0 4 4 color ffffffff\nend\nend\n";
static const char s_plays[] = "skeleton o\nfps 30\nbone root\nanimation walk\ntime 0\nroot.rotate(deg 0)\ntime 0.1\n"
                              "root.rotate(deg 0)\nend\nanimation run\ntime 0\nroot.rotate(deg 5)\nend\n";

// the text after the last change
static char s_made[TEXT_BYTES];

// the count of the bytes of `text`
static embed_word text_length(const char *text)
{
    return EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = TEXT_BYTES);
}

// The change `use` of `context` made from the text `text`, and its run put into the text after the change. The answer
// is the line that the cursor takes, 0 for no change
static unsigned int changed(const char *text, void (*use)(const Reddo2dSkeleton *skeleton, void *context),
                            void *context, R2dSkeletonRun *run)
{
    R2dSkeletonRunUse used = {.use = use, .context = context, .run = run, .owner = g_view_owner};
    s_made[0] = '\0';
    run->key = text;
    run->lines = text_lines;
    run->total = lines_total(text);
    r2d_skeleton_run_used(&(EachTextLengthCfg){.text = text, .length = text_length(text), .context = &used});
    if (used.read && (run->line != 0u) && (run->pieces.count != 0ULL))
    {
        VerbaLinea out = mmgr_line_over(s_made, EMBED_SIZEOF(s_made));
        lines_pieces_put(run, text, &out);
        (void)mmgr_line_finish(&out);
    }
    else if (used.read && (run->line != 0u))
    {
        const char *ends[2];
        for (unsigned int at = 0u; at < 2u; at += 1u)
        {
            const char *walk = text;
            for (unsigned long long line = 0ULL; line < run->ends[at].line; line += 1ULL)
            {
                walk = (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = walk, .val = '\n',
                                                .bytes = text_length(walk)) +
                       1;
            }
            // each character of these texts has one byte, and a column is thus a count of bytes
            ends[at] = walk + run->ends[at].col;
        }
        VerbaLinea out = mmgr_line_over(s_made, EMBED_SIZEOF(s_made));
        // the ends of a run are in the text, the first one before the last
        (void)mmgr_line_put_n(&out, text, (embed_word)(ends[0] - text));
        (void)mmgr_line_put_n(&out, run->cell, run->bytes);
        (void)mmgr_line_put(&out, ends[1]);
        (void)mmgr_line_finish(&out);
    }
    EMBED_CALL(r2d_skeleton_run.ended, R2dSkeletonRunCfg, .run = run);
    if (run->cell != EMBED_NULL)
    {
        g_platform_guard->buf_release(run->cell, g_view_owner);
        run->cell = EMBED_NULL;
    }
    return run->line;
}

// 1 where the text after the last change holds `part`
static int made_has(const char *part)
{
    return EMBED_CALL(cellul.has, CatenaFinitaCfg, .src = s_made, .cap = EMBED_SIZEOF(s_made), .other = part,
                      .other_len = text_length(part)) != EMBED_FALSE;
}

static void blocks_checked(void)
{
    R2dSkeletonChangeBlock skin = {.slot = REDDO2D_NONE, .block_made = reddo2d_edit.skin_made};
    const unsigned int line = changed(s_bones, r2d_skeleton_change.block, &skin, &skin.run);
    cli_check((line != 0u) && made_has("\nskin skin"), "a block of a new skin goes into the text");
    R2dSkeletonChangeBlock open = {.slot = REDDO2D_NONE, .block_made = reddo2d_edit_animation.made};
    cli_check((changed("skeleton o\nbone root", r2d_skeleton_change.block, &open, &open.run) == 3u) &&
                  made_has("bone root\nanimation "),
              "a text with no line break at its end takes one before the block");
}

static void words_checked(void)
{
    R2dSkeletonChangeWord none = {.slot = 0u, .attachment = REDDO2D_NONE};
    cli_check((changed(s_bones, r2d_skeleton_change.word, &none, &none.run) == 5u) &&
                  made_has("\nslot root.arm.hand\nskin default"),
              "a slot with no attachment loses the key");
    R2dSkeletonChangeWord blend = {.slot = 0u, .attachment = REDDO2D_NONE, .key_word = "blend", .word = "screen"};
    cli_check((changed(s_bones, r2d_skeleton_change.word, &blend, &blend.run) == 5u) && made_has(" blend screen\n"),
              "a key of a slot takes its word");
    R2dSkeletonChangeWord line = {
        .slot = REDDO2D_NONE, .attachment = REDDO2D_NONE, .key_word = "length", .word = "9", .line = 4u};
    cli_check((changed(s_bones, r2d_skeleton_change.word, &line, &line.run) == 4u) &&
                  made_has("\nbone root.arm x 4 length 9\nslot"),
              "a line takes the key in place of a slot");
    R2dSkeletonChangeWord past = {.slot = 7u, .attachment = REDDO2D_NONE};
    cli_check(changed(s_bones, r2d_skeleton_change.word, &past, &past.run) == 0u,
              "a slot past the table changes nothing");
}

static void bones_checked(void)
{
    static R2dSkeletonBonesSet s_set;
    s_set.line = 4u;
    s_set.count = 1u;
    s_set.bones[0] = 1u;
    s_set.values[0] = (Reddo2dPoseValues){.x = 7.0f, .scale_x = 1.0f, .scale_y = 1.0f};
    s_set.changed[0] = REDDO2D_EDIT_BIT(REDDO2D_BONE_X);
    R2dSkeletonChangeBones bones = {.set = &s_set};
    cli_check((changed(s_bones, r2d_skeleton_change.bones, &bones, &bones.run) == 4u) &&
                  made_has("\nbone root\nbone root.arm x 7\nslot"),
              "a bone takes its new value on its line");
    R2dSkeletonChangeAttachment box = {.type = REDDO2D_ATTACHMENT_BOUNDINGBOX, .slot = REDDO2D_NONE, .bone = 0u};
    cli_check((changed(s_bones, r2d_skeleton_change.attachment, &box, &box.run) != 0u) && made_has(" boundingbox"),
              "a new attachment goes into the text");
    R2dSkeletonChangeAttachment linked = {.type = REDDO2D_ATTACHMENT_LINKEDMESH, .line = 3u};
    cli_check(changed(s_bones, r2d_skeleton_change.attachment, &linked, &linked.run) == 0u,
              "a linked mesh with no mesh changes nothing");
}

static void animations_checked(void)
{
    const unsigned int nodes[2] = {REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_ANIMATION, 0u),
                                   REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_ANIMATION, 1u)};
    R2dSkeletonChangeNodes both = {.nodes = nodes, .count = 2u, .lead = nodes[1]};
    cli_check((changed(s_plays, r2d_skeleton_change.layered, &both, &both.run) == 4u) &&
                  made_has("animation walk layered true\n") && made_has("animation run layered true\ntime 0\n"),
              "each selected animation takes the state of the lead one");
    R2dSkeletonChangeNodes clean = {.nodes = nodes, .count = 1u, .lead = nodes[0]};
    cli_check((changed(s_plays, r2d_skeleton_change.cleaned, &clean, &clean.run) != 0u) &&
                  !made_has("time 0\nroot.rotate(deg 0)") && made_has("time 0.1\nroot.rotate(deg 0)") &&
                  made_has("root.rotate(deg 5)"),
              "Clean Up takes the keys out of the selected animation alone");
    const unsigned int bone = REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, 0u);
    R2dSkeletonChangeNodes other = {.nodes = &bone, .count = 1u, .lead = bone};
    cli_check((changed(s_plays, r2d_skeleton_change.layered, &other, &other.run) == 0u) &&
                  (changed(s_plays, r2d_skeleton_change.cleaned, &other, &other.run) == 0u) &&
                  (changed(s_plays, r2d_skeleton_change.exported, &other, &other.run) == 0u),
              "a node of another kind changes nothing");
}

// `Export` of a skin, its attachment, an attachment of the skin `default` and an animation, in one edit
static void exports_checked(void)
{
    static const char s_dressed[] =
        "skeleton o\nfps 30\nbone root\nslot root.hand attachment fist\nskin default\n"
        "attachment root.hand.fist region path export\nrect 0 0 4 4 color ffffffff\nend\nend\n"
        "skin red bones root\nattachment root.hand.fist region\nrect 0 0 4 4 color ff0000ff\nend\nend\n"
        "animation walk\ntime 0\nroot.rotate(deg 0)\nend\nanimation run export false\ntime 0\n"
        "root.rotate(deg 5)\nend\n";
    const unsigned int nodes[4] = {
        REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_SKIN, 1u), REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_ANIMATION, 0u),
        REDDO2D_SKELETON_PLACE(REDDO2D_NODE_ATTACHMENT, 0u), REDDO2D_SKELETON_PLACE(REDDO2D_NODE_ATTACHMENT, 1u)};
    R2dSkeletonChangeNodes off = {.nodes = nodes, .count = 4u, .lead = nodes[0]};
    cli_check((changed(s_dressed, r2d_skeleton_change.exported, &off, &off.run) == 6u) &&
                  made_has("\nskin default\nattachment root.hand.fist region path export export false\nrect") &&
                  made_has("\nskin red bones root export false\nattachment root.hand.fist region export false\nrect") &&
                  made_has("\nanimation walk export false\ntime 0\n") && made_has("\nanimation run export false\n"),
              "Export goes off for each node of the selection");
    const unsigned int plays[2] = {REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_ANIMATION, 0u),
                                   REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_ANIMATION, 1u)};
    R2dSkeletonChangeNodes on = {.nodes = plays, .count = 2u, .lead = plays[1]};
    cli_check((changed(s_dressed, r2d_skeleton_change.exported, &on, &on.run) != 0u) &&
                  made_has("\nanimation walk\n") && made_has("\nanimation run\n") && !made_has("export false"),
              "Export goes on again with no key in the text");
}

static void numbers_checked(void)
{
    R2dSkeletonChangeRate rate = {.fps = 60.0};
    cli_check((changed(s_plays, r2d_skeleton_change.rate, &rate, &rate.run) != 0u) && made_has("\nfps 60\n"),
              "the text takes the Timeline FPS");
    R2dSkeletonChangeTint tint = {.slot = 0u, .tint = 1u};
    cli_check((changed(s_bones, r2d_skeleton_change.tint, &tint, &tint.run) == 5u) && made_has(" dark "),
              "Tint Black gives the slot its dark color");
    static const char s_two[] = "skeleton o\nbone root\nbone root.a length 4\nbone root.b x 3\n"
                                "transform one bones root.a target root.b\ntransform two bones root.a target root.b\n";
    R2dSkeletonChangeOrder order = {.moved = 1u, .before = 0u};
    cli_check((changed(s_two, r2d_skeleton_change.order, &order, &order.run) == 6u) && made_has(" order "),
              "a constraint goes before another one");
    R2dSkeletonChangeOrder empty = {.moved = REDDO2D_NONE, .before = REDDO2D_NONE};
    cli_check(changed(s_bones, r2d_skeleton_change.order, &empty, &empty.run) == 0u,
              "a skeleton with no constraint has no order");
}

static void keys_checked(void)
{
    R2dSkeletonChangeKeys keys = {
        .count = 2u, .key_word = "color", .picks = {2ULL}, .words = {EMBED_NULL, "112233ff"}, .line = 4u};
    cli_check((changed(s_bones, r2d_skeleton_change.boned, &keys, &keys.run) == 4u) &&
                  made_has("bone root.arm x 4 color 112233ff\n"),
              "a picked bone takes the key");
    R2dSkeletonChangeKeys aged = {.count = 3u, .key_word = "color", .picks = {2ULL}, .words = {EMBED_NULL, "112233ff"}};
    cli_check(changed(s_bones, r2d_skeleton_change.boned, &aged, &aged.run) == 0u,
              "a text with another count of bones takes no key");
    R2dSkeletonChangeKeys tint = {.count = 1u, .key_word = "color", .picks = {1ULL}, .words = {"112233ff"}};
    cli_check((changed(s_bones, r2d_skeleton_change.slotted, &tint, &tint.run) == 5u) && made_has(" color 112233ff"),
              "a picked slot takes the key, and the cursor goes to the first change");
    static const char s_slots[] = "skeleton o\nbone root\nslot root.a\nslot root.b\n";
    const unsigned int order[2] = {1u, 0u};
    R2dSkeletonChangeDrawn drawn = {.slots = 2u, .order = order, .line = 3u};
    cli_check((changed(s_slots, r2d_skeleton_change.drawn, &drawn, &drawn.run) == 3u) &&
                  made_has("slot root.b\nslot root.a\n"),
              "the slots take a new draw order");
    R2dSkeletonChangeDrawn late = {.slots = 3u, .order = order, .line = 3u};
    cli_check(changed(s_slots, r2d_skeleton_change.drawn, &late, &late.run) == 0u,
              "a text with another count of slots keeps its order");

    const Reddo2dPoseValues values = {.x = 7.0f};
    R2dSkeletonChangeLine line = {.values = &values, .changed = REDDO2D_EDIT_BIT(REDDO2D_BONE_X), .line = 3ULL};
    r2d_skeleton_change.stated(&(EachTextLengthCfg){.text = s_bones, .length = text_length(s_bones), .context = &line});
    cli_check(line.differs && (line.units == 17ULL) && (line.length == 17ULL) &&
                  (EMBED_CALL(memor.cmp, MemoriaCfg, .src = line.put, .other = "bone root.arm x 7", .bytes = 17u) == 0),
              "a statement takes its new values");
    const Reddo2dPoseValues same = {.x = 4.0f};
    R2dSkeletonChangeLine stays = {.values = &same, .changed = REDDO2D_EDIT_BIT(REDDO2D_BONE_X), .line = 3ULL};
    r2d_skeleton_change.stated(
        &(EachTextLengthCfg){.text = s_bones, .length = text_length(s_bones), .context = &stays});
    cli_check(!stays.differs, "the same values change no statement");

    static const char s_skins[] = "skeleton o\nbone root\nslot root.a\nskin red\nattachment root.a.box boundingbox\n"
                                  "vertices 0 0 9 0 9 9\nend\nend\n";
    R2dSkeletonSkinCopy copy = {.skin = "red", .options = 15u};
    R2dSkeletonRunUse used = {.use = r2d_skeleton_skin_copy.offered, .context = &copy, .owner = g_view_owner};
    r2d_skeleton_run_used(&(EachTextLengthCfg){.text = s_skins, .length = text_length(s_skins), .context = &used});
    cli_check(used.read && (copy.options == 0u), "a skin with no image and no key has no option");
    cli_check((changed(s_skins, r2d_skeleton_skin_copy.made, &copy, &copy.run) != 0u) && (copy.name[0] != '\0') &&
                  !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = copy.name, .other = "red", .cap = REDDO2D_CHAIN_BYTES),
              "the copy of a skin has a name of its own");
    R2dSkeletonSkinCopy none = {.skin = "blue"};
    cli_check(changed(s_skins, r2d_skeleton_skin_copy.made, &none, &none.run) == 0u,
              "a skin that is not there has no copy");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(1u << 26u);
    blocks_checked();
    words_checked();
    bones_checked();
    animations_checked();
    exports_checked();
    numbers_checked();
    keys_checked();
    return cli_on_check();
}
