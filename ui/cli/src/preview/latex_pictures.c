// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// latex_pictures.c: the pictures of the LaTeX preview, each read from its PNG, JPEG or PDF file. preview_latex.c gives
// the shape of the table. Each record holds what one file gave, and a file that changed lets go of it. The pixels go in
// a cell of their count, and the file's bytes in a temporary cell that the read gives back
#include "latex_pictures.h"
#include "../../../../includes/formats/png/png.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"

#include "latex_faces.h"
#include "preview.h"

// the bytes of a PNG file up to the end of its size, and the largest side of a raster that the window stretches
#define PICTURE_HEAD 24u
#define PICTURE_SIDE 16384u
// the most bytes of a PDF file, and the most pixels that one of its pages draws in
#define PICTURE_PDF_BYTES 0x4000000ULL
#define PICTURE_PDF_PIXELS (1ULL << 24u)
// the pixels that the window keeps before a new picture lets the others go
#define PICTURES_PIXELS (1ULL << 24u)

// One picture that the window keeps: its path, its page there, and the time of its file's last write. Then the size of
// the place that it reads for. Then its raster, with no pixels where the file does not read, and whether a draw took it
// since the last layout
typedef struct
{
    char path[PATH_MAX_LEN];
    unsigned int page;
    unsigned long long modified;
    unsigned int width;
    unsigned int height;
    Raster raster;
    int drawn;
} LatexPicture;

static LatexPicture s_pictures[LATEX_PICTURES];
static unsigned int s_picture_count;

// the number of four bytes at `bytes`, the first the highest, as PNG writes it
static unsigned int picture_word(const unsigned char *bytes)
{
    return ((unsigned int)bytes[0] << 24u) | ((unsigned int)bytes[1] << 16u) | ((unsigned int)bytes[2] << 8u) |
           (unsigned int)bytes[3];
}

// Each pixel of `picture` put on white by its alpha. Each pixel is then opaque
static void picture_on_white(Raster *picture)
{
    const unsigned long long count = (unsigned long long)picture->width * picture->height;
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        const Color color = picture->pixels[at];
        const unsigned int alpha = ALPHA_OF(color);
        if (alpha != 0xffu)
        {
            // a channel by its alpha with the white by the rest is 255 times 255 at most
            const unsigned int white = (0xffu * (0xffu - alpha)) + 127u;
            picture->pixels[at] =
                FORMATS_RGB(((RED_OF(color) * alpha) + white) / 0xffu, ((GREEN_OF(color) * alpha) + white) / 0xffu,
                            ((BLUE_OF(color) * alpha) + white) / 0xffu);
        }
    }
}

int latex_picture_jpeg(const char *path, JpegHead *head)
{
    unsigned char mark[2] = {0u};
    unsigned long long got = 0ULL;
    unsigned long long size = 0ULL;
    if (!platform_file_size(path, &size) || !platform_file_read_at(path, 0ULL, mark, EMBED_SIZEOF(mark), &got) ||
        (got < EMBED_SIZEOF(mark)) || (mark[0] != 0xffu) || (mark[1] != 0xd8u))
    {
        return 0;
    }
    // the size of the image can stand after any other marker, thus the call reads the whole file
    unsigned char *const bytes = g_platform_guard->temporary_buf_alloc(size, g_preview_owner);
    const int read = (bytes != EMBED_NULL) && platform_file_read(path, bytes, size, &got) &&
                     (EMBED_CALL(formats_jpeg.head, JpegCfg, .bytes = bytes, .size = got, .head = head) == JPEG_READ);
    g_platform_guard->buf_release(bytes, g_preview_owner);
    return read;
}

unsigned char *latex_picture_pdf(const char *path, unsigned long long *size)
{
    unsigned char mark[5] = {0u};
    unsigned long long got = 0ULL;
    unsigned long long whole = 0ULL;
    if (!platform_file_size(path, &whole) || (whole > PICTURE_PDF_BYTES) ||
        !platform_file_read_at(path, 0ULL, mark, EMBED_SIZEOF(mark), &got) || (got < EMBED_SIZEOF(mark)) ||
        (memor.cmp(&(MemoriaCfg){.src = mark, .other = "%PDF-", .bytes = EMBED_SIZEOF(mark)}) != 0))
    {
        return EMBED_NULL;
    }
    unsigned char *const bytes = g_platform_guard->temporary_buf_alloc(whole, g_preview_owner);
    if ((bytes == EMBED_NULL) || !platform_file_read(path, bytes, whole, size))
    {
        g_platform_guard->buf_release(bytes, g_preview_owner);
        return EMBED_NULL;
    }
    return bytes;
}

int latex_picture_page(const char *path, unsigned int page, PdfHead *head)
{
    unsigned long long size = 0ULL;
    unsigned char *const bytes = latex_picture_pdf(path, &size);
    const int read =
        (bytes != EMBED_NULL) && (EMBED_CALL(formats_pdf.head, PdfCfg, .bytes = bytes, .size = size, .page = page,
                                             .head = head, .owner = g_preview_owner) == PDF_READ);
    g_platform_guard->buf_release(bytes, g_preview_owner);
    return read;
}

