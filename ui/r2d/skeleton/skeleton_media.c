// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_media.c: the lists of the files under Images and Audio. The bits of the files that the skeleton uses follow
// each read of the text, and they read no disk
#include "skeleton_media.h"

#include "../../../includes/base/bounds/bounds.h"
#include "../../../includes/reddo/reddo2d/art.h"
#include "../../../includes/reddo/reddo2d/import_record.h"
#include "../r2d.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#define MEDIA_WORDS (REDDO2D_MEDIA_MOST / 64u)
_Static_assert((REDDO2D_MEDIA_MOST % 64u) == 0u, "skeleton_media.c: the bits of the files fill whole words");

// A node: its files, and the path that they come from. `read` is 1 while the files are those of the path. `every` is 1
// with Limit scanning off. Last are the bits of the files that the skeleton uses, and those of the selected files
typedef struct
{
    Reddo2dMediaFiles files;
    char path[REDDO2D_CHAIN_BYTES];
    int read;
    int every;
    unsigned long long used[MEDIA_WORDS];
    unsigned long long lit[MEDIA_WORDS];
} SkeletonMediaNode;

// The nodes, the folder of the skeleton file at their last read, and the owner of their cells. Then come the bits of
// the attachments with no image, and those of the events with no sound. Then come the PSD files, with the bits of
// those that are not at their paths. Last are the bits of the images that they gave
typedef struct
{
    SkeletonMediaNode nodes[REDDO2D_MEDIA_KINDS];
    char folder[PATH_MAX_LEN];
    const CellOwner *owner;
    unsigned long long images_missing[REDDO2D_ART_WORDS];
    unsigned long long sounds_missing[REDDO2D_MEDIA_EVENT_WORDS];
    Reddo2dPsd psds[REDDO2D_PSDS];
    unsigned int psds_count;
    unsigned long long psds_missing;
    unsigned long long psds_images[MEDIA_WORDS];
} SkeletonMedia;
_Static_assert(REDDO2D_PSDS <= 64u, "skeleton_media.c: a word holds a bit for each PSD file");

static SkeletonMedia s_media;

// the files of the node `node` given back
static void media_node_ended(SkeletonMediaNode *node)
{
    if (node->files.names != EMBED_NULL)
    {
        EMBED_CALL(reddo2d_media_files.ended, Reddo2dMediaFilesCfg, .files = &node->files, .owner = s_media.owner);
    }
    node->files = (Reddo2dMediaFiles){0};
    node->read = 0;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = node->lit, .val = 0, .bytes = EMBED_SIZEOF(node->lit));
}

// The PSD files of `skeleton` taken. A file at the path that its place had before keeps its bit, and with `again` each
// file goes to the disk. 1 where a path is another one, else 0
static int media_psds_followed(const Reddo2dSkeleton *skeleton, const char *folder, int again)
{
    unsigned long long missing = 0ULL;
    int changed = skeleton->count.psds != s_media.psds_count;
    for (unsigned int at = 0u; at < skeleton->count.psds; at += 1u)
    {
        const char *const path = skeleton->psds[at].path;
        // the places are under REDDO2D_PSDS, and thus the shift stays inside the word
        const unsigned long long bit = 1ULL << at;
        int gone = (s_media.psds_missing & bit) != 0ULL;
        const int same =
            (at < s_media.psds_count) && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_media.psds[at].path,
                                                    .other = path, .cap = REDDO2D_CHAIN_BYTES);
        if (again || !same)
        {
            char whole[REDDO2D_ART_PATH];
            unsigned long long size = 0ULL;
            gone = !EMBED_CALL(r2d_path_whole, R2dPathCfg, .path = path, .folder = folder, .name_out = whole) ||
                   !platform_file_size(whole, &size);
        }
        missing |= gone ? bit : 0ULL;
        changed = changed || !same;
        s_media.psds[at] = skeleton->psds[at];
    }
    s_media.psds_count = skeleton->count.psds;
    s_media.psds_missing = missing;
    return changed;
}

