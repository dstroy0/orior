// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// texture_page.h: the pixels of a page of the texture packer. An image goes on its page upright or turned, and its
// edges go on into its padding. The end of a page makes its colors straight, bleeds them, and draws the lines of Debug
// (texture_page.c)
#ifndef REDDO2D_TEXTURE_PAGE_H
#define REDDO2D_TEXTURE_PAGE_H
#include "embed_types.h"
#include "texture_pack.h"

// The box of `image` that stays, copied from `canvas`, which holds the whole image, onto `page` at its place. A `mask`
// that is not EMBED_NULL gives the pixels of the box that go (pack_ground.h). With Duplicate padding, each edge of an
// image with no mask goes on into half of its padding. An edge with whitespace stripped does not
void texture_image_put(const Reddo2dPackSettings *settings, const Reddo2dTextureImage *image, const Raster *canvas,
                       const embed_u64 *mask, const Raster *page);
// The page `page` ended by the settings, with the place of each image of its table for the lines of Debug. The answer
// is REDDO2D_READ, or REDDO2D_NO_CELL where the pool has no cell for the bleed
unsigned int texture_page_ended(const Reddo2dTexturePackCfg *args, unsigned int page, const Raster *raster);

#endif
