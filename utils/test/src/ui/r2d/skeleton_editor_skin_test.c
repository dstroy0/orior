// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_skin_test.c: the skins of the skeleton editor, their attachments, their keys and their views. The
// check opens each skeleton of its own in a view and bakes it through the store of the sheets. Then it presses the
// view as a person does
#include "skeleton_editor_check.h"

// A skeleton with a skin bone. Its `slot` finds its `boundingbox` in the skin crown alone
static const char s_crown[] = "skeleton crown\n"
                              "x -8\n"
                              "y -8\n"
                              "size 16 16\n"
                              "bone root length 4\n"
                              "bone root.hat y 4 skin true\n"
                              "slot root.body attachment square\n"
                              "slot root.hat.cap attachment cap\n"
                              "skin default\n"
                              "attachment root.body.square region\n"
                              "rect -4 -4 8 8 color ff0000ff\n"
                              "end\n"
                              "end\n"
                              "skin crown bones root.hat\n"
                              "attachment root.hat.cap.cap boundingbox\n"
                              "vertices -2 -2 2 -2 2 2 -2 2\n"
                              "end\n"
                              "end\n";

// 1 where the outline of the `slot` cap shows its `boundingbox`
static int cap_shown(void)
{
    const R2dSkeletonEditorShown shown = shown_read();
    int found = 0;
    for (unsigned int at = 0u; at < shown.outline_count; at += 1u)
    {
        const int own = (shown.outlines[at].attachment != REDDO2D_NONE) &&
                        (shown.outlines[at].type == REDDO2D_ATTACHMENT_BOUNDINGBOX);
        found = found || own;
    }
    return found;
}