// The bits of the images that each PSD file gave, from the record of its last import (import_record.h). A record that
// is not there gives none
static void media_psds_recorded(const R2dSkeletonMediaCfg *args)
{
    const Reddo2dMediaFiles *const files = &s_media.nodes[REDDO2D_MEDIA_IMAGES].files;
    char folder[PATH_MAX_LEN];
    char named[PATH_MAX_LEN];
    char beside[REDDO2D_ART_PATH];
    char images[REDDO2D_CHAIN_BYTES];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_media.psds_images, .val = 0, .bytes = EMBED_SIZEOF(s_media.psds_images));
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = folder, .src = args->folder, .cap = EMBED_SIZEOF(folder));
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = named, .src = args->skeleton_read->images,
               .cap = REDDO2D_CHAIN_BYTES);
    r2d_path_slashed(folder);
    r2d_path_slashed(named);
    const int placed = EMBED_CALL(r2d_path_recorded, R2dPathCfg, .path = named, .folder = folder, .name_out = beside,
                                  .images_out = images);
    for (unsigned int psd = 0u; placed && (files->count != 0u) && (psd < s_media.psds_count); psd += 1u)
    {
        char name[REDDO2D_CHAIN_BYTES];
        Reddo2dImportRecord record;
        if (!EMBED_CALL(r2d_path_stemmed, R2dPathCfg, .path = s_media.psds[psd].path, .name_out = name))
        {
            continue;
        }
        // no import goes on here, and thus the source of the new record has no byte and the record does not go to the
        // disk
        const unsigned int begun =
            EMBED_CALL(reddo2d_import_record.begun, Reddo2dImportRecordCfg, .record = &record, .folder = beside,
                       .name = name, .kind = "psd", .source = name, .bytes = "", .size = 0ULL, .owner = args->owner,
                       .text_place = platform_owner_place(args->owner));
        for (unsigned int at = 0u; (begun == REDDO2D_READ) && (record.count != 0u) && (at < files->count); at += 1u)
        {
            char path[REDDO2D_ART_PATH];
            VerbaLinea line = mmgr_line_over(path, EMBED_SIZEOF(path));
            mmgr_line_put(&line, images);
            mmgr_line_put(&line, files->names[at]);
            const int lined =
                (mmgr_line_finish(&line) != 0u) && (EMBED_CALL(reddo2d_import_record.lined, Reddo2dImportRecordCfg,
                                                               .record = &record, .path = path) != 0u);
            // the files are under REDDO2D_MEDIA_MOST, and the shift stays inside the word
            s_media.psds_images[at / 64u] |= (lined ? 1ULL : 0ULL) << (at % 64u);
        }
        (void)EMBED_CALL(reddo2d_import_record.ended, Reddo2dImportRecordCfg, .record = &record, .path = EMBED_NULL,
                         .owner = args->owner);
    }
}

void r2d_skeleton_media_followed(const R2dSkeletonMediaCfg *args)
{
    const char *const paths[REDDO2D_MEDIA_KINDS] = {args->skeleton_read->images, args->skeleton_read->audio};
    const int moved =
        !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_media.folder, .other = args->folder, .cap = PATH_MAX_LEN);
    // a refresh reads each node again, and the PSD files with them
    int recorded =
        media_psds_followed(args->skeleton_read, args->folder, moved || !s_media.nodes[REDDO2D_MEDIA_IMAGES].read);
    for (unsigned int kind = 0u; kind < REDDO2D_MEDIA_KINDS; kind += 1u)
    {
        SkeletonMediaNode *const node = &s_media.nodes[kind];
        const int same =
            EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = node->path, .other = paths[kind], .cap = REDDO2D_CHAIN_BYTES);
        if (moved || !same || !node->read)
        {
            media_node_ended(node);
            EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = node->path, .src = paths[kind], .cap = REDDO2D_CHAIN_BYTES);
            // a folder that does not list shows no file
            (void)EMBED_CALL(reddo2d_media_files.read, Reddo2dMediaFilesCfg, .kind = kind, .folder = args->folder,
                             .path = node->path, .most = node->every ? REDDO2D_MEDIA_MOST : REDDO2D_MEDIA_LIMIT,
                             .files = &node->files, .owner = args->owner);
            node->read = 1;
            recorded = recorded || (kind == REDDO2D_MEDIA_IMAGES);
        }
    }
    if (recorded)
    {
        media_psds_recorded(args);
    }
    s_media.owner = args->owner;
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_media.folder, .src = args->folder, .cap = PATH_MAX_LEN);
    SkeletonMediaNode *const images = &s_media.nodes[REDDO2D_MEDIA_IMAGES];
    SkeletonMediaNode *const sounds = &s_media.nodes[REDDO2D_MEDIA_AUDIO];
    // with no cell, the bits are all 0
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_media.images_missing, .val = 0,
               .bytes = EMBED_SIZEOF(s_media.images_missing));
    (void)EMBED_CALL(reddo2d_art.used, Reddo2dArtCfg, .skeleton_read = args->skeleton_read,
                     .names_read = (const char (*)[REDDO2D_CHAIN_BYTES])images->files.names,
                     .count = images->files.count, .used_out = images->used, .missing_out = s_media.images_missing,
                     .owner = args->owner);
    EMBED_CALL(reddo2d_media_files.sounded, Reddo2dMediaFilesCfg, .files_read = &sounds->files,
               .skeleton_read = args->skeleton_read, .used_out = sounds->used, .missing_out = s_media.sounds_missing);
}

