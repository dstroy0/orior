// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// play_internal.h: what the sources of a play share. That is the path of a name beside a file, and the read of a
// file into one cell. It is also the record of a refusal, and the read of the images of the scene
#ifndef REDDO2D_PLAY_INTERNAL_H
#define REDDO2D_PLAY_INTERNAL_H
#include "play.h"

// the bytes of an input file of a play at most
#define PLAY_FILE_BYTES (64ULL << 20u)
// the pixels of a drawn image at most
#define PLAY_DRAWN_PIXELS (1ULL << 26u)

// The path into `out` of `name` from the folder of the file `file`. The answer is REDDO2D_READ, or REDDO2D_TEXT_LONG
// for a path past REDDO2D_MAP_PATH_BYTES (play.c)
unsigned int play_beside(char *out, const char *file, const char *name);
// The file at `path` read into one cell from `owner` on the temporary tier, with a 0 after its bytes. The cell goes
// into `text_out` and its bytes into `length_out`. The answer is REDDO2D_READ, REDDO2D_UNREAD for a file that
// does not read, REDDO2D_TOO_LARGE, or REDDO2D_NO_CELL (play.c)
unsigned int play_file_read(const char *path, const CellOwner *owner, char **text_out, unsigned int *length_out);
// The text file at `path` read as play_file_read reads it. Where the open texts of `play` hold a text of the file, the
// cell takes that text in place of the file (play.c)
unsigned int play_text_read(const Reddo2dPlay *play, const char *path, const CellOwner *owner, char **text_out,
                            unsigned int *length_out);
// The refusal `answer` of the file `path` at `line` put into `play`. The answer is `answer` (play.c)
unsigned int play_refused(Reddo2dPlay *play, const char *path, unsigned int line, unsigned int answer);
// The rasters that a bake at a larger scale gives its companions into: a page of an image of a scene for each kind
#define PLAY_COMPANIONS (REDDO2D_COMPANIONS * REDDO2D_SCENE_IMAGES)
// The skeleton at `path`, the atlas `file` of `play`, baked at the whole scale `scale` through the sheet of the play.
// Its pages go into `pages`. At REDDO2D_READ the atlas of the sheet holds the regions, and the caller ends the sheet.
//
// The normal maps and the masks of its pages go into the list of the play where `companions` is EMBED_NULL. Else they
// go into the PLAY_COMPANIONS rasters at `companions`, the pages of one kind after those of the other. Each has a cell
// of its own on the persistent tier. A companion that is flat normals alone, or white alone, takes no cell and stays
// out. The light reads the same with none.
//
// Other answers put a refusal into the play at the file, the skeleton or its art (play.c)
unsigned int play_sheet_baked(Reddo2dPlay *play, unsigned int file, const char *path, unsigned int scale,
                              unsigned int live, Raster *pages, Raster *companions, const CellOwner *owner);
// Each PNG image of the scene of `play` read, its colors multiplied by their alpha. An SVG image waits for
// play_images_drawn. The answer is REDDO2D_READ, or a refusal put into the play (play_image.c)
unsigned int play_images_read(Reddo2dPlay *play, const CellOwner *owner);
// Each image of the scene of `play` that is not the page of a skeleton made at the whole scale `scale` into the drawn
// images. A PNG at the scale 1 is its read image. A PNG at a larger scale takes each pixel as a square of that side. A
// PNG page with the linear filter keeps its own size at each scale. An SVG paints at the scale.
//
// At the scale 1 a page of a skeleton is its read page, too. Its normal map and its mask go as the page does.
//
// The answer is REDDO2D_READ, or a refusal put into the play (play_image.c)
unsigned int play_images_drawn(Reddo2dPlay *play, unsigned int scale, const CellOwner *owner);
// Each sound of the game of `play` read from its file into one cell on the persistent tier, at AUDIO_RATE. The
// answer is REDDO2D_READ, or a refusal put into the play (play_sound.c)
unsigned int play_sounds_read(Reddo2dPlay *play, const CellOwner *owner);
// each cell of the sounds of `play` given back to `owner` (play_sound.c)
void play_sounds_ended(Reddo2dPlay *play, const CellOwner *owner);

#endif