// The active skin of Spine. The skin default has no visibility dot, and each other skin has one. A press on the dot of
// crown makes it active: its skin bone shows its `slot`, and the outline of its `boundingbox` shows. A second press
// leaves no skin active
static void skin_checked(Work *work, const WindowFrame *frame)
{
    file_written("skel/crown.skeleton", s_crown);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/crown.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/crown.skeleton", s_crown, 1ULL);
    (void)editor_stepped(key, "skel/crown.skeleton");
    const unsigned int plain = tree_row_found(REDDO2D_TREE_SKIN, "default");
    const unsigned int crown = tree_row_found(REDDO2D_TREE_SKIN, "crown");
    cli_check((crown < shown_read().rows) && (shown_read().tree[plain].dot == R2D_SKELETON_TREE_DOT_NONE) &&
                  (shown_read().tree[crown].dot == R2D_SKELETON_TREE_DOT_OFF) && !cap_shown(),
              "the skin default has no visibility dot, and the dot of crown is off");
    int dot_x = 0;
    int dot_y = 0;
    cli_check(part_found(work, frame, R2D_SKELETONVIEW_ROW_BUTTONS + crown, &dot_x, &dot_y),
              "the visibility dot stands at the right of the row of the skin");
    const unsigned int placeholder = tree_row_found(REDDO2D_TREE_PLACEHOLDER, "cap");
    cli_check((placeholder < shown_read().rows) &&
                  (tree_row_found(REDDO2D_TREE_ATTACHMENT, "cap") == shown_read().rows),
              "the attachment of crown shows as a skin placeholder, with no attachment under it");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_ROW_BUTTONS + crown) == (int)WORK_TAKEN) &&
                  (shown_read().tree[crown + 1u].dot == R2D_SKELETON_TREE_DOT_ON) && cap_shown(),
              "a press on the dot makes crown active, and its skin bone shows the outline of its `boundingbox`");
    cli_check((tree_row_found(REDDO2D_TREE_ATTACHMENT, "cap") == (placeholder + 1u)) &&
                  (shown_read().tree[placeholder + 1u].depth == (shown_read().tree[placeholder].depth + 1u)),
              "the attachment of the active skin stands one deeper under its placeholder");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_ROW_BUTTONS + crown + 1u) == (int)WORK_TAKEN) &&
                  (shown_read().tree[crown].dot == R2D_SKELETON_TREE_DOT_OFF) && !cap_shown() &&
                  (tree_row_found(REDDO2D_TREE_ATTACHMENT, "cap") == shown_read().rows),
              "a second press leaves no skin active, and the placeholder has no attachment under it");
    const unsigned int skins = tree_row_found(REDDO2D_TREE_GROUP, "Skins");
    cli_check((shown_read().properties == R2D_SKELETON_PROPERTIES_NONE) &&
                  (pressed(work, frame, R2D_SKELETONVIEW_ROWS + skins) == (int)WORK_CURSOR) &&
                  (shown_read().properties == R2D_SKELETON_PROPERTIES_SKINS) && (shown_read().picked_row == skins),
              "a press on the group Skins picks it, and its properties show under the tree");
    int new_x = 0;
    int new_y = 0;
    cli_check(part_found(work, frame, R2D_SKELETONVIEW_PROPERTIES, &new_x, &new_y) &&
                  !part_found(work, frame, R2D_SKELETONVIEW_PROPERTIES + 1u, &new_x, &new_y),
              "New Skin stands alone under the tree");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES) == (int)WORK_EDITED) &&
                  view_holds(key, "end\nend\nskin skin\nend\n"),
              "New Skin puts the block of the skin skin after the last skin, at the end of the text");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_ROWS + crown) == (int)WORK_CURSOR) &&
                  (shown_read().properties == R2D_SKELETON_PROPERTIES_SKIN) && (shown_read().picked_row == crown),
              "a press on a skin ends the pick of the group Skins and picks the skin");
    const unsigned int cap = tree_row_found(REDDO2D_TREE_SLOT, "cap");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_ROWS + cap) == (int)WORK_CURSOR) &&
                  (shown_read().properties == R2D_SKELETON_PROPERTIES_SLOT) && (shown_read().picked_row == cap),
              "a press on a `slot` picks it, and New Skin Placeholder shows under the tree");
    cli_check(
        (pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES) == (int)WORK_EDITED) &&
            view_holds(key, "slot root.hat.cap attachment cap\nplaceholder root.hat.cap.placeholder\nskin default"),
        "New Skin Placeholder puts a `placeholder` statement after the statement of the `slot`");
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// Add to Skin and Remove of Spine. With crown active, its skin bone stands under it. A press on the bone root picks
// it, and Add to Skin puts it in crown with `skin true`, as one step of undo. A skin bone shows the skin icon, and a
// press on it picks the bone under the skin. The mode stays on until a second press.
// Remove takes the bone under crown out, and its key `skin` goes with it
static void link_checked(Work *work, const WindowFrame *frame)
{
    file_written("skel/link.skeleton", s_crown);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/link.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/link.skeleton", s_crown, 1ULL);
    (void)editor_stepped(key, "skel/link.skeleton");
    const unsigned int crown = tree_row_found(REDDO2D_TREE_SKIN, "crown");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROW_BUTTONS + crown);
    // the attachment of the active skin takes a row above the skin
    const unsigned int shifted = tree_row_found(REDDO2D_TREE_SKIN, "crown");
    const R2dSkeletonEditorShown active = shown_read();
    cli_check((active.tree[shifted + 1u].kind == REDDO2D_TREE_BONE) &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = active.tree[shifted + 1u].name, .other = "hat",
                             .cap = REDDO2D_CHAIN_BYTES) &&
                  (active.tree[shifted + 1u].depth == (active.tree[shifted].depth + 1u)),
              "the skin bone of the active skin stands under it");
    const unsigned int hat = tree_row_found(REDDO2D_TREE_BONE, "hat");
    cli_check((active.tree[hat].dot == R2D_SKELETON_TREE_DOT_SKIN) &&
                  (active.tree[shifted + 1u].dot == R2D_SKELETON_TREE_DOT_NONE) &&
                  (active.tree[tree_row_found(REDDO2D_TREE_BONE, "root")].dot == R2D_SKELETON_TREE_DOT_NONE),
              "a bone with `skin true` shows the skin icon, and a bone under its skin and a bone of no skin show none");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_ROW_BUTTONS + hat) == (int)WORK_CURSOR) &&
                  (shown_read().picked_row == (shifted + 1u)) &&
                  (shown_read().properties == R2D_SKELETON_PROPERTIES_UNLINK),
              "a press on the skin icon picks the bone under the active skin");
    const unsigned int root = tree_row_found(REDDO2D_TREE_BONE, "root");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_ROWS + root) == (int)WORK_CURSOR) &&
                  (shown_read().properties == R2D_SKELETON_PROPERTIES_LINK),
              "a press on a bone shows Add to Skin while a skin is active");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES) == (int)WORK_EDITED) &&
                  view_holds(key, "bone root length 4 skin true\n") &&
                  view_holds(key, "skin crown bones root.hat root\n") && (shown_read().skin_adding == 1u),
              "Add to Skin puts the bone in the active skin with `skin true`, and its mode stays on");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES) == (int)WORK_TAKEN) &&
                  (shown_read().skin_adding == 0u),
              "a second press of Add to Skin ends its mode");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    text_undone(key);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    cli_check(view_holds(key, "bone root length 4\n") && view_holds(key, "skin crown bones root.hat\n"),
              "one undo takes back both statements of Add to Skin");
    // the bone root goes from the middle of the frame 4 units across
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_GROUP, "Skins"));
    cli_check((arm_pressed(work, frame, 3.0f, 0.0f, 0u) == WORK_CURSOR) &&
                  (shown_read().properties == R2D_SKELETON_PROPERTIES_LINK),
              "a press on a bone in the viewport shows Add to Skin while a skin is active");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    text_undone(key);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    cli_check((shown_read().skin_adding == 1u) && !view_holds(key, "skin crown bones root.hat root\n") &&
                  (arm_pressed(work, frame, 3.0f, 0.0f, 0u) == WORK_EDITED) &&
                  view_holds(key, "bone root length 4 skin true\n") &&
                  view_holds(key, "skin crown bones root.hat root\n"),
              "while the mode is on, a press on a bone in the viewport puts it in the active skin");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    text_undone(key);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    cli_check((arm_pressed(work, frame, -7.0f, -7.0f, 0u) == WORK_TAKEN) &&
                  view_holds(key, "skin crown bones root.hat\n") && (shown_read().skin_adding == 1u),
              "while the mode is on, a press on no bone changes nothing");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)key_typed(work, frame, "Escape");
    const unsigned int under = tree_row_found(REDDO2D_TREE_SKIN, "crown") + 1u;
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_ROWS + under) == (int)WORK_CURSOR) &&
                  (shown_read().properties == R2D_SKELETON_PROPERTIES_UNLINK) && (shown_read().picked_row == under),
              "a press on the bone under the skin lights its row and shows Remove");
    (void)key_pressed(work, frame, R2D_SKELETONVIEW_TREE_BAR + 1u, 0, 0, 0u, 2u);
    (void)key_pressed(work, frame, R2D_SKELETONVIEW_TREE_BAR, 0, 0, 0u, 2u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check((shown_read().tree[under - 1u].closed != 0u) &&
                  (shown_read().tree[tree_row_found(REDDO2D_TREE_GROUP, "Skins")].closed == 0u),
              "Expand of the whole tree leaves the skins as they are");
    EMBED_CALL(r2d_skeleton_fold.turned, R2dSkeletonEditorCfg, .at = under - 1u);
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES) == (int)WORK_EDITED) &&
                  view_holds(key, "bone root.hat y 4\n") && view_holds(key, "skin crown\n"),
              "Remove takes the bone out of the skin, and with no other skin its key `skin` goes too");
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// The tree settings of Spine on a skeleton whose bone root.hat is a skin bone, with no active skin. At first, the
// viewport hides the bone that is not active, and the tree shows its row. The two skins stay open, each with a row of
// the bone. Hide skin bones and constraints hides the row under root alone. With Hide
// viewport skin bones off, each bone is active, and so the bone and its row show
static void skins_hidden_checked(Work *work, const WindowFrame *frame)
{
    const unsigned long long *bits = shown_read().bones_shown;
    cli_check(!shown_read().view_settings[R2D_SKELETON_SETTING_TREE_SKIN] &&
                  shown_read().view_settings[R2D_SKELETON_SETTING_VIEWPORT_SKIN] && ((bits[0] & 3ULL) == 1ULL) &&
                  (tree_rows_counted(REDDO2D_TREE_BONE, "hat") == 3u),
              "at first the viewport hides a skin bone that is not active, and the tree shows its row");
    EMBED_CALL(r2d_skeleton_sheet.setting_turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_TREE_SKIN);
    cli_check(shown_read().view_settings[R2D_SKELETON_SETTING_TREE_SKIN] &&
                  (tree_rows_counted(REDDO2D_TREE_BONE, "hat") == 2u),
              "Hide skin bones and constraints hides the row of the bone that is not active");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    EMBED_CALL(r2d_skeleton_sheet.setting_turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_VIEWPORT_SKIN);
    bits = shown_read().bones_shown;
    cli_check(!shown_read().view_settings[R2D_SKELETON_SETTING_VIEWPORT_SKIN] && ((bits[0] & 3ULL) == 3ULL) &&
                  (tree_rows_counted(REDDO2D_TREE_BONE, "hat") == 3u),
              "with Hide viewport skin bones off each bone is active, and the bone and its row show");
    EMBED_CALL(r2d_skeleton_sheet.setting_turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_TREE_SKIN);
    EMBED_CALL(r2d_skeleton_sheet.setting_turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_VIEWPORT_SKIN);
}

