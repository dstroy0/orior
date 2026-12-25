// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// page_faces.c: the path of each face of the pages (page_faces.h)
#include "page_faces.h"
#include "../../../includes/window/glyphs.h"
#include "../../cli/src/preview/latex_faces.h"

const char *gui_page_face_path(unsigned int face)
{
    // the serif, the sans and the monospace of the pages, in the order of the files of the LaTeX preview
    static const unsigned int s_firsts[3] = {LATEX_FILE_SERIF, LATEX_FILE_SANS, LATEX_FILE_CODE};
    if (face == FACE_MATH)
    {
        return latex_file_path(LATEX_FILE_MATH);
    }
    if ((face < FACE_SERIF) || (face >= WINDOW_FACES))
    {
        return "";
    }
    return latex_file_path(s_firsts[(face - FACE_SERIF) / 4u] + ((face - FACE_SERIF) % 4u));
}
