// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_skin_test.c: the check of New Skin and of skin placeholders. A new skin takes the name `skin`, or `skin2`
// where a bone has the name `skin`. Its block goes after the last skin, before the next statement. A skeleton with no
// skin takes the block before its first event, and at the end where no constraint, event or animation follows.
//
// A `placeholder` statement gives a skin placeholder with no attachment, which the tree shows under its `slot`. A
// name that a skin gives too shows once. A second statement of one name, an unknown `slot` and a key are refusals. A
// new skin placeholder takes a name that no attachment of its `slot` has, after the statement of the `slot`.
//
// The bones and the constraints of the active skin show under it. Add to Skin puts a name at the end of a list of the
// skin. Remove takes it out, and an empty list loses its key
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/edit.h"
#include "../../../../../../includes/reddo/reddo2d/tree.h"
#include "../../../ui/cli/cli_check.h"

// the cell of the tables of the check, at the alignment of a double
#define CHECK_CELL_DOUBLES (1u << 16u)
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;

// two skins, then a bone after them on line 9, then an animation
static const char s_skins[] = "skeleton t\n"
                              "bone root\n"
                              "slot root.body\n"
                              "skin default\n"
                              "attachment root.body.mark point\n"
                              "end\n"
                              "skin red\n"
                              "end\n"
                              "bone root.arm\n"
                              "animation walk\n"
                              "time 0\n"
                              "root.rotate(deg 1)\n"
                              "end\n";

// a bone with the name `skin`, no skin, and an event on line 3
static const char s_taken[] = "skeleton t\n"
                              "bone skin\n"
                              "event step\n";

// a bone and no other statement
static const char s_bare[] = "skeleton t\n"
                             "bone root\n";

// a `slot` on line 3 with a placeholder of a statement, and the skin red with an attachment of the same name
static const char s_stub[] = "skeleton t\n"
                             "bone root\n"
                             "slot root.body\n"
                             "placeholder root.body.placeholder\n"
                             "skin red\n"
                             "attachment root.body.placeholder point\n"
                             "attachment root.body.cuff point\n"
                             "end\n";

// the refusals of a `placeholder` statement: a second of one name, an unknown `slot`, and a key
static const char s_twice[] = "skeleton t\nbone root\nslot root.body\nplaceholder root.body.a\n"
                              "placeholder root.body.a\n";
static const char s_unknown[] = "skeleton t\nbone root\nplaceholder root.leg.a\n";
static const char s_keyed[] = "skeleton t\nbone root\nslot root.body\nplaceholder root.body.a x 1\n";

// a skin that names a bone and an `ik`, each with `skin true`
static const char s_linked[] = "skeleton t\n"
                               "bone root\n"
                               "bone root.hat skin true\n"
                               "ik aim bones root.hat target root skin true\n"
                               "skin crown bones root.hat ik aim\n"
                               "end\n";

// The answer of the read of the text `text` of `length` bytes into the skeleton of the check
static unsigned int skeleton_answer(const char *text, unsigned int length)
{
    Reddo2dSkeletonCounts counts;
    unsigned int line = 0u;
    const unsigned int counted =
        EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = text, .length = length, .counts_out = &counts);
    if ((counted != REDDO2D_READ) ||
        (EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts) > EMBED_SIZEOF(s_cell)))
    {
        return (counted != REDDO2D_READ) ? counted : REDDO2D_NO_CELL;
    }
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = s_cell, .skeleton = &s_skeleton);
    return EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = text, .length = length,
                      .skeleton = &s_skeleton, .owner = g_view_owner, .line_out = &line);
}

// the text `text` of `length` bytes read into the skeleton of the check: 1 where it reads whole
static int skeleton_read(const char *text, unsigned int length)
{
    return skeleton_answer(text, length) == REDDO2D_READ;
}