// the file of the preview's faces that stands for a face of the style `style`, which a PDF names and does not hold
static const unsigned char *picture_face(unsigned int style, unsigned long long *size)
{
    const unsigned int face = ((style & PDF_FACE_MATH) != 0u)    ? CLI_PREVIEW_FACE_MATH
                              : ((style & PDF_FACE_FIXED) != 0u) ? CLI_PREVIEW_FACE_CODE
                              : ((style & PDF_FACE_SERIF) != 0u) ? CLI_PREVIEW_FACE_SERIF
                                                                 : CLI_PREVIEW_FACE_SANS;
    const unsigned int flags = (((style & PDF_FACE_BOLD) != 0u) ? CLI_PREVIEW_BOLD : 0u) |
                               (((style & PDF_FACE_ITALIC) != 0u) ? CLI_PREVIEW_ITALIC : 0u);
    return latex_file_bytes(latex_file_of(face, flags), size);
}

// The page `page` of the PDF file at `path` drawn into `picture` over a place `width` by `height` pixels. The pixels go
// in a persistent cell, as each frame of the window draws from them and no call holds their lifetime. A place of too
// many pixels takes half of each side, and the window stretches it. 1, or 0 with the cell given back
static int picture_page_drawn(const char *path, unsigned int page, Raster *picture, unsigned int width,
                              unsigned int height)
{
    *picture = (Raster){.width = width, .height = height};
    while (((unsigned long long)picture->width * picture->height) > PICTURE_PDF_PIXELS)
    {
        picture->width = (picture->width + 1u) / 2u;
        picture->height = (picture->height + 1u) / 2u;
    }
    picture->pixels = g_platform_guard->persistent_buf_alloc(
        (unsigned long long)picture->width * picture->height * EMBED_SIZEOF(Color), g_preview_owner);
    unsigned long long size = 0ULL;
    unsigned char *const bytes = (picture->pixels != EMBED_NULL) ? latex_picture_pdf(path, &size) : EMBED_NULL;
    const int read = (bytes != EMBED_NULL) &&
                     (EMBED_CALL(formats_pdf.page, PdfCfg, .bytes = bytes, .size = size, .page = page,
                                 .raster = picture, .face = picture_face, .owner = g_preview_owner) == PDF_READ);
    g_platform_guard->buf_release(bytes, g_preview_owner);
    if (!read)
    {
        latex_picture_released(picture);
    }
    return read;
}

// The size of the PNG or JPEG file at `path` into `across` and `down`, and whether it is a JPEG into `jpeg`. 1, or 0
// where the file gives no size
static int picture_sized(const char *path, unsigned int *across, unsigned int *down, int *jpeg)
{
    JpegHead head = {0};
    *jpeg = latex_picture_jpeg(path, &head);
    if (*jpeg)
    {
        *across = head.width;
        *down = head.height;
        return 1;
    }
    unsigned char bytes[PICTURE_HEAD];
    unsigned long long got = 0ULL;
    if (!platform_file_read_at(path, 0ULL, bytes, EMBED_SIZEOF(bytes), &got) || (got < EMBED_SIZEOF(bytes)) ||
        (memor.cmp(&(MemoriaCfg){.src = bytes, .other = "\x89PNG\r\n\x1a\n", .bytes = 8u}) != 0))
    {
        return 0;
    }
    *across = picture_word(bytes + 16u);
    *down = picture_word(bytes + 20u);
    return (*across != 0u) && (*down != 0u) && (*across <= PNG_SIDE_MAX) && (*down <= PNG_SIDE_MAX);
}

// The PNG or JPEG file at `path` read into `picture`, inside `width_max` by `height_max`. Its pixels go in a persistent
// cell where `kept`, as each frame of the window draws from them and no call holds their lifetime. Else they go in a
// temporary cell. 1, or 0 with each cell given back
static int picture_read_at(const char *path, Raster *picture, unsigned int width_max, unsigned int height_max, int kept)
{
    *picture = (Raster){0};
    unsigned int across = 0u;
    unsigned int down = 0u;
    int jpeg = 0;
    unsigned long long size = 0ULL;
    if (!picture_sized(path, &across, &down, &jpeg) || !platform_file_size(path, &size))
    {
        return 0;
    }
    const unsigned int width = (width_max < across) ? width_max : across;
    const unsigned int height = (height_max < down) ? height_max : down;
    const unsigned long long capacity = (unsigned long long)width * height;
    const unsigned long long pixel_bytes = capacity * EMBED_SIZEOF(Color);
    // the pixels' cell comes before the file's, thus the file's goes back first
    picture->pixels = kept ? g_platform_guard->persistent_buf_alloc(pixel_bytes, g_preview_owner)
                           : g_platform_guard->temporary_buf_alloc(pixel_bytes, g_preview_owner);
    unsigned char *const bytes =
        (picture->pixels != EMBED_NULL) ? g_platform_guard->temporary_buf_alloc(size, g_preview_owner) : EMBED_NULL;
    unsigned long long got = 0ULL;
    int read = (bytes != EMBED_NULL) && platform_file_read(path, bytes, size, &got);
    if (read && jpeg)
    {
        read =
            EMBED_CALL(formats_jpeg.read, JpegCfg, .bytes = bytes, .size = got, .raster = picture, .capacity = capacity,
                       .width_max = width, .height_max = height, .owner = g_preview_owner) == JPEG_READ;
    }
    else if (read)
    {
        read =
            EMBED_CALL(formats_png.read, PngCfg, .bytes = bytes, .size = got, .raster = picture, .capacity = capacity,
                       .width_max = width, .height_max = height, .owner = g_preview_owner) == PNG_READ;
    }
    g_platform_guard->buf_release(bytes, g_preview_owner);
    if (!read)
    {
        latex_picture_released(picture);
        return 0;
    }
    picture_on_white(picture);
    return 1;
}

