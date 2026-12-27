// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// psd_import.h: the import of a PSD file as a skeleton, as Import PSD of Spine makes one. Each layer goes into a PNG
// file, and the skeleton has a region for it at the place of the layer. The tags of the names give the rest
// (psd_layers.h).
//
// The origin of the skeleton is the middle of the layer with `origin`. Else it is the first guide of each direction, or
// the middle of the image where the file has no guide.
//
// The part of a layer outside of the image stays out. An image takes the opacity and the mask of its layer, and those
// of the groups round it. A layer that the layer under it clips goes into the image of that layer. A layer with
// `overlay` goes into each image under it.
//
// Two smart objects of one source with the same pixels share the image of the lower one, as in Spine. An image that
// the skeleton of the import uses already keeps its own file (psd_import.c,
// psd_import_image.c)
#ifndef REDDO2D_PSD_IMPORT_H
#define REDDO2D_PSD_IMPORT_H
#include "../../platform/platform.h"
#include "embed_dispatch_layout.h"
#include "import_record.h"
#include "locus_carcerum/locus_carcerum.h"
#include "skeleton.h"

typedef struct Reddo2dPsdImportCfg Reddo2dPsdImportCfg;

// The settings of Import PSD: the scale of each image, and its padding in pixels. `trim` is 1 to trim its whitespace,
// and `hidden` is 1 to leave out what does not show.
//
// `clears` is 1 to delete the images of the last import that this one does not write. `into` asks for the import into
// an open skeleton, and the caller then gives that skeleton. `replace` is 1 where the new attachments take the place of
// those that the skeleton has
typedef struct
{
    float scale;
    unsigned int pad;
    unsigned int trim;
    unsigned int hidden;
    unsigned int clears;
    unsigned int into;
    unsigned int replace;
} Reddo2dPsdSettings;

// the settings of an import that a person did not change into `settings`
void reddo2d_psd_import_begun(const Reddo2dPsdImportCfg *args);
// The settings of the PSD file `file_read` of a skeleton into `settings`, for an import into that skeleton
void reddo2d_psd_import_kept(const Reddo2dPsdImportCfg *args);
// The `size` bytes of a PSD file at `bytes` imported with `settings_read`. The text of the skeleton `name` goes onto
// `text_out`. Each image goes through `record` into the folder `images`, a path from the folder of the record with a
// slash at its end. A second import thus writes over its own images, and an image of a person stays.
//
// The counts of the images that it wrote and of those that stay go into `written_out` and `kept_out`. The answer is
// REDDO2D_READ, or a refusal with its layer in `layer_out`, REDDO2D_CHAIN_BYTES bytes, empty where it names none. It is
// one of reddo2d_psd_layers_read, or one of these, and it cuts `text_out` back:
// - REDDO2D_MARKUP for a file that is no PSD, or whose bytes do not fit the format.
// - REDDO2D_UNREAD for a file with another depth than 8 bits, or with other colors than RGB and gray. The PSD_READ_* of
//   the file (psd_read.h) goes into `read_out`.
// - REDDO2D_NAME_UNKNOWN for a linked mesh with no mesh of its name.
// - REDDO2D_RANGE for an image with more pixels than a PNG file of the art takes.
// - REDDO2D_UNWRITTEN, REDDO2D_NO_CELL, and the refusals of the record.
//
// With `skeleton_read`, the import goes into that skeleton, whose text is the `length` bytes at `text`. It gets each
// bone, `slot`, skin and attachment that it does not have, by their names. What it has stays, and with `replace` the
// new attachments take the place of its own. A mesh that a linked mesh or a deform key needs stays.
//
// `text_out` then has the lines that take the place of those between the two lines of `places_out` from 1, each 0 for
// the end of the text. It is empty where nothing changes (psd_import_merge.c).
//
// Where `source` is not EMBED_NULL, the skeleton gets the statement `psd` for it. It is the path of the file from the
// folder of the skeleton, and the statement has the settings of the import
unsigned int reddo2d_psd_import_made(const Reddo2dPsdImportCfg *args);

struct Reddo2dPsdImportCfg
{
    const unsigned char *bytes;
    unsigned long long size;
    const char *name;
    const char *images;
    Reddo2dPsdSettings *settings;
    const Reddo2dPsdSettings *settings_read;
    PlatformText *text_out;
    Reddo2dImportRecord *record;
    const CellOwner *owner;
    unsigned int *read_out;
    char *layer_out;
    unsigned int *written_out;
    unsigned int *kept_out;
    const Reddo2dSkeleton *skeleton_read;
    const char *text;
    unsigned long long length;
    unsigned int *places_out;
    const char *source;
    const Reddo2dPsd *file_read;
};

typedef struct
{
    void (*begun)(const Reddo2dPsdImportCfg *args);
    unsigned int (*made)(const Reddo2dPsdImportCfg *args);
    void (*kept)(const Reddo2dPsdImportCfg *args);
} Reddo2dPsdImportNs;
EMBED_TABLE_LAYOUT(Reddo2dPsdImportNs, begun, made, kept);
EMBED_TABLE_STORAGE Reddo2dPsdImportNs reddo2d_psd_import EMBED_UNUSED = {
    .begun = reddo2d_psd_import_begun,
    .made = reddo2d_psd_import_made,
    .kept = reddo2d_psd_import_kept,
};

#endif
