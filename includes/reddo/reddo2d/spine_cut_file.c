// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine_cut_file.c: the names of the images of an import of Spine, the files that a cut puts, and its refusals. The
// images that a cut can put lie in one table, sorted once, and each find of an image is a binary search (chain.c). A
// byte for each image tells whether its file is there, and thus a cut puts each file once.
//
// With a record, each file goes through it (import_record.h). With none, a file that is there stays. An image goes out
// as a PNG, as a page of a sheet does (sheet_write.c)
#include "answer.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "png_write.h"
#include "spine_cut_internal.h"
#include "statement.h"

// the digits that can follow the last `_` of a name, and the end of a PNG
static const char s_decimal[] = "0123456789";
static const char s_png_end[] = ".png";

// The bytes of a name that can take its file out of the folder of the art
static const char s_leaving[] = "./\\:";

// the permission bits of each folder that the cut makes
#define SPINE_CUT_FOLDER_MODE 0755u

// The byte at `at` of the `length` bytes of the image `name`, one of s_leaving, as its file has it. The byte itself is
// one character of `one`, and an escape is the text that the call gives.
//
// A dot begins no part of the path, ends none, and follows no other dot. Thus no part is `.` or `..`, and Windows drops
// no dot from the end of a part. A slash goes between two parts that have a byte each. A `\` and a `:` have an escape,
// as Windows takes them for a folder and for a drive
static const char *spine_byte_named(const char *name, embed_word length, embed_word at, const char *one)
{
    const char byte = name[at];
    // the byte 0 stands for each end of the name
    const char before = (at == 0u) ? '\0' : name[at - 1u];
    const char after = ((at + 1u) == length) ? '\0' : name[at + 1u];
    const embed_bool first = (before == '\0') || (before == '/') || (before == '\\');
    const embed_bool last = (after == '\0') || (after == '/') || (after == '\\');
    if (byte == '.')
    {
        return (first || last || (before == '.')) ? "%2e" : one;
    }
    if (byte == '/')
    {
        return ((before == '\0') || (before == '/') || (after == '\0')) ? "%2f" : one;
    }
    return (byte == ':') ? "%3a" : "%5c";
}

unsigned int reddo2d_spine_image_named(const Reddo2dSpineCfg *args)
{
    const char *const name = args->name;
    const embed_word whole = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = REDDO2D_CHAIN_BYTES);
    if (whole >= REDDO2D_CHAIN_BYTES)
    {
        return REDDO2D_TEXT_LONG;
    }
    char *const file = args->file_out;
    VerbaLinea line = mmgr_line_over(file, REDDO2D_CHAIN_BYTES);
    embed_word at = 0u;
    while (at < whole)
    {
        const embed_word run =
            EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = name + at, .cap = whole - at, .other = s_leaving);
        mmgr_line_put_n(&line, name + at, run);
        at += run;
        if (at < whole)
        {
            const char one[2] = {name[at], '\0'};
            mmgr_line_put(&line, spine_byte_named(name, whole, at, one));
            at += 1u;
        }
    }
    const embed_word length = (embed_word)mmgr_line_finish(&line);
    if (!mmgr_line_ok(&line))
    {
        return REDDO2D_TEXT_LONG;
    }
    const char *const mark = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = file, .cap = length, .byte = '_');
    // the mark lies inside the name
    const embed_word mark_at = (mark != EMBED_NULL) ? (embed_word)(mark - file) : length;
    const embed_word digits = (mark != EMBED_NULL) ? (length - mark_at - 1u) : 0u;
    if ((digits != 0u) && (EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = file + mark_at + 1u, .cap = digits,
                                      .other = s_decimal) == digits))
    {
        file[mark_at] = '-';
    }
    return REDDO2D_READ;
}

