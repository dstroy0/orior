// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_package.c: Package Project of the menu File, as in Spine 4.3: a ZIP file with the skeleton, its images and its
// sounds (zip_write.h). The files are those of the nodes Images and Audio of the tree (media_files.h). An `images` that
// names an SVG file gives that file.
//
// The top of the archive is the folder that holds all of them. Thus the skeleton reads its images from the unpacked
// files by the same path, also where that path goes up with `../`. A path from the root of a drive cannot do that, and
// it is a refusal.
//
// The pool holds one file at a time. The archive goes to its place when it is whole (file_writing.c)
#include "../../includes/codecs/deflate/deflate.h"
#include "../../includes/codecs/zip/zip_write.h"
#include "../../includes/platform/platform.h"
#include "../../includes/program/command_line/command_line_base_calls.h"
#include "../../includes/reddo/reddo2d/answer.h"
#include "../../includes/reddo/reddo2d/art.h"
#include "../../includes/reddo/reddo2d/media_files.h"
#include "r2d_parts.h"
#include "skeleton/skeleton_run.h"

// the owner of the cells of a package, the owner of r2d
#define PACKAGE_OWNER g_r2d_owner
// the end of an `images` that names one file
#define PACKAGE_SVG ".svg"
// the room of a head or a record, with the longest path of a file
#define PACKAGE_PART (ZIP_WRITE_RECORD + REDDO2D_ART_PATH)
#define PACKAGE_MICROSECONDS 1000000ULL

_Static_assert(((REDDO2D_MEDIA_KINDS * REDDO2D_MEDIA_MOST) + 1u) <= ZIP_WRITE_MEMBERS,
               "r2d_package.c: the files of a skeleton must fit the members of an archive");

// One of the two media of the skeleton. Its path is as the skeleton names it, then whole. A folder ends with a slash.
// Then come the files of the folder. A file alone has no list, and `count` is then 1
typedef struct
{
    char named[REDDO2D_CHAIN_BYTES];
    char whole[REDDO2D_ART_PATH];
    Reddo2dMediaFiles files;
    unsigned int count;
} PackageMedia;

// A package: the text of the skeleton with its length, and the whole path of its file and of its folder. Then come its
// media, the bytes of each whole path before its name in the archive, and the count of the files.
//
// Then come the members, the place in the archive, and the answer with the path of the file that gives it. Last is
// room for the path of a file and for a part of the archive
typedef struct
{
    const char *text;
    unsigned long long length;
    char path[REDDO2D_ART_PATH];
    char folder[REDDO2D_ART_PATH];
    PackageMedia media[REDDO2D_MEDIA_KINDS];
    unsigned int top;
    unsigned int count;
    ZipMember *members;
    unsigned long long at;
    unsigned int answer;
    char file[REDDO2D_ART_PATH];
    char related[REDDO2D_ART_PATH];
    unsigned char part[PACKAGE_PART];
} Package;

static unsigned int package_length(const char *path)
{
    // a path is under REDDO2D_ART_PATH bytes
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = REDDO2D_ART_PATH);
}

// The path `path` whole, from the folder `folder`, with a `/` between two names, into `out`. 1, or 0 where it does not
// fit
static int package_whole(const char *folder, const char *path, char *out)
{
    char joined[REDDO2D_ART_PATH];
    if (!EMBED_CALL(r2d_path_whole, R2dPathCfg, .path = path, .folder = folder, .name_out = joined) ||
        !EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx, .path = joined, .full = out,
                    .capacity = REDDO2D_ART_PATH))
    {
        return 0;
    }
    r2d_path_slashed(out);
    return package_length(out) != 0u;
}

// the paths of the media of `skeleton` kept in the package of `context`
static void package_media_read(const Reddo2dSkeleton *skeleton, void *context)
{
    Package *const package = (Package *)context;
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = package->media[REDDO2D_MEDIA_IMAGES].named, .src = skeleton->images,
               .cap = REDDO2D_CHAIN_BYTES);
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = package->media[REDDO2D_MEDIA_AUDIO].named, .src = skeleton->audio,
               .cap = REDDO2D_CHAIN_BYTES);
}

