// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// art.c: the read of the art of a skeleton. An SVG file reads into one cell at the size that the disk gives, as each
// input reads once at its count. A folder walks twice through the same listing. The first walk counts the PNG files.
// The second walk names and reads each file into the one cell of the parts and the rasters. The parts then sort once
// (png_art.c)
#include "art.h"
#include "../../platform/platform.h"
#include "../../platform/platform_pool.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the end of the name of an SVG file and of a PNG file, and their bytes
static const char s_svg_end[] = ".svg";
static const char s_png_end[] = ".png";
#define ART_END_BYTES 4u

// the bytes of the name of an image: a chain, then `_` and the digits of an index
#define ART_IMAGE_BYTES (REDDO2D_CHAIN_BYTES + REDDO2D_PNG_INDEX_DIGITS + 2u)
#define ART_SEQUENCE_WORDS (REDDO2D_SEQUENCE_IMAGES / 64u)
_Static_assert((REDDO2D_SEQUENCE_IMAGES % 64u) == 0u, "art.c: the images of a sequence fill each word of the bits");

// The images of a sequence. It holds the name before the number, with its bytes. The first walk finds the least
// number and its digits, 0 for a number with no zero before it. The second walk, `counts` 1, sets the bit of each
// number from the least one on
typedef struct
{
    char name[ART_IMAGE_BYTES];
    unsigned int length;
    int counts;
    unsigned int least;
    unsigned int digits;
    unsigned long long seen[ART_SEQUENCE_WORDS];
} ArtSequence;

// The names of the images of the attachments, a row for each attachment and empty for one with no image. Then come the
// count of the rows, and a bit for each image that the walk has not seen
typedef struct
{
    char (*names)[ART_IMAGE_BYTES];
    unsigned int count;
    unsigned long long *missing;
} ArtMissing;

// A walk of a folder of PNG files. It holds the path of the file at hand, its bytes, and the bytes of the path of the
// art with the slash after it. It holds the count of the PNG files, the bytes of the largest, and the newest time of
// change. It holds whether the walk fills, and the place in the cell for the bytes of one file. Last come the art, the
// owner, whether the cells go on the persistent tier, and the answer.
//
// A walk for the images of a sequence holds the sequence, and one for the images that are not there holds those. These
// two read no file
typedef struct
{
    char path[REDDO2D_ART_PATH];
    unsigned int length;
    unsigned int base;
    unsigned int count;
    unsigned long long largest;
    unsigned long long newest;
    unsigned int filling;
    unsigned char *bytes;
    Reddo2dArt *art;
    const CellOwner *owner;
    unsigned int persistent;
    unsigned int answer;
    ArtSequence *sequence;
    ArtMissing *missing;
} ArtWalk;

// a cell of `bytes` from the owner of the walk, on the persistent tier where the walk asks for it, else temporary
static void *art_cell_taken(const ArtWalk *walk, embed_word bytes)
{
    return (walk->persistent != 0u) ? g_platform_guard->persistent_buf_alloc(bytes, walk->owner)
                                    : g_platform_guard->temporary_buf_alloc(bytes, walk->owner);
}

// the bytes of a terminated text, a path at most
static unsigned int art_length(const char *text)
{
    // a path is far shorter than an unsigned int counts
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = REDDO2D_ART_PATH);
}

// whether the `length` bytes at `name` end in `end`, in any case
static int art_ends(const char *name, unsigned int length, const char *end)
{
    return (length > ART_END_BYTES) && EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = name + length - ART_END_BYTES,
                                                  .cap = ART_END_BYTES, .other = end, .ci = 1);
}

// `name` put on the path of the walk after a slash. 1, or 0 where the path passes REDDO2D_ART_PATH
static int art_joined(ArtWalk *walk, const char *name)
{
    const unsigned int length = art_length(name);
    if ((walk->length + 1u + length + 1u) > REDDO2D_ART_PATH)
    {
        return 0;
    }
    walk->path[walk->length] = '/';
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = walk->path + walk->length + 1u, .src = name,
               .bytes = (embed_word)length + 1u);
    walk->length += 1u + length;
    return 1;
}

