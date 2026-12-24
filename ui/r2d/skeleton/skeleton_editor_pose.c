// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_pose.c: the pose of animate mode and its keys, as Spine keys a pose. A drag of a bone in animate mode
// gives the bone a change that no key holds. The editor holds the local values of each bone with a change, and the
// bits of the values that changed. A change of the frame on show or of the mode loses the changes. An edit of the text
// from outside the editor loses them too.
//
// The first change begins a pose bake of the text (sheet.h). The pose bake reads the text and the art once, and each
// move then draws one frame with the changes. That frame and its bones show in place of those of the bake. The pose
// bake ends where the changes go, or where a key changes the text. While a skin is active, the pose bake draws each
// frame on show in that skin, with no change too.
//
// A key button keys its tool on the bone whose statement holds the cursor. K keys each change, and Auto Key keys each
// change of a drag as the drag makes it. Key shown keys each tool of a bone whose timeline has a key on show. A bone
// with Separate on takes a key of X, a key of Y, or each of them, for the values that changed. A put of
// keys takes the body of the active animation, and adds each key to the take at the frame on show. Then it writes the
// body once (skeleton_editor_keys.c)
#include "skeleton_editor_internal.h"

#include "../../../includes/command_line/command_line_base_calls.h"
#include "../../../includes/editor/document.h"
#include "../../../includes/editor/view.h"
#include "memoria_operor/memoria_operor.h"

void skeleton_editor_posed(const Reddo2dSkeleton *skeleton, Reddo2dPose *pose)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    // the place of the box of a skeleton is far inside the range of a float
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = skeleton, .pose = pose,
               .skin = skeleton_editor_skin_of(skeleton), .x = (float)-skeleton->x, .y = (float)-skeleton->y,
               .every_bone = !skeleton_editor_setting_on(R2D_SKELETON_SETTING_VIEWPORT_SKIN));
    const unsigned int animation = ((editor->mode == R2D_SKELETON_EDITOR_ANIMATE) && (skeleton->fps > 0.0))
                                       ? skeleton_editor_animation_found(skeleton)
                                       : REDDO2D_NONE;
    if (animation != REDDO2D_NONE)
    {
        // a frame of an animation is far inside the places of a double
        EMBED_CALL(reddo2d_pose.animated, Reddo2dPoseCfg, .pose = pose, .animation = animation,
                   .time = (double)editor->at / skeleton->fps);
        for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
        {
            // a change of the tools has no part in what the bone inherits
            const unsigned int inherit = pose->bones[at].local.inherit;
            pose->bones[at].local = (editor->changed[at] != 0u) ? editor->changes[at] : pose->bones[at].local;
            pose->bones[at].local.inherit = inherit;
        }
        skeleton_editor_inherit_posed(pose);
        skeleton_editor_visible_posed(pose);
        skeleton_editor_slot_posed(pose);
        skeleton_editor_drawn_posed(pose);
        skeleton_editor_sequence_posed(pose);
        skeleton_editor_constraint_posed(pose);
    }
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = pose);
}

// the values that a key of each bone timeline up to shear holds, in the order of the timelines
#define POSE_TIMELINES (REDDO2D_TIMELINE_SHEAR_Y + 1u)
static const unsigned int s_pose_values[POSE_TIMELINES] = {
    [REDDO2D_TIMELINE_ROTATE] = REDDO2D_EDIT_BIT(REDDO2D_BONE_ROTATION),
    [REDDO2D_TIMELINE_TRANSLATE] = REDDO2D_EDIT_BIT(REDDO2D_BONE_X) | REDDO2D_EDIT_BIT(REDDO2D_BONE_Y),
    [REDDO2D_TIMELINE_TRANSLATE_X] = REDDO2D_EDIT_BIT(REDDO2D_BONE_X),
    [REDDO2D_TIMELINE_TRANSLATE_Y] = REDDO2D_EDIT_BIT(REDDO2D_BONE_Y),
    [REDDO2D_TIMELINE_SCALE] = REDDO2D_EDIT_BIT(REDDO2D_BONE_SCALE_X) | REDDO2D_EDIT_BIT(REDDO2D_BONE_SCALE_Y),
    [REDDO2D_TIMELINE_SCALE_X] = REDDO2D_EDIT_BIT(REDDO2D_BONE_SCALE_X),
    [REDDO2D_TIMELINE_SCALE_Y] = REDDO2D_EDIT_BIT(REDDO2D_BONE_SCALE_Y),
    [REDDO2D_TIMELINE_SHEAR] = REDDO2D_EDIT_BIT(REDDO2D_BONE_SHEAR_X) | REDDO2D_EDIT_BIT(REDDO2D_BONE_SHEAR_Y),
    [REDDO2D_TIMELINE_SHEAR_X] = REDDO2D_EDIT_BIT(REDDO2D_BONE_SHEAR_X),
    [REDDO2D_TIMELINE_SHEAR_Y] = REDDO2D_EDIT_BIT(REDDO2D_BONE_SHEAR_Y)};
