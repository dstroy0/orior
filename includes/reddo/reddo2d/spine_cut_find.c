// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine_cut_find.c: the find of the atlases beside a JSON of Spine. The atlas with the name of the JSON goes alone.
// Else the folder lists twice, once to count its atlases and once to fill their names into one cell at that count. The
// names sort once.
//
// The images that the skeleton names go into a table at the count of their lines, and sort once (spine_cut_file.c).
// Each cell goes back in the reverse order of its take
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "spine_cut_internal.h"

// the end of the name of an atlas, and its bytes
static const char s_atlas_end[] = ".atlas";
#define SPINE_CUT_ATLAS_END_BYTES 6u
_Static_assert((EMBED_SIZEOF(s_atlas_end) - 1u) == SPINE_CUT_ATLAS_END_BYTES,
               "SPINE_CUT_ATLAS_END_BYTES must be the bytes of s_atlas_end without its zero");

// the folder of the art of a skeleton that names none, from the folder of the JSON
static const char s_images[] = "./images/";

// the bytes between two folders of a path
static const char s_slashes[] = "/\\";

// the name of an atlas of the folder, 0 after its end, and whether the atlas does not read
typedef struct
{
    char name[REDDO2D_ART_PATH];
    unsigned int unread;
} SpineAtlasName;

// A find of the atlases of a folder. It holds their count and the table of their names with its room. The table is
// EMBED_NULL where the find only counts
typedef struct
{
    SpineAtlasName *names;
    unsigned int room;
    unsigned int count;
} SpineAtlasFind;

// the order of two atlases by the bytes of their names
static int spine_atlas_order(const void *left, const void *right)
{
    const embed_iword order = EMBED_CALL(memor.cmp, MemoriaCfg, .src = left, .other = right, .bytes = REDDO2D_ART_PATH);
    return (order < 0) ? -1 : ((order > 0) ? 1 : 0);
}

// An entry of the folder of the JSON. An atlas counts, and its name goes into the table where the table has room
static void spine_atlas_entry(void *context, const char *name, int folder)
{
    // Explicit cast reads the context as the find that the list of the folder gave
    SpineAtlasFind *const find = (SpineAtlasFind *)context;
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = REDDO2D_ART_PATH);
    const embed_bool atlas =
        !folder && (length > SPINE_CUT_ATLAS_END_BYTES) && (length < REDDO2D_ART_PATH) &&
        EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = name + length - SPINE_CUT_ATLAS_END_BYTES,
                   .cap = SPINE_CUT_ATLAS_END_BYTES, .other = s_atlas_end, .ci = 1);
    if (!atlas || ((find->names != EMBED_NULL) && (find->count == find->room)))
    {
        return;
    }
    if (find->names != EMBED_NULL)
    {
        SpineAtlasName *const put = &find->names[find->count];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = put, .val = 0, .bytes = EMBED_SIZEOF(*put));
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = put->name, .src = name, .bytes = length);
    }
    find->count += 1u;
}

// The folder of the JSON into the cut, and the path of its own atlas into `file` of the cut. That atlas has the name of
// the JSON with `.atlas` in place of its end. The answer is REDDO2D_READ, REDDO2D_NONE where that file is not there, or
// REDDO2D_TEXT_LONG
static unsigned int spine_atlas_own(SpineCut *cut)
{
    const Reddo2dSpineCfg *const args = cut->args;
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->path, .cap = REDDO2D_ART_PATH);
    if (length >= REDDO2D_ART_PATH)
    {
        return REDDO2D_TEXT_LONG;
    }
    const embed_word slash = spine_cut_slash(args->path, length);
    const embed_word start = (slash == length) ? 0u : (slash + 1u);
    const char *const dot =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = args->path + start, .cap = length - start, .byte = '.');
    // the dot lies inside the name of the JSON
    const embed_word stem = (dot != EMBED_NULL) ? ((embed_word)(dot - args->path) - start) : (length - start);
    // the folder and the stem are parts of the path, which one bound holds
    const embed_word folder_bytes = (slash == length) ? 0u : slash;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = cut->folder, .src = args->path, .bytes = folder_bytes);
    cut->folder[folder_bytes] = '\0';
    char name[REDDO2D_ART_PATH];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = name, .src = args->path + start, .bytes = stem);
    name[stem] = '\0';
    if (!spine_cut_joined(cut->file, cut->folder, name, s_atlas_end))
    {
        return REDDO2D_TEXT_LONG;
    }
    unsigned long long size = 0ULL;
    return platform_file_size(cut->file, &size) ? REDDO2D_READ : REDDO2D_NONE;
}