// A skin bone that two skins name. A press on its skin icon opens both skins and picks the bone under each of them, as
// Spine does. Remove then takes it out of both skins as one step of undo, and its key `skin` goes too
static void skins_every_checked(Work *work, const WindowFrame *frame)
{
    static const char s_helmed[] = "skeleton helmed\n"
                                   "size 16 16\n"
                                   "bone root length 4\n"
                                   "bone root.hat y 4 skin true\n"
                                   "skin crown bones root.hat\n"
                                   "end\n"
                                   "skin helm bones root.hat\n"
                                   "end\n";
    file_written("skel/helmed.skeleton", s_helmed);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/helmed.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/helmed.skeleton", s_helmed, 1ULL);
    (void)editor_stepped(key, "skel/helmed.skeleton");
    const unsigned int hat = tree_row_found(REDDO2D_TREE_BONE, "hat");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_ROW_BUTTONS + hat) == (int)WORK_CURSOR),
              "a press on the skin icon of a bone that no active skin names takes the press");
    const R2dSkeletonEditorShown opened = shown_read();
    const unsigned int crown = tree_row_found(REDDO2D_TREE_SKIN, "crown");
    const unsigned int helm = tree_row_found(REDDO2D_TREE_SKIN, "helm");
    cli_check((helm == (crown + 2u)) && (opened.tree[crown + 1u].kind == REDDO2D_TREE_BONE) &&
                  (opened.tree[helm + 1u].kind == REDDO2D_TREE_BONE) && (opened.tree[crown + 1u].picked == 1u) &&
                  (opened.tree[helm + 1u].picked == 1u) && (opened.tree[hat].picked == 0u) &&
                  (opened.properties == R2D_SKELETON_PROPERTIES_UNLINK),
              "the skin icon opens each skin that names the bone and picks it under each, and Remove shows");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES) == (int)WORK_EDITED) &&
                  view_holds(key, "skin crown\nend\nskin helm\nend\n") && view_holds(key, "bone root.hat y 4\n"),
              "Remove takes the bone out of each skin, and its key `skin` goes too");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    text_undone(key);
    cli_check(view_holds(key, s_helmed), "one undo takes back each statement of Remove");
    skins_hidden_checked(work, frame);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// 1 where the names `one` and `other` are the same
static int names_same(const char *one, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one, .other = other, .cap = REDDO2D_CHAIN_BYTES) !=
           EMBED_FALSE;
}

// The keys of the skins. Crown has the skin bone hat and the path band, and helm has the path rim as crown has it. With
// no active skin, the Dopesheet and the Graph show the keys of root alone. A press on the dot of crown shows those of
// hat and of band too, and helm shows neither. Show all skin attachments shows the deform of band with no active skin,
// and the attachment of each skin under its placeholder
static void skins_keys_checked(Work *work, const WindowFrame *frame)
{
    static const char s_dressed[] = "skeleton dressed\n"
                                    "size 16 16\n"
                                    "fps 2\n"
                                    "bone root length 4\n"
                                    "bone root.hat y 4 skin true\n"
                                    "slot root.trim\n"
                                    "skin crown bones root.hat\n"
                                    "attachment root.trim.rim path\n"
                                    "vertices -8 3 -6 3 -4 3\n"
                                    "vertices 4 3 6 3 8 3\n"
                                    "end\n"
                                    "attachment root.trim.band path\n"
                                    "vertices -8 3 -6 3 -4 3\n"
                                    "vertices 4 3 6 3 8 3\n"
                                    "end\n"
                                    "end\n"
                                    "skin helm\n"
                                    "attachment root.trim.rim path\n"
                                    "vertices -8 3 -6 3 -4 3\n"
                                    "vertices 4 3 6 3 8 3\n"
                                    "end\n"
                                    "end\n"
                                    "animation sway\n"
                                    "time 0\n"
                                    "root.rotate(deg 0)\n"
                                    "root.hat.rotate(deg 0)\n"
                                    "root.trim.deform(band skin crown)\n"
                                    "end\n";
    file_written("skel/dressed.skeleton", s_dressed);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/dressed.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/dressed.skeleton", s_dressed, 1ULL);
    (void)editor_stepped(key, "skel/dressed.skeleton");
    (void)pressed(work, frame, R2D_SKELETONVIEW_MODE + 1u);
    cli_check(shown_read().sheet_rows == 2u, "with no active skin, the Dopesheet shows the overview and root alone");
    const unsigned int crown = tree_row_found(REDDO2D_TREE_SKIN, "crown");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_ROW_BUTTONS + crown) == (int)WORK_TAKEN) &&
                  (shown_read().sheet_rows == 3u) && (shown_read().sheet[0].keys == 3u),
              "a press on the dot of crown shows the keys of its skin bone and the deform of its path at once");
    const unsigned int helm = tree_row_found(REDDO2D_TREE_SKIN, "helm");
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_ROW_BUTTONS + helm) == (int)WORK_TAKEN) &&
                  (shown_read().sheet_rows == 2u),
              "a press on the dot of helm hides the keys of crown at once");
    const unsigned int dotted = tree_row_found(REDDO2D_TREE_SKIN, "helm");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROW_BUTTONS + dotted);
    cli_check(!shown_read().view_settings[R2D_SKELETON_SETTING_SKIN_ATTACHMENTS],
              "Show all skin attachments starts off");
    EMBED_CALL(r2d_skeleton_sheet.setting_turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_SKIN_ATTACHMENTS);
    cli_check((shown_read().sheet_rows == 2u) && (shown_read().sheet[1].keys == 2u),
              "with Show all skin attachments on, the deform shows with no active skin");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    const unsigned int rim = tree_row_found(REDDO2D_TREE_PLACEHOLDER, "rim");
    const R2dSkeletonEditorShown every = shown_read();
    cli_check(
        (rim + 2u < every.rows) && (every.tree[rim + 1u].kind == REDDO2D_TREE_ATTACHMENT) &&
            (every.tree[rim + 2u].kind == REDDO2D_TREE_ATTACHMENT) &&
            EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = every.tree[rim + 1u].skin, .other = "crown",
                       .cap = REDDO2D_CHAIN_BYTES) &&
            EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = every.tree[rim + 2u].skin, .other = "helm",
                       .cap = REDDO2D_CHAIN_BYTES) &&
            (every.tree[rim].skin[0] == '\0') && (every.tree[rim + 1u].key_state == R2D_SKELETON_EDITOR_KEY_OFF),
        "the attachment of each skin stands under the placeholder with the name of its skin, and with no key button");
    (void)EMBED_CALL(r2d_skeleton_lists.pinned, R2dSkeletonEditorCfg, .at = tree_row_found(REDDO2D_TREE_SKIN, "helm"));
    EMBED_CALL(r2d_skeleton_size.put, R2dSkeletonSizeCfg, .at = R2D_SKELETON_SIZE_PINNED, .value = 1u);
    (void)stepped_at(key, 0ULL);
    const R2dSkeletonEditorShown pinned = shown_read();
    const unsigned int alone = tree_row_found(REDDO2D_TREE_PLACEHOLDER, "rim");
    cli_check((pinned.tree[alone + 1u].kind == REDDO2D_TREE_ATTACHMENT) &&
                  names_same(pinned.tree[alone + 1u].skin, "helm") &&
                  (pinned.tree[alone + 2u].kind != REDDO2D_TREE_ATTACHMENT),
              "with Only pinned skins on, the attachments of the pinned skins alone stand there");
    EMBED_CALL(r2d_skeleton_size.put, R2dSkeletonSizeCfg, .at = R2D_SKELETON_SIZE_PINNED, .value = 0u);
    (void)EMBED_CALL(r2d_skeleton_lists.pinned, R2dSkeletonEditorCfg, .at = tree_row_found(REDDO2D_TREE_SKIN, "helm"));
    (void)stepped_at(key, 0ULL);
    EMBED_CALL(r2d_skeleton_sheet.setting_turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_SKIN_ATTACHMENTS);
    EMBED_CALL(r2d_skeleton_sheet.setting_turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_VIEWPORT_SKIN);
    cli_check(shown_read().sheet_rows == 3u,
              "with Hide viewport skin bones off, the keys of the skin bone show with no active skin");
    EMBED_CALL(r2d_skeleton_sheet.setting_turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_VIEWPORT_SKIN);
    (void)pressed(work, frame, R2D_SKELETONVIEW_TAB + R2D_SKELETON_EDITOR_GRAPH);
    const unsigned int graph = shown_read().graph_rows;
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROW_BUTTONS + tree_row_found(REDDO2D_TREE_SKIN, "crown"));
    const unsigned int graph_crown = shown_read().graph_rows;
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROW_BUTTONS + tree_row_found(REDDO2D_TREE_SKIN, "helm"));
    cli_check((graph != 0u) && (graph_crown > graph) && (shown_read().graph_rows == graph),
              "the Graph shows the curves of the skin bone while crown is active, and not while helm is");
    (void)pressed(work, frame, R2D_SKELETONVIEW_TAB + R2D_SKELETON_EDITOR_DOPESHEET);
    (void)pressed(work, frame, R2D_SKELETONVIEW_MODE);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// Keep current attachment of Delete. The attachment of the active skin goes to the `slot`, and the one of the other
