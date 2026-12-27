// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// psd_layers.h: what the names of the groups and the layers of a PSD file ask of its import, as Import PSD of Spine
// reads them. A tag stands in brackets at any place of a name, such as `head [slot]` or `[skin:blue]`. Brackets with
// another word belong to the name.
//
// A name, and the value of `slot`, `skin`, `folder` and `path`, that begins with a slash takes nothing from the groups
// round it. A value of a group with an asterisk is a pattern for the names in the group.
//
// A double quote and a tab go out of each name, and a path loses each character that a disk does not take. The path of
// a layer in a group with a pattern of `path` starts from the name before the patterns of `name`.
//
// The read gives the images that the file asks for, in the order that they draw, and the bones round them. It reads no
// pixel (psd_layers.c)
#ifndef REDDO2D_PSD_LAYERS_H
#define REDDO2D_PSD_LAYERS_H
#include "../../formats/psd/psd_read.h"
#include "embed_dispatch_layout.h"
#include "reddo2d.h"

typedef struct Reddo2dPsdLayersCfg Reddo2dPsdLayersCfg;

// the tags of a name, by their places in the table of psd_layers.c
#define REDDO2D_PSD_BONE 0u
#define REDDO2D_PSD_SLOT 1u
#define REDDO2D_PSD_SKIN 2u
#define REDDO2D_PSD_SCALE 3u
#define REDDO2D_PSD_ROTATE 4u
#define REDDO2D_PSD_PAD 5u
#define REDDO2D_PSD_FOLDER 6u
#define REDDO2D_PSD_OVERLAY 7u
#define REDDO2D_PSD_TRIM 8u
#define REDDO2D_PSD_IGNORE 9u
#define REDDO2D_PSD_NO_BONES 10u
#define REDDO2D_PSD_NO_SLOTS 11u
#define REDDO2D_PSD_NO_NAME 12u
#define REDDO2D_PSD_NO_PATH 13u
#define REDDO2D_PSD_NO_BONE 14u
#define REDDO2D_PSD_NO_SLOT 15u
#define REDDO2D_PSD_MESH 16u
#define REDDO2D_PSD_PATH 17u
#define REDDO2D_PSD_ORIGIN 18u
#define REDDO2D_PSD_MERGE 19u
#define REDDO2D_PSD_BONES 20u
#define REDDO2D_PSD_SLOTS 21u
#define REDDO2D_PSD_NAME 22u
#define REDDO2D_PSD_TAGS 23u

// the trims of an image: that of the import, the box of its pixels, the canvas, and the box of its mask
#define REDDO2D_PSD_TRIM_IMPORT 0u
#define REDDO2D_PSD_TRIM_PIXELS 1u
#define REDDO2D_PSD_TRIM_CANVAS 2u
#define REDDO2D_PSD_TRIM_MASK 3u
// the attachments of an image: a region, a mesh, and a linked mesh of the mesh with the name `mesh`
#define REDDO2D_PSD_REGION 0u
#define REDDO2D_PSD_MESHED 1u
#define REDDO2D_PSD_LINKED 2u

// the least and the greatest scale of an image, and its greatest padding in pixels
#define REDDO2D_PSD_SCALE_LEAST 0.01f
#define REDDO2D_PSD_SCALE_MOST 64.0f
#define REDDO2D_PSD_PAD_MOST 4096.0f

// the bytes of a value in a name: its first one and their count
typedef struct
{
    unsigned int from;
    unsigned int length;
} Reddo2dPsdSpan;

// What the name of a record gives. `parent` is the record of the group round it. `base` is the record that clips it.
// `out` is 1 where the import leaves the record and all inside it out.
//
// `swallowed` is the group round it that draws it into one image, as a group with `merge` does. `bone` is its bone in
// the set. Each of these is REDDO2D_NONE where the record has none. Then come a bit for each of its tags, and their
// values. `ground` serves the read alone
typedef struct
{
    unsigned int parent;
    unsigned int base;
    unsigned int out;
    unsigned int swallowed;
    unsigned int bone;
    unsigned int ground;
    unsigned int tags;
    Reddo2dPsdSpan values[REDDO2D_PSD_TAGS];
} Reddo2dPsdRecord;

