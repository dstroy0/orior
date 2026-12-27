// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_tree_rename_test.c: the check of Rename of the nodes of the tree. One skeleton has each statement that can name
// another thing. Each case renames some nodes and puts the change into the text, which must read with each new name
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
                              "draworder root.hat root.rail root.body\n"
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

// The `count` nodes at `nodes` with the names at `names` in the text of the check: 1 where the change goes and the new
// text reads
static int renamed(const unsigned int *nodes, const char *const *names, unsigned int count, unsigned int options)
{
    static char s_change[CHECK_TEXT];
    static char s_made[CHECK_TEXT];
    unsigned int places[2] = {0u, 0u};
    VerbaLinea out = mmgr_line_over(s_change, EMBED_SIZEOF(s_change));
    PlatformArray *const pieces = pieces_begun();
    if (!EMBED_CALL(reddo2d_edit_tree.renamed, Reddo2dEditTreeCfg, .skeleton_read = &s_skeleton, .text = s_text,
                    .length = s_length, .nodes_read = nodes, .names_read = names, .nodes = count, .options = options,
                    .out = &out, .places_out = places, .pieces_out = pieces, .owner = g_view_owner))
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
    cli_check(pieces_follow(pieces, s_text, s_length, s_change, s_made, REDDO2D_PIECES_RENAME),
              "the pieces put into the skeleton give that of the new text");
    // the same rename from the lines that it asks for
    static char s_asked[CHECK_TEXT];
    static PlatformArray s_own;
    unsigned int given = 0u;
    const PiecesLines lines = {.text = s_text, .length = s_length, .given = &given};
    VerbaLinea own;
    pieces_out_begun(&own, s_asked, EMBED_SIZEOF(s_asked));
    platform_array_begun(&s_own, EMBED_SIZEOF(Reddo2dSkeletonPiece), platform_owner_place(g_view_owner),
                         PLATFORM_TIER_MOVABLE);
    cli_check(EMBED_CALL(reddo2d_edit_tree.renamed, Reddo2dEditTreeCfg, .skeleton_read = &s_skeleton,
                         .lines = pieces_line_read, .context = &lines, .nodes_read = nodes, .names_read = names,
                         .nodes = count, .options = options, .out = &own, .places_out = places, .pieces_out = &s_own,
                         .owner = g_view_owner) &&
                  pieces_same(pieces, s_change, &s_own, s_asked),
              "the rename from the lines that it asks for has the same pieces");
    platform_array_ended(&s_own);
    return begun(s_made);
}

static int renamed_one(unsigned int node, const char *name, unsigned int options)
{
    return renamed(&node, &name, 1u, options);
}

// 1 where the text of the check holds the terminated `part`
static int said(const char *part)
{
    return EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = s_text, .cap = s_length, .other = part,
                      .other_len = length_of(part)) != EMBED_NULL;
}

static void chain_checked(void)
{
    const int ready = begun(s_whole);
    cli_check(ready && renamed_one(named("root.arm"), "leg", 0u) && !said("root.arm") && said("icon arm\n"),
              "a bone takes a new name, and its icon stays");
    cli_check(said("bone root.leg.hand x 10") && said("slot root.leg.hand.glove attachment glove\n") &&
                  said("ik root.leg.reach bones root.leg root.leg.hand target root.goal\n") &&
                  said("skin red bones root.leg.hand ik root.leg.reach\n"),
              "the bones, the slots and the constraints under a bone take its new name");
    cli_check(said("bind root.leg 1 0 0 1 10 0\nbind root.leg.hand 1 0 0 1 20 0\n") &&
                  said("vertices 1 root.leg.hand 0 4 1 2 root.leg -10 4 0.5 root.leg.hand -20 4 0.5\n"),
              "the weights take the new name of a bone");
    cli_check(said("root.leg.hand.rotate(deg 20) curve stepped\nroot.leg.reach.mix(1 0 true false false)\n"),
              "the keys take the new name of a bone and keep their curve");
    cli_check(renamed_one(named("root"), "base", 0u) && !said("root") && said("bone base\n"),
              "the root takes a new name");
    (void)begun(s_whole);
    const unsigned int slots[3] = {named("root.hat"), named("root.rail"), named("root.body")};
    const char *const names[3] = {"rail", "hat", "torso"};
    cli_check(renamed(slots, names, 3u, 0u) && said("slot root.rail attachment hat\nslot root.hat attachment rail\n") &&
                  said("clipping end root.rail\n") && said("target root.hat\n") && said("root.hat.draworder(-3)\n") &&
                  said("placeholder root.rail.cap\n") && said("root.torso.deform(copy skin red)\n"),
              "two slots change their names with each other at once");
    cli_check(said("draworder root.rail root.hat root.torso\n"), "a key of a folder takes the new names of its slots");
}

