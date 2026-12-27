// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// latex_faces.h: the font files that the LaTeX preview measures its text with, and that its PDF embeds. The window
// draws the preview with the same files. They are a sans, a monospace and a serif family, each in four styles, and a
// math face. The plugin of the text names them. The call reads each file once, at its first use, and keeps it until
// the plugin names others (preview_latex.c)
#ifndef CLI_LATEX_FACES_H
#define CLI_LATEX_FACES_H
#include "../../../../includes/graphics/font/font.h"

// The files: the sans family's regular, bold, italic and bold italic, then the monospace family's four in that order.
// Then the serif family's four, the math face, and the symbol face of the system. A style's file is its family's first
// plus 1 for bold and 2 for italic
#define LATEX_FILE_SANS 0u
#define LATEX_FILE_CODE 4u
#define LATEX_FILE_SERIF 8u
#define LATEX_FILE_MATH 12u
#define LATEX_FILE_SYMBOL 13u
#define LATEX_FILES 14u

// the math face's file, from the tree's top, where the plugin names none
#define LATEX_MATH_FACE_PATH "ui/fonts/orior_math.ttf"

// The files that a text names for its families, as fontspec builds them from a name and its options. The kinds are the
// sans, the monospace and the serif. Each has its regular, bold, italic and bold italic, empty where the text names
// none
#define LATEX_FACE_KINDS 3u
#define LATEX_FACE_NAME 64u
typedef struct
{
    char name[LATEX_FACE_KINDS][4][LATEX_FACE_NAME];
} LatexFaceNames;

// The faces that the plugin of the text names, chosen as each layout starts. The plugin's typeset section holds them
// under fonts: sans, mono, serif and math, each a list of families. A family is its files: regular, bold, italic and
// bold italic, and the math face's one file. The first family whose regular file is there wins.
//
// A name with a slash is a path, whole from a root or a drive, else from the plugin's folder, then from the tree's top.
// Any other name is a file in the plugin's folder or in the system's font folders. A kind that the plugin names none
// of takes the system's sans or monospace, or the math face of the tree. A choice that changed lets go of the files.
//
// A family that the text names in `named` comes before the plugin's families, where its regular file is there
void latex_faces_chosen(const LatexFaceNames *named);
// The faces of the language plugin of the id `plugin`, chosen for pages with no LaTeX text, as a PDF file has.
// EMBED_NULL takes the system's own
void latex_faces_of(const char *plugin);
// how many times the choice changed, for a caller that keeps what it read of the files
unsigned int latex_faces_changes(void);
// the path of the file `file`, empty where the system has none
const char *latex_file_path(unsigned int file);

// The file that draws a run of the preview's face `face`, one of CLI_PREVIEW_FACE_*, with the flags `flags`. A styled
// file that the system lacks falls back as the window's faces fall back. Bold italic falls back to bold, then each
// style to the family's regular. A serif that the system lacks falls back to the sans. LATEX_FILES where the system
// has none of them
unsigned int latex_file_of(unsigned int face, unsigned int flags);
// the font of the file `file` read, EMBED_NULL where the system has none
const Font *latex_file_font(unsigned int file);
// the bytes of the file `file` and their count, EMBED_NULL where the system has none
const unsigned char *latex_file_bytes(unsigned int file, unsigned long long *size_out);
// The advance of the character `code` in the file `file` at an em of `size`, in thousandths of the em's unit. The
// result is 1 where the file holds the character. Else it is 0, and the call writes nothing
int latex_file_advance(unsigned int file, unsigned int code, unsigned int size, int *advance_out);
// The kern from the character `left` to the character `right` after it in the file `file` at an em of `size`. The
// font's kern feature gives it, in thousandths of the em's unit. The kern is 0 where the file has none for the pair
int latex_file_kern(unsigned int file, unsigned int left, unsigned int right, unsigned int size);
// the most characters that one ligature joins
#define LATEX_LIGATURE_LONGEST 4u
// The character of the ligature of the file `file` that joins the `count` characters of `codes`, as its liga
// feature gives it. It is 0 where the feature joins none, or where the cmap reaches no character for it
unsigned int latex_file_ligature(unsigned int file, const unsigned int *codes, unsigned int count);
// The character of the old style figure of the character `code` in the file `file`, as its onum feature gives it.
// A character with none stays as it is
unsigned int latex_file_oldstyle(unsigned int file, unsigned int code);
// The character of the small capital of the character `code` in the file `file`, as its smcp feature gives it.
// A character with none stays as it is
unsigned int latex_file_smallcap(unsigned int file, unsigned int code);
// The character that the old style figure or the small capital `code` of the file `file` stands for. A character that
// is neither stays as it is
unsigned int latex_file_plain(unsigned int file, unsigned int code);
// The characters that the ligature character `code` of the file `file` joins, into `codes_out` of
// LATEX_LIGATURE_LONGEST. The result is their count, 0 where `code` is no ligature of the liga feature
unsigned int latex_file_ligature_parts(unsigned int file, unsigned int code, unsigned int *codes_out);
// The ink of the character `code` in the file `file` above and below its baseline at an em of `size`. The unit is
// thousandths of the em's unit. A character with no outline has none
void latex_file_ink(unsigned int file, unsigned int code, unsigned int size, int *top_out, int *foot_out);

#endif
