// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_visible_test.c: the paperclip icon of an attachment and the key button of a `slot` in the tree. The checks
// are in setup mode and in animate mode.
//
// The visibility dots of the bones and the slots follow
#include "skeleton_mesh_check.h"

#define VISIBLE_HEAD "skeleton pair\nx -8\ny -8\nsize 16 16\nfps 10\nimages art.svg\nbone root\n"
#define VISIBLE_TAIL                                                                                                   \
    "skin default\nattachment \"root.body.big dot\" region\ncircle 0 0 4 color ff0000ff\nend\n"                        \
    "attachment root.body.dot region\ncircle 0 0 2 color ff0000ff\nend\nend\n"
#define VISIBLE_KEYS "animation still\ntime 0\nroot.rotate(deg 0)\ntime 0.5\nroot.rotate(deg 0)\nend\n"
static const char s_pair[] = VISIBLE_HEAD "slot root.body attachment dot\n" VISIBLE_TAIL VISIBLE_KEYS;
static const char s_big[] = VISIBLE_HEAD "slot root.body attachment \"big dot\"\n" VISIBLE_TAIL VISIBLE_KEYS;
static const char s_none[] = VISIBLE_HEAD "slot root.body\n" VISIBLE_TAIL VISIBLE_KEYS;

// the row of the kind `kind` with the name `name`, or the count of the rows
static unsigned int row_found(unsigned int kind, const char *name)
{
    unsigned int found = s_shown.rows;
    for (unsigned int at = 0u; at < s_shown.rows; at += 1u)
    {
        const int same =
            (s_shown.tree[at].kind == kind) && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_shown.tree[at].name,
                                                          .other = name, .cap = REDDO2D_CHAIN_BYTES) != EMBED_FALSE;
        found = same ? at : found;
    }
    return found;
}

// a press on the paperclip of the attachment `name`, and what the editor then shows. The answer is that of the press
static int clip_pressed(const char *key, const char *name)
{
    const int edited = EMBED_CALL(r2d_skeleton_visible.turned, R2dSkeletonEditorCfg, .key = key,
                                  .at = row_found(REDDO2D_TREE_ATTACHMENT, name));
    stepped(key);
    return edited;
}

// the paperclips of the two attachments
static int clips_are(unsigned int big, unsigned int dot)
{
    return (s_shown.tree[row_found(REDDO2D_TREE_ATTACHMENT, "big dot")].clip == big) &&
           (s_shown.tree[row_found(REDDO2D_TREE_ATTACHMENT, "dot")].clip == dot);
}

static void setup_checked(const char *key)
{
    text_put(key, s_pair);
    baked_again(key);
    cli_check(clips_are(R2D_SKELETON_TREE_CLIP_OFF, R2D_SKELETON_TREE_CLIP_ON) &&
                  (s_shown.tree[0].clip == R2D_SKELETON_TREE_CLIP_NONE),
              "each attachment has a paperclip, and the slot shows one of them");
    cli_check(row_pressed(key, "dot") && clip_pressed(key, "big dot") && view_is(key, s_big) &&
                  clips_are(R2D_SKELETON_TREE_CLIP_ON, R2D_SKELETON_TREE_CLIP_OFF),
              "a press on a paperclip shows its attachment in the slot, with the quotes of its name");
    Position cursor = {0ULL, 0ULL};
    cli_check(
        EMBED_CALL(r2d_text.cursor, R2dTextCfg, .key = key, .cursor = &cursor) &&
            ((cursor.line + 1ULL) == (unsigned long long)s_shown.tree[row_found(REDDO2D_TREE_ATTACHMENT, "dot")].line),
        "the cursor stays on the picked attachment");
    cli_check(clip_pressed(key, "big dot") && view_is(key, s_none) &&
                  clips_are(R2D_SKELETON_TREE_CLIP_OFF, R2D_SKELETON_TREE_CLIP_OFF),
              "a press on the paperclip of the attachment on show hides it");
    cli_check(clip_pressed(key, "dot") && view_is(key, s_pair), "a slot that shows none takes the attachment");
}

