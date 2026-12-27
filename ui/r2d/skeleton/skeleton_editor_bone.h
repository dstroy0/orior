// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_bone.h: the calls of the skeleton editor (skeleton_editor.h) for the tools on bones, slots, events
// and constraints
#ifndef R2D_SKELETON_EDITOR_BONE_H
#define R2D_SKELETON_EDITOR_BONE_H
#include "skeleton_shown.h"

// Each option of Compensation that the bits `at` of REDDO2D_COMPENSATE_* name turned on or off
// (skeleton_editor.c)
void r2d_skeleton_compensate_turned(const R2dSkeletonEditorCfg *args);

// the call of Compensation
typedef struct
{
    void (*turned)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonCompensateNs;
EMBED_TABLE_LAYOUT(R2dSkeletonCompensateNs, turned);
EMBED_TABLE_STORAGE R2dSkeletonCompensateNs r2d_skeleton_compensate EMBED_UNUSED = {
    .turned = r2d_skeleton_compensate_turned,
};

// Copy of Spine: the clipboard keeps the selected keys of the active animation, each with its statement and its
// curve. The text stays. 1, or 0 where the selection holds no key or the clipboard has no room
int r2d_skeleton_clip_copied(const R2dSkeletonEditorCfg *args);
// Cut of Spine: a copy of the selected keys, then their delete as one step of undo. 1 where the text changed
int r2d_skeleton_clip_cut(const R2dSkeletonEditorCfg *args);
// Paste of Spine: the keys of the clipboard put into the active animation at the frame on show. Each keeps its time
// from the first of them, and a key of the same timeline at that time goes. The pasted keys become the selection,
// as one step of undo. 1 where the text changed
int r2d_skeleton_clip_pasted(const R2dSkeletonEditorCfg *args);
// Paste Keys Hold of Spine: the same paste. The curve from a key to a pasted key after it is then linear, where the two
// have one value. All of it is one step of undo. 1 where the text changed
int r2d_skeleton_clip_pasted_hold(const R2dSkeletonEditorCfg *args);

// The field `at`, R2D_SKELETON_FIELD_*, opened with its number selected. A box opens empty where the range has no such
// end
void r2d_skeleton_field_opened(const R2dSkeletonEditorCfg *args);
// The `length` bytes of `text` typed into the open field. Digits go over the selection, or after the digits. Another
// byte, or digits past the room of the field, change nothing. 1 where a field is open, else 0
int r2d_skeleton_field_typed(const R2dSkeletonEditorCfg *args);
// The key `name` pressed in the open field. Backspace erases, Enter or Tab puts the number, and Escape closes the
// field. The frame field shows its frame, and a box sets its end, or clears it where it is empty. A field of a tool
// puts its value, and an arrow key steps it. 0 where no field is open, 2 where a value changed, and else 1
int r2d_skeleton_field_key(const R2dSkeletonEditorCfg *args);
// the open field closed with no change
void r2d_skeleton_field_closed(const R2dSkeletonEditorCfg *args);
// Loop Start of Spine for `at` 0, and End for 1. The end goes to the frame on show, or clears where the range holds it
void r2d_skeleton_loop_set(const R2dSkeletonEditorCfg *args);

// the fields of the bar of the Dopesheet and the ends of the loop range
typedef struct
{
    void (*opened)(const R2dSkeletonEditorCfg *args);
    int (*typed)(const R2dSkeletonEditorCfg *args);
    int (*key)(const R2dSkeletonEditorCfg *args);
    void (*closed)(const R2dSkeletonEditorCfg *args);
    void (*loop_set)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonFieldNs;
EMBED_TABLE_LAYOUT(R2dSkeletonFieldNs, opened, typed, key, closed, loop_set);
EMBED_TABLE_STORAGE R2dSkeletonFieldNs r2d_skeleton_field EMBED_UNUSED = {
    .opened = r2d_skeleton_field_opened,
    .typed = r2d_skeleton_field_typed,
    .key = r2d_skeleton_field_key,
    .closed = r2d_skeleton_field_closed,
    .loop_set = r2d_skeleton_loop_set,
};

// A press on the number field `at` of the transform tools, at the height `y` in pixels. It opens the field, and a drag
// can begin there (skeleton_editor.c)
void r2d_skeleton_value_pressed(const R2dSkeletonEditorCfg *args);
// 1 while a press holds a number field
int r2d_skeleton_value_held(const R2dSkeletonEditorCfg *args);
// The drag of that field to the height `y` in pixels. Up makes the value greater. REDDO2D_EDIT_ANGLE in `keep`, for
// Shift, makes the steps smaller. The writes of one drag undo as one step. 1 where the bone changed
int r2d_skeleton_value_dragged(const R2dSkeletonEditorCfg *args);
// The wheel turned `rows` rows over the field `at`, one step for a turn, with `keep` as for the drag. 1 where the bone
// changed
int r2d_skeleton_value_turned(const R2dSkeletonEditorCfg *args);
// The key `name` with no field open. An arrow key steps the value of the picked tool. Left and Right take
// the first number, and Up and Down the second. Shift makes the step smaller. Up moves the bone up the screen.
//
// 0 for another key, with no bone as the selection or with the Pose tool. 2 where the bone changed, and else 1
int r2d_skeleton_value_keyed(const R2dSkeletonEditorCfg *args);
// Scale X Flip of Spine 4.3 for `at` 0, and Scale Y Flip for 1. The scale of each selected bone or attachment takes the
// other sign. 1 where the selection changed
int r2d_skeleton_value_flipped(const R2dSkeletonEditorCfg *args);
// Bone Order Up of Spine 4.3 for `at` 0, and Bone Order Down for 1, in setup mode. Each selected bone draws one place
// later or earlier. 1 where the text changed
int r2d_skeleton_value_ordered(const R2dSkeletonEditorCfg *args);

typedef struct
{
    void (*pressed)(const R2dSkeletonEditorCfg *args);
    int (*held)(const R2dSkeletonEditorCfg *args);
    int (*dragged)(const R2dSkeletonEditorCfg *args);
    int (*turned)(const R2dSkeletonEditorCfg *args);
    int (*keyed)(const R2dSkeletonEditorCfg *args);
    int (*flipped)(const R2dSkeletonEditorCfg *args);
    int (*ordered)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonValueNs;
EMBED_TABLE_LAYOUT(R2dSkeletonValueNs, pressed, held, dragged, turned, keyed, flipped, ordered);
EMBED_TABLE_STORAGE R2dSkeletonValueNs r2d_skeleton_value EMBED_UNUSED = {
    .pressed = r2d_skeleton_value_pressed,
    .held = r2d_skeleton_value_held,
    .dragged = r2d_skeleton_value_dragged,
    .turned = r2d_skeleton_value_turned,
    .keyed = r2d_skeleton_value_keyed,
    .flipped = r2d_skeleton_value_flipped,
    .ordered = r2d_skeleton_value_ordered,
};

// The camera `at`, R2D_SKELETON_CAMERA_*, at the zoom `zoom`, with the place `x`, `y` of the frame at its middle. A
// zoom of 0 fits the whole frame. A move of a pan gives its time `now_ms`, and each other call ends the momentum of the
// pan before (skeleton_editor.c)
void r2d_skeleton_camera_placed(const R2dSkeletonEditorCfg *args);
// The pan released at the time `now_ms`. With Pan momentum on, a fast pan goes on for a moment. The time 0 is that of a
// new press, which ends the momentum (skeleton_editor.c)
void r2d_skeleton_camera_released(const R2dSkeletonEditorCfg *args);
// the rulers of the viewport turned on or off (skeleton_editor.c)
void r2d_skeleton_camera_ruled(const R2dSkeletonEditorCfg *args);

typedef struct
{
    void (*placed)(const R2dSkeletonEditorCfg *args);
    void (*released)(const R2dSkeletonEditorCfg *args);
    void (*ruled)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonCameraNs;
EMBED_TABLE_LAYOUT(R2dSkeletonCameraNs, placed, released, ruled);
EMBED_TABLE_STORAGE R2dSkeletonCameraNs r2d_skeleton_camera EMBED_UNUSED = {
    .placed = r2d_skeleton_camera_placed,
    .released = r2d_skeleton_camera_released,
    .ruled = r2d_skeleton_camera_ruled,
};

// The viewport option `at` turned on or off: a kind times R2D_SKELETON_OPTION_COLUMNS, and then the column
// (skeleton_editor.c)
void r2d_skeleton_options_turned(const R2dSkeletonEditorCfg *args);

typedef struct
{
    void (*turned)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonOptionsNs;
EMBED_TABLE_LAYOUT(R2dSkeletonOptionsNs, turned);
EMBED_TABLE_STORAGE R2dSkeletonOptionsNs r2d_skeleton_options EMBED_UNUSED = {
    .turned = r2d_skeleton_options_turned,
};

// The part `at` of the color of the picked `slot` keyed at the frame on show, R2D_SKELETON_SLOT_COLOR or _ALPHA. With
// Separate off, one key holds both. 1 where the text changed (skeleton_editor.c)
int r2d_skeleton_slot_keyed(const R2dSkeletonEditorCfg *args);
// Tint Black of each selected `slot` turned on or off, with its color keys in each animation, as one step of undo. 1
// where the text changed (skeleton_editor.c)
int r2d_skeleton_slot_tinted(const R2dSkeletonEditorCfg *args);
// The blend `at` of REDDO2D_BLEND_* given to each selected `slot`. 1 where the text changed (skeleton_editor.c)
int r2d_skeleton_slot_blended(const R2dSkeletonEditorCfg *args);
// Separate of the color and the alpha of each selected `slot` turned on or off, for the active animation. 1 where the
// text changed (skeleton_editor.c)
int r2d_skeleton_slot_separated(const R2dSkeletonEditorCfg *args);

typedef struct
{
    int (*keyed)(const R2dSkeletonEditorCfg *args);
    int (*tinted)(const R2dSkeletonEditorCfg *args);
    int (*blended)(const R2dSkeletonEditorCfg *args);
    int (*separated)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonSlotNs;
EMBED_TABLE_LAYOUT(R2dSkeletonSlotNs, keyed, tinted, blended, separated);
EMBED_TABLE_STORAGE R2dSkeletonSlotNs r2d_skeleton_slot EMBED_UNUSED = {
    .keyed = r2d_skeleton_slot_keyed,
    .tinted = r2d_skeleton_slot_tinted,
    .blended = r2d_skeleton_slot_blended,
    .separated = r2d_skeleton_slot_separated,
};

// New Event of Spine in the text of the view `key`, as one step of undo. The new event becomes the pick. With a file
// under Audio as the pick, the event takes the name and the path of the file. The answer is the line of its statement
// from 1, or 0 where the text does not change (skeleton_editor.c)
unsigned int r2d_skeleton_event_made(const R2dSkeletonEditorCfg *args);
// The event of the row `at` of the tree keyed at the frame on show with its values on show. 1 where the text changed
// (skeleton_editor.c)
int r2d_skeleton_event_keyed(const R2dSkeletonEditorCfg *args);

typedef struct
{
    unsigned int (*made)(const R2dSkeletonEditorCfg *args);
    int (*keyed)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonEventNs;
EMBED_TABLE_LAYOUT(R2dSkeletonEventNs, made, keyed);
EMBED_TABLE_STORAGE R2dSkeletonEventNs r2d_skeleton_event EMBED_UNUSED = {
    .made = r2d_skeleton_event_made,
    .keyed = r2d_skeleton_event_keyed,
};

// A press on the row `at` of the properties of the picked constraint: a check, the word `to` of a choice, Match, or
// Link sliders. Reset and Reset All bring the physics of the viewport and of the Preview to rest. Simulate and
// Deterministic turn how the viewport takes the physics. 1 where the text changed (skeleton_editor.c). The next three
// are in that file too
int r2d_skeleton_constraint_pressed(const R2dSkeletonEditorCfg *args);
// The check `at` of the physics of the viewport turned, R2D_SKELETON_PHYSICS_SIMULATE or
// R2D_SKELETON_PHYSICS_DETERMINISTIC
void r2d_skeleton_constraint_switched(const R2dSkeletonEditorCfg *args);
// The bones or the target of the name in the row `at`. The bones become the selection. The answer is the line of the
// first one from 1, 0 for none
unsigned long long r2d_skeleton_constraint_named(const R2dSkeletonEditorCfg *args);
// The timeline of the row `at` keyed at the frame on show with its values on show. 1 where the text changed
int r2d_skeleton_constraint_keyed(const R2dSkeletonEditorCfg *args);
// Global of the row `at` turned in the statement. 1 where the text changed
int r2d_skeleton_constraint_globaled(const R2dSkeletonEditorCfg *args);
// A wire of the grid of the picked transform constraint turned on or off, in setup mode. It goes from the
// property `at` of the target to the property `to` of the bones. 1 where the text changed (skeleton_step_grid.c)
int r2d_skeleton_constraint_mapped(const R2dSkeletonEditorCfg *args);
// The constraint of the row `at` under Constraints put into the gap over the row `to`, in setup mode. The row after the
// last one of the group is the end of the list. The constraint goes into the folder of the gap, and `part` is the depth
// of the pointer there (skeleton_folder.h). 1 where the text changed (skeleton_editor.c). The next one is Reset, in
// that file too. With a folder as the pick, Reset takes the constraints of the folder alone
int r2d_skeleton_constraint_ordered(const R2dSkeletonEditorCfg *args);
int r2d_skeleton_constraint_settled(const R2dSkeletonEditorCfg *args);
// Copy of the settings of the picked constraint, 1 where there is one. With `on` 0 the copy goes, as another copy is
// newer. The paste gives them to each selected constraint of the same kind, with its bones, its target and its order
// kept. The answer is one of R2D_SKELETON_PASTE_*: NONE with nothing copied, or whether the text changed
int r2d_skeleton_constraint_copied(const R2dSkeletonEditorCfg *args);
#define R2D_SKELETON_PASTE_NONE 0u
#define R2D_SKELETON_PASTE_TAKEN 1u
#define R2D_SKELETON_PASTE_WRITTEN 2u
unsigned int r2d_skeleton_constraint_pasted(const R2dSkeletonEditorCfg *args);
// The row under Constraints of the annotation `to` of the row `at`, the count of the rows for none
// (skeleton_editor.c)
unsigned int r2d_skeleton_constraint_noted(const R2dSkeletonEditorCfg *args);

typedef struct
{
    int (*pressed)(const R2dSkeletonEditorCfg *args);
    void (*switched)(const R2dSkeletonEditorCfg *args);
    unsigned long long (*named)(const R2dSkeletonEditorCfg *args);
    int (*keyed)(const R2dSkeletonEditorCfg *args);
    int (*globaled)(const R2dSkeletonEditorCfg *args);
    int (*mapped)(const R2dSkeletonEditorCfg *args);
    int (*ordered)(const R2dSkeletonEditorCfg *args);
    int (*settled)(const R2dSkeletonEditorCfg *args);
    int (*copied)(const R2dSkeletonEditorCfg *args);
    unsigned int (*pasted)(const R2dSkeletonEditorCfg *args);
    unsigned int (*noted)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonConstraintNs;
EMBED_TABLE_LAYOUT(R2dSkeletonConstraintNs, pressed, switched, named, keyed, globaled, mapped, ordered, settled, copied,
                   pasted, noted);
EMBED_TABLE_STORAGE R2dSkeletonConstraintNs r2d_skeleton_constraint EMBED_UNUSED = {
    .pressed = r2d_skeleton_constraint_pressed,
    .switched = r2d_skeleton_constraint_switched,
    .named = r2d_skeleton_constraint_named,
    .keyed = r2d_skeleton_constraint_keyed,
    .globaled = r2d_skeleton_constraint_globaled,
    .mapped = r2d_skeleton_constraint_mapped,
    .ordered = r2d_skeleton_constraint_ordered,
    .settled = r2d_skeleton_constraint_settled,
    .copied = r2d_skeleton_constraint_copied,
    .pasted = r2d_skeleton_constraint_pasted,
    .noted = r2d_skeleton_constraint_noted,

};

// The `slot` of the row `at` under Draw Order put into the gap over the row `to`. The row after the last one is the end
// of the list. Setup mode
// writes the new order. Animate mode holds it as a change, or keys it with Auto Key. 1 where the text changed
// (skeleton_editor.c). The next three are in that file too
int r2d_skeleton_draw_order_placed(const R2dSkeletonEditorCfg *args);
// 1 where the selection has a `slot`: the picked `slot`, or that of the picked attachment
int r2d_skeleton_draw_order_offered(const R2dSkeletonEditorCfg *args);
// that `slot` moved by `steps` places toward the front, or toward the back below 0, as far as the list goes
int r2d_skeleton_draw_order_stepped(const R2dSkeletonEditorCfg *args);
// The draw order on show keyed at the frame on show. With the row `at` a folder of slots, the key has the slots of the
// folder alone. 1 where the text changed
int r2d_skeleton_draw_order_keyed(const R2dSkeletonEditorCfg *args);

typedef struct
{
    int (*placed)(const R2dSkeletonEditorCfg *args);
    int (*offered)(const R2dSkeletonEditorCfg *args);
    int (*stepped)(const R2dSkeletonEditorCfg *args);
    int (*keyed)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonDrawOrderNs;
EMBED_TABLE_LAYOUT(R2dSkeletonDrawOrderNs, placed, offered, stepped, keyed);
EMBED_TABLE_STORAGE R2dSkeletonDrawOrderNs r2d_skeleton_draw_order EMBED_UNUSED = {
    .placed = r2d_skeleton_draw_order_placed,
    .offered = r2d_skeleton_draw_order_offered,
    .stepped = r2d_skeleton_draw_order_stepped,
    .keyed = r2d_skeleton_draw_order_keyed,
};

// The pane `at` of R2D_SKELETON_BONE_PANE_* opened, or closed where it is open (skeleton_editor.c). The next
// calls are in that file too
void r2d_skeleton_bone_color_opened(const R2dSkeletonEditorCfg *args);
// The icon `name` given to each selected bone, empty for the shape of a bone. 1 where the text changed
int r2d_skeleton_bone_color_iconed(const R2dSkeletonEditorCfg *args);
// A press on the part `at` of the picker, whether a press holds a part, and the move to the place `x`, `y` of the part.
// The place goes from 0 to 1 on each side. The move answers 1 where the text changed
void r2d_skeleton_bone_color_pressed(const R2dSkeletonEditorCfg *args);
int r2d_skeleton_bone_color_held(const R2dSkeletonEditorCfg *args);
int r2d_skeleton_bone_color_dragged(const R2dSkeletonEditorCfg *args);

typedef struct
{
    void (*opened)(const R2dSkeletonEditorCfg *args);
    int (*iconed)(const R2dSkeletonEditorCfg *args);
    void (*pressed)(const R2dSkeletonEditorCfg *args);
    int (*held)(const R2dSkeletonEditorCfg *args);
    int (*dragged)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonBoneColorNs;
EMBED_TABLE_LAYOUT(R2dSkeletonBoneColorNs, opened, iconed, pressed, held, dragged);
EMBED_TABLE_STORAGE R2dSkeletonBoneColorNs r2d_skeleton_bone_color EMBED_UNUSED = {
    .opened = r2d_skeleton_bone_color_opened,
    .iconed = r2d_skeleton_bone_color_iconed,
    .pressed = r2d_skeleton_bone_color_pressed,
    .held = r2d_skeleton_bone_color_held,
    .dragged = r2d_skeleton_bone_color_dragged,
};

// The pane of Split of Spine opened for the selected bones, or closed (skeleton_editor.c). The next calls
// are in that file too
void r2d_skeleton_split_opened(const R2dSkeletonEditorCfg *args);
void r2d_skeleton_split_closed(const R2dSkeletonEditorCfg *args);
// the option `at` of REDDO2D_SPLIT_* turned on or off
void r2d_skeleton_split_turned(const R2dSkeletonEditorCfg *args);
// The number of bones at the share `place` of the slider, which the press then holds. The next answers 1 while it does
void r2d_skeleton_split_slid(const R2dSkeletonEditorCfg *args);
int r2d_skeleton_split_held(const R2dSkeletonEditorCfg *args);
// The selected bones of the view `key` split as the pane has it, as one step of undo, and the pane closed. They stay
// the selection. The line of the bone on show from 1, or 0 where the text does not change
unsigned int r2d_skeleton_split_put(const R2dSkeletonEditorCfg *args);

typedef struct
{
    void (*opened)(const R2dSkeletonEditorCfg *args);
    void (*closed)(const R2dSkeletonEditorCfg *args);
    void (*turned)(const R2dSkeletonEditorCfg *args);
    void (*slid)(const R2dSkeletonEditorCfg *args);
    int (*held)(const R2dSkeletonEditorCfg *args);
    unsigned int (*put)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonSplitNs;
EMBED_TABLE_LAYOUT(R2dSkeletonSplitNs, opened, closed, turned, slid, held, put);
EMBED_TABLE_STORAGE R2dSkeletonSplitNs r2d_skeleton_split EMBED_UNUSED = {
    .opened = r2d_skeleton_split_opened,
    .closed = r2d_skeleton_split_closed,
    .turned = r2d_skeleton_split_turned,
    .slid = r2d_skeleton_split_slid,
    .held = r2d_skeleton_split_held,
    .put = r2d_skeleton_split_put,
};

// Pixels of Spine turned on or off. While it is on, a tool puts a region at whole and half pixels alone
// (skeleton_editor.c)
void r2d_skeleton_pixels_turned(const R2dSkeletonEditorCfg *args);

typedef struct
{
    void (*turned)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonPixelsNs;
EMBED_TABLE_LAYOUT(R2dSkeletonPixelsNs, turned);
EMBED_TABLE_STORAGE R2dSkeletonPixelsNs r2d_skeleton_pixels EMBED_UNUSED = {
    .turned = r2d_skeleton_pixels_turned,
};

// Copy of Spine for the selection of the view `key`. The selected vertices go first, else the bones and the
// attachments, each with its values and its place in the world. 1, or 0 where the selection has none of them
// (skeleton_editor.c). The next three are in that file too
int r2d_skeleton_transform_copied(const R2dSkeletonEditorCfg *args);
// The paste asked for. The pane of World and Local shows where the copy can go onto the selection. 1, or 0 where the
// last copy was of keys
int r2d_skeleton_transform_asked(const R2dSkeletonEditorCfg *args);
// The copy put onto the selection of the view `key` in the axes `axes`, World or Local, and the pane closed. 1 where
// the selection changed
int r2d_skeleton_transform_pasted(const R2dSkeletonEditorCfg *args);
// the pane of the paste closed with no paste
void r2d_skeleton_transform_closed(const R2dSkeletonEditorCfg *args);

typedef struct
{
    int (*copied)(const R2dSkeletonEditorCfg *args);
    int (*asked)(const R2dSkeletonEditorCfg *args);
    int (*pasted)(const R2dSkeletonEditorCfg *args);
    void (*closed)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonTransformNs;
EMBED_TABLE_LAYOUT(R2dSkeletonTransformNs, copied, asked, pasted, closed);
EMBED_TABLE_STORAGE R2dSkeletonTransformNs r2d_skeleton_transform EMBED_UNUSED = {
    .copied = r2d_skeleton_transform_copied,
    .asked = r2d_skeleton_transform_asked,
    .pasted = r2d_skeleton_transform_pasted,
    .closed = r2d_skeleton_transform_closed,
};

// The bone of the statement at the line `line`, from 1, selected (skeleton_editor.c). An attachment that its
// `slot` shows goes the same way. Where `adds` is 1, as Ctrl gives, it goes into the selection or out of it.
// Else one outside the selection becomes the whole selection, and a selected one keeps the selection.
//
// The answer is the line from 1 that the cursor of the text takes, and that is the line of the statement. Where the
// thing went out, it is the line of the first one in the selection, or 0 where the selection is empty
unsigned long long r2d_skeleton_bones_picked(const R2dSkeletonEditorCfg *args);
// the selection of the bones ended
void r2d_skeleton_bones_cleared(const R2dSkeletonEditorCfg *args);
// A box begun at `x`, `y` in the units of the pose. At the release it takes each bone whose origin is in it, and each
// attachment whose outline meets it. Where `adds` is 1, they join the selection. Else they become the whole selection.
// A box that did not go as far as `grip` takes nothing
void r2d_skeleton_bones_boxed(const R2dSkeletonEditorCfg *args);
// the far corner of the box of the bones moved to `x`, `y`. 1, or 0 with no box
int r2d_skeleton_bones_swept(const R2dSkeletonEditorCfg *args);

typedef struct
{
    unsigned long long (*picked)(const R2dSkeletonEditorCfg *args);
    void (*cleared)(const R2dSkeletonEditorCfg *args);
    void (*boxed)(const R2dSkeletonEditorCfg *args);
    int (*swept)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonBonesNs;
EMBED_TABLE_LAYOUT(R2dSkeletonBonesNs, picked, cleared, boxed, swept);
EMBED_TABLE_STORAGE R2dSkeletonBonesNs r2d_skeleton_bones EMBED_UNUSED = {
    .picked = r2d_skeleton_bones_picked,
    .cleared = r2d_skeleton_bones_cleared,
    .boxed = r2d_skeleton_bones_boxed,
    .swept = r2d_skeleton_bones_swept,
};

// A press at `x`, `y` on the crosshair of the origin of Rotate and Scale, inside `grip` of it. A drag then moves the
// origin. 1, or 0 where the press is not on it (skeleton_editor.c)
int r2d_skeleton_origin_pressed(const R2dSkeletonEditorCfg *args);
// The pointer moved to `x`, `y` with no press, and `at` is 1 where it is on the viewport (skeleton_editor.c)
void r2d_skeleton_origin_pointed(const R2dSkeletonEditorCfg *args);

typedef struct
{
    int (*pressed)(const R2dSkeletonEditorCfg *args);
    void (*pointed)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonOriginNs;
EMBED_TABLE_LAYOUT(R2dSkeletonOriginNs, pressed, pointed);
EMBED_TABLE_STORAGE R2dSkeletonOriginNs r2d_skeleton_origin EMBED_UNUSED = {
    .pressed = r2d_skeleton_origin_pressed,
    .pointed = r2d_skeleton_origin_pointed,
};

// The numbers of the handles of Translate, Scale and Shear: the origin, the way of X and the way of Y, each x and y
#define R2D_SKELETON_HANDLE_NUMBERS 6u

// A press on the handle `at`, 1 for X and 2 for Y. The tool that begins next follows the line of the handle until the
// release. 1, or 0 where no handles show (skeleton_editor.c)
int r2d_skeleton_handle_pressed(const R2dSkeletonEditorCfg *args);
// the pointer moved onto the handle `at` with no press, or off the handles for 0 (skeleton_editor.c)
void r2d_skeleton_handle_pointed(const R2dSkeletonEditorCfg *args);

typedef struct
{
    int (*pressed)(const R2dSkeletonEditorCfg *args);
    void (*pointed)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonHandleNs;
EMBED_TABLE_LAYOUT(R2dSkeletonHandleNs, pressed, pointed);
EMBED_TABLE_STORAGE R2dSkeletonHandleNs r2d_skeleton_handle EMBED_UNUSED = {
    .pressed = r2d_skeleton_handle_pressed,
    .pointed = r2d_skeleton_handle_pointed,
};

// The keys of a press of the Create tool. Alt of Spine puts the selected bone in a new place, and Shift keeps the
// parent as the selection
#define R2D_SKELETON_CREATE_AGAIN 1u
#define R2D_SKELETON_CREATE_KEEPS 2u

// A press of the Create tool at `x`, `y` in the view `key`, with the keys `keep`. It makes a bone under the selected
// bone, and the moves of the drag point the bone and give its length. The slots of the selected attachments go to the
// new bone, which takes the name of the first.
//
// The answer is the line from 1 of the selection.
// It is 0 in animate mode, or where the selection is no bone (skeleton_editor.c). The next two are in that file
// too
unsigned long long r2d_skeleton_bone_created(const R2dSkeletonEditorCfg *args);
// A press at `x`, `y` on the tip of a selected bone, inside `grip` of it, in setup mode with Rotate, Translate or
// Scale. The drag then changes the length of each selected bone. 1, or 0 where the press is on none
int r2d_skeleton_bone_tipped(const R2dSkeletonEditorCfg *args);
// the pointer moved to `x`, `y` with no press, and `at` is 1 where it is on the viewport
void r2d_skeleton_bone_pointed(const R2dSkeletonEditorCfg *args);
// Attachment Hover of Spine 4.3 down for `on` 1, and up for 0. While it is down, the pointer takes attachments with
// bones as the selection. 1 where that changed (skeleton_editor.c)
int r2d_skeleton_bone_hovers(const R2dSkeletonEditorCfg *args);

typedef struct
{
    unsigned long long (*created)(const R2dSkeletonEditorCfg *args);
    int (*tipped)(const R2dSkeletonEditorCfg *args);
    void (*pointed)(const R2dSkeletonEditorCfg *args);
    int (*hovers)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonBoneNs;
EMBED_TABLE_LAYOUT(R2dSkeletonBoneNs, created, tipped, pointed, hovers);
EMBED_TABLE_STORAGE R2dSkeletonBoneNs r2d_skeleton_bone EMBED_UNUSED = {
    .created = r2d_skeleton_bone_created,
    .tipped = r2d_skeleton_bone_tipped,
    .pointed = r2d_skeleton_bone_pointed,
    .hovers = r2d_skeleton_bone_hovers,
};

// A press at `x`, `y` on a position handle of the selected path, inside `grip` of it. The drag then moves the position
// of its constraint along the path. 1, or 0 where the press is on none (skeleton_editor.c)
int r2d_skeleton_position_pressed(const R2dSkeletonEditorCfg *args);

typedef struct
{
    int (*pressed)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonPositionNs;
EMBED_TABLE_LAYOUT(R2dSkeletonPositionNs, pressed);
EMBED_TABLE_STORAGE R2dSkeletonPositionNs r2d_skeleton_position EMBED_UNUSED = {
    .pressed = r2d_skeleton_position_pressed,
};

#endif