// skin goes with the placeholder. The skeleton has no skin `default` before that, and one undo takes back each part
static void skins_kept_checked(Work *work, const WindowFrame *frame)
{
    static const char s_worn[] = "skeleton worn\nsize 16 16\nfps 2\nbone root length 4\nslot root.trim attachment rim\n"
                                 "skin crown\nattachment root.trim.rim point x 1\nend\n"
                                 "skin helm\nattachment root.trim.rim point x 2\nend\n";
    file_written("skel/worn.skeleton", s_worn);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/worn.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/worn.skeleton", s_worn, 1ULL);
    (void)editor_stepped(key, "skel/worn.skeleton");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROW_BUTTONS + tree_row_found(REDDO2D_TREE_SKIN, "helm"));
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    (void)name_clicked(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_PLACEHOLDER, "rim"), 0u);
    const unsigned int keep = R2D_SKELETONVIEW_TREE_EDIT + R2D_SKELETONVIEW_TREE_EDIT_OK - 1u;
    int x = 0;
    int y = 0;
    cli_check((key_typed(work, frame, "Delete") == (int)WORK_TAKEN) && loom_asks(R2D_SKELETON_TREE_DELETE, "rim") &&
                  part_found(work, frame, keep, &x, &y),
              "Delete of a placeholder that the active skin fills offers Keep current attachment");
    (void)pressed(work, frame, keep);
    cli_check((key_typed(work, frame, "Enter") == (int)WORK_EDITED) &&
                  view_holds(key,
                             "slot root.trim attachment rim\nskin default\nattachment root.trim.rim point x 2\nend\n"
                             "skin crown\nend\nskin helm\nend\n"),
              "the attachment of the active skin goes to the slot, and the other one goes");
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    text_undone(key);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    cli_check(view_holds(key, s_worn), "one undo takes back the delete and the move");
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// The names under the placeholders. The placeholder head shows the skin icon before its name, the icon that the skin
// bone hat has at the right of its row. The mesh of the skin girl shows its own name girl/head. Hide skin names then
// leaves out the start girl/ while girl is active, and not with no active skin. The name of the skin itself stays whole
static void skin_names_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    static const char s_girl[] = "skeleton girl\n"
                                 "size 16 16\n"
                                 "bone root length 4\n"
                                 "bone root.hat y 4 skin true\n"
                                 "slot root.trim\n"
                                 "skin girl bones root.hat\n"
                                 "attachment root.trim.head mesh path girl/head\n"
                                 "uvs 0 0 1 0 0 1\n"
                                 "triangles 0 1 2\n"
                                 "vertices 0 0 4 0 0 4\n"
                                 "end\n"
                                 "end\n";
    file_written("skel/girl.skeleton", s_girl);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/girl.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/girl.skeleton", s_girl, 1ULL);
    (void)editor_stepped(key, "skel/girl.skeleton");
    // the draw takes the icons, and the check draws over a clear raster
    EMBED_CALL(window_icons.init, IconsCfg, .shapes = r2d_icons, .shapes_count = R2D_ICONS_COUNT);
    memor.set(&(MemoriaCfg){.dst = raster->pixels,
                            .val = 0,
                            .bytes = (unsigned long long)raster->width * raster->height * EMBED_SIZEOF(Color)});
    EMBED_CALL(window_work.draw, WorkCfg, .work_read = work, .frame = frame, .raster = raster, .palette = palette);
    const unsigned int head = tree_row_found(REDDO2D_TREE_PLACEHOLDER, "head");
    const unsigned int hat = tree_row_found(REDDO2D_TREE_BONE, "hat");
    const R2dSkeletonEditorShown first = shown_read();
    // a row of the tree is a few rows down, and its depth is small
    const Rect tree = tree_body(frame);
    const int left = tree.x;
    const int inset = R2D_SKELETONVIEW_ROW / 6;
    const int side = R2D_SKELETONVIEW_ROW - (2 * inset);
    const int head_x = left + TREE_ROW_PAD + ((int)first.tree[head].depth * TREE_ROW_STEP) + R2D_SKELETONVIEW_TWISTY;
    const int hat_x = left + tree.width - side - (2 * inset);
    const int head_y = tree.y + ((int)head * R2D_SKELETONVIEW_ROW) + inset;
    const int hat_y = tree.y + ((int)hat * R2D_SKELETONVIEW_ROW) + inset;
    unsigned int same = 0u;
    unsigned int drawn_pixels = 0u;
    for (int at = 0; at < (side * side); at += 1)
    {
        const Color one = pixel_at(raster, head_x + (at % side), head_y + (at / side));
        same += (unsigned int)(one == pixel_at(raster, hat_x + (at % side), hat_y + (at / side)));
        drawn_pixels += (unsigned int)(one != palette->surface);
    }
    // the sides of an icon are positive
    cli_check((same == (unsigned int)(side * side)) && (drawn_pixels != 0u),
              "a placeholder shows the skin icon before its name");
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROW_BUTTONS + tree_row_found(REDDO2D_TREE_SKIN, "girl"));
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    const unsigned int own = tree_row_found(REDDO2D_TREE_ATTACHMENT, "girl/head");
    cli_check((own == (head + 1u)) && (shown_read().tree[own].hidden == 0u) &&
                  !shown_read().view_settings[R2D_SKELETON_SETTING_SKIN_NAMES],
              "the mesh of the active skin shows its own name under the placeholder, and Hide skin names starts off");
    EMBED_CALL(r2d_skeleton_sheet.setting_turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_SKIN_NAMES);
    cli_check(shown_read().view_settings[R2D_SKELETON_SETTING_SKIN_NAMES] && (shown_read().tree[own].hidden == 5u) &&
                  (shown_read().tree[tree_row_found(REDDO2D_TREE_SKIN, "girl")].hidden == 0u),
              "Hide skin names leaves out the name of the active skin and its slash, and the skin keeps its name");
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    EMBED_CALL(r2d_skeleton_sheet.setting_turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_SKIN_ATTACHMENTS);
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROW_BUTTONS + tree_row_found(REDDO2D_TREE_SKIN, "girl"));
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(shown_read().tree[tree_row_found(REDDO2D_TREE_ATTACHMENT, "girl/head")].hidden == 0u,
              "with no active skin, Hide skin names leaves each name whole");
    EMBED_CALL(r2d_skeleton_sheet.setting_turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_SKIN_ATTACHMENTS);
    EMBED_CALL(r2d_skeleton_sheet.setting_turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_SKIN_NAMES);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// The workflow of Create in Spine. With the parent bone and attachments selected, a press takes the slots of the