// the timeline of both of each tool
static const unsigned int s_pose_timelines[REDDO2D_TOOLS] = {REDDO2D_TIMELINE_ROTATE, REDDO2D_TIMELINE_TRANSLATE,
                                                             REDDO2D_TIMELINE_SCALE, REDDO2D_TIMELINE_SHEAR};

// The bits of the timelines that key the values `changed` of the bone `bone`. A tool with Separate on keys X alone, Y
// alone, or each of them, and another tool keys both as one
static unsigned int pose_timelines(unsigned int bone, unsigned int changed)
{
    const unsigned int apart = skeleton_editor_separate_tools(bone);
    unsigned int timelines = 0u;
    for (unsigned int timeline = 0u; timeline < POSE_TIMELINES; timeline += 1u)
    {
        const unsigned int tool = EMBED_CALL(reddo2d_dopesheet.tool, Reddo2dDopesheetCfg, .timeline = timeline);
        const int separate = ((apart >> tool) & 1u) != 0u;
        const int axis = SKELETON_EDITOR_AXIS(timeline) != 0u;
        const int keys = (separate == axis) && ((changed & s_pose_values[timeline]) != 0u);
        timelines |= (unsigned int)keys << timeline;
    }
    return timelines;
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
    EMBED_CALL(reddo2d_sheet.pose_ended, Reddo2dSheetCfg, .sheet = &editor->pose_sheet, .owner = g_skeleton_owner);
    editor->posed = 0;
}

void skeleton_editor_changes_cleared(void)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = editor->changed, .val = 0u, .bytes = sizeof(editor->changed));
    editor->change_count = 0u;
    editor->change_serial += 1ULL;
    skeleton_editor_deform_cleared();
    skeleton_editor_visible_cleared();
    skeleton_editor_inherit_cleared();
    skeleton_editor_slot_cleared();
    skeleton_editor_drawn_cleared();
    skeleton_editor_event_cleared();
    skeleton_editor_constraint_cleared();
    skeleton_editor_sequence_cleared();
    pose_sheet_ended();
}

