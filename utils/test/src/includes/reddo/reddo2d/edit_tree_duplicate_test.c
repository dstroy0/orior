// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_tree_duplicate_test.c: the check of Duplicate of the nodes of the tree. One skeleton has each statement that can
// name another thing. Each case copies some nodes and puts the change into the text, which must read with each copy
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/edit_tree.h"
#include "../../../../../../includes/reddo/reddo2d/statement.h"
#include "../../../ui/cli/cli_check.h"
#include "edit_tree_pieces_check.h"

// the cell of the tables of the check, at the alignment of a double, and the bytes of a text
#define CHECK_CELL_DOUBLES (1u << 16u)
#define CHECK_TEXT 8192u
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;
static char s_text[CHECK_TEXT];
static unsigned int s_length;
// the names of the copies of a case
static char s_names[4][REDDO2D_CHAIN_BYTES];

static const char s_whole[] = "skeleton t\n"
                              "bone root\n"
                              "bone root.arm x 10 length 10 icon arm\n"
                              "bone root.arm.hand x 10 length 10\n"
                              "bone root.goal x 30\n"
                              "slot root.body attachment sheet\n"
                              "slot root.arm.hand.glove attachment glove\n"
                              "slot root.hat attachment hat\n"
                              "slot root.rail attachment rail\n"
                              "ik root.arm.reach bones root.arm root.arm.hand target root.goal\n"
                              "path slide bones root.goal target root.rail\n"
                              "event step string \"step\"\n"
                              "placeholder root.hat.cap\n"
                              "skin default\n"
                              "attachment root.body.sheet mesh path art hull 4 width 20 height 4\n"
                              "uvs 0 0 1 0 1 1 0 1\n"
                              "triangles 0 1 2 0 2 3\n"
                              "bind root.arm 1 0 0 1 10 0\n"
                              "bind root.arm.hand 1 0 0 1 20 0\n"
                              "vertices 1 root.arm -10 0 1 1 root.arm.hand 0 0 1\n"
                              "vertices 1 root.arm.hand 0 4 1 2 root.arm -10 4 0.5 root.arm.hand -20 4 0.5\n"
                              "end\n"
                              "attachment root.body.cut clipping end root.hat\n"
                              "vertices 0 0 4 0 4 4\n"
                              "end\n"
                              "attachment root.rail.rail path\n"
                              "vertices -1 0 0 0 1 0 9 0 10 0 11 0\n"
                              "end\n"
                              "attachment root.hat.hat region width 4 height 4\n"
                              "end\n"
                              "skin red bones root.arm.hand ik root.arm.reach\n"
                              "attachment root.hat.hat region path red-hat width 4 height 4\n"
                              "attachment root.body.copy linkedmesh parent sheet skin default\n"
                              "end\n"
                              "animation walk start 0.5\n"
                              "time 0\n"
                              "root.body.deform(sheet)\n"
                              "vertices 0 1 0 1 0 1 0 1 0 1\n"
                              "root.body.deform(copy skin red)\n"
                              "vertices 0 1\n"
                              "root.rail.draworder(-3)\n"
                              "draworder root.arm.hand.glove root.rail\n"
                              "event step\n"
                              "time 0.5\n"
                              "root.arm.hand.rotate(deg 20) curve stepped\n"
                              "root.arm.reach.mix(1 0 true false false)\n"
                              "root.hat.attachment(hat)\n"
                              "end\n";

// the text of the check read: 1 where it reads
static int taken(void)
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

static unsigned int length_of(const char *text)
{
    // a text of the check is under CHECK_TEXT
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = CHECK_TEXT);
}

static int begun(const char *text)
{
    s_length = length_of(text);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_text, .src = text, .bytes = (embed_word)s_length + 1u);
    return taken();
}

// the byte of the line `line` of the text of the check from 1, or its length for 0
static unsigned int line_byte(unsigned int line)
{
    unsigned int at = 0u;
    for (unsigned int passed = 1u; (line != 0u) && (passed < line) && (at < s_length); passed += 1u)
    {
        at = statement_line(s_text, s_length, at).next;
    }
    return (line != 0u) ? at : s_length;
}

// the place of the thing `name` of the table of names, REDDO2D_NONE for none
static unsigned int named(const char *name)
{
    return EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = &s_skeleton, .name = name);
}