// The PNG file at the path of the walk counted, with its size and its time of change kept where each is the largest.
// The answer is REDDO2D_READ, or REDDO2D_NAME_UNKNOWN where the disk gives no size or no time
static unsigned int art_png_counted(ArtWalk *walk)
{
    unsigned long long size = 0ULL;
    unsigned long long changed = 0ULL;
    if (!platform_file_size(walk->path, &size) || !platform_file_modified(walk->path, &changed))
    {
        return REDDO2D_NAME_UNKNOWN;
    }
    walk->largest = (size > walk->largest) ? size : walk->largest;
    walk->newest = (changed > walk->newest) ? changed : walk->newest;
    return REDDO2D_READ;
}

// The PNG file at the path of the walk named into its part. It reads through the place for the bytes of one file into
// the raster of its place. The read refuses a file past the largest size of the count. The answer is REDDO2D_READ, or
// the refusal of the name or of the read
static unsigned int art_png_read(ArtWalk *walk)
{
    Reddo2dArt *const art = walk->art;
    const unsigned int file = walk->count;
    const unsigned int named =
        EMBED_CALL(reddo2d_png_art.named, Reddo2dPngArtCfg, .path = walk->path + walk->base,
                   .length = walk->length - walk->base, .file = file, .part_out = &art->parts[file]);
    unsigned long long got = 0ULL;
    if (named != REDDO2D_READ)
    {
        return named;
    }
    if (!platform_file_read(walk->path, walk->bytes, walk->largest, &got))
    {
        return REDDO2D_NAME_UNKNOWN;
    }
    art->raster_list[file] = &art->rasters[file];
    return EMBED_CALL(reddo2d_png_art.read, Reddo2dPngArtCfg, .bytes = walk->bytes, .size = got,
                      .raster_out = &art->rasters[file], .owner = walk->owner, .persistent = walk->persistent);
}

// the image `name` of `length` bytes put into the sequence, where it is the name of the sequence and a number
static void art_image_seen(ArtSequence *sequence, const char *name, unsigned int length)
{
    static const char s_digits[] = "0123456789";
    const unsigned int digits = (length > sequence->length) ? (length - sequence->length) : 0u;
    if ((digits == 0u) || (digits > REDDO2D_SEQUENCE_DIGITS) ||
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = name, .other = sequence->name, .bytes = sequence->length) != 0) ||
        (EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = name + sequence->length, .cap = digits, .other = s_digits) !=
         (embed_word)digits))
    {
        return;
    }
    char number[REDDO2D_SEQUENCE_DIGITS + 1u] = {0};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = number, .src = name + sequence->length, .bytes = digits);
    // REDDO2D_SEQUENCE_DIGITS digits lie inside an unsigned int
    const unsigned int value =
        (unsigned int)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = number, .end = EMBED_NULL, .base = 10u);
    // a number with a zero before it shows the least digits of each number
    const unsigned int led = ((digits > 1u) && (number[0] == '0')) ? digits : 0u;
    if (value > REDDO2D_SEQUENCE_START)
    {
        return;
    }
    if (!sequence->counts)
    {
        const int first = (value < sequence->least) || ((value == sequence->least) && (led < sequence->digits));
        sequence->least = first ? value : sequence->least;
        sequence->digits = first ? led : sequence->digits;
        return;
    }
    // a number with no zero before it has its own digits, which are the least digits or more
    const int written = (led != 0u) ? (led == sequence->digits) : (digits >= sequence->digits);
    if (written && (value >= sequence->least) && ((value - sequence->least) < REDDO2D_SEQUENCE_IMAGES))
    {
        const unsigned int place = value - sequence->least;
        sequence->seen[place / 64u] |= 1ULL << (place % 64u);
    }
}