// The bones and the outlines on show from the pose `pose` of `skeleton`, at the scale 1 of the bake of the servers. A
// frame whose outlines pass the room of the editor shows none
static void pose_bones_kept(const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    unsigned int count = 0u;
    const unsigned int room =
        EMBED_CALL(reddo2d_bake.outline_room, Reddo2dBakeCfg, .skeleton_read = skeleton, .count_out = &count);
    const int fits = room <= R2D_SKELETON_OUTLINE_VERTICES;
    if (fits)
    {
        // the images of the last bake give the size of a region that leaves out its own
        const unsigned int images = editor->head.images;
        Reddo2dBakeImage *const cell =
            (images != 0u)
                ? g_platform_guard->temporary_buf_alloc((size_t)images * sizeof(Reddo2dBakeImage), g_skeleton_owner)
                : NULL;
        const int held = (cell != NULL) && EMBED_CALL(r2d_sheets.images, CliServersSheetsCfg, .path = editor->path,
                                                      .images_out = cell, .count = images);
        EMBED_CALL(reddo2d_bake.outlined, Reddo2dBakeCfg, .skeleton_read = skeleton, .pose_read = pose, .scale = 1u,
                   .images_read = held ? cell : NULL, .images = held ? images : 0u, .outlines_out = editor->outlines,
                   .places_out = editor->outline_places);
        if (cell != NULL)
        {
            g_platform_guard->buf_release(cell, g_skeleton_owner);
        }
    }
    editor->outline_count = fits ? count : 0u;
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
    Reddo2dPose *const pose = g_platform_guard->temporary_buf_alloc(sizeof(Reddo2dPose), g_skeleton_owner);
    if (pose == NULL)
    {
        return;
    }
    skeleton_editor_posed(skeleton, pose);
    skeleton_editor_hidden_posed(pose);
    pose_bones_kept(skeleton, pose);
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

// the skeleton of the text of the view read, and the bones on show posed from it
static void pose_text_read(const EachTextLengthCfg *args)
{
    (void)skeleton_editor_read(
        &(SkeletonEditorRead){.text = args->text, .length = args->length, .use = pose_bones_put, .context = NULL});
}

// The pose bake of the text of the view begun, at the whole scale 1 of the bake of the servers. The art reads from the
// folder of the file. A text past the bound of the servers begins nothing, and a refusal leaves the pose bake closed
void skeleton_editor_pose_begun(const EachTextLengthCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    char folder[PATH_MAX_LEN];
    if (!EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = editor->path, .out = folder))
    {
        folder[0] = '.';
        folder[1] = '\0';
    }
    unsigned int line = 0u;
    unsigned int step = 0u;
    if (args->length < R2D_SHEETS_TEXT)
    {
        // the length is under R2D_SHEETS_TEXT, as checked, and fits an unsigned int
        (void)EMBED_CALL(reddo2d_sheet.pose_begun, Reddo2dSheetCfg, .text = args->text,
                         .length = (unsigned int)args->length, .folder = folder, .sheet = &editor->pose_sheet,
                         .owner = g_skeleton_owner, .line_out = &line, .step_out = &step);
    }
}

// The frame of the pose bake drawn from a pose of its skeleton with the changes, and the bones on show from that pose.
// The pose takes a temporary cell, which goes back. The frame of the pose bake then stands in place of the frame of the
// store. 1 where the frame draws
static int pose_sheet_drawn(void)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const Reddo2dSkeleton *const skeleton = &editor->pose_sheet.skeleton;
    Reddo2dPose *const pose = g_platform_guard->temporary_buf_alloc(sizeof(Reddo2dPose), g_skeleton_owner);
    if (pose == NULL)
    {
        return 0;
    }
    skeleton_editor_posed(skeleton, pose);
    // the mesh of Edit Mesh shows also in a hidden `slot`
    skeleton_editor_hidden_posed(pose);
    skeleton_editor_mesh_posed(skeleton, pose);
    pose_bones_kept(skeleton, pose);
    unsigned int line = 0u;
    const unsigned int answer = EMBED_CALL(reddo2d_sheet.posed, Reddo2dSheetCfg, .sheet = &editor->pose_sheet,
                                           .pose_read = pose, .line_out = &line);
    g_platform_guard->buf_release(pose, g_skeleton_owner);
    const Reddo2dPoseBake *const pose_bake = &editor->pose_sheet.pose_bake;
    // a frame is inside a page, and each of its sides is far inside an int
    editor->posed_frame =
        (R2dSheetFrame){.page = SKELETON_EDITOR_POSED_PAGE,
                        .x = pose_bake->box[0],
                        .y = pose_bake->box[1],
                        .width = pose_bake->box[2],
                        .height = pose_bake->box[3],
                        .offset_x = (embed_i32)pose_bake->box[0],
                        .offset_y = (embed_i32)(pose_bake->frame.height - pose_bake->box[1] - pose_bake->box[3])};
    return answer == REDDO2D_READ;
}

// The bones on show posed from the changes or in the active skin. The pose bake begins where it is not open, and its
// frame shows. Else, or where the pose bake does not begin, the bones come from a read of the text of the view
static void pose_bones_posed(void)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    editor->pose_serial += 1ULL;
    if (editor->pose_sheet.pose_bake.cell == NULL)
    {
        (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = editor->key, .each = skeleton_editor_mesh_text,
                         .context = NULL);
        editor->posed_puts = editor->head.puts;
    }
    editor->posed = (editor->pose_sheet.pose_bake.cell != NULL) && pose_sheet_drawn();
    if (!editor->posed)
    {
        (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = editor->key, .each = pose_text_read,
                         .context = NULL);
    }
}

