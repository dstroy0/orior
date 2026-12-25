// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pack_settings.h: the settings of the texture packer, as `pack.json` of Spine gives them. The export reads and writes
// them (export_settings.h), and the pack uses them (pack_rects.h, texture_pack.h)
#ifndef REDDO2D_PACK_SETTINGS_H
#define REDDO2D_PACK_SETTINGS_H

// the most scales of the packer, and the bytes of the text of a suffix or of an extension
#define REDDO2D_PACK_SCALES 8u
#define REDDO2D_SETTING_BYTES 32u

// the values of `packing`: by the boxes of the images, by the hulls of their meshes, or in a uniform grid
#define REDDO2D_PACKING_RECTANGLES 0u
#define REDDO2D_PACKING_POLYGONS 1u
#define REDDO2D_PACKING_GRID 2u

// the values of `output_format`
#define REDDO2D_PACK_PNG 0u
#define REDDO2D_PACK_JPG 1u

// the values of `scaleResampling`
#define REDDO2D_RESAMPLING_AUTO 0u
#define REDDO2D_RESAMPLING_NEAREST 1u
#define REDDO2D_RESAMPLING_BILINEAR 2u
#define REDDO2D_RESAMPLING_BICUBIC 3u

// The settings of the texture packer. Each truth is 0 or 1. The words of a filter, a wrap and a format are places in
// the lists of export_settings.c. `separator` goes between a name that ends with a digit and the number of a page.
// `ignore` leaves out the images of a folder, and only a `pack.json` gives it (folder_images.h)
typedef struct
{
    unsigned int strip_x;
    unsigned int strip_y;
    unsigned int rotation;
    unsigned int alias;
    unsigned int ignore_blank;
    double alpha_threshold;
    double least[2];
    double most[2];
    unsigned int power_of_two;
    unsigned int multiple_of_four;
    unsigned int square;
    unsigned int output_format;
    double jpeg_quality;
    unsigned int premultiply;
    unsigned int bleed;
    double bleed_steps;
    double scales[REDDO2D_PACK_SCALES];
    unsigned int scales_count;
    char suffixes[REDDO2D_PACK_SCALES][REDDO2D_SETTING_BYTES];
    unsigned int suffixes_count;
    unsigned int resamplings[REDDO2D_PACK_SCALES];
    unsigned int resamplings_count;
    double padding[2];
    unsigned int edge_padding;
    unsigned int duplicate_padding;
    unsigned int filters[2];
    unsigned int wraps[2];
    unsigned int pixel_format;
    char atlas_extension[REDDO2D_SETTING_BYTES];
    unsigned int combine_folders;
    unsigned int flatten_paths;
    unsigned int use_indexes;
    unsigned int debug;
    unsigned int fast;
    unsigned int limit_memory;
    unsigned int current_project;
    unsigned int packing;
    unsigned int pretty;
    unsigned int legacy;
    unsigned int auto_scale;
    char separator[REDDO2D_SETTING_BYTES];
    unsigned int ignore;
} Reddo2dPackSettings;

#endif