// the image `name` is in the art, and each attachment that has it gives back its bit
static void art_image_had(const ArtMissing *missing, const char *name)
{
    for (unsigned int at = 0u; at < missing->count; at += 1u)
    {
        const int same = (name[0] != '\0') && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = missing->names[at],
                                                         .other = name, .cap = ART_IMAGE_BYTES);
        missing->missing[at / 64u] &= ~((same ? 1ULL : 0ULL) << (at % 64u));
    }
}

// The name of the image of the PNG file `path` of `length` bytes into `image`, of ART_IMAGE_BYTES. It is the name of
// its part, then the index as the path gives it. The answer is its bytes, 0 for a file that names no part
static unsigned int art_image_named(const char *path, unsigned int length, char *image)
{
    Reddo2dPngPart part;
    if (EMBED_CALL(reddo2d_png_art.named, Reddo2dPngArtCfg, .path = path, .length = length, .part_out = &part) !=
        REDDO2D_READ)
    {
        return 0u;
    }
    const unsigned int stem = art_length(part.name);
    VerbaLinea line = mmgr_line_over(image, ART_IMAGE_BYTES);
    (void)mmgr_line_put_n(&line, part.name, stem);
    // the name of the part takes the place of as many bytes of the path
    (void)mmgr_line_put_n(&line, path + stem, (embed_word)length - ART_END_BYTES - stem);
    // a name of an image is under ART_IMAGE_BYTES
    return (unsigned int)mmgr_line_finish(&line);
}

static void art_entry(void *context, const char *name, int folder);

// each entry of the folder at the path of the walk, the path as it was after
static void art_listed(ArtWalk *walk)
{
    if (!platform_folder_listed(walk->path, art_entry, walk))
    {
        walk->answer = (walk->answer == REDDO2D_READ) ? REDDO2D_NAME_UNKNOWN : walk->answer;
    }
}

// An entry of a folder of the walk. A folder lists in turn, and a PNG file counts, or names and reads where the walk
// fills. The walk stops at its first refusal
static void art_entry(void *context, const char *name, int folder)
{
    ArtWalk *const walk = (ArtWalk *)context;
    const unsigned int length = art_length(name);
    const int dots = (name[0] == '.');
    if ((walk->answer != REDDO2D_READ) || dots || (!folder && !art_ends(name, length, s_png_end)))
    {
        return;
    }
    const unsigned int was = walk->length;
    if (!art_joined(walk, name))
    {
        walk->answer = REDDO2D_TEXT_LONG;
        return;
    }
    if (folder)
    {
        art_listed(walk);
    }
    else if ((walk->sequence != EMBED_NULL) || (walk->missing != EMBED_NULL))
    {
        char image[ART_IMAGE_BYTES] = {0};
        const unsigned int bytes = art_image_named(walk->path + walk->base, walk->length - walk->base, image);
        if (walk->sequence != EMBED_NULL)
        {
            art_image_seen(walk->sequence, image, bytes);
        }
        else if (bytes != 0u)
        {
            art_image_had(walk->missing, image);
        }
    }
    else
    {
        walk->answer = (walk->filling != 0u) ? art_png_read(walk) : art_png_counted(walk);
        walk->count += 1u;
    }
    walk->length = was;
    walk->path[was] = '\0';
}