void r2d_skeleton_media_shown(const R2dSkeletonMediaCfg *args)
{
    for (unsigned int kind = 0u; kind < REDDO2D_MEDIA_KINDS; kind += 1u)
    {
        const SkeletonMediaNode *const node = &s_media.nodes[kind];
        args->shown_out->files[kind] = &node->files;
        args->shown_out->used[kind] = node->used;
        args->shown_out->lit[kind] = node->lit;
        args->shown_out->paths[kind] = node->path;
        args->shown_out->limited[kind] = node->every ? 0u : 1u;
    }
    // a file past the end of a list can be the one that a record names
    const int images_whole = s_media.nodes[REDDO2D_MEDIA_IMAGES].files.more == 0u;
    const int sounds_whole = s_media.nodes[REDDO2D_MEDIA_AUDIO].files.more == 0u;
    args->shown_out->images_missing = images_whole ? s_media.images_missing : EMBED_NULL;
    args->shown_out->sounds_missing = sounds_whole ? s_media.sounds_missing : EMBED_NULL;
    args->shown_out->psds = s_media.psds;
    args->shown_out->psds_count = s_media.psds_count;
    args->shown_out->psds_missing = s_media.psds_missing;
    args->shown_out->psds_images = s_media.psds_images;
}

void r2d_skeleton_media_limited(const R2dSkeletonMediaCfg *args)
{
    SkeletonMediaNode *const node = &s_media.nodes[args->kind % REDDO2D_MEDIA_KINDS];
    node->every = !node->every;
    node->read = 0;
}

void r2d_skeleton_media_lit(const R2dSkeletonMediaCfg *args)
{
    SkeletonMediaNode *const node = &s_media.nodes[args->kind % REDDO2D_MEDIA_KINDS];
    if (args->place >= node->files.count)
    {
        return;
    }
    const unsigned long long bit = 1ULL << (args->place % 64u);
    unsigned long long *const word = &node->lit[args->place / 64u];
    *word = args->on ? (*word | bit) : (*word & ~bit);
}

void r2d_skeleton_media_unlit(const R2dSkeletonMediaCfg *args)
{
    (void)args;
    for (unsigned int kind = 0u; kind < REDDO2D_MEDIA_KINDS; kind += 1u)
    {
        SkeletonMediaNode *const node = &s_media.nodes[kind];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = node->lit, .val = 0, .bytes = EMBED_SIZEOF(node->lit));
    }
}

void r2d_skeleton_media_refreshed(const R2dSkeletonMediaCfg *args)
{
    (void)args;
    for (unsigned int kind = 0u; kind < REDDO2D_MEDIA_KINDS; kind += 1u)
    {
        s_media.nodes[kind].read = 0;
    }
}

void r2d_skeleton_media_ended(const R2dSkeletonMediaCfg *args)
{
    (void)args;
    for (unsigned int kind = 0u; kind < REDDO2D_MEDIA_KINDS; kind += 1u)
    {
        media_node_ended(&s_media.nodes[kind]);
        s_media.nodes[kind].path[0] = '\0';
    }
    s_media.psds_count = 0u;
    s_media.psds_missing = 0ULL;
}

// The path `path` into `slashed`, of PATH_MAX_LEN bytes, with a slash for each back slash and none at its end. The
// answer is its bytes
static embed_word media_slashed(const char *path, char *slashed)
{
    embed_word length = EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = slashed, .src = path, .cap = PATH_MAX_LEN);
    for (embed_word at = 0u; at < length; at += 1u)
    {
        // the jump ends on a back slash, or past the end
        at += EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = slashed + at, .cap = length - at, .other = "\\");
        slashed[at] = (at < length) ? '/' : '\0';
    }
    length -= ((length > 1u) && (slashed[length - 1u] == '/')) ? 1u : 0u;
    slashed[length] = '\0';
    return length;
}

int r2d_skeleton_media_relative(const R2dSkeletonMediaCfg *args)
{
    char path[PATH_MAX_LEN];
    char folder[PATH_MAX_LEN];
    const embed_word length = media_slashed(args->path, path);
    const embed_word base = media_slashed(args->folder, folder);
    const int under =
        (base != 0u) && (length >= base) && ((path[base] == '/') || (path[base] == '\0')) &&
        EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = path, .cap = length, .other = folder,
                   // the paths of Windows have no case
                   .ci = EMBED_CALL(reddo2d_art.rooted, Reddo2dArtCfg, .images = path) && (path[0] != '/'));
    const embed_word from = under ? (base + ((path[base] == '/') ? 1u : 0u)) : 0u;
    const embed_word bytes = length - from;
    // the folder of the skeleton itself is `.`
    const char *const named = (under && (bytes == 0u)) ? "." : (path + from);
    const int fits = (length != 0u) && (bytes < REDDO2D_CHAIN_BYTES);
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = args->path_out, .src = fits ? named : "",
               .cap = REDDO2D_CHAIN_BYTES);
    return fits;
}