// The answer `answer` kept with the path `path`. The answer is 0
static int package_refused(Package *package, unsigned int answer, const char *path)
{
    package->answer = answer;
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = package->file, .src = path, .cap = EMBED_SIZEOF(package->file));
    return 0;
}

// The files of the media `kind` listed, and the top of the archive moved up to a folder that holds them too. A folder
// or a file that is not there gives no file. 1, or 0 with the answer kept
static int package_media_listed(Package *package, unsigned int kind)
{
    PackageMedia *const media = &package->media[kind];
    if (media->named[0] == '\0')
    {
        return 1;
    }
    if (EMBED_CALL(reddo2d_art.rooted, Reddo2dArtCfg, .images = media->named))
    {
        return package_refused(package, REDDO2D_RANGE, media->named);
    }
    if (!package_whole(package->folder, media->named, media->whole))
    {
        return package_refused(package, REDDO2D_TEXT_LONG, media->named);
    }
    unsigned int length = package_length(media->whole);
    const int alone = (kind == REDDO2D_MEDIA_IMAGES) && r2d_path_ends(media->whole, PACKAGE_SVG);
    unsigned long long size = 0ULL;
    unsigned int answer = REDDO2D_READ;
    if (alone)
    {
        media->count = platform_file_size(media->whole, &size) ? 1u : 0u;
    }
    else
    {
        answer = EMBED_CALL(reddo2d_media_files.read, Reddo2dMediaFilesCfg, .kind = kind, .folder = package->folder,
                            .path = media->named, .most = REDDO2D_MEDIA_MOST, .files = &media->files,
                            .owner = PACKAGE_OWNER);
        media->count = media->files.count;
        const int ended = media->whole[length - 1u] == '/';
        if (!ended && ((length + 1u) < REDDO2D_ART_PATH))
        {
            media->whole[length] = '/';
            media->whole[length + 1u] = '\0';
            length += 1u;
        }
    }
    const int there = (answer != REDDO2D_NAME_UNKNOWN) && ((media->count != 0u) || (media->files.more != 0u));
    answer = (answer == REDDO2D_NAME_UNKNOWN) ? REDDO2D_READ : answer;
    answer = (media->files.more != 0u) ? REDDO2D_TABLE_FULL : answer;
    if (answer != REDDO2D_READ)
    {
        return package_refused(package, answer, media->named);
    }
    if (!there)
    {
        return 1;
    }
    EMBED_CALL(r2d_path_related, R2dPathCfg, .path = media->whole, .folder = package->folder,
               .name_out = package->related);
    // each `../` of the path takes one name off the top
    unsigned int up = 0u;
    unsigned int top = package_length(package->folder);
    while ((top != 0u) && EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = package->related + up,
                                     .cap = REDDO2D_ART_PATH - up, .other = "../"))
    {
        const char *const slash =
            EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = package->folder, .cap = top, .byte = '/');
        // a slash is inside the folder, and its place is under REDDO2D_ART_PATH
        top = (slash != EMBED_NULL) ? (unsigned int)(slash - package->folder) : 0u;
        up += 3u;
    }
    package->top = (top < package->top) ? top : package->top;
    return 1;
}

// The whole path of the file `at` of the package put into its room: the skeleton first, then its images and its sounds
static void package_file_named(Package *package, unsigned int at)
{
    unsigned int left = at;
    const char *folder = package->path;
    const char *name = "";
    if (left != 0u)
    {
        left -= 1u;
        const unsigned int kind = (left < package->media[0].count) ? 0u : 1u;
        const PackageMedia *const media = &package->media[kind];
        left -= (kind != 0u) ? package->media[0].count : 0u;
        folder = media->whole;
        name = (media->files.names != EMBED_NULL) ? media->files.names[left] : "";
    }
    VerbaLinea line = mmgr_line_over(package->file, EMBED_SIZEOF(package->file));
    mmgr_line_put(&line, folder);
    mmgr_line_put(&line, name);
    package->answer = (mmgr_line_finish(&line) != 0u) ? REDDO2D_READ : REDDO2D_TEXT_LONG;
}