void skeleton_editor_changes_followed(void)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const int changes = (editor->change_count != 0u) || skeleton_editor_visible_held() ||
                        skeleton_editor_inherit_held() || skeleton_editor_slot_held() || skeleton_editor_drawn_held() ||
                        skeleton_editor_event_held() || skeleton_editor_constraint_held() ||
                        skeleton_editor_sequence_held();
    const int lost = changes && ((editor->mode != R2D_SKELETON_EDITOR_ANIMATE) || (editor->span.frames == 0u) ||
                                 (editor->at != editor->change_at));
    if (lost)
    {
        skeleton_editor_changes_cleared();
    }
    // A pose bake of an older put of the file reads the text again. With Hide viewport skin bones off, each bone is
    // active, and the pose bake shows the attachments of the skin bones
    const int posing = changes || skeleton_editor_skinned() || skeleton_editor_mesh_viewed() ||
                       skeleton_editor_slots_hidden() ||
                       (editor->bones_skinned && !skeleton_editor_setting_on(R2D_SKELETON_SETTING_VIEWPORT_SKIN));
    if (!posing || ((editor->posed_puts != editor->head.puts) && !skeleton_editor_mesh_still()))
    {
        pose_sheet_ended();
    }
    editor->posed_puts = editor->head.puts;
    if (posing)
    {
        pose_bones_posed();
    }
}

// The place of the bone whose statement holds the cursor of the view on show, REDDO2D_NONE where none does or the
// mode is Setup
static unsigned int pose_lit_bone(void)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const int animated = (editor->mode == R2D_SKELETON_EDITOR_ANIMATE) && (editor->span.frames != 0u);
    const unsigned long long line = animated ? skeleton_editor_cursor_line() : 0ULL;
    unsigned int found = REDDO2D_NONE;
    const unsigned int bones = (line != 0ULL) ? editor->head.bones : 0u;
    for (unsigned int at = 0u; at < bones; at += 1u)
    {
        found = ((unsigned long long)editor->head.bone_lines[at] == line) ? at : found;
    }
    return found;
}

void skeleton_editor_key_states(unsigned int *states)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const unsigned int bone = pose_lit_bone();
    const int lit = bone != REDDO2D_NONE;
    const unsigned int tools = lit ? skeleton_editor_tools(editor->changed[bone]) : 0u;
    for (unsigned int tool = 0u; tool < REDDO2D_TOOLS; tool += 1u)
    {
        const int both = lit && skeleton_editor_mark_held(SKELETON_EDITOR_MARK(bone, editor->at, tool, 0u));
        // X and Y apart show a key where each of them has one
        const int apart = lit && skeleton_editor_mark_held(SKELETON_EDITOR_MARK(bone, editor->at, tool, 1u)) &&
                          skeleton_editor_mark_held(SKELETON_EDITOR_MARK(bone, editor->at, tool, 2u));
        const int keyed = both || apart;
        const unsigned int held = keyed ? R2D_SKELETON_EDITOR_KEY_KEYED : R2D_SKELETON_EDITOR_KEY_NONE;
        const unsigned int state = (((tools >> tool) & 1u) != 0u) ? R2D_SKELETON_EDITOR_KEY_CHANGED : held;
        states[tool] = lit ? state : R2D_SKELETON_EDITOR_KEY_OFF;
    }
}