// The folder of PNG files at the path of the walk read. The first walk counts the files and finds the largest. One
// cell then holds the parts, the rasters, their list, and the bytes of one file, under the rasters that the reads
// take. The second walk names and reads each file, and the parts sort. The answer is REDDO2D_READ or a refusal
static unsigned int art_folder_read(ArtWalk *walk, unsigned int *line_out)
{
    Reddo2dArt *const art = walk->art;
    const unsigned int base = walk->length;
    art_listed(walk);
    const unsigned int count = walk->count;
    if (walk->answer != REDDO2D_READ)
    {
        return walk->answer;
    }
    if (walk->largest > ((unsigned long long)REDDO2D_PNG_PIXELS * EMBED_SIZEOF(Color)))
    {
        return REDDO2D_BUDGET;
    }
    const embed_word parts = (((embed_word)count * EMBED_SIZEOF(Reddo2dPngPart)) + 7u) & ~(embed_word)7u;
    const embed_word rasters = (((embed_word)count * EMBED_SIZEOF(Raster)) + 7u) & ~(embed_word)7u;
    const embed_word list = (((embed_word)count * EMBED_SIZEOF(Raster *)) + 7u) & ~(embed_word)7u;
    // the largest file is under the bound of the pixels of a PNG, as checked, and fits a size
    const embed_word bytes = (embed_word)walk->largest + 1u;
    unsigned char *const cell = art_cell_taken(walk, parts + rasters + list + bytes);
    if (cell == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = cell, .val = 0u, .bytes = parts + rasters + list);
    art->cell = cell;
    art->parts = (Reddo2dPngPart *)(void *)cell;
    art->rasters = (Raster *)(void *)(cell + parts);
    art->raster_list = (const Raster **)(void *)(cell + parts + rasters);
    art->parts_count = count;
    walk->bytes = cell + parts + rasters + list;
    walk->count = 0u;
    walk->filling = 1u;
    walk->length = base;
    walk->path[base] = '\0';
    art_listed(walk);
    if (walk->answer != REDDO2D_READ)
    {
        return walk->answer;
    }
    return EMBED_CALL(reddo2d_png_art.sorted, Reddo2dPngArtCfg, .parts = art->parts, .count = count,
                      .owner = walk->owner, .refused_out = line_out);
}

// The SVG file at the path of the walk read into one cell at its size, then through svg_file. The answer is
// REDDO2D_READ, REDDO2D_NAME_UNKNOWN, REDDO2D_NO_CELL, or the refusal of the read of the SVG
static unsigned int art_svg_read(ArtWalk *walk, unsigned int *line_out)
{
    Reddo2dArt *const art = walk->art;
    unsigned long long size = 0ULL;
    if (!platform_file_size(walk->path, &size) || (size >= (1ULL << 32u)))
    {
        return REDDO2D_NAME_UNKNOWN;
    }
    art->text = art_cell_taken(walk, (embed_word)size + 1u);
    if (art->text == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    unsigned long long got = 0ULL;
    if (!platform_file_read(walk->path, art->text, size, &got))
    {
        return REDDO2D_NAME_UNKNOWN;
    }
    art->text[got] = '\0';
    // a file under 4 GiB fits an unsigned int, as checked
    return EMBED_CALL(reddo2d_svg_file.read, Reddo2dSvgFileCfg, .text = art->text, .length = (unsigned int)got,
                      .file = &art->svg, .owner = walk->owner, .persistent = walk->persistent, .line_out = line_out);
}

void reddo2d_art_ended(const Reddo2dArtCfg *args)
{
    Reddo2dArt *const art = args->art;
    for (unsigned int file = art->parts_count; file > 0u; file -= 1u)
    {
        if (art->rasters[file - 1u].pixels != EMBED_NULL)
        {
            g_platform_guard->buf_release(art->rasters[file - 1u].pixels, args->owner);
        }
    }
    if (art->cell != EMBED_NULL)
    {
        g_platform_guard->buf_release(art->cell, args->owner);
    }
    EMBED_CALL(reddo2d_svg_file.ended, Reddo2dSvgFileCfg, .file = &art->svg, .owner = args->owner);
    if (art->text != EMBED_NULL)
    {
        g_platform_guard->buf_release(art->text, args->owner);
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = art, .val = 0u, .bytes = EMBED_SIZEOF(Reddo2dArt));
}

int reddo2d_art_rooted(const Reddo2dArtCfg *args)
{
    const char *const path = args->images;
    return (path[0] == '/') || (path[0] == '\\') || ((path[0] != '\0') && (path[1] == ':'));
}

// The path of the art that `images` names, from `folder`, put on the walk. 1, or 0 where it passes REDDO2D_ART_PATH
static int art_path_put(ArtWalk *walk, const Reddo2dArtCfg *args)
{
    if (reddo2d_art_rooted(args))
    {
        walk->length = art_length(args->images);
        walk->base = walk->length + 1u;
        return EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = walk->path, .src = args->images,
                          .cap = REDDO2D_ART_PATH) < (REDDO2D_ART_PATH - 1u);
    }
    walk->length = art_length(args->folder);
    if ((walk->length + 1u) > REDDO2D_ART_PATH)
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = walk->path, .src = args->folder, .bytes = (embed_word)walk->length + 1u);
    if (!art_joined(walk, args->images))
    {
        return 0;
    }
    walk->base = walk->length + 1u;
    return 1;
}

