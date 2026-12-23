// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine_cut_internal.h: what the sources of the cut of the atlases of Spine share. The first finds the atlases beside
// a JSON, the second cuts one of them, and the third gives its notes (spine_cut_find.c, spine_cut.c, spine_cut_note.c)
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

// A cut. It holds its call, the folder of the JSON and the folder of the art, each terminated. It holds the path of the
// atlas and the atlas. Then come the pages that it takes, one of SPINE_CUT_PAGES_*, and its stage. Then comes whether
// it takes named images alone. Those images are the `parts`, sorted by name, with their count.
//
// Next is whether the folder of the art has a file of a region. Last are the first refusal of a region of the atlas,
// REDDO2D_READ where it has none, and the line of that region
typedef struct
{
    const Reddo2dSpineCfg *args;
    char folder[REDDO2D_ART_PATH];
    char images[REDDO2D_ART_PATH];
    char file[REDDO2D_ART_PATH];
    Reddo2dAtlas atlas;
    unsigned int pages;
    unsigned int stage;
    unsigned int named;
    const Reddo2dNameKey *parts;
    unsigned int parts_count;
    unsigned int filed;
    unsigned int refused;
    unsigned int refused_line;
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
size_t spine_cut_slash(const char *path, size_t length);
// The atlas at `path_out` of the call read, and the images that the cut takes cut from its pages. The answer is
// REDDO2D_READ, or a refusal of reddo2d_spine_cut
unsigned int spine_cut_atlas(SpineCut *cut);
// The notes of the atlas of the cut, whose text is `text`, put on `notes_out` of the call where that is not NULL. Each
// name of its pairs gives one, and so does each region with no size. A note names the file of the atlas and its line.
// The answer is REDDO2D_READ or REDDO2D_NO_CELL
unsigned int spine_cut_noted(const SpineCut *cut, const char *text);

#endif
