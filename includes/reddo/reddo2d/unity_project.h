// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// unity_project.h: the assets of a project of Unity by their guids. A `.meta` stands beside each asset and holds its
// guid of 32 hex digits. A reference in a scene names an asset by that guid alone. The begin of a project reads each
// `.meta` below `Assets`, `Packages` and `Library/PackageCache` into one table, sorted by guid. A find is a binary
// search (unity_project.c)
#ifndef REDDO2D_UNITY_PROJECT_H
#define REDDO2D_UNITY_PROJECT_H
#include "../../platform/platform.h"
#include "art.h"
#include "embed_dispatch_layout.h"
#include "locus_carcerum/locus_carcerum.h"
#include "reddo2d.h"

typedef struct UnityProjectCfg UnityProjectCfg;

// the bytes of a guid, and its hex digits
#define UNITY_GUID_BYTES 16u
#define UNITY_GUID_DIGITS 32u

// An asset of a project: its guid, and the place and the length of its path in the paths of the project. The path is
// from the top of the project, with no `.meta` and with a 0 after it
typedef struct
{
    unsigned char guid[UNITY_GUID_BYTES];
    unsigned int path_at;
    unsigned int path_length;
} UnityAsset;

// The most folders that a walk lists below a file in no project
#define UNITY_PROJECT_LOOSE 1024u

// A project: the path of its top, and the cell of its two tables. `whole` is 1 for a top with the folders of a project,
// and 0 for the folder of a file in no project. The assets are in the order of their guids, one for each guid
typedef struct
{
    char top[REDDO2D_ART_PATH];
    unsigned int whole;
    void *cell;
    UnityAsset *assets;
    unsigned int count;
    char *paths;
    unsigned int path_bytes;
} UnityProject;

// The call for each thing that an import leaves out, with `context`. `reason` is an answer of reddo2d.h. The
// read of a texture gives the path of its texture, and the name of a region or EMBED_NULL as `other`
// (unity_internal.h). The begin of a project gives these, with `other` EMBED_NULL but for REDDO2D_TWICE:
// - REDDO2D_NAME_UNKNOWN for the top `path` where no folder is a project.
// - REDDO2D_TWICE for the asset `other`, which has the guid of the asset `path`. The table keeps `path`.
// - REDDO2D_MARKUP for a `.meta` with no guid, and REDDO2D_UNREAD for a file or a folder that does not read.
// - REDDO2D_TEXT_LONG for the folder `path`, which has an entry whose path passes REDDO2D_ART_PATH.
// - REDDO2D_TABLE_FULL for a `.meta` with no room, where the project gets more of them between the two walks. It is
//   also for the folder where the walk of a file in no project ends at its bound.
typedef void (*UnityProjectNoted)(void *context, unsigned int reason, const char *path, const char *other);

// The project of the file or the folder `path` read into `project`, with its cell from `owner`. The top is `path`, or
// the nearest folder above it, that holds both `Assets` and `ProjectSettings`. The walk passes over the names that
// Unity hides: a name that begins with `.` or ends with `~`, `cvs`, and a file that ends with `.tmp`.
//
// Where no folder is a project, the top is `path`, or the folder of the file `path`. The walk then reads that folder
// and each one below it, UNITY_PROJECT_LOOSE of them at the most. At the top of a disk it reads that folder alone.
//
// `noted` can be EMBED_NULL. After any answer, the end gives the project back. The answer is REDDO2D_READ, or one of
// these:
// - REDDO2D_TEXT_LONG for a `path` past REDDO2D_ART_PATH, and REDDO2D_TOO_LARGE for paths past 32 bits together.
// - REDDO2D_NO_CELL.
unsigned int unity_project_begun(const UnityProjectCfg *args);
// the cell of `project` given back
void unity_project_ended(const UnityProjectCfg *args);
// The path of the asset of `project_read` with the guid `guid`, EMBED_NULL where it has none [BORROWS]
const char *unity_project_found(const UnityProjectCfg *args);
// Whether the asset with the guid `guid` is inside Unity, and thus has no `.meta`: 1, or 0
int unity_project_inside(const UnityProjectCfg *args);
// the `length` bytes at `text` read as a guid into `guid_out`: 1, or 0 where they are not 32 hex digits
int unity_project_guid_read(const UnityProjectCfg *args);

struct UnityProjectCfg
{
    UnityProject *project;
    const UnityProject *project_read;
    const char *path;
    const CellOwner *owner;
    UnityProjectNoted noted;
    void *context;
    const unsigned char *guid;
    const char *text;
    unsigned int length;
    unsigned char *guid_out;
};

typedef struct
{
    unsigned int (*begun)(const UnityProjectCfg *args);
    void (*ended)(const UnityProjectCfg *args);
    const char *(*found)(const UnityProjectCfg *args);
    int (*inside)(const UnityProjectCfg *args);
    int (*guid_read)(const UnityProjectCfg *args);
} UnityProjectNs;
EMBED_TABLE_LAYOUT(UnityProjectNs, begun, ended, found, inside, guid_read);
EMBED_TABLE_STORAGE UnityProjectNs unity_project EMBED_UNUSED = {
    .begun = unity_project_begun,
    .ended = unity_project_ended,
    .found = unity_project_found,
    .inside = unity_project_inside,
    .guid_read = unity_project_guid_read,
};

#endif
