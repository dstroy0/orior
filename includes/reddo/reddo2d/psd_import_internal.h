// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// psd_import_internal.h: what the files of the import of a PSD share. It is the import itself, the image of a layer,
// and the lines of the text of a skeleton
#ifndef REDDO2D_PSD_IMPORT_INTERNAL_H
#define REDDO2D_PSD_IMPORT_INTERNAL_H
#include "../../codecs/blake3/blake3.h"
#include "pose.h"
#include "psd_import.h"
#include "psd_layers.h"

// An image as the skeleton shows it: its size in pixels, 0 for a layer with no pixel, and its middle from the origin.
// `shared` is 1 for a smart object, and `digest` is then that of its pixels
typedef struct
{
    unsigned int width;
    unsigned int height;
    double x;
    double y;
    unsigned int shared;
    unsigned char digest[BLAKE3_BYTES];
} PsdPlaced;

// the matrix of a bone in the world and its place
typedef struct
{
    double a;
    double b;
    double c;
    double d;
    double x;
    double y;
} PsdFrame;

// An import: its call, its file with the records, and what their names ask for. Then come the image of each entry of
// the set, and the origin in the pixels of the file.
//
// `into` is the skeleton that takes the import, with its setup pose, and both are EMBED_NULL for a new skeleton. Then
// comes the frame of each bone of the set, with that of the root after them. Last is the bone of `into` for each bone
// of the set, REDDO2D_NONE for a new one
typedef struct
{
    const Reddo2dPsdImportCfg *args;
    PsdReadFile file;
    PsdReadLayer *layers;
    Reddo2dPsdRecord *records;
    Reddo2dPsdSet set;
    PsdPlaced *placed;
    double origin[2];
    const Reddo2dSkeleton *into;
    Reddo2dPose *pose;
    PsdFrame *frames;
    unsigned int *bones_into;
} PsdImport;

// The image `at` of the set drawn, with its trim, its scale, its turn and its padding, into `raster_out`. Its pixels
// are a cell of the owner of the import, which the caller gives back. They are EMBED_NULL for an image with no pixel.
// Their colors do not carry their alpha. The size and the middle go into the import. The answer is REDDO2D_READ, or
// REDDO2D_MARKUP, REDDO2D_RANGE or REDDO2D_NO_CELL (psd_import_image.c)
unsigned int psd_image_drawn(PsdImport *import, unsigned int at, Raster *raster_out);

// The name of the layer `record` kept as the refusal of the import. The answer is `answer`. This call and those below
// are in psd_import.c, but for the last one
unsigned int psd_refused(const PsdImport *import, unsigned int answer, unsigned int record);
// The frames of the bones of the set, after each image has its place
void psd_frames_made(PsdImport *import);
// the frame of the bone `bone` of the set, that of the root for REDDO2D_NONE
const PsdFrame *psd_frame(const PsdImport *import, unsigned int bone);
// The chain of the bone `bone` of the set with `name` after it into `chain` of REDDO2D_CHAIN_BYTES bytes. An empty
// `name` gives the chain of the bone alone. 1, or 0 where it does not fit
int psd_chain_put(const PsdImport *import, unsigned int bone, const char *name, char *chain);
// The chain of the `slot` of the image `at` into `chain` of REDDO2D_CHAIN_BYTES bytes, empty where it does not fit. The
// answer is the place of that `slot` in `into`, REDDO2D_NONE for a new one
unsigned int psd_slot_put(const PsdImport *import, unsigned int at, char *chain);
// 1 where the image `at` is on the skeleton, as an image with no pixel is not
int psd_shown(const PsdImport *import, unsigned int at);
// The first image on the skeleton with the name that the image `at` has at `name`, the offset of a name in its record.
// It is `at` where no image before it has that name
unsigned int psd_first(const PsdImport *import, unsigned int at, embed_word name);
// The statement of the bone `bone` of the set onto `out`. Then that of the `slot` with the chain `chain` and the first
// image `at`, the attachment of the image `at`, and the skin `skin` with its attachments. Each answers REDDO2D_READ or
// a refusal
unsigned int psd_bone_put(const PsdImport *import, unsigned int bone, VerbaLinea *out);
unsigned int psd_slot_statement_put(const PsdImport *import, unsigned int at, const char *chain, VerbaLinea *out);
unsigned int psd_attachment_put(const PsdImport *import, unsigned int at, VerbaLinea *out);
unsigned int psd_skin_put(const PsdImport *import, const char *skin, VerbaLinea *out);
// the statement of the PSD file of the import onto `out`
void psd_source_put(const PsdImport *import, VerbaLinea *out);
// The lines that change in the text of the call onto `out`, with their two ends in its places (psd_import_merge.c)
unsigned int psd_merge_put(const PsdImport *import, VerbaLinea *out);

#endif
