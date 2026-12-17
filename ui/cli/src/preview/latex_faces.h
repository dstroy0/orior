// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// latex_faces.h: the font files that the LaTeX preview measures its text with, and that its PDF embeds. They are the
// files that the window draws the preview with: the sans family and the monospace family that the CLI finds, each in
// four styles, and the math face of the tree. The call reads each file once, at its first use, and keeps it for the
// program (latex_faces.c)
#ifndef CLI_LATEX_FACES_H
#define CLI_LATEX_FACES_H
#include "../../../includes/font/font.h"

// The files: the sans family's regular, bold, italic and bold italic, then the monospace family's four in that order,
// then the math face. A style's file is its family's first plus 1 for bold and 2 for italic
#define LATEX_FILE_SANS 0u
#define LATEX_FILE_CODE 4u
#define LATEX_FILE_MATH 8u
#define LATEX_FILES 9u

// the math face's file, from the tree's top
#define LATEX_MATH_FACE_PATH "ui/fonts/orior_math.ttf"

// The file that draws a run of the preview's face `face`, one of CLI_PREVIEW_FACE_*, with the flags `flags`. A styled
// file that the system lacks falls back as the window's faces fall back: bold italic to bold, then each style to the
// family's regular. LATEX_FILES where the system has none of them
unsigned int latex_file_of(unsigned int face, unsigned int flags);
// the font of the file `file` read, NULL where the system has none
const Font *latex_file_font(unsigned int file);
// the bytes of the file `file` and their count, NULL where the system has none
const unsigned char *latex_file_bytes(unsigned int file, unsigned long long *size_out);
// The advance of the character `code` in the file `file` at an em of `size`, in thousandths of the em's unit. 1 where
// the file holds the character, else 0 and nothing written
int latex_file_advance(unsigned int file, unsigned int code, unsigned int size, int *advance_out);
// The ink of the character `code` in the file `file` above and below its baseline at an em of `size`, in thousandths
// of the em's unit. A character with no outline has none
void latex_file_ink(unsigned int file, unsigned int code, unsigned int size, int *top_out, int *foot_out);

#endif
