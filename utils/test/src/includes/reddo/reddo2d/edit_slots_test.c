// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_slots_test.c: the check of the move of slots to a new bone. Each case gives the parent, the slots, the first of
// them, and the whole text that the move must give. The new text must read, with the new bone at the line of the call
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/edit.h"
#include "../../../ui/cli/cli_check.h"
#include "edit_tree_pieces_check.h"

// the cell of the tables of the check, at the alignment of a double, and the bytes of a text
#define CHECK_CELL_DOUBLES (1u << 16u)
#define CHECK_TEXT 4096u
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;

// Slots on two bones. A clip ends at the `slot` sleeve, a path constraint has the `slot` rope as its target, and the
// slots have keys
static const char s_text[] = "skeleton t\n"
                             "bone root\n"
                             "bone root.arm x 4\n"
                             "bone root.arm.palm x 2\n"
                             "slot root.arm.sleeve attachment sleeve color ffffffff\n"
                             "placeholder root.arm.sleeve.hair\n"
                             "slot root.cuff attachment cuff\n"
                             "slot root.arm.rope attachment rope\n"
                             "slot root.palm\n"
                             "path root.follow bones root.arm.palm target root.arm.rope\n"
                             "skin default\n"
                             "attachment root.arm.sleeve.sleeve region width 4 height 4\n"
                             "attachment root.cuff.cuff clipping end root.arm.sleeve\n"
                             "vertices 0 0 4 0 0 4\n"
                             "end\n"
                             "attachment root.arm.rope.rope path\n"
                             "vertices 0 0 0 0 0 10 0 20 0 30 0 30\n"
                             "end\n"
                             "end\n"
                             "animation bend\n"
                             "time 0\n"
                             "root.arm.rotate(deg 20)\n"
                             "root.arm.sleeve.attachment(sleeve)\n"
                             "root.cuff.attachment()\n"
                             "end\n";

// the slots sleeve, cuff and rope on a new bone under the arm, which has the name of the sleeve
static const char s_sleeve[] = "skeleton t\n"
                               "bone root\n"
                               "bone root.arm x 4\n"
                               "bone root.arm.palm x 2\n"
                               "bone root.arm.sleeve x 0 y 0\n"
                               "slot root.arm.sleeve.sleeve attachment sleeve color ffffffff\n"
                               "placeholder root.arm.sleeve.sleeve.hair\n"
                               "slot root.arm.sleeve.cuff attachment cuff\n"
                               "slot root.arm.sleeve.rope attachment rope\n"
                               "slot root.palm\n"
                               "path root.follow bones root.arm.palm target root.arm.sleeve.rope\n"
                               "skin default\n"
                               "attachment root.arm.sleeve.sleeve.sleeve region width 4 height 4\n"
                               "attachment root.arm.sleeve.cuff.cuff clipping end root.arm.sleeve.sleeve\n"
                               "vertices 0 0 4 0 0 4\n"
                               "end\n"
                               "attachment root.arm.sleeve.rope.rope path\n"
                               "vertices 0 0 0 0 0 10 0 20 0 30 0 30\n"
                               "end\n"
                               "end\n"
                               "animation bend\n"
                               "time 0\n"
                               "root.arm.rotate(deg 20)\n"
                               "root.arm.sleeve.sleeve.attachment(sleeve)\n"
                               "root.arm.sleeve.cuff.attachment()\n"
                               "end\n";

// A new bone takes a number where another bone has the name. The last bone ends the text, with no line end
static const char s_last[] = "skeleton t\n"
                             "slot root.palm\n"
                             "slot root.cuff\n"
                             "bone root\n"
                             "bone root.arm\n"
                             "bone root.arm.palm x 2";
static const char s_numbered[] = "skeleton t\n"
                                 "slot root.arm.palm2.palm\n"
                                 "slot root.cuff\n"
                                 "bone root\n"
                                 "bone root.arm\n"
                                 "bone root.arm.palm x 2\n"
                                 "bone root.arm.palm2 x 0 y 0\n";

