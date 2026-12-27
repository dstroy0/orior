// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_pane.h: the calls of the skeleton editor (skeleton_editor.h) for the floating panes
#ifndef R2D_SKELETON_EDITOR_PANE_H
#define R2D_SKELETON_EDITOR_PANE_H
#include "skeleton_shown.h"

// Clean Up of the selected animations in the view `key`, and `Layered` of them turned on or off, each as one step of
// undo. Each selected animation takes the state that the lead one goes to. 1, or 0 where the text does not change
// (skeleton_editor.c)
int r2d_skeleton_animation_cleaned(const R2dSkeletonEditorCfg *args);
int r2d_skeleton_animation_layered(const R2dSkeletonEditorCfg *args);
// New Animation in the view `key`, as one step of undo. The new animation is the selection, and becomes the active one
// at the next sheet. The line of its statement from 1, or 0 where the text does not change (skeleton_editor.c)
unsigned int r2d_skeleton_animation_made(const R2dSkeletonEditorCfg *args);
// The visibility dot of the animation of the row `at` pressed. The animation becomes the active one, and the active one
// leaves no animation active. 1, or 0 where the row is no animation (skeleton_editor.c)
int r2d_skeleton_animation_dotted(const R2dSkeletonEditorCfg *args);

typedef struct
{
    int (*cleaned)(const R2dSkeletonEditorCfg *args);
    int (*layered)(const R2dSkeletonEditorCfg *args);
    unsigned int (*made)(const R2dSkeletonEditorCfg *args);
    int (*dotted)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonAnimationNs;
EMBED_TABLE_LAYOUT(R2dSkeletonAnimationNs, cleaned, layered, made, dotted);
EMBED_TABLE_STORAGE R2dSkeletonAnimationNs r2d_skeleton_animation EMBED_UNUSED = {
    .cleaned = r2d_skeleton_animation_cleaned,
    .layered = r2d_skeleton_animation_layered,
    .made = r2d_skeleton_animation_made,
    .dotted = r2d_skeleton_animation_dotted,
};

// the rectangle of the viewport shown in the Outline pane for a moment from `now_ms` on (skeleton_editor.c)
void r2d_skeleton_outline_shone(const R2dSkeletonEditorCfg *args);
// the ghosts of the Outline pane turned on or off (skeleton_editor.c)
void r2d_skeleton_outline_ghosted(const R2dSkeletonEditorCfg *args);

typedef struct
{
    void (*shone)(const R2dSkeletonEditorCfg *args);
    void (*ghosted)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonOutlineNs;
EMBED_TABLE_LAYOUT(R2dSkeletonOutlineNs, shone, ghosted);
EMBED_TABLE_STORAGE R2dSkeletonOutlineNs r2d_skeleton_outline EMBED_UNUSED = {
    .shone = r2d_skeleton_outline_shone,
    .ghosted = r2d_skeleton_outline_ghosted,
};

// The skeleton of the view `key` exported by the settings of the Export pane, or by those of the last export where `on`
// is 1. The current animation, the current skins and the current pose are those of the viewport. 1, or 0 where a task
// of the pane runs (skeleton_editor.c)
int r2d_skeleton_exports_ran(const R2dSkeletonEditorCfg *args);

typedef struct
{
    int (*ran)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonExportsNs;
EMBED_TABLE_LAYOUT(R2dSkeletonExportsNs, ran);
EMBED_TABLE_STORAGE R2dSkeletonExportsNs r2d_skeleton_exports EMBED_UNUSED = {
    .ran = r2d_skeleton_exports_ran,
};

// The pose on show drawn at the pixels of the window through the view `view_read`, whose size is that of the viewport.
// `now_ms` is the time now. The covered part goes into `frame_out`, and the row of the editor reads its pixels. 1, or 0
// where the frame of the store shows: with Pixel grid on, and in a play or a drag whose frames take too long
// (skeleton_editor.c)
int r2d_skeleton_sharp_drawn(const R2dSkeletonEditorCfg *args);

typedef struct
{
    int (*drawn)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonSharpNs;
EMBED_TABLE_LAYOUT(R2dSkeletonSharpNs, drawn);
EMBED_TABLE_STORAGE R2dSkeletonSharpNs r2d_skeleton_sharp EMBED_UNUSED = {
    .drawn = r2d_skeleton_sharp_drawn,
};

// The floating pane `at` of R2D_SKELETON_PANE_* opened over the other panes, or closed. A close of the Preview ends its
// pose bake, and the tracks keep their animations (skeleton_editor.c)
void r2d_skeleton_panes_turned(const R2dSkeletonEditorCfg *args);
// the pane `at` put over the other panes (skeleton_editor.c)
void r2d_skeleton_panes_raised(const R2dSkeletonEditorCfg *args);
// A drag of the title of the pane `at` begun, with the press at `x`, `y` in the pane. A closed pane begins no drag
void r2d_skeleton_panes_held(const R2dSkeletonEditorCfg *args);
// The pane of the drag placed at `x`, `y` from the top left of the view. 1, or 0 with no drag (skeleton_editor.c)
int r2d_skeleton_panes_placed(const R2dSkeletonEditorCfg *args);

typedef struct
{
    void (*turned)(const R2dSkeletonEditorCfg *args);
    void (*raised)(const R2dSkeletonEditorCfg *args);
    void (*held)(const R2dSkeletonEditorCfg *args);
    int (*placed)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonPanesNs;
EMBED_TABLE_LAYOUT(R2dSkeletonPanesNs, turned, raised, held, placed);
EMBED_TABLE_STORAGE R2dSkeletonPanesNs r2d_skeleton_panes EMBED_UNUSED = {
    .turned = r2d_skeleton_panes_turned,
    .raised = r2d_skeleton_panes_raised,
    .held = r2d_skeleton_panes_held,
    .placed = r2d_skeleton_panes_placed,
};

// The list `at` of R2D_SKELETON_LIST_* moved by `rows` rows, from its first entry to its last (skeleton_editor.c)
void r2d_skeleton_lists_scrolled(const R2dSkeletonEditorCfg *args);
// The skin of the row `at` of the tree made the active skin, or no skin active where it is the active one. The skin
// `default` makes no skin active. 1, or 0 where the row is no skin (skeleton_editor.c)
int r2d_skeleton_lists_skinned(const R2dSkeletonEditorCfg *args);
// The pin of the skin of the row `at` of the tree put on over the other pins, or taken off. A folder pins each of its
// skins, or takes their pins off where each one has a pin. 1, or 0 where the row is neither, or is the skin `default`
// (skeleton_editor.c)
int r2d_skeleton_lists_pinned(const R2dSkeletonEditorCfg *args);
// a drag of the pin `at` begun, the top pin 0 (skeleton_editor.c)
void r2d_skeleton_lists_held(const R2dSkeletonEditorCfg *args);
// the pin of the drag moved to the place `at` among the pins. 1 where a drag holds one (skeleton_editor.c)
int r2d_skeleton_lists_moved(const R2dSkeletonEditorCfg *args);

// the lists of the Animations view and of the Skins view
typedef struct
{
    void (*scrolled)(const R2dSkeletonEditorCfg *args);
    int (*skinned)(const R2dSkeletonEditorCfg *args);
    int (*pinned)(const R2dSkeletonEditorCfg *args);
    void (*held)(const R2dSkeletonEditorCfg *args);
    int (*moved)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonListsNs;
EMBED_TABLE_LAYOUT(R2dSkeletonListsNs, scrolled, skinned, pinned, held, moved);
EMBED_TABLE_STORAGE R2dSkeletonListsNs r2d_skeleton_lists EMBED_UNUSED = {
    .scrolled = r2d_skeleton_lists_scrolled,
    .skinned = r2d_skeleton_lists_skinned,
    .pinned = r2d_skeleton_lists_pinned,
    .held = r2d_skeleton_lists_held,
    .moved = r2d_skeleton_lists_moved,
};

// the channel `at` on the bar of Slot Color, and its numbers shown or hidden (skeleton_editor.c)
void r2d_skeleton_tint_channeled(const R2dSkeletonEditorCfg *args);
void r2d_skeleton_tint_sized(const R2dSkeletonEditorCfg *args);
// A press on the part `at` of Slot Color, one of R2D_SKELETON_TINT_HELD_*. The next call takes its drag to the place
// `x`, `y` of the part, from 0 to 1. The color goes to each selected `slot`, as one step of undo. 1 where the text
// changed (skeleton_editor.c)
void r2d_skeleton_tint_pressed(const R2dSkeletonEditorCfg *args);
int r2d_skeleton_tint_dragged(const R2dSkeletonEditorCfg *args);
// what the press holds, one of R2D_SKELETON_TINT_HELD_*, or REDDO2D_NONE (skeleton_editor.c)
unsigned int r2d_skeleton_tint_held(const R2dSkeletonEditorCfg *args);

typedef struct
{
    void (*channeled)(const R2dSkeletonEditorCfg *args);
    void (*sized)(const R2dSkeletonEditorCfg *args);
    void (*pressed)(const R2dSkeletonEditorCfg *args);
    int (*dragged)(const R2dSkeletonEditorCfg *args);
    unsigned int (*held)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonTintNs;
EMBED_TABLE_LAYOUT(R2dSkeletonTintNs, channeled, sized, pressed, dragged, held);
EMBED_TABLE_STORAGE R2dSkeletonTintNs r2d_skeleton_tint EMBED_UNUSED = {
    .channeled = r2d_skeleton_tint_channeled,
    .sized = r2d_skeleton_tint_sized,
    .pressed = r2d_skeleton_tint_pressed,
    .dragged = r2d_skeleton_tint_dragged,
    .held = r2d_skeleton_tint_held,
};

// The slider `at` of Playback put at the number `to` for a drag. Speed takes it at once, and the text takes Timeline
// FPS at the end of the drag (skeleton_editor.c)
void r2d_skeleton_playback_slid(const R2dSkeletonEditorCfg *args);
// The end of the drag of a slider of Playback. The text of the view `key` takes the new Timeline FPS as one step of
// undo, and each key stays on its frame. 1 where the text changed (skeleton_editor.c)
int r2d_skeleton_playback_released(const R2dSkeletonEditorCfg *args);
// the check `at` of Playback turned (skeleton_editor.c)
void r2d_skeleton_playback_checked(const R2dSkeletonEditorCfg *args);

typedef struct
{
    void (*slid)(const R2dSkeletonEditorCfg *args);
    int (*released)(const R2dSkeletonEditorCfg *args);
    void (*checked)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonPlaybackNs;
EMBED_TABLE_LAYOUT(R2dSkeletonPlaybackNs, slid, released, checked);
EMBED_TABLE_STORAGE R2dSkeletonPlaybackNs r2d_skeleton_playback EMBED_UNUSED = {
    .slid = r2d_skeleton_playback_slid,
    .released = r2d_skeleton_playback_released,
    .checked = r2d_skeleton_playback_checked,
};

// The check `at` of the section `to` of `Ghosting` turned, and the section `to` folded or unfolded (skeleton_editor.c).
// The next calls are in that file too
void r2d_skeleton_ghosts_checked(const R2dSkeletonEditorCfg *args);
void r2d_skeleton_ghosts_folded(const R2dSkeletonEditorCfg *args);
// the select `at` put at the way `to`
void r2d_skeleton_ghosts_looked(const R2dSkeletonEditorCfg *args);
// the slider `at` put at the share `place`, from 0 to 1
void r2d_skeleton_ghosts_slid(const R2dSkeletonEditorCfg *args);
// the option `at` turned
void r2d_skeleton_ghosts_optioned(const R2dSkeletonEditorCfg *args);
// The button `at` of the bones pressed. The first gives ghosts to the selected bones alone, or to each bone. The next
// one locks those bones, and the last takes the bones that are the selection now
void r2d_skeleton_ghosts_buttoned(const R2dSkeletonEditorCfg *args);

typedef struct
{
    void (*checked)(const R2dSkeletonEditorCfg *args);
    void (*folded)(const R2dSkeletonEditorCfg *args);
    void (*looked)(const R2dSkeletonEditorCfg *args);
    void (*slid)(const R2dSkeletonEditorCfg *args);
    void (*optioned)(const R2dSkeletonEditorCfg *args);
    void (*buttoned)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonGhostsNs;
EMBED_TABLE_LAYOUT(R2dSkeletonGhostsNs, checked, folded, looked, slid, optioned, buttoned);
EMBED_TABLE_STORAGE R2dSkeletonGhostsNs r2d_skeleton_ghosts EMBED_UNUSED = {
    .checked = r2d_skeleton_ghosts_checked,
    .folded = r2d_skeleton_ghosts_folded,
    .looked = r2d_skeleton_ghosts_looked,
    .slid = r2d_skeleton_ghosts_slid,
    .optioned = r2d_skeleton_ghosts_optioned,
    .buttoned = r2d_skeleton_ghosts_buttoned,
};

// The Problems view of Spine 4.3. The first call gives the row of the tree of the problem `at` of the list,
// REDDO2D_NONE for none. It makes the skin of an attachment the active one where the tree does not have the attachment.
// In animate mode a problem of a folder gives no row, as in Spine (skeleton_editor.c)
unsigned int r2d_skeleton_problems_found(const R2dSkeletonEditorCfg *args);
// The fix of the problem `at` in the view `key`, and then the fix of each problem that has one, each as one step of
// undo. 1 where the text changed
int r2d_skeleton_problems_fixed(const R2dSkeletonEditorCfg *args);
int r2d_skeleton_problems_mended(const R2dSkeletonEditorCfg *args);
// the list moved by `rows` rows, from its first problem to its last
void r2d_skeleton_problems_scrolled(const R2dSkeletonEditorCfg *args);

typedef struct
{
    unsigned int (*found)(const R2dSkeletonEditorCfg *args);
    int (*fixed)(const R2dSkeletonEditorCfg *args);
    int (*mended)(const R2dSkeletonEditorCfg *args);
    void (*scrolled)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonProblemsNs;
EMBED_TABLE_LAYOUT(R2dSkeletonProblemsNs, found, fixed, mended, scrolled);
EMBED_TABLE_STORAGE R2dSkeletonProblemsNs r2d_skeleton_problems EMBED_UNUSED = {
    .found = r2d_skeleton_problems_found,
    .fixed = r2d_skeleton_problems_fixed,
    .mended = r2d_skeleton_problems_mended,
    .scrolled = r2d_skeleton_problems_scrolled,
};

// the track `at` made the active track of the Preview
void r2d_skeleton_preview_tracked(const R2dSkeletonEditorCfg *args);
// The animation `at` set on the active track, or the track emptied where it plays that animation. 1, or 0 where the
// Preview does not read or the animation is past the table
int r2d_skeleton_preview_animated(const R2dSkeletonEditorCfg *args);
// the track `at` emptied over its Mix. 1, or 0 for a track past the table
int r2d_skeleton_preview_cleared(const R2dSkeletonEditorCfg *args);
// The slider `at` of the active track put at `place`, inside its range, and kept for a drag. 1, or 0 for a slider
// past the table
int r2d_skeleton_preview_valued(const R2dSkeletonEditorCfg *args);
// the switch `at` of the active track turned on or off
void r2d_skeleton_preview_switched(const R2dSkeletonEditorCfg *args);
// the list of animations of the Preview moved by `rows` rows, from its first animation to its last
void r2d_skeleton_preview_scrolled(const R2dSkeletonEditorCfg *args);

typedef struct
{
    void (*tracked)(const R2dSkeletonEditorCfg *args);
    int (*animated)(const R2dSkeletonEditorCfg *args);
    int (*cleared)(const R2dSkeletonEditorCfg *args);
    int (*valued)(const R2dSkeletonEditorCfg *args);
    void (*switched)(const R2dSkeletonEditorCfg *args);
    void (*scrolled)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonPreviewNs;
EMBED_TABLE_LAYOUT(R2dSkeletonPreviewNs, tracked, animated, cleared, valued, switched, scrolled);
EMBED_TABLE_STORAGE R2dSkeletonPreviewNs r2d_skeleton_preview EMBED_UNUSED = {

    .tracked = r2d_skeleton_preview_tracked,
    .animated = r2d_skeleton_preview_animated,
    .cleared = r2d_skeleton_preview_cleared,
    .valued = r2d_skeleton_preview_valued,
    .switched = r2d_skeleton_preview_switched,
    .scrolled = r2d_skeleton_preview_scrolled,
};

#endif