// Records that take each other's names, and one that takes the name that another one gives up. Those are bones with
// their own bones and slots, skins, animations and events
static void places_changed(void)
{
    (void)begun("skeleton t\nbone root\nbone root.a x 1\nbone root.a.tip x 2\nbone root.b x 3\nbone root.c x 4\n"
                "slot root.a.s\nslot root.b.s\nevent one int 1\nevent two int 2\n"
                "ik root.reach bones root.a target root.c\nskin default\nend\nskin red bones root.a\nend\n"
                "skin blue bones root.b\nend\nanimation run\ntime 0\nroot.a.rotate(deg 1)\nroot.b.rotate(deg 2)\n"
                "event one\nend\nanimation walk\ntime 0\nroot.a.tip.rotate(deg 3)\nevent two\nend\n");
    const unsigned int bones[3] = {named("root.a"), named("root.b"), named("root.c")};
    const char *const around[3] = {"b", "c", "a"};
    cli_check(renamed(bones, around, 3u, 0u) && said("bone root.b x 1\nbone root.b.tip x 2\nbone root.c x 3\n") &&
                  said("bone root.a x 4\nslot root.b.s\nslot root.c.s\n") && said("bones root.b target root.a\n") &&
                  said("root.b.rotate(deg 1)\nroot.c.rotate(deg 2)\n"),
              "three bones pass their names on, and what is under them goes with them");
    const unsigned int things[6] = {named("red"),  named("blue"), named("run"),
                                    named("walk"), named("one"),  named("two")};
    const char *const turned[6] = {"blue", "red", "walk", "run", "two", "one"};
    cli_check(renamed(things, turned, 6u, 0u) && said("event two int 1\nevent one int 2\n") &&
                  said("skin blue bones root.b\nend\nskin red bones root.c\n") &&
                  said("animation walk\ntime 0\nroot.b"),
              "skins, animations and events change their names with each other");
}

static void attachment_checked(void)
{
    (void)begun(s_whole);
    cli_check(renamed_one(attached("sheet", "default", REDDO2D_NODE_ATTACHMENT), "cloth", 0u) &&
                  said("slot root.body attachment cloth\n") && said("root.body.cloth mesh hull 4") &&
                  said("linkedmesh parent cloth skin default\n") && said("root.body.deform(cloth)\n"),
              "an attachment takes a new name, and its image follows");
    cli_check(renamed_one(attached("hat", "default", REDDO2D_NODE_PLACEHOLDER), "crown", REDDO2D_RENAME_KEEP_PATH) &&
                  said("attachment root.hat.crown region width 4 height 4 path hat\n") &&
                  said("attachment root.hat.crown region path red-hat width 4 height 4\n") &&
                  said("root.hat.attachment(crown)\n"),
              "a placeholder takes a new name in each skin, and the images stay");
    cli_check(renamed_one(attached("crown", "red", REDDO2D_NODE_ATTACHMENT), "blue-hat", 0u) &&
                  said("attachment root.hat.crown region path blue-hat width 4 height 4\n"),
              "an attachment under a placeholder has a name of its own");
    cli_check(renamed_one(attached("copy", "red", REDDO2D_NODE_PLACEHOLDER), "twin", 0u) &&
                  said("root.body.twin linkedmesh parent cloth skin default path copy\n") &&
                  said("root.body.deform(twin skin red)\n"),
              "an attachment of a skin keeps its image where its placeholder takes a new name");
    cli_check(!renamed_one(attached("twin", "red", REDDO2D_NODE_PLACEHOLDER), "cloth", 0u),
              "two placeholders of one slot do not take one name");
}