// The keys of the timelines whose bits `timelines` holds for each bone written, then each value that they key loses its
// change. Where `lines` is not NULL, its `lines_count` sorted lines of keys give the timelines. `drag` is the step of
// undo of the replace. 1 where the text changed
static int pose_keyed(unsigned int *timelines, const unsigned int *lines, unsigned int lines_count, int deform,
                      unsigned int drag)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const int deforms = deform && skeleton_editor_deform_held();
    const int written = skeleton_editor_keys_put(timelines, lines, lines_count, deforms, drag);
    skeleton_editor_visible_keyed(written);
    skeleton_editor_inherit_keyed(written);
    skeleton_editor_slot_keyed(written);
    skeleton_editor_drawn_keyed(written);
    skeleton_editor_event_keyed(written);
    skeleton_editor_constraint_keyed(written);
    skeleton_editor_sequence_keyed(written);
    if (!written)
    {
        return 0;
    }
    if (deforms)
    {
        skeleton_editor_deform_keyed();
    }
    // the pose bake holds the text before the keys, and a change left begins a new pose bake from the new text
    pose_sheet_ended();

    unsigned int count = 0u;
    for (unsigned int bone = 0u; bone < REDDO2D_BONES; bone += 1u)
    {
        unsigned int keyed = 0u;
        for (unsigned int timeline = 0u; timeline < POSE_TIMELINES; timeline += 1u)
        {
            keyed |= (((timelines[bone] >> timeline) & 1u) != 0u) ? s_pose_values[timeline] : 0u;
        }
        editor->changed[bone] &= ~keyed;
        // a bone with a change left adds 1, and else 0
        count += (unsigned int)(editor->changed[bone] != 0u);
    }
    editor->change_count = count;
    return 1;
}

int skeleton_editor_chain_keyed(const unsigned int *bones, unsigned int count, const Reddo2dPoseValues *values,
                                const unsigned int *changed, unsigned int drag)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    editor->change_at = (editor->change_count != 0u) ? editor->change_at : editor->at;
    editor->change_serial += 1ULL;
    unsigned int tools[REDDO2D_BONES] = {0u};
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int bone = bones[at];
        editor->change_count += (editor->changed[bone] == 0u) ? 1u : 0u;
        editor->changes[bone] = values[at];
        editor->changed[bone] |= changed[at];
        tools[bone] = pose_timelines(bone, changed[at]);
    }
    const int written = (editor->auto_key != 0) && pose_keyed(tools, NULL, 0u, 0, drag);
    pose_bones_posed();
    return written;
}

void r2d_skeleton_key_automatic(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    g_skeleton_editor.auto_key = !g_skeleton_editor.auto_key;
}

int r2d_skeleton_key_set(const R2dSkeletonEditorCfg *args)
{
    const unsigned int bone = pose_lit_bone();
    if ((bone == REDDO2D_NONE) || (args->tool >= REDDO2D_TOOLS))
    {
        return 0;
    }
    unsigned int tools[REDDO2D_BONES] = {0u};
    // each selected bone takes a key, and the bone of the cursor does
    for (unsigned int at = 0u; at < g_skeleton_editor.head.bones; at += 1u)
    {
        const int takes = (at == bone) || skeleton_editor_bone_picked(at);
        tools[at] = takes ? pose_timelines(at, s_pose_values[s_pose_timelines[args->tool]]) : 0u;
    }
    return pose_keyed(tools, NULL, 0u, 0, VIEW_DRAG_NONE);
}

int r2d_skeleton_key_boned(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const int boned = (args->at < editor->rows) && (editor->tree[args->at].kind == REDDO2D_TREE_BONE);
    const unsigned int bone = boned ? editor->tree_places[args->at] : REDDO2D_NONE;
    if ((bone >= REDDO2D_BONES) || (editor->changed[bone] == 0u))
    {
        return 0;
    }
    unsigned int tools[REDDO2D_BONES] = {0u};
    tools[bone] = pose_timelines(bone, editor->changed[bone]);
    return pose_keyed(tools, NULL, 0u, 0, VIEW_DRAG_NONE);
}

int r2d_skeleton_key_changes(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const int changes = (editor->change_count != 0u) || skeleton_editor_deform_held() ||
                        skeleton_editor_visible_held() || skeleton_editor_inherit_held() ||
                        skeleton_editor_slot_held() || skeleton_editor_drawn_held() || skeleton_editor_event_held() ||
                        skeleton_editor_constraint_held() || skeleton_editor_sequence_held();
    if (!changes || (editor->mode != R2D_SKELETON_EDITOR_ANIMATE))
    {
        return 0;
    }
    unsigned int tools[REDDO2D_BONES];
    for (unsigned int bone = 0u; bone < REDDO2D_BONES; bone += 1u)
    {
        tools[bone] = pose_timelines(bone, editor->changed[bone]);
    }
    skeleton_editor_visible_keying();
    skeleton_editor_inherit_keying();
    skeleton_editor_slot_keying();
    skeleton_editor_drawn_keying();
    skeleton_editor_event_keying();
    skeleton_editor_constraint_keying();
    skeleton_editor_sequence_keying();
    return pose_keyed(tools, NULL, 0u, 1, VIEW_DRAG_NONE);
}