// The attachment of the slot in animate mode. The frame on show is 0, and then 3
static void animate_checked(const char *key)
{
    baked_again(key);
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_ANIMATE);
    stepped(key);
    const unsigned int slot = row_found(REDDO2D_TREE_SLOT, "body");
    cli_check((slot < s_shown.rows) && (s_shown.tree[slot].key_state == R2D_SKELETON_EDITOR_KEY_NONE),
              "in animate mode a slot has a key button");
    cli_check(!clip_pressed(key, "big dot") && view_is(key, s_pair) &&
                  clips_are(R2D_SKELETON_TREE_CLIP_ON, R2D_SKELETON_TREE_CLIP_OFF) &&
                  (s_shown.tree[slot].key_state == R2D_SKELETON_EDITOR_KEY_CHANGED),
              "in animate mode a press on a paperclip is a change that no key holds");
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 3u);
    stepped(key);
    cli_check(clips_are(R2D_SKELETON_TREE_CLIP_OFF, R2D_SKELETON_TREE_CLIP_ON) &&
                  (s_shown.tree[slot].key_state == R2D_SKELETON_EDITOR_KEY_NONE),
              "a change of the frame on show loses the change");
    (void)clip_pressed(key, "big dot");
    cli_check(EMBED_CALL(r2d_skeleton_key.changes, R2dSkeletonEditorCfg, .key = key) &&
                  view_holds(key, "\ntime 0.3\nroot.body.attachment(\"big dot\")\n"),
              "K keys the attachment at the frame on show");
    baked_again(key);
    cli_check(clips_are(R2D_SKELETON_TREE_CLIP_ON, R2D_SKELETON_TREE_CLIP_OFF) &&
                  (s_shown.tree[slot].key_state == R2D_SKELETON_EDITOR_KEY_KEYED),
              "the key button of the slot shows the key");
    (void)clip_pressed(key, "big dot");
    cli_check(EMBED_CALL(r2d_skeleton_visible.keyed, R2dSkeletonEditorCfg, .key = key, .at = slot) &&
                  view_holds(key, "\ntime 0.3\nroot.body.attachment()\n") &&
                  !view_holds(key, "attachment(\"big dot\")"),
              "the key button keys a slot that shows none in place of the key there");
    baked_again(key);
    (void)EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = 0u);
    stepped(key);
    cli_check(clips_are(R2D_SKELETON_TREE_CLIP_OFF, R2D_SKELETON_TREE_CLIP_ON),
              "before its first key a slot shows the attachment of the setup pose");
    cli_check(EMBED_CALL(r2d_skeleton_visible.keyed, R2dSkeletonEditorCfg, .key = key, .at = slot) &&
                  view_holds(key, "root.body.attachment(dot)\n"),
              "the key button keys the attachment on show with no change");
    baked_again(key);
    EMBED_CALL(r2d_skeleton_key.automatic, R2dSkeletonEditorCfg, .key = key);
    cli_check(clip_pressed(key, "big dot") && view_holds(key, "root.body.attachment(\"big dot\")\n") &&
                  !view_holds(key, "attachment(dot)"),
              "with Auto Key a press on a paperclip keys the slot at once");
    EMBED_CALL(r2d_skeleton_key.automatic, R2dSkeletonEditorCfg, .key = key);
}

// a skeleton with an arm that has a hand, and a `slot` on the root and on the hand
static const char s_limbs[] = "skeleton limbs\nx -8\ny -8\nsize 16 16\nfps 10\nimages art.svg\nbone root length 4\n"
                              "bone root.arm length 4\nbone root.arm.hand length 4\n"
                              "slot root.body attachment dot\nslot root.arm.hand.glove attachment dot\n"
                              "skin default\nattachment root.body.dot region\ncircle 0 0 2 color ff0000ff\nend\n"
                              "attachment root.arm.hand.glove.dot region\ncircle 5 5 1 color ff0000ff\nend\nend\n";