unsigned int reddo2d_art_stamp(const Reddo2dArtCfg *args)
{
    *args->stamp_out = (Reddo2dArtStamp){0};
    const unsigned int images = art_length(args->images);
    if (images == 0u)
    {
        return REDDO2D_READ;
    }
    ArtWalk stamped = {.answer = REDDO2D_READ};
    ArtWalk *const walk = &stamped;
    if (!art_path_put(walk, args))
    {
        return REDDO2D_TEXT_LONG;
    }
    if (art_ends(args->images, images, s_svg_end))
    {
        walk->count = 1u;
        walk->answer = platform_file_modified(walk->path, &walk->newest) ? REDDO2D_READ : REDDO2D_NAME_UNKNOWN;
    }
    else
    {
        art_listed(walk);
    }
    *args->stamp_out = (Reddo2dArtStamp){walk->newest, walk->count};
    return walk->answer;
}

// Each image of the SVG file or of the folder of the call put into `sequence`. The answer is REDDO2D_READ or a
// refusal of the walk
static unsigned int art_images_seen(const Reddo2dArtCfg *args, const Reddo2dArt *art, ArtSequence *sequence)
{
    for (unsigned int at = 0u; (art != EMBED_NULL) && (at < art->svg.document.groups_count); at += 1u)
    {
        const char *const name = art->svg.document.groups[at].name;
        art_image_seen(sequence, name, art_length(name));
    }
    ArtWalk walk = {.answer = REDDO2D_READ, .sequence = sequence};
    if ((art == EMBED_NULL) && !art_path_put(&walk, args))
    {
        return REDDO2D_TEXT_LONG;
    }
    if (art == EMBED_NULL)
    {
        art_listed(&walk);
    }
    return walk.answer;
}

// The name of the call into the sequence. The name of a PNG file has dots in place
// of the slashes of its path. The digit of an image makes the name of a part. 1, or 0 for a name that no image has
static int art_sequence_named(const Reddo2dArtCfg *args, int svg, ArtSequence *sequence)
{
    char path[ART_IMAGE_BYTES + ART_END_BYTES];
    VerbaLinea line = mmgr_line_over(path, EMBED_SIZEOF(path));
    mmgr_line_put(&line, args->name);
    mmgr_line_put(&line, svg ? "" : "1.png");
    // a chain and the end of a file lie inside the room
    const unsigned int length = (unsigned int)mmgr_line_finish(&line);
    if (svg)
    {
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = sequence->name, .src = path, .cap = ART_IMAGE_BYTES);
        sequence->length = length;
        return length != 0u;
    }
    const unsigned int named = (length != 0u) ? art_image_named(path, length, sequence->name) : 0u;
    sequence->length = (named != 0u) ? (named - 1u) : 0u;
    return named > 1u;
}

