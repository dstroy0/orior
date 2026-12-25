// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// faces.h: the window's faces as this system holds them, for the glyphs. The call finds each face's file once among the
// families that the window prefers. The code face is the monospace font that impero draws with, measured and read
// through the CLI's paths (faces.c)
#ifndef WINDOW_FACES_H
#define WINDOW_FACES_H
#include "glyphs.h"

const GlyphsFaces *window_glyph_faces(void);

// The call that gives the path of a face of the pages and of the math face, as the program chooses them. A program that
// shows no pages gives none, and those faces then have no file
void window_glyph_faces_pages(const char *(*path)(unsigned int face));

#endif