// The lines of the `length` bytes at `text`, each the name of an image. The walk jumps from one line end to the next.
// Each name goes into `keys` where that is not EMBED_NULL, which has room for each line. The answer is the count of the
// lines
static unsigned int spine_parts_walked(const char *text, embed_word length, Reddo2dNameKey *keys)
{
    unsigned int count = 0u;
    embed_word at = 0u;
    while (at < length)
    {
        const char *const end =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = text + at, .cap = length - at, .byte = '\n');
        // a line end lies inside the text
        const embed_word stop = (end != EMBED_NULL) ? (embed_word)(end - text) : length;
        if (keys != EMBED_NULL)
        {
            // each name is the part of a file, which is below REDDO2D_CHAIN_BYTES bytes
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &keys[count], .val = 0, .bytes = EMBED_SIZEOF(keys[count]));
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = keys[count].name, .src = text + at, .bytes = stop - at);
        }
        count += 1u;
        at = stop + 1u;
    }
    return count;
}

// The atlas `name` of the folder of the JSON cut. The answer is that of spine_cut_atlas, or REDDO2D_TEXT_LONG for a
// path that does not fit
static unsigned int spine_atlas_cut(SpineCut *cut, const char *name)
{
    if (!spine_cut_joined(cut->file, cut->folder, name, ""))
    {
        spine_cut_refused(cut, REDDO2D_TEXT_LONG, name, 0u);
        return REDDO2D_TEXT_LONG;
    }
    return spine_cut_atlas(cut);
}

// The `count` atlases of `names` cut for the images that the skeleton names. The pages with straight alpha of each
// atlas go before the pages with `pma`, as a cut puts each file once. An atlas that does not read does not stop the
// next, as it can be the atlas of another skeleton. It gives one refusal. The answer is REDDO2D_READ or REDDO2D_NO_CELL
static unsigned int spine_atlases_named_cut(SpineCut *cut, SpineAtlasName *names, unsigned int count)
{
    const Reddo2dSpineCfg *const args = cut->args;
    // each image comes from an attachment of a file below REDDO2D_FILE_BYTES, and so the bytes of them fit a size
    const embed_word length = (embed_word)platform_text_size(args->parts);
    if (length == 0u)
    {
        return REDDO2D_READ;
    }
    char *const text = (char *)g_platform_guard->temporary_buf_alloc(length, args->owner);
    if (text == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    const unsigned int parts =
        platform_text_read(args->parts, 0ULL, text, length) ? spine_parts_walked(text, length, EMBED_NULL) : 0u;
    // each image is an attachment of the skeleton, and thus the bytes of the names fit a size
    const embed_word keys_bytes = (embed_word)parts * EMBED_SIZEOF(Reddo2dNameKey);
    unsigned char *const cell =
        (parts != 0u) ? (unsigned char *)g_platform_guard->temporary_buf_alloc(keys_bytes + parts, args->owner)
                      : EMBED_NULL;
    if (cell == EMBED_NULL)
    {
        g_platform_guard->buf_release(text, args->owner);
        return REDDO2D_NO_CELL;
    }
    Reddo2dNameKey *const keys = (Reddo2dNameKey *)(void *)cell;
    (void)spine_parts_walked(text, length, keys);
    const unsigned int answer = spine_cut_parts_laid(cut, keys, cell + keys_bytes, parts);
    cut->named = 1u;
    static const unsigned int s_pages[2] = {SPINE_CUT_PAGES_STRAIGHT, SPINE_CUT_PAGES_PMA};
    // a list with no order has no find, and thus a refusal of the sort cuts no atlas
    const unsigned int turns = (answer == REDDO2D_READ) ? 2u : 0u;
    for (unsigned int turn = 0u; turn < turns; turn += 1u)
    {
        cut->pages = s_pages[turn];
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            if (names[at].unread == 0u)
            {
                names[at].unread = (spine_atlas_cut(cut, names[at].name) == REDDO2D_READ) ? 0u : 1u;
            }
        }
    }
    cut->parts = EMBED_NULL;
    g_platform_guard->buf_release(cell, args->owner);
    g_platform_guard->buf_release(text, args->owner);
    return answer;
}