// the attachment `name` of the skin `skin` as a node of the kind `kind`, REDDO2D_NONE for none
static unsigned int attached(const char *name, const char *skin, unsigned int kind)
{
    const unsigned int owner = REDDO2D_SKELETON_INDEX(named(skin));
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u; at < s_skeleton.count.attachments; at += 1u)
    {
        const int same = (s_skeleton.attachments[at].skin == owner) &&
                         (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_skeleton.attachments[at].name, .other = name,
                                     .cap = REDDO2D_CHAIN_BYTES) != EMBED_FALSE);
        found = same ? REDDO2D_SKELETON_PLACE(kind, at) : found;
    }
    return found;
}

// the folder of the copies, and the new folder that takes them, EMBED_NULL for none
static const char *s_folder;
static const char *s_folder_made;

// The `count` nodes at `nodes` copied in the text of the check: 1 where the change goes and the new text reads
static int copied(const unsigned int *nodes, unsigned int count, unsigned int options)
{
    static char s_change[CHECK_TEXT];
    static char s_made[CHECK_TEXT];
    unsigned int places[2] = {0u, 0u};
    VerbaLinea out = mmgr_line_over(s_change, EMBED_SIZEOF(s_change));
    PlatformArray *const pieces = pieces_begun();
    if (!EMBED_CALL(reddo2d_edit_tree.duplicated, Reddo2dEditTreeCfg, .skeleton_read = &s_skeleton, .text = s_text,
                    .length = s_length, .nodes_read = nodes, .names_out = s_names, .nodes = count, .options = options,
                    .folder_read = s_folder, .folder_made = s_folder_made, .out = &out, .places_out = places,
                    .pieces_out = pieces, .owner = g_view_owner))
    {
        return 0;
    }
    const unsigned int to = line_byte(places[1]);
    VerbaLinea all = mmgr_line_over(s_made, EMBED_SIZEOF(s_made));
    (void)mmgr_line_put_n(&all, s_text, line_byte(places[0]));
    (void)mmgr_line_put_n(&all, s_change, out.at);
    (void)mmgr_line_put_n(&all, s_text + to, (embed_word)s_length - to);
    (void)mmgr_line_finish(&all);
    cli_check(pieces_give(pieces, s_text, s_length, s_change, s_made),
              "the pieces of the run alone give the same text");
    cli_check(pieces_follow(pieces, s_text, s_length, s_change, s_made, REDDO2D_PIECES_COME),
              "the pieces put into the skeleton give that of the new text");
    // the same copies from the lines that the edit asks for
    static char s_asked[CHECK_TEXT];
    static PlatformArray s_own;
    unsigned int given = 0u;
    const PiecesLines lines = {.text = s_text, .length = s_length, .given = &given};
    VerbaLinea own;
    pieces_out_begun(&own, s_asked, EMBED_SIZEOF(s_asked));
    platform_array_begun(&s_own, EMBED_SIZEOF(Reddo2dSkeletonPiece), platform_owner_place(g_view_owner),
                         PLATFORM_TIER_MOVABLE);
    cli_check(EMBED_CALL(reddo2d_edit_tree.duplicated, Reddo2dEditTreeCfg, .skeleton_read = &s_skeleton,
                         .lines = pieces_line_read, .context = &lines, .nodes_read = nodes, .names_out = s_names,
                         .nodes = count, .options = options, .folder_read = s_folder, .folder_made = s_folder_made,
                         .out = &own, .places_out = places, .pieces_out = &s_own, .owner = g_view_owner) &&
                  pieces_same(pieces, s_change, &s_own, s_asked),
              "the copies from the lines that the edit asks for have the same pieces");
    platform_array_ended(&s_own);
    return begun(s_made);
}

static int copied_one(unsigned int node, unsigned int options)
{
    return copied(&node, 1u, options);
}

// 1 where the copy of the node `node` has the name `name`
static int copy_is(unsigned int node, const char *name)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_names[node], .other = name, .cap = REDDO2D_CHAIN_BYTES) !=
           EMBED_FALSE;
}

// 1 where the text of the check holds the terminated `part`
static int said(const char *part)
{
    return EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = s_text, .cap = s_length, .other = part,
                      .other_len = length_of(part)) != EMBED_NULL;
}

