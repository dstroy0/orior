// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// bundled_file.h: a file that comes with a program. The bundler library_bundle.c writes a table of them for each folder
// that the build of the program gives it. A table `name` has the calls bundled_`name`, which gives its rows, and
// bundled_`name`_count
#ifndef BUNDLED_FILE_H
#define BUNDLED_FILE_H

// The name of the file with no end, and its text of `size` bytes. A table holds its files in the order of their names
typedef struct
{
    const char *name;
    const unsigned char *text;
    unsigned long long size;
} BundledFile;

#endif