// a press on the visibility dot of the row, with the right button where `every` is 1, and what the editor then shows
static void dot_pressed(const char *key, unsigned int kind, const char *name, int every)
{
    EMBED_CALL(r2d_skeleton_hide.turned, R2dSkeletonEditorCfg, .at = row_found(kind, name), .every = every);
    stepped(key);
}

// 1 where the dots of the arm, the hand and the glove have the state `state`, and the viewport shows their bones thus
static int limbs_are(unsigned int state)
{
    const unsigned long long bones = (state == R2D_SKELETON_TREE_DOT_ON) ? 6ULL : 0ULL;
    return (s_shown.tree[row_found(REDDO2D_TREE_BONE, "arm")].viewport == state) &&
           (s_shown.tree[row_found(REDDO2D_TREE_BONE, "hand")].viewport == state) &&
           (s_shown.tree[row_found(REDDO2D_TREE_SLOT, "glove")].viewport == state) &&
           ((s_shown.bones_shown[0] & 6ULL) == bones);
}

static void hidden_checked(const char *key)
{
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    text_put(key, s_limbs);
    baked_again(key);
    const unsigned int whole = s_shown.frame->width;
    cli_check(limbs_are(R2D_SKELETON_TREE_DOT_ON) &&
                  (s_shown.tree[row_found(REDDO2D_TREE_ATTACHMENT, "dot")].viewport == R2D_SKELETON_TREE_DOT_NONE) &&
                  (s_shown.tree[row_found(REDDO2D_TREE_SKIN, "default")].viewport == R2D_SKELETON_TREE_DOT_NONE),
              "each bone and each slot has a visibility dot, and no other row has one");
    dot_pressed(key, REDDO2D_TREE_SLOT, "glove", 0);
    const unsigned int less = s_shown.frame->width;
    cli_check((less != 0u) && (less < whole) && view_is(key, s_limbs),
              "the dot of a slot hides its attachment in the viewport, and the text stays as it is");
    (void)cursor_put(key, 1u);
    text_put(key, s_limbs);
    baked_again(key);
    cli_check((s_shown.tree[row_found(REDDO2D_TREE_SLOT, "glove")].viewport == R2D_SKELETON_TREE_DOT_OFF) &&
                  (s_shown.frame->width == less),
              "a read of the text keeps the dot");
    dot_pressed(key, REDDO2D_TREE_SLOT, "body", 0);
    cli_check(s_shown.frame->width == 0u, "with the dot of each slot off the viewport shows no attachment");
    EMBED_CALL(r2d_skeleton_hide.none, R2dSkeletonEditorCfg, .key = key);
    stepped(key);
    cli_check(limbs_are(R2D_SKELETON_TREE_DOT_ON) && (s_shown.frame->width == whole),
              "Ctrl+H shows each bone and each slot again");
    dot_pressed(key, REDDO2D_TREE_BONE, "arm", 0);
    cli_check(((s_shown.bones_shown[0] & 7ULL) == 5ULL) && (s_shown.frame->width == whole),
              "the dot of a bone hides that bone alone");
    dot_pressed(key, REDDO2D_TREE_BONE, "arm", 0);
    dot_pressed(key, REDDO2D_TREE_BONE, "arm", 1);
    cli_check(limbs_are(R2D_SKELETON_TREE_DOT_OFF) && ((s_shown.bones_shown[0] & 1ULL) == 1ULL) &&
                  (s_shown.frame->width == less),
              "a press of the right button hides the bone with each bone and each slot under it");
    dot_pressed(key, REDDO2D_TREE_BONE, "arm", 1);
    cli_check(limbs_are(R2D_SKELETON_TREE_DOT_ON), "a second press of the right button shows them again");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    char key[NAME_MAX_LEN];
    if (!mesh_begun("skeleton_visible_tree", key))
    {
        return cli_on_check();
    }
    setup_checked(key);
    animate_checked(key);
    hidden_checked(key);
    return cli_on_check();
}
