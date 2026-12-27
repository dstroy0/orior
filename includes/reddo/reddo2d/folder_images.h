// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// folder_images.h: a folder of images as the texture packer of Spine takes it. The PNG files and the JPEG files of the
// folder and of its folders become the images of an atlas (atlas_pack.h). Each folder is a group with pages of its own.
//
// A folder can have a `pack.json`. It gives the settings that differ from those of the folder above it. With Combine
// subdirectories, the images of the folders below go into the group of the folder. A folder with a `pack.json` of its
// own stays a group. `ignore` leaves out the images of a folder.
//
// The name of an image is its path in the folder with no end, and Flatten paths leaves out its folders. With Indexes,
// the number after the last `_` of the name is the index of the image. A name that ends in `.9` is a ninepatch. The
// lines at its left and its top are its split, and those at its right and its foot are its pad (folder_images.c)
#ifndef REDDO2D_FOLDER_IMAGES_H
#define REDDO2D_FOLDER_IMAGES_H
#include "atlas_pack.h"

typedef struct Reddo2dFolderImagesCfg Reddo2dFolderImagesCfg;
// a folder of the read, with its settings (folder_images.c)
typedef struct FolderRecord FolderRecord;

// The images of a folder. It holds the images and the groups for a pack, in the order of their folders and their names.
// It holds the path of the file of each image in the folder, and the path of the folder. Last come the records of the
// folders with their settings, and the cell of all of it
typedef struct
{
    Reddo2dAtlasImage *images;
    unsigned int count;
    Reddo2dAtlasGroup *groups;
    unsigned int groups_count;
    char (*files)[REDDO2D_CHAIN_BYTES];
    const char *folder;
    FolderRecord *folders;
    void *cell;
    const CellOwner *owner;
} Reddo2dFolderImages;

// The images of the folder `folder` into `images`, by the settings `settings_read` and each `pack.json`. The tables
// have room for `spare` more images and one more group after them. With `chained` at 1, a dot of a name is a `/`, as
// the art of a skeleton takes it (png_art.h).
//
// The path `folder` stays with the caller while `images` is in use. The cells come from `owner` on the temporary tier.
// The answer is REDDO2D_READ, or one of these refusals, with the path of the file or the folder in `refused_out`, of
// REDDO2D_ART_PATH bytes:
// - REDDO2D_NAME_UNKNOWN for a folder that does not list, or a file that does not open.
// - REDDO2D_TEXT_LONG for a path past REDDO2D_CHAIN_BYTES in the folder.
// - a refusal of a `pack.json` (export_settings.h), with its line in `line_out`.
// - a refusal of the size of an image (image_file.h), and REDDO2D_UNREAD for a ninepatch with a wrong line.
// - REDDO2D_TABLE_FULL for a file or a folder that comes while the call reads, and REDDO2D_NO_CELL.
// A refusal gives back each cell
unsigned int reddo2d_folder_images_read(const Reddo2dFolderImagesCfg *args);
// The image `at` of the Reddo2dFolderImages `context` drawn as a pack asks for it: Reddo2dAtlasDraw
unsigned int reddo2d_folder_images_drawn(void *context, unsigned int at, float scale, unsigned int way, Raster *raster);
// the cell of `images` given back
void reddo2d_folder_images_ended(const Reddo2dFolderImagesCfg *args);
// The number after the last `_` of the `length` bytes at `name` into `index`. The answer is the bytes before that `_`,
// or `length` where the name has no number there
embed_word reddo2d_folder_image_index(const char *name, embed_word length, embed_i32 *index);

struct Reddo2dFolderImagesCfg
{
    const char *folder;
    const Reddo2dPackSettings *settings_read;
    unsigned int spare;
    int chained;
    Reddo2dFolderImages *images;
    char *refused_out;
    unsigned int *line_out;
    const CellOwner *owner;
};

typedef struct
{
    unsigned int (*read)(const Reddo2dFolderImagesCfg *args);
    Reddo2dAtlasDraw drawn;
    void (*ended)(const Reddo2dFolderImagesCfg *args);
} Reddo2dFolderImagesNs;
EMBED_TABLE_LAYOUT(Reddo2dFolderImagesNs, read, drawn, ended);
EMBED_TABLE_STORAGE Reddo2dFolderImagesNs reddo2d_folder_images EMBED_UNUSED = {
    .read = reddo2d_folder_images_read,
    .drawn = reddo2d_folder_images_drawn,
    .ended = reddo2d_folder_images_ended,
};

#endif
