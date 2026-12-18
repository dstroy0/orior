// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_pose.c: the pose of animate mode and its keys, as Spine keys a pose. A drag of a bone in animate mode
// gives the bone a change that no key holds. The editor holds the local values of each bone with a change, and the
// bits of the values that changed. A change of the frame on show or of the mode loses the changes. An edit of the text
// from outside the editor loses them too.
//
// The first change begins a pose bake of the text (sheet.h). The pose bake reads the text and the art once, and each
// move then draws one frame with the changes. That frame and its bones show in place of those of the bake. The pose
// bake ends where the changes go, or where a key changes the text.
//
// A key button keys its tool on the bone whose statement holds the cursor. K keys each change, and Auto Key keys each
// change of a drag as the drag makes it. Each key goes into the body of the active animation (skeleton_editor_keys.c)
#include "skeleton_editor_internal.h"

#include "../../../../includes/command_line/cli_internal_calls.h"
#include "../../../../includes/editor/document.h"
#include "../../../../includes/editor/view.h"
#include "memoria_operor/memoria_operor.h"

void skeleton_editor_posed(const Reddo2dSkeleton *skeleton, Reddo2dPose *pose)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    // the place of the box of a skeleton is far inside the range of a float
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = skeleton, .pose = pose, .skin = REDDO2D_NONE,
               .x = (float)-skeleton->x, .y = (float)-skeleton->y);
    const unsigned int animation = ((editor->mode == CLI_SKELETON_EDITOR_ANIMATE) && (skeleton->fps > 0.0))
                                       ? skeleton_editor_animation_found(skeleton)
                                       : REDDO2D_NONE;
    if (animation != REDDO2D_NONE)
    {
        // a frame of an animation is far inside the places of a double
        EMBED_CALL(reddo2d_pose.animated, Reddo2dPoseCfg, .pose = pose, .animation = animation,
                   .time = (double)editor->at / skeleton->fps);
        for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
        {
            pose->bones[at].local = (editor->changed[at] != 0u) ? editor->changes[at] : pose->bones[at].local;
        }
    }
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = pose);
}

unsigned int skeleton_editor_tools(unsigned int changed)
{
    const unsigned int place = REDDO2D_EDIT_BIT(REDDO2D_BONE_X) | REDDO2D_EDIT_BIT(REDDO2D_BONE_Y);
    const unsigned int scale = REDDO2D_EDIT_BIT(REDDO2D_BONE_SCALE_X) | REDDO2D_EDIT_BIT(REDDO2D_BONE_SCALE_Y);
    const unsigned int shear = REDDO2D_EDIT_BIT(REDDO2D_BONE_SHEAR_X) | REDDO2D_EDIT_BIT(REDDO2D_BONE_SHEAR_Y);
    // each test gives 1 or 0, and so each tool adds its bit or nothing
    return ((unsigned int)((changed & REDDO2D_EDIT_BIT(REDDO2D_BONE_ROTATION)) != 0u) << REDDO2D_TOOL_ROTATE) |
           ((unsigned int)((changed & place) != 0u) << REDDO2D_TOOL_TRANSLATE) |
           ((unsigned int)((changed & scale) != 0u) << REDDO2D_TOOL_SCALE) |
           ((unsigned int)((changed & shear) != 0u) << REDDO2D_TOOL_SHEAR);
}

// the pose bake of the changes ended, its cells given back, and its frame no longer on show
static void pose_sheet_ended(void)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    EMBED_CALL(reddo2d_sheet.pose_ended, Reddo2dSheetCfg, .sheet = &editor->pose_sheet, .owner = g_cli_skeleton_owner);
    editor->posed = 0;
}

void skeleton_editor_changes_cleared(void)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = editor->changed, .val = 0u, .bytes = sizeof(editor->changed));
    editor->change_count = 0u;
    pose_sheet_ended();
}

// the bones on show from the pose `pose` of `skeleton`
static void pose_bones_kept(const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        const Reddo2dPoseBone *const bone = &pose->bones[at];
        // a length of a bone is far inside the range of a float
        const float length = (float)skeleton->bones[at].value[REDDO2D_BONE_LENGTH];
        editor->bones[at] = (Reddo2dBakeBone){bone->world_x, bone->world_y, bone->world_x + (bone->a * length),
                                              bone->world_y + (bone->c * length)};
    }
}

// The bones on show from a pose of `skeleton` in a temporary cell, with the changes. The cell goes back. With no
// pose bake open, this is the road of the bones while no change holds the pose bake
static void pose_bones_put(const Reddo2dSkeleton *skeleton, void *context)
{
    (void)context;
    Reddo2dPose *const pose = g_platform_guard->temporary_buf_alloc(sizeof(Reddo2dPose), g_cli_skeleton_owner);
    if (pose == NULL)
    {
        return;
    }
    skeleton_editor_posed(skeleton, pose);
    pose_bones_kept(skeleton, pose);
    g_platform_guard->buf_release(pose, g_cli_skeleton_owner);
}

