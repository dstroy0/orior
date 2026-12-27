// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// texture_mask.h: the pixels of an image that its meshes show, as a mask of bits (pack_ground.h). A mask has each pixel
// that a sample inside a triangle reads with a linear filter (texture_mask.c)
#ifndef REDDO2D_TEXTURE_MASK_H
#define REDDO2D_TEXTURE_MASK_H
#include "pack_ground.h"
#include "texture_pack.h"

// the words of a mask of `width` by `height` pixels
EMBED_INLINE embed_word texture_mask_words(unsigned int width, unsigned int height)
{
    // a side is REDDO2D_PNG_SIDE at most, and the product fits a size
    return (embed_word)PACK_GROUND_WORDS(width) * height;
}

// The place in the table `triangles`, sorted by the image, of the first triangle of the image `image` or of an image
// after it
unsigned int texture_mask_first(const Reddo2dTextureTriangle *triangles, unsigned int count, unsigned int image);
// The mask of the box of `image` that stays drawn into `bits`, from the `count` triangles at `triangles`. The room is
// PACK_GROUND_WORDS of the width of the box for each of its rows
void texture_mask_drawn(const Reddo2dTextureImage *image, const Reddo2dTextureTriangle *triangles, unsigned int count,
                        embed_u64 *bits);
// The mask `mask` turned as a turned image goes on its page, into `bits` with rows of `mask->height` pixels
void texture_mask_turned(const PackMask *mask, embed_u64 *bits);

#endif