// attachments to a new bone with the name of the first `slot`. Each attachment stays in its place, also from another
// bone than the parent. The drag gives the length, and one undo takes back all of it
static void slotted_checked(Work *work, const WindowFrame *frame)
{
    static const char s_cabinet[] = "skeleton cabinet\n"
                                    "x -8\n"
                                    "y -8\n"
                                    "size 16 16\n"
                                    "fps 2\n"
                                    "bone root\n"
                                    "bone root.left x -4\n"
                                    "bone root.right x 4 rotation 180\n"
                                    "slot root.left.body attachment body\n"
                                    "slot root.right.plate attachment plate\n"
                                    "slot root.right.zone attachment zone\n"
                                    "skin default\n"
                                    "attachment root.left.body.body region x 0 y 0 width 6 height 6\n"
                                    "rect -3 -3 6 6 color ff0000ff\n"
                                    "end\n"
                                    "attachment root.right.plate.plate region x 0 y 0 width 6 height 6\n"
                                    "rect -3 -3 6 6 color 00ff00ff\n"
                                    "end\n"
                                    "attachment root.right.zone.zone boundingbox\n"
                                    "vertices 0 3 3 3 0 6\n"
                                    "end\n"
                                    "end\n";
    file_written("skel/cabinet.skeleton", s_cabinet);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/cabinet.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/cabinet.skeleton", s_cabinet, 1ULL);
    (void)editor_stepped(key, "skel/cabinet.skeleton");
    EMBED_CALL(r2d_skeleton_editor.picked, R2dSkeletonEditorCfg, .tool = R2D_SKELETON_TOOL_CREATE,
               .axes = REDDO2D_AXES_LOCAL);
    (void)pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_BONE, "root"));
    row_added(work, frame, tree_row_found(REDDO2D_TREE_ATTACHMENT, "plate"));
    row_added(work, frame, tree_row_found(REDDO2D_TREE_ATTACHMENT, "body"));
    row_added(work, frame, tree_row_found(REDDO2D_TREE_ATTACHMENT, "zone"));
    (void)editor_stepped(key, "skel/cabinet.skeleton");
    cli_check((slot_picks() == 7ULL) && (arm_picks() == 1ULL), "the parent and the attachments are the selection");
    cli_check((arm_pressed(work, frame, 0.0f, -6.0f, 0u) == WORK_EDITED) &&
                  view_holds(key, "bone root.right x 4 rotation 180\nbone root.plate x 0 y -6\n") &&
                  view_holds(key, "slot root.plate.body attachment body\nslot root.plate.plate attachment plate\n"
                                  "slot root.plate.zone attachment zone\n"),
              "a press with Create takes the slots to a new bone with the name of the first `slot`");
    cli_check(view_holds(key, "root.plate.body.body region x -4 y 6 width 6 height 6\n") &&
                  view_holds(key, "root.plate.plate.plate region x 4 y 6 width 6 height 6 rotation -180\n") &&
                  view_holds(key, "root.plate.zone.zone boundingbox\nvertices 4 3 1 3 4 0\n"),
              "each attachment stays in its place, from the bone that it was on");
    cli_check((arm_moved(work, frame, 0.0f, -3.0f) == WORK_EDITED) &&
                  view_holds(key, "bone root.plate x 0 y -6 rotation 90 length 3\n") &&
                  view_holds(key, "root.plate.body.body region x 6 y 4 width 6 height 6 rotation -90\n"),
              "the drag points the new bone, and its attachments stay");
    Position cursor = {0ULL, 0ULL};
    cli_check(EMBED_CALL(r2d_text.cursor, R2dTextCfg, .key = key, .cursor = &cursor) && (cursor.line == 8ULL),
              "the new bone is the selection");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, s_cabinet), "one undo takes back the bone, the slots and the attachments");
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// the attachment of the one outline on show, by its line in the text of the check, 0 for none
static unsigned int list_outlined(void)
{
    const R2dSkeletonEditorShown shown = shown_read();
    return (shown.outline_count != 0u) && (shown.outlines[0].attachment != REDDO2D_NONE)
               ? (shown.outlines[0].attachment + 1u)
               : 0u;
}

