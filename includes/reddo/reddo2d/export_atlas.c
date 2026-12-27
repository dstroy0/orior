// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// export_atlas.c: the images of the atlas of an export, by the source that the settings give. Attachments packs the
// images that the attachments show, in one group. Image folders packs each image file of the folder of the art, by the
// settings of each `pack.json` (folder_images.h). Inline shapes have no file, and thus they make one more group.
//
// A group of the art and inline shapes paint at the scale. A PNG goes to its scaled size by the way that the settings
// give (atlas_pack.h)
#include "../../graphics/raster/raster_resampled.h"
#include "../../platform/platform_pool.h"
#include "atlas.h"
#include "bake_internal.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "export_internal.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"

// An atlas of the export: its call and its name. Then come the images of the attachments, and the images of the folder
// of the art, none for Attachments
typedef struct
{
    const Reddo2dExportCfg *args;
    const char *name;
    const ExportImages *found;
    Reddo2dFolderImages folder;
} ExportAtlas;

// the image `image` of the art drawn over `raster`, which has its size at `scale`
static unsigned int export_scaled_drawn(const Reddo2dExportCfg *args, const ExportImage *image, float scale,
                                        unsigned int way, Raster *raster)
{
    if ((image->kind != BAKE_PART) || ((raster->width == image->width) && (raster->height == image->height)))
    {
        return export_image_drawn(args, image, scale, raster);
    }
    // a PNG of the art is in the pool, and thus its bytes fit a size
    const embed_word bytes = (embed_word)image->width * image->height * EMBED_SIZEOF(Color);
    Raster whole = {.width = image->width,
                    .height = image->height,
                    .pixels = g_platform_guard->temporary_buf_alloc(bytes, args->owner)};
    if (whole.pixels == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = whole.pixels, .val = 0u, .bytes = bytes);
    unsigned int answer = export_image_drawn(args, image, 1.0f, &whole);
    if ((answer == REDDO2D_READ) &&
        (EMBED_CALL(raster_resample.put, RasterResampledCfg, .target = raster, .source = &whole, .way = way) == 0u))
    {
        answer = REDDO2D_RANGE;
    }
    g_platform_guard->buf_release(whole.pixels, args->owner);
    return answer;
}

// The image of an attachment that has the place `at` in the pack. With the images of a folder, the inline shapes come
// after them
static const ExportImage *export_atlas_image(const ExportAtlas *atlas, unsigned int at)
{
    if (atlas->folder.cell == EMBED_NULL)
    {
        return &atlas->found->images[at];
    }
    unsigned int place = atlas->folder.count;
    unsigned int found = 0u;
    for (unsigned int one = 0u; one < atlas->found->count; one += 1u)
    {
        const int shapes = atlas->found->images[one].kind == BAKE_SHAPES;
        found = (shapes && (place == at)) ? one : found;
        place += shapes ? 1u : 0u;
    }
    return &atlas->found->images[found];
}

// the image `at` of the atlas in `context` drawn at `scale` over `raster`
static unsigned int export_atlas_drawn(void *context, unsigned int at, float scale, unsigned int way, Raster *raster)
{
    ExportAtlas *const atlas = (ExportAtlas *)context;
    if (at < atlas->folder.count)
    {
        return reddo2d_folder_images.drawn(&atlas->folder, at, scale, way, raster);
    }
    return export_scaled_drawn(atlas->args, export_atlas_image(atlas, at), scale, way, raster);
}

// the image `image` of an attachment as an image of an atlas
static Reddo2dAtlasImage export_atlas_of(const ExportImage *image)
{
    Reddo2dAtlasImage made = {.index = REDDO2D_ATLAS_NO_INDEX,
                              .width = image->width,
                              .height = image->height,
                              .covered = image->covered,
                              .meshed = image->meshed,
                              .whole = image->covered};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = made.name, .src = image->name, .bytes = REDDO2D_CHAIN_BYTES);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = made.uvs, .src = image->uvs, .bytes = EMBED_SIZEOF(made.uvs));
    return made;
}

// 1 where the name `one` of the image of an attachment is the name of `other`, with its index
static int export_names_meet(const char *one, const Reddo2dAtlasImage *other)
{
    const embed_word length = export_name_length(one, other);
    return (length != 0u) &&
           (EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = other->name, .cap = REDDO2D_CHAIN_BYTES) == length) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = one, .other = other->name, .bytes = length) == 0);
}

// What the attachments keep of `image` put on it from the image of `found` with its name. With no such image, `image`
// stays as it is
static void export_boxes_put(const ExportImages *found, Reddo2dAtlasImage *image)
{
    for (unsigned int at = 0u; at < found->count; at += 1u)
    {
        const ExportImage *const own = &found->images[at];
        if (export_names_meet(own->name, image))
        {
            image->covered = own->covered;
            image->whole = own->covered;
            image->meshed = own->meshed;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = image->uvs, .src = own->uvs, .bytes = EMBED_SIZEOF(image->uvs));
            return;
        }
    }
}

