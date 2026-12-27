// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_path.c: the name of a file from its path. An atlas takes the name of the file of its project, and that of the
// file of its settings. The output of an export is a path from the folder of the skeleton, as Spine 4.3 has it
#include "../../includes/reddo/reddo2d/art.h"
#include "../../includes/reddo/reddo2d/export_settings.h"
#include "r2d.h"

// the bytes of the folder of the `length` bytes at `path`, with its last slash, 0 for a path with none
static embed_word path_foldered(const char *path, embed_word length)
{
    const char *const slash = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = length, .byte = '/');
    const char *const back = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = length, .byte = '\\');
    // each mark lies inside the path
    const embed_word starts[2] = {(slash != EMBED_NULL) ? ((embed_word)(slash - path) + 1u) : 0u,
                                  (back != EMBED_NULL) ? ((embed_word)(back - path) + 1u) : 0u};
    return (starts[0] > starts[1]) ? starts[0] : starts[1];
}

void r2d_path_foldered(const R2dPathCfg *args)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->path, .cap = REDDO2D_ART_PATH - 1u);
    const int data = args->format <= REDDO2D_FORMAT_BINARY;
    const embed_word folder = data ? length : path_foldered(args->path, length);
    VerbaLinea line = mmgr_line_over(args->name_out, REDDO2D_ART_PATH);
    (void)mmgr_line_put_n(&line, (folder != 0u) ? args->path : ".", (folder != 0u) ? folder : 1u);
    (void)mmgr_line_finish(&line);
}

int r2d_path_stemmed(const R2dPathCfg *args)
{
    const char *const path = args->path;
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = PATH_MAX_LEN);
    const char *const name = path + path_foldered(path, length);
    const embed_word bytes = length - (embed_word)(name - path);
    const char *const dot = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = name, .cap = bytes, .byte = '.');
    VerbaLinea line = mmgr_line_over(args->name_out, REDDO2D_CHAIN_BYTES);
    // a dot at the start of a name begins no end
    (void)mmgr_line_put_n(&line, name, ((dot != EMBED_NULL) && (dot != name)) ? (embed_word)(dot - name) : bytes);
    return mmgr_line_finish(&line) != 0u;
}

// the bytes of the name at the start of the `length` bytes at `path`, up to the next slash
static embed_word path_named(const char *path, embed_word length)
{
    return (embed_word)EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = path, .cap = length, .other = "/");
}

void r2d_path_related(const R2dPathCfg *args)
{
    const embed_word lengths[2] = {EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->path, .cap = REDDO2D_ART_PATH),
                                   EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->folder, .cap = PATH_MAX_LEN)};
    const int rooted = EMBED_CALL(reddo2d_art.rooted, Reddo2dArtCfg, .images = args->path) &&
                       EMBED_CALL(reddo2d_art.rooted, Reddo2dArtCfg, .images = args->folder);
    // the paths of Windows have no case
    const int cased = args->path[0] == '/';
    // the byte after the last folder that both paths have, with its slash
    embed_word from = 0u;
    int alike = rooted;
    char part[PATH_MAX_LEN];
    while (alike && (from < lengths[1]))
    {
        const embed_word name = path_named(args->folder + from, lengths[1] - from);
        const embed_word own = path_named(args->path + from, lengths[0] - from);
        // the folder of the path ends with a slash, and a name of the same length is all of it
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = part, .src = args->folder + from, .bytes = name);
        part[name] = '\0';
        alike = (name == own) && ((from + own) < lengths[0]) &&
                EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = args->path + from, .cap = own + 1u, .other = part,
                           .ci = !cased);
        from += alike ? (name + 1u) : 0u;
    }
    // the first name is the drive, or it is empty before the root of the file system
    const int meets = from > (path_named(args->path, lengths[0]) + 1u);
    VerbaLinea line = mmgr_line_over(args->name_out, REDDO2D_ART_PATH);
    embed_word up = from;
    while (meets && (up < lengths[1]))
    {
        mmgr_line_put(&line, "../");
        up += path_named(args->folder + up, lengths[1] - up) + 1u;
    }
    mmgr_line_put(&line, args->path + (meets ? from : 0u));
    // the folder itself is a dot
    mmgr_line_put(&line, (meets && (line.at == 0u)) ? "./" : "");
    if (mmgr_line_finish(&line) == 0u)
    {
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = args->name_out, .src = args->path, .cap = REDDO2D_ART_PATH);
    }
}

int r2d_path_whole(const R2dPathCfg *args)
{
    const int rooted = EMBED_CALL(reddo2d_art.rooted, Reddo2dArtCfg, .images = args->path);
    VerbaLinea line = mmgr_line_over(args->name_out, REDDO2D_ART_PATH);
    mmgr_line_put(&line, rooted ? "" : args->folder);
    mmgr_line_put(&line, rooted ? "" : "/");
    mmgr_line_put(&line, args->path);
    return mmgr_line_finish(&line) != 0u;
}

void r2d_path_slashed(char *path)
{
    const char *at = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = path, .cap = PATH_MAX_LEN, .byte = '\\');
    while (at != EMBED_NULL)
    {
        // the slash is inside the path, and so its place and the rest of the room are positive
        const embed_word place = (embed_word)(at - path);
        path[place] = '/';
        at = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = path + place, .cap = PATH_MAX_LEN - place, .byte = '\\');
    }
}

int r2d_path_recorded(const R2dPathCfg *args)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->path, .cap = REDDO2D_CHAIN_BYTES);
    const int slashed = (length != 0u) && (args->path[length - 1u] == '/');
    const int outside = EMBED_CALL(reddo2d_art.rooted, Reddo2dArtCfg, .images = args->path) ||
                        EMBED_CALL(cellul.has, CatenaFinitaCfg, .src = args->path, .cap = REDDO2D_CHAIN_BYTES,
                                   .other = "..", .other_len = 2u);
    VerbaLinea images = mmgr_line_over(args->images_out, REDDO2D_CHAIN_BYTES);
    mmgr_line_put(&images, outside ? "" : ((length != 0u) ? args->path : "./images"));
    mmgr_line_put(&images, (outside || slashed) ? "" : "/");
    (void)mmgr_line_finish(&images);
    if (outside)
    {
        return mmgr_line_ok(&images) && r2d_path_whole(args);
    }
    VerbaLinea beside = mmgr_line_over(args->name_out, REDDO2D_ART_PATH);
    mmgr_line_put(&beside, args->folder);
    return mmgr_line_ok(&images) && (mmgr_line_finish(&beside) != 0u);
}
