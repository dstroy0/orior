// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_path.c: the name of a file from its path. An atlas takes the name of the file of its project, and that of the
// file of its settings
#include "../../includes/reddo/reddo2d/export_settings.h"
#include "r2d.h"

// the bytes of the folder of the `length` bytes at `path`, with its last slash, 0 for a path with none
static size_t path_foldered(const char *path, size_t length)
{
    const char *const slash = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = length, .byte = '/');
    const char *const back = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = length, .byte = '\\');
    // each mark lies inside the path
    const size_t starts[2] = {(slash != NULL) ? ((size_t)(slash - path) + 1u) : 0u,
                              (back != NULL) ? ((size_t)(back - path) + 1u) : 0u};
    return (starts[0] > starts[1]) ? starts[0] : starts[1];
}

void r2d_path_foldered(const R2dPathCfg *args)
{
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->path, .cap = REDDO2D_ART_PATH - 1u);
    const int data = args->format <= REDDO2D_FORMAT_BINARY;
    const size_t folder = data ? length : path_foldered(args->path, length);
    VerbaLinea line = mmgr_line_over(args->name_out, REDDO2D_ART_PATH);
    (void)mmgr_line_put_n(&line, (folder != 0u) ? args->path : ".", (folder != 0u) ? folder : 1u);
    (void)mmgr_line_finish(&line);
}

int r2d_path_stemmed(const R2dPathCfg *args)
{
    const char *const path = args->path;
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = PATH_MAX_LEN);
    const char *const name = path + path_foldered(path, length);
    const size_t bytes = length - (size_t)(name - path);
    const char *const dot = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = name, .cap = bytes, .byte = '.');
    VerbaLinea line = mmgr_line_over(args->name_out, REDDO2D_CHAIN_BYTES);
    // a dot at the start of a name begins no end
    (void)mmgr_line_put_n(&line, name, ((dot != NULL) && (dot != name)) ? (size_t)(dot - name) : bytes);
    return mmgr_line_finish(&line) != 0u;
}
