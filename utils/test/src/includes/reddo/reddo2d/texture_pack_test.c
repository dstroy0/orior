// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// texture_pack_test.c: the check of the texture packer. The whitespace of an image goes, up to the alpha of the
// threshold, and a box that a mesh keeps stays. Two images with the same pixels have one place with Alias.
//
// A turned image has its right edge up. Duplicate padding puts an edge on into the padding, where no whitespace went.
// With no Premultiply alpha, the colors of a page are straight, and Bleed colors the clear pixels round an image
#include "../../../../../../includes/graphics/raster/raster_straight.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/texture_pack.h"
#include "../../../ui/cli/cli_check.h"

#define CHECK_IMAGES 4u
#define CHECK_PIXELS (64u * 64u)

static Reddo2dTextureImage s_images[CHECK_IMAGES];
static Color s_page[CHECK_PIXELS];
static Raster s_raster;
static unsigned int s_pages;
static unsigned int s_refused;

// the settings of the packer of Spine that the check starts from
static Reddo2dPackSettings settings_of(void)
{
    return (Reddo2dPackSettings){.strip_x = 1u,
                                 .strip_y = 1u,
                                 .alias = 1u,
                                 .alpha_threshold = 3.0,
                                 .least = {16.0, 16.0},
                                 .most = {64.0, 64.0},
                                 .premultiply = 1u,
                                 .bleed_steps = 2.0,
                                 .padding = {2.0, 2.0},
                                 .edge_padding = 1u};
}

// The image 0 and the image 1 are one box of 3 by 2 at 1, 2 with each pixel in its own color. The image 2 has a pixel
// under the threshold beside a half clear pixel. The image 3 is clear
static unsigned int check_drawn(void *context, unsigned int at, Raster *raster)
{
    (void)context;
    if (at < 2u)
    {
        for (unsigned int y = 0u; y < 2u; y += 1u)
        {
            for (unsigned int x = 0u; x < 3u; x += 1u)
            {
                raster->pixels[((2u + y) * raster->width) + 1u + x] = 0xff000010u + (y << 8u) + x;
            }
        }
    }
    if (at == 2u)
    {
        raster->pixels[0] = 0x02020202u;
        raster->pixels[1] = 0x80400000u;
    }
    return REDDO2D_READ;
}

static unsigned int check_page_put(void *context, unsigned int page, const Raster *raster)
{
    (void)context;
    if ((page != 0u) || (((embed_word)raster->width * raster->height) > CHECK_PIXELS))
    {
        return REDDO2D_TOO_LARGE;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_page, .src = raster->pixels,
               .bytes = (embed_word)raster->width * raster->height * EMBED_SIZEOF(Color));
    s_raster = (Raster){.width = raster->width, .height = raster->height, .pixels = s_page};
    return REDDO2D_READ;
}

// the images begun, each 8 by 6 with its covered pixels, and the first `count` of them packed
static void images_begun(void)
{
    for (unsigned int at = 0u; at < CHECK_IMAGES; at += 1u)
    {
        s_images[at] = (Reddo2dTextureImage){.width = 8u, .height = 6u, .covered = 1u};
    }
}
static unsigned int packed(const Reddo2dPackSettings *settings, unsigned int count)
{
    return EMBED_CALL(reddo2d_texture_pack.packed, Reddo2dTexturePackCfg, .settings_read = settings, .images = s_images,
                      .count = count, .draw = check_drawn, .page_put = check_page_put, .pages_out = &s_pages,
                      .refused_out = &s_refused, .owner = g_view_owner);
}

// the pixel `x`, `y` from the place of the image `at` on the page
static Color page_at(unsigned int at, int x, int y)
{
    // the check asks for places inside the page alone
    const unsigned int across = (unsigned int)((int)s_images[at].x + x);
    const unsigned int down = (unsigned int)((int)s_images[at].y + y);
    return s_page[((embed_word)down * s_raster.width) + across];
}

static void stripped_checked(void)
{
    Reddo2dPackSettings settings = settings_of();
    images_begun();
    const Reddo2dTextureImage *const one = &s_images[0];
    cli_check((packed(&settings, 4u) == REDDO2D_READ) && (s_pages == 1u) && (one->left == 1u) && (one->top == 2u) &&
                  (one->trim_width == 3u) && (one->trim_height == 2u) && (page_at(0u, 0, 0) == 0xff000010u) &&
                  (page_at(0u, 2, 1) == 0xff000112u),
              "the whitespace round an image goes, and its pixels are on the page");
    cli_check((s_images[1].same == 0u) && (s_images[1].x == one->x) && (s_images[1].y == one->y),
              "two images with the same pixels have one place");
    cli_check((s_images[2].left == 1u) && (s_images[2].trim_width == 1u) && (s_images[3].trim_width == 1u) &&
                  (s_images[3].page == 0u),
              "a pixel under the threshold is whitespace, and a clear image keeps one pixel");
    settings.alias = 0u;
    settings.ignore_blank = 1u;
    settings.strip_x = 0u;
    images_begun();
    cli_check((packed(&settings, 4u) == REDDO2D_READ) && (s_images[1].same == 1u) &&
                  ((s_images[1].x != one->x) || (s_images[1].y != one->y)) && (one->left == 0u) &&
                  (one->trim_width == 8u) && (one->trim_height == 2u),
              "with no Alias each image has its place, and the whitespace goes along the chosen axis alone");
    cli_check(s_images[3].page == REDDO2D_NONE, "Ignore blank images leaves a clear image out");
}