static void bone_checked(void)
{
    const int ready = begun(s_whole);
    cli_check(ready && copied_one(named("root.arm"), REDDO2D_DUPLICATE_CONSTRAINTS) && copy_is(0u, "root.arm2") &&
                  said("bone root.arm2 x 10 length 10 icon arm\n") && said("bone root.arm2.hand x 10 length 10\n") &&
                  said("slot root.arm2.hand.glove attachment glove\n"),
              "a copy of a bone has the bones and the slots under it");
    cli_check(said("ik root.arm2.reach bones root.arm2 root.arm2.hand target root.goal\n") &&
                  said("skin red bones root.arm.hand root.arm2.hand ik root.arm.reach root.arm2.reach\n"),
              "the copy of a constraint uses the new bones, and the skins have the copies");
    cli_check(said("root.arm.hand.rotate(deg 20) curve stepped\nroot.arm2.hand.rotate(deg 20) curve stepped\n") &&
                  !said("root.arm2.reach.mix"),
              "the keys of the bones have copies, and those of a constraint have none without the option");
    cli_check(said("root.rail.draworder(-4)\n") && !said("root.rail.draworder(-3)\n"),
              "a key of the draw order takes the new slots");
    cli_check(said("draworder root.arm.hand.glove root.arm2.hand.glove root.rail\n"),
              "a key of a folder takes the copy of a slot right over the slot");
    (void)begun(s_whole);
    cli_check(copied_one(named("root.arm"), REDDO2D_DUPLICATE_CONSTRAINTS | REDDO2D_DUPLICATE_KEYS) &&
                  said("root.arm2.reach.mix(1 0 true false false)\n"),
              "with the option, the keys of a constraint have copies");
    (void)begun(s_whole);
    cli_check(copied_one(named("root.arm.reach"), 0u) &&
                  said("ik root.arm.reach2 bones root.arm root.arm.hand target root.goal\n"),
              "a copy of a constraint keeps the bones of its source");
    (void)begun(s_whole);
    cli_check(copied_one(named("root.arm.reach"), REDDO2D_DUPLICATE_BONES) &&
                  said("ik root.arm2.reach bones root.arm2 root.arm2.hand target root.goal2\n") &&
                  said("bone root.goal2 x 30\n"),
              "with the option, the bones and the target of a constraint have copies");
}

static void slot_checked(void)
{
    (void)begun(s_whole);
    const unsigned int nodes[2] = {named("root.body"), named("root.arm")};
    cli_check(copied(nodes, 2u, 0u) && copy_is(0u, "root.body2") && copy_is(1u, "root.arm2") &&
                  said("attachment root.body2.sheet mesh path art hull 4 width 20 height 4\n") &&
                  said("bind root.arm2 1 0 0 1 10 0\nbind root.arm2.hand 1 0 0 1 20 0\n") &&
                  said("vertices 1 root.arm2 -10 0 1 1 root.arm2.hand 0 0 1\n"),
              "the weights of a copy use the new bones");
    cli_check(said("root.body2.deform(sheet)\nvertices 0 1 0 1 0 1 0 1 0 1\n") &&
                  said("root.body2.deform(copy skin red)\nvertices 0 1\n") &&
                  said("attachment root.body2.copy linkedmesh parent sheet skin default\n"),
              "a copy of a slot has the attachments of each skin and their deform keys");
    (void)begun(s_whole);
    const unsigned int under[2] = {named("root.arm"), named("root.arm.hand")};
    cli_check(copied(under, 2u, 0u) && copy_is(0u, "root.arm2") && copy_is(1u, "") && !said("hand2"),
              "a node under a node with a copy takes no copy of its own");
}

static void attachment_checked(void)
{
    (void)begun(s_whole);
    cli_check(copied_one(attached("hat", "red", REDDO2D_NODE_ATTACHMENT), 0u) && copy_is(0u, "hat2") &&
                  said("attachment root.hat.hat2 region path red-hat width 4 height 4\n") &&
                  !said("root.hat.hat2 region width"),
              "a copy of an attachment is in the skin of its source and shows its image");
    (void)begun(s_whole);
    cli_check(copied_one(attached("hat", "default", REDDO2D_NODE_PLACEHOLDER), 0u) &&
                  said("attachment root.hat.hat2 region width 4 height 4 path hat\n") &&
                  said("attachment root.hat.hat2 region path red-hat width 4 height 4\n") &&
                  said("slot root.hat attachment hat\n") && !said("(hat2)"),
              "a copy of a placeholder is in each skin, and no slot and no key shows it");
    (void)begun(s_whole);
    const unsigned int sheet = attached("sheet", "default", REDDO2D_NODE_ATTACHMENT);
    cli_check(copied_one(sheet, REDDO2D_DUPLICATE_KEYS) && said("root.body.deform(sheet2)\nvertices 0 1 0 1") &&
                  said("linkedmesh parent sheet skin default\n") && copied_one(sheet, 0u) && copy_is(0u, "sheet3"),
              "a copy of a mesh takes copies of its deform keys, and the next copy takes the next number");
}