// the date of the file of the package at hand put into `member`
static void package_dated(const Package *package, ZipMember *member)
{
    unsigned long long changed = 0ULL;
    (void)platform_file_modified(package->file, &changed);
    Civil civil = {0};
    // the seconds since 1970 of a file are far inside a long long
    EMBED_CALL(clock_civil, ClockCivilCtx, .seconds = (long long)(changed / PACKAGE_MICROSECONDS), .civil_out = &civil);
    EMBED_CALL(zip_write.dated, ZipWriteCfg, .year = civil.year, .month = civil.month, .day = civil.day,
               .hour = civil.hour, .minute = civil.minute, .member = member);
}

// The head or the record of the member `at` put to `line`, by `put`. 1, or 0 for a member past the bounds of the format
static int package_part_put(Package *package, unsigned int at, unsigned int (*put)(const ZipWriteCfg *args),
                            VerbaLinea *line)
{
    // the name goes from the byte after the slash of the top
    const char *const name = package->file + package->top + 1u;
    const unsigned int bytes = EMBED_CALL(put, ZipWriteCfg, .member_read = &package->members[at], .name = name,
                                          .length = package_length(package->file) - package->top - 1u,
                                          .out = package->part, .room = EMBED_SIZEOF(package->part));
    // Explicit cast reads the bytes as those of a text, which a line takes
    mmgr_line_put_n(line, (const char *)package->part, bytes);
    package->at += bytes;
    return bytes != 0u;
}

// The file `at` packed and put to `line`. The skeleton is the text of the view, with its unsaved changes. 1, or 0 with
// the answer kept
static int package_file_put(Package *package, unsigned int at, VerbaLinea *line)
{
    ZipMember *const member = &package->members[at];
    char *read = EMBED_NULL;
    unsigned long long length = package->length;
    package_file_named(package, at);
    if ((at != 0u) && (package->answer == REDDO2D_READ))
    {
        package->answer =
            EMBED_CALL(r2d_file_read, R2dFileCfg, .path = package->file, .text_out = &read, .got_out = &length);
    }
    const unsigned long long room = deflate_raw_bound(length);
    // a file is under REDDO2D_FILE_BYTES, and its bound fits a size
    unsigned char *const out = (package->answer == REDDO2D_READ)
                                   ? g_platform_guard->temporary_buf_alloc((embed_word)room, PACKAGE_OWNER)
                                   : EMBED_NULL;
    package->answer = ((package->answer == REDDO2D_READ) && (out == EMBED_NULL)) ? REDDO2D_NO_CELL : package->answer;
    if (package->answer == REDDO2D_READ)
    {
        const char *const text = (at != 0u) ? read : package->text;
        package_dated(package, member);
        member->at = package->at;
        // Explicit cast reads the text as its bytes
        const unsigned char *const packed =
            EMBED_CALL(zip_write.made, ZipWriteCfg, .bytes = (const unsigned char *)text, .length = length, .out = out,
                       .room = room, .member = member);
        const int put = (packed != EMBED_NULL) && package_part_put(package, at, zip_write.head, line);
        package->answer = put ? REDDO2D_READ : REDDO2D_TOO_LARGE;
        // Explicit cast reads the bytes as those of a text, which a line takes. They are in memory and fit a size
        mmgr_line_put_n(line, (const char *)packed, put ? (embed_word)member->packed : 0u);
        package->at += put ? member->packed : 0ULL;
    }
    if (out != EMBED_NULL)
    {
        g_platform_guard->buf_release(out, PACKAGE_OWNER);
    }
    if (read != EMBED_NULL)
    {
        g_platform_guard->buf_release(read, PACKAGE_OWNER);
    }
    return package->answer == REDDO2D_READ;
}

