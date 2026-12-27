// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// unity_project.c: the walk of the folders of a project of Unity. The first walk counts the `.meta` files and the bytes
// of their paths, one take holds both tables, and the second walk fills them. The folders that a listing gives go on a
// text, and a loop takes the next one. Thus no listing runs inside another one. A link that makes a ring gives longer
// and longer paths, and the bound of a path ends it.
//
// The count and the fill are the shape of the walk of an art folder (art.c)
#include "unity_project.h"
#include "../../platform/platform_pool.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "statement.h"

// The folders of a project, the first three with its assets. Unity puts the packages that it downloads into the third,
// and a package of the project itself goes before them
static const char s_assets[] = "Assets";
static const char s_packages[] = "Packages";
static const char s_library[] = "Library/PackageCache";
static const char s_settings[] = "ProjectSettings";
#define PROJECT_TOPS 3u

// the end of the name of a file that Unity hides
static const char s_temporary[] = ".tmp";

// the end of the name of a `.meta`, and the bytes before its guid
static const char s_meta[] = ".meta";
static const char s_guid[] = "\nguid: ";

static const char s_slashes[] = "/\\";
static const char s_hex[] = "0123456789abcdefABCDEF";

// The bytes of a `.meta` that hold its guid, which is on the second line
#define PROJECT_META_BYTES 256u

// The bytes of each half of a guid. The first half of a guid inside Unity is 0. Its second half is one of these two
// bytes, and 7 bytes of 0 after it
#define PROJECT_GUID_HALF 8u
#define PROJECT_GUID_EXTRA 0xf0u
#define PROJECT_GUID_DEFAULT 0xe0u

// A walk of the folders of a project. `folders` holds each folder that the walk has yet to list, a path from the top
// with a 0 after it. The text is on the movable tier, as it grows past each listing. `folder` is the folder of the
// listing. The first walk counts the assets and the bytes of their paths, and `filling` is 1 in the second. `alone` is
// 1 at the top of a disk that is no project, where no folder goes on the text.
//
// `room` and `bytes_room` are the counts of the first walk
typedef struct
{
    const UnityProjectCfg *args;
    PlatformText folders;
    char folder[REDDO2D_ART_PATH];
    unsigned int filling;
    unsigned int alone;
    unsigned int count;
    unsigned int room;
    unsigned long long bytes;
    unsigned long long bytes_room;
} UnityWalk;

// the bytes of the terminated `path`, REDDO2D_ART_PATH at the most
static unsigned int project_length(const char *path)
{
    // the length is REDDO2D_ART_PATH at the most
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = REDDO2D_ART_PATH);
}

// `folder`, a slash and `name` put into `path` of REDDO2D_ART_PATH bytes. No slash goes after an empty `folder` and
// after one that ends in a slash, and none goes before an empty `name`. 1, or 0 where the path does not fit
static int project_joined(char *path, const char *folder, const char *name)
{
    VerbaLinea line = mmgr_line_over(path, REDDO2D_ART_PATH);
    const unsigned int length = project_length(folder);
    const int slashed =
        (length == 0u) || (name[0] == '\0') || (folder[length - 1u] == '/') || (folder[length - 1u] == '\\');
    mmgr_line_put(&line, folder);
    mmgr_line_put(&line, slashed ? "" : "/");
    mmgr_line_put(&line, name);
    (void)mmgr_line_finish(&line);
    return mmgr_line_ok(&line);
}

// the path `path` given to the caller with the reason that the table does not have it
static void project_noted(const UnityProjectCfg *args, unsigned int reason, const char *path, const char *other)
{
    if (args->noted != EMBED_NULL)
    {
        args->noted(args->context, reason, path, other);
    }
}

