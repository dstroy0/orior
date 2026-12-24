// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_key_state.h: the states of a key button of the skeleton editor
#ifndef R2D_SKELETON_KEY_STATE_H
#define R2D_SKELETON_KEY_STATE_H

// The state of a key button, as Spine colors one. It is off where no bone is lit or the mode is Setup. It is none
// where the bone has no key of the tool at the frame on show, and keyed where it has one. The state CHANGED stands
// where the bone has a change of the tool that no key holds
#define R2D_SKELETON_EDITOR_KEY_OFF 0u
#define R2D_SKELETON_EDITOR_KEY_NONE 1u
#define R2D_SKELETON_EDITOR_KEY_KEYED 2u
#define R2D_SKELETON_EDITOR_KEY_CHANGED 3u

#endif