unsigned int reddo2d_art_sequence(const Reddo2dArtCfg *args)
{
    *args->sequence_out = (Reddo2dSequence){0};
    const int svg = art_ends(args->images, art_length(args->images), s_svg_end);
    ArtSequence sequence = {.least = REDDO2D_NONE};
    if ((args->images[0] == '\0') || !art_sequence_named(args, svg, &sequence))
    {
        return REDDO2D_NAME_UNKNOWN;
    }
    Reddo2dArt art = {0};
    unsigned int line = 0u;
    Reddo2dArtCfg read = *args;
    read.art = &art;
    read.line_out = &line;
    read.persistent = 0u;
    unsigned int answer = svg ? reddo2d_art_read(&read) : REDDO2D_READ;
    const Reddo2dArt *const held = svg ? &art : EMBED_NULL;
    // the first walk finds the least number, and the second the numbers after it
    for (int walk = 0; (answer == REDDO2D_READ) && (walk < 2); walk += 1)
    {
        sequence.counts = walk;
        answer = art_images_seen(args, held, &sequence);
        const int none = (answer == REDDO2D_READ) && (sequence.least == REDDO2D_NONE);
        answer = none ? REDDO2D_NAME_UNKNOWN : answer;
    }
    // a read that refused has no cells to give back
    reddo2d_art_ended(&read);
    unsigned int count = 0u;
    while ((answer == REDDO2D_READ) && (count < REDDO2D_SEQUENCE_IMAGES) &&
           (((sequence.seen[count / 64u] >> (count % 64u)) & 1ULL) != 0ULL))
    {
        count += 1u;
    }
    if (answer == REDDO2D_READ)
    {
        *args->sequence_out = (Reddo2dSequence){.count = count, .start = sequence.least, .digits = sequence.digits};
    }
    return answer;
}

// The name of the image of the attachment `one` into `name`, of ART_IMAGE_BYTES. It is empty for one with no image. The
// name of a PNG file has dots in place of the slashes of its path. A sequence gives its image `image`, from 0. 1 where
// the attachment has an image
static int art_attachment_named(const Reddo2dAttachment *one, int svg, unsigned int image, char *name)
{
    name[0] = '\0';
    const int drawn = ((one->type == REDDO2D_ATTACHMENT_REGION) && (one->shapes == 0u)) ||
                      (one->type == REDDO2D_ATTACHMENT_MESH) || (one->type == REDDO2D_ATTACHMENT_LINKEDMESH);
    if (!drawn)
    {
        return 0;
    }
    char path[ART_IMAGE_BYTES + ART_END_BYTES + REDDO2D_SEQUENCE_DIGITS];
    VerbaLinea line = mmgr_line_over(path, EMBED_SIZEOF(path));
    mmgr_line_put(&line, one->path);
    if (one->value[REDDO2D_ATTACHMENT_SEQUENCE_COUNT] != 0.0)
    {
        // the numbers of a sequence are small whole numbers, which the read holds
        const unsigned int number = (unsigned int)one->value[REDDO2D_ATTACHMENT_SEQUENCE_START] + image;
        const unsigned int digits = (unsigned int)one->value[REDDO2D_ATTACHMENT_SEQUENCE_DIGITS];
        mmgr_line_decimal(&line, number, (digits != 0u) ? digits : 1u);
    }
    mmgr_line_put(&line, svg ? "" : s_png_end);
    // a chain, a number and the end of a file lie inside the room
    const unsigned int length = (unsigned int)mmgr_line_finish(&line);
    if (svg)
    {
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = name, .src = path, .cap = ART_IMAGE_BYTES);
    }
    else if ((length == 0u) || (art_image_named(path, length, name) == 0u))
    {
        name[0] = '\0';
    }
    return 1;
}