int latex_picture_read(const char *path, Raster *picture)
{
    return picture_read_at(path, picture, PNG_SIDE_MAX, PNG_SIDE_MAX, 0);
}

int latex_picture_reads(const char *path)
{
    Raster picture = {0};
    // the smallest raster of the reader does, as each size reads the whole file
    const int read = picture_read_at(path, &picture, 1u, 1u, 0);
    latex_picture_released(&picture);
    return read;
}

void latex_picture_released(Raster *picture)
{
    g_platform_guard->buf_release(picture->pixels, g_preview_owner);
    *picture = (Raster){0};
}

const Raster *latex_picture_shown(const char *path, unsigned int page, unsigned int width, unsigned int height)
{
    if ((width == 0u) || (height == 0u))
    {
        return EMBED_NULL;
    }
    unsigned int at = 0u;
    while ((at < s_picture_count) &&
           ((s_pictures[at].page != page) ||
            !cellul.eq(&(CatenaFinitaCfg){.src = s_pictures[at].path, .other = path, .cap = PATH_MAX_LEN})))
    {
        at += 1u;
    }
    // the pixels of the other pictures, where this one does not have its raster yet
    const int ready = (at < s_picture_count) && (s_pictures[at].width == width) && (s_pictures[at].height == height);
    unsigned long long pixels = 0ULL;
    for (unsigned int one = 0u; !ready && (one < s_picture_count); one += 1u)
    {
        pixels += (one != at) ? (unsigned long long)s_pictures[one].raster.width * s_pictures[one].raster.height : 0ULL;
    }
    if ((at == LATEX_PICTURES) || (pixels > PICTURES_PIXELS))
    {
        // a full table, or too many pixels, lets each picture go, and those that still draw read again
        for (unsigned int one = 0u; one < s_picture_count; one += 1u)
        {
            latex_picture_released(&s_pictures[one].raster);
        }
        s_picture_count = 0u;
        at = 0u;
    }
    LatexPicture *const picture = &s_pictures[at];
    const int held = at < s_picture_count;
    if (!held)
    {
        *picture = (LatexPicture){.page = page};
        VerbaLinea line = {picture->path, EMBED_SIZEOF(picture->path), 0ULL};
        mmgr_line_put(&line, path);
        if (mmgr_line_finish(&line) == 0ULL)
        {
            return EMBED_NULL;
        }
        s_picture_count += 1u;
    }
    if (!held || (picture->width != width) || (picture->height != height))
    {
        latex_picture_released(&picture->raster);
        picture->width = width;
        picture->height = height;
        picture->modified = 0ULL;
        (void)platform_file_modified(path, &picture->modified);
        const unsigned int across = (width < PICTURE_SIDE) ? width : PICTURE_SIDE;
        const unsigned int down = (height < PICTURE_SIDE) ? height : PICTURE_SIDE;
        (void)(picture_page_drawn(path, page, &picture->raster, across, down) ||
               picture_read_at(path, &picture->raster, across, down, 1));
    }
    picture->drawn = 1;
    return (picture->raster.pixels != EMBED_NULL) ? &picture->raster : EMBED_NULL;
}

void latex_pictures_followed(void)
{
    unsigned int kept = 0u;
    for (unsigned int at = 0u; at < s_picture_count; at += 1u)
    {
        LatexPicture *const picture = &s_pictures[at];
        unsigned long long modified = 0ULL;
        (void)platform_file_modified(picture->path, &modified);
        if (!picture->drawn || (modified != picture->modified))
        {
            latex_picture_released(&picture->raster);
            continue;
        }
        picture->drawn = 0;
        if (kept != at)
        {
            s_pictures[kept] = *picture;
        }
        kept += 1u;
    }
    s_picture_count = kept;
}

unsigned int latex_pictures_kept(void)
{
    return s_picture_count;
}