// the skeleton of the text of the view read, and the bones on show posed from it
static void pose_text_read(const CliEachTextLengthCfg *args)
{
    (void)skeleton_editor_read(
        &(SkeletonEditorRead){.text = args->text, .length = args->length, .use = pose_bones_put, .context = NULL});
}

// The pose bake of the text of the view begun, at the whole scale 1 of the bake of the servers. The art reads from the
// folder of the file. A text past the bound of the servers begins nothing, and a refusal leaves the pose bake closed
static void pose_sheet_begun(const CliEachTextLengthCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    char folder[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(cli_path_out_type_internal.path_parent, CliPathOutTypeCtx, .path = editor->path, .out = folder))
    {
        folder[0] = '.';
        folder[1] = '\0';
    }
    unsigned int line = 0u;
    unsigned int step = 0u;
    if (args->length < CLI_SHEETS_TEXT)
    {
        // the length is under CLI_SHEETS_TEXT, as checked, and fits an unsigned int
        (void)EMBED_CALL(reddo2d_sheet.pose_begun, Reddo2dSheetCfg, .text = args->text,
                         .length = (unsigned int)args->length, .folder = folder, .sheet = &editor->pose_sheet,
                         .owner = g_cli_skeleton_owner, .line_out = &line, .step_out = &step);
    }
}

// The frame of the pose bake drawn from a pose of its skeleton with the changes, and the bones on show from that pose.
// The pose takes a temporary cell, which goes back. The frame of the pose bake then stands in place of the frame of the
// store. 1 where the frame draws
static int pose_sheet_drawn(void)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const Reddo2dSkeleton *const skeleton = &editor->pose_sheet.skeleton;
    Reddo2dPose *const pose = g_platform_guard->temporary_buf_alloc(sizeof(Reddo2dPose), g_cli_skeleton_owner);
    if (pose == NULL)
    {
        return 0;
    }
    skeleton_editor_posed(skeleton, pose);
    pose_bones_kept(skeleton, pose);
    unsigned int line = 0u;
    const unsigned int answer = EMBED_CALL(reddo2d_sheet.posed, Reddo2dSheetCfg, .sheet = &editor->pose_sheet,
                                           .pose_read = pose, .line_out = &line);
    g_platform_guard->buf_release(pose, g_cli_skeleton_owner);
    const Reddo2dPoseBake *const pose_bake = &editor->pose_sheet.pose_bake;
    // a frame is inside a page, and each of its sides is far inside an int
    editor->posed_frame =
        (CliSheetFrame){.page = SKELETON_EDITOR_POSED_PAGE,
                        .x = pose_bake->box[0],
                        .y = pose_bake->box[1],
                        .width = pose_bake->box[2],
                        .height = pose_bake->box[3],
                        .offset_x = (embed_i32)pose_bake->box[0],
                        .offset_y = (embed_i32)(pose_bake->frame.height - pose_bake->box[1] - pose_bake->box[3])};
    return answer == REDDO2D_READ;
}

// The bones on show posed from the changes. Where a bone holds a change, the pose bake begins on its first move, and
// its frame shows. Else, or where the pose bake does not begin, the bones come from a read of the text of the view
static void pose_bones_posed(void)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    if ((editor->change_count != 0u) && (editor->pose_sheet.pose_bake.cell == NULL))
    {
        (void)EMBED_CALL(cli_document_key.text_each, CliDocumentKeyCfg, .key = editor->key, .each = pose_sheet_begun,
                         .context = NULL);
    }
    editor->posed = (editor->change_count != 0u) && (editor->pose_sheet.pose_bake.cell != NULL) && pose_sheet_drawn();
    if (!editor->posed)
    {
        (void)EMBED_CALL(cli_document_key.text_each, CliDocumentKeyCfg, .key = editor->key, .each = pose_text_read,
                         .context = NULL);
    }
}

void skeleton_editor_changes_followed(void)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    if (editor->change_count == 0u)
    {
        return;
    }
    if ((editor->mode != CLI_SKELETON_EDITOR_ANIMATE) || (editor->span.frames == 0u) ||
        (editor->at != editor->change_at))
    {
        skeleton_editor_changes_cleared();
        return;
    }
    pose_bones_posed();
}

// The place of the bone whose statement holds the cursor of the view on show, REDDO2D_NONE where none does or the
// mode is Setup
static unsigned int pose_lit_bone(void)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    CliPosition cursor = {0ULL, 0ULL};
    const int placed =
        (editor->mode == CLI_SKELETON_EDITOR_ANIMATE) && (editor->span.frames != 0u) &&
        EMBED_CALL(cli_view_cursor_table.cursor, CliViewCursorCfg, .key = editor->key, .cursor = &cursor);
    unsigned int found = REDDO2D_NONE;
    const unsigned int bones = placed ? editor->head.bones : 0u;
    for (unsigned int at = 0u; at < bones; at += 1u)
    {
        // the lines of a skeleton count from 1, and the line of the cursor from 0
        found = ((unsigned long long)editor->head.bone_lines[at] == (cursor.line + 1ULL)) ? at : found;
    }
    return found;
}