// A bone round some images. It has its name and the bone round it, which is REDDO2D_NONE for the root. `first` is the
// first image inside it from the top of the file down
typedef struct
{
    char name[REDDO2D_CHAIN_BYTES];
    unsigned int parent;
    unsigned int first;
} Reddo2dPsdBone;

// An image that the import writes. `record` is its layer, or its group with `merge`. The names are those of its `slot`,
// of its skin, empty for the default skin, and of its placeholder. `path` is the path of its image with no end.
//
// Then come its bone, its attachment with the name of the mesh of a linked one, and its blend, a PSD_* of psd.h. Last
// are its scale, its turn in degrees, its trim, and its padding. A padding below 0 is that of the import
typedef struct
{
    unsigned int record;
    char slot[REDDO2D_CHAIN_BYTES];
    char skin[REDDO2D_CHAIN_BYTES];
    char placeholder[REDDO2D_CHAIN_BYTES];
    char path[REDDO2D_CHAIN_BYTES];
    unsigned int bone;
    unsigned int attachment;
    char mesh[REDDO2D_CHAIN_BYTES];
    unsigned int blend;
    float scale;
    float rotate;
    unsigned int trim;
    int pad;
} Reddo2dPsdImage;

// What a file asks for. Its images stand in the order that they draw, and each bone stands after the bone round it.
// `origin` is the layer of the origin, REDDO2D_NONE where none has the tag
typedef struct
{
    Reddo2dPsdImage *images;
    unsigned int images_count;
    Reddo2dPsdBone *bones;
    unsigned int bones_count;
    unsigned int origin;
} Reddo2dPsdSet;

// The `count` records at `layers` read into `records` and `set`. `records` has room for them all. The images of `set`
// have room for `images_most`, and its bones for `bones_most`. With `hidden`, a record that does not show stays out.
// The answer is REDDO2D_READ, or one of these with the record in `record_out`:
// - REDDO2D_TEXT_LONG for a name past REDDO2D_CHAIN_BYTES.
// - REDDO2D_NAME_UNKNOWN for a record with no name but its tags, where no pattern gives one.
// - REDDO2D_NUMBER for a tag whose value is no number or one out of its range, and REDDO2D_UNKNOWN for a `trim` with
// another word.
// - REDDO2D_TWICE for two images with one path, or with one place in a skin.
// - REDDO2D_TABLE_FULL for more images or bones than the room.
unsigned int reddo2d_psd_layers_read(const Reddo2dPsdLayersCfg *args);
// 1 where the record `record` is the record `within` or stands inside of it
int reddo2d_psd_layers_inside(const Reddo2dPsdLayersCfg *args);
// The image of `set_read` that has the mesh with the name `mesh` of the image `record`, REDDO2D_NONE where none has it.
// The names go against each other from their last part to their first one, and the longest one that meets wins
unsigned int reddo2d_psd_layers_mesh(const Reddo2dPsdLayersCfg *args);

struct Reddo2dPsdLayersCfg
{
    const PsdReadLayer *layers;
    unsigned int count;
    unsigned int hidden;
    Reddo2dPsdRecord *records;
    const Reddo2dPsdRecord *records_read;
    Reddo2dPsdSet *set;
    const Reddo2dPsdSet *set_read;
    unsigned int images_most;
    unsigned int bones_most;
    unsigned int *record_out;
    unsigned int record;
    unsigned int within;
};

typedef struct
{
    unsigned int (*read)(const Reddo2dPsdLayersCfg *args);
    int (*inside)(const Reddo2dPsdLayersCfg *args);
    unsigned int (*mesh)(const Reddo2dPsdLayersCfg *args);
} Reddo2dPsdLayersNs;
EMBED_TABLE_LAYOUT(Reddo2dPsdLayersNs, read, inside, mesh);
EMBED_TABLE_STORAGE Reddo2dPsdLayersNs reddo2d_psd_layers EMBED_UNUSED = {
    .read = reddo2d_psd_layers_read,
    .inside = reddo2d_psd_layers_inside,
    .mesh = reddo2d_psd_layers_mesh,
};

#endif
