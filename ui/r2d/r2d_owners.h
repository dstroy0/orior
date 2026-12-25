// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_owners.h: the owners of r2d. The build of r2d includes this file ahead of each source (platform_places.h)
#ifndef R2D_OWNERS_H
#define R2D_OWNERS_H

// clang-format off
#define PLATFORM_OWNERS_OWN(owner_)                                                 \
    owner_(g_skeleton_owner, "r2d_skeleton")                                        \
    owner_(g_game_editor_owner, "r2d_game_editor")                                  \
    owner_(g_r2d_owner, "r2d")
// clang-format on

#endif
