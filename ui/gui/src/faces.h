// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// faces.h: the window's faces as this system holds them, for the glyphs. The call finds each face's file once among the
// families that the window prefers. The code face is the monospace font that impero draws with, measured and read
// through the CLI's paths (faces.c)
#ifndef GUI_FACES_H
#define GUI_FACES_H
#include "../../../includes/window/glyphs.h"

const GlyphsFaces *gui_glyph_faces(void);

#endif
