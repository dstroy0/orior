// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// latex_pictures.h: the PNG and JPEG files that \includegraphics of the LaTeX preview puts on a page. The window draws them, and
// the PDF embeds them. Each picture reads as a raster on the white of the page, thus none of its pixels is clear. The
// window keeps the rasters that it draws until a layout finds them changed or not drawn (latex_pictures.c)
#ifndef CLI_LATEX_PICTURES_H
#define CLI_LATEX_PICTURES_H
#include "../../../../includes/formats/jpeg/jpeg.h"
#include "../../../../includes/raster/raster.h"

// the most pictures that the window keeps at once
#define LATEX_PICTURES 64u

// The PNG or JPEG file at `path` read into `picture`, with its pixels in a temporary cell. The caller gives that cell back with
// latex_picture_released. The raster is the file's own size. 1, or 0 where the file does not read or the pool
// cannot meet the cells
int latex_picture_read(const char *path, Raster *picture);
// The head of the JPEG file at `path` read into `head`. 1, or 0 where the file is no JPEG that reads
int latex_picture_jpeg(const char *path, JpegHead *head);
// the pixels of `picture` given back
void latex_picture_released(Raster *picture);

// The picture at `path` for a place `width` by `height` pixels, read at the first draw at that size. The raster is no
// larger than the file. NULL where the file does not read. The raster stays until the next call of this file
const Raster *latex_picture_shown(const char *path, unsigned int width, unsigned int height);
// The start of a layout: each picture let go whose file changed, or that no draw took since the last layout
void latex_pictures_followed(void);
// how many pictures the window keeps
unsigned int latex_pictures_kept(void);

#endif