// New Skin on the text `text` of `length` bytes gives the block `block` before the line `line`
static int skin_made(const char *text, unsigned int length, const char *block, unsigned int line)
{
    char put[64];
    VerbaLinea out = mmgr_line_over(put, EMBED_SIZEOF(put));
    unsigned int before = 0xffffffffu;
    const int made =
        skeleton_read(text, length) && EMBED_CALL(reddo2d_edit.skin_made, Reddo2dEditCfg, .skeleton_read = &s_skeleton,
                                                  .out = &out, .lines_out = &before);
    return made && (before == line) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = put, .other = block, .cap = EMBED_SIZEOF(put));
}

static void skin_checked(void)
{
    // each text of the check is a few hundred bytes at most
    cli_check(skin_made(s_skins, (unsigned int)(EMBED_SIZEOF(s_skins) - 1u), "skin skin\nend\n", 9u),
              "a new skin is `skin`, after the last skin and before the next statement");
    cli_check(skin_made(s_taken, (unsigned int)(EMBED_SIZEOF(s_taken) - 1u), "skin skin2\nend\n", 3u),
              "a name that a bone has gives `skin2`, and with no skin the block goes before the first event");
    cli_check(skin_made(s_bare, (unsigned int)(EMBED_SIZEOF(s_bare) - 1u), "skin skin\nend\n", 0u),
              "with no constraint, event or animation the block goes at the end");
    char put[8];
    VerbaLinea out = mmgr_line_over(put, EMBED_SIZEOF(put));
    unsigned int before = 0u;
    cli_check(!EMBED_CALL(reddo2d_edit.skin_made, Reddo2dEditCfg, .skeleton_read = &s_skeleton, .out = &out,
                          .lines_out = &before),
              "a full line refuses the block");
}

// The kind and the name of the row `at` of `rows`, against `kind` and `name`
static int row_is(const Reddo2dTreeRow *rows, unsigned int at, unsigned int kind, const char *name)
{
    const char *const shown =
        EMBED_CALL(reddo2d_tree.name, Reddo2dTreeCfg, .skeleton_read = &s_skeleton, .row = &rows[at]);
    return (rows[at].kind == kind) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = shown, .other = name, .cap = REDDO2D_CHAIN_BYTES);
}

static void placeholder_checked(void)
{
    // each text of the check is a few hundred bytes at most
    cli_check(skeleton_read(s_stub, (unsigned int)(EMBED_SIZEOF(s_stub) - 1u)), "a `placeholder` statement reads");
    Reddo2dTreeRow rows[24];
    const unsigned int made = EMBED_CALL(reddo2d_tree.rows, Reddo2dTreeCfg, .skeleton_read = &s_skeleton,
                                         .rows_out = rows, .room = 24u, .deepest = 8u);
    cli_check((made > 4u) && row_is(rows, 1u, REDDO2D_TREE_SLOT, "body") &&
                  row_is(rows, 2u, REDDO2D_TREE_PLACEHOLDER, "placeholder") && (rows[2].line == 4u) &&
                  row_is(rows, 3u, REDDO2D_TREE_PLACEHOLDER, "cuff") &&
                  row_is(rows, 4u, REDDO2D_TREE_GROUP, "Constraints"),
              "the placeholder of the statement comes first, and a name that a skin gives too shows once");
    cli_check((EMBED_CALL(reddo2d_tree.rows, Reddo2dTreeCfg, .skeleton_read = &s_skeleton, .rows_out = rows,
                          .room = 24u, .deepest = 8u, .active = 1u) == (made + 2u)) &&
                  row_is(rows, 3u, REDDO2D_TREE_ATTACHMENT, "placeholder") && (rows[3].depth == (rows[2].depth + 1u)),
              "the attachment of the active skin stands under the placeholder of the statement");
    char put[64];
    VerbaLinea out = mmgr_line_over(put, EMBED_SIZEOF(put));
    unsigned int before = 0u;
    cli_check(EMBED_CALL(reddo2d_edit.placeholder_made, Reddo2dEditCfg, .skeleton_read = &s_skeleton, .slot = 0u,
                         .out = &out, .lines_out = &before) &&
                  (before == 4u) &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = put, .other = "placeholder root.body.placeholder2\n",
                             .cap = EMBED_SIZEOF(put)),
              "a new placeholder takes a free name, after the statement of its `slot`");
    cli_check(!EMBED_CALL(reddo2d_edit.placeholder_made, Reddo2dEditCfg, .skeleton_read = &s_skeleton, .slot = 1u,
                          .out = &out, .lines_out = &before),
              "a `slot` past the table gives no placeholder");
    cli_check(skeleton_answer(s_twice, (unsigned int)(EMBED_SIZEOF(s_twice) - 1u)) == REDDO2D_TWICE,
              "a second placeholder of one name is a refusal");
    cli_check(skeleton_answer(s_unknown, (unsigned int)(EMBED_SIZEOF(s_unknown) - 1u)) == REDDO2D_NAME_UNKNOWN,
              "a placeholder of an unknown `slot` is a refusal");
    cli_check(skeleton_answer(s_keyed, (unsigned int)(EMBED_SIZEOF(s_keyed) - 1u)) == REDDO2D_WORD_COUNT,
              "a placeholder takes no keys");
}