unsigned int reddo2d_art_missing(const Reddo2dArtCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->missing_out, .val = 0,
               .bytes = REDDO2D_ART_WORDS * EMBED_SIZEOF(unsigned long long));
    const int svg = art_ends(skeleton->images, art_length(skeleton->images), s_svg_end);
    ArtMissing missing = {.names = g_platform_guard->temporary_buf_alloc(
                              ((embed_word)skeleton->count.attachments + 1u) * ART_IMAGE_BYTES, args->owner),
                          .count = skeleton->count.attachments,
                          .missing = args->missing_out};
    if (missing.names == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    for (unsigned int at = 0u; at < missing.count; at += 1u)
    {
        const Reddo2dAttachment *const one = &skeleton->attachments[at];
        const int imaged = art_attachment_named(
            // the setup frame of a sequence is a small whole number, which the read holds
            one, svg, (unsigned int)one->value[REDDO2D_ATTACHMENT_SEQUENCE_SETUP], missing.names[at]);
        args->missing_out[at / 64u] |= (imaged ? 1ULL : 0ULL) << (at % 64u);
    }
    Reddo2dArt art = {0};
    unsigned int line = 0u;
    Reddo2dArtCfg read = *args;
    read.images = skeleton->images;
    read.art = &art;
    read.line_out = &line;
    read.persistent = 0u;
    unsigned int answer = svg ? reddo2d_art_read(&read) : REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < art.svg.document.groups_count); at += 1u)
    {
        art_image_had(&missing, art.svg.document.groups[at].name);
    }
    ArtWalk walk = {.answer = answer, .missing = &missing};
    const int walks = !svg && (skeleton->images[0] != '\0');
    if (walks && !art_path_put(&walk, &read))
    {
        walk.answer = REDDO2D_TEXT_LONG;
    }
    else if (walks)
    {
        art_listed(&walk);
    }
    // a read that refused has no cells to give back
    reddo2d_art_ended(&read);
    g_platform_guard->buf_release(missing.names, args->owner);
    return walk.answer;
}

// the images of the attachment `one`: those of its sequence, or 1
static unsigned int art_attachment_images(const Reddo2dAttachment *one)
{
    // the count of a sequence is a small whole number, which the read holds
    const unsigned int count = (unsigned int)one->value[REDDO2D_ATTACHMENT_SEQUENCE_COUNT];
    return (count != 0u) ? count : 1u;
}

// the order of two names of images, whose bytes past their ends are 0
static int art_name_order(const void *left, const void *right)
{
    // the difference of two bytes fits an int
    return (int)EMBED_CALL(memor.cmp, MemoriaCfg, .src = left, .other = right, .bytes = ART_IMAGE_BYTES);
}

// The place of `name` among the `count` sorted names at `names`, REDDO2D_NONE where they do not have it. Each search
// for one name gives one place, also where the names have it more than once
static unsigned int art_name_place(const char (*names)[ART_IMAGE_BYTES], unsigned int count, const char *name)
{
    unsigned int low = 0u;
    unsigned int high = count;
    unsigned int place = REDDO2D_NONE;
    while ((place == REDDO2D_NONE) && (low < high))
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int order = art_name_order(names[middle], name);
        place = (order == 0) ? middle : REDDO2D_NONE;
        low = (order < 0) ? (middle + 1u) : low;
        high = (order < 0) ? high : middle;
    }
    return place;
}

// A bit into `missing` for each attachment of `skeleton` whose image has no file. `names` has the `count` sorted names
// of the images, and `had` has a bit for the place of each of them with a file. A sequence looks for its setup frame
static void art_missing_put(const Reddo2dSkeleton *skeleton, const char (*names)[ART_IMAGE_BYTES], unsigned int count,
                            const unsigned long long *had, unsigned long long *missing)
{
    const int svg = art_ends(skeleton->images, art_length(skeleton->images), s_svg_end);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = missing, .val = 0u,
               .bytes = REDDO2D_ART_WORDS * EMBED_SIZEOF(unsigned long long));
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        const Reddo2dAttachment *const one = &skeleton->attachments[at];
        char image[ART_IMAGE_BYTES] = {0};
        // the setup frame of a sequence is a small whole number, which the read holds
        const int imaged =
            art_attachment_named(one, svg, (unsigned int)one->value[REDDO2D_ATTACHMENT_SEQUENCE_SETUP], image);
        const unsigned int place = imaged ? art_name_place(names, count, image) : REDDO2D_NONE;
        const int found = (place != REDDO2D_NONE) && (((had[place / 64u] >> (place % 64u)) & 1ULL) != 0ULL);
        missing[at / 64u] |= ((imaged && !found) ? 1ULL : 0ULL) << (at % 64u);
    }
}