// The path `path` put to the folder above it: 1, or 0 for the top of a disk and for a path past its bound. The folder
// above `.`, and above a path that ends in `..`, has one more `..`
static int project_above(char *path)
{
    unsigned int length = project_length(path);
    // a span at the end of the path is no longer than the path
    length -=
        (unsigned int)EMBED_CALL(cellul.span_last, CatenaFinitaCfg, .src = path, .cap = length, .other = s_slashes);
    if ((length == 0u) || (path[length - 1u] == ':'))
    {
        return 0;
    }
    path[length] = '\0';
    const unsigned int part =
        (unsigned int)EMBED_CALL(cellul.span_not_last, CatenaFinitaCfg, .src = path, .cap = length, .other = s_slashes);
    const unsigned int at = length - part;
    const char *const name = path + at;
    if ((part == 1u) && (name[0] == '.'))
    {
        VerbaLinea line = mmgr_line_over(path + at, REDDO2D_ART_PATH - at);
        mmgr_line_put(&line, "..");
        return mmgr_line_finish(&line) != 0u;
    }
    if ((part == 2u) && (name[0] == '.') && (name[1] == '.'))
    {
        VerbaLinea line = mmgr_line_over(path + length, REDDO2D_ART_PATH - length);
        mmgr_line_put(&line, "/..");
        (void)mmgr_line_finish(&line);
        return mmgr_line_ok(&line);
    }
    // A name with no folder before it is in the folder `.`. The slash before the name goes too, but for the slash of
    // the top of a disk
    path[0] = (at == 0u) ? '.' : path[0];
    const int disk = (at < 2u) || (path[at - 2u] == ':');
    path[(at == 0u) ? 1u : (disk ? at : (at - 1u))] = '\0';
    return 1;
}

// whether the folder at `top` holds the folder `name`
static int project_holds(const char *top, const char *name)
{
    char path[REDDO2D_ART_PATH];
    return project_joined(path, top, name) && platform_folder_is(path);
}

// The top of the project of `path` put into the project. The answer is REDDO2D_READ or REDDO2D_TEXT_LONG
static unsigned int project_top_found(const UnityProjectCfg *args)
{
    char *const top = args->project->top;
    VerbaLinea line = mmgr_line_over(top, REDDO2D_ART_PATH);
    mmgr_line_put(&line, args->path);
    (void)mmgr_line_finish(&line);
    if (!mmgr_line_ok(&line))
    {
        return REDDO2D_TEXT_LONG;
    }
    char path[REDDO2D_ART_PATH];
    // a path that is no folder begins at the folder of the file
    int there = platform_folder_is(args->path) || project_above(top);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = path, .src = top, .bytes = EMBED_SIZEOF(path));
    int whole = 0;
    while (there && !whole)
    {
        whole = project_holds(path, s_assets) && project_holds(path, s_settings);
        there = whole || project_above(path);
    }
    // the answer of a test is 1 or 0
    args->project->whole = (unsigned int)whole;
    if (whole)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = top, .src = path, .bytes = EMBED_SIZEOF(path));
    }
    else
    {
        project_noted(args, REDDO2D_NAME_UNKNOWN, top, EMBED_NULL);
    }
    return REDDO2D_READ;
}

int unity_project_guid_read(const UnityProjectCfg *args)
{
    if ((args->length != UNITY_GUID_DIGITS) ||
        (EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = args->text, .cap = UNITY_GUID_DIGITS, .other = s_hex) !=
         UNITY_GUID_DIGITS))
    {
        return 0;
    }
    for (unsigned int at = 0u; at < UNITY_GUID_BYTES; at += 1u)
    {
        const char digits[3] = {args->text[2u * at], args->text[(2u * at) + 1u], '\0'};
        // two hex digits are one byte
        args->guid_out[at] = (unsigned char)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = digits, .base = 16u);
    }
    return 1;
}

// The guid of the `.meta` at the path `path` from the top read into `guid`. The answer is REDDO2D_READ, REDDO2D_UNREAD,
// or REDDO2D_MARKUP where it has none
static unsigned int project_meta_read(const UnityWalk *walk, const char *path, unsigned char *guid)
{
    char whole[REDDO2D_ART_PATH];
    char head[PROJECT_META_BYTES];
    unsigned long long got = 0ULL;
    if (!project_joined(whole, walk->args->project->top, path) ||
        !platform_file_read_at(whole, 0ULL, head, EMBED_SIZEOF(head), &got))
    {
        return REDDO2D_UNREAD;
    }
    // the read gives PROJECT_META_BYTES at the most
    const unsigned int length = (unsigned int)got;
    const char *const found = EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = head, .cap = length, .other = s_guid,
                                         .other_cap = EMBED_SIZEOF(s_guid), .other_len = EMBED_SIZEOF(s_guid) - 1u);
    // the guid lies inside the bytes that the file gave
    const unsigned int at =
        (found != EMBED_NULL) ? ((unsigned int)(found - head) + (unsigned int)EMBED_SIZEOF(s_guid) - 1u) : length;
    const int read =
        ((length - at) >= UNITY_GUID_DIGITS) && EMBED_CALL(unity_project_guid_read, UnityProjectCfg, .text = head + at,
                                                           .length = UNITY_GUID_DIGITS, .guid_out = guid);
    return read ? REDDO2D_READ : REDDO2D_MARKUP;
}

