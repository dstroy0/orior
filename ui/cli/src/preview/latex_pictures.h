// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// latex_pictures.h: the PNG, JPEG and PDF files that \includegraphics of the LaTeX preview puts on a page. The window
// draws them, and the exported PDF embeds them. Each picture reads as a raster on the white of the page, thus none of
// its pixels is clear. The window keeps the rasters that it draws until a layout finds them changed or not drawn
// (latex_pictures.c)
#ifndef CLI_LATEX_PICTURES_H
#define CLI_LATEX_PICTURES_H
#include "../../../../includes/formats/jpeg/jpeg.h"
#include "../../../../includes/formats/pdf/pdf.h"
#include "../../../../includes/graphics/raster/raster.h"

// the most pictures that the window keeps at once
#define LATEX_PICTURES 64u

// The PNG or JPEG file at `path` read into `picture`, with its pixels in a temporary cell. The caller gives that cell
// back with latex_picture_released. The raster is the file's own size. 1, or 0 where the file does not read or the pool
// cannot meet the cells
int latex_picture_read(const char *path, Raster *picture);
// 1 where the pixels of the PNG or JPEG file at `path` read, and 0 where the window draws a frame in their place
int latex_picture_reads(const char *path);
// The head of the JPEG file at `path` read into `head`. 1, or 0 where the file is no JPEG that reads
int latex_picture_jpeg(const char *path, JpegHead *head);
// The bytes of the PDF file at `path` in a temporary cell, and their count into `size`. The caller gives the cell back.
// EMBED_NULL where the file is no PDF, or the pool cannot meet the cell
unsigned char *latex_picture_pdf(const char *path, unsigned long long *size);
// The count of the pages of the PDF file at `path`, and the size of its page `page` counted from 0, into `head`. 1, or
// 0 where the file does not read or has no such page
int latex_picture_page(const char *path, unsigned int page, PdfHead *head);
// the pixels of `picture` given back
void latex_picture_released(Raster *picture);

// The picture at `path` for a place `width` by `height` pixels, read at the first draw at that size. The raster is no
// larger than the image of the file. A PDF draws its page `page`, counted from 0, at the size of the place. EMBED_NULL
// where the file does not read. The raster stays until the next call of this file
const Raster *latex_picture_shown(const char *path, unsigned int page, unsigned int width, unsigned int height);
// The start of a layout: each picture let go whose file changed, or that no draw took since the last layout
void latex_pictures_followed(void);
// how many pictures the window keeps
unsigned int latex_pictures_kept(void);

#endif
