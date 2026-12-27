// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine_cut_internal.h: what the sources of the cut of the atlases of Spine share. The first finds the atlases beside
// a JSON, and the second cuts one of them (spine_cut_find.c, spine_cut.c). The third puts its files and its refusals,
// and the fourth gives its notes (spine_cut_file.c, spine_cut_note.c)
#ifndef REDDO2D_SPINE_CUT_INTERNAL_H
#define REDDO2D_SPINE_CUT_INTERNAL_H
#include "art.h"
#include "atlas.h"
#include "chain.h"
#include "spine_internal.h"

// the pages of an atlas that a cut takes: each page, those with straight alpha, or those with `pma`
#define SPINE_CUT_PAGES 0u
#define SPINE_CUT_PAGES_STRAIGHT 1u
#define SPINE_CUT_PAGES_PMA 2u

// The files that a stage of a cut makes, in the order of the stages. The first makes the file of each region with no
// index. The second makes the file of the first frame of each name, and the third the file of each frame by its index
#define SPINE_CUT_PLAIN 0u
#define SPINE_CUT_FIRST 1u
#define SPINE_CUT_FRAMES 2u
#define SPINE_CUT_STAGES 3u

// A cut. It holds its call, the folder of the JSON, and the folder of the art from there, each terminated. `record` is
// the record that the files go through, EMBED_NULL where they take none. Then come the path of the atlas, the path of
// its page that the cut reads, and the atlas. `failed` has a byte for each region and then for each page of the atlas,
// 1 after a refusal of it. Then come the pages that the cut takes, one of SPINE_CUT_PAGES_*, and its stage.
//
// `parts` holds the images that the cut can put, sorted by name, each with its own row as its `place`. `done` has a
// byte for each, 1 where its file is there. The images are those that the skeleton names, where `named` is 1, and else
// those of the atlas. `part` is the row of the image that the cut puts next. `art` is its file from the folder of the
// JSON, and `target` is the whole path of that file.
//
// Next is whether the folder of the art has a file of a region. Then come the counts of the images that the cut put and
// of those whose file stays. Last are the first refusal, REDDO2D_READ where the cut has none, its line, and the path of
// its file
typedef struct
{
    const Reddo2dSpineCfg *args;
    char folder[REDDO2D_ART_PATH];
    char images[REDDO2D_ART_PATH];
    Reddo2dImportRecord *record;
    char file[REDDO2D_ART_PATH];
    char page[REDDO2D_ART_PATH];
    Reddo2dAtlas atlas;
    unsigned char *failed;
    unsigned int pages;
    unsigned int stage;
    unsigned int named;
    const Reddo2dNameKey *parts;
    unsigned int parts_count;
    unsigned char *done;
    unsigned int part;
    char art[REDDO2D_ART_PATH];
    char target[REDDO2D_ART_PATH];
    unsigned int filed;
    unsigned int written;
    unsigned int kept;
    unsigned int refused;
    unsigned int refused_line;
    char refused_path[REDDO2D_ART_PATH];
} SpineCut;

// whether the region `region` and its frame have no size, and thus no pixels for an image
EMBED_INLINE int spine_cut_unsized(const Reddo2dAtlasRegion *region)
{
    return ((region->width == 0u) || (region->height == 0u)) &&
           ((region->original_width == 0u) || (region->original_height == 0u));
}

// `folder`, a slash where `folder` holds bytes and ends in none, `name` and `end` put into `path` of REDDO2D_ART_PATH
// bytes. 1, or 0 where the path does not fit
int spine_cut_joined(char *path, const char *folder, const char *name, const char *end);
// The place of the last slash of either kind among the `length` bytes at `path`, or `length` where it holds none
embed_word spine_cut_slash(const char *path, embed_word length);
// The images that the cut can put, sorted once, each with its row. `keys` holds `count` names, and `done` has a byte
// for each. The answer is REDDO2D_READ or REDDO2D_NO_CELL
unsigned int spine_cut_parts_laid(SpineCut *cut, Reddo2dNameKey *keys, unsigned char *done, unsigned int count);
// The refusal `answer` of the file `path` at its line `line` put on `errors_out` of the call, and kept where it is the
// first one of the cut. A line of 0 is none
void spine_cut_refused(SpineCut *cut, unsigned int answer, const char *path, unsigned int line);
// The files that the regions of the atlas give in each stage, put into `keys` in no order, where that is not
// EMBED_NULL. The answer is their count
unsigned int spine_cut_files_walked(SpineCut *cut, Reddo2dNameKey *keys);
// The file of the region at the place `at` in the stage of the cut found, and its place put into the cut. The answer is
// REDDO2D_READ, REDDO2D_NONE where the stage has nothing to cut there, or REDDO2D_TEXT_LONG
unsigned int spine_cut_file_found(SpineCut *cut, unsigned int at);
// The raster `frame` written as a PNG to the file that the last find put into the cut, through the record where the cut
// has one. The answer is REDDO2D_READ, a refusal of reddo2d_png_written or of the put of a record, REDDO2D_NO_CELL, or
// REDDO2D_UNWRITTEN
unsigned int spine_cut_file_put(SpineCut *cut, const Raster *frame);
// The atlas at `file` of the cut read, and the images that the cut takes cut from its pages. Each refusal goes through
// spine_cut_refused. The answer is REDDO2D_READ, or the refusal of the atlas itself, which then cuts nothing
unsigned int spine_cut_atlas(SpineCut *cut);
// The notes of the atlas of the cut, whose text is `text`, put on `notes_out` of the call where that is not EMBED_NULL.
// Each name of its pairs gives one, and so does each region with no size. A note names the file of the atlas and its
// line. The answer is REDDO2D_READ or REDDO2D_NO_CELL
unsigned int spine_cut_noted(const SpineCut *cut, const char *text);

#endif