// The asset of the `.meta` at the path `path` of `length` bytes put last in the table. A folder can change between the
// two walks, and thus the call tests both rooms. The answer is REDDO2D_READ, or the reason that the asset stays out
static unsigned int project_asset_put(UnityWalk *walk, const char *path, unsigned int length)
{
    UnityProject *const project = walk->args->project;
    const unsigned int bytes = length - ((unsigned int)EMBED_SIZEOF(s_meta) - 1u);
    if ((walk->count >= walk->room) || ((walk->bytes_room - walk->bytes) <= bytes))
    {
        return REDDO2D_TABLE_FULL;
    }
    // the bytes of the paths fit 32 bits
    UnityAsset asset = {.path_at = (unsigned int)walk->bytes, .path_length = bytes};
    const unsigned int answer = project_meta_read(walk, path, asset.guid);
    if (answer == REDDO2D_READ)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = project->paths + asset.path_at, .src = path, .bytes = bytes);
        project->paths[asset.path_at + bytes] = '\0';
        project->assets[walk->count] = asset;
        walk->count += 1u;
        walk->bytes += (unsigned long long)bytes + 1ULL;
    }
    return answer;
}

// whether the `length` bytes of `name` end with the `end_length` bytes of `end` after one byte or more
static int project_ends(const char *name, unsigned int length, const char *end, unsigned int end_length)
{
    return (length > end_length) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = name + length - end_length, .other = end,
                                                .bytes = end_length) == 0);
}

// Whether Unity hides the folder or the asset whose name is the `length` bytes at `name`
static int project_hidden(const char *name, unsigned int length, int folder)
{
    static const char *const s_cvs[3] = {"cC", "vV", "sS"};
    int cvs = (length == 3u);
    for (unsigned int at = 0u; cvs && (at < 3u); at += 1u)
    {
        cvs = (name[at] == s_cvs[at][0]) || (name[at] == s_cvs[at][1]);
    }
    return (length == 0u) || (name[0] == '.') || (name[length - 1u] == '~') || cvs ||
           (!folder && project_ends(name, length, s_temporary, (unsigned int)EMBED_SIZEOF(s_temporary) - 1u));
}

// An entry of the folder of the walk. A folder goes to the end of the folders of the walk, and a `.meta` counts or
// goes into the table. An entry that Unity hides does neither
static void project_entry(void *context, const char *name, int folder)
{
    // the walk gives itself as the context of each listing
    UnityWalk *const walk = (UnityWalk *)context;
    const unsigned int end = (unsigned int)EMBED_SIZEOF(s_meta) - 1u;
    const unsigned int name_length = project_length(name);
    // the name of an asset has a byte before its `.meta`
    const int meta = !folder && project_ends(name, name_length, s_meta, end);
    if ((!folder && !meta) || (folder && (walk->alone != 0u)) ||
        project_hidden(name, meta ? (name_length - end) : name_length, folder))
    {
        return;
    }
    char path[REDDO2D_ART_PATH];
    char whole[REDDO2D_ART_PATH];
    const int fits = project_joined(path, walk->folder, name) && project_joined(whole, walk->args->project->top, path);
    unsigned int answer = fits ? REDDO2D_READ : REDDO2D_TEXT_LONG;
    const unsigned int length = fits ? project_length(path) : 0u;
    if (fits && folder)
    {
        (void)mmgr_line_put_n(&walk->folders.line, path, (embed_word)length + 1u);
    }
    else if (fits && (walk->filling != 0u))
    {
        answer = project_asset_put(walk, path, length);
    }
    else if (fits)
    {
        walk->count += 1u;
        walk->bytes += (unsigned long long)(length - end) + 1ULL;
    }
    if ((answer != REDDO2D_READ) && (walk->filling != 0u))
    {
        project_noted(walk->args, answer, fits ? path : walk->folder, EMBED_NULL);
    }
}

