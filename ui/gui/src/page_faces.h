// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// page_faces.h: the path of each face of the pages and of the math face. They are the files that the LaTeX preview
// measures with and its PDF embeds. Its plugin names them, and they follow each change of its choice (page_faces.c)
#ifndef GUI_PAGE_FACES_H
#define GUI_PAGE_FACES_H

// the path of the face `face`, one of FACE_SERIF and up or FACE_MATH (deps/window/includes/window/glyphs.h)
const char *gui_page_face_path(unsigned int face);

#endif