int skeleton_editor_deform_automatic(unsigned int drag)
{
    unsigned int tools[REDDO2D_BONES] = {0u};
    return (g_skeleton_editor.auto_key != 0) && pose_keyed(tools, NULL, 0u, 1, drag);
}

int skeleton_editor_visible_key(unsigned int drag)
{
    unsigned int tools[REDDO2D_BONES] = {0u};
    return pose_keyed(tools, NULL, 0u, 0, drag);
}

int skeleton_editor_deform_key(void)
{
    unsigned int tools[REDDO2D_BONES] = {0u};
    return pose_keyed(tools, NULL, 0u, 1, VIEW_DRAG_NONE);
}

// A put of keys: the bits of the timelines of each bone, then the sorted lines of keys that name the timelines and
// their count. Whether the deform that the editor holds takes a key follows. Last, 1 where each key went into the take
typedef struct
{
    unsigned int *timelines;
    const unsigned int *lines;
    unsigned int lines_count;
    int deform;
    int put;
} SkeletonKeysPut;

// The bits of the timelines of each bone into the put, from the keys of the animation `animation` whose lines the put
// holds. A key of a slot or of a constraint keys no timeline of a tool
static void pose_tools_found(const Reddo2dSkeleton *skeleton, unsigned int animation, const SkeletonKeysPut *put)
{
    const Reddo2dAnimation *const held = &skeleton->animations[animation];
    for (unsigned int key = 0u; key < held->keys; key += 1u)
    {
        const Reddo2dKey *const each = &skeleton->keys[held->first_key + key];
        const unsigned int tool = EMBED_CALL(reddo2d_dopesheet.tool, Reddo2dDopesheetCfg, .timeline = each->timeline);
        const unsigned int bone = REDDO2D_SKELETON_INDEX(each->target);
        const int keyed = (REDDO2D_SKELETON_KIND(each->target) == REDDO2D_SKELETON_BONE) && (tool != REDDO2D_NONE) &&
                          (bone < REDDO2D_BONES) && skeleton_editor_line_held(put->lines, put->lines_count, each->line);
        put->timelines[keyed ? bone : 0u] |= keyed ? (1u << each->timeline) : 0u;
    }
}