// The edit `edit` of the statement `text` with `key_word` and `value_word` gives `want`, or no statement where
// `want` is EMBED_NULL
static int statement_edited(int (*edit)(const Reddo2dEditCfg *args), const char *text, const char *key_word,
                            const char *value_word, const char *want)
{
    char put[96];
    VerbaLinea out = mmgr_line_over(put, EMBED_SIZEOF(put));
    // each statement of the check is under 96 bytes
    const unsigned int length =
        (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = EMBED_SIZEOF(put));
    const int written = EMBED_CALL(edit, Reddo2dEditCfg, .text = text, .length = length, .out = &out,
                                   .key_word = key_word, .value_word = value_word);
    mmgr_line_ch(&out, '\0');
    return (want == EMBED_NULL) ? !written
                                : (written && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = put, .other = want,
                                                         .cap = EMBED_SIZEOF(put)));
}

static void link_checked(void)
{
    // each text of the check is a few hundred bytes at most
    cli_check(skeleton_read(s_linked, (unsigned int)(EMBED_SIZEOF(s_linked) - 1u)),
              "a skin with a bone and an `ik` reads");
    Reddo2dTreeRow rows[16];
    const unsigned int made = EMBED_CALL(reddo2d_tree.rows, Reddo2dTreeCfg, .skeleton_read = &s_skeleton,
                                         .rows_out = rows, .room = 16u, .deepest = 8u, .active = 1u);
    cli_check((made == 13u) && row_is(rows, 2u, REDDO2D_TREE_GROUP, "Constraints") &&
                  row_is(rows, 6u, REDDO2D_TREE_SKIN, "crown") && row_is(rows, 7u, REDDO2D_TREE_BONE, "hat") &&
                  (rows[7].depth == 2u) && (rows[7].line == 3u) && row_is(rows, 8u, REDDO2D_TREE_CONSTRAINT, "aim") &&
                  (rows[8].depth == 2u) && row_is(rows, 9u, REDDO2D_TREE_GROUP, "Events"),
              "the bone and the constraint of the active skin stand under it");
    cli_check((EMBED_CALL(reddo2d_tree.counted, Reddo2dTreeCfg, .skeleton_read = &s_skeleton, .active = 1u) ==
               (EMBED_CALL(reddo2d_tree.counted, Reddo2dTreeCfg, .skeleton_read = &s_skeleton) + 2u)) &&
                  (EMBED_CALL(reddo2d_tree.rows, Reddo2dTreeCfg, .skeleton_read = &s_skeleton, .rows_out = rows,
                              .room = 16u, .deepest = 8u) == 11u),
              "the names of a skin show only while it is active");
    cli_check((EMBED_CALL(reddo2d_tree.counted, Reddo2dTreeCfg, .skeleton_read = &s_skeleton, .opened = 1ULL) ==
               (EMBED_CALL(reddo2d_tree.counted, Reddo2dTreeCfg, .skeleton_read = &s_skeleton) + 2u)) &&
                  (EMBED_CALL(reddo2d_tree.rows, Reddo2dTreeCfg, .skeleton_read = &s_skeleton, .rows_out = rows,
                              .room = 16u, .deepest = 8u, .opened = 1ULL) == 13u) &&
                  row_is(rows, 7u, REDDO2D_TREE_BONE, "hat") && (rows[7].depth == 2u) &&
                  (EMBED_CALL(reddo2d_tree.rows, Reddo2dTreeCfg, .skeleton_read = &s_skeleton, .rows_out = rows,
                              .room = 16u, .deepest = 8u, .opened = 2ULL) == 11u),
              "an opened skin shows its names as the active skin does, and the bit of no skin opens nothing");
    // the bones are root and root.hat, and the constraint is aim
    const unsigned long long bones_shown[REDDO2D_POSE_BONE_WORDS] = {1ULL};
    const unsigned long long constraints_shown[REDDO2D_POSE_CONSTRAINT_WORDS] = {0ULL};
    cli_check((EMBED_CALL(reddo2d_tree.rows, Reddo2dTreeCfg, .skeleton_read = &s_skeleton, .rows_out = rows,
                          .room = 16u, .deepest = 8u, .active = 1u, .bones_shown = bones_shown,
                          .constraints_shown = constraints_shown) == 11u) &&
                  row_is(rows, 0u, REDDO2D_TREE_BONE, "root") && row_is(rows, 1u, REDDO2D_TREE_GROUP, "Constraints") &&
                  row_is(rows, 2u, REDDO2D_TREE_GROUP, "Draw Order") && row_is(rows, 3u, REDDO2D_TREE_GROUP, "Skins") &&
                  row_is(rows, 5u, REDDO2D_TREE_BONE, "hat") && row_is(rows, 6u, REDDO2D_TREE_CONSTRAINT, "aim") &&
                  row_is(rows, 7u, REDDO2D_TREE_GROUP, "Events"),
              "a bone and a constraint whose bits are 0 show no rows, and the rows under a skin stay");
    cli_check(statement_edited(reddo2d_edit.skin_linked, "skin crown bones root.hat ik aim", "bones", "root",
                               "skin crown bones root.hat root ik aim"),
              "Add to Skin puts a bone at the end of the list `bones`");
    cli_check(statement_edited(reddo2d_edit.skin_linked, "skin red", "physics", "sway", "skin red physics sway"),
              "a skin with no such list takes the key and the name at its end");
    cli_check(
        statement_edited(reddo2d_edit.skin_linked, "skin crown bones root.hat", "bones", "root.hat", EMBED_NULL) &&
            statement_edited(reddo2d_edit.skin_linked, "skin crown", "x", "root", EMBED_NULL) &&
            statement_edited(reddo2d_edit.skin_linked, "bone root", "bones", "root", EMBED_NULL),
        "a name in the list, a key of no skin and a statement of no skin give nothing");
    cli_check(statement_edited(reddo2d_edit.skin_unlinked, "skin crown bones root.hat root ik aim", "bones", "root.hat",
                               "skin crown bones root ik aim"),
              "Remove takes the bone out of its list");
    cli_check(statement_edited(reddo2d_edit.skin_unlinked, "skin crown bones root.hat ik aim", "ik", "aim",
                               "skin crown bones root.hat"),
              "a list with no other name goes out with its key");
    cli_check(statement_edited(reddo2d_edit.skin_unlinked, "skin crown bones root.hat", "bones", "root", EMBED_NULL),
              "a name that the list does not hold gives nothing");
    cli_check(
        statement_edited(reddo2d_edit.keyed, "bone root.hat x 2", "skin", "true", "bone root.hat x 2 skin true") &&
            statement_edited(reddo2d_edit.keyed, "bone root.hat skin true x 2", "skin", EMBED_NULL,
                             "bone root.hat x 2"),
        "a key goes at the end of a statement, and a key with no value goes out");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    skin_checked();
    placeholder_checked();
    link_checked();
    return cli_on_check();
}