// The Animations view and the Skins view of Spine. A press on a name makes it the active one, and a pin keeps a skin on
// show. The top pin wins, and the active skin wins over each pin where it has none
static void lists_checked(Work *work, const WindowFrame *frame)
{
    static const char s_pinned[] = "skeleton pinned\n"
                                   "x -8\n"
                                   "y -8\n"
                                   "size 16 16\n"
                                   "fps 2\n"
                                   "bone root length 4\n"
                                   "slot root.trim attachment rim\n"
                                   "skin default\n"
                                   "end\n"
                                   "skin crown\n"
                                   "attachment root.trim.rim boundingbox\n"
                                   "vertices -6 -6 -2 -6 -2 -2\n"
                                   "end\n"
                                   "end\n"
                                   "skin helm\n"
                                   "attachment root.trim.rim boundingbox\n"
                                   "vertices 2 2 6 2 6 6\n"
                                   "end\n"
                                   "end\n"
                                   "animation nod\n"
                                   "time 0\n"
                                   "root.rotate(deg 0)\n"
                                   "end\n"
                                   "animation sway\n"
                                   "time 0\n"
                                   "root.rotate(deg 0)\n"
                                   "time 1\n"
                                   "root.rotate(deg 10)\n"
                                   "end\n";
    file_written("skel/pinned.skeleton", s_pinned);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/pinned.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/pinned.skeleton", s_pinned, 1ULL);
    (void)editor_stepped(key, "skel/pinned.skeleton");
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_SKINS);
    const unsigned int skins = R2D_SKELETON_LIST_SKINS;
    const unsigned int pins = R2D_SKELETON_LIST_PINS;
    cli_check((shown_read().lists.count[skins] == 3u) && list_holds(skins, 0u, "default") &&
                  list_holds(skins, 1u, "crown") && list_holds(skins, 2u, "helm") && (list_outlined() == 0u),
              "the Skins view lists each skin, and with no active skin the `slot` shows nothing");
    (void)list_pressed(work, frame, R2D_SKELETONVIEW_SKINS + R2D_SKELETONVIEW_LIST_NAME + 2u, 1u);
    const unsigned int helm = list_outlined();
    const unsigned int row = shown_read().lists.rows[skins][2];
    cli_check((helm != 0u) && (shown_read().lists.active[1] == row) &&
                  (shown_read().tree[row].dot == R2D_SKELETON_TREE_DOT_ON),
              "a press on a name makes the skin the active one, as its visibility dot does");
    (void)list_pressed(work, frame, R2D_SKELETONVIEW_SKINS + R2D_SKELETONVIEW_LIST_PIN + 1u, 1u);
    cli_check((shown_read().lists.count[pins] == 1u) && list_holds(pins, 0u, "crown") &&
                  (shown_read().lists.pinned == 2u) && (list_outlined() == helm),
              "a press on a pin puts the skin into the pinned skins, and the active skin wins over it");
    (void)list_pressed(work, frame, R2D_SKELETONVIEW_SKINS + R2D_SKELETONVIEW_LIST_NAME, 1u);
    const unsigned int crown = list_outlined();
    cli_check((crown != 0u) && (crown != helm) && (shown_read().lists.active[1] == REDDO2D_NONE),
              "a press on `default` makes no skin active, and the pinned skin stays on show");
    (void)arm_pressed(work, frame, -6.0f, -6.0f, 0u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(shown_read().shape_slot == REDDO2D_NONE,
              "a press in the viewport takes no attachment of a skin that is not active");
    (void)list_pressed(work, frame, R2D_SKELETONVIEW_SKINS + R2D_SKELETONVIEW_LIST_PIN + 2u, 1u);
    cli_check(list_holds(pins, 0u, "helm") && list_holds(pins, 1u, "crown") && (list_outlined() == helm),
              "a new pin goes on top, and the top pin wins");
    int x = 0;
    int y = 0;
    int lower_x = 0;
    int lower_y = 0;
    const unsigned int first = R2D_SKELETONVIEW_SKINS + R2D_SKELETONVIEW_LIST_PINNED;
    const int found = part_found(work, frame, first, &x, &y) && part_found(work, frame, first + 1u, &lower_x, &lower_y);
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = work, .frame = frame, .index = first, .x = x, .y = y);
    (void)moved_to(work, frame, lower_x, lower_y, 0u);
    const unsigned int held = shown_read().lists.held;
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(found && (held == 2u) && (shown_read().lists.held == 0u) && list_holds(pins, 0u, "crown") &&
                  list_holds(pins, 1u, "helm") && (list_outlined() == crown),
              "a drag of a pinned skin changes the order, and the viewport follows");
    const int made = list_pressed(work, frame, R2D_SKELETONVIEW_SKINS + R2D_SKELETONVIEW_LIST_BUTTON, 1u);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = EMBED_NULL);
    cli_check((made == (int)WORK_EDITED) && (shown_read().lists.count[skins] == 4u) && list_holds(pins, 0u, "crown") &&
                  list_holds(pins, 1u, "helm"),
              "New makes a skin, and the pins stay on their skins");
    text_undone(key);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = EMBED_NULL);
    (void)list_pressed(work, frame, R2D_SKELETONVIEW_SKINS + R2D_SKELETONVIEW_LIST_UNPIN, 1u);
    (void)list_pressed(work, frame, R2D_SKELETONVIEW_SKINS + R2D_SKELETONVIEW_LIST_UNPIN, 1u);
    cli_check((shown_read().lists.count[pins] == 0u) && (shown_read().lists.pinned == 0u) && (list_outlined() == 0u),
              "a press on the pin of a pinned skin takes it off");
    (void)list_pressed(work, frame, R2D_SKELETONVIEW_SKINS + R2D_SKELETONVIEW_LIST_NAME + 1u, 2u);
    cli_check(loom_asks(R2D_SKELETON_TREE_RENAME, "crown"), "a double press on a name opens Rename");
    (void)key_typed(work, frame, "Escape");
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_SKINS);
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_ANIMATIONS);
    const unsigned int animations = R2D_SKELETON_LIST_ANIMATIONS;
    cli_check((shown_read().lists.count[animations] == 2u) && list_holds(animations, 0u, "nod") &&
                  list_holds(animations, 1u, "sway"),
              "the Animations view lists each animation");
    (void)list_pressed(work, frame, R2D_SKELETONVIEW_ANIMATIONS + R2D_SKELETONVIEW_LIST_NAME + 1u, 1u);
    cli_check((shown_read().mode == R2D_SKELETON_EDITOR_ANIMATE) && (shown_read().span->frames == 2u) &&
                  (shown_read().lists.active[0] == shown_read().lists.rows[animations][1]),
              "a press on a name makes the animation the active one in animate mode");
    cli_check((right_pressed(work, frame, R2D_SKELETONVIEW_ANIMATIONS + R2D_SKELETONVIEW_LIST_NAME) == WORK_CURSOR) &&
                  (shown_read().lists.active[0] == shown_read().lists.rows[animations][1]),
              "a right press on a name selects the animation in the tree, and the active one stays");
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_ANIMATIONS);
    (void)pressed(work, frame, R2D_SKELETONVIEW_MODE);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
}

// a press of the middle button on the folder `name` of the tree, with `clicks` presses in a row, and its release
static unsigned int folder_gathered(Work *work, const WindowFrame *frame, const char *name, unsigned int clicks)
{
    const unsigned int index = R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_FOLDER, name);
    int x = 0;
    int y = 0;
    const int found = part_found(work, frame, index, &x, &y);
    const unsigned int answer = found ? EMBED_CALL(window_work.middle_press, WorkCfg, .work = work, .frame = frame,
                                                   .index = index, .x = x, .y = y, .clicks = clicks)
                                      : WORK_NOTHING;
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    return answer;
}

// 1 where the selection has the event `name`
static int event_taken(const char *name)
{
    return shown_read().tree[tree_row_found(REDDO2D_TREE_EVENT, name)].taken != 0u;
}

// The middle button on a folder, and Reset of the order of the constraints in one
static void drawer_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    static const char s_drawer[] = "skeleton drawer\n"
                                   "x -8\n"
                                   "y -8\n"
                                   "size 32 32\n"
                                   "fps 10\n"
                                   "bone root\n"
                                   "bone root.arm length 8\n"
                                   "bone root.aim\n"
                                   "event step\n"
                                   "event attacks/hit\n"
                                   "event attacks/heavy/slam\n"
                                   "event attacks/swing\n"
                                   "ik legs/reach bones root.arm target root.aim order 0\n"
                                   "ik near bones root.arm target root.aim order 1\n"
                                   "transform legs/lead bones root.aim target root order 2\n";
    file_written("skel/drawer.skeleton", s_drawer);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/drawer.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/drawer.skeleton", s_drawer, 1ULL);
    (void)editor_stepped(key, "skel/drawer.skeleton");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    drawn(raster, work, frame, palette);
    (void)loom_pressed(work, frame, REDDO2D_TREE_EVENT, "step", 1u);
    cli_check((folder_gathered(work, frame, "attacks", 1u) == WORK_CURSOR) && event_taken("attacks/hit") &&
                  event_taken("attacks/swing") && !event_taken("attacks/heavy/slam") && !event_taken("step"),
              "a press of the middle button on a folder selects the records in it");
    cli_check((folder_gathered(work, frame, "attacks", 2u) == WORK_CURSOR) && event_taken("attacks/hit") &&
                  event_taken("attacks/swing") && event_taken("attacks/heavy/slam"),
              "a double press selects the records of its folders too");
    (void)loom_pressed(work, frame, REDDO2D_TREE_FOLDER, "legs", 1u);
    cli_check((pressed(work, frame, R2D_SKELETONVIEW_PROPERTIES) == (int)WORK_EDITED) &&
                  view_holds(key, "ik legs/reach bones root.arm target root.aim order 2\n") &&
                  view_holds(key, "ik near bones root.arm target root.aim order 1\n") &&
                  view_holds(key, "transform legs/lead bones root.aim target root order 0\n"),
              "Reset of a folder of constraints changes the order in the folder");
    cli_check((shown_read().picked_row < shown_read().rows) &&
                  (shown_read().tree[shown_read().picked_row].kind == REDDO2D_TREE_FOLDER),
              "and the folder stays the pick");
    arm_undone(work, frame, key);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
    view_ended(key);
}