// the settings of the packer of `args`, and those that Spine starts from into `defaults` where it gives none
static const Reddo2dPackSettings *export_packer(const Reddo2dExportCfg *args, Reddo2dExportSettings *defaults)
{
    if (args->packer_read != EMBED_NULL)
    {
        return args->packer_read;
    }
    EMBED_CALL(reddo2d_export_settings.begun, Reddo2dExportSettingsCfg, .settings = defaults);
    return &defaults->packer;
}

static unsigned int export_atlas_ran(ExportAtlas *atlas, const Reddo2dAtlasPackCfg *pack);

// The pack `pack` ran, with the triangles of the meshes where a group packs by Polygons
static unsigned int export_atlas_packed(ExportAtlas *atlas, const Reddo2dAtlasPackCfg *pack)
{
    if (!export_groups_masked(pack->groups_read, pack->groups))
    {
        return export_atlas_ran(atlas, pack);
    }
    ExportTriangles triangles;
    export_triangles_begun(atlas->args, &triangles);
    unsigned int answer =
        export_triangles_put(atlas->args, pack->images_read, pack->count, export_names_meet, &triangles);
    answer = (answer == REDDO2D_READ) ? export_triangles_sorted(atlas->args, &triangles) : answer;
    Reddo2dAtlasPackCfg each = *pack;
    each.triangles_read = triangles.table;
    each.triangles = triangles.count;
    answer = (answer == REDDO2D_READ) ? export_atlas_ran(atlas, &each) : answer;
    export_triangles_ended(atlas->args, &triangles);
    return answer;
}

// The pack `pack` ran with the name, the folder and the draw of the call of `atlas`. A refusal of the image of an
// attachment has the line of that attachment
static unsigned int export_atlas_ran(ExportAtlas *atlas, const Reddo2dAtlasPackCfg *pack)
{
    const Reddo2dExportCfg *const args = atlas->args;
    unsigned int refused = REDDO2D_NONE;
    Reddo2dAtlasPackCfg each = *pack;
    each.out = args->out;
    each.name = atlas->name;
    each.draw = export_atlas_drawn;
    each.context = atlas;
    each.refused_out = &refused;
    each.owner = args->owner;
    const unsigned int answer = reddo2d_atlas_pack.packed(&each);
    if ((refused != REDDO2D_NONE) && (refused >= atlas->folder.count))
    {
        *args->line_out = args->sheet->skeleton.attachments[export_atlas_image(atlas, refused)->attachment].line;
    }
    return answer;
}

// The images of the attachments packed in one group. The answer is REDDO2D_READ or a refusal
static unsigned int export_attachments_packed(ExportAtlas *atlas, const Reddo2dPackSettings *settings)
{
    const unsigned int count = atlas->found->count;
    Reddo2dAtlasImage *const images =
        g_platform_guard->temporary_buf_alloc((embed_word)count * EMBED_SIZEOF(Reddo2dAtlasImage), atlas->args->owner);
    if (images == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        images[at] = export_atlas_of(&atlas->found->images[at]);
    }
    const Reddo2dAtlasGroup group = {.settings_read = settings, .count = count};
    const Reddo2dAtlasPackCfg pack = {
        .settings_read = settings, .images_read = images, .count = count, .groups_read = &group, .groups = 1u};
    const unsigned int answer = export_atlas_packed(atlas, &pack);
    g_platform_guard->buf_release(images, atlas->args->owner);
    return answer;
}

// The inline shapes of the attachments put after the images of the folder, in one more group with the settings
// `settings`. `pack` then has the counts of the images and of the groups
static void export_shapes_put(ExportAtlas *atlas, const Reddo2dPackSettings *settings, Reddo2dAtlasPackCfg *pack)
{
    Reddo2dFolderImages *const images = &atlas->folder;
    unsigned int count = images->count;
    for (unsigned int at = 0u; at < atlas->found->count; at += 1u)
    {
        if (atlas->found->images[at].kind == BAKE_SHAPES)
        {
            images->images[count] = export_atlas_of(&atlas->found->images[at]);
            count += 1u;
        }
    }
    pack->groups = images->groups_count;
    if (count != images->count)
    {
        images->groups[pack->groups] =
            (Reddo2dAtlasGroup){.settings_read = settings, .first = images->count, .count = count - images->count};
        pack->groups += 1u;
    }
    pack->count = count;
}