static void others_checked(void)
{
    (void)begun(s_whole);
    const unsigned int nodes[3] = {named("step"), named("walk"), named("root.hat")};
    cli_check(copied(nodes, 3u, 0u) && copy_is(0u, "step2") && copy_is(1u, "walk2") &&
                  said("event step2 string \"step\"\n") && said("end\nanimation walk2 start 0.5\ntime 0\n") &&
                  (s_skeleton.animations[0].keys == s_skeleton.animations[1].keys) &&
                  said("root.hat.attachment(hat)\nroot.hat2.attachment(hat)\nend\n") && !said("event step2\n"),
              "an event and an animation have copies, and the copy of an animation has the keys of a new slot");
    (void)begun(s_whole);
    cli_check(!copied_one(named("root"), 0u) && !copied_one(named("red"), 0u) && !copied(nodes, 0u, 0u),
              "a bone with no parent, a skin and no node are refusals");
}

// a copy whose name takes the attachment of another `slot` is a refusal
static void taken_checked(void)
{
    cli_check(begun("skeleton o\nbone root\nslot root.s\nslot root.s.b\nskin default\n"
                    "attachment root.s.b2.c region width 4 height 4\nend\n") &&
                  !copied_one(named("root.s.b"), 0u) && copied_one(named("root.s"), 0u),
              "a copy of a slot does not take the attachment of another slot");
}

// a copy of a bone with one key of a long animation. The setup and the lines of that key come in alone
// The copies of the slots of a folder of the draw order with keys. The copy of the whole folder has keys of its own
static void folder_checked(void)
{
    static const char s_hair[] = "skeleton t\nfps 10\nbone root\nslot root.a\nslot root.hair/b\nslot root.hair/c\n"
                                 "animation go\ntime 0\ndraworder root.hair/c root.hair/b\n"
                                 "draworder root.a root.hair/b\nend\n";
    (void)begun(s_hair);
    const unsigned int both[2] = {named("root.hair/b"), named("root.hair/c")};
    s_folder = "hair/";
    s_folder_made = "hair2/";
    cli_check(copied(both, 2u, 0u) &&
                  said("time 0\ndraworder root.hair/c root.hair/b\ndraworder root.hair2/c root.hair2/b\n"
                       "draworder root.a root.hair/b\nend\n"),
              "a copy of a folder of slots has a key for each key of the folder");
    s_folder = EMBED_NULL;
    s_folder_made = EMBED_NULL;
    (void)begun(s_hair);
    cli_check(copied(both, 2u, 0u) &&
                  said("draworder root.hair/c root.hair/c2 root.hair/b root.hair/b2\ndraworder root.a root.hair/b "
                       "root.hair/b2\n"),
              "a copy in the same folder goes into each key of the folder");
}

static void long_checked(void)
{
    Reddo2dSkeleton skeleton;
    PiecesLines lines;
    unsigned int given = 0u;
    const int ready = pieces_long_read(&skeleton, &lines, &given);
    const unsigned int node = REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, 2u);
    unsigned int places[2] = {0u, 0u};
    char change[256];
    VerbaLinea out;
    pieces_out_begun(&out, change, EMBED_SIZEOF(change));
    PlatformArray *const pieces = pieces_begun();
    cli_check(ready &&
                  EMBED_CALL(reddo2d_edit_tree.duplicated, Reddo2dEditTreeCfg, .skeleton_read = &skeleton,
                             .lines = pieces_line_read, .context = &lines, .nodes_read = &node, .names_out = s_names,
                             .nodes = 1u, .out = &out, .places_out = places, .pieces_out = pieces,
                             .owner = g_view_owner) &&
                  (pieces->count == 2ULL) && (given <= 8u),
              "a copy of a bone takes its one key of a long animation, and no other key");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    bone_checked();
    slot_checked();
    attachment_checked();
    others_checked();
    taken_checked();
    folder_checked();
    long_checked();
    cli_check((s_pieces_put != 0u) && (s_pieces_left == 0u), "no duplicate needs a read of the whole text");
    return cli_on_check();
}