// The take of the body of the active animation of `skeleton`, then each key of the put into the take. The values of
// each key come from a pose of the frame on show in a temporary cell, which goes back
static void pose_text_keyed(const Reddo2dSkeleton *skeleton, void *context)
{
    const EachTextLengthCfg *const text = (const EachTextLengthCfg *)context;
    SkeletonKeysPut *const put = (SkeletonKeysPut *)text->context;
    SkeletonKeysTake *const take = skeleton_editor_keys_take();
    skeleton_editor_keys_body_taken(skeleton, context);
    Reddo2dPose *const pose =
        (take->fps > 0.0) ? g_platform_guard->temporary_buf_alloc(sizeof(Reddo2dPose), g_skeleton_owner) : NULL;
    if (pose == NULL)
    {
        return;
    }
    skeleton_editor_posed(skeleton, pose);
    const unsigned int animation = skeleton_editor_animation_found(skeleton);
    if (put->lines != NULL)
    {
        pose_tools_found(skeleton, animation, put);
    }
    int kept = 1;
    unsigned int any = 0u;
    for (unsigned int bone = 0u; bone < skeleton->count.bones; bone += 1u)
    {
        any |= put->timelines[bone];
        for (unsigned int timeline = 0u; timeline < POSE_TIMELINES; timeline += 1u)
        {
            const unsigned int tool = EMBED_CALL(reddo2d_dopesheet.tool, Reddo2dDopesheetCfg, .timeline = timeline);
            kept =
                kept && ((((put->timelines[bone] >> timeline) & 1u) == 0u) ||
                         EMBED_CALL(reddo2d_dopesheet.keyed, Reddo2dDopesheetCfg, .skeleton_read = skeleton,
                                    .animation = animation, .bone = bone, .tool = tool,
                                    .axis = SKELETON_EDITOR_AXIS(timeline), .frame = g_skeleton_editor.at,
                                    .values_read = &pose->bones[bone].local, .entries = take->entries,
                                    .entries_count = take->count, .entries_room = R2D_SKELETON_EDITOR_SHEET_KEYS,
                                    .entries_count_out = &take->count, .text_out = take->text, .length = take->length,
                                    .text_room = SKELETON_KEYS_BODY, .length_out = &take->length));
        }
    }
    kept = kept && (!put->deform || skeleton_editor_deform_put(skeleton, animation, take));
    // a deform adds 1 to the keys of the put, and no deform adds 0
    any |= (unsigned int)put->deform;
    kept = kept && skeleton_editor_visible_put(skeleton, animation, take, &any);
    kept = kept && skeleton_editor_inherit_put(skeleton, animation, take, &any);
    kept = kept && skeleton_editor_slot_put(skeleton, animation, pose, take, &any);
    kept = kept && skeleton_editor_drawn_put(skeleton, animation, take, &any);
    kept = kept && skeleton_editor_event_put(skeleton, animation, take, &any);
    kept = kept && skeleton_editor_constraint_put(skeleton, animation, take, &any);
    kept = kept && skeleton_editor_sequence_put(skeleton, animation, take, &any);
    put->put = kept && (any != 0u);
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

// the put of keys from the text of the view. The read gives the text on to the use, which only reads it
static void pose_text_taken(const EachTextLengthCfg *args)
{
    // the context of the read is not const, and the use reads the text through it and writes nothing
    (void)skeleton_editor_read(&(SkeletonEditorRead){
        .text = args->text, .length = args->length, .use = pose_text_keyed, .context = (void *)args});
}

int skeleton_editor_keys_put(unsigned int *timelines, const unsigned int *lines, unsigned int lines_count, int deform,
                             unsigned int drag)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    SkeletonKeysTake *const take = skeleton_editor_keys_take();
    take->count = 0u;
    take->fps = 0.0;
    take->held = 0;
    if ((editor->mode != R2D_SKELETON_EDITOR_ANIMATE) || (editor->span.frames == 0u))
    {
        return 0;
    }
    SkeletonKeysPut put = {timelines, lines, lines_count, deform, 0};
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = editor->key, .each = pose_text_taken,
                     .context = &put);
    return put.put && skeleton_editor_keys_placed_written(drag);
}

// the lines of the keys on show for Key Shown, sorted once and kept once each
static unsigned int s_pose_shown[R2D_SKELETON_EDITOR_SHEET_KEYS];

int skeleton_editor_key_shown(unsigned int drag)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const int graph = editor->tab == R2D_SKELETON_EDITOR_GRAPH;
    const unsigned int rows = graph ? editor->graph_rows : editor->sheet_rows;
    unsigned int count = 0u;
    for (unsigned int row = 0u; row < rows; row += 1u)
    {
        // a curve of the Graph with its dot on, or a row of the Dopesheet after its overview
        const int taken =
            graph ? ((editor->graph[row].kind == REDDO2D_DOPESHEET_TIMELINE) && (editor->graph[row].shown != 0u))
                  : (editor->sheet[row].kind != REDDO2D_DOPESHEET_OVERVIEW);
        const unsigned int first = graph ? editor->graph[row].first_key : editor->sheet[row].first;
        const unsigned int keys = taken ? (graph ? editor->graph[row].keys : editor->sheet[row].keys) : 0u;
        for (unsigned int at = 0u; (at < keys) && (count < R2D_SKELETON_EDITOR_SHEET_KEYS); at += 1u)
        {
            s_pose_shown[count] = graph ? editor->graph_keys[first + at].line : editor->keys[first + at].line;
            count += 1u;
        }
    }
    count = skeleton_editor_lines_sorted(s_pose_shown, count);
    unsigned int tools[REDDO2D_BONES] = {0u};
    return (count != 0u) && pose_keyed(tools, s_pose_shown, count, 0, drag);
}

int r2d_skeleton_key_shown(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    return skeleton_editor_key_shown(VIEW_DRAG_NONE);
}