unsigned int spine_file_part(const char *file, Reddo2dPngPart *part_out)
{
    // the name of the file is below REDDO2D_CHAIN_BYTES bytes, and the room after it holds the end of a PNG
    char path[REDDO2D_CHAIN_BYTES + EMBED_SIZEOF(s_png_end)];
    VerbaLinea line = mmgr_line_over(path, EMBED_SIZEOF(path));
    mmgr_line_put(&line, file);
    mmgr_line_put(&line, s_png_end);
    // the length of the path is far inside an unsigned int
    const unsigned int length = (unsigned int)mmgr_line_finish(&line);
    return EMBED_CALL(reddo2d_png_art.named, Reddo2dPngArtCfg, .path = path, .length = length, .part_out = part_out);
}

int spine_cut_joined(char *path, const char *folder, const char *name, const char *end)
{
    VerbaLinea line = {path, REDDO2D_ART_PATH, 0ULL};
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = folder, .cap = REDDO2D_ART_PATH);
    const embed_bool slashed = (length == 0u) || (folder[length - 1u] == '/') || (folder[length - 1u] == '\\');
    mmgr_line_put(&line, folder);
    mmgr_line_put(&line, slashed ? "" : "/");
    mmgr_line_put(&line, name);
    mmgr_line_put(&line, end);
    return mmgr_line_finish(&line) ? 1 : 0;
}

embed_word spine_cut_slash(const char *path, embed_word length)
{
    const char *const slash = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = length, .byte = '/');
    const char *const back = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = length, .byte = '\\');
    const char *const last = ((back != EMBED_NULL) && ((slash == EMBED_NULL) || (back > slash))) ? back : slash;
    // the slash lies inside the path
    return (last != EMBED_NULL) ? (embed_word)(last - path) : length;
}

void spine_cut_refused(SpineCut *cut, unsigned int answer, const char *path, unsigned int line)
{
    if (cut->args->errors_out != EMBED_NULL)
    {
        VerbaLinea *const out = &cut->args->errors_out->line;
        mmgr_line_put(out, path);
        if (line != 0u)
        {
            mmgr_line_ch(out, ':');
            mmgr_line_decimal(out, line, 1u);
        }
        mmgr_line_put(out, ": ");
        mmgr_line_put(out, EMBED_CALL(reddo2d_answer.reason, Reddo2dAnswerCfg, .answer = answer));
        mmgr_line_ch(out, '\n');
    }
    if (cut->refused == REDDO2D_READ)
    {
        cut->refused = answer;
        cut->refused_line = line;
        // the path of the JSON alone can pass the bound, and the refusal then names no file
        VerbaLinea kept = mmgr_line_over(cut->refused_path, REDDO2D_ART_PATH);
        mmgr_line_put(&kept, path);
        (void)mmgr_line_finish(&kept);
    }
}

// the order of two images by the bytes of their names
static int spine_part_order(const void *left, const void *right)
{
    const Reddo2dNameKey *const one = (const Reddo2dNameKey *)left;
    const Reddo2dNameKey *const other = (const Reddo2dNameKey *)right;
    const embed_iword order =
        EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->name, .other = other->name, .bytes = REDDO2D_CHAIN_BYTES);
    return (order < 0) ? -1 : ((order > 0) ? 1 : 0);
}

unsigned int spine_cut_parts_laid(SpineCut *cut, Reddo2dNameKey *keys, unsigned char *done, unsigned int count)
{
    // two images can have one name. A find of that name takes the same one of the two each time
    if (statement_sorted(keys, count, EMBED_SIZEOF(Reddo2dNameKey), spine_part_order, cut->args->owner) == REDDO2D_NONE)
    {
        return REDDO2D_NO_CELL;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        keys[at].place = at;
        keys[at].scope = 0u;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = done, .val = 0u, .bytes = count);
    cut->parts = keys;
    cut->parts_count = count;
    cut->done = done;
    return REDDO2D_READ;
}