// the row `at` of Draw Order, 0 for the group
static const R2dSkeletonTreeRow *wardrobe_row(unsigned int at)
{
    return &shown_read().tree[tree_row_found(REDDO2D_TREE_GROUP, "Draw Order") + at];
}

// 1 where the row `at` of Draw Order has the kind `kind` and the name `name`
static int wardrobe_shows(unsigned int at, unsigned int kind, const char *name)
{
    const R2dSkeletonTreeRow *const row = wardrobe_row(at);
    return (row->kind == kind) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = row->name, .other = name, .cap = REDDO2D_CHAIN_BYTES);
}

// The folders of the slots under Draw Order, as Spine has them. New Folder and a drag give a `slot` its folder, and a
// folder moves in the order with each `slot` in it. A key of the draw order can part a folder in animate mode
static void wardrobe_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    static const char s_wardrobe[] = "skeleton wardrobe\n"
                                     "x -8\n"
                                     "y -8\n"
                                     "size 32 32\n"
                                     "fps 10\n"
                                     "bone root\n"
                                     "slot root.back\n"
                                     "slot root.hair/one\n"
                                     "slot root.hair/two\n"
                                     "slot root.face\n"
                                     "animation swap\n"
                                     "time 0\n"
                                     "root.back.draworder(1)\n"
                                     "time 1\n"
                                     "root.back.draworder(0)\n"
                                     "end\n";
    file_written("skel/wardrobe.skeleton", s_wardrobe);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/wardrobe.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/wardrobe.skeleton", s_wardrobe, 1ULL);
    (void)editor_stepped(key, "skel/wardrobe.skeleton");
    drawn(raster, work, frame, palette);
    cli_check(wardrobe_shows(1u, REDDO2D_TREE_DRAWN, "face") && wardrobe_shows(2u, REDDO2D_TREE_FOLDER, "hair") &&
                  wardrobe_shows(3u, REDDO2D_TREE_DRAWN, "hair/two") && (wardrobe_row(3u)->hidden == 5u) &&
                  wardrobe_shows(4u, REDDO2D_TREE_DRAWN, "hair/one") && (wardrobe_row(4u)->depth == 2u) &&
                  wardrobe_shows(5u, REDDO2D_TREE_DRAWN, "back"),
              "the slots of a folder stand under it, that in front first");

    const unsigned int group = tree_row_found(REDDO2D_TREE_GROUP, "Draw Order");
    (void)key_pressed(work, frame, R2D_SKELETONVIEW_ROWS + group + 2u, 0, 0, 0u, 1u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check((key_typed(work, frame, "+") == (int)WORK_EDITED) &&
                  view_holds(key, "slot root.back\nslot root.face\nslot root.hair/one\nslot root.hair/two\n") &&
                  wardrobe_shows(1u, REDDO2D_TREE_FOLDER, "hair") && (shown_read().picked_row == (group + 1u)),
              "the key + moves the folder over the next slot, and the folder stays the pick");
    arm_undone(work, frame, key);

    (void)key_pressed(work, frame, R2D_SKELETONVIEW_ROWS + group + 1u, 0, 0, 0u, 1u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check(EMBED_CALL(r2d_skeleton_draw_order.placed, R2dSkeletonEditorCfg, .key = key, .at = group + 1u,
                         .to = group + 4u, .part = 2u) &&
                  view_holds(key, "slot root.back\nslot root.hair/one\nslot root.hair/face\nslot root.hair/two\n") &&
                  wardrobe_shows(3u, REDDO2D_TREE_DRAWN, "hair/face"),
              "a slot in a gap of the folder goes into the folder");
    arm_undone(work, frame, key);
    cli_check(view_holds(key, "slot root.hair/two\nslot root.face\n"), "one undo takes back the order and the folder");
    cli_check(EMBED_CALL(r2d_skeleton_draw_order.placed, R2dSkeletonEditorCfg, .key = key, .at = group + 2u,
                         .to = group + 6u, .part = 1u) &&
                  view_holds(key, "slot root.hair/one\nslot root.hair/two\nslot root.back\nslot root.face\n") &&
                  wardrobe_shows(3u, REDDO2D_TREE_FOLDER, "hair"),
              "a folder goes to the back with its slots in their order");
    arm_undone(work, frame, key);
    cli_check(!EMBED_CALL(r2d_skeleton_draw_order.placed, R2dSkeletonEditorCfg, .key = key, .at = group + 2u,
                          .to = group + 4u, .part = 1u),
              "a folder takes no place between its own slots");

    (void)loom_pressed(work, frame, REDDO2D_TREE_SLOT, "back", 1u);
    cli_check((EMBED_CALL(r2d_skeleton_tree.foldered, R2dSkeletonEditorCfg, .key = key) != 0) &&
                  view_holds(key, "slot root.folder/back\n") && view_holds(key, "root.folder/back.draworder(1)\n") &&
                  loom_asks(R2D_SKELETON_TREE_RENAME, "folder"),
              "New Folder takes a slot, and its keys follow");
    (void)key_typed(work, frame, "Escape");
    arm_undone(work, frame, key);

    const unsigned int one = tree_row_found(REDDO2D_TREE_SLOT, "hair/one");
    cli_check((shown_read().tree[one].hidden == 5u) && (shown_read().tree[one].pathed == 0u),
              "a slot under its bone shows its own name");
    EMBED_CALL(r2d_skeleton_sheet.setting_turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_SLOT_PATHS);
    cli_check(shown_read().tree[one].pathed == 1u, "Show slot paths shows the folder with the name");
    drawn(raster, work, frame, palette);
    EMBED_CALL(r2d_skeleton_sheet.setting_turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_SLOT_FOLDERS);
    const R2dSkeletonTreeRow *const under = &shown_read().tree[tree_row_found(REDDO2D_TREE_SLOT, "hair/one")];
    cli_check((under->depth == 2u) && (under->pathed == 0u) && (under[-1].kind == REDDO2D_TREE_FOLDER) &&
                  (under[-1].records == REDDO2D_TREE_SLOT),
              "Show slot folders under bones puts the slots of the bone into their folder");
    (void)key_pressed(work, frame, R2D_SKELETONVIEW_ROWS + tree_row_found(REDDO2D_TREE_FOLDER, "hair"), 0, 0, 0u, 1u);
    EMBED_CALL(window_work.released, WorkCfg, .work = work, .frame = frame);
    cli_check((key_typed(work, frame, "+") == (int)WORK_EDITED) &&
                  view_holds(key, "slot root.back\nslot root.face\nslot root.hair/one\n"),
              "the folder under a bone moves in the draw order too");
    arm_undone(work, frame, key);
    (void)key_typed(work, frame, "F2");
    (void)field_typed(work, frame, "wig");
    cli_check((key_typed(work, frame, "Enter") == (int)WORK_EDITED) &&
                  view_holds(key, "slot root.wig/one\nslot root.wig/two\n") &&
                  (shown_read().tree[shown_read().picked_row].records == REDDO2D_TREE_SLOT),
              "Rename of the folder under a bone gives each of its slots the new path");
    arm_undone(work, frame, key);
    EMBED_CALL(r2d_skeleton_sheet.setting_turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_SLOT_FOLDERS);
    EMBED_CALL(r2d_skeleton_sheet.setting_turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_SLOT_PATHS);

    (void)loom_pressed(work, frame, REDDO2D_TREE_ANIMATION, "swap", 1u);
    cli_check(wardrobe_shows(2u, REDDO2D_TREE_FOLDER, "hair") && wardrobe_shows(3u, REDDO2D_TREE_DRAWN, "hair/two") &&
                  wardrobe_shows(4u, REDDO2D_TREE_DRAWN, "back") && wardrobe_shows(5u, REDDO2D_TREE_FOLDER, "hair") &&
                  wardrobe_shows(6u, REDDO2D_TREE_DRAWN, "hair/one"),
              "a key of the draw order parts the folder");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    cli_check(wardrobe_shows(5u, REDDO2D_TREE_DRAWN, "back"), "setup mode shows the setup order again");
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
    view_ended(key);
}

// The drop of a skin on a skin, as Spine 4.3 has it. The pane asks for the options, and the skin takes the copies, the
// bones and the constraints as one step of undo. A mesh with a linked mesh stays, and a placeholder gives one copy
static void merge_checked(Raster *raster, Work *work, const WindowFrame *frame, const Palette *palette)
{
    static const char s_blend[] = "skeleton blend\n"
                                  "x -8\n"
                                  "y -8\n"
                                  "size 16 16\n"
                                  "bone root\n"
                                  "bone root.wing length 4 skin true\n"
                                  "slot root.head attachment head\n"
                                  "slot root.body attachment body\n"
                                  "slot root.foot attachment foot\n"
                                  "physics flap bone root.wing x 1 skin true\n"
                                  "skin default\n"
                                  "end\n"
                                  "skin red bones root.wing physics flap\n"
                                  "attachment root.head.head region width 4 height 4\n"
                                  "attachment root.body.body region width 6 height 6\n"
                                  "attachment root.foot.foot region width 2 height 2\n"
                                  "end\n"
                                  "skin blue\n"
                                  "attachment root.head.head region width 5 height 5\n"
                                  "attachment root.body.body mesh hull 3 width 4 height 4\n"
                                  "uvs 0 0 1 0 0 1\n"
                                  "triangles 0 1 2\n"
                                  "vertices 0 0 4 0 0 4\n"
                                  "end\n"
                                  "end\n"
                                  "skin green\n"
                                  "attachment root.body.body linkedmesh parent body skin blue width 4 height 4\n"
                                  "end\n";
    file_written("skel/blend.skeleton", s_blend);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/blend.skeleton", key_text);
    (void)EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key);
    baked("skel/blend.skeleton", s_blend, 1ULL);
    (void)editor_stepped(key, "skel/blend.skeleton");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    drawn(raster, work, frame, palette);
    const unsigned int part = R2D_SKELETONVIEW_DUPLICATE;
    file_dropped(work, frame, tree_row_found(REDDO2D_TREE_SKIN, "red"), tree_row_found(REDDO2D_TREE_SKIN, "blue"));
    const R2dSkeletonEditorShown asks = shown_read();
    cli_check(asks.duplicate_open && names_same(asks.duplicate_skin, "red") &&
                  names_same(asks.duplicate_into, "blue") && (asks.duplicate_offers == REDDO2D_DUPLICATE_RENAME),
              "a drop of a skin on a skin asks for the options that its attachments have a use for");
    (void)pressed(work, frame, part + R2D_SKELETONVIEW_DUPLICATE_OK + 1u);
    cli_check(!shown_read().duplicate_open && view_holds(key, "skin blue\n"), "Cancel changes no text");
    drawn(raster, work, frame, palette);
    file_dropped(work, frame, tree_row_found(REDDO2D_TREE_SKIN, "red"), tree_row_found(REDDO2D_TREE_SKIN, "blue"));
    cli_check((pressed(work, frame, part + R2D_SKELETONVIEW_DUPLICATE_OK) == (int)WORK_EDITED) &&
                  view_holds(key, "skin blue bones root.wing physics flap\n"),
              "OK gives the skin the bones and the constraints");
    cli_check(view_holds(key, "triangles 0 1 2\nvertices 0 0 4 0 0 4\nend\n"
                              "attachment root.head.head region width 4 height 4\n"
                              "attachment root.foot.foot region width 2 height 2\nend\nskin green\n") &&
                  !view_holds(key, "width 5 height 5"),
              "a copy replaces an attachment, and a mesh with a linked mesh stays");
    cli_check((shown_read().picked_row == tree_row_found(REDDO2D_TREE_SKIN, "blue")) &&
                  (shown_read().properties == R2D_SKELETON_PROPERTIES_SKIN),
              "the skin that took the copies is the selection");
    cli_check(names_same(shown_read().tree[tree_row_found(REDDO2D_TREE_SKIN, "blue")].name, "blue") &&
                  view_holds(key, "skin red bones root.wing physics flap\n"
                                  "attachment root.head.head region width 4 height 4\n"),
              "the skin that gives the copies stays as it is");
    text_undone(key);
    (void)stepped_at(key, 0ULL);
    cli_check(view_holds(key, "skin blue\nattachment root.head.head region width 5 height 5\n"),
              "one undo takes the whole drop back");
    drawn(raster, work, frame, palette);
    (void)EMBED_CALL(r2d_skeleton_editor.skinned, R2dSkeletonEditorCfg, .at = tree_row_found(REDDO2D_TREE_SKIN, "red"));
    drawn(raster, work, frame, palette);
    file_dropped(work, frame, tree_row_found(REDDO2D_TREE_PLACEHOLDER, "foot"),
                 tree_row_found(REDDO2D_TREE_SKIN, "green"));
    cli_check(shown_read().duplicate_open && names_same(shown_read().duplicate_skin, "foot"),
              "a drop of a placeholder asks for the options too");
    (void)pressed(work, frame, part + R2D_SKELETONVIEW_DUPLICATE_OK);
    cli_check(view_holds(key, "skin green\n"
                              "attachment root.body.body linkedmesh parent body skin blue width 4 height 4\n"
                              "attachment root.foot.foot region width 2 height 2\nend\n"),
              "the skin takes the attachment of the active skin for the placeholder, and nothing else");
    (void)EMBED_CALL(r2d_skeleton_editor.skinned, R2dSkeletonEditorCfg, .at = tree_row_found(REDDO2D_TREE_SKIN, "red"));
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = key);
    view_ended(key);
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    static CheckRoom room;
    if (!room_begun(&room, "skeleton_editor_skin_tree"))
    {
        return cli_on_check();
    }
    skin_checked(&room.work, &room.frame);
    link_checked(&room.work, &room.frame);
    skins_every_checked(&room.work, &room.frame);
    skins_keys_checked(&room.work, &room.frame);
    skins_kept_checked(&room.work, &room.frame);
    skin_names_checked(&room.raster, &room.work, &room.frame, room.palette);
    lists_checked(&room.work, &room.frame);
    slotted_checked(&room.work, &room.frame);
    drawer_checked(&room.raster, &room.work, &room.frame, room.palette);
    wardrobe_checked(&room.raster, &room.work, &room.frame, room.palette);
    merge_checked(&room.raster, &room.work, &room.frame, room.palette);
    return room_ended(&room);
}
