// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor.c: the tabs open as a skeleton, and the reads of the store for the editor on show. Each step loads
// the count of every put. A change of the count reads the head again. A new sheet of the file reads the rows of the
// tree and the Dopesheet from the text of the view. It also reads the frame on show and its bones once
#include "skeleton_editor.h"
#include "../../../includes/base/arith/arith.h"
#include "../../../includes/codecs/blake3/blake3.h"
#include "../../../includes/develop/editor/document.h"
#include "../../../includes/develop/editor/view.h"
#include "../../../includes/platform/platform.h"
#include "../../../includes/program/command_line/command_line_base.h"
#include "../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../includes/reddo/reddo2d/art.h"
#include "../../../includes/reddo/reddo2d/box_select.h"
#include "../../../includes/reddo/reddo2d/dopesheet_row.h"
#include "../../../includes/reddo/reddo2d/draw_order.h"
#include "../../../includes/reddo/reddo2d/edit.h"
#include "../../../includes/reddo/reddo2d/edit_mesh.h"
#include "../../../includes/reddo/reddo2d/edit_mesh_place.h"
#include "../../../includes/reddo/reddo2d/edit_tree.h"
#include "../../../includes/reddo/reddo2d/edit_weights.h"
#include "../../../includes/reddo/reddo2d/edit_weights_tool.h"
#include "../../../includes/reddo/reddo2d/graph.h"
#include "../../../includes/reddo/reddo2d/mesh_source.h"
#include "../../../includes/reddo/reddo2d/skeleton.h"
#include "../../../includes/reddo/reddo2d/skeleton_line.h"
#include "../../../includes/reddo/reddo2d/statement.h"
#include "../../../includes/reddo/reddo2d/tree_folder.h"
#include "../../../includes/reddo/reddo2d/warning.h"
#include "../../../includes/text/text.h"
#include "../console.h"
#include "skeleton_attachment_change.h"
#include "skeleton_audio.h"
#include "skeleton_bits.h"
#include "skeleton_bone_change.h"
#include "skeleton_change.h"
#include "skeleton_constraint_picks.h"
#include "skeleton_curve_drag.h"
#include "skeleton_deform.h"
#include "skeleton_drawn_row.h"
#include "skeleton_field.h"
#include "skeleton_folder.h"
#include "skeleton_foot_row.h"
#include "skeleton_frame_outline.h"
#include "skeleton_glide.h"
#include "skeleton_graph_row.h"
#include "skeleton_graph_store.h"
#include "skeleton_highlight.h"
#include "skeleton_key_mark.h"
#include "skeleton_key_type.h"
#include "skeleton_media.h"
#include "skeleton_physics.h"
#include "skeleton_picked_drag.h"
#include "skeleton_pins.h"
#include "skeleton_play.h"
#include "skeleton_plot.h"
#include "skeleton_preview_name.h"
#include "skeleton_reach.h"
#include "skeleton_row_set.h"
#include "skeleton_separate.h"
#include "skeleton_sequence.h"
#include "skeleton_sheet_pick.h"
#include "skeleton_sheet_view.h"
#include "skeleton_skin_copy.h"
#include "skeleton_skin_link.h"
#include "skeleton_slot_color.h"
#include "skeleton_slot_order.h"
#include "skeleton_sorted.h"
#include "skeleton_split.h"
#include "skeleton_timeline_key.h"
#include "skeleton_transform_copy.h"
#include "skeleton_tree_find.h"
#include "skeleton_tree_fold.h"
#include "skeleton_tree_search.h"
#include "skeleton_vertex_number.h"
#include "skeleton_vertex_text.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "clz/clz.h"
#include "memoria_operor/memoria_operor.h"
#include "skeleton_act.h"
#include "skeleton_call.h"
#include "skeleton_edit.h"
#include "skeleton_read.h"
#include "skeleton_step.h"
#include "skeleton_text.h"
#include "skeleton_work.h"

// the records and the calls that read them, whose values stand at the end of the file
static const SkeletonState s_state;
static const SkeletonReadCfg s_read;

static SkeletonPicture s_picture = {.node = REDDO2D_NONE, .attachment = REDDO2D_NONE, .slot = REDDO2D_NONE};
static Color s_picture_pixels[PICTURE_SIDE * PICTURE_SIDE];
// The floating panes. `s_panes` holds the state of each, and pane_opened puts the pane `pane` on show over the others
static R2dSkeletonPanesShown s_panes = {
    .order = {R2D_SKELETON_PANE_PREVIEW, R2D_SKELETON_PANE_WEIGHTS, R2D_SKELETON_PANE_MESH_TOOLS,
              R2D_SKELETON_PANE_ANIMATIONS, R2D_SKELETON_PANE_SKINS, R2D_SKELETON_PANE_PLAYBACK,
              R2D_SKELETON_PANE_SLOT_COLOR, R2D_SKELETON_PANE_GHOSTING, R2D_SKELETON_PANE_METRICS,
              R2D_SKELETON_PANE_OUTLINE, R2D_SKELETON_PANE_TIMELINE, R2D_SKELETON_PANE_EXPORT, R2D_SKELETON_PANE_PACK,
              R2D_SKELETON_PANE_PACKER, R2D_SKELETON_PANE_UNPACKER, R2D_SKELETON_PANE_AUDIO}};
static SkeletonSkins s_skins;
static SkeletonPlayback s_playback = {.speed = 100u, .checks = 1u << R2D_SKELETON_PLAYBACK_INTERPOLATED};
// The physics of the viewport (skeleton_physics.h). `physics_shown` is 1 where the clock of Simulate gives the pose on
// show, and the pose bake then draws it. Then comes a bit for each constraint with a spring that failed. The next two
// are the tick and the time of the next one. The last brings the constraint `constraint` to rest in the viewport and in
// the Preview, or each one with REDDO2D_NONE
static R2dSkeletonPhysics s_physics = {.checks = 1u << R2D_SKELETON_PHYSICS_SIMULATE};
// the toast on show
static R2dSkeletonToastShown s_toast;
static SkeletonEditor s_skeleton_editor;
// the ring of the jobs that change the state
static JobRing s_jobs_ring = JOB_RING_INIT(s_jobs_ring);
// what a call gives by its place, and what a call keeps from one call to the next
static R2dSkeletonConstraintPicks s_constraint_picks_last;
static float s_mesh_borders[4u * REDDO2D_MESH_PLACE_SIDES];
static Reddo2dEditMesh s_mesh_step;
static float s_mesh_line[4];
static R2dSkeletonGhost s_ghosts_spare[GHOSTS_MOST];
static Reddo2dEditDrag s_transforms_alone;
static char s_weights_other_names[REDDO2D_BOUND_BONES][REDDO2D_CHAIN_BYTES];
static Reddo2dEditMesh s_weights_kept;
static char s_slider_text[R2D_SKELETON_FIELD_BYTES];
static SkeletonViewport s_viewport;
static SkeletonTools s_tools;
static SkeletonTree s_tree;
static SkeletonPicked s_picked;
static SkeletonPlay s_play;
static SkeletonSheet s_dopesheet;
static SkeletonKeyPicks s_key_picks;
static SkeletonChanges s_changes;
static SkeletonGraph s_graph;
static SkeletonField s_field;
static SkeletonPicks s_picks;
static SkeletonShape s_shape;
// the properties of each bone as the last read of the text gives them, and their count
static R2dSkeletonBoneFact s_bone_keys[REDDO2D_BONES];
static unsigned int s_bone_keys_count;
static SkeletonRowSets s_row_sets;
static SkeletonMeshEdit s_skeleton_mesh = {.options = R2D_SKELETON_MESH_TRIANGLES,
                                           .trace = {.detail = 30u, .concavity = 50u, .refinement = 20u, .alpha = 10u}};
// the keys of the views of the tabs open as a skeleton, and their count
static char s_tabs[R2D_SKELETON_EDITOR_TABS][NAME_MAX_LEN];
static unsigned int s_tab_count;
static R2dSkeletonTakeKept s_adjust_kept;
static SkeletonBone s_bone;
// the change of the last move of the Create tool, a set of one bone
static R2dSkeletonBonesSet s_bone_set;
static BoneColor s_color = {.held = REDDO2D_NONE};
// the digits of the color on show
static char s_color_text[R2D_SKELETON_FIELD_BYTES];
static R2dSkeletonBoneLook s_bone_looks[REDDO2D_BONES];
// the length on show, and the new length of each bone of a write
static char s_bone_length[R2D_SKELETON_FIELD_BYTES];
static char s_bone_lengths[REDDO2D_BONES][R2D_SKELETON_FIELD_BYTES];
// The chains of the bones that move, and their count. A bone that moved has its new chain here
static char s_parent_names[REDDO2D_BONES][REDDO2D_CHAIN_BYTES];
static unsigned int s_parent_count;
// the vertices of an attachment that goes with its `slot`
static Reddo2dEditVertices s_slot_vertices;
static R2dSkeletonSplitPane s_split = {.count = R2D_SKELETON_SPLIT_FIRST};
static char s_split_text[R2D_SKELETON_FIELD_BYTES];
static R2dSkeletonPickedDrag s_bones;
// room for the vertices of an attachment at a press
static Reddo2dEditVertices s_bones_vertices;
static SheetBoxEdge s_box_edge = {0, 0u, 0.0, 0.0, 0.0f, 1.0, 0};
static GraphStore s_graph_store;
static R2dSkeletonCamera s_camera;
// the pan of the viewport or of the Outline, and its momentum (skeleton_glide.c)
static R2dSkeletonGlide s_glide;
static SkeletonOutline s_outline = {.ghosts = 1};
// the chain of the drag of the Pose tool
static Reddo2dEditChain s_skeleton_chain;
static SkeletonChoose s_choose;
static R2dSkeletonTakeClip s_clipboard;
static SkeletonCompensate s_compensate;
// the vertices of an attachment after the move, kept here until the write has them in its text
static Reddo2dEditVertices s_compensate_made;
static SkeletonConstraint s_constraint;
static ConstraintCopied s_copied;
// the node whose folder a person chooses in the picker of the system
static unsigned int s_files_browsing;
static R2dSkeletonConstraintPicks s_constraint_picks;
static R2dSkeletonCurveDrag s_curve_drag;
// the place in the take of the twin of each key, for a drag that copies the keys
static unsigned int s_twins[R2D_SKELETON_TAKE_KEYS];
static SkeletonDeform s_deform;
// the vertices of an attachment that its key button keys, kept here until the take gives all of them
static Reddo2dEditVertices s_deform_taken;
static SkeletonDrag s_skeleton_drag;
// the change of the last move, for each bone of the drag
static R2dSkeletonBonesSet s_skeleton_drag_set;
static SkeletonDrawn s_drawn = {.row = REDDO2D_NONE};
// the images stay at a rename until a press turns Keep image path off
//
// Then comes the count of the rows that keep their state at their places over the next read of the tree, 0 for none
static unsigned int s_rows_staying;
static SkeletonTreeEdit s_tree_edit = {.options = REDDO2D_RENAME_KEEP_PATH};
static SkeletonEvent s_event;
static FavorSlider s_favor;
// the line that the read of the view under way holds, and whether one is under way
static unsigned long long s_cursor_line;
static int s_cursor_held;
static SkeletonHandles s_handles;
static SkeletonHidden s_hidden;
static SkeletonInherit s_inherit;
static R2dSkeletonTake s_keys_take;
static SheetDrag s_sheet_drag;
// the lines of the keys under the pressed key
static unsigned int s_keys_under[R2D_SKELETON_EDITOR_SHEET_KEYS];
// the mesh of the text at a change, and the mesh that the change makes
static Reddo2dEditMesh s_mesh_text;
static Reddo2dEditMesh s_mesh_made;
// the write of a block of an attachment that the next replace of the view takes
static R2dSkeletonVertexWrite s_vertex_write;
static R2dSkeletonWires s_wires;
static R2dSkeletonTakeKept s_offset_kept;
// a bit for each option that is not as at the start, and the name tags on show
static unsigned int s_options_turned;
static R2dSkeletonTag s_options_tags[OPTIONS_TAGS];
static SkeletonOrigin s_origin;
static SkeletonSoft s_soft = {.checks = 1u << R2D_SKELETON_SOFT_HULL, .sliders = {0.25f, 1.0f}};
// the vertices of the path at a press, and the vertices after its edit
static Reddo2dEditVertices s_paths_taken;
static Reddo2dEditVertices s_paths_made;
// the place of each vertex of the path before its edit, REDDO2D_NONE for a new one
static unsigned int s_paths_sources[REDDO2D_EDIT_VERTICES];
static SkeletonPathNew s_new;
static SkeletonReplace s_replace = {.settings = {.types = REDDO2D_FIND_ALL}};
static SkeletonHighlight s_highlight = {.hovered = REDDO2D_NONE};
static SkeletonGhosts s_ghosts = {
    .settings = {.colors = {0xff200fa0u, 0x0f20ffa0u, 0xffffffc0u, 0xffffffc0u, 0xff200fa0u, 0x0f20ffffu},
                 .looks = {R2D_SKELETON_GHOST_IMAGES, R2D_SKELETON_GHOST_NONE, R2D_SKELETON_GHOST_IMAGES,
                           R2D_SKELETON_GHOST_NONE},
                 .sliders = {6.0f, 6.0f, 3.0f, 6.0f, 6.0f, 1.0f, 3.0f, 3.0f, 0.0f, 0.0f, 0.0f},
                 .options = (1u << R2D_SKELETON_GHOST_ANCHOR) | (1u << R2D_SKELETON_GHOST_LOOP)}};
static R2dSkeletonGhost s_ghost_list[GHOSTS_MOST];
static SkeletonMetrics s_metrics;
// the lines of the keys on show for Key Shown, sorted once and kept once each
static unsigned int s_pose_shown[R2D_SKELETON_EDITOR_SHEET_KEYS];
static SkeletonPosition s_position;
static SkeletonPreview s_preview;
static SkeletonRegionDrag s_region_drag;
static SkeletonSelects s_selects;
static R2dSkeletonSeparate s_separate;
static SkeletonSequence s_sequence;
// the selected keys before an edit, sorted by name
static R2dSkeletonKeySelected s_sheet_selected[R2D_SKELETON_EDITOR_SHEET_KEYS];
static SkeletonTimeline s_timeline;
static SkeletonSlot s_slot;
static SkeletonTint s_tint = {.picker = {.held = REDDO2D_NONE}, .channel = R2D_SKELETON_TINT_BRIGHTNESS};
static char s_tint_words[REDDO2D_SLOTS][R2D_SKELETON_FIELD_BYTES];
// the record and the timeline of each curve on show in the Graph, sorted, and their count
static unsigned long long s_sync_curves[R2D_SKELETON_GRAPH_ROWS];
static unsigned int s_sync_count = 0u;
static SkeletonTransforms s_transforms;
static R2dSkeletonVertexOrder s_transforms_order;
// the change of the last paste
static R2dSkeletonBonesSet s_transforms_set;
// the vertices of the copy as the read gives them
static Reddo2dEditVertices s_transforms_vertices;
// the serial of the text that the rows come from
static unsigned long long s_tree_serial;
static SkeletonValues s_values;
// the change of the last put, for each bone that takes it
static R2dSkeletonBonesSet s_values_set;
static SkeletonVertexDrag s_vertex_drag;
// the vertices of the selection in the last read, kept here until the read gives all of them
static Reddo2dEditVertices s_vertices_taken;
// the numbers of the attachment at the press of a drag of a field
static Reddo2dPoseValues s_vertices_pressed;
static SkeletonVisible s_visible;
static SkeletonWeightsOthers s_weights_others;
// the attachments that the view shows, and the table that a stroke writes
static R2dSkeletonWeightsMesh s_weights_meshes[R2D_SKELETON_WEIGHTS_MESHES + 1u];
static SkeletonWeights s_weights = {.sliders = {4.0f, 0.05f, 0.0f, 1.0f, 0.25f, 0.5f, WEIGHTS_BONES_MOST}};
static R2dSkeletonWeightsLock s_weights_locks[R2D_SKELETON_WEIGHTS_LOCKS];
static unsigned int s_weights_lock_count;
static R2dSkeletonWeightsWork s_weights_work;
// the table of the selection, the table of an action, and that of the other attachment of Weld
static Reddo2dEditWeights s_weights_table;
static Reddo2dEditWeights s_weights_made;
static Reddo2dEditWeights s_weights_other;
static Reddo2dEditVertices s_weights_set;
static Reddo2dEditVertices s_weights_set_made;
// the copied weights, the vertices that they come from, and the names of their bones
static Reddo2dEditWeights s_weights_copied;
static unsigned long long s_weights_copied_picks[REDDO2D_EDIT_VERTEX_WORDS];
static char s_weights_copied_names[REDDO2D_BOUND_BONES][REDDO2D_CHAIN_BYTES];
static unsigned int s_weights_copies = WEIGHTS_COPY_NONE;
// the name and the line of the statement of each bone of the table, and the rows that the pane shows
static char s_weights_names[REDDO2D_BOUND_BONES][REDDO2D_CHAIN_BYTES];
static unsigned int s_weights_lines[REDDO2D_BOUND_BONES];
static R2dSkeletonWeightsRow s_weights_rows[R2D_SKELETON_WEIGHTS_ROWS];
// the vertices that the last Weld changed on each attachment
static unsigned int s_weights_welds;
// 1 where the attachment of the pane leads the selection as a change of the weights begins
static int s_weights_leads;
static SkeletonWeightsTool s_weights_tool = {.checks = R2D_SKELETON_WEIGHTS_PIES};
// the place in the list of each bone of the skeleton, from 1, and 0 for a bone that the list does not have
static unsigned char s_weights_bone_at[REDDO2D_BONES];
static SkeletonWeightsStroke s_weights_stroked;

// the place `part` parts after the frame `at` put on show, with no play
static void position_put(unsigned int at, unsigned int part);
// The number of the slider `at` of the floating panes as its field shows it, NULL for no slider. Then a typed text put
// into it, and a step of it. Each answer is 1 where the text of the skeleton changed (skeleton_editor.c)
static int skeleton_editor_slider_typed(unsigned int at, const char *text, unsigned long long length);
static int skeleton_editor_slider_stepped(unsigned int at, float steps);
// The edges of Highlight attachments made again where the selection, the pointer or the pose changed. Next is 1 while
// they need the pose bake to stay open. Then come the edges drawn in the pose bake from `pose`, with 1 where they drew.
// Last are a row of their layer, and the layer as the view shows it (skeleton_editor.c)
static void skeleton_editor_highlight_followed(void);

// the rows of the tree read again from the text of the view on show (skeleton_editor.c)
static void skeleton_editor_tree_read(void);
// The rows read again where the text changed since their last read. An undo can give back a text that the store has,
// and no bake comes for it. 1 where the rows changed (skeleton_editor.c)
static int skeleton_editor_tree_followed(void);
// The text of the length of the bone of the cursor, NULL where no field shows it. The next two put a typed text and
// add `steps` to the length of each selected bone. 1 where the text changed (skeleton_editor.c)
static int skeleton_editor_bone_length_stepped(float steps);

// The frame on show and its bones read from the store. In animate mode it is the frame of the active animation, and
// else the frame of the setup pose. None where the sheet has no such frame (skeleton_editor.c)
static void skeleton_editor_frame_read(void);
// The active animation found again by its name in a new sheet, at the same frame where it has one. None where the
// sheet has no animation of the name (skeleton_editor.c)
static void skeleton_editor_span_found(void);
// The rows of the Dopesheet of the active animation read again from the text of the view on show. None where no
// animation is active (skeleton_editor.c)
static void skeleton_editor_sheet_read(void);

// 1 where the Dopesheet shows the key `key`. Its record shows, and the filters of the Dopesheet show at least one curve
// of its timeline (skeleton_editor.c)
static int skeleton_editor_sheet_key_kept(const Reddo2dSkeleton *skeleton, const Reddo2dKey *key);
// The rows of the Dopesheet read again where the cursor moved to another line that holds no key, while the Dopesheet
// is on show. 1 where this call read them again (skeleton_editor.c)
static int skeleton_editor_rows_tracked(void);
// the rows of the view on show at the foot read again from the text (skeleton_editor.c)
static void skeleton_editor_foot_read(void);
// The lines of the selection sorted once and kept once each. Then each key of the Dopesheet and of the Graph stands
// selected where the selection holds its line (skeleton_editor.c)
static void skeleton_editor_selection_sorted(void);

// 1 where the active skin shows the key `key`. A key of a bone shows where the bone is active. A deform key shows where
// its skin is `default` or the active skin, or where Show all skin attachments is on. Each other key shows
// (skeleton_editor.c)
static int skeleton_editor_active_kept(const Reddo2dSkeleton *skeleton, const Reddo2dKey *key);

// The rows of Draw Order laid again where the order on show is another one
static void skeleton_editor_drawn_laid(void);
// Whether a drag of Edit Mesh holds, and its move to `x`, `y`. 1 where the text or the view changed. The release writes
// the edge that the drag made (skeleton_editor.c)
static void skeleton_editor_mesh_released(void);
// the bits of the tools of edit.h whose values the bits `changed` of edit.h name (skeleton_editor.c)
// each change that no key holds lost (skeleton_editor.c)
static void skeleton_editor_changes_cleared(void);
// The bones on show posed from the text of the view where a bone holds a change. A change of another frame, or of
// setup mode, goes first (skeleton_editor.c)
static void skeleton_editor_changes_followed(void);

// The line from 1 of the bone under the pointer while the option hides the bones, or 0. Then the name tags on show,
// with their count (skeleton_editor.c)
static unsigned long long skeleton_editor_bone_hovered(void);
// The rows of the Graph of the active animation of `skeleton` made, where the Graph is on show
// (skeleton_editor.c)
static void skeleton_editor_graph_made(const Reddo2dSkeleton *skeleton);

// The rows of the Graph read again from the text of the view on show. None where the Graph is not on show or no
// animation is active (skeleton_editor.c)
static void skeleton_editor_graph_read(void);

// The change `change` of the mesh written into the text of the view on show. `args` has the values that the change
// takes. The change works on `mesh_read` of `args`, or on the mesh of the text where that is NULL. `drag` is the step
// of undo of the write. The mesh of the edit mode is then the new mesh. 1, or 0 where the change refuses
// (skeleton_editor.c)
static int skeleton_editor_mesh_changed(int (*change)(const Reddo2dEditCfg *args), const Reddo2dEditCfg *args,
                                        unsigned int drag);

// the find `find` with `.kinds`, `.kind` and the like in the rows of the tree on show
#define TREE_FOUND(find_, ...)                                                                                         \
    EMBED_CALL(find_, R2dSkeletonTreeFindCfg, .rows_read = s_tree.tree,                                     \
               .places_read = s_tree.tree_places, .count = s_tree.rows, __VA_ARGS__)

int r2d_skeleton_editor_opened(const R2dSkeletonEditorCfg *args)
{
    return skeleton_call_opened_called(
        &(SkeletonCallCfg){.state = &s_state, .own_tab_count = &s_tab_count, .own_tabs = s_tabs, .args_read = args});
}

void r2d_skeleton_editor_closed(const R2dSkeletonEditorCfg *args)
{
    const unsigned int at = skeleton_read_skeleton_tab_at(&(SkeletonReadCfg){.state = &s_state, .key = args->key});
    if (at == R2D_SKELETON_EDITOR_TABS)
    {
        return;
    }
    // the last key takes the place of the closed one, and the order of the tabs means nothing
    s_tab_count -= 1u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_tabs[at], .src = s_tabs[s_tab_count], .bytes = NAME_MAX_LEN);
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_skeleton_editor.key, .other = args->key, .cap = NAME_MAX_LEN))
    {
        skeleton_work_mesh_dropped(&(SkeletonWorkCfg){.state = &s_state, .own_mesh_edit = &s_skeleton_mesh});
        skeleton_call_selects_cleared(&(SkeletonCallCfg){.state = &s_state, .own_selects = &s_selects});
        r2d_skeleton_transform_closed(args);
        r2d_skeleton_editor_released(args);
        skeleton_editor_changes_cleared();
        skeleton_work_preview_closed(
            &(SkeletonWorkCfg){.state = &s_state, .own_panes = &s_panes, .own_preview = &s_preview});
        EMBED_CALL(r2d_skeleton_audio.ended, R2dSkeletonAudioCfg, .event = 0u);
        EMBED_CALL(r2d_skeleton_media.ended, R2dSkeletonMediaCfg, .kind = 0u);
        s_skeleton_editor.key[0] = '\0';
    }
}

int r2d_skeleton_editor_is_open(const R2dSkeletonEditorCfg *args)
{
    return skeleton_read_skeleton_tab_at(&(SkeletonReadCfg){.state = &s_state, .key = args->key}) !=
           R2D_SKELETON_EDITOR_TABS;
}

void r2d_skeleton_editor_shown(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    char path[PATH_MAX_LEN];
    if (args->root != NULL)
    {
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->root, .relative = args->path, .joined = path);
    }
    else
    {
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = path, .src = args->path, .cap = PATH_MAX_LEN);
    }
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = editor->key, .src = args->key, .cap = NAME_MAX_LEN);
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = path, .other = editor->path, .cap = PATH_MAX_LEN))
    {
        return;
    }
    skeleton_work_mesh_dropped(&(SkeletonWorkCfg){.state = &s_state, .own_mesh_edit = &s_skeleton_mesh});
    r2d_skeleton_editor_released(args);
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = editor->path, .src = path, .cap = PATH_MAX_LEN);
    skeleton_work_camera_cleared(&(SkeletonWorkCfg){
        .state = &s_state, .own_camera = &s_camera, .own_glide = &s_glide, .own_outline = &s_outline});
    editor->head = (R2dSheetHead){0};
    s_viewport.frame = (R2dSheetFrame){0};
    s_tree.rows = 0u;
    s_tree.seen = 0u;
    editor->mode = R2D_SKELETON_EDITOR_SETUP;
    s_play.span = (R2dSheetSpan){0};
    s_play.at = 0u;
    s_play.playing = 0;
    s_playback.part = 0.0f;
    s_playback.played = 0;
    s_field.field_open = 0;
    // each skeleton begins with its whole animation across the Dopesheet
    s_dopesheet.sheet_view[0] = 0.0f;
    s_dopesheet.sheet_view[1] = 0.0f;
    s_play.loop_ends[0] = REDDO2D_NONE;
    s_play.loop_ends[1] = REDDO2D_NONE;
    s_dopesheet.sheet_rows = 0u;
    s_dopesheet.key_count = 0u;
    s_dopesheet.expansions = 0u;
    s_dopesheet.sheet_first = 0u;
    s_key_picks.selections = 0u;
    s_key_picks.anchor = REDDO2D_NONE;
    s_dopesheet.boxing = 0;
    s_dopesheet.mark_count = 0u;
    s_graph.graph_rows = 0u;
    s_graph.graph_key_count = 0u;
    s_graph.graph_point_count = 0u;
    s_graph.graph_first = 0u;
    skeleton_call_row_sets_emptied(&(SkeletonCallCfg){.state = &s_state, .own_row_sets = &s_row_sets});
    s_graph.shown_count = 0u;
    s_graph.plot[2] = 0.0f;
    editor->skin = REDDO2D_NONE;
    s_skins.active[0] = '\0';
    s_skins.known = 0u;
    s_skins.pins.count = 0u;
    s_skins.held = 0u;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_skins.first, .val = 0, .bytes = sizeof(s_skins.first));
    s_skins.serial += 1ULL;
    skeleton_work_ghosts_cleared(&(SkeletonWorkCfg){.state = &s_state, .own_ghosts = &s_ghosts});
    s_picked.group_picked = REDDO2D_NONE;
    s_picked.event_picked = REDDO2D_NONE;
    s_picked.event_row = REDDO2D_NONE;
    s_picked.event_name[0] = '\0';
    s_picked.file_row = REDDO2D_NONE;
    s_picked.folder_row = REDDO2D_NONE;
    s_picked.constraint_picked = REDDO2D_NONE;
    s_picked.constraint_name[0] = '\0';
    skeleton_work_constraint_picks_alone(
        &(SkeletonWorkCfg){.state = &s_state, .own_constraint_picks = &s_constraint_picks});
    s_picked.slot_picked = REDDO2D_NONE;
    s_picked.slot_row = REDDO2D_NONE;
    s_picked.slot_drawn = 0;
    s_picked.skin_picked[0] = '\0';
    s_picked.skin_row = REDDO2D_NONE;
    s_picked.duplicate_open = 0;
    skeleton_edit_tree_edit_closed(
        &(SkeletonEditCfg){.state = &s_state, .own_field = &s_field, .own_tree_edit = &s_tree_edit});
    s_picked.resize_line = 0u;
    s_picked.link_kind = REDDO2D_TREE_GROUP;
    s_picked.link_place = REDDO2D_NONE;
    s_picked.link_row = REDDO2D_NONE;
    s_picked.link_under = 0;
    s_picked.skin_adding = 0;
    s_picked.link_every = 0;
    s_picked.link_skin = REDDO2D_NONE;
    s_picked.attachment_row = REDDO2D_NONE;
    s_picked.parenting = 0;
    skeleton_work_choose_ended(&(SkeletonWorkCfg){.state = &s_state, .own_choose = &s_choose});
    s_tree.skins_opened = 0ULL;
    s_tree.bones_skinned = 0;
    s_tree.skin_plain = REDDO2D_NONE;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_tree.bones_shown, .val = 0xff, .bytes = sizeof(s_tree.bones_shown));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_tree.constraints_shown, .val = 0xff,
               .bytes = sizeof(s_tree.constraints_shown));
    skeleton_edit_hidden_read(&(SkeletonEditCfg){.state = &s_state, .own_hidden = &s_hidden, .own_tree = &s_tree});
    skeleton_call_separate_cleared(&(SkeletonCallCfg){.state = &s_state, .own_separate = &s_separate});
    skeleton_editor_changes_cleared();
    // the count of every put is never this, and so the next step reads the head
    editor->count = ~0ULL;
}

static void skeleton_editor_frame_read(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const int animated = (editor->mode == R2D_SKELETON_EDITOR_ANIMATE) && (s_play.span.frames != 0u);
    // past the end of the animation, the bake gives its last frame, and the pose bake draws the pose there
    const unsigned int last = animated ? (s_play.span.frames - 1u) : 0u;
    const unsigned int held = (s_play.at < last) ? s_play.at : last;
    const unsigned int at = animated ? (s_play.span.first + held) : editor->head.setup;
    const int framed = (editor->head.refusal_length == 0u) && (editor->head.frames != 0u) && (at != REDDO2D_NONE);
    s_viewport.framed = framed && EMBED_CALL(r2d_sheets.frame, CliServersSheetsCfg, .path = editor->path,
                                          .puts = editor->head.puts, .at = at, .frame_out = &s_viewport.frame);
    if (!s_viewport.framed)
    {
        s_viewport.frame = (R2dSheetFrame){0};
    }
    if (!framed || !EMBED_CALL(r2d_sheets.bones, CliServersSheetsCfg, .path = editor->path, .puts = editor->head.puts,
                               .at = at, .bones_out = s_viewport.bones))
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = s_viewport.bones, .val = 0u, .bytes = sizeof(s_viewport.bones));
    }
    const int outlined =
        framed && EMBED_CALL(r2d_sheets.outlines, CliServersSheetsCfg, .path = editor->path, .puts = editor->head.puts,
                             .at = at, .outlines_out = s_viewport.outlines, .places_out = s_viewport.outline_places,
                             .count = REDDO2D_SLOTS, .room = R2D_SKELETON_OUTLINE_VERTICES);
    s_viewport.outline_count = outlined ? editor->head.outlines : 0u;
    s_viewport.pose_serial += 1ULL;
    // the physics follows a new pose until it is still again
    s_physics.still = 0u;
    skeleton_editor_changes_followed();
}

// A new sheet of the file read: its head, the rows of the tree, the active animation, the Dopesheet, and the frame on
// show. 1 where the puts of the file changed
static int skeleton_sheet_read(void)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const unsigned long long count = r2d_sheets_count();
    if ((editor->path[0] == '\0') || (count == editor->count))
    {
        return 0;
    }
    editor->count = count;
    const unsigned long long had = editor->head.puts;
    if (!EMBED_CALL(r2d_sheets.head, CliServersSheetsCfg, .path = editor->path, .head_out = &editor->head))
    {
        editor->head = (R2dSheetHead){0};
    }
    if (editor->head.puts == had)
    {
        return 0;
    }
    // the selection of an edit that made or took bones holds for the bones of its bake too
    if ((s_picks.pick_next != 0u) && (s_picks.pick_next == editor->head.bones))
    {
        s_picks.pick_bones = editor->head.bones;
        s_picks.pick_next = 0u;
    }
    EMBED_CALL(r2d_console.put, R2dConsoleCfg, .text = editor->head.refusal, .length = editor->head.refusal_length);
    skeleton_editor_tree_read();
    skeleton_editor_span_found();
    skeleton_editor_sheet_read();
    skeleton_editor_frame_read();
    return 1;
}

int r2d_skeleton_editor_step(const R2dSkeletonEditorCfg *args)
{
    skeleton_step_replace_followed(
        &(SkeletonStepCfg){.state = &s_state, .own_picks = &s_picks, .own_replace = &s_replace, .own_tree = &s_tree});
    const int read = skeleton_sheet_read() | skeleton_editor_tree_followed() |
                     skeleton_step_mesh_left(&(SkeletonStepCfg){.state = &s_state, .own_mesh_edit = &s_skeleton_mesh});
    const int faded =
        skeleton_work_event_faded(
            &(SkeletonWorkCfg){.state = &s_state, .own_event = &s_event, .now_ms = args->now_ms}) |
        skeleton_work_outline_faded(
            &(SkeletonWorkCfg){.state = &s_state, .own_outline = &s_outline, .now_ms = args->now_ms}) |
        EMBED_CALL(r2d_skeleton_toast.faded, R2dSkeletonToastCfg, .shown = &s_toast, .now_ms = args->now_ms);
    const int advanced = skeleton_step_advanced(&(SkeletonStepCfg){.state = &s_state,
                                                                   .own_dopesheet = &s_dopesheet,
                                                                   .own_event = &s_event,
                                                                   .own_physics = &s_physics,
                                                                   .own_play = &s_play,
                                                                   .own_playback = &s_playback,
                                                                   .now_ms = args->now_ms}) |
                         faded |
                         skeleton_work_camera_glided(&(SkeletonWorkCfg){.state = &s_state,
                                                                        .own_camera = &s_camera,
                                                                        .own_glide = &s_glide,
                                                                        .own_outline = &s_outline,
                                                                        .now_ms = args->now_ms});
    const int followed = skeleton_step_sheet_followed(
        &(SkeletonStepCfg){.state = &s_state, .own_key_picks = &s_key_picks, .own_sheet_selected = s_sheet_selected});
    const int tracked = skeleton_editor_rows_tracked();
    const int previewed = skeleton_call_previewed(&(SkeletonCallCfg){
        .state = &s_state, .own_preview = &s_preview, .own_skins = &s_skins, .now_ms = args->now_ms});
    const int valued = skeleton_call_values_followed(&(SkeletonCallCfg){.state = &s_state,
                                                                        .own_bones = &s_bones,
                                                                        .own_bones_vertices = &s_bones_vertices,
                                                                        .own_deform = &s_deform,
                                                                        .own_physics = &s_physics,
                                                                        .own_values = &s_values,
                                                                        .own_values_set = &s_values_set,
                                                                        .own_vertices_taken = &s_vertices_taken}) |
                       skeleton_step_picture_followed(
                           &(SkeletonStepCfg){.state = &s_state, .own_picture = &s_picture, .now_ms = args->now_ms}) |
                       skeleton_act_weights_followed(&(SkeletonActCfg){.state = &s_state,
                                                                       .own_mesh_made = &s_mesh_made,
                                                                       .own_mesh_text = &s_mesh_text,
                                                                       .own_physics = &s_physics,
                                                                       .own_weights = &s_weights,
                                                                       .own_weights_lines = s_weights_lines,
                                                                       .own_weights_locks = s_weights_locks,
                                                                       .own_weights_names = s_weights_names,
                                                                       .own_weights_others = &s_weights_others,
                                                                       .own_weights_set = &s_weights_set,
                                                                       .own_weights_set_made = &s_weights_set_made,
                                                                       .own_weights_table = &s_weights_table});
    skeleton_call_selects_followed(&(SkeletonCallCfg){.state = &s_state, .own_selects = &s_selects});
    skeleton_call_order_followed(&(SkeletonCallCfg){.state = &s_state, .own_transforms_order = &s_transforms_order});
    return read | advanced | followed | tracked | previewed | valued;
}

void r2d_skeleton_editor_view(const R2dSkeletonEditorCfg *args)
{
    // a new read of the tree comes before each state of its rows
    skeleton_editor_drawn_laid();
    skeleton_work_cursor_hold(&(SkeletonWorkCfg){
        .state = &s_state, .own_cursor_held = &s_cursor_held, .own_cursor_line = &s_cursor_line, .held_i32 = 1});
    skeleton_step_sync_viewed(
        &(SkeletonStepCfg){.state = &s_state, .own_dopesheet = &s_dopesheet, .own_graph = &s_graph});
    skeleton_act_deform_states(&(SkeletonActCfg){.state = &s_state, .own_tree = &s_tree});
    // the rows of the draw order go to their places before the slots get their states
    skeleton_step_drawn_states(&(SkeletonStepCfg){.state = &s_state, .own_picked = &s_picked, .own_tree = &s_tree});
    skeleton_act_visible_states(&(SkeletonActCfg){.state = &s_state, .own_tree = &s_tree});
    skeleton_edit_event_states(&(SkeletonEditCfg){.state = &s_state, .own_event = &s_event, .own_tree = &s_tree});
    skeleton_act_skin_states(&(SkeletonActCfg){.state = &s_state, .own_tree = &s_tree});
    skeleton_step_picks_states(&(SkeletonStepCfg){.state = &s_state, .own_picks = &s_picks, .own_tree = &s_tree});
    skeleton_edit_constraint_picks_states(&(SkeletonEditCfg){.state = &s_state});
    skeleton_step_ghosts_followed(&(SkeletonStepCfg){.state = &s_state,
                                                     .own_ghost_list = s_ghost_list,
                                                     .own_ghosts = &s_ghosts,
                                                     .own_ghosts_spare = s_ghosts_spare,
                                                     .own_highlight = &s_highlight,
                                                     .own_mesh_text = &s_mesh_text,
                                                     .own_physics = &s_physics,
                                                     .own_picks = &s_picks,
                                                     .own_picture = &s_picture,
                                                     .own_picture_pixels = s_picture_pixels,
                                                     .own_viewport = &s_viewport});
    skeleton_editor_highlight_followed();
    skeleton_call_metrics_followed(
        &(SkeletonCallCfg){.state = &s_state, .own_metrics = &s_metrics, .own_physics = &s_physics});
    skeleton_call_exporter_followed(&(SkeletonCallCfg){.state = &s_state, .own_physics = &s_physics});
    const SkeletonEditor *const editor = &s_skeleton_editor;
    unsigned int states[REDDO2D_TOOLS];
    skeleton_work_key_states(&(SkeletonWorkCfg){.state = &s_state, .states = states});
    unsigned int position_count = 0u;
    const R2dSkeletonPosition *const positions = skeleton_call_positions(&(SkeletonCallCfg){
        .state = &s_state, .own_physics = &s_physics, .own_position = &s_position, .count_out = &position_count});
    *args->shown_out = (R2dSkeletonEditorShown){
        .key = editor->key,
        .head = &editor->head,
        .frame = s_viewport.posed ? &s_viewport.posed_frame : &s_viewport.frame,
        .bones = s_viewport.bones,
        .tool = s_tools.tool,
        .axes = s_tools.axes,
        .tree = s_tree.tree,
        .rows = s_tree.rows,
        .tree_seen = s_tree.tree_seen,
        .seen = s_tree.seen,
        .tree_filter = R2D_SKELETON_TREE_FILTER_ALL & ~skeleton_read_tree_filter_bits(&s_read),
        .tree_filtering = s_tree.tree_filtering,
        .tree_filter_open = s_tree.tree_filter_open,
        .search_text = s_tree.search_text,
        .search_length = s_tree.search_length,
        .search_wrong = s_tree.search_wrong,
        .searching = (s_tree.search_length != 0ULL) && !s_tree.search_wrong,
        .search_filters = s_tree.tree_filtering && s_tree.search_filters,
        .replace = skeleton_read_replace_shown(&s_read),
        .weights = skeleton_step_weights_shown(&(SkeletonStepCfg){.state = &s_state,
                                                                  .own_weights = &s_weights,
                                                                  .own_weights_bone_at = s_weights_bone_at,
                                                                  .own_weights_made = &s_weights_made,
                                                                  .own_weights_meshes = s_weights_meshes,
                                                                  .own_weights_names = s_weights_names,
                                                                  .own_weights_rows = s_weights_rows}),
        .panes = s_panes,
        .soft = skeleton_call_soft_shown(&(SkeletonCallCfg){.state = &s_state, .own_soft = &s_soft}),
        .lists = skeleton_read_lists_shown(&s_read),
        .playback = skeleton_read_playback_shown(&s_read),
        .ghosts = skeleton_read_ghosts_shown(&s_read),
        .highlight = skeleton_read_highlight_shown(&s_read),
        .metrics = skeleton_read_metrics_shown(&s_read),
        .exporter = skeleton_read_exporter_shown(&s_read),
        .outline = skeleton_read_outline_shown(&s_read),
        .toast = s_toast.text,
        .timeline = skeleton_read_timeline_shown(&s_read),
        .audio = skeleton_read_audio_shown(&s_read),
        .moment = skeleton_read_moment(&s_read),
        .part = skeleton_read_part(&s_read),
        .picture = skeleton_read_picture_frame(&s_read),
        .picture_row = s_picture.row,
        .mode = editor->mode,
        .span = &s_play.span,
        .at = s_play.at,
        .playing = s_play.playing,
        .loop = s_play.loop,
        .sheet = s_dopesheet.sheet,
        .sheet_rows = s_dopesheet.sheet_rows,
        .keys = s_dopesheet.keys,
        .key_count = s_dopesheet.key_count,
        .frames = s_play.span.frames,
        .sheet_first = s_dopesheet.sheet_first,
        .boxing = s_dopesheet.boxing,
        .box = {s_dopesheet.box[0], s_dopesheet.box[1], s_dopesheet.box[2], s_dopesheet.box[3]},
        .key_states = {states[0], states[1], states[2], states[3]},
        .auto_key = s_tools.auto_key,
        .compensate = skeleton_read_compensating(&s_read),
        .compensated = skeleton_call_compensated(&(SkeletonCallCfg){.state = &s_state}),
        .tab = s_graph.tab,
        .graph = s_graph.graph,
        .graph_rows = s_graph.graph_rows,
        .graph_keys = s_graph.graph_keys,
        .graph_key_count = s_graph.graph_key_count,
        .graph_points = s_graph.graph_points,
        .graph_point_count = s_graph.graph_point_count,
        .graph_first = s_graph.graph_first,
        .plot = {s_graph.plot[0], s_graph.plot[1], s_graph.plot[2], s_graph.plot[3]},
        .graph_auto = s_graph.graph_auto,
        .plot_boxing = s_graph.plot_boxing,
        .plot_box = {s_graph.plot_box[0], s_graph.plot_box[1], s_graph.plot_box[2], s_graph.plot_box[3]},
        .graph_axes = R2D_SKELETON_GRAPH_AXES & ~s_graph.graph_axes_off,
        .graph_snapping = !s_graph.graph_snap_off,
        .plot_snapped = s_graph.plot_snapped,
        .plot_snap = s_graph.plot_snap,
        .graph_shape = s_graph.graph_shape,
        .graph_stored = skeleton_read_store_points(&s_read),
        .graph_storing = skeleton_read_store_held(&s_read),
        .graph_favor_mode = skeleton_read_favor_mode(&s_read),
        .graph_favor = skeleton_read_favor_place(&s_read),
        .graph_favoring = skeleton_read_favor_held(&s_read),
        .locked = s_graph.locked[skeleton_read_foot(&s_read)],
        .filter = skeleton_read_filter_mask(&(SkeletonReadCfg){.state = &s_state, .foot = skeleton_read_foot(&s_read)}),
        .filtering = s_graph.filtering[skeleton_read_foot(&s_read)],
        .filter_open = s_graph.filter_open,
        .sheet_shift = s_dopesheet.sheet_shift,
        .sheet_offset = s_dopesheet.sheet_offset,
        .sheet_adjust = s_dopesheet.sheet_adjust,
        .sheet_current = s_dopesheet.sheet_current,
        .view_settings =
            {skeleton_read_setting_on(&(SkeletonReadCfg){.state = &s_state, .at = R2D_SKELETON_SETTING_TOOLBAR}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = &s_state, .at = R2D_SKELETON_SETTING_ROWS}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = &s_state, .at = R2D_SKELETON_SETTING_SYNC}),
             skeleton_read_setting_on(
                 &(SkeletonReadCfg){.state = &s_state, .at = R2D_SKELETON_SETTING_SKIN_ATTACHMENTS}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = &s_state, .at = R2D_SKELETON_SETTING_SKIN_NAMES}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = &s_state, .at = R2D_SKELETON_SETTING_TREE_SKIN}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = &s_state, .at = R2D_SKELETON_SETTING_VIEWPORT_SKIN}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = &s_state, .at = R2D_SKELETON_SETTING_SKELETON_NAMES}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = &s_state, .at = R2D_SKELETON_SETTING_CONFIRM}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = &s_state, .at = R2D_SKELETON_SETTING_DOUBLE}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = &s_state, .at = R2D_SKELETON_SETTING_SCROLL}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = &s_state, .at = R2D_SKELETON_SETTING_TOOLTIPS}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = &s_state, .at = R2D_SKELETON_SETTING_SLOT_FOLDERS}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = &s_state, .at = R2D_SKELETON_SETTING_SLOT_PATHS}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = &s_state, .at = R2D_SKELETON_SETTING_SHEET_PAUSE}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = &s_state, .at = R2D_SKELETON_SETTING_SHEET_FRAME}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = &s_state, .at = R2D_SKELETON_SETTING_SHEET_KEY}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = &s_state, .at = R2D_SKELETON_SETTING_GRAPH_DRAG}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = &s_state, .at = R2D_SKELETON_SETTING_GRAPH_FRAME}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = &s_state, .at = R2D_SKELETON_SETTING_GRAPH_KEY}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = &s_state, .at = R2D_SKELETON_SETTING_MIDDLE}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = &s_state, .at = R2D_SKELETON_SETTING_ZOOM}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = &s_state, .at = R2D_SKELETON_SETTING_ANISOTROPIC}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = &s_state, .at = R2D_SKELETON_SETTING_EDGES}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = &s_state, .at = R2D_SKELETON_SETTING_MISSING}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = &s_state, .at = R2D_SKELETON_SETTING_BACKFACE}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = &s_state, .at = R2D_SKELETON_SETTING_HIGHLIGHT}),
             skeleton_read_setting_on(
                 &(SkeletonReadCfg){.state = &s_state, .at = R2D_SKELETON_SETTING_HIGHLIGHT_SMOOTH}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = &s_state, .at = R2D_SKELETON_SETTING_MOMENTUM}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = &s_state, .at = R2D_SKELETON_SETTING_SMOOTH_SCROLL})},
        .bones_shown = s_tree.bones_viewed,
        .field_open = s_field.field_open,
        .field = s_field.field,
        .field_text = s_field.field_text,
        .field_length = s_field.field_length,
        .field_selected = s_field.field_selected,
        .loop_ends = {s_play.loop_ends[0], s_play.loop_ends[1]},
        .sheet_boxes = &s_dopesheet.sheet_boxes[0][0],
        .sheet_box_count = s_dopesheet.sheet_box_count,
        // the bones that Bind holds stand lit in place of the selection
        .bone_picks = (skeleton_read_weights_bound(&s_read) != NULL)
                          ? skeleton_read_weights_bound(&s_read)
                          : (skeleton_read_picks_held(&s_read) ? s_picks.bone_picks : NULL),
        .slot_picks = skeleton_read_picks_held(&s_read) ? s_picks.slot_picks : NULL,
        .bone_boxing = skeleton_read_box_shown(&s_read),
        .bone_box = {s_picks.bone_box[0], s_picks.bone_box[1], s_picks.bone_box[2], s_picks.bone_box[3]},
        .outlines = s_viewport.outlines,
        .outline_count = s_viewport.outline_count,
        .outline_places = s_viewport.outline_places,
        .shape_slot = (s_shape.shape != 0u) ? (s_shape.shape - 1u) : REDDO2D_NONE,
        .shape_type = s_shape.shape_type,
        .shape_closed = s_shape.shape_closed,
        .shape_constant = s_shape.shape_constant,
        .vertex_picks = s_shape.vertex_picks,
        .origin = skeleton_work_origin(&(SkeletonWorkCfg){.state = &s_state, .own_origin = &s_origin}),
        .origin_circled = skeleton_read_origin_circled(&s_read),
        .camera = skeleton_read_camera(&s_read),
        .handles = skeleton_work_handles(
            &(SkeletonWorkCfg){.state = &s_state, .own_handles = &s_handles, .own_origin = &s_origin}),
        .handle_lit = skeleton_read_handle_lit(&s_read),
        .bone_tip = skeleton_work_bone_tip(&(SkeletonWorkCfg){.state = &s_state, .own_bone = &s_bone}),
        .positions = positions,
        .position_count = position_count,
        .tool_last = s_tools.tool_last,
        // Edit Path shows only in setup mode, with a path, a `boundingbox` or a clip as the selection
        .path_editing =
            (s_shape.path_editing && (s_shape.shape != 0u) && (editor->mode == R2D_SKELETON_EDITOR_SETUP)) ? 1u : 0u,
        .path_tool = s_shape.path_tool,
        .properties = skeleton_call_properties(&(SkeletonCallCfg){.state = &s_state}),
        .new_offered = skeleton_read_new_offered(&s_read) ? 1u : 0u,
        .parent_offered = skeleton_read_parent_shown(&s_read) ? 1u : 0u,
        .attachment_parents = skeleton_read_attachment_parents(&s_read) ? 1u : 0u,
        .mesh_offered = skeleton_read_mesh_offered(&s_read),
        .mesh_wireframe = (skeleton_read_mesh_offered(&s_read) != R2D_SKELETON_MESH_NONE)
                              ? s_tree.tree[s_picked.attachment_row].wireframe
                              : 0u,
        .mesh_inherits = (skeleton_read_mesh_offered(&s_read) == R2D_SKELETON_MESH_LINKED)
                             ? s_tree.tree[s_picked.attachment_row].inherits
                             : 0u,
        .picked_row = skeleton_read_picked_row(&s_read),
        .rows_taken = skeleton_read_rows_taken(&s_read) ? 1u : 0u,
        .animation_layered = skeleton_call_animation_layered(&(SkeletonCallCfg){.state = &s_state}),
        .exports = skeleton_call_exports(&(SkeletonCallCfg){.state = &s_state}),
        .folder_offered = skeleton_call_folder_offered(&(SkeletonCallCfg){.state = &s_state}) ? 1u : 0u,
        .skin_adding = s_picked.skin_adding ? 1u : 0u,
        .duplicate_open = s_picked.duplicate_open,
        .duplicate_offers = skeleton_read_duplicate_offers(&s_read),
        .duplicate_options = s_picked.duplicate_options,
        .duplicate_skin = s_picked.skin_picked,
        .resize_name = skeleton_read_resize_shown(&s_read),
        .framed = s_viewport.framed,
        .pixels = s_tools.pixels,
        .options = skeleton_read_options(&s_read),
        .bone_hovered = skeleton_editor_bone_hovered(),
        .pasting = skeleton_read_transforms_asking(&s_read),
        .pointed = skeleton_read_bone_pointing(&s_read),
        .choosing = skeleton_read_choosing(&s_read),
        .choosing_kind = skeleton_read_choose_kind(&s_read),
        .choosing_path = skeleton_read_constraint_path(&s_read),
        .constraint_kinds = skeleton_edit_choose_offered(&(SkeletonEditCfg){.state = &s_state, .own_picks = &s_picks}),
        .parenting = skeleton_read_image_parenting(&s_read)
                         ? R2D_SKELETON_PARENTING_IMAGE
                         : (skeleton_read_parenting(&s_read) ? R2D_SKELETON_PARENTING_ATTACHMENT
                            : skeleton_read_slot_parenting(&s_read)
                                ? R2D_SKELETON_PARENTING_SLOT
                                : (skeleton_read_bone_parenting(&s_read) ? R2D_SKELETON_PARENTING_BONE : 0u)),
        .bone_parents = skeleton_read_bone_parents(&s_read) ? 1u : 0u};
    args->shown_out->tag_count = skeleton_work_tags_read(
        &(SkeletonWorkCfg){.state = &s_state, .own_options_tags = s_options_tags, .tags_out = &args->shown_out->tags});
    skeleton_work_bone_keys_shown(
        &(SkeletonWorkCfg){.state = &s_state, .own_bone_length = s_bone_length, .shown_out = &args->shown_out->bone});
    skeleton_act_slot_shown(&(SkeletonActCfg){.state = &s_state,
                                              .own_physics = &s_physics,
                                              .own_slot = &s_slot,
                                              .shown_out_slot_shown = &args->shown_out->slot});
    args->shown_out->tint = skeleton_step_tint_shown(&(SkeletonStepCfg){.state = &s_state,
                                                                        .own_physics = &s_physics,
                                                                        .own_picks = &s_picks,
                                                                        .own_slot = &s_slot,
                                                                        .own_tint = &s_tint,
                                                                        .own_tree = &s_tree});
    skeleton_call_event_shown(
        &(SkeletonCallCfg){.state = &s_state, .own_event = &s_event, .shown_out_out = &args->shown_out->event});
    skeleton_call_constraint_shown(&(SkeletonCallCfg){.state = &s_state,
                                                      .own_constraint = &s_constraint,
                                                      .own_physics = &s_physics,
                                                      .own_sequence = &s_sequence,
                                                      .shown_out = &args->shown_out->constraint});
    skeleton_act_picker_shown(&(SkeletonActCfg){.state = &s_state,
                                                .own_color = &s_color,
                                                .own_color_text = s_color_text,
                                                .bone = &args->shown_out->bone,
                                                .slot_read = &args->shown_out->slot,
                                                .shown_out_out = &args->shown_out->picker});
    skeleton_act_split_shown(&(SkeletonActCfg){.state = &s_state,
                                               .own_split = &s_split,
                                               .own_split_text = s_split_text,
                                               .shown_out_split_shown = &args->shown_out->split});
    skeleton_act_tree_edit_shown(
        &(SkeletonActCfg){.state = &s_state, .shown_out_tree_edit_shown = &args->shown_out->tree_edit});
    args->shown_out->bone_look_count =
        skeleton_read_bone_looks(&(SkeletonReadCfg){.state = &s_state, .looks_out = &args->shown_out->bone_looks});
    skeleton_act_preview_shown(&(SkeletonActCfg){.state = &s_state, .shown_preview_shown = &args->shown_out->preview});
    args->shown_out->vertex_deforms = skeleton_read_deform_marks(&s_read);
    skeleton_edit_paths_new_shown(&(SkeletonEditCfg){.state = &s_state, .shown_out_out = args->shown_out});
    skeleton_step_mesh_shown(&(SkeletonStepCfg){.state = &s_state,
                                                .own_mesh_borders = s_mesh_borders,
                                                .own_mesh_line = s_mesh_line,
                                                .own_mesh_edit = &s_skeleton_mesh,
                                                .shown_out = &args->shown_out->mesh});
    skeleton_edit_wires_shown(&(SkeletonEditCfg){.state = &s_state, .shown_out_out = args->shown_out});
    skeleton_read_sheet_viewed(&(SkeletonReadCfg){
        .state = &s_state, .from_out = &args->shown_out->sheet_from, .across_out = &args->shown_out->sheet_across});
    skeleton_read_values_shown(&(SkeletonReadCfg){.state = &s_state, .texts = args->shown_out->values});
    skeleton_work_cursor_hold(&(SkeletonWorkCfg){
        .state = &s_state, .own_cursor_held = &s_cursor_held, .own_cursor_line = &s_cursor_line, .held_i32 = 0});
}

void r2d_skeleton_editor_picked(const R2dSkeletonEditorCfg *args)
{
    skeleton_step_picked_called(&(SkeletonStepCfg){.state = &s_state,
                                                   .own_ghosts = &s_ghosts,
                                                   .own_mesh_made = &s_mesh_made,
                                                   .own_mesh_text = &s_mesh_text,
                                                   .own_panes = &s_panes,
                                                   .own_physics = &s_physics,
                                                   .own_picks = &s_picks,
                                                   .own_shape = &s_shape,
                                                   .own_tools = &s_tools,
                                                   .own_transforms_order = &s_transforms_order,
                                                   .own_tree = &s_tree,
                                                   .own_weights = &s_weights,
                                                   .own_weights_lines = s_weights_lines,
                                                   .own_weights_locks = s_weights_locks,
                                                   .own_weights_names = s_weights_names,
                                                   .own_weights_others = &s_weights_others,
                                                   .own_weights_set = &s_weights_set,
                                                   .own_weights_set_made = &s_weights_set_made,
                                                   .own_weights_table = &s_weights_table,
                                                   .own_weights_tool = &s_weights_tool,
                                                   .own_wires = &s_wires,
                                                   .args = args});
}

unsigned long long r2d_skeleton_editor_press(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    // with the selection of bones off, a press finds none
    const int takes = s_viewport.framed &&
                      skeleton_read_option_on(&(SkeletonReadCfg){
                          .state = &s_state, .kind = R2D_SKELETON_OPTION_BONES, .column = R2D_SKELETON_OPTION_SELECT});
    const unsigned int bone = EMBED_CALL(r2d_skeleton_reach.bone, R2dSkeletonReachCfg, .bones_read = s_viewport.bones,
                                         .count = takes ? editor->head.bones : 0u, .viewed_read = s_tree.bones_viewed,
                                         .facts_read = s_bone_keys, .facts = s_bone_keys_count, .x = args->x,
                                         .y = args->y, .grip = args->grip);
    return (bone != REDDO2D_NONE) ? editor->head.bone_lines[bone] : 0ULL;
}

int r2d_skeleton_editor_row(const WindowImageRowCfg *args)
{
    return skeleton_edit_row_called(&(SkeletonEditCfg){.state = &s_state, .args_read = args});
}

// Adjust of Spine in a drag of a bone in animate mode. While Adjust is on, a drag with
// Rotate, Translate or Scale changes selected keys. They are those of the timeline of its tool on each bone of the
// drag. Each key takes the change of the drag, and so the keys keep their distances (dopesheet_key.c).
//
// The first move takes the body of the active animation and keeps its keys. Each move starts from the kept keys
// again, and writes the body as one step of undo. A drag with no selected key on that timeline is a change that no key
// holds, as with Adjust off

// `New Bounding Box`, `New Clipping`, `New Path` and `New Point` of Spine. They show in
// the Inspector in setup mode while a bone or a `slot` is the pick. The new attachment goes into the text as one step
// of undo (edit_attachment.c). The edit of an outline then turns on with the New tool, and each press in the viewport
// puts a vertex

unsigned int r2d_skeleton_paths_made(const R2dSkeletonEditorCfg *args)
{
    if (!skeleton_read_new_offered(&s_read))
    {
        return 0u;
    }
    const int slotted = s_picked.slot_picked != REDDO2D_NONE;
    R2dSkeletonChangeAttachment read = {
        .type = args->at, .slot = s_picked.slot_picked, .bone = slotted ? REDDO2D_NONE : s_picked.link_place};
    skeleton_text_used(&(SkeletonTextCfg){.key = args->key, .use = r2d_skeleton_change.attachment, .context = &read, .run = &read.run});
    const unsigned int line =
        skeleton_read_run_put(&(SkeletonReadCfg){.state = &s_state, .key = args->key, .run = &read.run});
    if (line == 0u)
    {
        return 0u;
    }
    // the new attachment is the selection, and its row takes the light from the row of the pick
    s_picked.slot_picked = REDDO2D_NONE;
    s_picked.slot_row = REDDO2D_NONE;
    skeleton_act_vertices_shaped_called(
        &(SkeletonActCfg){.state = &s_state,
                          .own_ghosts = &s_ghosts,
                          .own_physics = &s_physics,
                          .own_shape = &s_shape,
                          .own_wires = &s_wires,
                          .args = &(R2dSkeletonEditorCfg){.key = args->key, .line = line}});
    if (s_shape.shape != 0u)
    {
        s_shape.path_editing = 0;
        r2d_skeleton_paths_turned(&(R2dSkeletonEditorCfg){.key = args->key});
        skeleton_act_paths_picked_called(
            &(SkeletonActCfg){.state = &s_state,
                              .own_new = &s_new,
                              .own_physics = &s_physics,
                              .own_shape = &s_shape,
                              .args = &(R2dSkeletonEditorCfg){.key = args->key, .at = R2D_SKELETON_PATH_NEW}});
    }
    return line;
}

unsigned int r2d_skeleton_mesh_linked(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_mesh_linked_called(&(SkeletonStepCfg){.state = &s_state,
                                                               .own_ghosts = &s_ghosts,
                                                               .own_physics = &s_physics,
                                                               .own_shape = &s_shape,
                                                               .own_wires = &s_wires,
                                                               .args = args});
}

// The Create tool and the bone length tool of Spine in the viewport, both in setup mode alone.
// A press with Create makes a bone under the selected bone, and the drag from there gives the bone its turn and its
// length. With Alt they put the selected bone there again, and its child bones and its attachments
// keep their place in the world (skeleton_editor.c).
//
// With selected attachments beside the parent, the press also takes their slots to the new bone, which has the name of
// the first `slot`. The attachments keep their place in the world as they do with Alt.
//
//
// With Rotate, Translate or Scale, a press on the tip of a selected bone holds the tip. The drag changes the length of
// each selected bone, and with Alt each child bone goes with the tip of its parent.
//
// Each move reads the text of the view and works from the values of the press. Thus no round of a move goes into the
// next one. The writes of one press and its drag undo as one step

unsigned long long r2d_skeleton_bone_created(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_bone_created_called(&(SkeletonStepCfg){.state = &s_state,
                                                                .own_bone = &s_bone,
                                                                .own_bone_set = &s_bone_set,
                                                                .own_changes = &s_changes,
                                                                .own_compensate = &s_compensate,
                                                                .own_compensate_made = &s_compensate_made,
                                                                .own_constraint = &s_constraint,
                                                                .own_deform = &s_deform,
                                                                .own_drawn = &s_drawn,
                                                                .own_event = &s_event,
                                                                .own_highlight = &s_highlight,
                                                                .own_inherit = &s_inherit,
                                                                .own_key_picks = &s_key_picks,
                                                                .own_keys_take = &s_keys_take,
                                                                .own_mesh_text = &s_mesh_text,
                                                                .own_physics = &s_physics,
                                                                .own_picks = &s_picks,
                                                                .own_picture = &s_picture,
                                                                .own_picture_pixels = s_picture_pixels,
                                                                .own_sequence = &s_sequence,
                                                                .own_sheet_drag = &s_sheet_drag,
                                                                .own_slot = &s_slot,
                                                                .own_viewport = &s_viewport,
                                                                .own_visible = &s_visible,
                                                                .args = args});
}

int r2d_skeleton_bone_tipped(const R2dSkeletonEditorCfg *args)
{
    return skeleton_edit_bone_tipped_called(
        &(SkeletonEditCfg){.state = &s_state, .own_bone = &s_bone, .own_picks = &s_picks, .args = args});
}

void r2d_skeleton_bone_pointed(const R2dSkeletonEditorCfg *args)
{
    s_bone.pointer = (R2dSkeletonEditorCfg){.x = args->x, .y = args->y, .grip = args->grip, .at = args->at};
}

// Icon and Color of the selected bones, the colors of the picked `slot`, and the panes
// that change them. The picker of a color has a square of the saturation and the value, and a bar of the hue. The color
// of a `slot` has a bar of the alpha too. A field under them has the hex digits. A drag in the picker is one step of
// undo.
//
// The picker keeps its own hue, saturation and value. A gray has no hue, and thus the bar keeps its hue there. A color
// of the bone that the three numbers do not give puts new numbers

void r2d_skeleton_bone_color_opened(const R2dSkeletonEditorCfg *args)
{
    // a second press on the button of the open pane closes it
    s_color.pane = (args->at == s_color.pane) ? R2D_SKELETON_BONE_PANE_NONE : args->at;
}

int r2d_skeleton_bone_color_iconed(const R2dSkeletonEditorCfg *args)
{
    s_color.pane = R2D_SKELETON_BONE_PANE_NONE;
    return skeleton_step_bone_key_put(&(SkeletonStepCfg){.state = &s_state,
                                                         .own_picks = &s_picks,
                                                         .key_word = "icon",
                                                         .word = (args->name[0] != '\0') ? args->name : NULL,
                                                         .drag = VIEW_DRAG_NONE});
}

void r2d_skeleton_bone_color_pressed(const R2dSkeletonEditorCfg *args)
{
    s_color.held = args->at;
    s_color.written = 0;
}

int r2d_skeleton_bone_color_held(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    return s_color.held != REDDO2D_NONE;
}

int r2d_skeleton_bone_color_dragged(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_bone_color_dragged_called(&(SkeletonStepCfg){.state = &s_state,
                                                                      .own_changes = &s_changes,
                                                                      .own_color = &s_color,
                                                                      .own_constraint = &s_constraint,
                                                                      .own_deform = &s_deform,
                                                                      .own_drawn = &s_drawn,
                                                                      .own_event = &s_event,
                                                                      .own_ghosts = &s_ghosts,
                                                                      .own_inherit = &s_inherit,
                                                                      .own_key_picks = &s_key_picks,
                                                                      .own_keys_take = &s_keys_take,
                                                                      .own_physics = &s_physics,
                                                                      .own_picks = &s_picks,
                                                                      .own_picture = &s_picture,
                                                                      .own_sequence = &s_sequence,
                                                                      .own_shape = &s_shape,
                                                                      .own_sheet_drag = &s_sheet_drag,
                                                                      .own_slot = &s_slot,
                                                                      .own_tint_words = s_tint_words,
                                                                      .own_tree = &s_tree,
                                                                      .own_viewport = &s_viewport,
                                                                      .own_visible = &s_visible,
                                                                      .own_wires = &s_wires,
                                                                      .args = args});
}

// The properties of the selected bones, as Spine gives them: Inherit, Length, Name and
// Select. The panel shows those of the bone of the cursor, or of the first selected bone. A change goes to each
// selected bone, as one step of undo. A property at its default has no key in the text.
//
// The three checks of Inherit are Rotation, Scale and Reflection. The bones of an IK constraint need the rotation and
// the scale of their parents, and thus Inherit takes no press for them.
//
// With Name on, the viewport always shows the name of the bone. With Select off, a press or a box in the viewport
// passes over the bone, and the tree still selects it. Length is a value of the setup pose, and so animate mode locks
// it. Inherit takes keys there (skeleton_editor.c)

int r2d_skeleton_bone_keys_turned(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_bone_keys_turned_called(&(SkeletonStepCfg){.state = &s_state,
                                                                    .own_bone_length = s_bone_length,
                                                                    .own_changes = &s_changes,
                                                                    .own_constraint = &s_constraint,
                                                                    .own_deform = &s_deform,
                                                                    .own_drawn = &s_drawn,
                                                                    .own_event = &s_event,
                                                                    .own_inherit = &s_inherit,
                                                                    .own_key_picks = &s_key_picks,
                                                                    .own_keys_take = &s_keys_take,
                                                                    .own_physics = &s_physics,
                                                                    .own_picks = &s_picks,
                                                                    .own_picture = &s_picture,
                                                                    .own_sequence = &s_sequence,
                                                                    .own_sheet_drag = &s_sheet_drag,
                                                                    .own_slot = &s_slot,
                                                                    .own_viewport = &s_viewport,
                                                                    .own_visible = &s_visible,
                                                                    .args = args});
}

int r2d_skeleton_bone_keys_keyed(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_bone_keys_keyed_called(&(SkeletonStepCfg){.state = &s_state,
                                                                   .own_changes = &s_changes,
                                                                   .own_constraint = &s_constraint,
                                                                   .own_deform = &s_deform,
                                                                   .own_drawn = &s_drawn,
                                                                   .own_event = &s_event,
                                                                   .own_inherit = &s_inherit,
                                                                   .own_key_picks = &s_key_picks,
                                                                   .own_keys_take = &s_keys_take,
                                                                   .own_physics = &s_physics,
                                                                   .own_picks = &s_picks,
                                                                   .own_picture = &s_picture,
                                                                   .own_sequence = &s_sequence,
                                                                   .own_sheet_drag = &s_sheet_drag,
                                                                   .own_slot = &s_slot,
                                                                   .own_viewport = &s_viewport,
                                                                   .own_visible = &s_visible,
                                                                   .args = args});
}

static int skeleton_editor_bone_length_stepped(float steps)
{
    return skeleton_act_bone_length_stepped(&(SkeletonActCfg){
        .state = &s_state, .own_bone_lengths = s_bone_lengths, .own_picks = &s_picks, .steps = steps});
}

_Static_assert((REDDO2D_EDIT_ROTATION == (1u << R2D_SKELETON_BONE_ROTATION)) &&
                   (REDDO2D_EDIT_SCALE == (1u << R2D_SKELETON_BONE_SCALE)) &&
                   (REDDO2D_EDIT_REFLECTION == (1u << R2D_SKELETON_BONE_REFLECTION)),
               "skeleton_editor.c: the bits of Inherit are the bits of its properties");

// Set Parent and New Bone of Spine for the selected bones, in setup mode alone. Set
// Parent takes the next press on a bone, in the tree or in the viewport. A drag of a bone onto another in the tree does
// the same (skeletonview_parent.c).
//
// Each selected bone goes under the new parent and keeps its place in the world (edit_bone_parent.c). A bone under
// another selected bone goes with that one. The moves undo as one step, and the bones stay the selection.
//
// New Bone puts a bone at the tip of the bone on show. The new bone is then the selection

unsigned int r2d_skeleton_parent_bone_put(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_parent_bone_put_called(&(SkeletonStepCfg){.state = &s_state,
                                                                   .own_parent_count = &s_parent_count,
                                                                   .own_parent_names = s_parent_names,
                                                                   .own_physics = &s_physics,
                                                                   .own_picked = &s_picked,
                                                                   .own_picks = &s_picks,
                                                                   .args = args});
}

// Set Parent of Spine for the selected slots, in setup mode alone. Each `slot` goes to the new bone, and its
// attachments keep their places in the world. The two writes undo as one step, and the slots stay the selection

unsigned int r2d_skeleton_parent_slots_put(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_parent_slots_put_called(&(SkeletonStepCfg){.state = &s_state,
                                                                    .own_bone_set = &s_bone_set,
                                                                    .own_constraint_picks = &s_constraint_picks,
                                                                    .own_physics = &s_physics,
                                                                    .own_picked = &s_picked,
                                                                    .own_picks = &s_picks,
                                                                    .own_slot_vertices = &s_slot_vertices,
                                                                    .own_tree = &s_tree,
                                                                    .args = args});
}

unsigned int r2d_skeleton_parent_grown(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_parent_grown_called(&(SkeletonStepCfg){.state = &s_state,
                                                                .own_physics = &s_physics,
                                                                .own_picks = &s_picks,
                                                                .own_shape = &s_shape,
                                                                .own_tree = &s_tree,
                                                                .args = args});
}

// Split of Spine for the selected bones, in setup mode alone. Its pane takes the number
// of bones, Nested and Fibonacci, and they stay for the next split. OK splits each selected bone with a length, as one
// step of undo (edit_bone_split.c). The bones stay the selection.
//
// The slider and the field stop at the most bones that fit. The new bones of a root always nest, and thus Nested stays
// on for one. A change of the selection closes the pane

// the most bones that fit, into the pane
static void split_most_found(const Reddo2dSkeleton *skeleton, void *context)
{
    (void)context;
    s_split.most =
        EMBED_CALL(reddo2d_edit_bone.splits, Reddo2dEditCfg, .skeleton_read = skeleton, .vertex_picks = s_split.picks,
                   .options = skeleton_read_split_options(&s_read), .owner = g_skeleton_owner);
}

static void split_most_read(void)
{
    BoneSplitRead read = {.use = split_most_found};
    s_split.most = 0u;
    skeleton_text_used(&(SkeletonTextCfg){.key = s_skeleton_editor.key, .use = read.use, .context = &read, .run = &read.run});
}

// the run of the split in `skeleton`
static void split_made(const Reddo2dSkeleton *skeleton, void *context)
{
    BoneSplitRead *const read = (BoneSplitRead *)context;
    // a text that changed since the last read of the tree splits nothing
    if (skeleton->count.bones != skeleton_read_bone_count(&s_read))
    {
        return;
    }
    Reddo2dPose *const pose =
        skeleton_work_pose_made(&(SkeletonWorkCfg){.state = &s_state, .own_physics = &s_physics, .skeleton = skeleton});
    if (pose != NULL)
    {
        EMBED_CALL(r2d_skeleton_bone_change.split, R2dSkeletonBoneChangeCfg, .skeleton_read = skeleton,
                   .run = &read->run, .pose = pose, .bone = skeleton_read_bone_lead(&s_read),
                   .count = skeleton_read_split_count(&s_read), .options = skeleton_read_split_options(&s_read),
                   .picks_read = s_split.picks, .picks_out = read->picks);
        g_platform_guard->buf_release(pose, g_skeleton_owner);
    }
}

void r2d_skeleton_split_opened(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    unsigned long long picks[REDDO2D_POSE_BONE_WORDS] = {0ULL};
    s_split.open = skeleton_read_split_offered(&(SkeletonReadCfg){.state = &s_state, .picks_out = picks});
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_split.picks, .src = picks, .bytes = sizeof(picks));
    if (s_split.open)
    {
        split_most_read();
    }
}

void r2d_skeleton_split_closed(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    s_split.open = 0;
    s_split.held = 0;
}

void r2d_skeleton_split_turned(const R2dSkeletonEditorCfg *args)
{
    if (skeleton_work_split_kept(&(SkeletonWorkCfg){.state = &s_state, .own_split = &s_split}))
    {
        s_split.options ^= args->at & (REDDO2D_SPLIT_NESTED | REDDO2D_SPLIT_FIBONACCI);
        // the chain of a nested bone is longer, and thus fewer of them can fit
        split_most_read();
    }
}

int r2d_skeleton_split_held(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    return s_split.held && skeleton_work_split_kept(&(SkeletonWorkCfg){.state = &s_state, .own_split = &s_split});
}

void r2d_skeleton_split_slid(const R2dSkeletonEditorCfg *args)
{
    if (skeleton_work_split_kept(&(SkeletonWorkCfg){.state = &s_state, .own_split = &s_split}) &&
        (s_split.most >= R2D_SKELETON_SPLIT_LEAST))
    {
        s_split.held = 1;
        s_split.count =
            EMBED_CALL(r2d_skeleton_split_number.at, R2dSkeletonSplitCfg, .pane = &s_split, .share = args->place);
    }
}

unsigned int r2d_skeleton_split_put(const R2dSkeletonEditorCfg *args)
{
    if (!skeleton_work_split_kept(&(SkeletonWorkCfg){.state = &s_state, .own_split = &s_split}))
    {
        return 0u;
    }
    BoneSplitRead read = {.use = split_made};
    skeleton_text_used(&(SkeletonTextCfg){.key = args->key, .use = read.use, .context = &read, .run = &read.run});
    const unsigned int line =
        skeleton_read_run_put(&(SkeletonReadCfg){.state = &s_state, .key = args->key, .run = &read.run});
    s_split.open = 0;
    if (line != 0u)
    {
        skeleton_step_bone_row_picked(&(SkeletonStepCfg){.state = &s_state, .key = args->key, .line = line});
        skeleton_act_picks_put(
            &(SkeletonActCfg){.state = &s_state, .own_picks = &s_picks, .picks = read.picks, .line_u64 = line});
    }
    return line;
}

// A change of the selected bones and attachments together, as in Spine (skeleton_picked_drag.c). A press of a tool
// keeps each of them as it is then. Each move gives them the change of the one under the pointer.
//
// Compensation takes the change first where it is on, or where an attachment is in it. Else setup mode writes the
// statements of the bones as one run of the text, and animate mode keeps the change of each

// The box selection of the Dopesheet, as Spine keeps it. A drag and a quick release leave no
// box. A pause before the release keeps the box round the keys that it holds. It goes from the frame of the first key
// to the frame of the last, over its rows. Ctrl keeps the boxes before it, and a box without Ctrl takes their place.
//
// A drag of an edge of a kept box scales the selected keys in time from its other edge. They move by whole frames
// unless Shift frees them. Each kept box then scales with the keys. A press on a key outside the selection,
// Ctrl+A, a delete and a move of the keys end the kept boxes

int r2d_skeleton_sheet_edged(const R2dSkeletonEditorCfg *args)
{
    return skeleton_call_sheet_edged_called(&(SkeletonCallCfg){
        .state = &s_state, .own_box_edge = &s_box_edge, .own_keys_take = &s_keys_take, .args_read = args});
}

// The buttons of the Graph that write the keys, as Spine gives them. A curve button gives
// each selected key its curve, and a preset button shapes the handles of each selected key. Each is one step of undo.
//
// Store keeps the body of the active animation and each curve of it. The Graph draws each kept curve behind the same
// curve on show. A second Store lets the store go. Swap puts the kept body in place of the body in the text, as one
// step of undo. The store then keeps the body that Swap replaced, with its curves.
//
// One sort puts the kept curves in the order of the name of their record, their timeline and their curve. Each read
// of the Graph finds the kept curve of each of its curves by a binary search

int r2d_skeleton_graph_curved(const R2dSkeletonEditorCfg *args)
{
    skeleton_edit_curve_released(
        &(SkeletonEditCfg){.state = &s_state, .own_curve_drag = &s_curve_drag, .own_graph = &s_graph});
    return skeleton_call_keys_taken(&(SkeletonCallCfg){.state = &s_state, .own_keys_take = &s_keys_take}) &&
           EMBED_CALL(r2d_skeleton_take.curved, R2dSkeletonTakeCfg,
                      .take =
                          skeleton_work_keys_take(&(SkeletonWorkCfg){.state = &s_state, .own_keys_take = &s_keys_take}),
                      .curve = args->curve) &&
           skeleton_step_keys_written(&(SkeletonStepCfg){.state = &s_state,
                                                         .own_key_picks = &s_key_picks,
                                                         .own_keys_take = &s_keys_take,
                                                         .write = REDDO2D_DOPESHEET_MOVED,
                                                         .shift = 0.0,
                                                         .drag = VIEW_DRAG_NONE});
}

int r2d_skeleton_graph_shaped(const R2dSkeletonEditorCfg *args)
{
    skeleton_edit_curve_released(
        &(SkeletonEditCfg){.state = &s_state, .own_curve_drag = &s_curve_drag, .own_graph = &s_graph});
    return skeleton_call_keys_taken(&(SkeletonCallCfg){.state = &s_state, .own_keys_take = &s_keys_take}) &&
           EMBED_CALL(r2d_skeleton_take.shaped, R2dSkeletonTakeCfg,
                      .take =
                          skeleton_work_keys_take(&(SkeletonWorkCfg){.state = &s_state, .own_keys_take = &s_keys_take}),
                      .preset = args->preset, .owner = g_skeleton_owner) &&
           skeleton_step_keys_written(&(SkeletonStepCfg){.state = &s_state,
                                                         .own_key_picks = &s_key_picks,
                                                         .own_keys_take = &s_keys_take,
                                                         .write = REDDO2D_DOPESHEET_MOVED,
                                                         .shift = 0.0,
                                                         .drag = VIEW_DRAG_NONE});
}

// Each curve of the active animation of `skeleton` traced into the curves at `context`, and their rows sorted
static void store_used(const Reddo2dSkeleton *skeleton, void *context)
{
    R2dSkeletonGraphCurves *const curves = (R2dSkeletonGraphCurves *)context;
    const unsigned int animation =
        skeleton_read_animation_found(&(SkeletonReadCfg){.state = &s_state, .skeleton = skeleton});
    unsigned int rows = 0u;
    if (animation != REDDO2D_NONE)
    {
        rows = EMBED_CALL(r2d_skeleton_curves.traced, R2dSkeletonCurvesCfg, .skeleton_read = skeleton,
                          .animation = animation,
                          .filter = skeleton_read_filter_read(
                              &(SkeletonReadCfg){.state = &s_state, .foot = R2D_SKELETON_EDITOR_GRAPH}),
                          .key_kept = skeleton_editor_active_kept, .sheet_rows = R2D_SKELETON_EDITOR_SHEET_ROWS,
                          .sheet_keys = R2D_SKELETON_EDITOR_SHEET_KEYS, .rows_out = curves->rows,
                          .keys_out = curves->keys, .points_out = curves->points, .owner = g_skeleton_owner)
                   .rows;
    }
    EMBED_CALL(r2d_skeleton_graph_store.sorted, R2dSkeletonGraphStoreCfg, .curves = curves, .rows_count = rows,
               .owner = g_skeleton_owner);
}

// each curve of the active animation of the text of the view traced into `curves`
static void store_curves_traced(R2dSkeletonGraphCurves *curves)
{
    skeleton_text_used(&(SkeletonTextCfg){.key = s_skeleton_editor.key, .use = store_used, .context = curves});
}

int r2d_skeleton_graph_stored(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    GraphStore *const store = &s_graph_store;
    skeleton_edit_curve_released(
        &(SkeletonEditCfg){.state = &s_state, .own_curve_drag = &s_curve_drag, .own_graph = &s_graph});
    if (store->held)
    {
        store->held = 0;
        skeleton_edit_store_matched(&(SkeletonEditCfg){.state = &s_state, .own_graph = &s_graph});
        return 1;
    }
    if (!skeleton_call_keys_whole_taken(&(SkeletonCallCfg){.state = &s_state, .own_keys_take = &s_keys_take}))
    {
        return 0;
    }
    const R2dSkeletonTake *const take =
        skeleton_work_keys_take(&(SkeletonWorkCfg){.state = &s_state, .own_keys_take = &s_keys_take});
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = store->text, .src = take->text, .bytes = take->length);
    store->length = take->length;
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = store->animation, .src = s_play.span.name,
               .cap = REDDO2D_CHAIN_BYTES);
    store_curves_traced(&store->curves);
    store->held = 1;
    skeleton_edit_store_matched(&(SkeletonEditCfg){.state = &s_state, .own_graph = &s_graph});
    return 1;
}

int r2d_skeleton_graph_swapped(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    const SkeletonEditor *const editor = &s_skeleton_editor;
    GraphStore *const store = &s_graph_store;
    skeleton_edit_curve_released(
        &(SkeletonEditCfg){.state = &s_state, .own_curve_drag = &s_curve_drag, .own_graph = &s_graph});
    const int same = store->held && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = store->animation,
                                               .other = s_play.span.name, .cap = REDDO2D_CHAIN_BYTES);
    if (!same || !skeleton_call_keys_whole_taken(&(SkeletonCallCfg){.state = &s_state, .own_keys_take = &s_keys_take}))
    {
        return 0;
    }
    const R2dSkeletonTake *const take =
        skeleton_work_keys_take(&(SkeletonWorkCfg){.state = &s_state, .own_keys_take = &s_keys_take});
    // The curves of the body in the text go into a temporary cell before the write. The store takes them, and the
    // body, only where the view takes the write
    R2dSkeletonGraphCurves *const curves =
        g_platform_guard->temporary_buf_alloc(sizeof(R2dSkeletonGraphCurves), g_skeleton_owner);
    char *const kept = g_platform_guard->temporary_buf_alloc((size_t)take->length + 1u, g_skeleton_owner);
    int taken = (curves != NULL) && (kept != NULL);
    if (taken)
    {
        store_curves_traced(curves);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = kept, .src = take->text, .bytes = take->length);
        const unsigned long long first = (unsigned long long)take->body.line - 1ULL;
        const ViewInput replaced = {.type = VIEW_REPLACE,
                                    .text = store->text,
                                    .length = store->length,
                                    .from = {first, 0ULL},
                                    .to = {first + take->lines, 0ULL},
                                    .drag = VIEW_DRAG_NONE};
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
        const unsigned int length = take->length;
        taken = EMBED_CALL(view_input_table.input, ViewInputCfg, .key = editor->key, .input = &replaced,
                           .err_msg = &err_msg) != 0;
        if (taken)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = store->text, .src = kept, .bytes = length);
            store->length = length;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &store->curves, .src = curves,
                       .bytes = sizeof(R2dSkeletonGraphCurves));
        }
    }
    void *const cells[2] = {kept, curves};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        if (cells[at] != NULL)
        {
            g_platform_guard->buf_release(cells[at], g_skeleton_owner);
        }
    }
    if (!taken)
    {
        return 0;
    }
    s_key_picks.selections = 0u;
    skeleton_editor_sheet_read();
    return 1;
}

// The zoom and the place of the viewport, and whether its rulers show. Another skeleton
// begins with its whole frame in the viewport, and the rulers stay as they are. The text keeps no trace of them.
//
// The camera keeps the place at the middle of the viewport. Thus a new size of the viewport shows more or less of the
// frame on each side alike. The view turns the pointer into a zoom and a place (ui/r2d/view/skeletonview_camera.c)

// the milliseconds that the rectangle of the viewport shows in the Outline pane
#define OUTLINE_SHINES_MS 1000ULL

void r2d_skeleton_outline_shone(const R2dSkeletonEditorCfg *args)
{
    s_outline.end_ms = args->now_ms + OUTLINE_SHINES_MS;
}

void r2d_skeleton_outline_ghosted(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    s_outline.ghosts = !s_outline.ghosts;
}

void r2d_skeleton_camera_placed(const R2dSkeletonEditorCfg *args)
{
    skeleton_call_camera_placed_called(&(SkeletonCallCfg){.state = &s_state,
                                                          .own_camera = &s_camera,
                                                          .own_glide = &s_glide,
                                                          .own_outline = &s_outline,
                                                          .args_read = args});
}

void r2d_skeleton_camera_released(const R2dSkeletonEditorCfg *args)
{
    if ((args->now_ms == 0ULL) ||
        !skeleton_read_setting_on(&(SkeletonReadCfg){.state = &s_state, .at = R2D_SKELETON_SETTING_MOMENTUM}))
    {
        EMBED_CALL(r2d_skeleton_glide.ended, R2dSkeletonGlideCfg, .glide = &s_glide);
        return;
    }
    (void)EMBED_CALL(r2d_skeleton_glide.begun, R2dSkeletonGlideCfg, .glide = &s_glide, .now_ms = args->now_ms);
}

void r2d_skeleton_camera_ruled(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    s_camera.rulers = !s_camera.rulers;
}

// The drag of the Pose tool of Spine on a chain of bones. A press on a bone begins the chain.
// The chain is each selected bone above the bone, from the root down, then the bone. With no selected bone above it,
// the chain is the bone alone, and it turns to point at the pointer.
//
// Each move turns the chain until the tip of its last bone reaches the pointer (edit_chain.c). In setup mode the
// statement of each bone takes its new turn, and the writes of one drag undo as one step. In animate mode the turns are
// changes that no key holds, and Auto Key keys them in one write (skeleton_editor.c)

// New of a constraint, and the pencils of its properties, as Spine has them. All of them
// belong to setup mode. New takes the selected bones and begins the choose target mode. The next press on a bone, in
// the tree or in the viewport, is the target. A path constraint takes a `slot` or a path. A physics constraint has no
// target, and New puts it at once.
//
// A press in empty space makes a new bone there, and that bone is the target. For an ik, a press on a constrained bone
// makes the target at the tip of that bone, so that the bones stay in place. The new bone goes under the root, and it
// undoes with the constraint as one step.
//
// The pencil of the target takes a press in the same way. The pencil of the bones of a transform or of a path takes
// each press. A bone goes to the end of the list, or out of it. Space and Escape end the mode. The pencils of an ik
// take one bone each, and the button next to Child takes the child out

unsigned int r2d_skeleton_choose_begun(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_choose_begun_called(&(SkeletonStepCfg){
        .state = &s_state, .own_choose = &s_choose, .own_physics = &s_physics, .own_picks = &s_picks, .args = args});
}

unsigned int r2d_skeleton_choose_turned(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_choose_turned_called(
        &(SkeletonStepCfg){.state = &s_state, .own_choose = &s_choose, .own_physics = &s_physics, .args = args});
}

unsigned int r2d_skeleton_choose_put(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_choose_put_called(
        &(SkeletonStepCfg){.state = &s_state, .own_choose = &s_choose, .own_physics = &s_physics, .args = args});
}

void r2d_skeleton_choose_ended(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    skeleton_work_choose_ended(&(SkeletonWorkCfg){.state = &s_state, .own_choose = &s_choose});
}

// The clipboard of the keys, as the clipboard buttons of Spine give it. Copy keeps the
// selected keys of the active animation, each with its statement and its curve. Cut keeps them, then deletes them.
//
// Paste puts the kept keys into the active animation at the frame on show. Each key keeps its time from the first
// kept key. A key of the same timeline at that time goes. The pasted keys become the selection, and a paste is one
// step of undo (dopesheet_paste.c).
//
// A key of a bone transform goes onto the bone of the selection, as Spine pastes it. A key of the attachment or the
// color of a `slot` goes onto the `slot` of the selection. A deform key and a sequence key go onto its attachment. Each
// other key stays on its own record. Keys of several bones go onto the several selected bones (skeleton_take.c)

int r2d_skeleton_clip_copied(const R2dSkeletonEditorCfg *args)
{
    return skeleton_call_clip_copied_called(&(SkeletonCallCfg){.state = &s_state,
                                                               .own_clipboard = &s_clipboard,
                                                               .own_keys_take = &s_keys_take,
                                                               .own_toast = &s_toast,
                                                               .own_transforms = &s_transforms,
                                                               .args_read = args});
}

int r2d_skeleton_clip_cut(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    return skeleton_call_clip_copied_called(&(SkeletonCallCfg){.state = &s_state,
                                                               .own_clipboard = &s_clipboard,
                                                               .own_keys_take = &s_keys_take,
                                                               .own_toast = &s_toast,
                                                               .own_transforms = &s_transforms,
                                                               .args_read = &(R2dSkeletonEditorCfg){.key = NULL}}) &&
           skeleton_step_sheet_deleted_called(
               &(SkeletonStepCfg){.state = &s_state,
                                  .own_dopesheet = &s_dopesheet,
                                  .own_key_picks = &s_key_picks,
                                  .own_keys_take = &s_keys_take,
                                  .own_keys_under = s_keys_under,
                                  .own_sheet_drag = &s_sheet_drag,
                                  .args = &(R2dSkeletonEditorCfg){.at = R2D_SKELETON_EDITOR_SHEET_KEYS}});
}

int r2d_skeleton_clip_pasted(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_clip_pasted_called(&(SkeletonStepCfg){.state = &s_state,
                                                               .own_key_picks = &s_key_picks,
                                                               .own_keys_take = &s_keys_take,
                                                               .own_picks = &s_picks,
                                                               .own_toast = &s_toast,
                                                               .own_tree = &s_tree,
                                                               .args = args});
}

// Compensation of Spine for the drag and the number fields of a bone. With Images on, the
// attachments of the bone stay in their place, and with Bones on its child bones do (edit_compensate.c).
//
// The first change of a drag keeps the text and the values of each bone, and each move works from them. Thus no round
// of a move goes into the next one. In setup mode a move is one write, from the first changed statement to the last.
// The writes of a drag undo as one step.
//
// In animate mode the child bones take a change as the bone does, and each
// attachment with vertices takes a deform. Auto Key keys each. Spine keys no transform of a region, and thus a region
// goes with its bone there.
//
// While a drag applies one of the two, its word stands in the color of a change

void r2d_skeleton_compensate_turned(const R2dSkeletonEditorCfg *args)
{
    s_tools.compensate ^= args->at & (REDDO2D_COMPENSATE_IMAGES | REDDO2D_COMPENSATE_BONES);
}

// The properties of the picked constraint, as Spine gives them. Each kind of constraint
// has a table of rows. A row is a name, a check, a number, a choice of words, or a button. A weight shows from 0 to
// 100, and the text of the skeleton holds it from 0 to 1.
//
// In setup mode a change goes into the statement of the constraint, and a value at its default has no key there. In
// animate mode a value with a timeline takes a change that no key holds, and the viewport shows it. Auto Key keys it at
// once, and K keys it with the other changes. The key button of a row keys each value of its timeline.
//
// The values on show come from a pose of the text at the frame on show. The read runs again only where the text, the
// frame, the constraint or a change is new

int r2d_skeleton_files_browsing(const R2dSkeletonEditorCfg *args)
{
    return skeleton_call_files_browsing_called(
        &(SkeletonCallCfg){.state = &s_state, .own_files_browsing = &s_files_browsing, .args_read = args});
}

int r2d_skeleton_files_browsed(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_files_browsed_called(&(SkeletonStepCfg){.state = &s_state, .args = args});
}

void r2d_skeleton_files_refreshed(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    EMBED_CALL(r2d_skeleton_media.refreshed, R2dSkeletonMediaCfg, .kind = 0u);
    // the first bake of a file gives its first rows
    if (s_tree.rows != 0u)
    {
        skeleton_editor_tree_read();
    }
}

int r2d_skeleton_constraint_pressed(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_constraint_pressed_called(&(SkeletonStepCfg){.state = &s_state,
                                                                      .own_changes = &s_changes,
                                                                      .own_constraint = &s_constraint,
                                                                      .own_deform = &s_deform,
                                                                      .own_drawn = &s_drawn,
                                                                      .own_event = &s_event,
                                                                      .own_ghosts = &s_ghosts,
                                                                      .own_inherit = &s_inherit,
                                                                      .own_key_picks = &s_key_picks,
                                                                      .own_keys_take = &s_keys_take,
                                                                      .own_physics = &s_physics,
                                                                      .own_picture = &s_picture,
                                                                      .own_preview = &s_preview,
                                                                      .own_sequence = &s_sequence,
                                                                      .own_shape = &s_shape,
                                                                      .own_sheet_drag = &s_sheet_drag,
                                                                      .own_slot = &s_slot,
                                                                      .own_viewport = &s_viewport,
                                                                      .own_visible = &s_visible,
                                                                      .own_wires = &s_wires,
                                                                      .args = args});
}

unsigned long long r2d_skeleton_constraint_named(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_constraint_named_called(&(SkeletonStepCfg){.state = &s_state,
                                                                    .own_constraint = &s_constraint,
                                                                    .own_physics = &s_physics,
                                                                    .own_picks = &s_picks,
                                                                    .own_shape = &s_shape,
                                                                    .own_tree = &s_tree,
                                                                    .args = args});
}

int r2d_skeleton_constraint_keyed(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_constraint_keyed_called(&(SkeletonStepCfg){.state = &s_state,
                                                                    .own_changes = &s_changes,
                                                                    .own_constraint = &s_constraint,
                                                                    .own_deform = &s_deform,
                                                                    .own_drawn = &s_drawn,
                                                                    .own_event = &s_event,
                                                                    .own_inherit = &s_inherit,
                                                                    .own_key_picks = &s_key_picks,
                                                                    .own_keys_take = &s_keys_take,
                                                                    .own_physics = &s_physics,
                                                                    .own_picture = &s_picture,
                                                                    .own_sequence = &s_sequence,
                                                                    .own_sheet_drag = &s_sheet_drag,
                                                                    .own_slot = &s_slot,
                                                                    .own_viewport = &s_viewport,
                                                                    .own_visible = &s_visible,
                                                                    .args = args});
}

int r2d_skeleton_constraint_copied(const R2dSkeletonEditorCfg *args)
{
    return skeleton_call_constraint_copied_called(&(SkeletonCallCfg){.state = &s_state,
                                                                     .own_constraint = &s_constraint,
                                                                     .own_copied = &s_copied,
                                                                     .own_physics = &s_physics,
                                                                     .own_toast = &s_toast,
                                                                     .args_read = args});
}

unsigned int r2d_skeleton_constraint_pasted(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_constraint_pasted_called(&(SkeletonStepCfg){.state = &s_state,
                                                                     .own_changes = &s_changes,
                                                                     .own_constraint = &s_constraint,
                                                                     .own_deform = &s_deform,
                                                                     .own_drawn = &s_drawn,
                                                                     .own_event = &s_event,
                                                                     .own_ghosts = &s_ghosts,
                                                                     .own_inherit = &s_inherit,
                                                                     .own_key_picks = &s_key_picks,
                                                                     .own_keys_take = &s_keys_take,
                                                                     .own_physics = &s_physics,
                                                                     .own_picked = &s_picked,
                                                                     .own_picture = &s_picture,
                                                                     .own_sequence = &s_sequence,
                                                                     .own_shape = &s_shape,
                                                                     .own_sheet_drag = &s_sheet_drag,
                                                                     .own_slot = &s_slot,
                                                                     .own_toast = &s_toast,
                                                                     .own_viewport = &s_viewport,
                                                                     .own_visible = &s_visible,
                                                                     .own_wires = &s_wires,
                                                                     .args = args});
}

int r2d_skeleton_constraint_globaled(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_constraint_globaled_called(&(SkeletonStepCfg){.state = &s_state,
                                                                       .own_constraint = &s_constraint,
                                                                       .own_ghosts = &s_ghosts,
                                                                       .own_physics = &s_physics,
                                                                       .own_shape = &s_shape,
                                                                       .own_wires = &s_wires,
                                                                       .args = args});
}

// The order of the constraints in the tree, as in Spine. The constraint at the top
// applies first. In setup mode a drag puts a constraint between two others, and Reset of the row Constraints gives an
// order that fits them (constraint_order.h). Both write the keys `order` as one step of undo

int r2d_skeleton_constraint_ordered(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_constraint_ordered_called(&(SkeletonStepCfg){.state = &s_state,
                                                                      .own_constraint_picks = &s_constraint_picks,
                                                                      .own_picked = &s_picked,
                                                                      .own_picks = &s_picks,
                                                                      .own_play = &s_play,
                                                                      .own_shape = &s_shape,
                                                                      .own_tree = &s_tree,
                                                                      .args = args});
}

unsigned int r2d_skeleton_constraint_noted(const R2dSkeletonEditorCfg *args)
{
    return skeleton_call_constraint_noted_called(&(SkeletonCallCfg){.state = &s_state, .args_read = args});
}

int r2d_skeleton_constraint_settled(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_constraint_settled_called(&(SkeletonStepCfg){.state = &s_state,
                                                                      .own_picked = &s_picked,
                                                                      .own_picks = &s_picks,
                                                                      .own_shape = &s_shape,
                                                                      .own_tree = &s_tree,
                                                                      .args = args});
}

// Several constraints as the selection, as in Spine. The last one in shows its properties, and a paste of settings goes
// to each one of its kind.
//
// Each selected constraint keeps its name. An edit of the text can move the places of the constraints, and the names
// find them again

// The edits of the keys in the plot of the Graph, as Spine does them. The Graph and the
// Dopesheet share one selection of the lines of keys. A press on a key selects it and shows its frame. A drag in empty
// room draws a box, and the box selects each key of a curve on show that it holds.
//
// A drag of a selected key takes the body of the active animation once, at its press (skeleton_editor.c). Each
// curve on show of each selected key goes into the drag, with its key as the take holds it. Each move starts again from
// the take. Each curve takes its value at the press plus the rise of the pointer, and the keys move by the frames of
// the pointer. One undo takes back the whole drag.
//
// A drag of a handle of a bezier holds its one curve. The handle follows the pointer inside its step, and the key takes
// a bezier of its own (dopesheet_curve.c). A key outside the selection becomes the selection at the press. The other
// handle of the same key turns with it, unless the key is separate. Alt at the press makes the key separate, and Alt
// down again in the drag turns that. Shift changes the length of the handle alone, and Ctrl with Shift changes the
// length of both handles (skeleton_editor.c).
//
// A drag of an edge of the box of the selected keys scales them in time from the other edge.
//
// The cursor of the text names the record of the Graph. Thus each write puts the cursor back on the key that it was on,
// or at its place against the body

unsigned long long r2d_skeleton_graph_keyed(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_graph_keyed_called(&(SkeletonStepCfg){.state = &s_state,
                                                               .own_graph = &s_graph,
                                                               .own_key_picks = &s_key_picks,
                                                               .own_play = &s_play,
                                                               .own_playback = &s_playback,
                                                               .args = args});
}

int r2d_skeleton_graph_deleted(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_graph_deleted_called(&(SkeletonStepCfg){.state = &s_state,
                                                                 .own_dopesheet = &s_dopesheet,
                                                                 .own_key_picks = &s_key_picks,
                                                                 .own_keys_take = &s_keys_take,
                                                                 .own_keys_under = s_keys_under,
                                                                 .own_sheet_drag = &s_sheet_drag,
                                                                 .args = args});
}

int r2d_skeleton_graph_grabbed(const R2dSkeletonEditorCfg *args)
{
    return skeleton_call_graph_grabbed_called(&(SkeletonCallCfg){.state = &s_state,
                                                                 .own_curve_drag = &s_curve_drag,
                                                                 .own_keys_take = &s_keys_take,
                                                                 .own_offset_kept = &s_offset_kept,
                                                                 .own_twins = s_twins,
                                                                 .args_read = args});
}

int r2d_skeleton_graph_handled(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_graph_handled_called(&(SkeletonStepCfg){.state = &s_state,
                                                                 .own_curve_drag = &s_curve_drag,
                                                                 .own_graph = &s_graph,
                                                                 .own_key_picks = &s_key_picks,
                                                                 .own_keys_take = &s_keys_take,
                                                                 .args = args});
}

int r2d_skeleton_graph_edged(const R2dSkeletonEditorCfg *args)
{
    return skeleton_call_graph_edged_called(&(SkeletonCallCfg){
        .state = &s_state, .own_curve_drag = &s_curve_drag, .own_keys_take = &s_keys_take, .args_read = args});
}

int r2d_skeleton_graph_moved(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_graph_moved_called(&(SkeletonStepCfg){.state = &s_state,
                                                               .own_curve_drag = &s_curve_drag,
                                                               .own_graph = &s_graph,
                                                               .own_key_picks = &s_key_picks,
                                                               .own_keys_take = &s_keys_take,
                                                               .args = args});
}

// The deforms of animate mode, as Spine keys a move of vertices. A drag of the vertices of a
// mesh, a path, a `boundingbox` or a clip gives its attachment a change that no key holds. Images of Compensation gives
// one to each attachment with vertices of a bone. The editor holds the new numbers of each such attachment. The pose
// takes them in place of those of the text, and thus the image and the outline show them.
//
// Auto Key keys a change at each move of the drag, and K keys it with the changes of the bones. A key writes the deform
// of the attachment at the frame on show (dopesheet.h). A linked mesh with Timelines keys its parent. A change of the
// frame on show or of the mode loses the change, as it loses a change of a bone.
//
// The row of each such attachment in the tree has a key button in animate mode, as in Spine. The button shows red where
// a deform key of the attachment stands at the frame on show. It shows orange where the editor keeps a change of it,
// and green else.
//
// The vertices of the selection that stand off their setup pose at the frame on show have a mark. The viewport draws
// them in pink

int r2d_skeleton_key_deformed(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_key_deformed_called(&(SkeletonStepCfg){.state = &s_state,
                                                                .own_changes = &s_changes,
                                                                .own_constraint = &s_constraint,
                                                                .own_deform = &s_deform,
                                                                .own_deform_taken = &s_deform_taken,
                                                                .own_drawn = &s_drawn,
                                                                .own_event = &s_event,
                                                                .own_inherit = &s_inherit,
                                                                .own_key_picks = &s_key_picks,
                                                                .own_keys_take = &s_keys_take,
                                                                .own_physics = &s_physics,
                                                                .own_picture = &s_picture,
                                                                .own_sequence = &s_sequence,
                                                                .own_sheet_drag = &s_sheet_drag,
                                                                .own_slot = &s_slot,
                                                                .own_viewport = &s_viewport,
                                                                .own_visible = &s_visible,
                                                                .args = args});
}

// The drag of a bone in the viewport of the skeleton editor. A press on a bone reads the text
// of the view once. It poses the setup as the bake does, and begins a drag of the bone (edit.h). In animate mode the
// pose is that of the frame on show, with its changes. The read takes its tables and its pose each in a temporary
// cell, and gives both back.
//
// Each move gives the bone its new values. In setup mode the statement of the bone takes them. The statement is a line
// of the text, and the view takes the new line as one replace. In animate mode the values are a change of the bone
// that no key holds (skeleton_editor.c). While Adjust is on, they change the selected keys of the bone in place
// of that (skeleton_editor.c)

int r2d_skeleton_editor_grabbed(const R2dSkeletonEditorCfg *args)
{
    return skeleton_call_grabbed_called(&(SkeletonCallCfg){.state = &s_state,
                                                           .own_bones = &s_bones,
                                                           .own_bones_vertices = &s_bones_vertices,
                                                           .own_physics = &s_physics,
                                                           .own_chain = &s_skeleton_chain,
                                                           .own_drag = &s_skeleton_drag,
                                                           .args_read = args});
}

int r2d_skeleton_editor_dragged(const R2dSkeletonEditorCfg *args)
{
    // a handle under a press keeps the pointer on its line
    R2dSkeletonEditorCfg placed = *args;
    skeleton_read_handle_placed(&(SkeletonReadCfg){.state = &s_state, .x_out = &placed.x, .y_out = &placed.y});
    return skeleton_step_drag_moved(&(SkeletonStepCfg){.state = &s_state,
                                                       .own_adjust_kept = &s_adjust_kept,
                                                       .own_bone = &s_bone,
                                                       .own_bone_set = &s_bone_set,
                                                       .own_bones = &s_bones,
                                                       .own_changes = &s_changes,
                                                       .own_compensate = &s_compensate,
                                                       .own_compensate_made = &s_compensate_made,
                                                       .own_constraint = &s_constraint,
                                                       .own_deform = &s_deform,
                                                       .own_drawn = &s_drawn,
                                                       .own_event = &s_event,
                                                       .own_ghosts = &s_ghosts,
                                                       .own_highlight = &s_highlight,
                                                       .own_inherit = &s_inherit,
                                                       .own_key_picks = &s_key_picks,
                                                       .own_keys_take = &s_keys_take,
                                                       .own_mesh_made = &s_mesh_made,
                                                       .own_mesh_text = &s_mesh_text,
                                                       .own_new = &s_new,
                                                       .own_origin = &s_origin,
                                                       .own_physics = &s_physics,
                                                       .own_picks = &s_picks,
                                                       .own_picture = &s_picture,
                                                       .own_picture_pixels = s_picture_pixels,
                                                       .own_position = &s_position,
                                                       .own_region_drag = &s_region_drag,
                                                       .own_sequence = &s_sequence,
                                                       .own_shape = &s_shape,
                                                       .own_sheet_drag = &s_sheet_drag,
                                                       .own_drag = &s_skeleton_drag,
                                                       .own_drag_set = &s_skeleton_drag_set,
                                                       .own_mesh_edit = &s_skeleton_mesh,
                                                       .own_slot = &s_slot,
                                                       .own_tree = &s_tree,
                                                       .own_vertex_drag = &s_vertex_drag,
                                                       .own_vertex_write = &s_vertex_write,
                                                       .own_viewport = &s_viewport,
                                                       .own_visible = &s_visible,
                                                       .own_weights_kept = &s_weights_kept,
                                                       .own_weights_made = &s_weights_made,
                                                       .own_weights_other = &s_weights_other,
                                                       .own_wires = &s_wires,
                                                       .args = &placed});
}

void r2d_skeleton_editor_released(const R2dSkeletonEditorCfg *args)
{
    skeleton_work_bone_color_released(&(SkeletonWorkCfg){.state = &s_state, .own_color = &s_color});
    skeleton_work_tint_released(&(SkeletonWorkCfg){.state = &s_state, .own_tint = &s_tint});
    skeleton_work_split_released(&(SkeletonWorkCfg){.state = &s_state, .own_split = &s_split});
    s_skeleton_drag.held = 0;
    s_skeleton_drag.chained = 0;
    s_skeleton_drag.written = 0;
    skeleton_work_values_released(&(SkeletonWorkCfg){.state = &s_state, .own_values = &s_values});
    skeleton_work_compensate_released(&(SkeletonWorkCfg){.state = &s_state, .own_compensate = &s_compensate});
    skeleton_work_bone_released(&(SkeletonWorkCfg){.state = &s_state, .own_bone = &s_bone});
    skeleton_work_position_released(&(SkeletonWorkCfg){.state = &s_state, .own_position = &s_position});
    skeleton_step_picks_released(&(SkeletonStepCfg){.state = &s_state,
                                                    .own_ghosts = &s_ghosts,
                                                    .own_physics = &s_physics,
                                                    .own_picks = &s_picks,
                                                    .own_shape = &s_shape,
                                                    .own_mesh_edit = &s_skeleton_mesh,
                                                    .own_soft = &s_soft,
                                                    .own_wires = &s_wires});
    skeleton_edit_vertices_released(
        &(SkeletonEditCfg){.state = &s_state, .own_shape = &s_shape, .own_vertex_drag = &s_vertex_drag});
    skeleton_work_region_released(&(SkeletonWorkCfg){.state = &s_state, .own_region_drag = &s_region_drag});
    skeleton_work_origin_released(&(SkeletonWorkCfg){.state = &s_state, .own_origin = &s_origin});
    skeleton_work_handle_released(&(SkeletonWorkCfg){.state = &s_state, .own_handles = &s_handles});
    skeleton_work_paths_new_released(&(SkeletonWorkCfg){.state = &s_state, .own_new = &s_new});
    skeleton_editor_mesh_released();
    s_graph.plot_hold = 0;
    s_graph.rows_hold = 0;
    s_dopesheet.sheet_hold = 0;
    skeleton_work_timeline_released(&(SkeletonWorkCfg){.state = &s_state, .own_timeline = &s_timeline});
    EMBED_CALL(r2d_skeleton_audio.released, R2dSkeletonAudioCfg, .event = 0u);
    s_panes.held = 0u;
    s_skins.held = 0u;
    skeleton_work_soft_released(&(SkeletonWorkCfg){.state = &s_state, .own_soft = &s_soft});
    skeleton_work_ghosts_released(&(SkeletonWorkCfg){.state = &s_state, .own_ghosts = &s_ghosts});
    skeleton_work_preview_released(&(SkeletonWorkCfg){.state = &s_state, .own_preview = &s_preview});
    skeleton_step_weights_released(&(SkeletonStepCfg){.state = &s_state,
                                                      .own_mesh_made = &s_mesh_made,
                                                      .own_mesh_text = &s_mesh_text,
                                                      .own_physics = &s_physics,
                                                      .own_picks = &s_picks,
                                                      .own_weights = &s_weights,
                                                      .own_weights_lines = s_weights_lines,
                                                      .own_weights_locks = s_weights_locks,
                                                      .own_weights_names = s_weights_names,
                                                      .own_weights_others = &s_weights_others,
                                                      .own_weights_set = &s_weights_set,
                                                      .own_weights_set_made = &s_weights_set_made,
                                                      .own_weights_table = &s_weights_table,
                                                      .own_weights_tool = &s_weights_tool});
    skeleton_edit_keys_released(&(SkeletonEditCfg){.state = &s_state,
                                                   .own_box_edge = &s_box_edge,
                                                   .own_dopesheet = &s_dopesheet,
                                                   .own_sheet_drag = &s_sheet_drag,
                                                   .now_ms = args->now_ms});
    skeleton_edit_curve_released(
        &(SkeletonEditCfg){.state = &s_state, .own_curve_drag = &s_curve_drag, .own_graph = &s_graph});
    skeleton_work_favor_released(&(SkeletonWorkCfg){.state = &s_state, .own_favor = &s_favor});
    EMBED_CALL(r2d_skeleton_export_preview.released, R2dSkeletonExportPreviewCfg, .at = 0u);
}

// Draw Order of the tree, as in Spine. The slots stand under it, and a `slot` higher in
// the list draws on top of those below. A drag moves a `slot` up or down in the list, and so do the keys + and -.
//
// In setup mode a move puts the `slot` statements in their new order. The keys of the draw order keep their orders. In
// animate mode a move is a change that no key holds, and the viewport and the tree show it. Auto Key keys it at once,
// and K keys it with the other changes. The key button of Draw Order keys the order on show.
//
// A `slot` has its place in the text as its number in the editor. A new order gives the slots new numbers, and an undo
// gives them back. Thus each read of the tree finds the picked slots again by their names

static void skeleton_editor_drawn_laid(void)
{
    skeleton_act_drawn_laid(&(SkeletonActCfg){.state = &s_state, .own_drawn = &s_drawn});
}

int r2d_skeleton_draw_order_placed(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_draw_order_placed_called(&(SkeletonStepCfg){.state = &s_state,
                                                                     .own_changes = &s_changes,
                                                                     .own_constraint = &s_constraint,
                                                                     .own_constraint_picks = &s_constraint_picks,
                                                                     .own_deform = &s_deform,
                                                                     .own_drawn = &s_drawn,
                                                                     .own_event = &s_event,
                                                                     .own_inherit = &s_inherit,
                                                                     .own_key_picks = &s_key_picks,
                                                                     .own_keys_take = &s_keys_take,
                                                                     .own_physics = &s_physics,
                                                                     .own_picked = &s_picked,
                                                                     .own_picks = &s_picks,
                                                                     .own_picture = &s_picture,
                                                                     .own_play = &s_play,
                                                                     .own_sequence = &s_sequence,
                                                                     .own_shape = &s_shape,
                                                                     .own_sheet_drag = &s_sheet_drag,
                                                                     .own_slot = &s_slot,
                                                                     .own_tree = &s_tree,
                                                                     .own_viewport = &s_viewport,
                                                                     .own_visible = &s_visible,
                                                                     .args = args});
}

int r2d_skeleton_draw_order_offered(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    return (skeleton_read_drawn_folder_picked(&s_read) < s_tree.rows) ||
           (skeleton_read_drawn_slot_picked(&s_read) != REDDO2D_NONE);
}

int r2d_skeleton_draw_order_stepped(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_draw_order_stepped_called(&(SkeletonStepCfg){.state = &s_state,
                                                                      .own_changes = &s_changes,
                                                                      .own_constraint = &s_constraint,
                                                                      .own_deform = &s_deform,
                                                                      .own_drawn = &s_drawn,
                                                                      .own_event = &s_event,
                                                                      .own_inherit = &s_inherit,
                                                                      .own_key_picks = &s_key_picks,
                                                                      .own_keys_take = &s_keys_take,
                                                                      .own_physics = &s_physics,
                                                                      .own_picture = &s_picture,
                                                                      .own_sequence = &s_sequence,
                                                                      .own_sheet_drag = &s_sheet_drag,
                                                                      .own_slot = &s_slot,
                                                                      .own_viewport = &s_viewport,
                                                                      .own_visible = &s_visible,
                                                                      .args = args});
}

int r2d_skeleton_draw_order_keyed(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    if (!skeleton_read_inherit_animates(&s_read) || (s_drawn.slots == 0u))
    {
        return 0;
    }
    unsigned int order[REDDO2D_SLOTS] = {0u};
    skeleton_read_drawn_order_shown(&(SkeletonReadCfg){.state = &s_state, .order = order});
    return skeleton_step_drawn_changed(&(SkeletonStepCfg){.state = &s_state,
                                                          .own_changes = &s_changes,
                                                          .own_constraint = &s_constraint,
                                                          .own_deform = &s_deform,
                                                          .own_drawn = &s_drawn,
                                                          .own_event = &s_event,
                                                          .own_inherit = &s_inherit,
                                                          .own_key_picks = &s_key_picks,
                                                          .own_keys_take = &s_keys_take,
                                                          .own_physics = &s_physics,
                                                          .own_picture = &s_picture,
                                                          .own_sequence = &s_sequence,
                                                          .own_sheet_drag = &s_sheet_drag,
                                                          .own_slot = &s_slot,
                                                          .own_viewport = &s_viewport,
                                                          .own_visible = &s_visible,
                                                          .order = order,
                                                          .keys = 1});
}

// Duplicate of Spine for the picked skin. A press on a skin in the tree picks it by its
// name, and Duplicate then shows under the tree. Duplicate opens a pane with the options that the skin has a use for.
//
// Linked meshes shows for a skin with a mesh, and Inherit deform shows while Linked meshes is on. Duplicate keys shows
// for a skin with deform keys. Rename attachments shows for a skin with an image. The options that are on stay on for
// the next skin. OK puts the new skin into the text as one step of undo (edit_duplicate.c), and Cancel closes the pane

int r2d_skeleton_duplicate_opened(const R2dSkeletonEditorCfg *args)
{
    return skeleton_edit_duplicate_opened_called(
        &(SkeletonEditCfg){.state = &s_state, .own_picked = &s_picked, .args = args});
}

void r2d_skeleton_duplicate_closed(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    s_picked.duplicate_open = 0;
}

void r2d_skeleton_duplicate_turned(const R2dSkeletonEditorCfg *args)
{
    // the options are the 4 bits of REDDO2D_DUPLICATE_*, and so the shift stays inside the word
    const unsigned int option = (args->at < R2D_SKELETON_DUPLICATE_OPTIONS) ? (1u << args->at) : 0u;
    s_picked.duplicate_options ^= option & skeleton_read_duplicate_offers(&s_read);
}

unsigned int r2d_skeleton_duplicate_put(const R2dSkeletonEditorCfg *args)
{
    return skeleton_edit_duplicate_put_called(
        &(SkeletonEditCfg){.state = &s_state, .own_picked = &s_picked, .args = args});
}

// Delete, Rename and Duplicate of Spine for the selected nodes of the tree, any count of them and of any type
// (edit_tree.h). The nodes are the lit rows of the tree. A `slot` under Draw Order is that `slot`, and a group is no
// node. The first root bone and the skin `default` take no Delete, and a root bone takes no Duplicate.
//
// Each edit opens a pane with the options that the nodes have a use for. The options that are on stay on for the next
// pane. The pane of Delete says what else goes. Rename asks for each node in turn, and each name is one step of undo.
// Duplicate selects the new nodes

int r2d_skeleton_tree_opened(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_tree_opened_called(&(SkeletonStepCfg){.state = &s_state,
                                                               .own_bone_length = s_bone_length,
                                                               .own_constraint = &s_constraint,
                                                               .own_event = &s_event,
                                                               .own_field = &s_field,
                                                               .own_physics = &s_physics,
                                                               .own_picked = &s_picked,
                                                               .own_picks = &s_picks,
                                                               .own_sequence = &s_sequence,
                                                               .own_slider_text = s_slider_text,
                                                               .own_slot = &s_slot,
                                                               .own_split_text = s_split_text,
                                                               .own_tint = &s_tint,
                                                               .own_tree = &s_tree,
                                                               .own_tree_edit = &s_tree_edit,
                                                               .args = args});
}

void r2d_skeleton_tree_closed(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    skeleton_edit_tree_edit_closed(
        &(SkeletonEditCfg){.state = &s_state, .own_field = &s_field, .own_tree_edit = &s_tree_edit});
}

void r2d_skeleton_tree_turned(const R2dSkeletonEditorCfg *args)
{
    skeleton_step_tree_turned_called(&(SkeletonStepCfg){.state = &s_state,
                                                        .own_bone_length = s_bone_length,
                                                        .own_constraint = &s_constraint,
                                                        .own_event = &s_event,
                                                        .own_field = &s_field,
                                                        .own_physics = &s_physics,
                                                        .own_picks = &s_picks,
                                                        .own_sequence = &s_sequence,
                                                        .own_slider_text = s_slider_text,
                                                        .own_slot = &s_slot,
                                                        .own_split_text = s_split_text,
                                                        .own_tint = &s_tint,
                                                        .own_tree = &s_tree,
                                                        .own_tree_edit = &s_tree_edit,
                                                        .args = args});
}

// The folders of the tree, as in Spine (skeleton_folder.h). A folder is a part of the names of its records, and so each
// edit of a folder is a rename of records. The selection of a folder stands for each record in it

int r2d_skeleton_tree_foldered(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_tree_foldered_called(&(SkeletonStepCfg){.state = &s_state,
                                                                 .own_bone_length = s_bone_length,
                                                                 .own_constraint = &s_constraint,
                                                                 .own_constraint_picks = &s_constraint_picks,
                                                                 .own_event = &s_event,
                                                                 .own_field = &s_field,
                                                                 .own_physics = &s_physics,
                                                                 .own_picked = &s_picked,
                                                                 .own_picks = &s_picks,
                                                                 .own_play = &s_play,
                                                                 .own_sequence = &s_sequence,
                                                                 .own_shape = &s_shape,
                                                                 .own_slider_text = s_slider_text,
                                                                 .own_slot = &s_slot,
                                                                 .own_split_text = s_split_text,
                                                                 .own_tint = &s_tint,
                                                                 .own_tree = &s_tree,
                                                                 .own_tree_edit = &s_tree_edit,
                                                                 .args = args});
}

int r2d_skeleton_tree_dropped(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_tree_dropped_called(&(SkeletonStepCfg){.state = &s_state,
                                                                .own_constraint_picks = &s_constraint_picks,
                                                                .own_picked = &s_picked,
                                                                .own_picks = &s_picks,
                                                                .own_play = &s_play,
                                                                .own_shape = &s_shape,
                                                                .own_tree = &s_tree,
                                                                .args = args});
}

unsigned int r2d_skeleton_tree_put(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_tree_put_called(&(SkeletonStepCfg){.state = &s_state,
                                                            .own_bone_length = s_bone_length,
                                                            .own_constraint = &s_constraint,
                                                            .own_constraint_picks = &s_constraint_picks,
                                                            .own_event = &s_event,
                                                            .own_field = &s_field,
                                                            .own_physics = &s_physics,
                                                            .own_picked = &s_picked,
                                                            .own_picks = &s_picks,
                                                            .own_play = &s_play,
                                                            .own_rows_staying = &s_rows_staying,
                                                            .own_sequence = &s_sequence,
                                                            .own_shape = &s_shape,
                                                            .own_slider_text = s_slider_text,
                                                            .own_slot = &s_slot,
                                                            .own_split_text = s_split_text,
                                                            .own_tint = &s_tint,
                                                            .own_toast = &s_toast,
                                                            .own_tree = &s_tree,
                                                            .own_tree_edit = &s_tree_edit,
                                                            .args = args});
}

// Clean Up and `Layered` of Spine for the selected animations of the tree. Clean Up deletes each key that changes no
// pose (dopesheet_clean.c). `Layered` says that an animation goes on top of other animations, and Clean Up then keeps
// its first keys. Each one is one step of undo

int r2d_skeleton_animation_cleaned(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_nodes_written(
        &(SkeletonStepCfg){.state = &s_state,
                           .own_key_picks = &s_key_picks,
                           .own_picks = &s_picks,
                           .own_tree = &s_tree,
                           .key = args->key,
                           .lead = skeleton_call_animation_row_led(&(SkeletonCallCfg){.state = &s_state}),
                           .use = r2d_skeleton_change.cleaned});
}

int r2d_skeleton_animation_layered(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_nodes_written(
        &(SkeletonStepCfg){.state = &s_state,
                           .own_key_picks = &s_key_picks,
                           .own_picks = &s_picks,
                           .own_tree = &s_tree,
                           .key = args->key,
                           .lead = skeleton_call_animation_row_led(&(SkeletonCallCfg){.state = &s_state}),
                           .use = r2d_skeleton_change.layered});
}

int r2d_skeleton_tree_exported(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_nodes_written(
        &(SkeletonStepCfg){.state = &s_state,
                           .own_key_picks = &s_key_picks,
                           .own_picks = &s_picks,
                           .own_tree = &s_tree,
                           .key = args->key,
                           .lead = skeleton_call_exports_row_led(&(SkeletonCallCfg){.state = &s_state}),
                           .use = r2d_skeleton_change.exported});
}

// The properties of the picked event, as Spine gives them: Integer, Float, String and Audio
// Path. An event with an audio path has Volume and Balance too. In setup mode a change goes into the statement of the
// event, and a value at its default has no key there.
//
// In animate mode a change is a change that no key holds, and Audio Path takes none. Auto Key keys it at once, and K
// keys it with the other changes. The key button of the event in the tree keys the values on show. These are the
// values of the key at the frame on show, or else those of the setup pose.
//
// A playback shows the name of each event that it meets for a moment, over the skeleton. An event with its visibility
// dot off shows no name. Nor does an event that the filters of the Dopesheet and of the Graph both leave out.
//
// The sound of an event with an audio path plays with its key (skeleton_audio.h). The dot turns it off too

int r2d_skeleton_event_keyed(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_event_keyed_called(&(SkeletonStepCfg){.state = &s_state,
                                                               .own_changes = &s_changes,
                                                               .own_constraint = &s_constraint,
                                                               .own_deform = &s_deform,
                                                               .own_drawn = &s_drawn,
                                                               .own_event = &s_event,
                                                               .own_inherit = &s_inherit,
                                                               .own_key_picks = &s_key_picks,
                                                               .own_keys_take = &s_keys_take,
                                                               .own_physics = &s_physics,
                                                               .own_picture = &s_picture,
                                                               .own_sequence = &s_sequence,
                                                               .own_sheet_drag = &s_sheet_drag,
                                                               .own_slot = &s_slot,
                                                               .own_viewport = &s_viewport,
                                                               .own_visible = &s_visible,
                                                               .args = args});
}

unsigned int r2d_skeleton_event_made(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_event_made_called(&(SkeletonStepCfg){.state = &s_state,
                                                              .own_constraint_picks = &s_constraint_picks,
                                                              .own_picked = &s_picked,
                                                              .own_picks = &s_picks,
                                                              .own_play = &s_play,
                                                              .own_tree = &s_tree,
                                                              .args = args});
}

// The Favor slider of the Graph, as Spine gives it. A drag of the slider moves the selected
// keys of the curves on show. The middle of the slider keeps the values of the keys. Each end gives each key a value
// of the mode of the slider, and a place past an end goes further, as an overshoot.
//
// Favor, Blend and Shift move the keys of a curve toward the key before them at the left end. They move them toward the
// key after them at the right end. Each other mode gives one target. The right end puts each key on its target, and
// the left end moves each key away from its target by the same amount.
//
// The slider keeps the values of the keys at its middle across drags. A press over other keys, or over keys that an
// edit moved, takes the values of the keys again, with the slider at its middle. The heart does the same at a press.
// Each drag is one step of undo.
//
// A drag with no selection keys each curve on show at the frame on show first, as Key shown does. The new keys are
// then the selection, and the keys and the drag are one step of undo

int r2d_skeleton_favor_grabbed(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_favor_grabbed_called(&(SkeletonStepCfg){.state = &s_state,
                                                                 .own_changes = &s_changes,
                                                                 .own_constraint = &s_constraint,
                                                                 .own_deform = &s_deform,
                                                                 .own_drawn = &s_drawn,
                                                                 .own_event = &s_event,
                                                                 .own_favor = &s_favor,
                                                                 .own_inherit = &s_inherit,
                                                                 .own_key_picks = &s_key_picks,
                                                                 .own_keys_take = &s_keys_take,
                                                                 .own_physics = &s_physics,
                                                                 .own_picture = &s_picture,
                                                                 .own_pose_shown = s_pose_shown,
                                                                 .own_sequence = &s_sequence,
                                                                 .own_sheet_drag = &s_sheet_drag,
                                                                 .own_slot = &s_slot,
                                                                 .own_viewport = &s_viewport,
                                                                 .own_visible = &s_visible,
                                                                 .args = args});
}

int r2d_skeleton_favor_moved(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_favor_moved_called(&(SkeletonStepCfg){.state = &s_state,
                                                               .own_favor = &s_favor,
                                                               .own_key_picks = &s_key_picks,
                                                               .own_keys_take = &s_keys_take,
                                                               .args = args});
}

void r2d_skeleton_favor_moded(const R2dSkeletonEditorCfg *args)
{
    if (args->at < R2D_SKELETON_FAVOR_MODES)
    {
        s_favor.mode = args->at;
        s_favor.based = 0;
        s_favor.place = 0.0f;
    }
}

void r2d_skeleton_favor_centered(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    s_favor.based = 0;
    s_favor.place = 0.0f;
}

// The fields of the bar of the Dopesheet and the loop range, as Spine gives them. The frame
// field shows the frame on show. The boxes of Loop Start and End show the ends of the loop range, and each is empty
// while the range has no such end.
//
// A press on a field opens it with its number selected. A digit goes over the selection, or after the digits. Backspace
// erases, Enter or Tab puts the number, and Escape closes the field with no change. An empty box clears its end.
// The number fields of the transform tools open and take text in the same way (skeleton_editor.c). So does the
// field of Length of a bone (skeleton_editor.c).
//
// Loop Start and End set their end to the frame on show, and a second press clears it. While the range has both ends
// and Repeat is on, a playback stays inside the range. The range is not part of the text

// the share of a step of Length while Shift is down
#define FIELD_FINE 0.1f

void r2d_skeleton_field_opened(const R2dSkeletonEditorCfg *args)
{
    skeleton_step_field_opened_called(&(SkeletonStepCfg){.state = &s_state,
                                                         .own_bone_length = s_bone_length,
                                                         .own_constraint = &s_constraint,
                                                         .own_event = &s_event,
                                                         .own_field = &s_field,
                                                         .own_physics = &s_physics,
                                                         .own_picks = &s_picks,
                                                         .own_sequence = &s_sequence,
                                                         .own_slider_text = s_slider_text,
                                                         .own_slot = &s_slot,
                                                         .own_split_text = s_split_text,
                                                         .own_tint = &s_tint,
                                                         .own_tree = &s_tree,
                                                         .args = args});
}

int r2d_skeleton_field_typed(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_field_typed_called(&(SkeletonStepCfg){.state = &s_state,
                                                               .own_field = &s_field,
                                                               .own_picks = &s_picks,
                                                               .own_replace = &s_replace,
                                                               .own_tree = &s_tree,
                                                               .args = args});
}

// the text of the open field put, 1 where a value of the skeleton changed
static int field_put(void)
{
    const R2dSkeletonFieldCfg read =
        skeleton_read_field_read(&(SkeletonReadCfg){.state = &s_state, .field = s_field.field});
    const R2dSkeletonFieldOwner own = r2d_skeleton_field_rule.owner(&read);
    const char *const text = s_field.field_text;
    const unsigned int length = s_field.field_length;
    s_field.field_open = 0;
    s_field.field_text[length] = '\0';
    switch (own.owner)
    {
    case R2D_SKELETON_FIELD_OF_BAR:
        skeleton_step_field_bar_put(&(SkeletonStepCfg){
            .state = &s_state, .own_play = &s_play, .own_playback = &s_playback, .field = s_field.field});
        return 0;
    case R2D_SKELETON_FIELD_OF_COLOR:
        return skeleton_step_bone_color_typed(&(SkeletonStepCfg){.state = &s_state,
                                                                 .own_changes = &s_changes,
                                                                 .own_constraint = &s_constraint,
                                                                 .own_deform = &s_deform,
                                                                 .own_drawn = &s_drawn,
                                                                 .own_event = &s_event,
                                                                 .own_ghosts = &s_ghosts,
                                                                 .own_inherit = &s_inherit,
                                                                 .own_key_picks = &s_key_picks,
                                                                 .own_keys_take = &s_keys_take,
                                                                 .own_physics = &s_physics,
                                                                 .own_picks = &s_picks,
                                                                 .own_picture = &s_picture,
                                                                 .own_sequence = &s_sequence,
                                                                 .own_shape = &s_shape,
                                                                 .own_sheet_drag = &s_sheet_drag,
                                                                 .own_slot = &s_slot,
                                                                 .own_tint_words = s_tint_words,
                                                                 .own_tree = &s_tree,
                                                                 .own_viewport = &s_viewport,
                                                                 .own_visible = &s_visible,
                                                                 .own_wires = &s_wires,
                                                                 .text = text,
                                                                 .length = length});
    case R2D_SKELETON_FIELD_OF_SPLIT:
        skeleton_work_split_typed(
            &(SkeletonWorkCfg){.state = &s_state, .own_split = &s_split, .text = text, .length = length});
        return 0;
    case R2D_SKELETON_FIELD_OF_RENAME:
        skeleton_work_tree_name_typed(
            &(SkeletonWorkCfg){.state = &s_state, .own_tree_edit = &s_tree_edit, .text = text});
        return 0;
    case R2D_SKELETON_FIELD_OF_SEARCH:
    case R2D_SKELETON_FIELD_OF_REPLACE:
        // each typed character is in the search and in the pane
        return 0;
    case R2D_SKELETON_FIELD_OF_LENGTH:
        return skeleton_step_bone_length_typed(&(SkeletonStepCfg){.state = &s_state,
                                                                  .own_bone_lengths = s_bone_lengths,
                                                                  .own_picks = &s_picks,
                                                                  .text = text,
                                                                  .length = length});
    case R2D_SKELETON_FIELD_OF_TINT:
        return skeleton_step_tint_typed(&(SkeletonStepCfg){.state = &s_state,
                                                           .own_changes = &s_changes,
                                                           .own_constraint = &s_constraint,
                                                           .own_deform = &s_deform,
                                                           .own_drawn = &s_drawn,
                                                           .own_event = &s_event,
                                                           .own_ghosts = &s_ghosts,
                                                           .own_inherit = &s_inherit,
                                                           .own_key_picks = &s_key_picks,
                                                           .own_keys_take = &s_keys_take,
                                                           .own_physics = &s_physics,
                                                           .own_picks = &s_picks,
                                                           .own_picture = &s_picture,
                                                           .own_sequence = &s_sequence,
                                                           .own_shape = &s_shape,
                                                           .own_sheet_drag = &s_sheet_drag,
                                                           .own_slot = &s_slot,
                                                           .own_tint = &s_tint,
                                                           .own_tint_words = s_tint_words,
                                                           .own_tree = &s_tree,
                                                           .own_viewport = &s_viewport,
                                                           .own_visible = &s_visible,
                                                           .own_wires = &s_wires,
                                                           .field = own.at,
                                                           .text = text,
                                                           .length = length});
    case R2D_SKELETON_FIELD_OF_EVENT:
        return skeleton_step_event_typed(&(SkeletonStepCfg){.state = &s_state,
                                                            .own_changes = &s_changes,
                                                            .own_constraint = &s_constraint,
                                                            .own_deform = &s_deform,
                                                            .own_drawn = &s_drawn,
                                                            .own_event = &s_event,
                                                            .own_ghosts = &s_ghosts,
                                                            .own_inherit = &s_inherit,
                                                            .own_key_picks = &s_key_picks,
                                                            .own_keys_take = &s_keys_take,
                                                            .own_physics = &s_physics,
                                                            .own_picture = &s_picture,
                                                            .own_sequence = &s_sequence,
                                                            .own_shape = &s_shape,
                                                            .own_sheet_drag = &s_sheet_drag,
                                                            .own_slot = &s_slot,
                                                            .own_viewport = &s_viewport,
                                                            .own_visible = &s_visible,
                                                            .own_wires = &s_wires,
                                                            .field = own.at,
                                                            .text = text,
                                                            .length = length});
    case R2D_SKELETON_FIELD_OF_CONSTRAINT:
        return skeleton_step_constraint_typed(&(SkeletonStepCfg){.state = &s_state,
                                                                 .own_changes = &s_changes,
                                                                 .own_constraint = &s_constraint,
                                                                 .own_deform = &s_deform,
                                                                 .own_drawn = &s_drawn,
                                                                 .own_event = &s_event,
                                                                 .own_ghosts = &s_ghosts,
                                                                 .own_inherit = &s_inherit,
                                                                 .own_key_picks = &s_key_picks,
                                                                 .own_keys_take = &s_keys_take,
                                                                 .own_physics = &s_physics,
                                                                 .own_picture = &s_picture,
                                                                 .own_sequence = &s_sequence,
                                                                 .own_shape = &s_shape,
                                                                 .own_sheet_drag = &s_sheet_drag,
                                                                 .own_slot = &s_slot,
                                                                 .own_viewport = &s_viewport,
                                                                 .own_visible = &s_visible,
                                                                 .own_wires = &s_wires,
                                                                 .at = own.at,
                                                                 .text = text,
                                                                 .length = length});
    case R2D_SKELETON_FIELD_OF_EXPORT:
        skeleton_read_field_export_put(&s_read);
        return 0;
    case R2D_SKELETON_FIELD_OF_SLIDER:
        return skeleton_editor_slider_typed(own.at, text, length);
    default:
        return skeleton_step_value_typed(&(SkeletonStepCfg){.state = &s_state,
                                                            .own_bones = &s_bones,
                                                            .own_bones_vertices = &s_bones_vertices,
                                                            .own_changes = &s_changes,
                                                            .own_compensate = &s_compensate,
                                                            .own_compensate_made = &s_compensate_made,
                                                            .own_constraint = &s_constraint,
                                                            .own_deform = &s_deform,
                                                            .own_drawn = &s_drawn,
                                                            .own_event = &s_event,
                                                            .own_highlight = &s_highlight,
                                                            .own_inherit = &s_inherit,
                                                            .own_key_picks = &s_key_picks,
                                                            .own_keys_take = &s_keys_take,
                                                            .own_mesh_text = &s_mesh_text,
                                                            .own_origin = &s_origin,
                                                            .own_physics = &s_physics,
                                                            .own_picks = &s_picks,
                                                            .own_picture = &s_picture,
                                                            .own_picture_pixels = s_picture_pixels,
                                                            .own_region_drag = &s_region_drag,
                                                            .own_sequence = &s_sequence,
                                                            .own_shape = &s_shape,
                                                            .own_sheet_drag = &s_sheet_drag,
                                                            .own_slot = &s_slot,
                                                            .own_values = &s_values,
                                                            .own_values_set = &s_values_set,
                                                            .own_vertex_drag = &s_vertex_drag,
                                                            .own_vertex_write = &s_vertex_write,
                                                            .own_vertices_pressed = &s_vertices_pressed,
                                                            .own_vertices_taken = &s_vertices_taken,
                                                            .own_viewport = &s_viewport,
                                                            .own_visible = &s_visible,
                                                            .at = own.at,
                                                            .text = text,
                                                            .length = length});
    }
}

// the step `step` given to the field with the owner `own`, 1 where a value of the skeleton changed
static int field_step_put(R2dSkeletonFieldOwner own, R2dSkeletonFieldStep step)
{
    const float share = step.fine ? (step.steps * FIELD_FINE) : step.steps;
    switch (own.owner)
    {
    case R2D_SKELETON_FIELD_OF_SPLIT:
        skeleton_work_split_stepped(
            &(SkeletonWorkCfg){.state = &s_state, .own_split = &s_split, .up = step.steps > 0.0f});
        return 0;
    case R2D_SKELETON_FIELD_OF_TINT:
        return skeleton_step_tint_stepped(&(SkeletonStepCfg){.state = &s_state,
                                                             .own_changes = &s_changes,
                                                             .own_constraint = &s_constraint,
                                                             .own_deform = &s_deform,
                                                             .own_drawn = &s_drawn,
                                                             .own_event = &s_event,
                                                             .own_ghosts = &s_ghosts,
                                                             .own_inherit = &s_inherit,
                                                             .own_key_picks = &s_key_picks,
                                                             .own_keys_take = &s_keys_take,
                                                             .own_physics = &s_physics,
                                                             .own_picks = &s_picks,
                                                             .own_picture = &s_picture,
                                                             .own_sequence = &s_sequence,
                                                             .own_shape = &s_shape,
                                                             .own_sheet_drag = &s_sheet_drag,
                                                             .own_slot = &s_slot,
                                                             .own_tint = &s_tint,
                                                             .own_tint_words = s_tint_words,
                                                             .own_tree = &s_tree,
                                                             .own_viewport = &s_viewport,
                                                             .own_visible = &s_visible,
                                                             .own_wires = &s_wires,
                                                             .field = own.at,
                                                             .steps = step.steps});
    case R2D_SKELETON_FIELD_OF_EVENT:
        return skeleton_step_event_stepped(&(SkeletonStepCfg){.state = &s_state,
                                                              .own_changes = &s_changes,
                                                              .own_constraint = &s_constraint,
                                                              .own_deform = &s_deform,
                                                              .own_drawn = &s_drawn,
                                                              .own_event = &s_event,
                                                              .own_ghosts = &s_ghosts,
                                                              .own_inherit = &s_inherit,
                                                              .own_key_picks = &s_key_picks,
                                                              .own_keys_take = &s_keys_take,
                                                              .own_physics = &s_physics,
                                                              .own_picture = &s_picture,
                                                              .own_sequence = &s_sequence,
                                                              .own_shape = &s_shape,
                                                              .own_sheet_drag = &s_sheet_drag,
                                                              .own_slot = &s_slot,
                                                              .own_viewport = &s_viewport,
                                                              .own_visible = &s_visible,
                                                              .own_wires = &s_wires,
                                                              .field = own.at,
                                                              .steps = share});
    case R2D_SKELETON_FIELD_OF_CONSTRAINT:
        return skeleton_step_constraint_stepped(&(SkeletonStepCfg){.state = &s_state,
                                                                   .own_changes = &s_changes,
                                                                   .own_constraint = &s_constraint,
                                                                   .own_deform = &s_deform,
                                                                   .own_drawn = &s_drawn,
                                                                   .own_event = &s_event,
                                                                   .own_ghosts = &s_ghosts,
                                                                   .own_inherit = &s_inherit,
                                                                   .own_key_picks = &s_key_picks,
                                                                   .own_keys_take = &s_keys_take,
                                                                   .own_physics = &s_physics,
                                                                   .own_picture = &s_picture,
                                                                   .own_sequence = &s_sequence,
                                                                   .own_shape = &s_shape,
                                                                   .own_sheet_drag = &s_sheet_drag,
                                                                   .own_slot = &s_slot,
                                                                   .own_viewport = &s_viewport,
                                                                   .own_visible = &s_visible,
                                                                   .own_wires = &s_wires,
                                                                   .at = own.at,
                                                                   .steps = share});
    case R2D_SKELETON_FIELD_OF_SLIDER:
        return skeleton_editor_slider_stepped(own.at, share);
    case R2D_SKELETON_FIELD_OF_LENGTH:
        return skeleton_editor_bone_length_stepped(share);
    default:
        return skeleton_step_value_stepped(&(SkeletonStepCfg){.state = &s_state,
                                                              .own_bones = &s_bones,
                                                              .own_bones_vertices = &s_bones_vertices,
                                                              .own_changes = &s_changes,
                                                              .own_compensate = &s_compensate,
                                                              .own_compensate_made = &s_compensate_made,
                                                              .own_constraint = &s_constraint,
                                                              .own_deform = &s_deform,
                                                              .own_drawn = &s_drawn,
                                                              .own_event = &s_event,
                                                              .own_highlight = &s_highlight,
                                                              .own_inherit = &s_inherit,
                                                              .own_key_picks = &s_key_picks,
                                                              .own_keys_take = &s_keys_take,
                                                              .own_mesh_text = &s_mesh_text,
                                                              .own_origin = &s_origin,
                                                              .own_physics = &s_physics,
                                                              .own_picks = &s_picks,
                                                              .own_picture = &s_picture,
                                                              .own_picture_pixels = s_picture_pixels,
                                                              .own_region_drag = &s_region_drag,
                                                              .own_sequence = &s_sequence,
                                                              .own_shape = &s_shape,
                                                              .own_sheet_drag = &s_sheet_drag,
                                                              .own_slot = &s_slot,
                                                              .own_values = &s_values,
                                                              .own_values_set = &s_values_set,
                                                              .own_vertex_drag = &s_vertex_drag,
                                                              .own_vertex_write = &s_vertex_write,
                                                              .own_vertices_pressed = &s_vertices_pressed,
                                                              .own_vertices_taken = &s_vertices_taken,
                                                              .own_viewport = &s_viewport,
                                                              .own_visible = &s_visible,
                                                              .at = own.at,
                                                              .steps = step.steps,
                                                              .fine = step.fine});
    }
}

// The key `name` as a step of the open field: up adds one step, down takes one, and Shift makes it smaller. The field
// shows the new value, whole as the selection. 1 where the value changed
static int field_stepped(const char *name)
{
    const unsigned int field = s_field.field;
    R2dSkeletonFieldCfg read = skeleton_read_field_read(&(SkeletonReadCfg){.state = &s_state, .field = field});
    read.text = name;
    const R2dSkeletonFieldStep step = r2d_skeleton_field_rule.stepped(&read);
    if ((step.steps == 0.0f) || !r2d_skeleton_field_rule.steps(&read))
    {
        return 0;
    }
    const int changed = field_step_put(r2d_skeleton_field_rule.owner(&read), step);
    skeleton_step_field_value_opened(&(SkeletonStepCfg){.state = &s_state,
                                                        .own_bone_length = s_bone_length,
                                                        .own_constraint = &s_constraint,
                                                        .own_event = &s_event,
                                                        .own_field = &s_field,
                                                        .own_physics = &s_physics,
                                                        .own_picks = &s_picks,
                                                        .own_sequence = &s_sequence,
                                                        .own_slider_text = s_slider_text,
                                                        .own_slot = &s_slot,
                                                        .own_split_text = s_split_text,
                                                        .own_tint = &s_tint,
                                                        .own_tree = &s_tree,
                                                        .field = field});
    return changed;
}

int r2d_skeleton_field_key(const R2dSkeletonEditorCfg *args)
{
    if (!s_field.field_open)
    {
        return 0;
    }
    const int erases = cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Backspace", .cap = 16ULL});
    const int puts = cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Enter", .cap = 16ULL}) ||
                     cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Tab", .cap = 16ULL});
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Escape", .cap = 16ULL}))
    {
        s_field.field_open = 0;
    }
    if (erases)
    {
        s_field.field_length =
            EMBED_CALL(r2d_skeleton_field_rule.erased, R2dSkeletonFieldCfg, .text = s_field.field_text,
                       .kept = s_field.field_selected ? 0u : s_field.field_length);
        s_field.field_selected = 0;
        skeleton_edit_tree_search_typed(&(SkeletonEditCfg){.state = &s_state, .own_tree = &s_tree});
        skeleton_step_replace_typed(&(SkeletonStepCfg){
            .state = &s_state, .own_picks = &s_picks, .own_replace = &s_replace, .own_tree = &s_tree});
    }
    const int changed = puts ? field_put() : field_stepped(args->name);
    return changed ? 2 : 1;
}

void r2d_skeleton_field_closed(const R2dSkeletonEditorCfg *args)
{
    skeleton_edit_field_closed_called(
        &(SkeletonEditCfg){.state = &s_state, .own_field = &s_field, .own_tree_edit = &s_tree_edit, .args = args});
}

void r2d_skeleton_loop_set(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    if ((args->at > 1u) || (editor->mode != R2D_SKELETON_EDITOR_ANIMATE) || (s_play.span.frames == 0u))
    {
        return;
    }
    unsigned int *const end = &s_play.loop_ends[args->at];
    *end = (*end == REDDO2D_NONE) ? s_play.at : REDDO2D_NONE;
}

// The filters of the Graph and of the Dopesheet, as Spine has them. Each view at the foot
// has its own mask, and the menu and the buttons act on the view on show. Each curve has the bit of its filter, or no
// bit, and then it shows at all times. While the filters are on, the Graph shows a curve only where the mask holds its
// bit. The Dopesheet shows the keys of a timeline where the mask holds the bit of one of its curves.
//
// Current tool adds the bits of the bone transform of the tool of the main toolbar. A press on a filter picks it
// alone, and with Ctrl or Shift it turns the filter in the mask. Reset puts each filter in the mask.
//
// The editor keeps the bits that the mask leaves out, so that the mask of a new editor holds each filter

unsigned int r2d_skeleton_filter_bits(const R2dSkeletonEditorCfg *args)
{
    return EMBED_CALL(r2d_skeleton_filter_row.bits, R2dSkeletonFilterRowCfg, .at = args->at);
}

void r2d_skeleton_filter_opened(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    s_graph.filter_open = !s_graph.filter_open;
}

void r2d_skeleton_filter_closed(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    s_graph.filter_open = 0;
}

void r2d_skeleton_filter_picked(const R2dSkeletonEditorCfg *args)
{
    const unsigned int bits = EMBED_CALL(r2d_skeleton_filter_bits, R2dSkeletonEditorCfg, .at = args->at);
    if (bits == 0u)
    {
        return;
    }
    // Ctrl or Shift turns the filter: it leaves where the mask holds each of its bits, and else it joins
    const unsigned int foot = skeleton_read_foot(&s_read);
    const unsigned int mask = skeleton_read_filter_mask(&(SkeletonReadCfg){.state = &s_state, .foot = foot});
    const unsigned int whole = ((mask & bits) == bits) ? (mask & ~bits) : (mask | bits);
    s_graph.filter_out[foot] = R2D_SKELETON_FILTER_ALL & ~(args->adds ? whole : bits);
    s_graph.filtering[foot] = 1;
    skeleton_editor_foot_read();
}

void r2d_skeleton_filter_turned(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    const unsigned int foot = skeleton_read_foot(&s_read);
    s_graph.filtering[foot] = !s_graph.filtering[foot];
    skeleton_editor_foot_read();
}

void r2d_skeleton_filter_reset(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    s_graph.filter_out[skeleton_read_foot(&s_read)] = 0u;
    skeleton_editor_foot_read();
}

// The arrows of the tree (skeleton_tree_fold.h). The table of the editor holds each row, and `tree_seen` lists the rows
// on show

void r2d_skeleton_tree_filter_opened(const R2dSkeletonEditorCfg *args)
{
    s_tree.tree_filter_open = args->on != 0;
}

void r2d_skeleton_tree_filter_picked(const R2dSkeletonEditorCfg *args)
{
    const unsigned int bits = args->at & R2D_SKELETON_TREE_FILTER_ALL;
    const unsigned int shows = R2D_SKELETON_TREE_FILTER_ALL & ~s_tree.tree_filter_out;
    const unsigned int whole = ((shows & bits) == bits) ? (shows & ~bits) : (shows | bits);
    s_tree.tree_filter_out = R2D_SKELETON_TREE_FILTER_ALL & ~(args->adds ? whole : bits);
    s_tree.tree_filtering = 1;
    skeleton_edit_fold_seen_listed(&(SkeletonEditCfg){.state = &s_state, .own_tree = &s_tree});
}

void r2d_skeleton_tree_filter_pressed(const R2dSkeletonEditorCfg *args)
{
    const unsigned int bits = args->at & R2D_SKELETON_TREE_FILTER_ALL;
    const unsigned int shows = R2D_SKELETON_TREE_FILTER_ALL & ~skeleton_read_tree_filter_bits(&s_read);
    s_tree.tree_filter_out =
        R2D_SKELETON_TREE_FILTER_ALL & ~(((shows & bits) != 0u) ? (shows & ~bits) : (shows | bits));
    s_tree.tree_filtering = 1;
    skeleton_edit_fold_seen_listed(&(SkeletonEditCfg){.state = &s_state, .own_tree = &s_tree});
}

void r2d_skeleton_tree_filter_turned(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    s_tree.tree_filtering = !s_tree.tree_filtering;
    skeleton_edit_fold_seen_listed(&(SkeletonEditCfg){.state = &s_state, .own_tree = &s_tree});
}

void r2d_skeleton_tree_filter_reset(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    s_tree.tree_filter_out = 0u;
    s_tree.search_filters = 0;
    skeleton_edit_fold_seen_listed(&(SkeletonEditCfg){.state = &s_state, .own_tree = &s_tree});
}

void r2d_skeleton_tree_filter_searched(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    s_tree.search_filters = !(s_tree.tree_filtering && s_tree.search_filters);
    s_tree.tree_filtering |= s_tree.search_filters;
    skeleton_read_tree_matches_opened(&s_read);
    skeleton_edit_fold_seen_listed(&(SkeletonEditCfg){.state = &s_state, .own_tree = &s_tree});
}

// The text search of the tree, as Spine has it. The text matches a part of a name without case. `*` in it is any
// characters and `?` is any one character, and `\` before one of them, before `/` or before itself takes the character
// itself. A text with `/` at both ends is a regular expression. A group and a row of Draw Order never match

void r2d_skeleton_search_cleared(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    s_field.field_open = s_field.field_open && (s_field.field != R2D_SKELETON_FIELD_SEARCH);
    s_tree.search_text[0] = '\0';
    s_tree.search_length = 0ULL;
    skeleton_edit_tree_searched(&(SkeletonEditCfg){.state = &s_state, .own_tree = &s_tree});
    skeleton_edit_fold_seen_listed(&(SkeletonEditCfg){.state = &s_state, .own_tree = &s_tree});
}

unsigned int r2d_skeleton_search_stepped(const R2dSkeletonEditorCfg *args)
{
    return EMBED_CALL(r2d_skeleton_tree_search.stepped, R2dSkeletonTreeSearchCfg, .rows_read = s_tree.tree,
                      .rows = s_tree.rows, .at = skeleton_call_tree_row_one(&(SkeletonCallCfg){.state = &s_state}),
                      .forward = args->on);
}

void r2d_skeleton_fold_turned(const R2dSkeletonEditorCfg *args)
{
    EMBED_CALL(r2d_skeleton_tree_fold.turned, R2dSkeletonTreeFoldCfg, .rows_out = s_tree.tree, .count = s_tree.rows,
               .at = args->at, .every = args->every);
    skeleton_edit_fold_seen_listed(&(SkeletonEditCfg){.state = &s_state, .own_tree = &s_tree});
}

void r2d_skeleton_fold_put(const R2dSkeletonEditorCfg *args)
{
    (void)skeleton_editor_tree_followed();
    skeleton_step_picks_states(&(SkeletonStepCfg){.state = &s_state, .own_picks = &s_picks, .own_tree = &s_tree});
    skeleton_edit_constraint_picks_states(&(SkeletonEditCfg){.state = &s_state});
    EMBED_CALL(r2d_skeleton_tree_fold.chosen, R2dSkeletonTreeFoldCfg, .rows_out = s_tree.tree, .count = s_tree.rows,
               .at = skeleton_call_tree_row_one(&(SkeletonCallCfg){.state = &s_state}),
               .among = skeleton_read_tree_rows_among(&s_read), .every = args->every,
               .closing = (args->on != 0) ? 1u : 0u);
    skeleton_edit_fold_seen_listed(&(SkeletonEditCfg){.state = &s_state, .own_tree = &s_tree});
}

unsigned int r2d_skeleton_fold_stepped(const R2dSkeletonEditorCfg *args)
{
    return skeleton_call_fold_stepped_called(&(SkeletonCallCfg){.state = &s_state, .args_read = args});
}

unsigned int r2d_skeleton_fold_revealed(const R2dSkeletonEditorCfg *args)
{
    return skeleton_edit_fold_revealed_called(&(SkeletonEditCfg){.state = &s_state, .own_tree = &s_tree, .args = args});
}

// The Graph of the skeleton editor, as Spine shows it beside the Dopesheet. The Graph shows
// the curves of each selected bone, or of each bone with no selection. Lock keeps the bones on show while the selection
// changes.
//
// Its rows are the overview, then each bone, then each curve of each timeline of the bone. The events and the draw
// order with keys come last. A property has one name and one dot for its curves (skeleton_graph_row.h).
//
// A curve with a set dot shows in the plot. A new record sets the dot of each of its properties. With each bone on
// show, the dots of the first bone alone stay set where more than R2D_SKELETON_GRAPH_FEW bones show. The set dots stay
// as the whole name of their record and their timeline. A dot thus keeps its state where the text moves its record.
//
// The Graph reads the text at each new sheet, at each change of the text, and at each move of the cursor to another
// line. The rows and the keys of the Dopesheet go first into temporary cells, and the curves into others. Then each
// goes into the tables of the editor at the frames of the skeleton, and the cells go back

static void skeleton_editor_graph_made(const Reddo2dSkeleton *skeleton)
{
    s_graph.graph_rows = 0u;
    s_graph.graph_key_count = 0u;
    s_graph.graph_point_count = 0u;
    const int graph = (s_graph.tab == R2D_SKELETON_EDITOR_GRAPH) || skeleton_read_synced(&s_read);
    const unsigned int animation =
        graph ? skeleton_read_animation_found(&(SkeletonReadCfg){.state = &s_state, .skeleton = skeleton})
              : REDDO2D_NONE;
    if (animation == REDDO2D_NONE)
    {
        return;
    }
    // The places of the bones are in the order of their index, and so sorted. A selection of the draw order alone keeps
    // each bone
    const int changed = skeleton_work_row_set_followed(&(SkeletonWorkCfg){
        .state = &s_state, .own_row_sets = &s_row_sets, .skeleton = skeleton, .foot = R2D_SKELETON_EDITOR_GRAPH});
    const R2dSkeletonRowPlaces *const placed = &s_row_sets.places[R2D_SKELETON_EDITOR_GRAPH];
    const int each = placed->count == 0u;
    unsigned int places[REDDO2D_BONES];
    const unsigned int bones = (skeleton->count.bones < REDDO2D_BONES) ? skeleton->count.bones : REDDO2D_BONES;
    for (unsigned int at = 0u; at < bones; at += 1u)
    {
        places[at] = REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, at);
    }
    const R2dSkeletonCurvesCount count = EMBED_CALL(
        r2d_skeleton_curves.made, R2dSkeletonCurvesCfg, .skeleton_read = skeleton, .animation = animation,
        .places = each ? places : placed->places, .places_count = each ? bones : placed->count,
        .ranks_read = placed->ranks,
        .filter = skeleton_read_filter_read(&(SkeletonReadCfg){.state = &s_state, .foot = R2D_SKELETON_EDITOR_GRAPH}),
        .key_kept = skeleton_editor_active_kept, .sheet_rows = R2D_SKELETON_EDITOR_SHEET_ROWS,
        .sheet_keys = R2D_SKELETON_EDITOR_SHEET_KEYS, .rows_out = s_graph.graph, .keys_out = s_graph.graph_keys,
        .points_out = s_graph.graph_points, .owner = g_skeleton_owner);
    s_graph.graph_rows = count.rows;
    s_graph.graph_key_count = count.keys;
    s_graph.graph_point_count = count.points;
    if (changed)
    {
        skeleton_edit_graph_dots_begun(
            &(SkeletonEditCfg){.state = &s_state, .own_graph = &s_graph, .records = count.records, .each = each});
    }
    skeleton_edit_graph_dots_read(&(SkeletonEditCfg){.state = &s_state, .own_graph = &s_graph});
    skeleton_edit_graph_selected(&(SkeletonEditCfg){.state = &s_state, .own_graph = &s_graph});
    skeleton_edit_store_matched(&(SkeletonEditCfg){.state = &s_state, .own_graph = &s_graph});
    // the first row on show is a row with a name
    s_graph.graph_first =
        (s_graph.graph_first < s_graph.graph_rows)
            ? EMBED_CALL(r2d_skeleton_graph_row.stepped, R2dSkeletonGraphRowCfg, .rows = s_graph.graph,
                         .count = s_graph.graph_rows, .at = s_graph.graph_first)
            : 0u;
    // the plot stays under the pointer while a drag of keys holds it
    if (!skeleton_read_curve_held(&s_read) && !skeleton_read_favor_held(&s_read) &&
        (s_graph.graph_auto || changed || (s_graph.plot[2] <= 0.0f)))
    {
        skeleton_edit_graph_fitted(&(SkeletonEditCfg){.state = &s_state, .own_graph = &s_graph, .selected = 0});
    }
}

static void graph_used(const Reddo2dSkeleton *skeleton, void *context)
{
    skeleton_work_row_sets_chosen(&(SkeletonWorkCfg){.state = &s_state,
                                                     .own_row_sets = &s_row_sets,
                                                     .skeleton = skeleton,
                                                     .nodes_read = (const SkeletonRowNodes *)context});
    skeleton_editor_graph_made(skeleton);
}

static void skeleton_editor_graph_read(void)
{
    // while Sync is on, the read of the Dopesheet makes the Graph first, and then its own rows
    if (skeleton_read_synced(&s_read))
    {
        skeleton_editor_sheet_read();
        return;
    }
    s_graph.graph_rows = 0u;
    s_graph.graph_key_count = 0u;
    s_graph.graph_point_count = 0u;
    if ((s_graph.tab == R2D_SKELETON_EDITOR_GRAPH) && (s_play.span.frames != 0u))
    {
        skeleton_step_row_sets_read(
            &(SkeletonStepCfg){.state = &s_state, .own_picks = &s_picks, .own_tree = &s_tree, .use = graph_used});
    }
}

// The X and Y handles of Translate, Scale and Shear in the viewport, as in Spine. They stand
// at the origin of the selection, along the axes that the tool counts along. Those are the picked axes for Translate,
// and the axes of the bone or the attachment for Scale and Shear.
//
// A drag of a handle of Translate or Scale keeps the pointer on the line of the handle. Thus the tool changes one axis
// alone, for each thing of the selection. A press on a handle of Shear takes the axis of the handle, and the drag turns
// that axis

int r2d_skeleton_handle_pressed(const R2dSkeletonEditorCfg *args)
{
    return skeleton_call_handle_pressed_called(
        &(SkeletonCallCfg){.state = &s_state, .own_handles = &s_handles, .own_origin = &s_origin, .args_read = args});
}

void r2d_skeleton_handle_pointed(const R2dSkeletonEditorCfg *args)
{
    s_handles.pointed = args->at;
}

// The visibility dots of the bones and the slots in the tree, as in Spine. A press on a dot
// hides the bone or the attachments of the `slot` in the viewport. A press of the right button takes each row under it
// too. Ctrl+H shows them all again.
//
// The dots change the viewport alone. The text keeps no trace of them, no key holds them, and the bake shows each
// attachment. A hidden bone still moves the bones under it, and its keys stay in the Dopesheet. The rows of the tree
// hold the state of each dot over a read of the text (skeleton_editor.c)

_Static_assert((REDDO2D_SLOTS % 64u) == 0u, "skeleton_editor.c: the bits of the slots fill whole words");

void r2d_skeleton_hide_turned(const R2dSkeletonEditorCfg *args)
{
    skeleton_act_hide_turned_called(
        &(SkeletonActCfg){.state = &s_state, .own_hidden = &s_hidden, .own_tree = &s_tree, .args = args});
}

void r2d_skeleton_hide_none(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    EMBED_CALL(r2d_skeleton_tree_fold.undotted, R2dSkeletonTreeFoldCfg, .rows_out = s_tree.tree,
               .count = s_tree.rows);
    skeleton_edit_hidden_read(&(SkeletonEditCfg){.state = &s_state, .own_hidden = &s_hidden, .own_tree = &s_tree});
    skeleton_editor_frame_read();
}

// Inherit of the bones in animate mode, as Spine keys it. A press on a check there is a
// change that no key holds, and the viewport shows it. Auto Key keys it at once, and K keys it with the other changes.
//
// The row of Inherit has a key button in animate mode, which keys what each selected bone inherits. The button shows
// red where a key stands at the frame on show, orange where a change waits for a key, and green else.
//
// A read of the Dopesheet gives the `inherit` keys of the active animation. What a bone inherits at a frame comes from
// its last key up to that frame, or else from its setup pose

// The edits of the keys of the Dopesheet, as Spine does them. The selection holds the lines of
// the statements of its keys, sorted. A key of each row with a line of the selection stands selected.
//
// A drag of keys takes the body of the active animation once, at its start. Each move writes the body again from that
// take. Thus a move does not add to the round of the move before it. A delete takes the body and writes it once

static void skeleton_editor_selection_sorted(void)
{
    s_key_picks.selections = EMBED_CALL(r2d_skeleton_sorted.lines, R2dSkeletonSortedCfg, .dst = s_key_picks.selection,
                                    .count = s_key_picks.selections, .owner = g_skeleton_owner);
    for (unsigned int at = 0u; at < s_dopesheet.key_count; at += 1u)
    {
        // a search gives 1 or 0
        s_dopesheet.keys[at].selected = (unsigned int)skeleton_read_key_selected(
            &(SkeletonReadCfg){.state = &s_state, .line = s_dopesheet.keys[at].line});
    }
    skeleton_edit_graph_selected(&(SkeletonEditCfg){.state = &s_state, .own_graph = &s_graph});
}

unsigned long long r2d_skeleton_sheet_keyed(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_sheet_keyed_called(&(SkeletonStepCfg){.state = &s_state,
                                                               .own_dopesheet = &s_dopesheet,
                                                               .own_key_picks = &s_key_picks,
                                                               .own_keys_under = s_keys_under,
                                                               .own_play = &s_play,
                                                               .own_playback = &s_playback,
                                                               .args = args});
}

void r2d_skeleton_sheet_all(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    R2dSkeletonSheetPickCfg pick =
        skeleton_read_keys_pick_read(&(SkeletonReadCfg){.state = &s_state, .at = s_key_picks.anchor});
    pick.lines_out = s_key_picks.selection;
    s_key_picks.selections = r2d_skeleton_sheet_pick.all(&pick);
    s_dopesheet.sheet_box_count = 0u;
    skeleton_editor_selection_sorted();
}

void r2d_skeleton_sheet_boxed(const R2dSkeletonEditorCfg *args)
{
    skeleton_step_sheet_boxed_called(&(SkeletonStepCfg){
        .state = &s_state, .own_dopesheet = &s_dopesheet, .own_key_picks = &s_key_picks, .args = args});
}

int r2d_skeleton_sheet_held(const R2dSkeletonEditorCfg *args)
{
    return skeleton_call_sheet_held_called(&(SkeletonCallCfg){.state = &s_state,
                                                              .own_keys_take = &s_keys_take,
                                                              .own_offset_kept = &s_offset_kept,
                                                              .own_sheet_drag = &s_sheet_drag,
                                                              .args_read = args});
}

int r2d_skeleton_sheet_swept(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_sheet_swept_called(&(SkeletonStepCfg){.state = &s_state,
                                                               .own_box_edge = &s_box_edge,
                                                               .own_dopesheet = &s_dopesheet,
                                                               .own_key_picks = &s_key_picks,
                                                               .own_keys_take = &s_keys_take,
                                                               .own_sheet_drag = &s_sheet_drag,
                                                               .args = args});
}

int r2d_skeleton_sheet_deleted(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_sheet_deleted_called(&(SkeletonStepCfg){.state = &s_state,
                                                                 .own_dopesheet = &s_dopesheet,
                                                                 .own_key_picks = &s_key_picks,
                                                                 .own_keys_take = &s_keys_take,
                                                                 .own_keys_under = s_keys_under,
                                                                 .own_sheet_drag = &s_sheet_drag,
                                                                 .args = args});
}

// Add to Skin and Remove of Spine, for the bones and the constraints of the active skin.
//
// A press on a bone or a constraint in the tree picks it. Add to Skin puts its chain in a list of the active skin, and
// the bone or the constraint takes `skin true`. The mode of Add to Skin then stays on. Each press on a bone or a
// constraint adds it too, until a second press of Add to Skin, Space or Escape.
//
// A bone or a constraint under a skin shows Remove. Remove takes its chain out of that skin. Where no other skin names
// it, it loses its key `skin` too. The writes of one press undo as one step.
//
// A press on the skin icon of a bone or a constraint opens each skin that names it, and picks it under each of them.
// Remove then takes it out of each of those skins, as Spine does

int r2d_skeleton_tree_skinned(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_tree_skinned_called(
        &(SkeletonStepCfg){.state = &s_state, .own_picks = &s_picks, .own_tree = &s_tree, .args = args});
}

unsigned int r2d_skeleton_editor_skin_row(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_skin_row_called(
        &(SkeletonStepCfg){.state = &s_state, .own_picked = &s_picked, .own_tree = &s_tree, .args = args});
}

int r2d_skeleton_editor_skin_added(const R2dSkeletonEditorCfg *args)
{
    const int ends = s_picked.skin_adding;
    s_picked.skin_adding = !ends;
    return ends ? 0 : skeleton_act_link_written(&(SkeletonActCfg){.state = &s_state, .key = args->key, .adds = 1});
}

int r2d_skeleton_editor_skin_linked(const R2dSkeletonEditorCfg *args)
{
    return (s_picked.skin_adding && !s_picked.link_under)
               ? skeleton_act_link_written(&(SkeletonActCfg){.state = &s_state, .key = args->key, .adds = 1})
               : 0;
}

int r2d_skeleton_editor_skin_removed(const R2dSkeletonEditorCfg *args)
{
    return s_picked.link_under
               ? skeleton_act_link_written(&(SkeletonActCfg){.state = &s_state, .key = args->key, .adds = 0})
               : 0;
}

// Mesh of Spine for the picked attachment of the tree, in setup mode. It turns a region into a
// mesh with a vertex in each corner, and a mesh back into its region (edit_mesh.c). Each change is one step of undo,
// and the attachment stays the pick.
//
// A region can leave out its size, and its image then gives it. The last bake of the file holds the size of each image

unsigned int r2d_skeleton_mesh_turned(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_mesh_turned_called(&(SkeletonStepCfg){.state = &s_state,
                                                               .own_ghosts = &s_ghosts,
                                                               .own_physics = &s_physics,
                                                               .own_shape = &s_shape,
                                                               .own_wires = &s_wires,
                                                               .args = args});
}

// The gray lines of Edit Mesh. With Deformed on, a vertex stops at the side of the
// image, and the viewport does not show that side. While a drag holds a vertex near a side, the side shows as a gray
// line, as in Spine.
//
// The mesh can bend the image. Thus the line follows the triangle at the vertex, and it is exact at the vertex

// Edit Mesh of Spine, the edit mode of the picked mesh in setup mode. It holds the mesh of
// the text, and it writes each change of a tool into the text (skeleton_editor.c).
//
// With Deformed off, the viewport shows the whole image with no deformation, and each vertex at its place on the image.
// The image is that of a mesh with a vertex in each corner. The pose bake of the editor thus reads the text with that
// mesh in place of the picked one. The place of the image in the frame stays while the mode is on.
//
// With Deformed on, the viewport shows the mesh as it looks outside of the edit mode. Each triangle then maps a place
// of the frame to its place on the image. Dim makes the image of the mesh faint, and Isolate shows no other attachment

static int skeleton_editor_mesh_changed(int (*change)(const Reddo2dEditCfg *args), const Reddo2dEditCfg *args,
                                        unsigned int drag)
{
    return skeleton_act_mesh_changed(&(SkeletonActCfg){.state = &s_state,
                                                       .own_mesh_made = &s_mesh_made,
                                                       .own_mesh_text = &s_mesh_text,
                                                       .own_physics = &s_physics,
                                                       .own_mesh_edit = &s_skeleton_mesh,
                                                       .own_tree = &s_tree,
                                                       .own_weights_kept = &s_weights_kept,
                                                       .own_weights_made = &s_weights_made,
                                                       .own_weights_other = &s_weights_other,
                                                       .change_out = change,
                                                       .args_read = args,
                                                       .drag = drag});
}

void r2d_skeleton_mesh_edited(const R2dSkeletonEditorCfg *args)
{
    skeleton_step_mesh_edited_called(&(SkeletonStepCfg){.state = &s_state,
                                                        .own_physics = &s_physics,
                                                        .own_shape = &s_shape,
                                                        .own_mesh_edit = &s_skeleton_mesh,
                                                        .args = args});
}

// A mesh outside of Edit Mesh. The viewport draws the edges and the vertices of the
// selected mesh, and of each mesh with Wireframe on. The tools of the toolbar work on a selected mesh as they work on a
// path (skeleton_editor.c).
//
// A mesh has vertices alone, and its rotation and its scale are for the user, as in Spine. Rotate and Scale on the
// whole mesh move its vertices and change `rotation`, `scaleX` and `scaleY` of its statement. Freeze takes the three
// keys out, and the vertices stay

int r2d_skeleton_vertices_emptied(const R2dSkeletonEditorCfg *args)
{
    return skeleton_edit_vertices_emptied_called(
        &(SkeletonEditCfg){.state = &s_state, .own_shape = &s_shape, .args = args});
}

// the change `change` of the statement of the picked mesh of the tree. 1 where the text changed
static int mesh_head_changed(const char *key, unsigned int change)
{
    return skeleton_act_mesh_head_changed(&(SkeletonActCfg){.state = &s_state,
                                                            .own_vertex_drag = &s_vertex_drag,
                                                            .own_vertex_write = &s_vertex_write,
                                                            .key = key,
                                                            .change = change});
}

int r2d_skeleton_mesh_frozen(const R2dSkeletonEditorCfg *args)
{
    return mesh_head_changed(args->key, R2D_SKELETON_MESH_FREEZES);
}

int r2d_skeleton_mesh_wired(const R2dSkeletonEditorCfg *args)
{
    return mesh_head_changed(args->key, R2D_SKELETON_MESH_WIRES);
}

int r2d_skeleton_mesh_inherited(const R2dSkeletonEditorCfg *args)
{
    return mesh_head_changed(args->key, R2D_SKELETON_MESH_INHERITS);
}

// The tools of Edit Mesh of Spine. Modify moves the selected vertices on the image.
// Create puts a new vertex at a press, and a drag from a vertex makes a manual edge. Delete deletes vertices and manual
// edges. A double press on a vertex deletes it with each tool, and a right press changes the tool.
//
// An edge follows the pointer, and the release writes it. It ends at the vertex under the pointer, or at a new vertex.
// Shift takes no vertex, and keeps the edge level or upright.
//
// New makes a hull from the places that the user presses. The mesh of the text stays until the hull closes, by a press
// on its first vertex or on New again

int r2d_skeleton_mesh_picked(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_mesh_picked_called(&(SkeletonStepCfg){.state = &s_state,
                                                               .own_mesh_made = &s_mesh_made,
                                                               .own_mesh_text = &s_mesh_text,
                                                               .own_physics = &s_physics,
                                                               .own_mesh_edit = &s_skeleton_mesh,
                                                               .own_tree = &s_tree,
                                                               .own_viewport = &s_viewport,
                                                               .own_weights_kept = &s_weights_kept,
                                                               .own_weights_made = &s_weights_made,
                                                               .own_weights_other = &s_weights_other,
                                                               .args = args});
}

int r2d_skeleton_mesh_reset(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    const Reddo2dEditCfg none = {.mesh_read = NULL};
    return skeleton_editor_mesh_changed(reddo2d_edit_mesh.reset, &none, VIEW_DRAG_NONE);
}

void r2d_skeleton_mesh_switched(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    if (s_skeleton_mesh.drawing)
    {
        skeleton_step_mesh_drawing_put(
            &(SkeletonStepCfg){.state = &s_state, .own_mesh_edit = &s_skeleton_mesh, .drawing = 0});
        return;
    }
    s_skeleton_mesh.tool =
        (s_skeleton_mesh.tool >= R2D_SKELETON_MESH_DELETE) ? R2D_SKELETON_MESH_MODIFY : (s_skeleton_mesh.tool + 1u);
}

int r2d_skeleton_mesh_deleted(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    return (skeleton_read_mesh_editing(&s_read) != 0u) && !s_skeleton_mesh.drawing &&
           skeleton_step_mesh_vertices_deleted(&(SkeletonStepCfg){.state = &s_state,
                                                                  .own_mesh_made = &s_mesh_made,
                                                                  .own_mesh_text = &s_mesh_text,
                                                                  .own_physics = &s_physics,
                                                                  .own_mesh_edit = &s_skeleton_mesh,
                                                                  .own_tree = &s_tree,
                                                                  .own_weights_kept = &s_weights_kept,
                                                                  .own_weights_made = &s_weights_made,
                                                                  .own_weights_other = &s_weights_other,
                                                                  .vertex = REDDO2D_NONE});
}

unsigned int r2d_skeleton_mesh_pressed(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_mesh_pressed_called(&(SkeletonStepCfg){.state = &s_state,
                                                                .own_mesh_made = &s_mesh_made,
                                                                .own_mesh_text = &s_mesh_text,
                                                                .own_physics = &s_physics,
                                                                .own_mesh_edit = &s_skeleton_mesh,
                                                                .own_toast = &s_toast,
                                                                .own_tree = &s_tree,
                                                                .own_weights_kept = &s_weights_kept,
                                                                .own_weights_made = &s_weights_made,
                                                                .own_weights_other = &s_weights_other,
                                                                .args = args});
}

// A new vertex at the end of the edge, and the edge from the vertex of `args` to it. The shares of the vertices are
// those that the new vertex gives, as an edge changes no vertex
static int mesh_edge_drawn(const Reddo2dEditCfg *args)
{
    unsigned int made = 0u;
    Reddo2dEditCfg step = *args;
    step.mesh_out = &s_mesh_step;
    step.lines_out = &made;
    if (!reddo2d_edit_mesh.vertex_made(&step))
    {
        return 0;
    }
    step = *args;
    step.mesh_read = &s_mesh_step;
    // a new vertex of the hull moves each vertex after it on by one place
    step.vertex = args->vertex + ((args->vertex >= made) ? 1u : 0u);
    step.vertex_to = made;
    if (reddo2d_edit_mesh.edge_made(&step))
    {
        return 1;
    }
    // two vertices that follow each other on the hull have their edge already, and the vertex stays
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->mesh_out, .src = &s_mesh_step, .bytes = sizeof(Reddo2dEditMesh));
    return 1;
}

static void skeleton_editor_mesh_released(void)
{
    SkeletonMeshEdit *const edit = &s_skeleton_mesh;
    const unsigned int drag = edit->drag;
    const int moved = edit->moved;
    int written = edit->written;
    edit->drag = SKELETON_MESH_DRAG_NONE;
    edit->moved = 0;
    edit->written = 0;
    const int ends = (drag == SKELETON_MESH_DRAG_EDGE) && moved && (edit->target != edit->vertex);
    if (ends)
    {
        const int joins = edit->target != REDDO2D_NONE;
        float image[2] = {0.0f, 0.0f};
        (void)skeleton_read_mesh_image_at(&(SkeletonReadCfg){
            .state = &s_state, .mesh = &edit->mesh, .x = edit->end[0], .y = edit->end[1], .image_out = image});
        const Reddo2dEditCfg edits = {
            .vertex = edit->vertex, .vertex_to = edit->target, .x = image[0], .y = image[1], .grip = edit->grip};
        // the vertex of the press and its edge undo as one step
        const int made = skeleton_editor_mesh_changed(joins ? reddo2d_edit_mesh.edge_made : mesh_edge_drawn, &edits,
                                                      written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN);
        written = written || made;
        skeleton_work_mesh_picks_put(&(SkeletonWorkCfg){
            .state = &s_state, .own_mesh_edit = &s_skeleton_mesh, .vertex = made ? REDDO2D_NONE : edit->vertex});
    }
    if (written)
    {
        // the rows after the mesh take their new lines
        skeleton_editor_tree_read();
    }
}

// Trace of Edit Mesh of Spine. Trace makes the hull of the mesh from the pixels of its
// image, and shows its settings. Each change of a setting makes the hull again, and a drag of a setting is one step of
// undo. Refresh makes another hull with the same settings.
//
// The pixels come from the pose bake of the editor, which holds the image of each mesh (skeleton_editor.c)

int r2d_skeleton_mesh_traced(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_mesh_traced_called(&(SkeletonStepCfg){.state = &s_state,
                                                               .own_mesh_made = &s_mesh_made,
                                                               .own_mesh_text = &s_mesh_text,
                                                               .own_physics = &s_physics,
                                                               .own_mesh_edit = &s_skeleton_mesh,
                                                               .own_tree = &s_tree,
                                                               .own_viewport = &s_viewport,
                                                               .own_weights_kept = &s_weights_kept,
                                                               .own_weights_made = &s_weights_made,
                                                               .own_weights_other = &s_weights_other,
                                                               .args = args});
}

int r2d_skeleton_mesh_valued(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_mesh_valued_called(&(SkeletonStepCfg){.state = &s_state,
                                                               .own_mesh_made = &s_mesh_made,
                                                               .own_mesh_text = &s_mesh_text,
                                                               .own_physics = &s_physics,
                                                               .own_mesh_edit = &s_skeleton_mesh,
                                                               .own_tree = &s_tree,
                                                               .own_viewport = &s_viewport,
                                                               .own_weights_kept = &s_weights_kept,
                                                               .own_weights_made = &s_weights_made,
                                                               .own_weights_other = &s_weights_other,
                                                               .args = args});
}

// Offset of Spine in a drag of keys. Ctrl and Alt in the drag move the selected keys inside
// the loop range (dopesheet_offset.c). Where the range has no two ends, they move inside the loop of the animation. The
// editor keeps the keys of the take at the press. Each move starts from them again, and thus a move adds a key at the
// loop once at most

// The viewport options of Spine. Bones, images and the other attachments each have three
// options: selection, visibility and name tags. An image is a region or a mesh.
//
// With selection off, a press or a box in the viewport passes over the kind, and the tree still selects it. With
// visibility off, the viewport shows none of the kind but the selection. A hidden bone still takes a press, and it
// shows while the pointer is on it. The options change the viewport alone, and the text keeps no trace of them.
//
// A name tag stands at the middle of its bone or attachment. Its number is the row of the tree with the name

_Static_assert((R2D_SKELETON_OPTION_COLUMNS == 3u) && (R2D_SKELETON_OPTION_SELECT == 0u) &&
                   (R2D_SKELETON_OPTION_SHOW == 1u) && (R2D_SKELETON_OPTION_KINDS == 3u),
               "skeleton_editor.c: OPTIONS_FIRST has the bits of selection and visibility of each kind");

void r2d_skeleton_options_turned(const R2dSkeletonEditorCfg *args)
{
    if (args->at >= (R2D_SKELETON_OPTION_KINDS * R2D_SKELETON_OPTION_COLUMNS))
    {
        return;
    }
    s_options_turned ^= 1u << args->at;
    // the frame on show draws again with the images or with none
    skeleton_editor_frame_read();
}

static unsigned long long skeleton_editor_bone_hovered(void)
{
    const int hidden = !skeleton_read_option_on(
        &(SkeletonReadCfg){.state = &s_state, .kind = R2D_SKELETON_OPTION_BONES, .column = R2D_SKELETON_OPTION_SHOW});
    const R2dSkeletonEditorCfg *const pointer = hidden ? skeleton_read_bone_pointer(&s_read) : NULL;
    return (pointer != NULL) ? r2d_skeleton_editor_press(pointer) : 0ULL;
}

// The origin of Rotate and Scale on the vertices of the selection, as in Spine. A crosshair
// shows it. It stands at the centroid of the vertices that the tool takes, and a drag of the crosshair moves it. The
// drag snaps to the vertices of the selection. A circle shows round the crosshair where a press takes it.
//
// A moved origin belongs to its selection. Another selection, a drag of the vertices and Translate each put the origin
// back at the centroid

// The Mesh Tools of Spine. The soft selection takes the vertices near the selected ones along with a change, each by
// its share (edit.h). It works on the vertices of a mesh, a path, a `boundingbox` and a clip, and on their weights.
//
// The shares belong to the places at the press. Thus they stay as they are while a drag or a stroke goes on, and the
// viewport shows the shares that the change has

void r2d_skeleton_soft_checked(const R2dSkeletonEditorCfg *args)
{
    s_soft.checks ^= (args->at < R2D_SKELETON_SOFT_CHECKS) ? (1u << args->at) : 0u;
}

void r2d_skeleton_soft_slid(const R2dSkeletonEditorCfg *args)
{
    skeleton_step_soft_slid_called(&(SkeletonStepCfg){.state = &s_state, .own_soft = &s_soft, .args = args});
}

int r2d_skeleton_origin_pressed(const R2dSkeletonEditorCfg *args)
{
    s_origin.held =
        skeleton_work_origin_reached(&(SkeletonWorkCfg){.state = &s_state, .own_origin = &s_origin, .args = args});
    return s_origin.held;
}

void r2d_skeleton_origin_pointed(const R2dSkeletonEditorCfg *args)
{
    s_origin.pointed =
        (args->at != 0u) &&
        skeleton_work_origin_reached(&(SkeletonWorkCfg){.state = &s_state, .own_origin = &s_origin, .args = args});
}

// Set Parent of Spine for an attachment. A press on an attachment in the tree picks it, and
// Set Parent shows under the tree while a skin is active. Set Parent then takes the next press in the tree.
//
// A press on a skin placeholder moves the attachment into the active skin for that placeholder (edit_parent.c). A press
// on the attachment under a placeholder does the same, and the old attachment goes. A region then takes the transform
// of the old region. The change is one step of undo, and it ends the mode. A press on another row changes nothing, and
// the mode stays.
//
// New Skin Placeholder stands beside Set Parent. It moves the attachment into the active skin for a new placeholder

void r2d_skeleton_parent_turned(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    const int on = skeleton_read_parenting(&s_read) || skeleton_read_slot_parenting(&s_read) ||
                   skeleton_read_bone_parenting(&s_read) || skeleton_read_image_parenting(&s_read);
    s_picked.parenting =
        !on && (skeleton_read_parent_shown(&s_read) || skeleton_read_attachment_parents(&s_read) ||
                skeleton_read_slot_parents(&s_read) || skeleton_read_bone_parents(&s_read) ||
                skeleton_read_image_parents(&s_read));
}

// An attachment that goes to another `slot`, or to a new `slot` on a bone. It keeps its place in the world. The `slot`
// shows it where it shows nothing else, and the old `slot` shows it no longer.
//
// The run of the attachment at its place in the world, in `skeleton`. A linked mesh has its vertices in its parent
static void attachment_parent_placed(const Reddo2dSkeleton *skeleton, void *context)
{
    R2dSkeletonAttachmentMove *const read = (R2dSkeletonAttachmentMove *)context;
    const unsigned int at = EMBED_CALL(reddo2d_skeleton_line.found, Reddo2dSkeletonLineCfg, .skeleton_read = skeleton,
                                       .kind = REDDO2D_LINE_ATTACHMENT, .line = read->line);
    const unsigned int bone = skeleton->slots[read->slot].bone;
    if ((at == REDDO2D_NONE) || (bone == read->rode))
    {
        return;
    }
    const Reddo2dAttachment *const own = &skeleton->attachments[at];
    SlotParentRead placed = {.run = read->run,
                             .bone = bone,
                             .line = read->line,
                             .options = REDDO2D_COMPENSATE_IMAGES | REDDO2D_COMPENSATE_ALONE,
                             .attachment = (own->type == REDDO2D_ATTACHMENT_LINKEDMESH) ? own->parent : at};
    for (unsigned int slot = 0u; slot < skeleton->count.slots; slot += 1u)
    {
        placed.rode[slot] = (slot == read->slot) ? read->rode : skeleton->slots[slot].bone;
    }
    skeleton_call_slot_parent_placed(&(SkeletonCallCfg){.state = &s_state,
                                                        .own_bone_set = &s_bone_set,
                                                        .own_physics = &s_physics,
                                                        .own_slot_vertices = &s_slot_vertices,
                                                        .skeleton = skeleton,
                                                        .context = &placed});
    read->run = placed.run;
}

unsigned int r2d_skeleton_parent_attachment_put(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    if ((editor->mode != R2D_SKELETON_EDITOR_SETUP) || !skeleton_read_attachment_held(&s_read) ||
        (args->at >= s_tree.rows))
    {
        return 0u;
    }
    const unsigned int kind = s_tree.tree[args->at].kind;
    if ((kind == REDDO2D_TREE_PLACEHOLDER) || (kind == REDDO2D_TREE_VACANT))
    {
        return skeleton_read_skinned(&s_read)
                   ? skeleton_edit_parent_moved(&(SkeletonEditCfg){
                         .state = &s_state, .own_picked = &s_picked, .key = args->key, .row = args->at})
                   : 0u;
    }
    const int renews = kind == REDDO2D_TREE_BONE;
    if (!renews && (kind != REDDO2D_TREE_SLOT) && (kind != REDDO2D_TREE_DRAWN))
    {
        return 0u;
    }
    R2dSkeletonAttachmentMove read = {.line = s_tree.tree[s_picked.attachment_row].line,
                                      .bone = renews ? s_tree.tree[args->at].bone : REDDO2D_NONE,
                                      .slot = renews ? REDDO2D_NONE : s_tree.tree_places[args->at]};
    if (renews)
    {
        const unsigned int slotted =
            skeleton_act_attachment_parent_put(&(SkeletonActCfg){.state = &s_state,
                                                                 .key = args->key,
                                                                 .use = r2d_skeleton_attachment_change_goes_slotted,
                                                                 .read_out = &read,
                                                                 .joins = 0});
        if (slotted == 0u)
        {
            return 0u;
        }
        // the new `slot` stands before the skins, and thus the attachment goes down by a line
        read.line += 1u;
    }
    const unsigned int moved =
        skeleton_act_attachment_parent_put(&(SkeletonActCfg){.state = &s_state,
                                                             .key = args->key,
                                                             .use = r2d_skeleton_attachment_change_goes_moved,
                                                             .read_out = &read,
                                                             .joins = renews});
    if (moved == 0u)
    {
        return 0u;
    }
    read.line = moved;
    const unsigned int placed = skeleton_act_attachment_parent_put(&(SkeletonActCfg){
        .state = &s_state, .key = args->key, .use = attachment_parent_placed, .read_out = &read, .joins = 1});
    read.line = (placed != 0u) ? placed : read.line;
    (void)skeleton_act_attachment_parent_put(&(SkeletonActCfg){.state = &s_state,
                                                               .key = args->key,
                                                               .use = r2d_skeleton_attachment_change_goes_shown,
                                                               .read_out = &read,
                                                               .joins = 1});
    (void)skeleton_act_attachment_parent_put(&(SkeletonActCfg){.state = &s_state,
                                                               .key = args->key,
                                                               .use = r2d_skeleton_attachment_change_goes_hidden,
                                                               .read_out = &read,
                                                               .joins = 1});
    s_picked.parenting = 0;
    s_picked.attachment_row = REDDO2D_NONE;
    skeleton_work_cursor_placed(&(SkeletonWorkCfg){.state = &s_state, .key = args->key, .line_u64 = read.line});
    skeleton_editor_tree_read();
    return read.line;
}

unsigned int r2d_skeleton_parent_made(const R2dSkeletonEditorCfg *args)
{
    return skeleton_read_parent_shown(&s_read)
               ? skeleton_edit_parent_moved(&(SkeletonEditCfg){
                     .state = &s_state, .own_picked = &s_picked, .key = args->key, .row = REDDO2D_NONE})
               : 0u;
}

unsigned int r2d_skeleton_parent_put(const R2dSkeletonEditorCfg *args)
{
    if (skeleton_read_image_parenting(&s_read))
    {
        return skeleton_step_files_dropped_called(&(SkeletonStepCfg){.state = &s_state,
                                                                     .own_ghosts = &s_ghosts,
                                                                     .own_physics = &s_physics,
                                                                     .own_picks = &s_picks,
                                                                     .own_shape = &s_shape,
                                                                     .own_tree = &s_tree,
                                                                     .own_wires = &s_wires,
                                                                     .args = args});
    }
    if (skeleton_read_slot_parenting(&s_read))
    {
        return skeleton_step_parent_slots_put_called(&(SkeletonStepCfg){.state = &s_state,
                                                                        .own_bone_set = &s_bone_set,
                                                                        .own_constraint_picks = &s_constraint_picks,
                                                                        .own_physics = &s_physics,
                                                                        .own_picked = &s_picked,
                                                                        .own_picks = &s_picks,
                                                                        .own_slot_vertices = &s_slot_vertices,
                                                                        .own_tree = &s_tree,
                                                                        .args = args});
    }
    if (skeleton_read_bone_parenting(&s_read))
    {
        return skeleton_step_parent_bone_put_called(&(SkeletonStepCfg){.state = &s_state,
                                                                       .own_parent_count = &s_parent_count,
                                                                       .own_parent_names = s_parent_names,
                                                                       .own_physics = &s_physics,
                                                                       .own_picked = &s_picked,
                                                                       .own_picks = &s_picks,
                                                                       .args = args});
    }
    if (!skeleton_read_parenting(&s_read) || (args->at >= s_tree.rows))
    {
        return 0u;
    }
    const unsigned int kind = s_tree.tree[args->at].kind;
    if ((kind == REDDO2D_TREE_BONE) || (kind == REDDO2D_TREE_SLOT) || (kind == REDDO2D_TREE_DRAWN))
    {
        return r2d_skeleton_parent_attachment_put(args);
    }
    // the attachments of each skin follow their placeholder, and those of the skin `default` follow their `slot`
    unsigned int above = args->at;
    while ((above > 0u) &&
           ((s_tree.tree[above].kind == REDDO2D_TREE_ATTACHMENT) || (s_tree.tree[above].kind == REDDO2D_TREE_VACANT)))
    {
        above -= 1u;
    }
    const int under = (kind == REDDO2D_TREE_ATTACHMENT) && (s_tree.tree[above].kind == REDDO2D_TREE_PLACEHOLDER);
    if (!skeleton_read_skinned(&s_read) ||
        ((kind != REDDO2D_TREE_PLACEHOLDER) && (kind != REDDO2D_TREE_VACANT) && !under))
    {
        return 0u;
    }
    return skeleton_edit_parent_moved(
        &(SkeletonEditCfg){.state = &s_state, .own_picked = &s_picked, .key = args->key, .row = args->at});
}

void r2d_skeleton_files_lit(const R2dSkeletonEditorCfg *args)
{
    skeleton_step_files_lit_called(
        &(SkeletonStepCfg){.state = &s_state, .own_picked = &s_picked, .own_tree = &s_tree, .args = args});
}

unsigned int r2d_skeleton_files_dropped(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_files_dropped_called(&(SkeletonStepCfg){.state = &s_state,
                                                                 .own_ghosts = &s_ghosts,
                                                                 .own_physics = &s_physics,
                                                                 .own_picks = &s_picks,
                                                                 .own_shape = &s_shape,
                                                                 .own_tree = &s_tree,
                                                                 .own_wires = &s_wires,
                                                                 .args = args});
}

unsigned int r2d_skeleton_files_placed(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_files_images_dropped(&(SkeletonStepCfg){.state = &s_state,
                                                                 .own_ghosts = &s_ghosts,
                                                                 .own_physics = &s_physics,
                                                                 .own_picks = &s_picks,
                                                                 .own_shape = &s_shape,
                                                                 .own_tree = &s_tree,
                                                                 .own_wires = &s_wires,
                                                                 .key = args->key,
                                                                 .row = REDDO2D_NONE,
                                                                 .x = args->x,
                                                                 .y = args->y});
}

// Edit Path of Spine in the skeleton editor, with `Edit Bounding Box` and `Edit Clipping`. It
// goes on from the properties of the selection in setup mode, and Space, Escape or the same button turn it off. A
// polygon takes one vertex where a path takes a knot.
//
// The Create tool puts a new knot on a curve where a press finds no vertex, and the new knot then follows the pointer.
// The Delete tool deletes the knot of a pressed vertex, with its handles, and so does a double press with Create. A
// press on a vertex selects it, and its drag moves it as outside Edit Path. A right press changes the tool.
//
// A press that finds no vertex and no curve begins a box. At the release, the vertices of the path in the box become
// the selection, or join it with Ctrl. Each edit writes the block of the path and its deform keys as one run

// What the read of a press found. It found no vertex and no curve, or a vertex. Or it put a new knot, deleted a knot,
// or met a path that refuses the delete
#define PATHS_FOUND_NONE 0u

void r2d_skeleton_paths_turned(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const int can = (s_shape.shape != 0u) && (editor->mode == R2D_SKELETON_EDITOR_SETUP);
    s_shape.path_editing = !s_shape.path_editing && can;
    s_shape.path_tool = R2D_SKELETON_PATH_CREATE;
    skeleton_work_paths_new_ended(&(SkeletonWorkCfg){.state = &s_state, .own_new = &s_new});
}

void r2d_skeleton_paths_picked(const R2dSkeletonEditorCfg *args)
{
    skeleton_act_paths_picked_called(&(SkeletonActCfg){
        .state = &s_state, .own_new = &s_new, .own_physics = &s_physics, .own_shape = &s_shape, .args = args});
}

void r2d_skeleton_paths_switched(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    s_shape.path_tool =
        (s_shape.path_tool == R2D_SKELETON_PATH_CREATE) ? R2D_SKELETON_PATH_DELETE : R2D_SKELETON_PATH_CREATE;
    skeleton_work_paths_new_ended(&(SkeletonWorkCfg){.state = &s_state, .own_new = &s_new});
}

unsigned int r2d_skeleton_paths_pressed(const R2dSkeletonEditorCfg *args)
{
    return skeleton_act_paths_pressed_called(&(SkeletonActCfg){.state = &s_state,
                                                               .own_new = &s_new,
                                                               .own_paths_made = &s_paths_made,
                                                               .own_paths_sources = s_paths_sources,
                                                               .own_paths_taken = &s_paths_taken,
                                                               .own_physics = &s_physics,
                                                               .own_region_drag = &s_region_drag,
                                                               .own_shape = &s_shape,
                                                               .own_soft = &s_soft,
                                                               .own_transforms_order = &s_transforms_order,
                                                               .own_vertex_drag = &s_vertex_drag,
                                                               .args = args});
}

// The New tool of Edit Path in Spine. New deletes each vertex of the path, and each press
// then puts a knot after the last knot. A drag from the press pulls the handles of the new knot. A press on the first
// knot closes the path, and the tool goes back to Create.
//
// A path has two knots at least. Thus the first knot stays in the editor, and the viewport draws it from there. From
// the second knot on, each knot writes the block of the path again, open until the close. Each knot and its drag undo
// as one step.
//
// A polygon has three vertices at least, and each press puts one. A press on a vertex holds it for a drag, and a double
// press deletes it. A press on the first of three vertices or more ends New

// The selection of the bones and the attachments, as Spine selects more than one thing. The
// selection holds one bit for each bone, in the order of the skeleton, and one for each `slot` whose attachment is in
// it. It holds while the bones of the text keep their count. It holds while the cursor of the text stays at the line of
// the last change of the selection too. A move of the cursor to another statement ends the selection, and the bone of
// the cursor alone stays lit.
//
// A press on a bone outside the selection makes the bone the whole selection, and a press on a selected bone keeps the
// selection. Ctrl puts the bone into the selection or out of it.
//
// A box selects each bone whose origin lies in it at the release, and each attachment whose outline meets it. With
// Ctrl, they join the selection. A drag with Ctrl that begins on a bone or an attachment is a box too

unsigned long long r2d_skeleton_bones_picked(const R2dSkeletonEditorCfg *args)
{
    return skeleton_act_bones_picked_called(&(SkeletonActCfg){.state = &s_state, .own_picks = &s_picks, .args = args});
}

void r2d_skeleton_bones_cleared(const R2dSkeletonEditorCfg *args)
{
    skeleton_step_bones_cleared_called(&(SkeletonStepCfg){
        .state = &s_state, .own_picks = &s_picks, .own_shape = &s_shape, .own_tree = &s_tree, .args = args});
}

// Several rows of the tree as the selection, of each kind, as in Spine. Ctrl with a press puts a row into the selection
// or out of it. Shift with a press selects each row from the lead row to the row of the press.
//
// The picks of the bones have a bit for each bone, and for each attachment that its `slot` shows. The picks of the
// constraints have a bit for each constraint. A row of each other kind has `taken`, which stays over a read of the text
// by the identity of the row. The cursor of the text stands on the lead row, which shows its properties

unsigned int r2d_skeleton_tree_added(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_tree_added_called(&(SkeletonStepCfg){.state = &s_state,
                                                              .own_constraint_picks = &s_constraint_picks,
                                                              .own_field = &s_field,
                                                              .own_picks = &s_picks,
                                                              .own_tree = &s_tree,
                                                              .own_tree_edit = &s_tree_edit,
                                                              .args = args});
}

unsigned int r2d_skeleton_tree_ranged(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_tree_ranged_called(&(SkeletonStepCfg){.state = &s_state,
                                                               .own_constraint_picks = &s_constraint_picks,
                                                               .own_field = &s_field,
                                                               .own_picks = &s_picks,
                                                               .own_tree = &s_tree,
                                                               .own_tree_edit = &s_tree_edit,
                                                               .args = args});
}

unsigned int r2d_skeleton_tree_gathered(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_tree_gathered_called(&(SkeletonStepCfg){.state = &s_state,
                                                                 .own_constraint_picks = &s_constraint_picks,
                                                                 .own_field = &s_field,
                                                                 .own_picks = &s_picks,
                                                                 .own_tree = &s_tree,
                                                                 .own_tree_edit = &s_tree_edit,
                                                                 .args = args});
}

// Find and replace of Spine over the names of the nodes, or over the paths of the images. Each change of the pane finds
// the matches again from the text of the view (skeleton_replace.c)

void r2d_skeleton_picture_pointed(const R2dSkeletonEditorCfg *args)
{
    skeleton_act_picture_pointed_called(&(SkeletonActCfg){.state = &s_state, .own_picture = &s_picture, .args = args});
}

int r2d_skeleton_picture_asked(const R2dSkeletonEditorCfg *args)
{
    const int answer = skeleton_act_picture_asked_called(
        &(SkeletonActCfg){.state = &s_state, .own_picture = &s_picture, .args = args});
    return answer;
}

void r2d_skeleton_replace_opened(const R2dSkeletonEditorCfg *args)
{
    s_replace.open = args->on != 0;
    s_field.field_open = s_field.field_open && !skeleton_read_replace_fielded(&s_read);
    if (s_replace.open)
    {
        skeleton_call_replace_missing_found(&(SkeletonCallCfg){.state = &s_state, .own_replace = &s_replace});
        skeleton_step_replace_found(&(SkeletonStepCfg){
            .state = &s_state, .own_picks = &s_picks, .own_replace = &s_replace, .own_tree = &s_tree, .fresh = 1});
        skeleton_step_field_opened_called(
            &(SkeletonStepCfg){.state = &s_state,
                               .own_bone_length = s_bone_length,
                               .own_constraint = &s_constraint,
                               .own_event = &s_event,
                               .own_field = &s_field,
                               .own_physics = &s_physics,
                               .own_picks = &s_picks,
                               .own_sequence = &s_sequence,
                               .own_slider_text = s_slider_text,
                               .own_slot = &s_slot,
                               .own_split_text = s_split_text,
                               .own_tint = &s_tint,
                               .own_tree = &s_tree,
                               .args = &(R2dSkeletonEditorCfg){.at = R2D_SKELETON_FIELD_FIND}});
    }
}

void r2d_skeleton_replace_turned(const R2dSkeletonEditorCfg *args)
{
    s_replace.settings.options ^= 1u << (args->at % R2D_SKELETON_REPLACE_OPTIONS);
    skeleton_call_replace_missing_found(&(SkeletonCallCfg){.state = &s_state, .own_replace = &s_replace});
    skeleton_step_replace_found(&(SkeletonStepCfg){
        .state = &s_state, .own_picks = &s_picks, .own_replace = &s_replace, .own_tree = &s_tree, .fresh = 1});
}

void r2d_skeleton_replace_scoped(const R2dSkeletonEditorCfg *args)
{
    s_replace.settings.scope = args->at % R2D_SKELETON_REPLACE_SCOPES;
    skeleton_step_replace_found(&(SkeletonStepCfg){
        .state = &s_state, .own_picks = &s_picks, .own_replace = &s_replace, .own_tree = &s_tree, .fresh = 1});
}

void r2d_skeleton_replace_fielded(const R2dSkeletonEditorCfg *args)
{
    s_replace.settings.paths = args->on != 0;
    skeleton_step_replace_found(&(SkeletonStepCfg){
        .state = &s_state, .own_picks = &s_picks, .own_replace = &s_replace, .own_tree = &s_tree, .fresh = 1});
}

void r2d_skeleton_replace_typed(const R2dSkeletonEditorCfg *args)
{
    const unsigned int bit = 1u << (args->at % REDDO2D_FIND_TYPES);
    s_replace.settings.types = args->adds ? (s_replace.settings.types ^ bit) : bit;
    skeleton_step_replace_found(&(SkeletonStepCfg){
        .state = &s_state, .own_picks = &s_picks, .own_replace = &s_replace, .own_tree = &s_tree, .fresh = 1});
}

void r2d_skeleton_replace_checked(const R2dSkeletonEditorCfg *args)
{
    skeleton_step_replace_checked_called(&(SkeletonStepCfg){
        .state = &s_state, .own_picks = &s_picks, .own_replace = &s_replace, .own_tree = &s_tree, .args = args});
}

void r2d_skeleton_replace_scrolled(const R2dSkeletonEditorCfg *args)
{
    // the matches are a few thousand at most, and so are the rows of one turn
    const long long first = (long long)s_replace.matches.first + (long long)args->rows;
    s_replace.matches.first = (first > 0) ? (unsigned int)first : 0u;
    skeleton_step_replace_found(&(SkeletonStepCfg){
        .state = &s_state, .own_picks = &s_picks, .own_replace = &s_replace, .own_tree = &s_tree, .fresh = 0});
}

unsigned int r2d_skeleton_replace_selected(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_replace_selected_called(&(SkeletonStepCfg){.state = &s_state,
                                                                    .own_constraint_picks = &s_constraint_picks,
                                                                    .own_field = &s_field,
                                                                    .own_picks = &s_picks,
                                                                    .own_tree = &s_tree,
                                                                    .own_tree_edit = &s_tree_edit,
                                                                    .args = args});
}

int r2d_skeleton_replace_put(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_replace_put_called(&(SkeletonStepCfg){.state = &s_state,
                                                               .own_ghosts = &s_ghosts,
                                                               .own_physics = &s_physics,
                                                               .own_picks = &s_picks,
                                                               .own_replace = &s_replace,
                                                               .own_rows_staying = &s_rows_staying,
                                                               .own_shape = &s_shape,
                                                               .own_tree = &s_tree,
                                                               .own_wires = &s_wires,
                                                               .args = args});
}

unsigned int r2d_skeleton_tree_linked(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_tree_linked_called(&(SkeletonStepCfg){.state = &s_state,
                                                               .own_constraint_picks = &s_constraint_picks,
                                                               .own_field = &s_field,
                                                               .own_picks = &s_picks,
                                                               .own_tree = &s_tree,
                                                               .own_tree_edit = &s_tree_edit,
                                                               .args = args});
}

void r2d_skeleton_tree_deselected(const R2dSkeletonEditorCfg *args)
{
    skeleton_step_tree_deselected_called(&(SkeletonStepCfg){.state = &s_state,
                                                            .own_picked = &s_picked,
                                                            .own_picks = &s_picks,
                                                            .own_shape = &s_shape,
                                                            .own_tree = &s_tree,
                                                            .args = args});
}

void r2d_skeleton_bones_boxed(const R2dSkeletonEditorCfg *args)
{
    skeleton_step_bones_boxed_called(&(SkeletonStepCfg){.state = &s_state, .own_picks = &s_picks, .args = args});
}

int r2d_skeleton_bones_swept(const R2dSkeletonEditorCfg *args)
{
    if (!s_picks.bone_boxing)
    {
        return 0;
    }
    s_picks.bone_box[2] = args->x;
    s_picks.bone_box[3] = args->y;
    return 1;
}

// The mode of the skeleton editor, its active animation, and the play of that animation. The
// frame on show counts from the first frame of the animation. A play moves it on at the end of the time of each frame,
// as the bake gives that time. A play that reaches an end goes round where the loop is on, and stops where it is off

// The Playback view of Spine. Timeline FPS changes the fps of the text, and each key stays on its frame. Speed is the
// speed of the play alone, and the text does not hold it.
//
// With Interpolated on, the play shows a pose of the text at each step of a display, between the frames too. With it
// off, the play shows the frames alone. With Stepped on, each key holds up to the next one

// the place `part` parts after the frame `at` put on show, with no play. The changes that no key holds go with a new
// place
static void position_put(unsigned int at, unsigned int part)
{
    skeleton_act_position_put(
        &(SkeletonActCfg){.state = &s_state, .own_play = &s_play, .own_playback = &s_playback, .at = at, .part = part});
}

void r2d_skeleton_playback_slid(const R2dSkeletonEditorCfg *args)
{
    skeleton_call_playback_slid_called(
        &(SkeletonCallCfg){.state = &s_state, .own_playback = &s_playback, .args_read = args});
}

void r2d_skeleton_playback_checked(const R2dSkeletonEditorCfg *args)
{
    // a check past the table changes nothing
    s_playback.checks ^= (args->at < R2D_SKELETON_PLAYBACK_CHECKS) ? (1u << args->at) : 0u;
    s_playback.part = 0.0f;
    skeleton_editor_frame_read();
}

int r2d_skeleton_playback_released(const R2dSkeletonEditorCfg *args)
{
    const int answer = skeleton_act_playback_released_called(
        &(SkeletonActCfg){.state = &s_state, .own_playback = &s_playback, .args = args});
    return answer;
}

// The new animation made the active one, where the sheet has its frames. 1 where it is, or 0
static int play_new_found(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    if ((s_play.animation_new[0] == '\0') || (editor->head.refusal_length != 0u))
    {
        return 0;
    }
    unsigned int ordinal = 0u;
    const unsigned int row =
        TREE_FOUND(r2d_skeleton_tree_find.animation, .name = s_play.animation_new, .ordinal_out = &ordinal);
    R2dSheetSpan span = {0};
    const int framed = (row < s_tree.rows) &&
                       EMBED_CALL(r2d_sheets.span, CliServersSheetsCfg, .path = editor->path, .puts = editor->head.puts,
                                  .at = ordinal, .span_out = &span) &&
                       EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = span.name, .other = s_play.animation_new,
                                  .cap = REDDO2D_CHAIN_BYTES);
    if (!framed)
    {
        return 0;
    }
    s_play.animation_new[0] = '\0';
    return r2d_skeleton_editor_animated(&(R2dSkeletonEditorCfg){.at = row});
}

static void skeleton_editor_span_found(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    if (play_new_found())
    {
        return;
    }
    // a text that the bake refuses keeps the active animation for the next text that bakes
    if ((s_play.span.frames == 0u) || (editor->head.refusal_length != 0u))
    {
        return;
    }
    char name[REDDO2D_CHAIN_BYTES];
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = name, .src = s_play.span.name, .cap = REDDO2D_CHAIN_BYTES);
    unsigned int ordinal = 0u;
    const unsigned int row = TREE_FOUND(r2d_skeleton_tree_find.animation, .name = name, .ordinal_out = &ordinal);
    skeleton_act_play_span_read(
        &(SkeletonActCfg){.state = &s_state, .own_play = &s_play, .at = (row < s_tree.rows) ? ordinal : REDDO2D_NONE});
    const int kept = (s_play.span.frames != 0u) && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_play.span.name,
                                                               .other = name, .cap = REDDO2D_CHAIN_BYTES);
    s_play.span = kept ? s_play.span : (R2dSheetSpan){0};
    s_play.playing = kept ? s_play.playing : 0;
    s_play.loop_ends[0] = kept ? s_play.loop_ends[0] : REDDO2D_NONE;
    s_play.loop_ends[1] = kept ? s_play.loop_ends[1] : REDDO2D_NONE;
    s_play.at = kept ? s_play.at : 0u;
    s_playback.part = kept ? s_playback.part : 0.0f;
}

unsigned long long r2d_skeleton_editor_deadline_ms(const R2dSkeletonEditorCfg *args)
{
    return skeleton_call_deadline_ms_called(&(SkeletonCallCfg){.state = &s_state, .args_read = args});
}

void r2d_skeleton_editor_moded(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const int animate = args->mode == R2D_SKELETON_EDITOR_ANIMATE;
    editor->mode = animate ? R2D_SKELETON_EDITOR_ANIMATE : R2D_SKELETON_EDITOR_SETUP;
    s_play.playing = animate ? s_play.playing : 0;
    // animate mode makes no bone, and the tool before Create takes over
    s_tools.tool = (animate && (s_tools.tool == R2D_SKELETON_TOOL_CREATE)) ? s_tools.tool_last : s_tools.tool;
    if (animate && (s_play.span.frames == 0u))
    {
        skeleton_act_play_span_read(&(SkeletonActCfg){
            .state = &s_state, .own_play = &s_play, .at = (editor->head.spans != 0u) ? 0u : REDDO2D_NONE});
        s_play.at = 0u;
        s_playback.part = 0.0f;
        skeleton_editor_sheet_read();
    }
    skeleton_editor_frame_read();
}

int r2d_skeleton_editor_animated(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    if ((args->at >= s_tree.rows) || (s_tree.tree[args->at].kind != REDDO2D_TREE_ANIMATION))
    {
        return 0;
    }
    skeleton_act_play_span_read(
        &(SkeletonActCfg){.state = &s_state, .own_play = &s_play, .at = s_tree.tree_places[args->at]});
    s_play.loop_ends[0] = REDDO2D_NONE;
    s_play.loop_ends[1] = REDDO2D_NONE;
    skeleton_editor_changes_cleared();
    skeleton_editor_sheet_read();
    editor->mode = R2D_SKELETON_EDITOR_ANIMATE;
    position_put(0u, 0u);
    return s_play.span.frames != 0u;
}

int r2d_skeleton_editor_played(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_played_called(&(SkeletonStepCfg){.state = &s_state,
                                                          .own_dopesheet = &s_dopesheet,
                                                          .own_event = &s_event,
                                                          .own_physics = &s_physics,
                                                          .own_play = &s_play,
                                                          .own_playback = &s_playback,
                                                          .args = args});
}

// The calls of the Graph of the skeleton editor, and the box of its plot. The box holds the
// frame at its left, the value at its foot, the frames across it and the values up it. Frame fits the box to the
// curves, Auto fits it at each read, and the wheel zooms it round a place. A right drag pans the box, and Alt with a
// right drag zooms each axis of it apart

void r2d_skeleton_graph_tabbed(const R2dSkeletonEditorCfg *args)
{
    s_graph.tab =
        (args->at == R2D_SKELETON_EDITOR_GRAPH) ? R2D_SKELETON_EDITOR_GRAPH : R2D_SKELETON_EDITOR_DOPESHEET;
    // while Sync is on, the foot holds each view, and a change of the tab changes no rows
    if (!skeleton_read_synced(&s_read))
    {
        skeleton_editor_graph_read();
    }
}

void r2d_skeleton_graph_dotted(const R2dSkeletonEditorCfg *args)
{
    skeleton_act_graph_dotted_called(&(SkeletonActCfg){.state = &s_state, .own_graph = &s_graph, .args = args});
}

void r2d_skeleton_graph_framed(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    skeleton_edit_graph_fitted(&(SkeletonEditCfg){.state = &s_state, .own_graph = &s_graph, .selected = 1});
}

void r2d_skeleton_graph_before(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    // a quarter of the frames on show more stands before frame 0, and Auto goes off so that no fit takes it away
    s_graph.plot[0] -= s_graph.plot[2] * 0.25f;
    s_graph.graph_auto = 0;
}

void r2d_skeleton_graph_automatic(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    s_graph.graph_auto = !s_graph.graph_auto;
    if (s_graph.graph_auto)
    {
        skeleton_edit_graph_fitted(&(SkeletonEditCfg){.state = &s_state, .own_graph = &s_graph, .selected = 0});
    }
}

void r2d_skeleton_graph_axis_turned(const R2dSkeletonEditorCfg *args)
{
    // the bit of the axis, 0 for no such axis
    const unsigned int axis = (args->at < 2u) ? (1u << args->at) : 0u;
    const unsigned int off = s_graph.graph_axes_off ^ axis;
    s_graph.graph_axes_off = (off == R2D_SKELETON_GRAPH_AXES) ? s_graph.graph_axes_off : off;
}

void r2d_skeleton_graph_snapping_turned(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    s_graph.graph_snap_off = !s_graph.graph_snap_off;
}

void r2d_skeleton_graph_handle_moded(const R2dSkeletonEditorCfg *args)
{
    s_graph.graph_shape = (args->at < 2u) ? args->at : s_graph.graph_shape;
}

void r2d_skeleton_graph_zoomed(const R2dSkeletonEditorCfg *args)
{
    float *const plot = s_graph.plot;
    EMBED_CALL(r2d_skeleton_plot.zoomed, R2dSkeletonPlotCfg, .box_read = plot, .box_out = plot, .frame = args->x,
               .value = args->y, .turns = args->rows);
}

void r2d_skeleton_graph_scrolled(const R2dSkeletonEditorCfg *args)
{
    const unsigned int last = (s_graph.graph_rows != 0u) ? (s_graph.graph_rows - 1u) : 0u;
    s_graph.graph_first = (args->at < last) ? args->at : last;
}

void r2d_skeleton_graph_held(const R2dSkeletonEditorCfg *args)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_graph.plot_held, .src = s_graph.plot, .bytes = sizeof(s_graph.plot));
    s_graph.plot_pressed[0] = args->x;
    s_graph.plot_pressed[1] = args->y;
    s_graph.rows_pressed = args->row_place;
    s_graph.graph_first_held = s_graph.graph_first;
    s_graph.rows_hold = args->on != 0;
    s_graph.plot_hold = args->on == 0;
}

int r2d_skeleton_graph_panned(const R2dSkeletonEditorCfg *args)
{
    return skeleton_act_graph_dragged(&(SkeletonActCfg){
        .state = &s_state, .own_graph = &s_graph, .args = args, .moved_out = r2d_skeleton_plot.panned});
}

int r2d_skeleton_graph_stretched(const R2dSkeletonEditorCfg *args)
{
    return skeleton_act_graph_dragged(&(SkeletonActCfg){
        .state = &s_state, .own_graph = &s_graph, .args = args, .moved_out = r2d_skeleton_plot.stretched});
}

void r2d_skeleton_graph_boxed(const R2dSkeletonEditorCfg *args)
{
    skeleton_step_graph_boxed_called(
        &(SkeletonStepCfg){.state = &s_state, .own_graph = &s_graph, .own_key_picks = &s_key_picks, .args = args});
}

// The pose of animate mode and its keys, as Spine keys a pose. A drag of a bone in animate mode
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
// body once (skeleton_editor.c)

static void skeleton_editor_changes_cleared(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_changes.changed, .val = 0u, .bytes = sizeof(s_changes.changed));
    s_changes.change_count = 0u;
    s_changes.change_serial += 1ULL;
    skeleton_work_deform_cleared(&(SkeletonWorkCfg){.state = &s_state, .own_deform = &s_deform});
    skeleton_work_visible_cleared(&(SkeletonWorkCfg){.state = &s_state, .own_visible = &s_visible});
    skeleton_work_inherit_cleared(&(SkeletonWorkCfg){.state = &s_state, .own_inherit = &s_inherit});
    skeleton_work_slot_cleared(&(SkeletonWorkCfg){.state = &s_state, .own_slot = &s_slot});
    skeleton_work_drawn_cleared(&(SkeletonWorkCfg){.state = &s_state, .own_drawn = &s_drawn});
    skeleton_work_event_cleared(&(SkeletonWorkCfg){.state = &s_state, .own_event = &s_event});
    skeleton_work_constraint_cleared(&(SkeletonWorkCfg){.state = &s_state, .own_constraint = &s_constraint});
    skeleton_work_sequence_cleared(&(SkeletonWorkCfg){.state = &s_state, .own_sequence = &s_sequence});
    skeleton_edit_pose_sheet_ended(
        &(SkeletonEditCfg){.state = &s_state, .own_picture = &s_picture, .own_viewport = &s_viewport});
}

// Highlight attachments of Spine (skeleton_highlight.c). The edge of each selected image and of the image under the
// pointer stands on one layer. The pose bake paints each of these images alone, in the pose on show. The layer changes
// only where its images or the pose do.
//
// The layer is on the persistent tier, as the draw reads it between two changes

_Static_assert(R2D_SKELETON_HIGHLIGHT_WORDS == R2D_SKELETON_SLOT_WORDS,
               "skeleton_editor.c: the highlight has a bit for each slot of the selection");

// the pointer where it can take an image: on no bone, with no drag and no play. NULL for none
static const R2dSkeletonEditorCfg *highlight_pointer(void)
{
    const R2dSkeletonEditorCfg *const pointer = skeleton_read_bone_pointer(&s_read);
    const int rests = (pointer != NULL) && (s_play.playing == 0) && !skeleton_read_bone_held(&s_read);
    return (rests && (r2d_skeleton_editor_press(pointer) == 0ULL)) ? pointer : NULL;
}

static void skeleton_editor_highlight_followed(void)
{
    if (!skeleton_read_highlight_wanted(&s_read))
    {
        skeleton_work_highlight_cleared(&(SkeletonWorkCfg){.state = &s_state, .own_highlight = &s_highlight});
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_highlight.look, .val = 0, .bytes = sizeof(s_highlight.look));
        return;
    }
    const R2dSkeletonEditorCfg *const pointer = highlight_pointer();
    HighlightLook look;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &look, .val = 0, .bytes = sizeof(look));
    skeleton_call_highlight_pose_read(&(SkeletonCallCfg){.state = &s_state, .out_out_out = &look.pose});
    look.lead = skeleton_read_highlight_lead(&s_read);
    look.points = (pointer != NULL) ? 1u : 0u;
    look.point[0] = (pointer != NULL) ? pointer->x : 0.0f;
    look.point[1] = (pointer != NULL) ? pointer->y : 0.0f;
    const unsigned long long *const picks = skeleton_read_picks_held(&s_read) ? s_picks.slot_picks : NULL;
    if (picks != NULL)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = look.picks, .src = picks, .bytes = sizeof(look.picks));
    }
    if (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &look, .other = &s_highlight.look, .bytes = sizeof(look)) == 0)
    {
        return;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_highlight.look, .src = &look, .bytes = sizeof(look));
    s_highlight.hovered = REDDO2D_NONE;
    unsigned long long slots[R2D_SKELETON_SLOT_WORDS];
    const int near =
        (pointer != NULL) && EMBED_CALL(r2d_skeleton_highlight.near, R2dSkeletonHighlightCfg,
                                        .outlines_read = s_viewport.outlines, .count = s_viewport.outline_count,
                                        .places_read = s_viewport.outline_places, .x = pointer->x, .y = pointer->y);
    const int picked = EMBED_CALL(r2d_skeleton_highlight.chosen, R2dSkeletonHighlightCfg,
                                  .outlines_read = s_viewport.outlines, .count = s_viewport.outline_count, .lead = look.lead,
                                  .hovered = REDDO2D_NONE, .picks_read = picks, .slots_out = slots);
    // the pose bake opens only for an image that can show its edge
    const Reddo2dSkeleton *const skeleton = &s_viewport.pose_sheet.skeleton;
    Reddo2dPose *const pose =
        ((near || picked) &&
         skeleton_act_pose_sheet_opened(&(SkeletonActCfg){
             .state = &s_state, .own_mesh_text = &s_mesh_text, .own_physics = &s_physics, .own_viewport = &s_viewport}))
            ? skeleton_work_pose_made(
                  &(SkeletonWorkCfg){.state = &s_state, .own_physics = &s_physics, .skeleton = skeleton})
            : NULL;
    if (pose == NULL)
    {
        skeleton_work_highlight_cleared(&(SkeletonWorkCfg){.state = &s_state, .own_highlight = &s_highlight});
        return;
    }
    s_highlight.sheeted = 1;
    skeleton_read_hidden_posed(&(SkeletonReadCfg){.state = &s_state, .pose_out = pose});
    s_highlight.hovered =
        near ? skeleton_read_image_found(&(SkeletonReadCfg){
                   .state = &s_state, .skeleton = skeleton, .pose = pose, .x = pointer->x, .y = pointer->y})
             : REDDO2D_NONE;
    const int painted = skeleton_act_highlight_drawn(&(SkeletonActCfg){
        .state = &s_state, .own_highlight = &s_highlight, .own_viewport = &s_viewport, .pose_out = pose});
    g_platform_guard->buf_release(pose, g_skeleton_owner);
    // the edges drew in the pose bake, and the frame on show draws there again
    if (painted && s_viewport.posed)
    {
        s_viewport.posed = skeleton_act_pose_sheet_drawn(&(SkeletonActCfg){.state = &s_state,
                                                                           .own_highlight = &s_highlight,
                                                                           .own_physics = &s_physics,
                                                                           .own_picture = &s_picture,
                                                                           .own_picture_pixels = s_picture_pixels,
                                                                           .own_viewport = &s_viewport});
    }
}

// The `Ghosting` view of Spine. A ghost is a pose of the active animation at another time, drawn under the skeleton or
// over it. The keys of the text make a ghost, and a change that no key holds has no part in it.
//
// Frames gives a ghost at each step of frames round the frame on show, and Keys gives one at each frame with a key.
// With Anchor on, the steps of Frames count from the frame 0. With Loop on, and Repeat on, the ghosts go past the ends
// of the animation. A ghost stands off by the offsets for each frame between it and the frame on show.
//
// A ghost at a frame of the bake takes the image of that frame. Another pose goes through the pose bake of the text. A
// time between two frames needs it, and so does Stepped. An active skin, a pinned skin, a hidden `slot` and a ghost of
// some bones alone need it too.
//
// The images of the ghosts are one layer, the farthest ghost first. The layer changes only where what it shows does.
// Motion Vectors and Xray are lines, and the view draws them at the pixels of the window

_Static_assert(GHOSTS_MOST > (4u * (unsigned int)R2D_SKELETON_GHOST_FRAMES_MOST),
               "skeleton_editor.c: the ghosts have room for each frame of each section");

void r2d_skeleton_ghosts_checked(const R2dSkeletonEditorCfg *args)
{
    // Current is a check of Frames alone
    const unsigned int checks =
        (args->to == R2D_SKELETON_GHOST_FRAMES) ? R2D_SKELETON_GHOST_CHECKS : R2D_SKELETON_GHOST_CURRENT;
    if ((args->to < R2D_SKELETON_GHOST_SECTIONS) && (args->at < checks))
    {
        s_ghosts.settings.checks[args->to] ^= 1u << args->at;
        s_ghosts.serial += 1ULL;
    }
}

void r2d_skeleton_ghosts_folded(const R2dSkeletonEditorCfg *args)
{
    s_ghosts.folded ^= (args->to < R2D_SKELETON_GHOST_SECTIONS) ? (1u << args->to) : 0u;
}

void r2d_skeleton_ghosts_looked(const R2dSkeletonEditorCfg *args)
{
    if ((args->at < R2D_SKELETON_GHOST_LOOKS) && (args->to < R2D_SKELETON_GHOST_WAYS))
    {
        s_ghosts.settings.looks[args->at] = args->to;
        s_ghosts.serial += 1ULL;
    }
}

void r2d_skeleton_ghosts_slid(const R2dSkeletonEditorCfg *args)
{
    skeleton_call_ghosts_slid_called(&(SkeletonCallCfg){.state = &s_state, .own_ghosts = &s_ghosts, .args_read = args});
}

void r2d_skeleton_ghosts_optioned(const R2dSkeletonEditorCfg *args)
{
    if (args->at < R2D_SKELETON_GHOST_OPTIONS)
    {
        s_ghosts.settings.options ^= 1u << args->at;
        s_ghosts.serial += 1ULL;
    }
}

void r2d_skeleton_ghosts_buttoned(const R2dSkeletonEditorCfg *args)
{
    skeleton_edit_ghosts_buttoned_called(
        &(SkeletonEditCfg){.state = &s_state, .own_ghosts = &s_ghosts, .own_picks = &s_picks, .args = args});
}

// The Metrics view of Spine: the numbers of the pose on show (metrics.h). They count while the pane is open, and only
// where the pose, the text or the selected attachments changed. The outlines on show give the vertices. The skeleton
// comes from the open pose bake, or else from a read of the text

int r2d_skeleton_exports_ran(const R2dSkeletonEditorCfg *args)
{
    SkeletonExports exports = {.key = args->key, .again = args->on};
    (void)EMBED_CALL(
        document_key.text_each, DocumentKeyCfg, .key = args->key, .each = skeleton_call_exports_text_read_used,
        .context = &(SkeletonTextUse){.call = &(SkeletonCallCfg){.state = &s_state, .own_physics = &s_physics},
                                      .context = &exports});
    return exports.started;
}

static void skeleton_editor_changes_followed(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    const int changes = (s_changes.change_count != 0u) || skeleton_read_deform_held(&s_read) ||
                        skeleton_read_visible_held(&s_read) || skeleton_read_inherit_held(&s_read) ||
                        skeleton_read_slot_held(&s_read) || skeleton_read_drawn_held(&s_read) ||
                        skeleton_read_event_held(&s_read) || skeleton_read_constraint_held(&s_read) ||
                        skeleton_read_sequence_held(&s_read);
    const int lost = changes && ((editor->mode != R2D_SKELETON_EDITOR_ANIMATE) || (s_play.span.frames == 0u) ||
                                 (skeleton_read_place(&s_read) != s_changes.change_at));
    if (lost)
    {
        skeleton_editor_changes_cleared();
    }
    // A pose bake of an older put of the file reads the text again. With Hide viewport skin bones off, each bone is
    // active, and the pose bake shows the attachments of the skin bones
    const int posing =
        changes || skeleton_read_skinned(&s_read) || (s_skins.pins.count != 0u) ||
        skeleton_read_playback_posing(&s_read) || skeleton_call_physics_shown(&(SkeletonCallCfg){.state = &s_state}) ||
        skeleton_read_mesh_viewed(&s_read) || skeleton_read_slots_hidden(&s_read) ||
        skeleton_read_picture_viewed(&s_read) ||
        (s_tree.bones_skinned &&
         !skeleton_read_setting_on(&(SkeletonReadCfg){.state = &s_state, .at = R2D_SKELETON_SETTING_VIEWPORT_SKIN}));
    // the ghosts keep the pose bake open where they show poses that the bake does not have, and so do the edges
    const int kept = posing || skeleton_read_ghosts_posing(&s_read) || skeleton_read_highlight_posing(&s_read);
    if (!kept || ((s_viewport.posed_puts != editor->head.puts) &&
                  !skeleton_work_mesh_still(&(SkeletonWorkCfg){.state = &s_state, .own_mesh_edit = &s_skeleton_mesh})))
    {
        skeleton_edit_pose_sheet_ended(
            &(SkeletonEditCfg){.state = &s_state, .own_picture = &s_picture, .own_viewport = &s_viewport});
    }
    s_viewport.posed = s_viewport.posed && posing;
    s_viewport.posed_puts = editor->head.puts;
    if (posing)
    {
        skeleton_act_pose_bones_posed(&(SkeletonActCfg){.state = &s_state,
                                                        .own_highlight = &s_highlight,
                                                        .own_mesh_text = &s_mesh_text,
                                                        .own_physics = &s_physics,
                                                        .own_picture = &s_picture,
                                                        .own_picture_pixels = s_picture_pixels,
                                                        .own_viewport = &s_viewport});
    }
}

void r2d_skeleton_key_automatic(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    s_tools.auto_key = !s_tools.auto_key;
}

int r2d_skeleton_key_set(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_key_set_called(&(SkeletonStepCfg){.state = &s_state,
                                                           .own_changes = &s_changes,
                                                           .own_constraint = &s_constraint,
                                                           .own_deform = &s_deform,
                                                           .own_drawn = &s_drawn,
                                                           .own_event = &s_event,
                                                           .own_inherit = &s_inherit,
                                                           .own_key_picks = &s_key_picks,
                                                           .own_keys_take = &s_keys_take,
                                                           .own_physics = &s_physics,
                                                           .own_picks = &s_picks,
                                                           .own_picture = &s_picture,
                                                           .own_sequence = &s_sequence,
                                                           .own_sheet_drag = &s_sheet_drag,
                                                           .own_slot = &s_slot,
                                                           .own_viewport = &s_viewport,
                                                           .own_visible = &s_visible,
                                                           .args = args});
}

int r2d_skeleton_key_boned(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_key_boned_called(&(SkeletonStepCfg){.state = &s_state,
                                                             .own_changes = &s_changes,
                                                             .own_constraint = &s_constraint,
                                                             .own_deform = &s_deform,
                                                             .own_drawn = &s_drawn,
                                                             .own_event = &s_event,
                                                             .own_inherit = &s_inherit,
                                                             .own_key_picks = &s_key_picks,
                                                             .own_keys_take = &s_keys_take,
                                                             .own_physics = &s_physics,
                                                             .own_picture = &s_picture,
                                                             .own_sequence = &s_sequence,
                                                             .own_sheet_drag = &s_sheet_drag,
                                                             .own_slot = &s_slot,
                                                             .own_viewport = &s_viewport,
                                                             .own_visible = &s_visible,
                                                             .args = args});
}

int r2d_skeleton_key_changes(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_key_changes_called(&(SkeletonStepCfg){.state = &s_state,
                                                               .own_changes = &s_changes,
                                                               .own_constraint = &s_constraint,
                                                               .own_deform = &s_deform,
                                                               .own_drawn = &s_drawn,
                                                               .own_event = &s_event,
                                                               .own_inherit = &s_inherit,
                                                               .own_key_picks = &s_key_picks,
                                                               .own_keys_take = &s_keys_take,
                                                               .own_physics = &s_physics,
                                                               .own_picture = &s_picture,
                                                               .own_sequence = &s_sequence,
                                                               .own_sheet_drag = &s_sheet_drag,
                                                               .own_slot = &s_slot,
                                                               .own_viewport = &s_viewport,
                                                               .own_visible = &s_visible,
                                                               .args = args});
}

int r2d_skeleton_key_shown(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    return skeleton_step_key_shown(&(SkeletonStepCfg){.state = &s_state,
                                                      .own_changes = &s_changes,
                                                      .own_constraint = &s_constraint,
                                                      .own_deform = &s_deform,
                                                      .own_drawn = &s_drawn,
                                                      .own_event = &s_event,
                                                      .own_inherit = &s_inherit,
                                                      .own_key_picks = &s_key_picks,
                                                      .own_keys_take = &s_keys_take,
                                                      .own_physics = &s_physics,
                                                      .own_picture = &s_picture,
                                                      .own_pose_shown = s_pose_shown,
                                                      .own_sequence = &s_sequence,
                                                      .own_sheet_drag = &s_sheet_drag,
                                                      .own_slot = &s_slot,
                                                      .own_viewport = &s_viewport,
                                                      .own_visible = &s_visible,
                                                      .drag = VIEW_DRAG_NONE});
}

// The position handle of a path in the viewport, as in Spine. While a path is the
// selection, each path constraint with that path as its target has a handle at its position. A drag of the handle puts
// the position at the place on the path nearest to the pointer.
//
// Setup mode writes the position into the statement, and one press with its drag undoes as one step. In animate mode
// the position is a change that no key holds, which Auto Key keys at once and K keys.
//
// The handles come from a pose of the text. The read runs again only where the text, the pose on show or the selection
// is new. A playback shows no handle, as each of its frames is on show for a few milliseconds

int r2d_skeleton_position_pressed(const R2dSkeletonEditorCfg *args)
{
    return skeleton_call_position_pressed_called(&(SkeletonCallCfg){
        .state = &s_state, .own_physics = &s_physics, .own_position = &s_position, .args_read = args});
}

// The floating Preview of the skeleton editor, as the Preview view of Spine plays a
// skeleton. The pane plays the text of the view on the tracks of an animation state (state.h). A pose bake of the text
// draws each pose of the state, and the pane shows that frame. An edit of the text begins the pose bake again, and each
// track keeps its animations by their names.
//
// A press on an animation sets it on the active track, as setAnimation of Spine does. A second press empties the
// track, as setEmptyAnimation does. Speed and Alpha change the track at once. Mix, Repeat, Hold Previous and Additive
// apply to the next animation set on the track. Track 0 shows no Alpha, Hold Previous or Additive

void r2d_skeleton_preview_tracked(const R2dSkeletonEditorCfg *args)
{
    s_preview.track = (args->at < REDDO2D_TRACKS) ? args->at : s_preview.track;
}

int r2d_skeleton_preview_animated(const R2dSkeletonEditorCfg *args)
{
    return skeleton_call_preview_animated_called(
        &(SkeletonCallCfg){.state = &s_state, .own_preview = &s_preview, .args_read = args});
}

int r2d_skeleton_preview_cleared(const R2dSkeletonEditorCfg *args)
{
    SkeletonPreview *const preview = &s_preview;
    if (args->at >= REDDO2D_TRACKS)
    {
        return 0;
    }
    return EMBED_CALL(reddo2d_state.emptied, Reddo2dStateCfg, .state = &preview->state, .track = args->at,
                      .mix_duration = (double)preview->sliders[args->at][R2D_SKELETON_PREVIEW_MIX]);
}

int r2d_skeleton_preview_valued(const R2dSkeletonEditorCfg *args)
{
    return skeleton_call_preview_valued_called(
        &(SkeletonCallCfg){.state = &s_state, .own_preview = &s_preview, .args_read = args});
}

void r2d_skeleton_preview_switched(const R2dSkeletonEditorCfg *args)
{
    SkeletonPreview *const preview = &s_preview;
    // a switch past the table changes nothing
    const unsigned int bit = (args->at < R2D_SKELETON_PREVIEW_SWITCHES) ? (1u << args->at) : 0u;
    preview->switches[preview->track] ^= bit;
}

void r2d_skeleton_preview_scrolled(const R2dSkeletonEditorCfg *args)
{
    SkeletonPreview *const preview = &s_preview;
    const unsigned int count = preview->ready ? preview->sheet.skeleton.count.animations : 0u;
    // a turn of the wheel is a few rows, far inside an int
    const long long first = (long long)preview->first + (long long)args->rows;
    const long long last = (count > 0u) ? (long long)(count - 1u) : 0LL;
    // the first row lies from 0 to the last animation
    preview->first = (unsigned int)((first < 0LL) ? 0LL : ((first > last) ? last : first));
}

// The image that a press in the viewport finds, and the drag of a region attachment, as in
// Spine. A press inside the image of a region or of a mesh selects it, the last in the draw order first. The selection
// of the attachment is that of a path (skeleton_editor.c).
//
// The drag changes the place, the rotation or the scale in the statement of the region (edit_region.c). Spine keys no
// transform of a region, and thus animate mode moves none. The writes of one drag undo as one step

void r2d_skeleton_pixels_turned(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    s_tools.pixels = !s_tools.pixels;
}

// The image resize of Spine for a mesh. The statement of a mesh holds the size of its image.
// An image that the last bake found larger than that opens a pane with the question of Spine.
//
// Yes scales the texture coordinates, and so the image contents keep their size. No leaves the mesh as it is. The
// statement takes the new size with each answer, as one step of undo. The question shows in setup mode, for one mesh at
// a time, and not while Edit Mesh or the pane of Duplicate is open

unsigned int r2d_skeleton_resize_answered(const R2dSkeletonEditorCfg *args)
{
    return skeleton_act_resize_answered_called(&(SkeletonActCfg){.state = &s_state,
                                                                 .own_mesh_made = &s_mesh_made,
                                                                 .own_mesh_text = &s_mesh_text,
                                                                 .own_physics = &s_physics,
                                                                 .own_picked = &s_picked,
                                                                 .own_weights_kept = &s_weights_kept,
                                                                 .own_weights_made = &s_weights_made,
                                                                 .own_weights_other = &s_weights_other,
                                                                 .args = args});
}

// The buttons of Spine that choose the records of the Graph and of the Dopesheet. Each acts
// on the view on show at the foot. Unlocked, the Graph shows the record of the cursor of the text, or each bone where
// the cursor is on no record. The Dopesheet shows the record of its selection (skeleton_editor.c).
//
// Lock keeps the records on show while the cursor moves. Refresh shows the records of the cursor again, and the lock
// stays. Select puts the cursor on the statement of the first record on show.
//
// Ctrl+A selects each key of the curve of the last press on a key or a handle. Where the selection holds each of them,
// or no curve on show has a press, it selects each key on show

_Static_assert(R2D_SKELETON_GRAPH_KEYS <= R2D_SKELETON_EDITOR_SHEET_KEYS,
               "the selection must hold each key of the Graph");

static void skeleton_editor_foot_read(void)
{
    if (skeleton_read_foot(&s_read) == R2D_SKELETON_EDITOR_GRAPH)
    {
        skeleton_editor_graph_read();
        return;
    }
    skeleton_editor_sheet_read();
}

void r2d_skeleton_rows_locked(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    const unsigned int foot = skeleton_read_foot(&s_read);
    s_graph.locked[foot] = !s_graph.locked[foot];
    skeleton_editor_foot_read();
}

void r2d_skeleton_rows_refreshed(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    const unsigned int foot = skeleton_read_foot(&s_read);
    const int locked = s_graph.locked[foot];
    s_graph.locked[foot] = 0;
    skeleton_editor_foot_read();
    s_graph.locked[foot] = locked;
}

unsigned long long r2d_skeleton_rows_selected(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_rows_selected_called(&(SkeletonStepCfg){
        .state = &s_state, .own_picks = &s_picks, .own_row_sets = &s_row_sets, .own_tree = &s_tree, .args = args});
}

int r2d_skeleton_rows_held(const R2dSkeletonEditorCfg *args)
{
    return skeleton_call_rows_held_called(
        &(SkeletonCallCfg){.state = &s_state, .own_row_sets = &s_row_sets, .args_read = args});
}

int r2d_skeleton_rows_dragged(const R2dSkeletonEditorCfg *args)
{
    if (s_row_sets.held == REDDO2D_NONE)
    {
        return 0;
    }
    const unsigned int foot = skeleton_read_foot(&s_read);
    const R2dSkeletonFootRowCfg rows = skeleton_read_foot_rows(&s_read);
    const R2dSkeletonFootBones bones = r2d_skeleton_foot_row.bones(&rows);
    unsigned int from = 0u;
    while ((from < bones.count) && (bones.nodes[from] != s_row_sets.held))
    {
        from += 1u;
    }
    if (from >= bones.count)
    {
        return 1;
    }
    // a place in the view is a few hundred rows from the first one, and a place over the names is the first row
    const float place = arith_max_f32((float)bones.first + arith_floor_f32(args->row_place), 0.0f);
    const unsigned int to = EMBED_CALL(r2d_skeleton_row_set.landed, R2dSkeletonRowSetCfg, .nodes_count = bones.count,
                                       .starts_read = bones.starts, .from = from, .row = (unsigned int)place);
    if (to != from)
    {
        R2dSkeletonRowSet *const shown = &s_row_sets.shown[foot];
        EMBED_CALL(r2d_skeleton_row_set.moved, R2dSkeletonRowSetCfg, .rows_read = s_tree.tree,
                   .tree_places_read = s_tree.tree_places, .rows = s_tree.rows, .nodes_read = bones.nodes,
                   .nodes_count = bones.count, .from = from, .to = to, .set = shown);
        // with no lock, the rows follow the selection, and thus the selection takes the order too
        s_row_sets.chosen = s_graph.locked[foot] ? s_row_sets.chosen : *shown;
        s_row_sets.held_moved = 1;
        skeleton_editor_foot_read();
    }
    return 1;
}

unsigned int r2d_skeleton_rows_dropped(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    const int pressed = (s_row_sets.held != REDDO2D_NONE) && !s_row_sets.held_moved;
    s_row_sets.held = REDDO2D_NONE;
    return pressed ? s_row_sets.held_line : 0u;
}

void r2d_skeleton_rows_all(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    s_key_picks.selections =
        EMBED_CALL(r2d_skeleton_plot.all, R2dSkeletonPlotCfg, .rows = s_graph.graph, .rows_count = s_graph.graph_rows,
                   .keys = s_graph.graph_keys, .at = s_graph.graph_anchor, .lines_out = s_key_picks.selection);
    skeleton_editor_selection_sorted();
}

// The selection history and the selection groups of Spine. Each step of the editor compares
// the selection with the last one, and a new selection goes on the history. Page Up goes back through the history, and
// Page Down goes forward. A new selection after a step back takes the place of the later ones. Ctrl and a digit keep
// the selection as a group, and the digit alone selects the group again.
//
// A selection names the row of the tree that the cursor of the text is on, by its identity. Thus it holds while an edit
// moves the statements. The bits of the selected bones, of the
// selected attachments and of the selected vertices go with it. A step goes past a
// selection whose row is not in the tree any more

_Static_assert(sizeof(SkeletonSelect) ==
                   ((3u + R2D_SKELETON_PICK_WORDS + R2D_SKELETON_SLOT_WORDS + REDDO2D_EDIT_VERTEX_WORDS) *
                    sizeof(unsigned long long)),
               "skeleton_editor.c: a selection has no padding, and a compare of its bytes is whole");

unsigned int r2d_skeleton_select_found(const R2dSkeletonEditorCfg *args)
{
    return skeleton_call_select_found_called(
        &(SkeletonCallCfg){.state = &s_state, .own_selects = &s_selects, .args_read = args});
}

void r2d_skeleton_select_put(const R2dSkeletonEditorCfg *args)
{
    skeleton_step_select_put_called(&(SkeletonStepCfg){
        .state = &s_state, .own_picks = &s_picks, .own_selects = &s_selects, .own_shape = &s_shape, .args = args});
}

void r2d_skeleton_select_stored(const R2dSkeletonEditorCfg *args)
{
    if (args->at < R2D_SKELETON_SELECT_GROUPS)
    {
        skeleton_call_selects_read(&(SkeletonCallCfg){.state = &s_state, .select = &s_selects.groups[args->at]});
    }
}

// Separate of Spine for the bones in animate mode. With the check Translate, Scale or Shear
// on, the keys of that tool hold X and Y apart, for the active animation alone. A press changes the keys that each
// selected bone has, as one step of undo (dopesheet_separate.c). The check Alpha of a `slot` does the same for its
// color and its alpha.
//
// The keys of X and of Y in the text say that a bone has Separate on. A bone with no key of the tool has no such place
// in the text. The editor then holds the check, up to a change of the animation or of the file

int r2d_skeleton_slot_separated(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_slot_separated_called(&(SkeletonStepCfg){.state = &s_state,
                                                                  .own_key_picks = &s_key_picks,
                                                                  .own_keys_take = &s_keys_take,
                                                                  .own_separate = &s_separate,
                                                                  .args = args});
}

int r2d_skeleton_bone_keys_separated(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_bone_keys_separated_called(&(SkeletonStepCfg){.state = &s_state,
                                                                       .own_key_picks = &s_key_picks,
                                                                       .own_keys_take = &s_keys_take,
                                                                       .own_picks = &s_picks,
                                                                       .own_separate = &s_separate,
                                                                       .args = args});
}

// The sequence of the selected region, mesh or linked mesh, as the properties of Spine give
// it. Setup mode has the check Sequence, the field of the range of the numbers, and Frame. The check finds the numbered
// images in the art. The path then has no number, and it takes the number of the frame on show back as the check goes
// off.
//
// Animate mode has the key button next to the range, the seven modes, FPS and Frame. The values are those of the key
// at or before the frame on show. Frame is the place in the sequence there, and a new key goes on from it. A change
// waits for its key as a change of a constraint does. Auto Key keys it at once, and K keys it with the others.
//
// The rows are rows of the properties of a constraint (skeleton_editor.c), which gives them to the view

// Closed and Constant Speed of Spine, which turn the keys `closed` and `constantSpeed`
// of the statement of the selected path. The block of the path takes the new key in its first line as one replace

int r2d_skeleton_vertices_keyed(const R2dSkeletonEditorCfg *args)
{
    return skeleton_act_vertices_keyed_called(&(SkeletonActCfg){.state = &s_state,
                                                                .own_physics = &s_physics,
                                                                .own_shape = &s_shape,
                                                                .own_vertex_drag = &s_vertex_drag,
                                                                .own_vertex_write = &s_vertex_write,
                                                                .args = args});
}

// The Dopesheet of the skeleton editor. It reads the text of the view on show at each new
// sheet, at each pick of an animation and mode, and at each expand. The rows and keys go first into temporary cells at
// the bounds of the editor. Then each goes into the tables of the editor with the names that it shows, and the cells go
// back. The same read of the text makes the rows of the Graph (skeleton_editor.c).
//
// The expanded records stay as their whole names. A record thus keeps its state where the text moves it. Each read
// also keeps a mark of each key of a bone, for the key buttons

// The Dopesheet of the active animation of `skeleton` into temporary cells at the bounds of the editor, then into the
// tables of the editor. A full table keeps the rows and the keys that fit
static void sheet_rows_made(const Reddo2dSkeleton *skeleton, void *context)
{
    skeleton_work_row_sets_chosen(&(SkeletonWorkCfg){.state = &s_state,
                                                     .own_row_sets = &s_row_sets,
                                                     .skeleton = skeleton,
                                                     .nodes_read = (const SkeletonRowNodes *)context});
    skeleton_editor_graph_made(skeleton);
    skeleton_act_sync_found(
        &(SkeletonActCfg){.state = &s_state, .own_sync_count = &s_sync_count, .own_sync_curves = s_sync_curves});
    const unsigned int animation =
        skeleton_read_animation_found(&(SkeletonReadCfg){.state = &s_state, .skeleton = skeleton});
    if (animation == REDDO2D_NONE)
    {
        return;
    }
    unsigned int places[R2D_SKELETON_EDITOR_EXPANDED];
    const unsigned int expansions = skeleton_work_sheet_places_found(
        &(SkeletonWorkCfg){.state = &s_state, .skeleton = skeleton, .places_out = places});
    skeleton_edit_sheet_target_found(&(SkeletonEditCfg){
        .state = &s_state, .own_dopesheet = &s_dopesheet, .own_row_sets = &s_row_sets, .skeleton = skeleton});
    Reddo2dDopesheetRow *const rows = g_platform_guard->temporary_buf_alloc(
        (size_t)R2D_SKELETON_EDITOR_SHEET_ROWS * sizeof(Reddo2dDopesheetRow), g_skeleton_owner);
    Reddo2dDopesheetKey *const keys = g_platform_guard->temporary_buf_alloc(
        (size_t)R2D_SKELETON_EDITOR_SHEET_KEYS * sizeof(Reddo2dDopesheetKey), g_skeleton_owner);
    unsigned int rows_count = 0u;
    unsigned int keys_count = 0u;
    if ((rows != NULL) && (keys != NULL))
    {
        (void)EMBED_CALL(reddo2d_dopesheet.made, Reddo2dDopesheetCfg, .skeleton_read = skeleton, .animation = animation,
                         .ranks_read = s_row_sets.places[R2D_SKELETON_EDITOR_DOPESHEET].ranks, .expanded = places,
                         .expansions = expansions, .rows_out = rows, .rows_room = R2D_SKELETON_EDITOR_SHEET_ROWS,
                         .keys_out = keys, .keys_room = R2D_SKELETON_EDITOR_SHEET_KEYS, .rows_count_out = &rows_count,
                         .keys_count_out = &keys_count, .owner = g_skeleton_owner,
                         .key_kept = skeleton_editor_sheet_key_kept);
        skeleton_edit_sheet_rows_put(&(SkeletonEditCfg){.state = &s_state,
                                                        .own_dopesheet = &s_dopesheet,
                                                        .skeleton = skeleton,
                                                        .animation = animation,
                                                        .rows = rows,
                                                        .rows_count = rows_count,
                                                        .keys_read = keys,
                                                        .keys_count = keys_count});
        skeleton_edit_sheet_marks_put(&(SkeletonEditCfg){
            .state = &s_state, .own_dopesheet = &s_dopesheet, .skeleton = skeleton, .animation = animation});
        skeleton_work_visible_keys(&(SkeletonWorkCfg){
            .state = &s_state, .own_visible = &s_visible, .skeleton = skeleton, .animation = animation});
        skeleton_work_inherit_keys(&(SkeletonWorkCfg){
            .state = &s_state, .own_inherit = &s_inherit, .skeleton = skeleton, .animation = animation});
        skeleton_work_drawn_keys(
            &(SkeletonWorkCfg){.state = &s_state, .own_drawn = &s_drawn, .skeleton = skeleton, .animation = animation});
        skeleton_call_event_keys(
            &(SkeletonCallCfg){.state = &s_state, .own_event = &s_event, .skeleton = skeleton, .animation = animation});
        skeleton_work_separate_read(&(SkeletonWorkCfg){
            .state = &s_state, .own_separate = &s_separate, .skeleton = skeleton, .animation = animation});
    }
    if (keys != NULL)
    {
        g_platform_guard->buf_release(keys, g_skeleton_owner);
    }
    if (rows != NULL)
    {
        g_platform_guard->buf_release(rows, g_skeleton_owner);
    }
}

static void skeleton_editor_sheet_read(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    DocumentMarks marks;
    s_dopesheet.serial = document_marks(editor->key, &marks) ? marks.serial : 0ULL;
    s_dopesheet.sheet_rows = 0u;
    s_dopesheet.key_count = 0u;
    s_dopesheet.mark_count = 0u;
    s_dopesheet.name_count = 0u;
    s_graph.graph_rows = 0u;
    s_graph.graph_key_count = 0u;
    s_graph.graph_point_count = 0u;
    if (s_play.span.frames != 0u)
    {
        skeleton_step_row_sets_read(
            &(SkeletonStepCfg){.state = &s_state, .own_picks = &s_picks, .own_tree = &s_tree, .use = sheet_rows_made});
    }
    s_dopesheet.sheet_first = (s_dopesheet.sheet_first < s_dopesheet.sheet_rows) ? s_dopesheet.sheet_first : 0u;
}

int r2d_skeleton_sheet_framed(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_sheet_framed_called(
        &(SkeletonStepCfg){.state = &s_state, .own_play = &s_play, .own_playback = &s_playback, .args = args});
}

void r2d_skeleton_sheet_expanded(const R2dSkeletonEditorCfg *args)
{
    skeleton_act_sheet_expanded_called(
        &(SkeletonActCfg){.state = &s_state, .own_dopesheet = &s_dopesheet, .args = args});
}

void r2d_skeleton_sheet_scrolled(const R2dSkeletonEditorCfg *args)
{
    const unsigned int last = (s_dopesheet.sheet_rows != 0u) ? (s_dopesheet.sheet_rows - 1u) : 0u;
    s_dopesheet.sheet_first = (args->at < last) ? args->at : last;
}

// The records that the Dopesheet shows, as Spine chooses its bone rows. The selection
// holds the record whose statement holds the cursor of the text, as a press on a bone selects it. A cursor on the
// statement of an animation selects no record. A cursor on another line keeps the selection, as a press on a key
// keeps the selection of Spine.
//
// Unlocked, the Dopesheet shows the record of the selection alone, or each record with no selection. Lock keeps the
// record on show while the selection changes. The filters of the Dopesheet leave out each key of a timeline whose
// curves the mask leaves out (skeleton_editor.c). While Sync is on, it shows the keys of the curves on show in
// the Graph alone (skeleton_editor.c). Shift and Offset of its bar each turn on or off here

static int skeleton_editor_sheet_key_kept(const Reddo2dSkeleton *skeleton, const Reddo2dKey *key)
{
    const Reddo2dDopesheetRow row = {.kind = REDDO2D_DOPESHEET_TIMELINE,
                                     .target = key->target,
                                     .timeline = key->timeline,
                                     .attachment = REDDO2D_NONE};
    const int shown =
        EMBED_CALL(r2d_skeleton_row_set.shows, R2dSkeletonRowSetCfg, .skeleton_read = skeleton,
                   .placed_read = &s_row_sets.places[R2D_SKELETON_EDITOR_DOPESHEET], .key_read = key) &&
        skeleton_act_sync_kept(&(SkeletonActCfg){.state = &s_state, .skeleton = skeleton, .key_read = key}) &&
        skeleton_editor_active_kept(skeleton, key);
    return shown && (skeleton_work_filter_passed(&(SkeletonWorkCfg){.state = &s_state,
                                                                    .skeleton = skeleton,
                                                                    .sheet = &row,
                                                                    .value_u32 = 0u,
                                                                    .foot = R2D_SKELETON_EDITOR_DOPESHEET}) ||
                     skeleton_work_filter_passed(&(SkeletonWorkCfg){.state = &s_state,
                                                                    .skeleton = skeleton,
                                                                    .sheet = &row,
                                                                    .value_u32 = 1u,
                                                                    .foot = R2D_SKELETON_EDITOR_DOPESHEET}));
}

void r2d_skeleton_sheet_shift_turned(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    s_dopesheet.sheet_shift = !s_dopesheet.sheet_shift;
}

void r2d_skeleton_sheet_offset_turned(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    s_dopesheet.sheet_offset = !s_dopesheet.sheet_offset;
}

void r2d_skeleton_sheet_adjust_turned(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    s_dopesheet.sheet_adjust = !s_dopesheet.sheet_adjust;
}

static int skeleton_editor_rows_tracked(void)
{
    // the marks of the keys on a timeline are those of the overview of the Dopesheet
    const int sheet = (s_graph.tab == R2D_SKELETON_EDITOR_DOPESHEET) || skeleton_read_synced(&s_read) ||
                      s_panes.pane[R2D_SKELETON_PANE_TIMELINE].open || s_panes.pane[R2D_SKELETON_PANE_AUDIO].open;
    const int graph = (s_graph.tab == R2D_SKELETON_EDITOR_GRAPH) && !skeleton_read_synced(&s_read);
    if ((s_play.span.frames == 0u) ||
        !skeleton_step_row_sets_moved(&(SkeletonStepCfg){
            .state = &s_state, .own_picks = &s_picks, .own_row_sets = &s_row_sets, .own_tree = &s_tree}))
    {
        return 0;
    }
    if (sheet)
    {
        skeleton_editor_sheet_read();
    }
    if (graph)
    {
        skeleton_editor_graph_read();
    }
    return sheet || graph;
}

// The frames of the Dopesheet on show, as Spine navigates them. The view holds the
// column at its left edge and the count of columns across it. A count of 0 fits each frame and the end of the last. The
// view can show columns past the end of the animation too, where a press puts the place on show.
// Column c of the view holds the frame c.
//
// The wheel over the ruler zooms the columns round the pointer. A right drag pans the columns left and right, and the
// rows up and down. While Current is on, the columns follow the frame on show in a playback. While Sync is on, the
// frames of the plot of the Graph follow the columns. A zoom or a pan of the plot moves the columns

void r2d_skeleton_sheet_zoomed(const R2dSkeletonEditorCfg *args)
{
    R2dSkeletonSheetViewCfg read = skeleton_read_sheet_view_read(&s_read);
    read.column = args->x;
    // the wheel turns by a few rows at once, far inside the places of a float
    read.turns = (float)args->rows;
    skeleton_edit_sheet_view_put(&(SkeletonEditCfg){
        .state = &s_state, .own_dopesheet = &s_dopesheet, .view = r2d_skeleton_sheet_view.zoomed(&read)});
}

// The timeline of Spine. A press on a ruler of frames holds a scrub, and each move of it puts the frame on show under
// the pointer. The Timeline pane has the columns of the Dopesheet

int r2d_skeleton_timeline_held(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_timeline_held_called(&(SkeletonStepCfg){.state = &s_state,
                                                                 .own_play = &s_play,
                                                                 .own_playback = &s_playback,
                                                                 .own_timeline = &s_timeline,
                                                                 .args = args});
}

int r2d_skeleton_timeline_scrubbed(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_timeline_scrubbed_called(
        &(SkeletonStepCfg){.state = &s_state, .own_play = &s_play, .own_playback = &s_playback, .args = args});
}

void r2d_skeleton_timeline_slid(const R2dSkeletonEditorCfg *args)
{
    skeleton_edit_timeline_slid_called(&(SkeletonEditCfg){
        .state = &s_state, .own_dopesheet = &s_dopesheet, .own_timeline = &s_timeline, .args = args});
}

void r2d_skeleton_timeline_fitted(const R2dSkeletonEditorCfg *args)
{
    skeleton_edit_timeline_fitted_called(
        &(SkeletonEditCfg){.state = &s_state, .own_dopesheet = &s_dopesheet, .args = args});
}

void r2d_skeleton_sheet_pan_held(const R2dSkeletonEditorCfg *args)
{
    skeleton_read_sheet_viewed(&(SkeletonReadCfg){
        .state = &s_state, .from_out = &s_dopesheet.sheet_held[0], .across_out = &s_dopesheet.sheet_held[1]});
    s_dopesheet.sheet_pressed[0] = args->x;
    s_dopesheet.sheet_pressed[1] = args->y;
    s_dopesheet.sheet_first_held = s_dopesheet.sheet_first;
    s_dopesheet.sheet_hold = 1;
}

int r2d_skeleton_sheet_panned(const R2dSkeletonEditorCfg *args)
{
    if (!s_dopesheet.sheet_hold)
    {
        return 0;
    }
    const float from = s_dopesheet.sheet_held[0] - ((args->x - s_dopesheet.sheet_pressed[0]) * s_dopesheet.sheet_held[1]);
    R2dSkeletonSheetViewCfg read = skeleton_read_sheet_view_read(&s_read);
    read.view = (R2dSkeletonSheetView){.from = from, .across = s_dopesheet.sheet_held[1]};
    s_dopesheet.sheet_view[0] = r2d_skeleton_sheet_view.shown(&read).from;
    // a move of the pointer is a few hundred rows at most, far inside an int
    const int rows = (int)arith_round_f32(args->y - s_dopesheet.sheet_pressed[1]);
    const long long first = (long long)s_dopesheet.sheet_first_held - (long long)rows;
    // the first row lies between 0 and the last row, inside an unsigned int
    r2d_skeleton_sheet_scrolled(&(R2dSkeletonEditorCfg){.at = (first < 0LL) ? 0u : (unsigned int)first});
    return 1;
}

int r2d_skeleton_sheet_stretched(const R2dSkeletonEditorCfg *args)
{
    return skeleton_edit_sheet_stretched_called(
        &(SkeletonEditCfg){.state = &s_state, .own_dopesheet = &s_dopesheet, .args = args});
}

void r2d_skeleton_sheet_current_turned(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    s_dopesheet.sheet_current = !s_dopesheet.sheet_current;
}

void r2d_skeleton_sheet_setting_turned(const R2dSkeletonEditorCfg *args)
{
    skeleton_step_sheet_setting_turned_called(
        &(SkeletonStepCfg){.state = &s_state, .own_dopesheet = &s_dopesheet, .args = args});
}

void r2d_skeleton_sheet_setting_set(const R2dSkeletonEditorCfg *args)
{
    if ((args->at < R2D_SKELETON_SETTINGS) &&
        (skeleton_read_setting_on(&(SkeletonReadCfg){.state = &s_state, .at = args->at}) != (args->on != 0)))
    {
        skeleton_step_sheet_setting_turned_called(
            &(SkeletonStepCfg){.state = &s_state, .own_dopesheet = &s_dopesheet, .args = args});
    }
}

int r2d_skeleton_sheet_setting(const R2dSkeletonEditorCfg *args)
{
    return (args->at < R2D_SKELETON_SETTINGS) &&
           skeleton_read_setting_on(&(SkeletonReadCfg){.state = &s_state, .at = args->at});
}

// The active skin of the skeleton editor, as Spine sets it. Each skin in the tree has a
// visibility dot, and the skin `default` has none. A press on the dot of a skin makes it the active skin. A press on
// the dot of the active skin leaves no skin active. The tree shows the attachments of the active skin under their
// placeholders.
//
// A press on the group Skins picks it, and New Skin then shows under the tree. New Skin puts the block of a new skin
// into the text (edit_skin.c), and the cursor goes to its statement. A press on a `slot` picks it, and New Skin
// Placeholder then shows. It puts a `placeholder` statement after the statement of the `slot`. A press on a skin picks
// it, and Duplicate then shows (skeleton_editor.c).
//
// The pose of the editor takes the active skin (pose.h). While a skin is active, the pose bake draws each frame on
// show in that skin, and its bones and outlines show (skeleton_editor.c)

int r2d_skeleton_animation_dotted(const R2dSkeletonEditorCfg *args)
{
    if ((args->at >= s_tree.rows) || (s_tree.tree[args->at].kind != REDDO2D_TREE_ANIMATION))
    {
        return 0;
    }
    if (!skeleton_read_animation_shown(&(SkeletonReadCfg){.state = &s_state, .row = args->at}))
    {
        (void)r2d_skeleton_editor_animated(args);
        return 1;
    }
    // with no active animation, the viewport shows the setup pose and the Dopesheet has no row
    s_play.span = (R2dSheetSpan){0};
    s_play.loop_ends[0] = REDDO2D_NONE;
    s_play.loop_ends[1] = REDDO2D_NONE;
    skeleton_editor_changes_cleared();
    skeleton_editor_sheet_read();
    position_put(0u, 0u);
    return 1;
}

int r2d_skeleton_editor_skinned(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    if ((args->at >= s_tree.rows) || !r2d_skeleton_pins.dotted(&s_tree.tree[args->at]))
    {
        return 0;
    }
    const unsigned int place = s_tree.tree_places[args->at];
    const int off = editor->skin == place;
    editor->skin = off ? REDDO2D_NONE : place;
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_skins.active, .src = off ? "" : s_tree.tree[args->at].name,
               .cap = REDDO2D_CHAIN_BYTES);
    skeleton_step_skins_changed(&(SkeletonStepCfg){.state = &s_state, .own_skins = &s_skins});
    return 1;
}

// The Animations view and the Skins view of Spine. Each one lists the rows of the tree of its kind, also those that the
// tree does not show. A pinned skin shows in the viewport with the active skin. The attachment of the top pin wins, and
// the active skin wins over each pin where it has no pin of its own.
//
// The skins stay over an edit of the text. A skin whose name changes keeps its pin by its place, where the count of the
// skins stays the same

// The active skin and the pins found again in `skeleton`. A pin whose skin is not there goes
static void skeleton_editor_skins_followed(const Reddo2dSkeleton *skeleton)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    const R2dSkeletonPinsCfg read = {.pins = &s_skins.pins,
                                     .skeleton_read = skeleton,
                                     .known = s_skins.known,
                                     .name = s_skins.active,
                                     .place = editor->skin};
    const unsigned int active = r2d_skeleton_pins.skin(&read);
    const int same = r2d_skeleton_pins.followed(&read) && (active == editor->skin);
    editor->skin = active;
    s_skins.known = skeleton->count.skins;
    s_skins.serial += same ? 0ULL : 1ULL;
}

void r2d_skeleton_lists_scrolled(const R2dSkeletonEditorCfg *args)
{
    skeleton_call_lists_scrolled_called(
        &(SkeletonCallCfg){.state = &s_state, .own_skins = &s_skins, .args_read = args});
}

int r2d_skeleton_lists_skinned(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &s_skeleton_editor;
    if ((args->at >= s_tree.rows) || (s_tree.tree[args->at].kind != REDDO2D_TREE_SKIN))
    {
        return 0;
    }
    if (r2d_skeleton_pins.dotted(&s_tree.tree[args->at]))
    {
        return r2d_skeleton_editor_skinned(args);
    }
    if (editor->skin != REDDO2D_NONE)
    {
        editor->skin = REDDO2D_NONE;
        s_skins.active[0] = '\0';
        skeleton_step_skins_changed(&(SkeletonStepCfg){.state = &s_state, .own_skins = &s_skins});
    }
    return 1;
}

int r2d_skeleton_lists_pinned(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_lists_pinned_called(
        &(SkeletonStepCfg){.state = &s_state, .own_skins = &s_skins, .args = args});
}

void r2d_skeleton_lists_held(const R2dSkeletonEditorCfg *args)
{
    s_skins.held = (args->at < s_skins.pins.count) ? (args->at + 1u) : 0u;
}

int r2d_skeleton_lists_moved(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_lists_moved_called(&(SkeletonStepCfg){.state = &s_state, .own_skins = &s_skins, .args = args});
}

void r2d_skeleton_editor_tree_picked(const R2dSkeletonEditorCfg *args)
{
    const int inside = args->at < s_tree.rows;
    const int ordered = s_picked.group_picked == REDDO2D_TREE_DRAW_ORDER;
    s_picked.deselected = 0;
    if (!args->adds)
    {
        skeleton_edit_rows_emptied(&(SkeletonEditCfg){.state = &s_state, .own_tree = &s_tree});
    }
    const int group = inside && (s_tree.tree[args->at].kind == REDDO2D_TREE_GROUP);
    s_picked.group_picked = group ? s_tree.tree_places[args->at] : REDDO2D_NONE;
    s_picked.group_row = group ? args->at : REDDO2D_NONE;
    const int event = inside && (s_tree.tree[args->at].kind == REDDO2D_TREE_EVENT);
    s_picked.event_picked = event ? s_tree.tree_places[args->at] : REDDO2D_NONE;
    s_picked.event_row = event ? args->at : REDDO2D_NONE;
    const int file = inside && (s_tree.tree[args->at].media != 0u);
    s_picked.file_row = file ? args->at : REDDO2D_NONE;
    s_picked.folder_row = (inside && (s_tree.tree[args->at].kind == REDDO2D_TREE_FOLDER)) ? args->at : REDDO2D_NONE;
    skeleton_edit_files_alone(&(SkeletonEditCfg){.state = &s_state, .own_tree = &s_tree, .row = args->at});
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_picked.event_name, .src = event ? s_tree.tree[args->at].name : "",
               .cap = REDDO2D_CHAIN_BYTES);
    const int constrains = inside && (s_tree.tree[args->at].kind == REDDO2D_TREE_CONSTRAINT);
    s_picked.constraint_picked = constrains ? s_tree.tree_places[args->at] : REDDO2D_NONE;
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_picked.constraint_name,
               .src = constrains ? s_tree.tree[args->at].name : "", .cap = REDDO2D_CHAIN_BYTES);
    if (!args->adds)
    {
        skeleton_work_constraint_picks_alone(
            &(SkeletonWorkCfg){.state = &s_state, .own_constraint_picks = &s_constraint_picks});
    }
    s_picked.slot_drawn = inside && (s_tree.tree[args->at].kind == REDDO2D_TREE_DRAWN);
    const int slot = s_picked.slot_drawn || (inside && (s_tree.tree[args->at].kind == REDDO2D_TREE_SLOT));
    s_picked.slot_picked = slot ? s_tree.tree_places[args->at] : REDDO2D_NONE;
    s_picked.slot_row = slot ? args->at : REDDO2D_NONE;
    const int skin = inside && (s_tree.tree[args->at].kind == REDDO2D_TREE_SKIN);
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_picked.skin_picked, .src = skin ? s_tree.tree[args->at].name : "",
               .cap = REDDO2D_CHAIN_BYTES);
    s_picked.skin_row = skin ? args->at : REDDO2D_NONE;
    s_picked.duplicate_open = 0;
    // another selection leaves the active animation as it is
    s_play.animation_new[0] = '\0';
    skeleton_edit_tree_edit_closed(
        &(SkeletonEditCfg){.state = &s_state, .own_field = &s_field, .own_tree_edit = &s_tree_edit});
    const int attached = inside && (s_tree.tree[args->at].kind == REDDO2D_TREE_ATTACHMENT);
    s_picked.attachment_row = attached ? args->at : REDDO2D_NONE;
    s_picked.parenting = 0;
    skeleton_work_choose_ended(&(SkeletonWorkCfg){.state = &s_state, .own_choose = &s_choose});
    skeleton_step_link_picked(
        &(SkeletonStepCfg){.state = &s_state, .own_picked = &s_picked, .own_tree = &s_tree, .at = args->at});
    // the Dopesheet shows the record of the draw order with Draw Order as the selection
    if (ordered != (s_picked.group_picked == REDDO2D_TREE_DRAW_ORDER))
    {
        skeleton_editor_sheet_read();
    }
}

unsigned int r2d_skeleton_editor_placeholder_made(const R2dSkeletonEditorCfg *args)
{
    const unsigned int slot = s_picked.slot_picked;
    if (slot == REDDO2D_NONE)
    {
        return 0u;
    }
    R2dSkeletonChangeBlock made = {.slot = slot, .block_made = reddo2d_edit.placeholder_made};
    return skeleton_call_skin_new_written(&(SkeletonCallCfg){.state = &s_state, .key = args->key, .made_out = &made});
}

unsigned int r2d_skeleton_animation_made(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_animation_made_called(&(SkeletonStepCfg){.state = &s_state,
                                                                  .own_constraint_picks = &s_constraint_picks,
                                                                  .own_picked = &s_picked,
                                                                  .own_picks = &s_picks,
                                                                  .own_play = &s_play,
                                                                  .own_tree = &s_tree,
                                                                  .args = args});
}

unsigned int r2d_skeleton_editor_skin_made(const R2dSkeletonEditorCfg *args)
{
    R2dSkeletonChangeBlock made = {.slot = REDDO2D_NONE, .block_made = reddo2d_edit.skin_made};
    const unsigned int line =
        skeleton_call_skin_new_written(&(SkeletonCallCfg){.state = &s_state, .key = args->key, .made_out = &made});
    skeleton_step_folder_record_taken(&(SkeletonStepCfg){.state = &s_state,
                                                         .own_constraint_picks = &s_constraint_picks,
                                                         .own_picked = &s_picked,
                                                         .own_picks = &s_picks,
                                                         .own_play = &s_play,
                                                         .own_tree = &s_tree,
                                                         .key = args->key,
                                                         .kind = REDDO2D_TREE_SKIN,
                                                         .line = line});
    return line;
}

// The properties of the picked `slot`, as Spine gives them: Color, Tint Black and Blending. In
// setup mode a change goes into the statement of the `slot`. A property at its default has no key in the text. Tint
// Black and Blending are values of the setup pose alone, and so animate mode locks them.
//
// In animate mode a change of the color is a change that no key holds, and the viewport shows it. Auto Key keys it at
// once, and K keys it with the other changes. The key button next to the color keys the color on show. With Separate on
// (skeleton_editor.c), the color and its alpha each have a key button of their own.
//
// The dark color of Tint Black goes with the color.
//
// The colors come from a pose of the text at the frame on show, one read for each `slot`. The properties and the Slot
// Color view both show them. The read runs again only where the text, the frame or a change is new

// the words of the blends in the order of their codes
static const char *const s_slot_blends[R2D_SKELETON_SLOT_BLENDS] = {"normal", "additive", "multiply", "screen"};
_Static_assert((REDDO2D_BLEND_NORMAL == 0u) && (REDDO2D_BLEND_ADDITIVE == 1u) && (REDDO2D_BLEND_MULTIPLY == 2u) &&
                   (REDDO2D_BLEND_SCREEN == 3u),
               "skeleton_editor.c: the words of the blends stand in the order of their codes");

int r2d_skeleton_slot_keyed(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_slot_keyed_called(&(SkeletonStepCfg){.state = &s_state,
                                                              .own_changes = &s_changes,
                                                              .own_constraint = &s_constraint,
                                                              .own_deform = &s_deform,
                                                              .own_drawn = &s_drawn,
                                                              .own_event = &s_event,
                                                              .own_inherit = &s_inherit,
                                                              .own_key_picks = &s_key_picks,
                                                              .own_keys_take = &s_keys_take,
                                                              .own_physics = &s_physics,
                                                              .own_picks = &s_picks,
                                                              .own_picture = &s_picture,
                                                              .own_sequence = &s_sequence,
                                                              .own_sheet_drag = &s_sheet_drag,
                                                              .own_slot = &s_slot,
                                                              .own_tree = &s_tree,
                                                              .own_viewport = &s_viewport,
                                                              .own_visible = &s_visible,
                                                              .args = args});
}

int r2d_skeleton_slot_blended(const R2dSkeletonEditorCfg *args)
{
    if (args->at >= R2D_SKELETON_SLOT_BLENDS)
    {
        return 0;
    }
    return skeleton_step_slots_written(
        &(SkeletonStepCfg){.state = &s_state,
                           .own_ghosts = &s_ghosts,
                           .own_physics = &s_physics,
                           .own_picks = &s_picks,
                           .own_shape = &s_shape,
                           .own_tree = &s_tree,
                           .own_wires = &s_wires,
                           .key_word = "blend",
                           .word = (args->at != REDDO2D_BLEND_NORMAL) ? s_slot_blends[args->at] : NULL,
                           .tinted = 0,
                           .drag = VIEW_DRAG_NONE});
}

// The Slot Color view of Spine. It has a color picker for the selected slots, and an attachment of the selection stands
// for its `slot`. The first `slot` of the selection gives the color on show.
//
// A press on the area, on a bar or in a field changes each selected `slot`. A change of the alpha leaves the color of
// each `slot` as it is, and a change of the color leaves its alpha. In setup mode the statements take the change. In
// animate mode it is a change that no key holds, as a change in the Inspector is

void r2d_skeleton_tint_channeled(const R2dSkeletonEditorCfg *args)
{
    s_tint.channel = (args->at < R2D_SKELETON_TINT_CHANNELS) ? args->at : s_tint.channel;
}

void r2d_skeleton_tint_sized(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    s_tint.small = !s_tint.small;
}

void r2d_skeleton_tint_pressed(const R2dSkeletonEditorCfg *args)
{
    s_tint.picker.held = args->at;
    s_tint.picker.written = 0;
}

unsigned int r2d_skeleton_tint_held(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    return s_tint.picker.held;
}

int r2d_skeleton_tint_dragged(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_tint_dragged_called(&(SkeletonStepCfg){.state = &s_state,
                                                                .own_changes = &s_changes,
                                                                .own_constraint = &s_constraint,
                                                                .own_deform = &s_deform,
                                                                .own_drawn = &s_drawn,
                                                                .own_event = &s_event,
                                                                .own_ghosts = &s_ghosts,
                                                                .own_inherit = &s_inherit,
                                                                .own_key_picks = &s_key_picks,
                                                                .own_keys_take = &s_keys_take,
                                                                .own_physics = &s_physics,
                                                                .own_picks = &s_picks,
                                                                .own_picture = &s_picture,
                                                                .own_sequence = &s_sequence,
                                                                .own_shape = &s_shape,
                                                                .own_sheet_drag = &s_sheet_drag,
                                                                .own_slot = &s_slot,
                                                                .own_tint = &s_tint,
                                                                .own_tint_words = s_tint_words,
                                                                .own_tree = &s_tree,
                                                                .own_viewport = &s_viewport,
                                                                .own_visible = &s_visible,
                                                                .own_wires = &s_wires,
                                                                .args = args});
}

int r2d_skeleton_slot_tinted(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_slot_tinted_called(&(SkeletonStepCfg){.state = &s_state,
                                                               .own_ghosts = &s_ghosts,
                                                               .own_physics = &s_physics,
                                                               .own_picks = &s_picks,
                                                               .own_shape = &s_shape,
                                                               .own_slot = &s_slot,
                                                               .own_tree = &s_tree,
                                                               .own_wires = &s_wires,
                                                               .args = args});
}

// The snaps of a drag of keys in the plot of the Graph, as Spine does them. With key
// snapping, the key of the press takes the value of a key near it, and a key of the same curve comes first. With
// Snapping, a rise within reach of 0 keeps the values of the press.
//
// A drag of a handle with Shift keeps the handle on its line through its key, and changes its length alone

// Sync of the Dopesheet, as Spine does it. While Sync is on, the Dopesheet shows the rows of
// the curves on show in the Graph alone. Each read of the rows makes the Graph first. Then a table of the record and
// the timeline of each curve on show fills, and a sort puts it in order once. A binary search of it keeps or drops each
// key of the Dopesheet

// The copy and the paste of the transforms of bones and attachments, and of the places of
// vertices, as in Spine. A copy takes the selected vertices, or else the selected bones and attachments. It keeps the
// values of each one, and its place in the world.
//
// A paste asks for World or Local first. Where the copy has each thing of the selection by its name, each takes its own
// values back. Else the first of the selection takes the first of the copy, and so on in the order of the hierarchy. A
// copy of one goes onto each of the selection.
//
// Vertices go onto the same count of vertices, in the order in which each selection took them.
//
// Setup mode writes the statements as one step of undo. In animate mode the values are changes of the bones, which Auto
// Key or K keys

int r2d_skeleton_transform_copied(const R2dSkeletonEditorCfg *args)
{
    return skeleton_act_transform_copied_called(&(SkeletonActCfg){.state = &s_state,
                                                                  .own_bones = &s_bones,
                                                                  .own_bones_vertices = &s_bones_vertices,
                                                                  .own_physics = &s_physics,
                                                                  .own_toast = &s_toast,
                                                                  .own_transforms = &s_transforms,
                                                                  .own_transforms_alone = &s_transforms_alone,
                                                                  .own_transforms_order = &s_transforms_order,
                                                                  .own_transforms_vertices = &s_transforms_vertices,
                                                                  .args = args});
}

int r2d_skeleton_transform_asked(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    skeleton_call_order_followed(&(SkeletonCallCfg){.state = &s_state, .own_transforms_order = &s_transforms_order});
    const SkeletonTransforms *const transforms = &s_transforms;
    const int counted = (transforms->holds == TRANSFORMS_VERTICES) && (s_shape.shape != 0u) &&
                        (s_transforms_order.count == transforms->vertices);
    s_transforms.asks = counted || (transforms->holds == TRANSFORMS_BONES);
    return transforms->holds != TRANSFORMS_NONE;
}

void r2d_skeleton_transform_closed(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    s_transforms.asks = 0;
}

int r2d_skeleton_transform_pasted(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_transform_pasted_called(&(SkeletonStepCfg){.state = &s_state,
                                                                    .own_bones = &s_bones,
                                                                    .own_bones_vertices = &s_bones_vertices,
                                                                    .own_changes = &s_changes,
                                                                    .own_compensate = &s_compensate,
                                                                    .own_compensate_made = &s_compensate_made,
                                                                    .own_constraint = &s_constraint,
                                                                    .own_deform = &s_deform,
                                                                    .own_drawn = &s_drawn,
                                                                    .own_event = &s_event,
                                                                    .own_highlight = &s_highlight,
                                                                    .own_inherit = &s_inherit,
                                                                    .own_key_picks = &s_key_picks,
                                                                    .own_keys_take = &s_keys_take,
                                                                    .own_mesh_text = &s_mesh_text,
                                                                    .own_origin = &s_origin,
                                                                    .own_physics = &s_physics,
                                                                    .own_picks = &s_picks,
                                                                    .own_picture = &s_picture,
                                                                    .own_picture_pixels = s_picture_pixels,
                                                                    .own_region_drag = &s_region_drag,
                                                                    .own_sequence = &s_sequence,
                                                                    .own_shape = &s_shape,
                                                                    .own_sheet_drag = &s_sheet_drag,
                                                                    .own_slot = &s_slot,
                                                                    .own_toast = &s_toast,
                                                                    .own_transforms = &s_transforms,
                                                                    .own_transforms_alone = &s_transforms_alone,
                                                                    .own_transforms_order = &s_transforms_order,
                                                                    .own_transforms_set = &s_transforms_set,
                                                                    .own_vertex_drag = &s_vertex_drag,
                                                                    .own_vertex_write = &s_vertex_write,
                                                                    .own_viewport = &s_viewport,
                                                                    .own_visible = &s_visible,
                                                                    .args = args});
}

// The read of the text of a view into a skeleton, and the tree of the editor. The read counts
// the tables of the text first, then takes one temporary cell at that count, and gives it back after the use.
//
// The tree reads the text of the view on show at each new sheet. Its rows go first into a temporary cell at their
// count. Then each row goes into the table of the editor with the name that it shows, and the cell goes back. The
// table is a cell of the persistent tier, and a count past its room takes a larger cell

// The rows of the tree of `skeleton` into a temporary cell at their count. The attachments of the active skin stand
// under their placeholders, and its bones and constraints under it. Each row goes into the table of the editor with
// the name that it shows, and the cell goes back
static void tree_rows_made(const Reddo2dSkeleton *skeleton, void *context)
{
    (void)context;
    skeleton_editor_skins_followed(skeleton);
    s_playback.own = skeleton->fps;
    EMBED_CALL(r2d_skeleton_physics.followed, R2dSkeletonPhysicsCfg, .state = &s_physics, .skeleton_read = skeleton);
    // the tree takes the place of the active skin plus 1, and 0 for none
    const unsigned int skin = skeleton_read_skin_of(&(SkeletonReadCfg){.state = &s_state, .skeleton = skeleton});
    const unsigned int active = (skin != REDDO2D_NONE) ? (skin + 1u) : 0u;
    EMBED_CALL(reddo2d_pose.active, Reddo2dPoseCfg, .skeleton_read = skeleton, .skin = skin,
               .pins_read = s_skins.pins.places, .pins = s_skins.pins.count,
               .every_bone = !skeleton_read_setting_on(
                   &(SkeletonReadCfg){.state = &s_state, .at = R2D_SKELETON_SETTING_VIEWPORT_SKIN}),
               .bones_out = s_tree.bones_shown, .constraints_out = s_tree.constraints_shown);
    const int hidden =
        skeleton_read_setting_on(&(SkeletonReadCfg){.state = &s_state, .at = R2D_SKELETON_SETTING_TREE_SKIN});
    int skinned = 0;
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        skinned = skinned || (skeleton->bones[at].value[REDDO2D_BONE_SKIN] != 0.0);
    }
    s_tree.bones_skinned = skinned;
    skeleton_work_bone_keys_read(&(SkeletonWorkCfg){.state = &s_state,
                                                    .own_bone_keys = s_bone_keys,
                                                    .own_bone_keys_count = &s_bone_keys_count,
                                                    .own_bone_looks = s_bone_looks,
                                                    .skeleton = skeleton});
    const unsigned int plain =
        EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = skeleton, .name = "default");
    const int defaulted = (plain != REDDO2D_NONE) && (REDDO2D_SKELETON_KIND(plain) == REDDO2D_SKELETON_SKIN);
    s_tree.skin_plain = defaulted ? REDDO2D_SKELETON_INDEX(plain) : REDDO2D_NONE;
    skeleton_work_skins_foreign(&(SkeletonWorkCfg){.state = &s_state, .own_skins = &s_skins, .skeleton = skeleton});
    const int every_skin =
        skeleton_read_setting_on(&(SkeletonReadCfg){.state = &s_state, .at = R2D_SKELETON_SETTING_SKIN_ATTACHMENTS});
    const int slot_folders =
        skeleton_read_setting_on(&(SkeletonReadCfg){.state = &s_state, .at = R2D_SKELETON_SETTING_SLOT_FOLDERS});
    // with their folders over them, the slots show no path
    const int pathed =
        !slot_folders &&
        skeleton_read_setting_on(&(SkeletonReadCfg){.state = &s_state, .at = R2D_SKELETON_SETTING_SLOT_PATHS});
    char folder[PATH_MAX_LEN];
    skeleton_read_folder(&(SkeletonReadCfg){.state = &s_state, .folder = folder});
    EMBED_CALL(r2d_skeleton_media.followed, R2dSkeletonMediaCfg, .skeleton_read = skeleton, .folder = folder,
               .owner = g_skeleton_owner);
    R2dSkeletonMediaShown media;
    EMBED_CALL(r2d_skeleton_media.shown, R2dSkeletonMediaCfg, .shown_out = &media);
    const unsigned int count =
        EMBED_CALL(reddo2d_tree.counted, Reddo2dTreeCfg, .skeleton_read = skeleton, .active = active,
                   .opened = s_tree.skins_opened, .every_skin = (unsigned int)(every_skin != 0),
                   .images_read = media.files[REDDO2D_MEDIA_IMAGES], .audio_read = media.files[REDDO2D_MEDIA_AUDIO],
                   .slot_folders = (unsigned int)(slot_folders != 0));
    // the rows of the last read have the state of each arrow, and the room can take their cell away. The picked
    // attachment keeps its pick by its identity, as a new order of the slots moves its row
    const unsigned long long attachment =
        (s_picked.attachment_row < s_tree.rows) ? s_tree.tree[s_picked.attachment_row].id : 0ULL;
    const unsigned long long file = (s_picked.file_row < s_tree.rows) ? s_tree.tree[s_picked.file_row].id : 0ULL;
    const unsigned long long picked_folder =
        skeleton_read_folder_picked(&s_read) ? s_tree.tree[s_picked.folder_row].id : 0ULL;
    const R2dSkeletonFolds folds = skeleton_call_folds_taken(&(SkeletonCallCfg){.state = &s_state});
    if ((count > R2D_SKELETON_EDITOR_TREE_ROWS) ||
        !skeleton_edit_tree_room_taken(&(SkeletonEditCfg){.state = &s_state, .own_tree = &s_tree, .count = count}))
    {
        EMBED_CALL(r2d_skeleton_tree_fold.ended, R2dSkeletonTreeFoldCfg, .folds = &folds, .owner = g_skeleton_owner);
        return;
    }
    Reddo2dTreeRow *const rows =
        g_platform_guard->temporary_buf_alloc((size_t)count * sizeof(Reddo2dTreeRow), g_skeleton_owner);
    if (rows == NULL)
    {
        // a larger cell holds no row yet
        s_tree.rows = 0u;
        s_tree.seen = 0u;
        EMBED_CALL(r2d_skeleton_tree_fold.ended, R2dSkeletonTreeFoldCfg, .folds = &folds, .owner = g_skeleton_owner);
        return;
    }
    s_tree.rows = EMBED_CALL(
        reddo2d_tree.rows, Reddo2dTreeCfg, .skeleton_read = skeleton, .rows_out = rows, .room = count,
        .deepest = R2D_SKELETON_EDITOR_TREE_DEEPEST, .active = active, .opened = s_tree.skins_opened,
        .bones_shown = hidden ? s_tree.bones_shown : NULL,
        .constraints_shown = hidden ? s_tree.constraints_shown : NULL, .every_skin = (unsigned int)(every_skin != 0),
        .images_read = media.files[REDDO2D_MEDIA_IMAGES], .audio_read = media.files[REDDO2D_MEDIA_AUDIO],
        .order_read = skeleton_work_drawn_order(
            &(SkeletonWorkCfg){.state = &s_state, .own_drawn = &s_drawn, .slots = skeleton->count.slots}),
        .slot_folders = (unsigned int)(slot_folders != 0));
    skeleton_step_drawn_followed(&(SkeletonStepCfg){.state = &s_state,
                                                    .own_drawn = &s_drawn,
                                                    .own_picked = &s_picked,
                                                    .own_picks = &s_picks,
                                                    .own_selects = &s_selects,
                                                    .skeleton = skeleton});
    skeleton_act_constraint_picks_followed(&(SkeletonActCfg){.state = &s_state,
                                                             .own_constraint_picks = &s_constraint_picks,
                                                             .own_constraint_picks_last = &s_constraint_picks_last,
                                                             .skeleton = skeleton});
    s_picked.link_row = REDDO2D_NONE;
    const char *const hidden_skin =
        (skeleton_read_setting_on(&(SkeletonReadCfg){.state = &s_state, .at = R2D_SKELETON_SETTING_SKIN_NAMES}) &&
         (skin != REDDO2D_NONE))
            ? skeleton->skins[skin].name
            : "";
    const char *const hidden_skeleton =
        skeleton_read_setting_on(&(SkeletonReadCfg){.state = &s_state, .at = R2D_SKELETON_SETTING_SKELETON_NAMES})
            ? skeleton->name
            : "";
    // the rows under a skin follow its row, deeper than it
    int in_skin = 0;
    unsigned int skin_depth = 0u;
    Reddo2dWarnings warnings;
    EMBED_CALL(reddo2d_warning.read, Reddo2dWarningCfg, .skeleton_read = skeleton, .warnings_out = &warnings);
    warnings.constraints |= skeleton_read_physics_failed(&s_read);
    for (unsigned int at = 0u; at < s_tree.rows; at += 1u)
    {
        in_skin = (rows[at].kind == REDDO2D_TREE_SKIN) || (in_skin && (rows[at].depth > skin_depth));
        skin_depth = (rows[at].kind == REDDO2D_TREE_SKIN) ? rows[at].depth : skin_depth;
        R2dSkeletonTreeRow *const row = &s_tree.tree[at];
        const R2dSkeletonTreeRowCfg from = {.skeleton_read = skeleton,
                                            .warnings_read = &warnings,
                                            .from = &rows[at],
                                            .row_read = row,
                                            .in_skin = in_skin,
                                            .every_skin = every_skin,
                                            .pathed = pathed,
                                            .plain = s_tree.skin_plain,
                                            .active = skin,
                                            .hidden_skin = hidden_skin,
                                            .hidden_skeleton = hidden_skeleton,
                                            .media_read = &media};
        const R2dSkeletonTreeRow made = r2d_skeleton_tree_row.made(&from);
        *row = made;
        row->key_state = R2D_SKELETON_EDITOR_KEY_OFF;
        row->clip = R2D_SKELETON_TREE_CLIP_NONE;
        row->picked = 0u;
        s_tree.tree_places[at] = rows[at].place;
        s_tree.tree_shapes[at] = r2d_skeleton_tree_row.shape(&from);
        const unsigned int node = skeleton_read_tree_row_node(&(SkeletonReadCfg){.state = &s_state, .row = at});
        R2dSkeletonTreeRelated related = {.from = &node, .from_count = 1u, .type = REDDO2D_NONE};
        r2d_skeleton_tree_related.found(skeleton, &related);
        row->related = related.types;
        skeleton_step_link_found(
            &(SkeletonStepCfg){.state = &s_state, .own_picked = &s_picked, .own_tree = &s_tree, .at = at});
    }
    g_platform_guard->buf_release(rows, g_skeleton_owner);
    skeleton_edit_tree_picks_found(
        &(SkeletonEditCfg){.state = &s_state, .own_picked = &s_picked, .skeleton = skeleton});
    skeleton_edit_tree_searched(&(SkeletonEditCfg){.state = &s_state, .own_tree = &s_tree});
    skeleton_work_replace_aged(&(SkeletonWorkCfg){.state = &s_state, .own_replace = &s_replace});
    skeleton_work_picture_aged(&(SkeletonWorkCfg){.state = &s_state, .own_picture = &s_picture});
    skeleton_edit_folds_put(&(SkeletonEditCfg){.state = &s_state, .own_tree = &s_tree, .folds = &folds});
    const unsigned int picked = TREE_FOUND(r2d_skeleton_tree_find.identified, .id = attachment);
    s_picked.attachment_row = (picked < s_tree.rows) ? picked : s_picked.attachment_row;
    s_picked.file_row = skeleton_read_tree_row_kept(
        &(SkeletonReadCfg){.state = &s_state, .row = TREE_FOUND(r2d_skeleton_tree_find.identified, .id = file)});
    s_picked.folder_row = skeleton_read_tree_row_kept(&(SkeletonReadCfg){
        .state = &s_state, .row = TREE_FOUND(r2d_skeleton_tree_find.identified, .id = picked_folder)});
    if ((s_picked.file_row != REDDO2D_NONE) && (s_tree.tree[s_picked.file_row].media_lit == 0u))
    {
        // a new list has no selection, and the pick is then alone in it
        skeleton_edit_files_alone(&(SkeletonEditCfg){.state = &s_state, .own_tree = &s_tree, .row = s_picked.file_row});
    }
    EMBED_CALL(r2d_skeleton_tree_fold.ended, R2dSkeletonTreeFoldCfg, .folds = &folds, .owner = g_skeleton_owner);
    skeleton_work_drawn_rows(&(SkeletonWorkCfg){.state = &s_state, .own_drawn = &s_drawn});
    skeleton_edit_hidden_read(&(SkeletonEditCfg){.state = &s_state, .own_hidden = &s_hidden, .own_tree = &s_tree});
    skeleton_work_visible_setup(&(SkeletonWorkCfg){.state = &s_state, .own_visible = &s_visible, .skeleton = skeleton});
    skeleton_step_shape_followed(&(SkeletonStepCfg){.state = &s_state,
                                                    .own_camera = &s_camera,
                                                    .own_ghosts = &s_ghosts,
                                                    .own_physics = &s_physics,
                                                    .own_picked = &s_picked,
                                                    .own_shape = &s_shape,
                                                    .own_mesh_edit = &s_skeleton_mesh,
                                                    .own_wires = &s_wires,
                                                    .skeleton = skeleton});
}

static void skeleton_editor_tree_read(void)
{
    DocumentMarks marks;
    s_tree_serial = document_marks(s_skeleton_editor.key, &marks) ? marks.serial : 0ULL;
    skeleton_text_used(&(SkeletonTextCfg){.key = s_skeleton_editor.key, .use = tree_rows_made, .context = NULL});
}

static int skeleton_editor_tree_followed(void)
{
    const SkeletonEditor *const editor = &s_skeleton_editor;
    DocumentMarks marks;
    // the first bake of a file gives its first rows
    if ((s_tree.rows == 0u) || !document_marks(editor->key, &marks) || (marks.serial == s_tree_serial))
    {
        return 0;
    }
    // Undo and redo can move the line of the statement that leads the selection. The selection keeps it by the identity
    // of its row while the cursor stands on it
    const unsigned int leads = skeleton_call_tree_row_lined(&(SkeletonCallCfg){
        .state = &s_state, .kinds = R2D_SKELETON_TREE_KINDS_ALL, .line_u64 = s_picks.pick_cursor + 1ULL});
    const unsigned long long lead = (leads < s_tree.rows) ? s_tree.tree[leads].id : 0ULL;
    skeleton_editor_tree_read();
    const unsigned long long line = skeleton_read_cursor_line(&s_read);
    for (unsigned int row = 0u; (lead != 0ULL) && (line != 0ULL) && (row < s_tree.rows); row += 1u)
    {
        const int stays = (s_tree.tree[row].id == lead) && ((unsigned long long)s_tree.tree[row].line == line);
        s_picks.pick_cursor = stays ? (line - 1ULL) : s_picks.pick_cursor;
    }
    return 1;
}

static int skeleton_editor_active_kept(const Reddo2dSkeleton *skeleton, const Reddo2dKey *key)
{
    if (REDDO2D_SKELETON_KIND(key->target) == REDDO2D_SKELETON_BONE)
    {
        return skeleton_read_bone_shown(
            &(SkeletonReadCfg){.state = &s_state, .bone = REDDO2D_SKELETON_INDEX(key->target)});
    }
    return !REDDO2D_TIMELINE_ATTACHED(key->timeline) ||
           skeleton_read_setting_on(
               &(SkeletonReadCfg){.state = &s_state, .at = R2D_SKELETON_SETTING_SKIN_ATTACHMENTS}) ||
           (key->skin == s_tree.skin_plain) ||
           (key->skin == skeleton_read_skin_of(&(SkeletonReadCfg){.state = &s_state, .skeleton = skeleton}));
}

// The number fields of the transform tools in the toolbar, as in Spine. They show the values
// of the selected bone or attachment in the picked axes. Rotate has one, and Translate, Scale and Shear have two each
// (edit.h).
//
// A press opens a field with its number selected. Enter or Tab puts the text. A `+` before a number adds it to the
// value, `+-` takes it away, `*` multiplies and `/` divides. The arrow keys, the wheel over a field and a drag up or
// down change the value by steps, and Shift makes the steps smaller. With no field open, the arrow keys change the
// value of the picked tool. Left and Right take the first number, and Up and Down the second.
//
// Scale in the axes World shows the scale of the bone with that of its parents. While a field of Scale is open, both
// show the scale of the bone alone, and a change works on that.
// A change works on each selected bone and attachment, with the number of each. In the axes World, a bone under another
// selected bone moves with it where the change adds to a place.
//
// In setup mode the statement of the bone takes the value, and Rotate shows 0 to 360. In animate mode the value is a
// change of the bone, which Auto Key or K keys, as a drag in the viewport is (skeleton_editor.c)

// the pixels of a drag for one step of the value
#define VALUES_PIXELS 4.0f

void r2d_skeleton_value_pressed(const R2dSkeletonEditorCfg *args)
{
    skeleton_step_value_pressed_called(&(SkeletonStepCfg){.state = &s_state,
                                                          .own_bone_length = s_bone_length,
                                                          .own_constraint = &s_constraint,
                                                          .own_event = &s_event,
                                                          .own_field = &s_field,
                                                          .own_physics = &s_physics,
                                                          .own_picks = &s_picks,
                                                          .own_sequence = &s_sequence,
                                                          .own_slider_text = s_slider_text,
                                                          .own_slot = &s_slot,
                                                          .own_split_text = s_split_text,
                                                          .own_tint = &s_tint,
                                                          .own_tree = &s_tree,
                                                          .own_values = &s_values,
                                                          .args = args});
}

int r2d_skeleton_value_held(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    return s_values.held != 0u;
}

int r2d_skeleton_value_dragged(const R2dSkeletonEditorCfg *args)
{
    if (s_values.held == 0u)
    {
        return 0;
    }
    const unsigned int at = s_values.held - 1u;
    const float share = ((args->keep & REDDO2D_EDIT_ANGLE) != 0u) ? VALUES_FINE : 1.0f;
    // up on the screen is a smaller y, and it makes the value greater
    const float steps = arith_round_f32((s_values.from - args->y) / VALUES_PIXELS) * share;
    if (steps == s_values.steps)
    {
        return 0;
    }
    // the drag shows its value in place of the open field
    r2d_skeleton_field_closed(&(R2dSkeletonEditorCfg){.key = NULL});
    s_values.steps = steps;
    const int changed = skeleton_step_values_put(&(SkeletonStepCfg){
        .state = &s_state,
        .own_bones = &s_bones,
        .own_bones_vertices = &s_bones_vertices,
        .own_changes = &s_changes,
        .own_compensate = &s_compensate,
        .own_compensate_made = &s_compensate_made,
        .own_constraint = &s_constraint,
        .own_deform = &s_deform,
        .own_drawn = &s_drawn,
        .own_event = &s_event,
        .own_highlight = &s_highlight,
        .own_inherit = &s_inherit,
        .own_key_picks = &s_key_picks,
        .own_keys_take = &s_keys_take,
        .own_mesh_text = &s_mesh_text,
        .own_origin = &s_origin,
        .own_physics = &s_physics,
        .own_picks = &s_picks,
        .own_picture = &s_picture,
        .own_picture_pixels = s_picture_pixels,
        .own_region_drag = &s_region_drag,
        .own_sequence = &s_sequence,
        .own_shape = &s_shape,
        .own_sheet_drag = &s_sheet_drag,
        .own_slot = &s_slot,
        .own_values = &s_values,
        .own_values_set = &s_values_set,
        .own_vertex_drag = &s_vertex_drag,
        .own_vertex_write = &s_vertex_write,
        .own_vertices_pressed = &s_vertices_pressed,
        .own_vertices_taken = &s_vertices_taken,
        .own_viewport = &s_viewport,
        .own_visible = &s_visible,
        .at = at,
        .act = '+',
        .operand = steps * EMBED_CALL(r2d_skeleton_value_field.step, R2dSkeletonValueFieldCfg, .at = at),
        .base = s_values.base,
        .drag = s_values.written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN,
        .continues = s_values.moved});
    s_values.moved = 1;
    s_values.written = s_values.written || changed;
    return changed;
}

int r2d_skeleton_value_turned(const R2dSkeletonEditorCfg *args)
{
    r2d_skeleton_field_closed(&(R2dSkeletonEditorCfg){.key = NULL});
    // the wheel up turns a count of rows below 0, and it makes the value greater
    const float steps = (args->rows < 0) ? 1.0f : -1.0f;
    return (args->rows != 0) &&
           skeleton_step_value_stepped(&(SkeletonStepCfg){.state = &s_state,
                                                          .own_bones = &s_bones,
                                                          .own_bones_vertices = &s_bones_vertices,
                                                          .own_changes = &s_changes,
                                                          .own_compensate = &s_compensate,
                                                          .own_compensate_made = &s_compensate_made,
                                                          .own_constraint = &s_constraint,
                                                          .own_deform = &s_deform,
                                                          .own_drawn = &s_drawn,
                                                          .own_event = &s_event,
                                                          .own_highlight = &s_highlight,
                                                          .own_inherit = &s_inherit,
                                                          .own_key_picks = &s_key_picks,
                                                          .own_keys_take = &s_keys_take,
                                                          .own_mesh_text = &s_mesh_text,
                                                          .own_origin = &s_origin,
                                                          .own_physics = &s_physics,
                                                          .own_picks = &s_picks,
                                                          .own_picture = &s_picture,
                                                          .own_picture_pixels = s_picture_pixels,
                                                          .own_region_drag = &s_region_drag,
                                                          .own_sequence = &s_sequence,
                                                          .own_shape = &s_shape,
                                                          .own_sheet_drag = &s_sheet_drag,
                                                          .own_slot = &s_slot,
                                                          .own_values = &s_values,
                                                          .own_values_set = &s_values_set,
                                                          .own_vertex_drag = &s_vertex_drag,
                                                          .own_vertex_write = &s_vertex_write,
                                                          .own_vertices_pressed = &s_vertices_pressed,
                                                          .own_vertices_taken = &s_vertices_taken,
                                                          .own_viewport = &s_viewport,
                                                          .own_visible = &s_visible,
                                                          .at = args->at,
                                                          .steps = steps,
                                                          .fine = (args->keep & REDDO2D_EDIT_ANGLE) != 0u});
}

int r2d_skeleton_value_keyed(const R2dSkeletonEditorCfg *args)
{
    const unsigned int tool = s_tools.tool;
    if ((tool >= REDDO2D_TOOLS) || !s_values.present)
    {
        return 0;
    }
    const R2dSkeletonValueArrow arrow =
        EMBED_CALL(r2d_skeleton_value_field.arrow, R2dSkeletonValueFieldCfg, .name = args->name, .tool = tool);
    return arrow.found ? (skeleton_step_value_stepped(&(SkeletonStepCfg){.state = &s_state,
                                                                         .own_bones = &s_bones,
                                                                         .own_bones_vertices = &s_bones_vertices,
                                                                         .own_changes = &s_changes,
                                                                         .own_compensate = &s_compensate,
                                                                         .own_compensate_made = &s_compensate_made,
                                                                         .own_constraint = &s_constraint,
                                                                         .own_deform = &s_deform,
                                                                         .own_drawn = &s_drawn,
                                                                         .own_event = &s_event,
                                                                         .own_highlight = &s_highlight,
                                                                         .own_inherit = &s_inherit,
                                                                         .own_key_picks = &s_key_picks,
                                                                         .own_keys_take = &s_keys_take,
                                                                         .own_mesh_text = &s_mesh_text,
                                                                         .own_origin = &s_origin,
                                                                         .own_physics = &s_physics,
                                                                         .own_picks = &s_picks,
                                                                         .own_picture = &s_picture,
                                                                         .own_picture_pixels = s_picture_pixels,
                                                                         .own_region_drag = &s_region_drag,
                                                                         .own_sequence = &s_sequence,
                                                                         .own_shape = &s_shape,
                                                                         .own_sheet_drag = &s_sheet_drag,
                                                                         .own_slot = &s_slot,
                                                                         .own_values = &s_values,
                                                                         .own_values_set = &s_values_set,
                                                                         .own_vertex_drag = &s_vertex_drag,
                                                                         .own_vertex_write = &s_vertex_write,
                                                                         .own_vertices_pressed = &s_vertices_pressed,
                                                                         .own_vertices_taken = &s_vertices_taken,
                                                                         .own_viewport = &s_viewport,
                                                                         .own_visible = &s_visible,
                                                                         .at = arrow.at,
                                                                         .steps = arrow.steps,
                                                                         .fine = arrow.fine})
                              ? 2
                              : 1)
                       : 0;
}

// The selected path, `boundingbox`, clip or mesh of the skeleton editor, and the drag of
// its vertices. A press on a vertex of an outline selects its attachment and the vertex. With Ctrl, the press puts the
// vertex into the selection or out of it. A press on the row of the attachment in the tree selects it too.
//
// A press without Ctrl begins a drag of the selected vertices (edit.h). Each move reads the text of the view once and
// poses it. In setup mode, the block of the attachment then takes its new lines of `vertices` as one replace. In
// animate mode, the attachment takes a deform (skeleton_editor.c). The writes of one drag undo as one step.
//
// The selection holds its `slot`, and each read of the tree follows the attachment that the `slot` shows. A region is a
// selection too, with no vertices, and its drag changes its statement (skeleton_editor.c)

unsigned long long r2d_skeleton_vertices_imaged(const R2dSkeletonEditorCfg *args)
{
    return skeleton_act_vertices_imaged_called(&(SkeletonActCfg){.state = &s_state,
                                                                 .own_ghosts = &s_ghosts,
                                                                 .own_physics = &s_physics,
                                                                 .own_region_drag = &s_region_drag,
                                                                 .own_shape = &s_shape,
                                                                 .own_vertex_drag = &s_vertex_drag,
                                                                 .own_wires = &s_wires,
                                                                 .args = args});
}

unsigned long long r2d_skeleton_vertices_pressed(const R2dSkeletonEditorCfg *args)
{
    return skeleton_act_vertices_pressed_called(&(SkeletonActCfg){.state = &s_state,
                                                                  .own_physics = &s_physics,
                                                                  .own_region_drag = &s_region_drag,
                                                                  .own_shape = &s_shape,
                                                                  .own_soft = &s_soft,
                                                                  .own_transforms_order = &s_transforms_order,
                                                                  .own_vertex_drag = &s_vertex_drag,
                                                                  .args = args});
}

int r2d_skeleton_vertices_alike(const R2dSkeletonEditorCfg *args)
{
    return skeleton_edit_vertices_alike_called(&(SkeletonEditCfg){
        .state = &s_state, .own_shape = &s_shape, .own_transforms_order = &s_transforms_order, .args = args});
}

int r2d_skeleton_vertices_tooled(const R2dSkeletonEditorCfg *args)
{
    return skeleton_act_vertices_tooled_called(&(SkeletonActCfg){.state = &s_state,
                                                                 .own_physics = &s_physics,
                                                                 .own_region_drag = &s_region_drag,
                                                                 .own_shape = &s_shape,
                                                                 .own_vertex_drag = &s_vertex_drag,
                                                                 .args = args});
}

void r2d_skeleton_vertices_shaped(const R2dSkeletonEditorCfg *args)
{
    skeleton_act_vertices_shaped_called(&(SkeletonActCfg){.state = &s_state,
                                                          .own_ghosts = &s_ghosts,
                                                          .own_physics = &s_physics,
                                                          .own_shape = &s_shape,
                                                          .own_wires = &s_wires,
                                                          .args = args});
}

// The numbers of the tools on a path, a `boundingbox`, a clip or a mesh, for the
// number fields of the toolbar (skeleton_editor.c). Spine gives such an attachment the numbers of a bone, and
// its parent is the bone of its `slot`.
//
// The place is the centroid of the vertices of the hull of a mesh, or of all the vertices of another attachment. With
// selected vertices it is their centroid. A whole mesh has the rotation and the scale of its statement. Else the
// rotation is 0 and the scale is 1, and a new number turns or stretches the vertices by it.
//
// A new number is a move of the drag of the vertices, from a computed press to a computed place
// (skeleton_editor.c)

// The attachment that each `slot` shows, as Spine sets it from the tree. Each attachment has
// a paperclip icon, and a press on it shows the attachment in its `slot`. A press on the icon of the attachment on show
// hides it, as a `slot` shows one attachment or none.
//
// In setup mode a press writes `attachment` of the `slot` statement. In animate mode it is a change that no key holds,
// and the viewport shows it. Auto Key keys it at once, and K keys it with the other changes. The row of a `slot` has a
// key button there, which keys the attachment that the `slot` shows. The button shows red where a key stands at the
// frame on show, orange where a change waits for a key, and green else. The row of a bone has the button only while a
// change of its transform waits for a key (skeleton_editor.c).
//
// A read of the tree gives the attachment of each `slot` in the setup pose. A read of the Dopesheet gives the
// attachment keys of the active animation. The attachment on show at a frame comes from the last key of the `slot` up
// to it

_Static_assert((REDDO2D_SLOTS % 64u) == 0u, "skeleton_editor.c: the bits of the slots fill whole words");

int r2d_skeleton_visible_turned(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_visible_turned_called(&(SkeletonStepCfg){.state = &s_state,
                                                                  .own_changes = &s_changes,
                                                                  .own_constraint = &s_constraint,
                                                                  .own_deform = &s_deform,
                                                                  .own_drawn = &s_drawn,
                                                                  .own_event = &s_event,
                                                                  .own_ghosts = &s_ghosts,
                                                                  .own_inherit = &s_inherit,
                                                                  .own_key_picks = &s_key_picks,
                                                                  .own_keys_take = &s_keys_take,
                                                                  .own_physics = &s_physics,
                                                                  .own_picture = &s_picture,
                                                                  .own_sequence = &s_sequence,
                                                                  .own_shape = &s_shape,
                                                                  .own_sheet_drag = &s_sheet_drag,
                                                                  .own_slot = &s_slot,
                                                                  .own_viewport = &s_viewport,
                                                                  .own_visible = &s_visible,
                                                                  .own_wires = &s_wires,
                                                                  .args = args});
}

int r2d_skeleton_visible_keyed(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_visible_keyed_called(&(SkeletonStepCfg){.state = &s_state,
                                                                 .own_changes = &s_changes,
                                                                 .own_constraint = &s_constraint,
                                                                 .own_deform = &s_deform,
                                                                 .own_drawn = &s_drawn,
                                                                 .own_event = &s_event,
                                                                 .own_inherit = &s_inherit,
                                                                 .own_key_picks = &s_key_picks,
                                                                 .own_keys_take = &s_keys_take,
                                                                 .own_physics = &s_physics,
                                                                 .own_picture = &s_picture,
                                                                 .own_sequence = &s_sequence,
                                                                 .own_sheet_drag = &s_sheet_drag,
                                                                 .own_slot = &s_slot,
                                                                 .own_viewport = &s_viewport,
                                                                 .own_visible = &s_visible,
                                                                 .args = args});
}

// The Weights view of Spine: the bones that the selected mesh, path, `boundingbox` or clip is bound to, and the actions
// on their weights. The engine is edit_weights.h, and the pane is skeletonview_weights.c.
//
// Bind with an attachment as the selection takes a press on each bone, and binds them all as it ends. Bind with bones
// as the selection takes a press on the attachment. Weld takes a press on the attachment that gives the weights.
//
// The table of the weights comes from the text, once for each text and each selection. An action reads the text again,
// changes that table and writes the block of the attachment as one step of undo. The deform keys follow it. A lock
// belongs to one bone of one attachment, and the text keeps no trace of it

// The Weights tool of Spine: a drag in the viewport changes the weights of the selected bones of the list. Direct moves
// the weights of the selected vertices by the rise of the pointer. The three brushes change each vertex under them, or
// the selected vertices alone.
//
// A stroke works on the table of the pane, from the table at its press. Each move writes the block of the attachment,
// and the moves of one stroke undo as one step. The sliders of the pane change the table in the same way

int r2d_skeleton_weights_flipped(const R2dSkeletonEditorCfg *args)
{
    const unsigned int before =
        skeleton_read_weights_brush(&(SkeletonReadCfg){.state = &s_state, .flips = s_weights_tool.alt});
    s_weights_tool.alt = args->flips;
    return skeleton_read_weighing(&s_read) &&
           (before != skeleton_read_weights_brush(&(SkeletonReadCfg){.state = &s_state, .flips = args->flips}));
}

void r2d_skeleton_weights_boned(const R2dSkeletonEditorCfg *args)
{
    skeleton_edit_weights_boned_called(&(SkeletonEditCfg){
        .state = &s_state, .own_shape = &s_shape, .own_transforms_order = &s_transforms_order, .args = args});
}

void r2d_skeleton_weights_moded(const R2dSkeletonEditorCfg *args)
{
    s_weights_tool.brush = (args->at < R2D_SKELETON_WEIGHTS_BRUSHES) ? args->at : s_weights_tool.brush;
}

void r2d_skeleton_weights_checked(const R2dSkeletonEditorCfg *args)
{
    s_weights_tool.checks ^= (args->at < R2D_SKELETON_WEIGHTS_CHECKS) ? (1u << args->at) : 0u;
}

void r2d_skeleton_weights_begun(const R2dSkeletonEditorCfg *args)
{
    skeleton_call_weights_begun_called(&(SkeletonCallCfg){.state = &s_state,
                                                          .own_weights_other = &s_weights_other,
                                                          .own_weights_table = &s_weights_table,
                                                          .own_weights_tool = &s_weights_tool,
                                                          .args_read = args});
}

unsigned int r2d_skeleton_weights_stroked(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_weights_stroked_called(&(SkeletonStepCfg){.state = &s_state,
                                                                   .own_mesh_made = &s_mesh_made,
                                                                   .own_mesh_text = &s_mesh_text,
                                                                   .own_paths_sources = s_paths_sources,
                                                                   .own_physics = &s_physics,
                                                                   .own_picks = &s_picks,
                                                                   .own_shape = &s_shape,
                                                                   .own_soft = &s_soft,
                                                                   .own_weights = &s_weights,
                                                                   .own_weights_copied_names = s_weights_copied_names,
                                                                   .own_weights_kept = &s_weights_kept,
                                                                   .own_weights_leads = &s_weights_leads,
                                                                   .own_weights_made = &s_weights_made,
                                                                   .own_weights_other = &s_weights_other,
                                                                   .own_weights_set = &s_weights_set,
                                                                   .own_weights_set_made = &s_weights_set_made,
                                                                   .own_weights_stroked = &s_weights_stroked,
                                                                   .own_weights_table = &s_weights_table,
                                                                   .own_weights_tool = &s_weights_tool,
                                                                   .own_weights_welds = &s_weights_welds,
                                                                   .own_weights_work = &s_weights_work,
                                                                   .args = args});
}

int r2d_skeleton_weights_clicked(const R2dSkeletonEditorCfg *args)
{
    SkeletonWeightsTool *const tool = &s_weights_tool;
    if (tool->stroke != WEIGHTS_STROKE_PRESSED)
    {
        skeleton_step_weights_stroke_ended(&(SkeletonStepCfg){.state = &s_state,
                                                              .own_mesh_made = &s_mesh_made,
                                                              .own_mesh_text = &s_mesh_text,
                                                              .own_physics = &s_physics,
                                                              .own_picks = &s_picks,
                                                              .own_weights = &s_weights,
                                                              .own_weights_lines = s_weights_lines,
                                                              .own_weights_locks = s_weights_locks,
                                                              .own_weights_names = s_weights_names,
                                                              .own_weights_others = &s_weights_others,
                                                              .own_weights_set = &s_weights_set,
                                                              .own_weights_set_made = &s_weights_set_made,
                                                              .own_weights_table = &s_weights_table,
                                                              .own_weights_tool = &s_weights_tool,
                                                              .key = args->key});
        return 1;
    }
    tool->stroke = WEIGHTS_STROKE_NONE;
    if (!skeleton_read_weighing(&s_read))
    {
        return 0;
    }
    const R2dSkeletonEditorCfg press = {.x = tool->press[0], .y = tool->press[1], .grip = tool->press[2]};
    unsigned int slot = REDDO2D_NONE;
    unsigned int vertex = REDDO2D_NONE;
    skeleton_work_vertices_nearest(
        &(SkeletonWorkCfg){.state = &s_state, .args = &press, .own_i32 = 1, .slot_out = &slot, .vertex_out = &vertex});
    if ((vertex < REDDO2D_EDIT_VERTICES) && tool->adds && tool->flips &&
        skeleton_work_soft_out(&(SkeletonWorkCfg){.state = &s_state, .own_soft = &s_soft, .vertex = vertex}))
    {
        return 1;
    }
    if (vertex < REDDO2D_EDIT_VERTICES)
    {
        const unsigned long long bit = 1ULL << (vertex % 64u);
        if (!tool->adds)
        {
            skeleton_edit_paths_picks_put(
                &(SkeletonEditCfg){.state = &s_state, .own_shape = &s_shape, .vertex = REDDO2D_NONE});
        }
        s_shape.vertex_picks[vertex / 64u] ^= bit;
        skeleton_call_order_followed(
            &(SkeletonCallCfg){.state = &s_state, .own_transforms_order = &s_transforms_order});
        return 1;
    }
    if (tool->loops && skeleton_act_weights_loop_picked(&(SkeletonActCfg){.state = &s_state,
                                                                          .own_mesh_made = &s_mesh_made,
                                                                          .own_mesh_text = &s_mesh_text,
                                                                          .own_physics = &s_physics,
                                                                          .own_shape = &s_shape,
                                                                          .own_transforms_order = &s_transforms_order,
                                                                          .own_weights = &s_weights,
                                                                          .own_weights_lines = s_weights_lines,
                                                                          .own_weights_locks = s_weights_locks,
                                                                          .own_weights_names = s_weights_names,
                                                                          .own_weights_others = &s_weights_others,
                                                                          .own_weights_set = &s_weights_set,
                                                                          .own_weights_set_made = &s_weights_set_made,
                                                                          .own_weights_table = &s_weights_table,
                                                                          .press_editor_cfg = &press}))
    {
        return 1;
    }
    const unsigned long long line = r2d_skeleton_editor_press(&press);
    for (unsigned int bone = 0u; (line != 0ULL) && (bone < s_weights_table.bones); bone += 1u)
    {
        if (line == (unsigned long long)s_weights_lines[bone])
        {
            const unsigned long long own = 1ULL << bone;
            s_weights.picks = tool->adds ? (s_weights.picks ^ own) : own;
            return 1;
        }
    }
    return 0;
}

int r2d_skeleton_weights_emptied(const R2dSkeletonEditorCfg *args)
{
    return skeleton_edit_weights_emptied_called(&(SkeletonEditCfg){
        .state = &s_state, .own_shape = &s_shape, .own_transforms_order = &s_transforms_order, .args = args});
}

void r2d_skeleton_weights_all(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    const unsigned int vertices = skeleton_read_weighing(&s_read) ? s_weights_table.vertices : 0u;
    for (unsigned int vertex = 0u; vertex < vertices; vertex += 1u)
    {
        s_shape.vertex_picks[vertex / 64u] |= 1ULL << (vertex % 64u);
    }
    skeleton_call_order_followed(&(SkeletonCallCfg){.state = &s_state, .own_transforms_order = &s_transforms_order});
}

int r2d_skeleton_weights_copied(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_weights_copied_called(&(SkeletonStepCfg){.state = &s_state,
                                                                  .own_toast = &s_toast,
                                                                  .own_transforms_order = &s_transforms_order,
                                                                  .own_weights_copied = &s_weights_copied,
                                                                  .own_weights_copied_names = s_weights_copied_names,
                                                                  .own_weights_copied_picks = s_weights_copied_picks,
                                                                  .own_weights_copies = &s_weights_copies,
                                                                  .own_weights_names = s_weights_names,
                                                                  .args = args});
}

int r2d_skeleton_weights_pasted(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_weights_pasted_called(&(SkeletonStepCfg){.state = &s_state,
                                                                  .own_mesh_made = &s_mesh_made,
                                                                  .own_mesh_text = &s_mesh_text,
                                                                  .own_paths_sources = s_paths_sources,
                                                                  .own_physics = &s_physics,
                                                                  .own_picks = &s_picks,
                                                                  .own_shape = &s_shape,
                                                                  .own_toast = &s_toast,
                                                                  .own_transforms_order = &s_transforms_order,
                                                                  .own_weights = &s_weights,
                                                                  .own_weights_copied_names = s_weights_copied_names,
                                                                  .own_weights_kept = &s_weights_kept,
                                                                  .own_weights_leads = &s_weights_leads,
                                                                  .own_weights_lines = s_weights_lines,
                                                                  .own_weights_locks = s_weights_locks,
                                                                  .own_weights_made = &s_weights_made,
                                                                  .own_weights_names = s_weights_names,
                                                                  .own_weights_other = &s_weights_other,
                                                                  .own_weights_other_names = s_weights_other_names,
                                                                  .own_weights_others = &s_weights_others,
                                                                  .own_weights_set = &s_weights_set,
                                                                  .own_weights_set_made = &s_weights_set_made,
                                                                  .own_weights_table = &s_weights_table,
                                                                  .own_weights_welds = &s_weights_welds,
                                                                  .own_weights_work = &s_weights_work,
                                                                  .args = args});
}

void r2d_skeleton_panes_raised(const R2dSkeletonEditorCfg *args)
{
    skeleton_call_panes_raised_called(&(SkeletonCallCfg){.state = &s_state, .own_panes = &s_panes, .args_read = args});
}

void r2d_skeleton_panes_turned(const R2dSkeletonEditorCfg *args)
{
    skeleton_act_panes_turned_called(&(SkeletonActCfg){.state = &s_state,
                                                       .own_mesh_made = &s_mesh_made,
                                                       .own_mesh_text = &s_mesh_text,
                                                       .own_panes = &s_panes,
                                                       .own_physics = &s_physics,
                                                       .own_preview = &s_preview,
                                                       .own_weights = &s_weights,
                                                       .own_weights_lines = s_weights_lines,
                                                       .own_weights_locks = s_weights_locks,
                                                       .own_weights_names = s_weights_names,
                                                       .own_weights_others = &s_weights_others,
                                                       .own_weights_set = &s_weights_set,
                                                       .own_weights_set_made = &s_weights_set_made,
                                                       .own_weights_table = &s_weights_table,
                                                       .args = args});
}

void r2d_skeleton_panes_held(const R2dSkeletonEditorCfg *args)
{
    const int open = (args->at < R2D_SKELETON_PANES) && s_panes.pane[args->at].open;
    s_panes.held = open ? (args->at + 1u) : 0u;
    s_panes.grip[0] = args->x;
    s_panes.grip[1] = args->y;
}

int r2d_skeleton_panes_placed(const R2dSkeletonEditorCfg *args)
{
    return skeleton_call_panes_placed_called(
        &(SkeletonCallCfg){.state = &s_state, .own_panes = &s_panes, .args_read = args});
}

int r2d_skeleton_weights_acted(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_weights_acted_called(&(SkeletonStepCfg){.state = &s_state,
                                                                 .own_mesh_made = &s_mesh_made,
                                                                 .own_mesh_text = &s_mesh_text,
                                                                 .own_paths_sources = s_paths_sources,
                                                                 .own_physics = &s_physics,
                                                                 .own_picks = &s_picks,
                                                                 .own_shape = &s_shape,
                                                                 .own_weights = &s_weights,
                                                                 .own_weights_copied_names = s_weights_copied_names,
                                                                 .own_weights_kept = &s_weights_kept,
                                                                 .own_weights_leads = &s_weights_leads,
                                                                 .own_weights_lines = s_weights_lines,
                                                                 .own_weights_locks = s_weights_locks,
                                                                 .own_weights_made = &s_weights_made,
                                                                 .own_weights_names = s_weights_names,
                                                                 .own_weights_other = &s_weights_other,
                                                                 .own_weights_other_names = s_weights_other_names,
                                                                 .own_weights_others = &s_weights_others,
                                                                 .own_weights_set = &s_weights_set,
                                                                 .own_weights_set_made = &s_weights_set_made,
                                                                 .own_weights_table = &s_weights_table,
                                                                 .own_weights_welds = &s_weights_welds,
                                                                 .own_weights_work = &s_weights_work,
                                                                 .args = args});
}

int r2d_skeleton_weights_opted(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_weights_opted_called(&(SkeletonStepCfg){.state = &s_state,
                                                                 .own_mesh_made = &s_mesh_made,
                                                                 .own_mesh_text = &s_mesh_text,
                                                                 .own_paths_sources = s_paths_sources,
                                                                 .own_physics = &s_physics,
                                                                 .own_picks = &s_picks,
                                                                 .own_shape = &s_shape,
                                                                 .own_weights = &s_weights,
                                                                 .own_weights_copied_names = s_weights_copied_names,
                                                                 .own_weights_kept = &s_weights_kept,
                                                                 .own_weights_leads = &s_weights_leads,
                                                                 .own_weights_lines = s_weights_lines,
                                                                 .own_weights_locks = s_weights_locks,
                                                                 .own_weights_made = &s_weights_made,
                                                                 .own_weights_names = s_weights_names,
                                                                 .own_weights_other = &s_weights_other,
                                                                 .own_weights_other_names = s_weights_other_names,
                                                                 .own_weights_others = &s_weights_others,
                                                                 .own_weights_set = &s_weights_set,
                                                                 .own_weights_set_made = &s_weights_set_made,
                                                                 .own_weights_table = &s_weights_table,
                                                                 .own_weights_welds = &s_weights_welds,
                                                                 .own_weights_work = &s_weights_work,
                                                                 .args = args});
}

int r2d_skeleton_weights_slid(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_weights_slid_called(&(SkeletonStepCfg){.state = &s_state,
                                                                .own_mesh_made = &s_mesh_made,
                                                                .own_mesh_text = &s_mesh_text,
                                                                .own_paths_sources = s_paths_sources,
                                                                .own_physics = &s_physics,
                                                                .own_shape = &s_shape,
                                                                .own_soft = &s_soft,
                                                                .own_weights = &s_weights,
                                                                .own_weights_copied_names = s_weights_copied_names,
                                                                .own_weights_kept = &s_weights_kept,
                                                                .own_weights_leads = &s_weights_leads,
                                                                .own_weights_made = &s_weights_made,
                                                                .own_weights_other = &s_weights_other,
                                                                .own_weights_set = &s_weights_set,
                                                                .own_weights_set_made = &s_weights_set_made,
                                                                .own_weights_stroked = &s_weights_stroked,
                                                                .own_weights_table = &s_weights_table,
                                                                .own_weights_tool = &s_weights_tool,
                                                                .own_weights_welds = &s_weights_welds,
                                                                .own_weights_work = &s_weights_work,
                                                                .args = args});
}

// The numbers of the sliders of the floating panes, as the text boxes of the sliders of Spine. A press on the number of
// a slider opens its field, and a typed number goes into the slider at Enter or Tab. A number can have a fraction, and
// +, * or / before it changes the number that the slider has. Up and Down step it

_Static_assert((R2D_SKELETON_GHOST_SLIDERS <= R2D_SKELETON_PANE_SLIDERS) &&
                   (R2D_SKELETON_WEIGHTS_SLIDERS <= R2D_SKELETON_PANE_SLIDERS),
               "skeleton_editor.c: the sliders of a pane pass R2D_SKELETON_PANE_SLIDERS");

// the number `number` put into the slider `at` of the pane `pane`. 1 where the text of the skeleton changed
static int slider_number_put(unsigned int pane, unsigned int at, float number)
{
    const char *const key = s_skeleton_editor.key;
    int changed = 0;
    if (pane == R2D_SKELETON_PANE_PREVIEW)
    {
        (void)skeleton_call_preview_valued_called(
            &(SkeletonCallCfg){.state = &s_state,
                               .own_preview = &s_preview,
                               .args_read = &(R2dSkeletonEditorCfg){.at = at, .place = number}});
        skeleton_work_preview_released(&(SkeletonWorkCfg){.state = &s_state, .own_preview = &s_preview});
    }
    else if (pane == R2D_SKELETON_PANE_WEIGHTS)
    {
        const float counted = (number - 1.0f) / (WEIGHTS_BONES_MOST - 1.0f);
        const float shared = (at == R2D_SKELETON_WEIGHTS_SIZE)
                                 ? skeleton_read_soft_share(&(SkeletonReadCfg){.state = &s_state, .radius = number})
                                 : (0.01f * number);
        changed = skeleton_step_weights_slid_called(&(SkeletonStepCfg){
            .state = &s_state,
            .own_mesh_made = &s_mesh_made,
            .own_mesh_text = &s_mesh_text,
            .own_paths_sources = s_paths_sources,
            .own_physics = &s_physics,
            .own_shape = &s_shape,
            .own_soft = &s_soft,
            .own_weights = &s_weights,
            .own_weights_copied_names = s_weights_copied_names,
            .own_weights_kept = &s_weights_kept,
            .own_weights_leads = &s_weights_leads,
            .own_weights_made = &s_weights_made,
            .own_weights_other = &s_weights_other,
            .own_weights_set = &s_weights_set,
            .own_weights_set_made = &s_weights_set_made,
            .own_weights_stroked = &s_weights_stroked,
            .own_weights_table = &s_weights_table,
            .own_weights_tool = &s_weights_tool,
            .own_weights_welds = &s_weights_welds,
            .own_weights_work = &s_weights_work,
            .args = &(R2dSkeletonEditorCfg){
                .key = key,
                .at = at,
                .place =
                    skeleton_read_weights_counts(&(SkeletonReadCfg){.state = &s_state, .at = at}) ? counted : shared}});
        skeleton_step_weights_released(&(SkeletonStepCfg){.state = &s_state,
                                                          .own_mesh_made = &s_mesh_made,
                                                          .own_mesh_text = &s_mesh_text,
                                                          .own_physics = &s_physics,
                                                          .own_picks = &s_picks,
                                                          .own_weights = &s_weights,
                                                          .own_weights_lines = s_weights_lines,
                                                          .own_weights_locks = s_weights_locks,
                                                          .own_weights_names = s_weights_names,
                                                          .own_weights_others = &s_weights_others,
                                                          .own_weights_set = &s_weights_set,
                                                          .own_weights_set_made = &s_weights_set_made,
                                                          .own_weights_table = &s_weights_table,
                                                          .own_weights_tool = &s_weights_tool});
    }
    else if (pane == R2D_SKELETON_PANE_MESH_TOOLS)
    {
        skeleton_step_soft_slid_called(&(SkeletonStepCfg){
            .state = &s_state,
            .own_soft = &s_soft,
            .args = &(R2dSkeletonEditorCfg){
                .at = at,
                .place = (at == R2D_SKELETON_SOFT_SIZE)
                             ? skeleton_read_soft_share(&(SkeletonReadCfg){.state = &s_state, .radius = number})
                             : (0.01f * number)}});
        skeleton_work_soft_released(&(SkeletonWorkCfg){.state = &s_state, .own_soft = &s_soft});
    }
    else if (pane == R2D_SKELETON_PANE_PLAYBACK)
    {
        // a number below 0 is 0, and the slider keeps the number inside its ends
        skeleton_call_playback_slid_called(&(SkeletonCallCfg){
            .state = &s_state,
            .own_playback = &s_playback,
            .args_read = &(R2dSkeletonEditorCfg){
                .at = at,
                .to = (unsigned int)arith_round_f32(arith_clamp_f32(number, 0.0f, (float)R2D_SKELETON_FRAMES_MOST))}});
        changed = r2d_skeleton_playback_released(&(R2dSkeletonEditorCfg){.key = key});
    }
    else if (pane == R2D_SKELETON_PANE_AUDIO)
    {
        // the volume goes from 0 to 100
        const float volume = arith_clamp_f32(number, 0.0f, (float)R2D_SKELETON_AUDIO_VOLUME_MOST);
        EMBED_CALL(r2d_skeleton_audio.loudness, R2dSkeletonAudioCfg, .volume = (unsigned int)arith_round_f32(volume),
                   .muted = skeleton_read_audio_shown(&s_read).muted);
    }
    else if (pane == R2D_SKELETON_PANE_EXPORT)
    {
        // a number below 0 is 0, and the panel stops at the last frame
        EMBED_CALL(r2d_skeleton_export_preview.framed, R2dSkeletonExportPreviewCfg,
                   .at = (unsigned int)arith_round_f32(arith_clamp_f32(number, 0.0f, (float)(1u << 20u))));
    }
    else
    {
        skeleton_work_ghosts_number_put(
            &(SkeletonWorkCfg){.state = &s_state, .own_ghosts = &s_ghosts, .at = at, .number_f32 = number});
    }
    return changed;
}

static int skeleton_editor_slider_typed(unsigned int at, const char *text, unsigned long long length)
{
    unsigned int place = 0u;
    const unsigned int pane =
        skeleton_call_slider_pane(&(SkeletonCallCfg){.state = &s_state, .at = at, .place_out = &place});
    char act = '=';
    float operand = 0.0f;
    if ((pane == R2D_SKELETON_PANES) || !EMBED_CALL(r2d_skeleton_number.read, R2dSkeletonNumberCfg, .text = text,
                                                    .length = length, .act_out = &act, .number_out = &operand))
    {
        return 0;
    }
    return slider_number_put(pane, place,
                             EMBED_CALL(r2d_skeleton_number.acted, R2dSkeletonNumberCfg, .act = act,
                                        .number = skeleton_read_slider_number(
                                            &(SkeletonReadCfg){.state = &s_state, .pane = pane, .at = place}),
                                        .operand = operand));
}

static int skeleton_editor_slider_stepped(unsigned int at, float steps)
{
    unsigned int place = 0u;
    const unsigned int pane =
        skeleton_call_slider_pane(&(SkeletonCallCfg){.state = &s_state, .at = at, .place_out = &place});
    return (pane != R2D_SKELETON_PANES) &&
           slider_number_put(
               pane, place,
               skeleton_read_slider_number(&(SkeletonReadCfg){.state = &s_state, .pane = pane, .at = place}) + steps);
}

void r2d_skeleton_weights_picked(const R2dSkeletonEditorCfg *args)
{
    skeleton_call_weights_picked_called(
        &(SkeletonCallCfg){.state = &s_state, .own_weights = &s_weights, .args_read = args});
}

void r2d_skeleton_weights_locked(const R2dSkeletonEditorCfg *args)
{
    skeleton_call_weights_locked_called(&(SkeletonCallCfg){.state = &s_state,
                                                           .own_weights_lock_count = &s_weights_lock_count,
                                                           .own_weights_locks = s_weights_locks,
                                                           .own_weights_names = s_weights_names,
                                                           .own_weights_table = &s_weights_table,
                                                           .args_read = args});
}

int r2d_skeleton_weights_ordered(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_weights_ordered_called(&(SkeletonStepCfg){.state = &s_state,
                                                                   .own_mesh_made = &s_mesh_made,
                                                                   .own_mesh_text = &s_mesh_text,
                                                                   .own_paths_sources = s_paths_sources,
                                                                   .own_physics = &s_physics,
                                                                   .own_picks = &s_picks,
                                                                   .own_shape = &s_shape,
                                                                   .own_weights = &s_weights,
                                                                   .own_weights_copied_names = s_weights_copied_names,
                                                                   .own_weights_kept = &s_weights_kept,
                                                                   .own_weights_leads = &s_weights_leads,
                                                                   .own_weights_lines = s_weights_lines,
                                                                   .own_weights_locks = s_weights_locks,
                                                                   .own_weights_made = &s_weights_made,
                                                                   .own_weights_names = s_weights_names,
                                                                   .own_weights_other = &s_weights_other,
                                                                   .own_weights_other_names = s_weights_other_names,
                                                                   .own_weights_others = &s_weights_others,
                                                                   .own_weights_set = &s_weights_set,
                                                                   .own_weights_set_made = &s_weights_set_made,
                                                                   .own_weights_table = &s_weights_table,
                                                                   .own_weights_welds = &s_weights_welds,
                                                                   .own_weights_work = &s_weights_work,
                                                                   .args = args});
}

void r2d_skeleton_weights_scrolled(const R2dSkeletonEditorCfg *args)
{
    const unsigned int bones = skeleton_read_weights_listed(&s_read);
    const long long most = (bones > R2D_SKELETON_WEIGHTS_ROWS) ? (long long)(bones - R2D_SKELETON_WEIGHTS_ROWS) : 0LL;
    const long long asked = (long long)s_weights.first + (long long)args->rows;
    // the first row lies between 0 and the count of the bones
    s_weights.first = (unsigned int)((asked < 0LL) ? 0LL : ((asked > most) ? most : asked));
}

int r2d_skeleton_weights_pressed(const R2dSkeletonEditorCfg *args)
{
    return skeleton_step_weights_pressed_called(&(SkeletonStepCfg){.state = &s_state,
                                                                   .own_ghosts = &s_ghosts,
                                                                   .own_mesh_made = &s_mesh_made,
                                                                   .own_mesh_text = &s_mesh_text,
                                                                   .own_paths_sources = s_paths_sources,
                                                                   .own_physics = &s_physics,
                                                                   .own_picks = &s_picks,
                                                                   .own_shape = &s_shape,
                                                                   .own_toast = &s_toast,
                                                                   .own_weights = &s_weights,
                                                                   .own_weights_copied_names = s_weights_copied_names,
                                                                   .own_weights_kept = &s_weights_kept,
                                                                   .own_weights_leads = &s_weights_leads,
                                                                   .own_weights_lines = s_weights_lines,
                                                                   .own_weights_locks = s_weights_locks,
                                                                   .own_weights_made = &s_weights_made,
                                                                   .own_weights_names = s_weights_names,
                                                                   .own_weights_other = &s_weights_other,
                                                                   .own_weights_other_names = s_weights_other_names,
                                                                   .own_weights_others = &s_weights_others,
                                                                   .own_weights_set = &s_weights_set,
                                                                   .own_weights_set_made = &s_weights_set_made,
                                                                   .own_weights_table = &s_weights_table,
                                                                   .own_weights_welds = &s_weights_welds,
                                                                   .own_weights_work = &s_weights_work,
                                                                   .own_wires = &s_wires,
                                                                   .args = args});
}

// the transitions as jobs, whose ring runs each one whole. A module gives no context but for the pick of a row
static void tree_read_job(void *context)
{
    (void)context;
    skeleton_editor_tree_read();
}

static void tree_followed_job(void *context)
{
    (void)context;
    (void)skeleton_editor_tree_followed();
}

static void frame_read_job(void *context)
{
    (void)context;
    skeleton_editor_frame_read();
}

static void sheet_read_job(void *context)
{
    (void)context;
    skeleton_editor_sheet_read();
}

static void selection_sorted_job(void *context)
{
    (void)context;
    skeleton_editor_selection_sorted();
}

static void changes_cleared_job(void *context)
{
    (void)context;
    skeleton_editor_changes_cleared();
}

static void changes_followed_job(void *context)
{
    (void)context;
    skeleton_editor_changes_followed();
}

static void tree_picked_job(void *context)
{
    r2d_skeleton_editor_tree_picked((const R2dSkeletonEditorCfg *)context);
}

static const SkeletonJobs s_jobs = {
    .ring = &s_jobs_ring,
    .tree_read = tree_read_job,
    .tree_followed = tree_followed_job,
    .frame_read = frame_read_job,
    .sheet_read = sheet_read_job,
    .selection_sorted = selection_sorted_job,
    .changes_cleared = changes_cleared_job,
    .changes_followed = changes_followed_job,
    .tree_picked = tree_picked_job,
};

static const SkeletonState s_state = {
    .jobs = &s_jobs,
    .bone = &s_bone,
    .bone_keys = s_bone_keys,
    .bone_keys_count = &s_bone_keys_count,
    .bone_looks = s_bone_looks,
    .bones = &s_bones,
    .box_edge = &s_box_edge,
    .camera = &s_camera,
    .choose = &s_choose,
    .color = &s_color,
    .color_text = s_color_text,
    .compensate = &s_compensate,
    .constraint = &s_constraint,
    .constraint_picks = &s_constraint_picks,
    .cursor_held = &s_cursor_held,
    .cursor_line = &s_cursor_line,
    .curve_drag = &s_curve_drag,
    .deform = &s_deform,
    .drawn = &s_drawn,
    .event = &s_event,
    .favor = &s_favor,
    .ghosts = &s_ghosts,
    .graph_store = &s_graph_store,
    .handles = &s_handles,
    .hidden = &s_hidden,
    .highlight = &s_highlight,
    .inherit = &s_inherit,
    .metrics = &s_metrics,
    .new = &s_new,
    .options_turned = &s_options_turned,
    .origin = &s_origin,
    .outline = &s_outline,
    .panes = &s_panes,
    .physics = &s_physics,
    .picture = &s_picture,
    .playback = &s_playback,
    .position = &s_position,
    .preview = &s_preview,
    .region_drag = &s_region_drag,
    .replace = &s_replace,
    .separate = &s_separate,
    .sequence = &s_sequence,
    .chain = &s_skeleton_chain,
    .viewport = &s_viewport,
    .tools = &s_tools,
    .tree = &s_tree,
    .picked = &s_picked,
    .play = &s_play,
    .dopesheet = &s_dopesheet,
    .key_picks = &s_key_picks,
    .changes = &s_changes,
    .graph = &s_graph,
    .field = &s_field,
    .picks = &s_picks,
    .shape = &s_shape,
    .editor = &s_skeleton_editor,
    .mesh_edit = &s_skeleton_mesh,
    .skins = &s_skins,
    .slot = &s_slot,
    .soft = &s_soft,
    .split = &s_split,
    .tab_count = &s_tab_count,
    .tabs = s_tabs,
    .timeline = &s_timeline,
    .transforms = &s_transforms,
    .tree_edit = &s_tree_edit,
    .values = &s_values,
    .vertex_drag = &s_vertex_drag,
    .visible = &s_visible,
    .weights = &s_weights,
    .weights_others = &s_weights_others,
    .weights_table = &s_weights_table,
    .weights_tool = &s_weights_tool,
    .wires = &s_wires,
    .bone_length = s_bone_length,
    .bones_vertices = &s_bones_vertices,
    .copied = &s_copied,
    .ghost_list = s_ghost_list,
    .glide = &s_glide,
    .keys_take = &s_keys_take,
    .offset_kept = &s_offset_kept,
    .options_tags = s_options_tags,
    .picture_pixels = s_picture_pixels,
    .row_sets = &s_row_sets,
    .selects = &s_selects,
    .sheet_selected = s_sheet_selected,
    .split_text = s_split_text,
    .tint = &s_tint,
    .transforms_order = &s_transforms_order,
    .transforms_set = &s_transforms_set,
    .transforms_vertices = &s_transforms_vertices,
    .vertex_write = &s_vertex_write,
    .vertices_taken = &s_vertices_taken,
    .weights_leads = &s_weights_leads,
    .weights_lock_count = &s_weights_lock_count,
    .weights_locks = s_weights_locks,
    .weights_made = &s_weights_made,
    .weights_names = s_weights_names,
    .weights_other = &s_weights_other,
    .adjust_kept = &s_adjust_kept,
    .bone_set = &s_bone_set,
    .clipboard = &s_clipboard,
    .files_browsing = &s_files_browsing,
    .mesh_made = &s_mesh_made,
    .mesh_text = &s_mesh_text,
    .parent_count = &s_parent_count,
    .parent_names = s_parent_names,
    .sheet_drag = &s_sheet_drag,
    .drag = &s_skeleton_drag,
    .slot_vertices = &s_slot_vertices,
    .toast = &s_toast,
    .twins = s_twins,
    .values_set = &s_values_set,
    .weights_copied = &s_weights_copied,
    .weights_copied_names = s_weights_copied_names,
    .weights_copies = &s_weights_copies,
    .weights_lines = s_weights_lines,
    .weights_set = &s_weights_set,
    .weights_set_made = &s_weights_set_made,
    .compensate_made = &s_compensate_made,
    .deform_taken = &s_deform_taken,
    .rows_staying = &s_rows_staying,
    .bone_lengths = s_bone_lengths,
    .constraint_picks_last = &s_constraint_picks_last,
    .ghosts_spare = s_ghosts_spare,
    .keys_under = s_keys_under,
    .mesh_borders = s_mesh_borders,
    .paths_made = &s_paths_made,
    .paths_sources = s_paths_sources,
    .paths_taken = &s_paths_taken,
    .sync_count = &s_sync_count,
    .sync_curves = s_sync_curves,
    .transforms_alone = &s_transforms_alone,
    .weights_copied_picks = s_weights_copied_picks,
    .weights_kept = &s_weights_kept,
    .weights_stroked = &s_weights_stroked,
    .weights_welds = &s_weights_welds,
    .weights_work = &s_weights_work,
    .mesh_line = s_mesh_line,
    .pose_shown = s_pose_shown,
    .drag_set = &s_skeleton_drag_set,
    .slider_text = s_slider_text,
    .tint_words = s_tint_words,
    .vertices_pressed = &s_vertices_pressed,
    .weights_bone_at = s_weights_bone_at,
    .weights_meshes = s_weights_meshes,
    .weights_other_names = s_weights_other_names,
    .weights_rows = s_weights_rows,
};
static const SkeletonReadCfg s_read = {.state = &s_state};