// Rename of a bone with its `slot` and its attachment of the same name
static void same_checked(void)
{
    static const char s_same[] = "skeleton s\n"
                                 "bone root\n"
                                 "bone root.arm\n"
                                 "slot root.arm.arm attachment arm\n"
                                 "slot root.arm.band attachment arm\n"
                                 "skin default\n"
                                 "attachment root.arm.arm.arm region width 4 height 4\n"
                                 "attachment root.arm.band.arm region width 4 height 4\n"
                                 "end\n";
    cli_check(begun(s_same) && renamed_one(named("root.arm"), "leg", 0u) && said("slot root.leg.arm attachment arm\n"),
              "a bone alone takes a new name, and its slot of the same name stays");
    cli_check(begun(s_same) && renamed_one(named("root.arm"), "leg", REDDO2D_RENAME_SLOT) &&
                  said("slot root.leg.leg attachment arm\nslot root.leg.band attachment arm\n"),
              "the slot with the name of the bone takes the new name too");
    cli_check(begun(s_same) &&
                  renamed_one(named("root.arm"), "leg",
                              REDDO2D_RENAME_SLOT | REDDO2D_RENAME_ATTACHMENT | REDDO2D_RENAME_KEEP_PATH) &&
                  said("slot root.leg.leg attachment leg\nslot root.leg.band attachment arm\n") &&
                  said("attachment root.leg.leg.leg region width 4 height 4 path arm\n") &&
                  said("attachment root.leg.band.arm region width 4 height 4\n"),
              "the attachment with the name of that slot follows it, and its image stays");
    cli_check(begun(s_same) && renamed_one(named("root.arm.arm"), "leg", REDDO2D_RENAME_ATTACHMENT) &&
                  said("slot root.arm.leg attachment leg\n") &&
                  said("region width 4 height 4\nattachment root.arm.band"),
              "the attachment with the name of a slot takes the new name of the slot");
}

static void others_checked(void)
{
    (void)begun(s_whole);
    const unsigned int nodes[4] = {named("step"), named("red"), named("walk"), named("slide")};
    const char *const names[4] = {"foot/step", "blue", "run", "glide"};
    cli_check(renamed(nodes, names, 4u, 0u) && said("event foot/step string \"step\"\n") &&
                  said("event foot/step\ntime 0.5\n") && said("skin blue bones") && said("(copy skin blue)\n") &&
                  said("animation run start 0.5\n") && said("path glide bones root.goal\n") == 0 &&
                  said("path glide bones root.goal target root.rail\n"),
              "an event, a skin, an animation and a constraint take new names at once");
    (void)begun(s_whole);
    const unsigned int arm = named("root.arm");
    cli_check(!renamed_one(named("default"), "plain", 0u) && !renamed_one(arm, "", 0u) &&
                  !renamed_one(arm, "left\"arm", 0u) && !renamed_one(arm, "left\tarm", 0u) &&
                  !renamed_one(arm, "a..b", 0u),
              "the skin default stays, and a name with a quote, a tab or an empty link is a refusal");
    cli_check(!renamed_one(arm, "goal", 0u) && !renamed_one(arm, "goal.arm", 0u) && !renamed_one(arm, "arm", 0u),
              "a name of another thing, a name under another bone and the old name are refusals");
    cli_check(!renamed_one(named("root.arm.hand"), "rotate", 0u), "a bone does not take the word of its keys");
}