// 1 where the sorted marks of the keys hold `mark`, from a binary search, else 0
static int pose_mark_held(unsigned long long mark)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    unsigned int low = 0u;
    unsigned int high = editor->mark_count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) >> 1u);
        const int below = editor->marks[middle] < mark;
        low = below ? (middle + 1u) : low;
        high = below ? high : middle;
    }
    return (low < editor->mark_count) && (editor->marks[low] == mark);
}

void skeleton_editor_key_states(unsigned int *states)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const unsigned int bone = pose_lit_bone();
    const int lit = bone != REDDO2D_NONE;
    const unsigned int tools = lit ? skeleton_editor_tools(editor->changed[bone]) : 0u;
    for (unsigned int tool = 0u; tool < REDDO2D_TOOLS; tool += 1u)
    {
        const int keyed = lit && pose_mark_held(SKELETON_EDITOR_MARK(bone, editor->at, tool));
        const unsigned int held = keyed ? CLI_SKELETON_EDITOR_KEY_KEYED : CLI_SKELETON_EDITOR_KEY_NONE;
        const unsigned int state = (((tools >> tool) & 1u) != 0u) ? CLI_SKELETON_EDITOR_KEY_CHANGED : held;
        states[tool] = lit ? state : CLI_SKELETON_EDITOR_KEY_OFF;
    }
}

// The keys of the tools whose bits `tools` holds for each bone written, then each value that they key loses its
// change. `drag` is the step of undo of the replace. 1 where the text changed
static int pose_keyed(const unsigned int *tools, unsigned int drag)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    if (!skeleton_editor_keys_put(tools, drag))
    {
        return 0;
    }
    // the pose bake holds the text before the keys, and a change left begins a new pose bake from the new text
    pose_sheet_ended();
    // the values that each tool changes, in the order of the tools
    const unsigned int values[REDDO2D_TOOLS] = {
        REDDO2D_EDIT_BIT(REDDO2D_BONE_ROTATION), REDDO2D_EDIT_BIT(REDDO2D_BONE_X) | REDDO2D_EDIT_BIT(REDDO2D_BONE_Y),
        REDDO2D_EDIT_BIT(REDDO2D_BONE_SCALE_X) | REDDO2D_EDIT_BIT(REDDO2D_BONE_SCALE_Y),
        REDDO2D_EDIT_BIT(REDDO2D_BONE_SHEAR_X) | REDDO2D_EDIT_BIT(REDDO2D_BONE_SHEAR_Y)};
    unsigned int count = 0u;
    for (unsigned int bone = 0u; bone < REDDO2D_BONES; bone += 1u)
    {
        unsigned int keyed = 0u;
        for (unsigned int tool = 0u; tool < REDDO2D_TOOLS; tool += 1u)
        {
            keyed |= (((tools[bone] >> tool) & 1u) != 0u) ? values[tool] : 0u;
        }
        editor->changed[bone] &= ~keyed;
        // a bone with a change left adds 1, and else 0
        count += (unsigned int)(editor->changed[bone] != 0u);
    }
    editor->change_count = count;
    return 1;
}

int skeleton_editor_dragged_keyed(unsigned int bone, const Reddo2dPoseValues *values, unsigned int changed,
                                  unsigned int drag)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    editor->change_at = (editor->change_count != 0u) ? editor->change_at : editor->at;
    editor->change_count += (editor->changed[bone] == 0u) ? 1u : 0u;
    editor->changes[bone] = *values;
    editor->changed[bone] |= changed;
    unsigned int tools[REDDO2D_BONES] = {0u};
    tools[bone] = skeleton_editor_tools(changed);
    const int written = (editor->auto_key != 0) && pose_keyed(tools, drag);
    pose_bones_posed();
    return written;
}

void cli_skeleton_key_automatic(const CliSkeletonEditorCfg *args)
{
    (void)args;
    g_skeleton_editor.auto_key = !g_skeleton_editor.auto_key;
}

int cli_skeleton_key_set(const CliSkeletonEditorCfg *args)
{
    const unsigned int bone = pose_lit_bone();
    if ((bone == REDDO2D_NONE) || (args->tool >= REDDO2D_TOOLS))
    {
        return 0;
    }
    unsigned int tools[REDDO2D_BONES] = {0u};
    tools[bone] = 1u << args->tool;
    return pose_keyed(tools, CLI_VIEW_DRAG_NONE);
}

int cli_skeleton_key_changes(const CliSkeletonEditorCfg *args)
{
    (void)args;
    const SkeletonEditor *const editor = &g_skeleton_editor;
    if ((editor->change_count == 0u) || (editor->mode != CLI_SKELETON_EDITOR_ANIMATE))
    {
        return 0;
    }
    unsigned int tools[REDDO2D_BONES];
    for (unsigned int bone = 0u; bone < REDDO2D_BONES; bone += 1u)
    {
        tools[bone] = skeleton_editor_tools(editor->changed[bone]);
    }
    return pose_keyed(tools, CLI_VIEW_DRAG_NONE);
}