// Whether the stage of the cut makes a file of the region at the place `at`. The regions go in the order of their names
// and indexes. Thus the region before the first frame of a name has another name, or no index
static int spine_cut_staged(const SpineCut *cut, unsigned int at)
{
    const Reddo2dAtlasRegion *const region = &cut->atlas.regions[at];
    const embed_bool plain = region->index == REDDO2D_ATLAS_NO_INDEX;
    if (cut->stage != SPINE_CUT_FIRST)
    {
        return plain == (cut->stage == SPINE_CUT_PLAIN);
    }
    const Reddo2dAtlasRegion *const before = (at != 0u) ? &cut->atlas.regions[at - 1u] : EMBED_NULL;
    const embed_bool later = (before != EMBED_NULL) && (before->index != REDDO2D_ATLAS_NO_INDEX) &&
                             (EMBED_CALL(memor.cmp, MemoriaCfg, .src = before->name, .other = region->name,
                                         .bytes = REDDO2D_CHAIN_BYTES) == 0);
    return !plain && !later;
}

// The file of the region at the place `at` in the stage of the cut, into `file` of REDDO2D_CHAIN_BYTES bytes. The file
// of a frame by its index is that of the image `<name>_<index>`. The answer is REDDO2D_READ, REDDO2D_NONE where the
// stage makes no file of the region, or REDDO2D_TEXT_LONG
static unsigned int spine_cut_file_named(const SpineCut *cut, unsigned int at, char *file)
{
    const Reddo2dAtlasRegion *const region = &cut->atlas.regions[at];
    if (spine_cut_unsized(region) || !spine_cut_staged(cut, at))
    {
        return REDDO2D_NONE;
    }
    if (cut->stage != SPINE_CUT_FRAMES)
    {
        return EMBED_CALL(reddo2d_spine.image_named, Reddo2dSpineCfg, .name = region->name, .file_out = file);
    }
    char frame[REDDO2D_CHAIN_BYTES];
    VerbaLinea line = mmgr_line_over(frame, EMBED_SIZEOF(frame));
    mmgr_line_put(&line, region->name);
    mmgr_line_ch(&line, '_');
    mmgr_line_decimal_signed(&line, region->index);
    return (mmgr_line_finish(&line) != 0u)
               ? EMBED_CALL(reddo2d_spine.image_named, Reddo2dSpineCfg, .name = frame, .file_out = file)
               : REDDO2D_TEXT_LONG;
}

unsigned int spine_cut_files_walked(SpineCut *cut, Reddo2dNameKey *keys)
{
    unsigned int count = 0u;
    char file[REDDO2D_CHAIN_BYTES];
    for (cut->stage = 0u; cut->stage < SPINE_CUT_STAGES; cut->stage += 1u)
    {
        for (unsigned int at = 0u; at < cut->atlas.regions_count; at += 1u)
        {
            if (spine_cut_file_named(cut, at, file) != REDDO2D_READ)
            {
                continue;
            }
            if (keys != EMBED_NULL)
            {
                EMBED_CALL(memor.set, MemoriaCfg, .dst = &keys[count], .val = 0, .bytes = EMBED_SIZEOF(keys[count]));
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = keys[count].name, .src = file,
                           .bytes = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = file, .cap = EMBED_SIZEOF(file)));
            }
            count += 1u;
        }
    }
    return count;
}

// The file of the last find is there, and the cut puts it no more
static void spine_cut_file_done(SpineCut *cut, unsigned int kept)
{
    cut->done[cut->part] = 1u;
    cut->filed = 1u;
    cut->written += (kept == 0u) ? 1u : 0u;
    cut->kept += kept;
}