unsigned int reddo2d_art_used(const Reddo2dArtCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const int svg = art_ends(skeleton->images, art_length(skeleton->images), s_svg_end);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->used_out, .val = 0u,
               .bytes = ((embed_word)(args->count + 63u) / 64u) * EMBED_SIZEOF(unsigned long long));
    // the attachments are under REDDO2D_ATTACHMENTS, and so the images of all sequences lie inside the sum
    unsigned int room = 1u;
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        room += art_attachment_images(&skeleton->attachments[at]);
    }
    char (*const names)[ART_IMAGE_BYTES] =
        g_platform_guard->temporary_buf_alloc((embed_word)room * ART_IMAGE_BYTES, args->owner);
    // the scratch of the sort, and then a bit for each name that has a file
    unsigned long long *const spare =
        (names != EMBED_NULL) ? g_platform_guard->temporary_buf_alloc((embed_word)room * ART_IMAGE_BYTES, args->owner)
                              : EMBED_NULL;
    if (spare == EMBED_NULL)
    {
        if (names != EMBED_NULL)
        {
            g_platform_guard->buf_release(names, args->owner);
        }
        return REDDO2D_NO_CELL;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = names, .val = 0u, .bytes = (embed_word)room * ART_IMAGE_BYTES);
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        const Reddo2dAttachment *const one = &skeleton->attachments[at];
        for (unsigned int image = 0u; image < art_attachment_images(one); image += 1u)
        {
            // a name that is empty gives its place to the next one
            count += (art_attachment_named(one, svg, image, names[count]) && (names[count][0] != '\0')) ? 1u : 0u;
        }
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = names, .bytes = ART_IMAGE_BYTES, .scratch = spare, .count = count,
                     .order = art_name_order);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = spare, .val = 0u,
               .bytes = ((embed_word)(room + 63u) / 64u) * EMBED_SIZEOF(unsigned long long));
    for (unsigned int file = 0u; file < args->count; file += 1u)
    {
        const char *const path = args->names_read[file];
        char image[ART_IMAGE_BYTES] = {0};
        if (svg)
        {
            EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = image, .src = path, .cap = REDDO2D_CHAIN_BYTES);
        }
        const int named = svg || (art_image_named(path, art_length(path), image) != 0u);
        const unsigned int place =
            named ? art_name_place((const char (*)[ART_IMAGE_BYTES])names, count, image) : REDDO2D_NONE;
        if (place != REDDO2D_NONE)
        {
            args->used_out[file / 64u] |= 1ULL << (file % 64u);
            spare[place / 64u] |= 1ULL << (place % 64u);
        }
    }
    if (args->missing_out != EMBED_NULL)
    {
        art_missing_put(skeleton, (const char (*)[ART_IMAGE_BYTES])names, count, spare, args->missing_out);
    }
    g_platform_guard->buf_release(spare, args->owner);
    g_platform_guard->buf_release(names, args->owner);
    return REDDO2D_READ;
}

unsigned int reddo2d_art_read(const Reddo2dArtCfg *args)
{
    Reddo2dArt *const art = args->art;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = art, .val = 0u, .bytes = EMBED_SIZEOF(Reddo2dArt));
    *args->line_out = 0u;
    const unsigned int images = art_length(args->images);
    if (images == 0u)
    {
        return REDDO2D_READ;
    }
    ArtWalk walk = {.art = art, .owner = args->owner, .persistent = args->persistent, .answer = REDDO2D_READ};
    if (!art_path_put(&walk, args))
    {
        return REDDO2D_TEXT_LONG;
    }
    const int svg = art_ends(args->images, images, s_svg_end);
    art->kind = svg ? REDDO2D_ART_SVG : REDDO2D_ART_PNG;
    const unsigned int answer = svg ? art_svg_read(&walk, args->line_out) : art_folder_read(&walk, args->line_out);
    if (answer != REDDO2D_READ)
    {
        reddo2d_art_ended(args);
    }
    return answer;
}