// the whole archive of the package `context` put to `line`. 1, or 0 with the answer kept
static int package_put(VerbaLinea *line, void *context)
{
    Package *const package = (Package *)context;
    int whole = 1;
    for (unsigned int at = 0u; whole && (at < package->count); at += 1u)
    {
        whole = package_file_put(package, at, line);
    }
    const unsigned long long from = package->at;
    for (unsigned int at = 0u; whole && (at < package->count); at += 1u)
    {
        package_file_named(package, at);
        whole = package_part_put(package, at, zip_write.record, line);
    }
    const unsigned int end =
        whole ? EMBED_CALL(zip_write.end, ZipWriteCfg, .count = package->count, .at = from,
                           .length = package->at - from, .out = package->part, .room = EMBED_SIZEOF(package->part))
              : 0u;
    // Explicit cast reads the bytes as those of a text, which a line takes
    mmgr_line_put_n(line, (const char *)package->part, end);
    package->answer = ((end == 0u) && (package->answer == REDDO2D_READ)) ? REDDO2D_TOO_LARGE : package->answer;
    return end != 0u;
}

// The files of `package` listed, and the archive written to `path`. The answer is in the package
static void package_written(Package *package, const char *path)
{
    const int listed =
        package_media_listed(package, REDDO2D_MEDIA_IMAGES) && package_media_listed(package, REDDO2D_MEDIA_AUDIO);
    if (!listed)
    {
        return;
    }
    package->count = 1u + package->media[0].count + package->media[1].count;
    package->members = g_platform_guard->temporary_buf_alloc(package->count * EMBED_SIZEOF(ZipMember), PACKAGE_OWNER);
    if (package->members == EMBED_NULL)
    {
        (void)package_refused(package, REDDO2D_NO_CELL, path);
        return;
    }
    const int written =
        EMBED_CALL(path_put_internal.file_put_write, PathPutCtx, .path = path, .put = package_put, .context = package);
    if (!written && (package->answer == REDDO2D_READ))
    {
        (void)package_refused(package, REDDO2D_UNWRITTEN, path);
    }
    g_platform_guard->buf_release(package->members, PACKAGE_OWNER);
}

void r2d_package_made(const EachTextLengthCfg *args)
{
    R2dPackage *const made = (R2dPackage *)args->context;
    Package *const package = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*package), PACKAGE_OWNER);
    if (package == EMBED_NULL)
    {
        made->answer = REDDO2D_NO_CELL;
        return;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = package, .val = 0, .bytes = EMBED_SIZEOF(*package));
    package->text = args->text;
    package->length = args->length;
    const int read = EMBED_CALL(r2d_skeleton_run.read, R2dSkeletonRunCfg, .text = args->text, .length = args->length,
                                .use = package_media_read, .context = package, .owner = PACKAGE_OWNER);
    const int named = package_whole(".", made->skeleton, package->path);
    const char *const slash =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = package->path, .cap = REDDO2D_ART_PATH, .byte = '/');
    if (!read || !named || (slash == EMBED_NULL))
    {
        (void)package_refused(package, read ? REDDO2D_TEXT_LONG : REDDO2D_UNREAD, made->skeleton);
    }
    else
    {
        // the slash is inside the path, and its place is under REDDO2D_ART_PATH
        package->top = (unsigned int)(slash - package->path);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = package->folder, .src = package->path, .bytes = package->top);
        package_written(package, made->path);
    }
    for (unsigned int kind = 0u; kind < REDDO2D_MEDIA_KINDS; kind += 1u)
    {
        EMBED_CALL(reddo2d_media_files.ended, Reddo2dMediaFilesCfg, .files = &package->media[kind].files,
                   .owner = PACKAGE_OWNER);
    }
    made->answer = package->answer;
    made->count = package->count;
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = made->file, .src = package->file, .cap = EMBED_SIZEOF(made->file));
    g_platform_guard->buf_release(package, PACKAGE_OWNER);
}