// The atlases of the folder of the JSON listed, and cut as reddo2d_spine_cut gives it. A folder with none gives the
// note of it. The answer is REDDO2D_READ or REDDO2D_NO_CELL. Each refusal of an atlas goes through spine_cut_refused
static unsigned int spine_atlases_cut(SpineCut *cut)
{
    const Reddo2dSpineCfg *const args = cut->args;
    const char *const folder = (cut->folder[0u] != '\0') ? cut->folder : ".";
    SpineAtlasFind find = {EMBED_NULL, 0u, 0u};
    const int listed = platform_folder_listed(folder, spine_atlas_entry, &find);
    if (!listed || (find.count == 0u))
    {
        if (args->notes_out != EMBED_NULL)
        {
            mmgr_line_put(&args->notes_out->line, "0: no atlas is beside the export\n");
        }
        return REDDO2D_READ;
    }
    // the atlases are files of one folder, and the bytes of their names fit a size
    SpineAtlasName *const names = (SpineAtlasName *)g_platform_guard->temporary_buf_alloc(
        (embed_word)find.count * EMBED_SIZEOF(SpineAtlasName), args->owner);
    if (names == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    // a file that comes between the two lists finds no room, and the names of the first count stay
    find = (SpineAtlasFind){.names = names, .room = find.count, .count = 0u};
    (void)platform_folder_listed(folder, spine_atlas_entry, &find);
    unsigned int answer = (statement_sorted(names, find.count, EMBED_SIZEOF(SpineAtlasName), spine_atlas_order,
                                            args->owner) == REDDO2D_NONE)
                              ? REDDO2D_NO_CELL
                              : REDDO2D_READ;
    if ((answer == REDDO2D_READ) && (find.count == 1u))
    {
        (void)spine_atlas_cut(cut, names[0].name);
    }
    else if ((answer == REDDO2D_READ) && (args->parts != EMBED_NULL))
    {
        answer = spine_atlases_named_cut(cut, names, find.count);
    }
    g_platform_guard->buf_release(names, args->owner);
    return answer;
}

// the place in the `length` bytes of the folder `images` after the `./` and the slashes before its first name
static embed_word spine_images_start(const char *images, embed_word length)
{
    const embed_word here = ((images[0] == '.') && (images[1] == '/')) ? 2u : 0u;
    return here +
           EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = images + here, .cap = length - here, .other = s_slashes);
}

// whether the folder `images` begins with a drive. The read of the art joins the folder of the JSON and `images`, and
// thus it finds no folder of a drive (art.h)
static embed_bool spine_images_drive(const char *images)
{
    const embed_word whole = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = images, .cap = REDDO2D_ART_PATH);
    const embed_word start = spine_images_start(images, whole);
    // the path ends in a 0, and thus the byte after its first one is there where it has one byte
    return (start < whole) && (images[start + 1u] == ':');
}