unsigned int spine_cut_file_found(SpineCut *cut, unsigned int at)
{
    char file[REDDO2D_CHAIN_BYTES];
    Reddo2dPngPart part;
    const unsigned int answer = spine_cut_file_named(cut, at, file);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    // the images of a skeleton are parts of art, and those of an atlas are its files
    if ((cut->named != 0u) && (spine_file_part(file, &part) != REDDO2D_READ))
    {
        return REDDO2D_NONE;
    }
    cut->part = EMBED_CALL(reddo2d_chain.found, Reddo2dChainCfg, .names = cut->parts, .names_count = cut->parts_count,
                           .name = (cut->named != 0u) ? part.name : file);
    if ((cut->part == REDDO2D_NONE) || (cut->done[cut->part] != 0u))
    {
        return REDDO2D_NONE;
    }
    if (!spine_cut_joined(cut->art, cut->images, file, s_png_end) ||
        !spine_cut_joined(cut->target, cut->folder, cut->art, ""))
    {
        return REDDO2D_TEXT_LONG;
    }
    unsigned long long size = 0ULL;
    if ((cut->record != EMBED_NULL) || !platform_file_size(cut->target, &size))
    {
        return REDDO2D_READ;
    }
    spine_cut_file_done(cut, 1u);
    return REDDO2D_NONE;
}

// The `size` bytes at `bytes` written to the file of the last find, its folders made first. The answer is REDDO2D_READ,
// REDDO2D_UNWRITTEN, or a refusal of the put of the record
static unsigned int spine_cut_bytes_put(SpineCut *cut, const unsigned char *bytes, unsigned long long size)
{
    char path[REDDO2D_ART_PATH];
    if (cut->record != EMBED_NULL)
    {
        // An image that no import wrote is the art of a person. It stays as it is with nothing beside it, and the
        // record gets no line of it
        if ((EMBED_CALL(reddo2d_import_record.lined, Reddo2dImportRecordCfg, .record = cut->record, .path = cut->art) ==
             0u) &&
            (EMBED_CALL(reddo2d_import_record.changed, Reddo2dImportRecordCfg, .record = cut->record, .bytes = bytes,
                        .size = size, .path = cut->art, .owner = cut->args->owner) != 0u))
        {
            spine_cut_file_done(cut, 1u);
            return REDDO2D_READ;
        }
        const unsigned int kept = cut->record->kept;
        const unsigned int answer =
            EMBED_CALL(reddo2d_import_record.put, Reddo2dImportRecordCfg, .record = cut->record, .bytes = bytes,
                       .size = size, .path = cut->art, .owner = cut->args->owner, .path_out = path);
        if (answer == REDDO2D_READ)
        {
            // the record counts each file that stays, and thus the put of one file adds 1 at most
            spine_cut_file_done(cut, cut->record->kept - kept);
        }
        return answer;
    }
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = cut->target, .cap = REDDO2D_ART_PATH);
    const embed_word slash = spine_cut_slash(cut->target, length);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = path, .src = cut->target, .bytes = slash);
    path[slash] = '\0';
    if (((slash != length) && !platform_folders_made(path, SPINE_CUT_FOLDER_MODE)) ||
        !platform_file_written(cut->target, bytes, size))
    {
        return REDDO2D_UNWRITTEN;
    }
    spine_cut_file_done(cut, 0u);
    return REDDO2D_READ;
}

unsigned int spine_cut_file_put(SpineCut *cut, const Raster *frame)
{
    const CellOwner *const owner = cut->args->owner;
    const unsigned long long bound =
        EMBED_CALL(reddo2d_png.bound, Reddo2dPngCfg, .width = frame->width, .height = frame->height);
    // the bound of a frame of REDDO2D_PNG_PIXELS at most fits a size
    unsigned char *const file =
        (bound != 0ULL) ? g_platform_guard->temporary_buf_alloc((embed_word)bound, owner) : EMBED_NULL;
    if (file == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    unsigned long long size = 0ULL;
    const unsigned int written =
        EMBED_CALL(reddo2d_png.written, Reddo2dPngCfg, .width = frame->width, .height = frame->height, .raster = frame,
                   .out = file, .room = bound, .size_out = &size, .owner = owner);
    const unsigned int answer = (written == REDDO2D_READ) ? spine_cut_bytes_put(cut, file, size) : written;
    g_platform_guard->buf_release(file, owner);
    return answer;
}