// The folders of the project walked, each `.meta` counted, or read into the table where `filling` is 1. The answer is
// REDDO2D_READ, or REDDO2D_NO_CELL where the pool had no room for the folders
static unsigned int project_walked(UnityWalk *walk)
{
    const UnityProject *const project = walk->args->project;
    static const char *const s_tops[PROJECT_TOPS] = {s_assets, s_packages, s_library};
    platform_text_begun(&walk->folders, REDDO2D_FILE_BYTES, platform_owner_place(walk->args->owner),
                        PLATFORM_TIER_MOVABLE);
    for (unsigned int at = 0u; (project->whole != 0u) && (at < PROJECT_TOPS); at += 1u)
    {
        if (project_holds(project->top, s_tops[at]))
        {
            (void)mmgr_line_put_n(&walk->folders.line, s_tops[at], (embed_word)project_length(s_tops[at]) + 1u);
        }
    }
    if (project->whole == 0u)
    {
        // the path of the top from the top is empty
        (void)mmgr_line_put_n(&walk->folders.line, "", 1u);
        char above[REDDO2D_ART_PATH];
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = above, .src = project->top, .bytes = EMBED_SIZEOF(above));
        walk->alone = project_above(above) ? 0u : 1u;
    }
    int whole = 1;
    unsigned int listings = 0u;
    unsigned long long at = 0ULL;
    while (whole && (at < platform_text_size(&walk->folders)))
    {
        // the listing puts folders on the text, and a write can move its bytes. Thus the path goes out first
        const unsigned long long left = platform_text_size(&walk->folders) - at;
        whole = platform_text_read(&walk->folders, at, walk->folder,
                                   (left < REDDO2D_ART_PATH) ? left : (unsigned long long)REDDO2D_ART_PATH);
        at += whole ? ((unsigned long long)project_length(walk->folder) + 1ULL) : 0ULL;
        listings += 1u;
        if (whole && (project->whole == 0u) && (listings > UNITY_PROJECT_LOOSE))
        {
            if (walk->filling != 0u)
            {
                project_noted(walk->args, REDDO2D_TABLE_FULL, walk->folder, EMBED_NULL);
            }
            break;
        }
        char path[REDDO2D_ART_PATH];
        const int listed = whole && project_joined(path, project->top, walk->folder) &&
                           platform_folder_listed(path, project_entry, walk);
        if (whole && !listed && (walk->filling != 0u))
        {
            project_noted(walk->args, REDDO2D_UNREAD, walk->folder, EMBED_NULL);
        }
        whole = whole && mmgr_line_ok(&walk->folders.line);
    }
    platform_text_ended(&walk->folders);
    return whole ? REDDO2D_READ : REDDO2D_NO_CELL;
}

// the order of two assets by their guids
static int project_asset_order(const void *left, const void *right)
{
    // each pointer is a row of the table of the assets, and the difference of two bytes fits an int
    return (int)EMBED_CALL(memor.cmp, MemoriaCfg, .src = ((const UnityAsset *)left)->guid,
                           .other = ((const UnityAsset *)right)->guid, .bytes = UNITY_GUID_BYTES);
}

// whether the asset `asset` is in the folder of the packages that Unity downloads
static int project_downloaded(const UnityProject *project, const UnityAsset *asset)
{
    const unsigned int front = (unsigned int)EMBED_SIZEOF(s_library) - 1u;
    return (project->whole != 0u) && (asset->path_length > front) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = project->paths + asset->path_at, .other = s_library,
                       .bytes = front) == 0);
}

// Whether the path of the asset `one` comes before the path of the asset `other`. A package that Unity downloads comes
// after each other asset
static int project_path_before(const UnityProject *project, const UnityAsset *one, const UnityAsset *other)
{
    const int late = project_downloaded(project, one);
    if (late != project_downloaded(project, other))
    {
        return !late;
    }
    const unsigned int least = (one->path_length < other->path_length) ? one->path_length : other->path_length;
    // the 0 after the end of the shorter path is below each byte of the longer one
    return EMBED_CALL(memor.cmp, MemoriaCfg, .src = project->paths + one->path_at,
                      .other = project->paths + other->path_at, .bytes = (embed_word)least + 1u) < 0;
}

