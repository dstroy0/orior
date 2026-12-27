// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// bundle.h: the text of a C file that holds the bytes of files, which a bundler writes as the build runs. Each call
// puts its text on the end of the file at `written`. A call gives 1, or 0 where the text has no cell or the file
// refused it.
#ifndef BUNDLE_H
#define BUNDLE_H

#include "verba_scribo/verba_linea.h"

// the bytes an array's text takes past its bytes' own and its name's: its head, its tail and its size line
#define BUNDLE_ARRAY_MORE 128ULL

typedef struct
{
    // the text that bundle_appended puts on the file
    VerbaLinea *out;
    // the start of the name of an array, which `at` ends
    const char *prefix;
    unsigned int at;
    const unsigned char *bytes;
    unsigned long long size;
    // the name of an array, and of the call that gives it
    const char *name;
    // the file that bundle_file reads
    const char *path_read;
    const char *written;
    // 1 where the text starts the file
    int fresh;
    // 1 where the bytes of a text get the calls that give them and their size
    int given;
} BundleCfg;

// the text of `out` on the end of the file, or as its start where `fresh`
int bundle_appended(const BundleCfg *args);

// `size` bytes of `bytes` as the array `prefix` and `at`, a fixed line at a time
int bundle_array_appended(const BundleCfg *args);

// `size` bytes of `bytes` as the array s_`name`. Where `given`, the call `name` gives it, and `name`_size its size
int bundle_bytes(const BundleCfg *args);

// the bytes of the file at `path_read` as the array `name` with its two calls, and an empty line after them
int bundle_file(const BundleCfg *args);

#endif