// Names with a blank or a bracket, and names that things of different kinds share
static void shared_checked(void)
{
    static const char s_shared[] = "skeleton t\n"
                                   "bone root\n"
                                   "bone root.arm x 1\n"
                                   "bone root.arm.tip x 2\n"
                                   "slot root.arm.body attachment sheet\n"
                                   "transform turn bones root.arm target root\n"
                                   "physics sway bone root.arm rotate 1\n"
                                   "physics alone bone root rotate 1\n"
                                   "event step\n"
                                   "skin default transform turn physics sway alone\n"
                                   "attachment root.arm.body.sheet region width 4 height 4\n"
                                   "end\n"
                                   "animation walk\n"
                                   "time 0\n"
                                   "root.arm.rotate(deg 1)\n"
                                   "root.arm.body.attachment(sheet)\n"
                                   "turn.mix(0.5 0.5 1 1 1 1)\n"
                                   "sway.mix(0.25)\n"
                                   "sway.wind(2)\n"
                                   "alone.wind(3)\n"
                                   "event step\n"
                                   "end\n";
    cli_check(begun(s_shared) && renamed_one(named("root.arm"), "my arm", 0u) &&
                  said("bone \"root.my arm\" x 1\nbone \"root.my arm.tip\" x 2\n") &&
                  said("transform turn bones \"root.my arm\" target root\n") &&
                  said("attachment \"root.my arm.body.sheet\" region") &&
                  said("\"root.my arm\".rotate(deg 1)\n\"root.my arm.body\".attachment(sheet)\n"),
              "a bone takes a name with a blank, which stands in quotes in each statement");
    cli_check(renamed_one(named("root.my arm"), "arm", 0u) && !said("my arm") && said("root.arm.rotate(deg 1)\n"),
              "a name in quotes changes to one with none");
    cli_check(renamed_one(named("sway"), "turn", 0u) && said("physics turn bone root.arm rotate 1\n") &&
                  said("skin default transform turn physics turn alone\n") &&
                  said("transform turn.mix(0.5 0.5 1 1 1 1)\nphysics turn.mix(0.25)\nphysics turn.wind(2)\n") &&
                  said("\nalone.wind(3)\n"),
              "a constraint takes the name of one of another kind, and the keys of both give their kinds");
    const unsigned int sprung =
        EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = &s_skeleton, .name = "turn",
                   .scopes = REDDO2D_SCOPE_BIT(REDDO2D_SCOPE_CONSTRAINT(REDDO2D_CONSTRAINT_PHYSICS)));
    cli_check(!renamed_one(sprung, "alone", 0u), "two constraints of one kind do not take one name");
    cli_check(renamed_one(sprung, "sway (soft)", 0u) && said("\"sway (soft)\".wind(2)\n") &&
                  said("skin default transform turn physics \"sway (soft)\" alone\n"),
              "one of the two takes another name, and its keys go with it");
    const unsigned int things[2] = {named("step"), named("walk")};
    const char *const one[2] = {"turn", "turn"};
    cli_check(renamed(things, one, 2u, 0u) && said("event turn\nend\n") && said("animation turn\n"),
              "an event and an animation take the name of a constraint");
}

// a `slot` can stand before its bone in the text, and it finds the bone under the new name
static void early_checked(void)
{
    cli_check(begun("skeleton o\nbone root\nslot root.arm.hat\nbone root.arm\n") &&
                  renamed_one(named("root.arm"), "leg", 0u) && said("slot root.leg.hat\nbone root.leg\n"),
              "a slot before its bone follows the new name of the bone");
}

// a rename of a bone with one key of a long animation. The setup and that key come in alone
static void long_checked(void)
{
    Reddo2dSkeleton skeleton;
    PiecesLines lines;
    unsigned int given = 0u;
    const int ready = pieces_long_read(&skeleton, &lines, &given);
    const unsigned int node = REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, 2u);
    const char *const name = "tail";
    unsigned int places[2] = {0u, 0u};
    char change[256];
    VerbaLinea out;
    pieces_out_begun(&out, change, EMBED_SIZEOF(change));
    PlatformArray *const pieces = pieces_begun();
    cli_check(ready &&
                  EMBED_CALL(reddo2d_edit_tree.renamed, Reddo2dEditTreeCfg, .skeleton_read = &skeleton,
                             .lines = pieces_line_read, .context = &lines, .nodes_read = &node, .names_read = &name,
                             .nodes = 1u, .out = &out, .places_out = places, .pieces_out = pieces,
                             .owner = g_view_owner) &&
                  (pieces->count == 2ULL) && (given <= 8u),
              "a rename of a bone takes its one key of a long animation, and no other key");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    chain_checked();
    places_changed();
    attachment_checked();
    same_checked();
    others_checked();
    shared_checked();
    early_checked();
    long_checked();
    cli_check((s_pieces_put != 0u) && (s_pieces_left == 0u), "no rename needs a read of the whole text");
    return cli_on_check();
}