// One asset kept for each guid of the sorted table: the first by its path. Each other one goes to the caller
static void project_twice_dropped(const UnityProjectCfg *args)
{
    UnityProject *const project = args->project;
    unsigned int kept = 0u;
    for (unsigned int from = 0u; from < project->count;)
    {
        unsigned int first = from;
        unsigned int past = from + 1u;
        while ((past < project->count) && (project_asset_order(&project->assets[from], &project->assets[past]) == 0))
        {
            first = project_path_before(project, &project->assets[past], &project->assets[first]) ? past : first;
            past += 1u;
        }
        const UnityAsset asset = project->assets[first];
        for (unsigned int at = from; at < past; at += 1u)
        {
            if (at != first)
            {
                project_noted(args, REDDO2D_TWICE, project->paths + asset.path_at,
                              project->paths + project->assets[at].path_at);
            }
        }
        // the assets kept are no more than the assets read, and thus the write is before the next read
        project->assets[kept] = asset;
        kept += 1u;
        from = past;
    }
    project->count = kept;
}

unsigned int unity_project_begun(const UnityProjectCfg *args)
{
    UnityProject *const project = args->project;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = project, .val = 0, .bytes = EMBED_SIZEOF(*project));
    unsigned int answer = project_top_found(args);
    UnityWalk walk = {.args = args};
    answer = (answer == REDDO2D_READ) ? project_walked(&walk) : answer;
    answer = ((answer == REDDO2D_READ) && (walk.bytes > 0xffffffffu)) ? REDDO2D_TOO_LARGE : answer;
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    // the assets go first, as they hold numbers of 32 bits. A project with no asset has a cell of one byte
    const unsigned long long tables = (unsigned long long)walk.count * EMBED_SIZEOF(UnityAsset);
    project->cell = g_platform_guard->temporary_buf_alloc((embed_word)(tables + walk.bytes + 1ULL), args->owner);
    if (project->cell == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    project->assets = (UnityAsset *)project->cell;
    project->paths = (char *)project->cell + tables;
    UnityWalk fill = {.args = args, .filling = 1u, .room = walk.count, .bytes_room = walk.bytes};
    answer = project_walked(&fill);
    project->count = fill.count;
    // the bytes fit 32 bits, as the test of the first walk has it
    project->path_bytes = (unsigned int)fill.bytes;
    const unsigned int twice = (answer == REDDO2D_READ)
                                   ? statement_sorted(project->assets, project->count, EMBED_SIZEOF(UnityAsset),
                                                      project_asset_order, args->owner)
                                   : 0u;
    answer = (twice == REDDO2D_NONE) ? REDDO2D_NO_CELL : answer;
    if (answer != REDDO2D_READ)
    {
        project->count = 0u;
        return answer;
    }
    project_twice_dropped(args);
    return REDDO2D_READ;
}

void unity_project_ended(const UnityProjectCfg *args)
{
    UnityProject *const project = args->project;
    if (project->cell != EMBED_NULL)
    {
        g_platform_guard->buf_release(project->cell, args->owner);
        project->cell = EMBED_NULL;
        project->count = 0u;
    }
}

const char *unity_project_found(const UnityProjectCfg *args)
{
    const UnityProject *const project = args->project_read;
    unsigned int low = 0u;
    unsigned int high = project->count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const UnityAsset *const asset = &project->assets[middle];
        const embed_iword order = (embed_iword)EMBED_CALL(memor.cmp, MemoriaCfg, .src = asset->guid,
                                                          .other = args->guid, .bytes = UNITY_GUID_BYTES);
        if (order == 0)
        {
            return project->paths + asset->path_at;
        }
        low = (order < 0) ? (middle + 1u) : low;
        high = (order < 0) ? high : middle;
    }
    return EMBED_NULL;
}

int unity_project_inside(const UnityProjectCfg *args)
{
    static const unsigned char s_none[PROJECT_GUID_HALF] = {0u};
    const unsigned char *const guid = args->guid;
    const unsigned char kind = guid[PROJECT_GUID_HALF];
    return ((kind == PROJECT_GUID_EXTRA) || (kind == PROJECT_GUID_DEFAULT)) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = guid, .other = s_none, .bytes = PROJECT_GUID_HALF) == 0) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = guid + PROJECT_GUID_HALF + 1u, .other = s_none,
                       .bytes = PROJECT_GUID_HALF - 1u) == 0);
}