// The image files of the folder of the art packed, each folder in a group, with the inline shapes in one more group.
// An image that an attachment shows keeps the boxes of its meshes. The answer is REDDO2D_READ or a refusal
static unsigned int export_folder_packed(ExportAtlas *atlas, const Reddo2dPackSettings *settings)
{
    const Reddo2dExportCfg *const args = atlas->args;
    Reddo2dFolderImages *const images = &atlas->folder;
    char folder[REDDO2D_ART_PATH];
    char refused[REDDO2D_ART_PATH];
    VerbaLinea line = mmgr_line_over(folder, EMBED_SIZEOF(folder));
    mmgr_line_put(&line, args->folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, args->sheet->skeleton.images);
    if (mmgr_line_finish(&line) == 0u)
    {
        return REDDO2D_TEXT_LONG;
    }
    unsigned int answer =
        EMBED_CALL(reddo2d_folder_images.read, Reddo2dFolderImagesCfg, .folder = folder, .settings_read = settings,
                   .spare = atlas->found->count, .chained = 1, .images = images,
                   .refused_out = (args->refused_out != EMBED_NULL) ? args->refused_out : refused,
                   .line_out = args->line_out, .owner = args->owner);
    if (answer != REDDO2D_READ)
    {
        // a line of a `pack.json` is no line of the skeleton
        *args->line_out = 0u;
        return answer;
    }
    for (unsigned int at = 0u; at < images->count; at += 1u)
    {
        export_boxes_put(atlas->found, &images->images[at]);
    }
    Reddo2dAtlasPackCfg pack = {
        .settings_read = settings, .images_read = images->images, .groups_read = images->groups};
    export_shapes_put(atlas, settings, &pack);
    answer = export_atlas_packed(atlas, &pack);
    EMBED_CALL(reddo2d_folder_images.ended, Reddo2dFolderImagesCfg, .images = images);
    return answer;
}

// The images of `found` for the skin `skin` into `own`, which has room for all of them. REDDO2D_NONE takes the images
// of the skin `default`, and no other skin takes one of those
static void export_skin_taken(const ExportImages *found, unsigned int skin, ExportImages *own)
{
    own->count = 0u;
    for (unsigned int at = 0u; at < found->count; at += 1u)
    {
        const ExportImage *const image = &found->images[at];
        const int plain = image->plain != 0u;
        const int takes =
            (skin == REDDO2D_NONE) ? plain : (!plain && (((image->skins >> (skin % 64u)) & 1ULL) != 0ULL));
        if (takes)
        {
            own->images[own->count] = *image;
            own->count += 1u;
        }
    }
}

// The name of the atlas of the skin `skin` into `name`, of REDDO2D_ART_PATH bytes, and that of the skeleton for
// REDDO2D_NONE. 1, or 0 where it does not fit
static int export_skin_named(const Reddo2dExportCfg *args, const char *base, unsigned int skin, char *name)
{
    VerbaLinea line = mmgr_line_over(name, REDDO2D_ART_PATH);
    mmgr_line_put(&line, base);
    if (skin != REDDO2D_NONE)
    {
        const char *const chain = args->sheet->skeleton.skins[skin].name;
        const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = chain, .cap = REDDO2D_CHAIN_BYTES);
        embed_word from = 0u;
        while (from < length)
        {
            // each step takes the name of a folder, or the name of the skin after them
            const embed_word part =
                EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = chain + from, .cap = length - from, .other = "/");
            mmgr_line_ch(&line, '-');
            (void)mmgr_line_put_n(&line, chain + from, part);
            from += part + 1u;
        }
    }
    return mmgr_line_finish(&line) != 0u;
}

// An atlas for the skin `default`, and then one for each other skin with an image of its own. The answer is
// REDDO2D_READ or a refusal
static unsigned int export_skins_packed(ExportAtlas *atlas, const Reddo2dPackSettings *settings)
{
    const Reddo2dExportCfg *const args = atlas->args;
    const ExportImages *const found = atlas->found;
    const char *const base = atlas->name;
    char name[REDDO2D_ART_PATH];
    ExportImages own = {.images = g_platform_guard->temporary_buf_alloc(
                            (embed_word)found->count * EMBED_SIZEOF(ExportImage), args->owner)};
    if (own.images == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    atlas->found = &own;
    atlas->name = name;
    unsigned int answer = REDDO2D_READ;
    // the first step takes the skin `default`
    for (unsigned int step = 0u; (answer == REDDO2D_READ) && (step <= args->sheet->skeleton.count.skins); step += 1u)
    {
        const unsigned int skin = (step == 0u) ? REDDO2D_NONE : (step - 1u);
        export_skin_taken(found, skin, &own);
        if (own.count != 0u)
        {
            answer = export_skin_named(args, base, skin, name) ? export_attachments_packed(atlas, settings)
                                                               : REDDO2D_TEXT_LONG;
        }
    }
    atlas->found = found;
    atlas->name = base;
    g_platform_guard->buf_release(own.images, args->owner);
    return answer;
}

unsigned int export_packed(const Reddo2dExportCfg *args, const ExportImages *found)
{
    if (found->count == 0u)
    {
        return REDDO2D_READ;
    }
    Reddo2dExportSettings defaults;
    const Reddo2dPackSettings *const settings = export_packer(args, &defaults);
    ExportAtlas atlas = {.args = args,
                         .name = (args->project != EMBED_NULL) ? args->project : args->sheet->skeleton.name,
                         .found = found};
    // an SVG file is no folder of images, and its groups are the images of the attachments
    const int folders = (args->pack_source == REDDO2D_PACK_FOLDERS) && (args->sheet->art.kind == REDDO2D_ART_PNG);
    if (folders)
    {
        return export_folder_packed(&atlas, settings);
    }
    return args->pack_skins ? export_skins_packed(&atlas, settings) : export_attachments_packed(&atlas, settings);
}