// The folder `images` of the art put into the cut as a path from the folder of the JSON, with no `./` and no slash
// before it. The read of the art joins the two paths, and thus a slash before `images` names no root (art.h).
//
// The record of the call goes into the cut where that path stays in the folder, and else a note names it. A cut with no
// record takes none. The answer is REDDO2D_READ or REDDO2D_TEXT_LONG
static unsigned int spine_images_laid(SpineCut *cut, const char *images)
{
    const embed_word whole = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = images, .cap = REDDO2D_ART_PATH);
    if (whole >= REDDO2D_ART_PATH)
    {
        return REDDO2D_TEXT_LONG;
    }
    const embed_word skipped = spine_images_start(images, whole);
    const char *const start = images + skipped;
    const embed_word length = whole - skipped;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = cut->images, .src = start, .bytes = length + 1u);
    embed_bool inside = EMBED_TRUE;
    embed_word at = 0u;
    while (inside && (at < length))
    {
        const embed_word part =
            EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = start + at, .cap = length - at, .other = s_slashes);
        inside = (part != 2u) || (start[at] != '.') || (start[at + 1u] != '.');
        // the part ends at a slash or at the end of the path, and the step goes past the slash
        at += part + 1u;
    }
    const Reddo2dSpineCfg *const args = cut->args;
    cut->record = inside ? args->record : EMBED_NULL;
    if (!inside && (args->record != EMBED_NULL) && (args->notes_out != EMBED_NULL))
    {
        mmgr_line_put(&args->notes_out->line,
                      "0: the images are outside the folder of the export, and each file that is there stays: ");
        mmgr_line_put(&args->notes_out->line, images);
        mmgr_line_ch(&args->notes_out->line, '\n');
    }
    return REDDO2D_READ;
}

unsigned int reddo2d_spine_cut(const Reddo2dSpineCfg *args)
{
    unsigned int nowhere = 0u;
    unsigned int *const written_out = (args->written_out != EMBED_NULL) ? args->written_out : &nowhere;
    unsigned int *const kept_out = (args->kept_out != EMBED_NULL) ? args->kept_out : &nowhere;
    *written_out = 0u;
    *kept_out = 0u;
    *args->line_out = 0u;
    args->path_out[0u] = '\0';
    const embed_bool drive = spine_images_drive(args->images);
    const embed_bool unnamed = drive || (args->images[0u] == '\0');
    if ((args->images[0u] == '\0') && (args->text_out == EMBED_NULL))
    {
        return REDDO2D_READ;
    }
    // a cut holds paths of REDDO2D_ART_PATH bytes, and so it goes into a cell in place of the stack
    SpineCut *const cut = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(SpineCut), args->owner);
    if (cut == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = cut, .val = 0u, .bytes = EMBED_SIZEOF(SpineCut));
    cut->args = args;
    const unsigned int own = spine_atlas_own(cut);
    unsigned int answer = (own == REDDO2D_NONE) ? REDDO2D_READ : own;
    answer = (answer == REDDO2D_READ) ? spine_images_laid(cut, unnamed ? s_images : args->images) : answer;
    if ((answer == REDDO2D_READ) && (own == REDDO2D_READ))
    {
        (void)spine_cut_atlas(cut);
    }
    else if (answer == REDDO2D_READ)
    {
        answer = spine_atlases_cut(cut);
    }
    if (drive && (cut->filed != 0u) && (args->notes_out != EMBED_NULL))
    {
        mmgr_line_put(&args->notes_out->line, "0: the images are on a drive, and the cut takes ");
        mmgr_line_put(&args->notes_out->line, s_images);
        mmgr_line_put(&args->notes_out->line, " for them: ");
        mmgr_line_put(&args->notes_out->line, args->images);
        mmgr_line_ch(&args->notes_out->line, '\n');
    }
    if (unnamed && (args->text_out != EMBED_NULL) && (cut->filed != 0u))
    {
        mmgr_line_put(&args->text_out->line, "images ");
        mmgr_line_put(&args->text_out->line, s_images);
        mmgr_line_ch(&args->text_out->line, '\n');
    }
    if (answer != REDDO2D_READ)
    {
        spine_cut_refused(cut, answer, args->path, 0u);
    }
    *written_out = cut->written;
    *kept_out = cut->kept;
    if (cut->refused != REDDO2D_READ)
    {
        answer = cut->refused;
        *args->line_out = cut->refused_line;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->path_out, .src = cut->refused_path, .bytes = REDDO2D_ART_PATH);
    }
    g_platform_guard->buf_release(cut, args->owner);
    return answer;
}
