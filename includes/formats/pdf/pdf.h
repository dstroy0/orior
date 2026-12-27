// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pdf.h: a page of a PDF file drawn into a raster. The call reads the objects of ISO 32000, with cross-reference tables
// and streams, object streams, and the filters Flate, LZW, ASCII85, ASCIIHex, RunLength and DCT. The page draws its
// paths, its clips, its colors, its text from the fonts in the file, its forms and its images. The ground is white
// (pdf_page.c)
#ifndef PDF_H
#define PDF_H
#include "../../graphics/raster/raster.h"
#include "embed_dispatch_layout.h"
#include "locus_carcerum/locus_carcerum.h"
#include "verba_scribo/verba_linea.h"

typedef struct PdfCfg PdfCfg;

// The style of a face that a page asks its caller for, as a sum of these. A face with none of them is a plain sans
#define PDF_FACE_BOLD 1u
#define PDF_FACE_ITALIC 2u
#define PDF_FACE_SERIF 4u
#define PDF_FACE_FIXED 8u
#define PDF_FACE_MATH 16u

// The answers of a read. The first is a read that did its work. Then a file that is no PDF that the call reads, a file
// under a password, and a page that the file does not have. Last, a read with no cell for its work
#define PDF_READ 0u
#define PDF_UNREAD 1u
#define PDF_LOCKED 2u
#define PDF_NO_PAGE 3u
#define PDF_NO_CELL 4u

// The count of the pages of a file, and the size of one page in points of 72 to the inch. The size is that of the crop
// box, turned as the page asks
typedef struct
{
    unsigned int pages;
    float width;
    float height;
} PdfHead;

// The count of the pages of the `size` bytes of a PDF file, and the size of the page `page` counted from 0, into
// `head`. Where `sizes` is not EMBED_NULL, the width and the height of each page go into it, up to `sizes_most` pages.
// The call takes its cells from `owner` and gives them back before it returns. The answer is PDF_READ, or why not
unsigned int pdf_head(const PdfCfg *args);
// The page `page` of the file drawn over the whole of `raster`, whose size and pixels the caller gives. Each pixel is
// opaque. The call takes its cells from `owner` and gives them back before it returns. The answer is PDF_READ, or why
// not.
//
// A file can name a font and not hold it. The page then draws the text with the TrueType file that `face` gives for the
// style, at its size in bytes. The bytes stay as they are to the end of the call. Where `face` is EMBED_NULL, or gives
// EMBED_NULL, that text does not draw
unsigned int pdf_page(const PdfCfg *args);
// The page `page` put into `out` as the form object `number` of another PDF. The form draws the page over the unit
// square, as an image does. The objects that it needs follow with the numbers from `first`, and their count goes into
// `objects`. The call names each object to `begun` before its text, and `begun` puts the words that begin an object. A
// call with `out` EMBED_NULL counts the objects alone. The answer is PDF_READ, or why not
unsigned int pdf_form(const PdfCfg *args);

struct PdfCfg
{
    const unsigned char *bytes;
    unsigned long long size;
    unsigned int page;
    PdfHead *head;
    float (*sizes)[2];
    unsigned int sizes_most;
    Raster *raster;
    unsigned int number;
    unsigned int first;
    unsigned int *objects;
    VerbaLinea *out;
    void (*begun)(void *context, unsigned int number);
    void *context;
    const unsigned char *(*face)(unsigned int style, unsigned long long *size);
    const CellOwner *owner;
};

typedef struct
{
    unsigned int (*head)(const PdfCfg *args);
    unsigned int (*page)(const PdfCfg *args);
    unsigned int (*form)(const PdfCfg *args);
} PdfNs;
EMBED_TABLE_LAYOUT(PdfNs, head, page, form);
EMBED_TABLE_STORAGE PdfNs formats_pdf EMBED_UNUSED = {
    .head = pdf_head,
    .page = pdf_page,
    .form = pdf_form,
};

#endif