// a chain under the name of the new bone keeps its own bone, and thus the new bone takes a number
static const char s_nested[] = "skeleton t\n"
                               "bone root\n"
                               "slot root.cuff\n"
                               "slot root.cuff.edge\n";
static const char s_nested_moved[] = "skeleton t\n"
                                     "bone root\n"
                                     "bone root.cuff2 x 0 y 0\n"
                                     "slot root.cuff2.cuff\n"
                                     "slot root.cuff.edge\n";

// the `length` bytes of `text` read into the skeleton of the check: 1 where they read whole
static int text_read(const char *text, unsigned int length)
{
    Reddo2dSkeletonCounts counts;
    unsigned int line = 0u;
    if ((EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = text, .length = length,
                    .counts_out = &counts) != REDDO2D_READ) ||
        (EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts) > EMBED_SIZEOF(s_cell)))
    {
        return 0;
    }
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = s_cell, .skeleton = &s_skeleton);
    return EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = text, .length = length,
                      .skeleton = &s_skeleton, .owner = g_view_owner, .line_out = &line) == REDDO2D_READ;
}

// the place of the record `name` in its table, or REDDO2D_NONE
static unsigned int place_of(const char *name)
{
    const unsigned int code =
        EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = &s_skeleton, .name = name);
    return (code != REDDO2D_NONE) ? REDDO2D_SKELETON_INDEX(code) : REDDO2D_NONE;
}

// The pieces of a change of the text `text` into `made`: 1 where they give a text, and its skeleton from that of
// `text`. `way` is what they do
static int pieces_made(const PlatformArray *pieces, const char *text, embed_word length, const char *change, char *made,
                       unsigned int way)
{
    VerbaLinea out = mmgr_line_over(made, CHECK_TEXT);
    s_pieces_left = 0u;
    // a text of the check is a few hundred bytes
    return pieces_applied(pieces, text, length, change, &out) &&
           pieces_follow(pieces, text, (unsigned int)length, change, made, way) && (s_pieces_left == 0u);
}

// The slots of the bits `picks` of `text` on a new bone under the bone `parent`, with the name of the `slot` `first`. 1
// where the text changes to `whole`, and `whole` reads with the bone `bone` at the line of the call
static int boned(const char *text, embed_word length, const char *parent, const char *first, unsigned long long picks,
                 const char *whole, const char *bone)
{
    static char s_put[CHECK_TEXT];
    static char s_named[CHECK_TEXT];
    static char s_new[CHECK_TEXT];
    static char s_chains[REDDO2D_SLOTS + 1u][REDDO2D_CHAIN_BYTES];
    unsigned int nodes[REDDO2D_SLOTS];
    unsigned int count = 0u;
    for (unsigned int slot = 0u; slot < 64u; slot += 1u)
    {
        nodes[count] = REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_SLOT, slot);
        count += (((picks >> slot) & 1ULL) != 0ULL) ? 1u : 0u;
    }
    unsigned int places[2] = {REDDO2D_NONE, REDDO2D_NONE};
    unsigned int line = 0u;
    unsigned int given = 0u;
    PiecesLines lines = {.text = text, .length = length, .given = &given};
    VerbaLinea out;
    pieces_out_begun(&out, s_put, EMBED_SIZEOF(s_put));
    PlatformArray *pieces = pieces_begun();
    // a text of the check is a few hundred bytes
    if (!text_read(text, (unsigned int)length) ||
        !EMBED_CALL(reddo2d_edit_tree.boned, Reddo2dEditTreeCfg, .skeleton_read = &s_skeleton,
                    .parent = place_of(parent), .lead = place_of(first), .nodes_read = nodes, .nodes = count,
                    .names_out = s_chains, .lines = pieces_line_read, .context = &lines, .out = &out,
                    .places_out = places, .pieces_out = pieces, .owner = g_view_owner) ||
        !pieces_made(pieces, text, length, s_put, s_named, REDDO2D_PIECES_RENAME))
    {
        return 0;
    }
    lines.text = s_named;
    lines.length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_named, .cap = EMBED_SIZEOF(s_named));
    given = 0u;
    pieces_out_begun(&out, s_put, EMBED_SIZEOF(s_put));
    pieces = pieces_begun();
    if (!text_read(s_named, (unsigned int)lines.length) ||
        !EMBED_CALL(reddo2d_edit_bone.named, Reddo2dEditCfg, .skeleton_read = &s_skeleton, .bone = place_of(parent),
                    .name_read = s_chains[count], .lines = pieces_line_read, .context = &lines, .out = &out,
                    .places_out = places, .lines_out = &line, .pieces_out = pieces, .owner = g_view_owner) ||
        (given != 1u) || !pieces_made(pieces, s_named, lines.length, s_put, s_new, REDDO2D_PIECES_COME))
    {
        return 0;
    }
    const int same =
        EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_new, .other = whole, .cap = EMBED_SIZEOF(s_new)) != EMBED_FALSE;
    const int reads = text_read(
        s_new, (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_new, .cap = EMBED_SIZEOF(s_new)));
    const unsigned int made = reads ? place_of(bone) : REDDO2D_NONE;
    return same && (made != REDDO2D_NONE) && (s_skeleton.bones[made].line == line);
}

