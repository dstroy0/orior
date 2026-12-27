// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_export_pack.c: the rows of the Pack Settings dialog, in the order of the texture packer of Spine. They are
// the regions, the padding, the pages, the hints for the program that loads the atlas, the output and the options. JPG
// quality shows for JPG pages alone, and Bleed shows with no Premultiply alpha
#include "skeleton_export_internal.h"

#include "../../../includes/reddo/reddo2d/pack_rects.h"
#include "../../../includes/reddo/reddo2d/png_write.h"

#define PACK_ROW_CHECK(label_, member_) {.label = (label_), .place = EXPORT_AT(packer.member_)}
#define PACK_ROW_NUMBER(label_, member_, least_, most_)                                                                \
    {.label = (label_),                                                                                                \
     .form = R2D_SKELETON_EXPORT_NUMBER,                                                                               \
     .place = EXPORT_AT(packer.member_),                                                                               \
     .least = (least_),                                                                                                \
     .most = (most_),                                                                                                  \
     .whole = 1u}
#define PACK_ROW_CHOICE(label_, member_, ...)                                                                          \
    {                                                                                                                  \
        .label = (label_), .form = R2D_SKELETON_EXPORT_CHOICE, .place = EXPORT_AT(packer.member_), .words = {          \
            __VA_ARGS__                                                                                                \
        }                                                                                                              \
    }
#define PACK_FILTERS                                                                                                   \
    "Nearest", "Linear", "MipMap", "MipMapNearestNearest", "MipMapLinearNearest", "MipMapNearestLinear",               \
        "MipMapLinearLinear"
#define PACK_WRAPS "ClampToEdge", "Repeat", "MirroredRepeat"

static const ExportRow s_pack_rows[] = {
    PACK_ROW_CHECK("Strip whitespace X", strip_x),
    PACK_ROW_CHECK("Strip whitespace Y", strip_y),
    PACK_ROW_CHECK("Rotation", rotation),
    PACK_ROW_CHECK("Alias", alias),
    PACK_ROW_CHECK("Ignore blank images", ignore_blank),
    PACK_ROW_NUMBER("Alpha threshold", alpha_threshold, 0.0, 255.0),
    PACK_ROW_NUMBER("Padding X", padding[0], 0.0, REDDO2D_PACK_PADDING_MOST),
    PACK_ROW_NUMBER("Padding Y", padding[1], 0.0, REDDO2D_PACK_PADDING_MOST),
    PACK_ROW_CHECK("Edge padding", edge_padding),
    PACK_ROW_CHECK("Duplicate padding", duplicate_padding),
    PACK_ROW_NUMBER("Min width", least[0], 1.0, REDDO2D_PNG_SIDE),
    PACK_ROW_NUMBER("Min height", least[1], 1.0, REDDO2D_PNG_SIDE),
    PACK_ROW_NUMBER("Max width", most[0], 1.0, REDDO2D_PNG_SIDE),
    PACK_ROW_NUMBER("Max height", most[1], 1.0, REDDO2D_PNG_SIDE),
    PACK_ROW_CHECK("Power of two", power_of_two),
    PACK_ROW_CHECK("Divisible by 4", multiple_of_four),
    PACK_ROW_CHECK("Square", square),
    PACK_ROW_CHOICE("Filter min", filters[0], PACK_FILTERS),
    PACK_ROW_CHOICE("Filter mag", filters[1], PACK_FILTERS),
    PACK_ROW_CHOICE("Wrap X", wraps[0], PACK_WRAPS),
    PACK_ROW_CHOICE("Wrap Y", wraps[1], PACK_WRAPS),
    PACK_ROW_CHOICE("Format", pixel_format, "RGBA8888", "RGBA4444", "RGB888", "RGB565", "Alpha", "LuminanceAlpha",
                    "Intensity"),
    PACK_ROW_CHOICE("Output format", output_format, "PNG", "JPG"),
    {.label = "JPG quality",
     .form = R2D_SKELETON_EXPORT_NUMBER,
     .place = EXPORT_AT(packer.jpeg_quality),
     .when = EXPORT_AT(packer.output_format),
     .when_is = REDDO2D_PACK_JPG,
     .most = 1.0},
    PACK_ROW_CHOICE("Packing", packing, "Rectangles", "Polygons", "Grid"),
    PACK_ROW_CHECK("Premultiply alpha", premultiply),
    {.label = "Bleed", .place = EXPORT_AT(packer.bleed), .when = EXPORT_AT(packer.premultiply), .when_is = 0u},
    {.label = "Scale",
     .form = R2D_SKELETON_EXPORT_NUMBERS,
     .place = EXPORT_AT(packer.scales),
     .least = 0.01,
     .most = 100.0,
     .count_place = EXPORT_AT(packer.scales_count)},
    {.label = "Suffix",
     .form = R2D_SKELETON_EXPORT_TEXTS,
     .place = EXPORT_AT(packer.suffixes),
     .count_place = EXPORT_AT(packer.suffixes_count)},
    PACK_ROW_CHOICE("Resample", resamplings[0], "Auto", "Nearest", "Bilinear", "Bicubic"),
    {.label = "Atlas extension",
     .form = R2D_SKELETON_EXPORT_TEXT,
     .place = EXPORT_AT(packer.atlas_extension),
     .room = REDDO2D_SETTING_BYTES},
    PACK_ROW_CHECK("Combine subdirectories", combine_folders),
    PACK_ROW_CHECK("Flatten paths", flatten_paths),
    PACK_ROW_CHECK("Indexes", use_indexes),
    PACK_ROW_CHECK("Legacy output", legacy),
    PACK_ROW_CHECK("Debug", debug),
    PACK_ROW_CHECK("Auto scale", auto_scale),
    PACK_ROW_CHECK("Fast", fast),
    PACK_ROW_CHECK("Pretty print", pretty),
    {.label = "Current project", .formats = 1u, .place = EXPORT_AT(packer.current_project)},
};
#define PACK_TABLE_ROWS ((unsigned int)(EMBED_SIZEOF(s_pack_rows) / EMBED_SIZEOF(s_pack_rows[0])))
_Static_assert((R2D_SKELETON_EXPORT_SHOWN + PACK_TABLE_ROWS) <= R2D_SKELETON_EXPORT_ROWS,
               "skeleton_export_pack.c: the rows pass R2D_SKELETON_EXPORT_ROWS");

const ExportRow *skeleton_export_pack_row(unsigned int at)
{
    return &s_pack_rows[(at < PACK_TABLE_ROWS) ? at : 0u];
}

unsigned int skeleton_export_pack_rows(void)
{
    return PACK_TABLE_ROWS;
}