static void kept_checked(void)
{
    const Reddo2dPackSettings settings = settings_of();
    images_begun();
    const unsigned int kept[4] = {2u, 0u, 7u, 3u};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_images[0].kept, .src = kept, .bytes = EMBED_SIZEOF(kept));
    s_images[1] = s_images[0];
    s_images[1].covered = 0u;
    cli_check((packed(&settings, 2u) == REDDO2D_READ) && (s_images[0].left == 1u) && (s_images[0].top == 0u) &&
                  (s_images[0].trim_width == 6u) && (s_images[0].trim_height == 4u),
              "a region and a mesh of one image keep the covered pixels and the box of the mesh");
    cli_check((s_images[1].left == 2u) && (s_images[1].top == 0u) && (s_images[1].trim_width == 5u) &&
                  (s_images[1].trim_height == 3u),
              "a mesh alone keeps its box");
}

static void turned_checked(void)
{
    Reddo2dPackSettings settings = settings_of();
    settings.rotation = 1u;
    settings.edge_padding = 0u;
    settings.least[0] = 1.0;
    settings.least[1] = 1.0;
    settings.most[0] = 2.0;
    images_begun();
    // the last column of the image is up: the pixels 2, 0 and then 2, 1
    cli_check((packed(&settings, 1u) == REDDO2D_READ) && (s_images[0].turned == 1u) && (s_raster.width == 2u) &&
                  (s_raster.height == 3u) && (s_page[0] == 0xff000012u) && (s_page[1] == 0xff000112u) &&
                  (s_page[4] == 0xff000010u) && (s_page[5] == 0xff000110u),
              "a turned image has its right edge up");
}

static void padding_checked(void)
{
    Reddo2dPackSettings settings = settings_of();
    settings.duplicate_padding = 1u;
    settings.padding[0] = 4.0;
    settings.padding[1] = 4.0;
    images_begun();
    cli_check((packed(&settings, 1u) == REDDO2D_READ) && (page_at(0u, -1, 0) == 0u) && (page_at(0u, 0, -1) == 0u),
              "an edge with whitespace stripped does not go on into the padding");
    s_images[0] = (Reddo2dTextureImage){.width = 4u, .height = 4u, .covered = 1u};
    cli_check((packed(&settings, 1u) == REDDO2D_READ) && (page_at(0u, 3, 0) == 0xff000012u) &&
                  (page_at(0u, 4, 1) == 0xff000112u) && (page_at(0u, 5, 0) == 0u) &&
                  (page_at(0u, 0, 2) == 0xff000110u) && (page_at(0u, 4, 3) == 0xff000112u) &&
                  (page_at(0u, -1, 0) == 0u),
              "a whole edge goes on into half of the padding, with its corner");
}

static void straight_checked(void)
{
    Reddo2dPackSettings settings = settings_of();
    images_begun();
    cli_check((packed(&settings, 3u) == REDDO2D_READ) && (page_at(2u, 0, 0) == 0x80400000u),
              "with Premultiply alpha, a color carries its alpha");
    settings.premultiply = 0u;
    cli_check((packed(&settings, 3u) == REDDO2D_READ) && (page_at(2u, 0, 0) == raster_straight(0x80400000u)) &&
                  (page_at(2u, 0, -1) == 0u),
              "with no Premultiply alpha, a color is straight, and a clear pixel is 0");
    settings.bleed = 1u;
    cli_check((packed(&settings, 1u) == REDDO2D_READ) && (page_at(0u, -1, 0) == 0x00000090u / 9u) &&
                  (page_at(0u, -2, -1) == 0x00000010u) && (page_at(0u, 5, 0) == 0u),
              "Bleed gives the clear pixels the colors round them, as far as its iterations go");
    settings.bleed = 0u;
    settings.debug = 1u;
    cli_check((packed(&settings, 1u) == REDDO2D_READ) && (page_at(0u, 0, 0) == 0xffff00ffu) &&
                  (page_at(0u, 2, 1) == 0xffff00ffu),
              "Debug draws the outline of an image");
}

static void refused_checked(void)
{
    const Reddo2dPackSettings settings = settings_of();
    images_begun();
    s_images[2].width = 0u;
    cli_check((packed(&settings, 3u) == REDDO2D_RANGE) && (s_refused == 2u), "an image with no width is a refusal");
    images_begun();
    s_images[1].kept[2] = 100u;
    s_images[1].kept[3] = 1u;
    s_images[1].width = 100u;
    cli_check((packed(&settings, 3u) == REDDO2D_TOO_LARGE) && (s_refused == 1u),
              "an image past the most size of a page is a refusal at its place");
    cli_check((packed(&settings, 0u) == REDDO2D_READ) && (s_pages == 0u), "no image gives no page");
}

int program_main(int argument_count, char **argument_values)
{
    (void)argument_count;
    (void)argument_values;
    (void)pool_made(POOL_BYTES);
    const embed_word before = mmgr_owner_in_use(g_view_owner);
    stripped_checked();
    kept_checked();
    turned_checked();
    padding_checked();
    straight_checked();
    refused_checked();
    cli_check(mmgr_owner_in_use(g_view_owner) == before, "each cell of a pack goes back, after a refusal too");
    return cli_on_check();
}