// The key color of the slots sleeve and palm: one run of the text from the first of them to the last. The `slot` with
// no word gives up its key
static void keyed_checked(void)
{
    static const char s_colored[] = "slot root.arm.sleeve attachment sleeve\n"
                                    "placeholder root.arm.sleeve.hair\n"
                                    "slot root.cuff attachment cuff\n"
                                    "slot root.arm.rope attachment rope\n"
                                    "slot root.palm color 11223344\n";
    static char s_out[CHECK_TEXT];
    static const char *const s_words[4] = {EMBED_NULL, EMBED_NULL, EMBED_NULL, "11223344"};
    Reddo2dSkeletonCounts counts;
    unsigned int line = 0u;
    const unsigned int length = (unsigned int)EMBED_SIZEOF(s_text) - 1u;
    const int read =
        (EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = s_text, .length = length,
                    .counts_out = &counts) == REDDO2D_READ) &&
        (EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts) <= EMBED_SIZEOF(s_cell));
    if (read)
    {
        EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = s_cell,
                   .skeleton = &s_skeleton);
    }
    const int filled =
        read && (EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = s_text, .length = length,
                            .skeleton = &s_skeleton, .owner = g_view_owner, .line_out = &line) == REDDO2D_READ);
    const unsigned long long picks[REDDO2D_POSE_BONE_WORDS] = {(1ULL << 0u) | (1ULL << 3u)};
    unsigned int places[2] = {0u, 0u};
    VerbaLinea out = mmgr_line_over(s_out, EMBED_SIZEOF(s_out));
    const int made = filled && EMBED_CALL(reddo2d_edit_slots.keyed, Reddo2dEditCfg, .skeleton_read = &s_skeleton,
                                          .text = s_text, .length = length, .vertex_picks = picks, .key_word = "color",
                                          .words_read = s_words, .out = &out, .places_out = places);
    (void)mmgr_line_finish(&out);
    cli_check(made && (places[0] == 5u) && (places[1] == 10u) &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_out, .other = s_colored, .cap = CHECK_TEXT),
              "a key goes on several slots as one run of the text");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check(
        boned(s_text, EMBED_SIZEOF(s_text) - 1u, "root.arm", "root.arm.sleeve", 7ULL, s_sleeve, "root.arm.sleeve"),
        "the slots go to a new bone with the name of the first, and what names them follows");
    cli_check(boned(s_last, EMBED_SIZEOF(s_last) - 1u, "root.arm", "root.palm", 1ULL, s_numbered, "root.arm.palm2"),
              "a name that another bone has takes a number, and the bone goes after the end of the text");
    cli_check(boned(s_nested, EMBED_SIZEOF(s_nested) - 1u, "root", "root.cuff", 1ULL, s_nested_moved, "root.cuff2"),
              "a `slot` that stays keeps its own bone");
    cli_check(!boned(s_nested, EMBED_SIZEOF(s_nested) - 1u, "root", "root.cuff", 2ULL, s_nested_moved, "root.cuff2"),
              "a first `slot` that is not among the slots is a refusal");
    keyed_checked();
    return cli_on_check();
}
