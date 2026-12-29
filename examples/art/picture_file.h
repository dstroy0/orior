// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// picture_file.h: a picture as whole numbers in a file, and back. The write makes a gray PNG at 8 bits or 16, a PNG in
// RGB, a TIFF at 16 bits or a JPEG. The read takes those and a PGM.
//
// A write and a read of a format with no loss give the same numbers
#ifndef PICTURE_FILE_H
#define PICTURE_FILE_H
#include "platform/platform.h"

// the most bytes of a path with its terminator
#define PICTURE_PATH 1024u
#define PICTURE_RED_GREEN_BLUE 3u

// A picture row by row. Each pixel has `channels` numbers one after another, 1 for gray or 3 for RGB, from 0 to the
// highest one of `bits`
typedef struct
{
    unsigned int width;
    unsigned int height;
    unsigned int channels;
    unsigned int bits;
    int *values;
} Picture;

typedef enum
{
    PICTURE_ABSENT = -2,  // no file is at the path
    PICTURE_NO_ROOM = -1, // the pool cannot meet a cell, or the values pass the capacity
    PICTURE_UNREAD = 0,   // the file is no picture that the call reads
    PICTURE_MADE = 1
} PictureAnswer;

// The picture as a PNG: gray at 8 bits or at 16, or RGB at 8
PictureAnswer picture_png_written(const char *path, const Picture *picture);
// the picture as a TIFF, gray at 16 bits in one strip with no compression
PictureAnswer picture_tiff_written(const char *path, const Picture *picture);
// the picture as a JPEG, gray at 8 bits, at a quality from 1 to 100
PictureAnswer picture_jpeg_written(const char *path, const Picture *picture, unsigned int quality);

// The size of a picture from the first bytes of its file, with no cell of the pool. A JPEG gives none
PictureAnswer picture_sized(const char *path, unsigned int *width, unsigned int *height);

// The picture at `path` into `picture->values`, which has room for `capacity` numbers. `picture->channels` and
// `picture->bits` say what the caller wants. Gray from a color takes the weights 299, 587 and 114 of its red, green and
// blue. A PNG or a PGM with 16 bits gives its top 8, and a TIFF gives as many as the caller wants
PictureAnswer picture_read(const char *path, Picture *picture, unsigned long long capacity);

#endif
