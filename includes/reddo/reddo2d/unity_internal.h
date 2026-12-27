// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// unity_internal.h: the parts of the import of Unity that its sources share. A texture of a project is one page of an
// atlas. Each sprite that Unity cuts from it is a region of that page (unity_texture.c). The sources of the import
// alone include this
#ifndef REDDO2D_UNITY_INTERNAL_H
#define REDDO2D_UNITY_INTERNAL_H
#include "atlas.h"
#include "unity_project.h"
#include "unity_yaml.h"

// the file ID of the sprite of a texture that is one sprite whole
#define UNITY_SPRITE_WHOLE 21300000

// A sprite of a project: the guid of its texture, and its file ID there. The file ID is 0 where the `.meta` has none.
// Then the place of its region in the atlas as the read of its texture puts it, which a sort of the regions changes.
// Then its pixels to a unit
typedef struct
{
    unsigned char guid[UNITY_GUID_BYTES];
    embed_i64 file_id;
    unsigned int region;
    float pixels;
} UnitySprite;

// The read of a texture:
// - `meta` is the `.meta` of the texture, and `path` is its path from the top of its project.
// - `page` is the name of its page in the atlas, and `width` and `height` are the size of its image.
// - The page and the regions go last in `atlas`. The sprites go last in `sprites`, which holds `sprites_room` of them,
//   and `sprites_count` is their count.
// - Each sprite that stays out goes to `noted` with `context`, its reason, `path`, and the name of its region. `noted`
//   can be EMBED_NULL.
// - A side that repeats as a mirror has no repeat on the page. It goes to `noted` as REDDO2D_UNKNOWN with `path` alone.
typedef struct
{
    const UnityYaml *meta;
    const char *path;
    const char *page;
    unsigned int width;
    unsigned int height;
    Reddo2dAtlas *atlas;
    UnitySprite *sprites;
    unsigned int sprites_room;
    unsigned int *sprites_count;
    UnityProjectNoted noted;
    void *context;
} UnityTextureCfg;

// The count of the sprites of the texture whose `.meta` is `meta`: its cuts, one for a whole texture, or 0 for a
// texture that is no sprite
unsigned int unity_texture_counted(const UnityYaml *meta);
// The page of a texture and the region of each of its sprites put into an atlas. A region has the name
// `<path from Assets with no ending>`, and a cut has `/<name of the sprite>` after it. A name past its bound keeps its
// first bytes and the digits of its digest.
//
// A rect with a part of a pixel is a region of each pixel that it touches. Its pivot keeps its exact place, and the
// line of each side of its border goes to the nearest pixel. The answer is REDDO2D_READ, or one of these:
// - REDDO2D_MARKUP for a `.meta` that is not of a texture, or that has no guid.
// - REDDO2D_RANGE for an image with a side of 0, and for a filter that Unity does not have. It is also for pixels to a
//   unit of 0 or less, or past a float.
// - REDDO2D_TEXT_LONG for a page past REDDO2D_CHAIN_BYTES, and REDDO2D_TABLE_FULL where a table has no room.
//
// A sprite stays out alone for these reasons:
// - REDDO2D_RANGE for a rect outside its image, for an alignment that Unity does not have, and for a pivot or a border
//   past 16.16.
// - REDDO2D_NUMBER for a rect or a border with a side that is no number, and REDDO2D_NAME_UNKNOWN for one with no rect.
// - REDDO2D_TEXT_LONG, REDDO2D_MARKUP and REDDO2D_NOT_TEXT for a name that does not read.
unsigned int unity_texture_read(const UnityTextureCfg *args);
// The guid of the secondary texture `name` of the texture whose `.meta` is `meta` into `guid`: 1, or 0 where it has
// none. A normal map has the name `_NormalMap`, and a mask has the name `_MaskTex`
int unity_texture_secondary(const UnityYaml *meta, const char *name, unsigned char *guid);
// The size of the PNG file at the whole path `path` from its first bytes, into `width` and `height`. The answer is
// REDDO2D_READ, REDDO2D_UNREAD for a file that does not open, or REDDO2D_MARKUP for a file that is no PNG
unsigned int unity_image_measured(const char *path, unsigned int *width, unsigned int *height);

#endif
