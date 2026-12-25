// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// export_settings.h: the settings of an export, as Save and Load of the Export dialog of Spine keep them. The file is
// `<name>.export.json`, and its members have the names of Spine. A file of Spine thus loads here, and a file from here
// loads in Spine.
//
// One table of rows gives each member with its name, its form and its place in the record. The read and the write both
// go through that table (export_settings.c). A member that no row names changes nothing, as each version of Spine adds
// members
#ifndef REDDO2D_EXPORT_SETTINGS_H
#define REDDO2D_EXPORT_SETTINGS_H
#include "../../platform/platform.h"
#include "../../raster/raster.h"
#include "art.h"
#include "embed_dispatch_layout.h"
#include "locus_carcerum/locus_carcerum.h"
#include "reddo2d.h"

typedef struct Reddo2dExportSettingsCfg Reddo2dExportSettingsCfg;

// the formats of an export, in the order of the Export dialog of Spine
#define REDDO2D_FORMAT_JSON 0u
#define REDDO2D_FORMAT_BINARY 1u
#define REDDO2D_FORMAT_GIF 2u
#define REDDO2D_FORMAT_PNG 3u
#define REDDO2D_FORMAT_APNG 4u
#define REDDO2D_FORMAT_PSD 5u
#define REDDO2D_FORMAT_JPEG 6u
#define REDDO2D_FORMAT_AVI 7u
#define REDDO2D_FORMAT_MOV 8u
#define REDDO2D_FORMATS 9u

// the export types: each frame of the animations, or the current pose
#define REDDO2D_EXPORT_ANIMATION 0u
#define REDDO2D_EXPORT_POSE 1u

// What an export takes of the skeletons, the animations or the skins. That is all of them, each in an export of its
// own, one by its name, or the current one
#define REDDO2D_EXPORT_ALL 0u
#define REDDO2D_EXPORT_SEPARATE 1u
#define REDDO2D_EXPORT_SINGLE 2u
#define REDDO2D_EXPORT_CURRENT 3u

// The output types: one file, a file for each animation, a file for each frame, one file with one frame, and one file
// with layers
#define REDDO2D_OUTPUT_FILE 0u
#define REDDO2D_OUTPUT_ANIMATIONS 1u
#define REDDO2D_OUTPUT_FRAMES 2u
#define REDDO2D_OUTPUT_FRAME 3u
#define REDDO2D_OUTPUT_LAYERS 4u

// the encodings of a video and of a PSD: no code, PNG, JPEG, RLE and ZLIB
#define REDDO2D_ENCODING_RAW 0u
#define REDDO2D_ENCODING_PNG 1u
#define REDDO2D_ENCODING_JPEG 2u
#define REDDO2D_ENCODING_RLE 3u
#define REDDO2D_ENCODING_ZLIB 4u

// The versions of Spine that the export writes as a JSON, from the newest one. The place of a version is its
// number: 4.2, 4.1, 4.0, 3.8, 3.7, 3.6 and 3.5
#define REDDO2D_EXPORT_VERSIONS 7u

// the most scales of the packer, and the bytes of the text of a suffix or of an extension
#define REDDO2D_PACK_SCALES 8u
#define REDDO2D_SETTING_BYTES 32u

// The settings of the texture packer, as `pack.json` of Spine gives them. Each truth is 0 or 1. The words of a filter,
// a wrap, a format, `scaleResampling` and `packing` are places in the lists of export_settings.c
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
} Reddo2dPackSettings;

// The settings of an export. A format reads its own members alone, and the others keep their defaults. The numbers are
// those of Spine: a scale in percent, a range in frames with -1 for none, and a pause in seconds.
//
// `background` is a straight color where `has_background` is 1, and the export is transparent where it is 0. `packer`
// has the settings of the packer where `pack` is 1
typedef struct
{
    unsigned int format;
    char output[REDDO2D_ART_PATH];
    char extension[REDDO2D_SETTING_BYTES];
    unsigned int data_format;
    unsigned int pretty;
    unsigned int nonessential;
    unsigned int clean;
    unsigned int pack;
    unsigned int pack_source;
    unsigned int pack_target;
    unsigned int warnings;
    unsigned int version;
    unsigned int export_type;
    unsigned int skeleton_type;
    char skeleton[REDDO2D_CHAIN_BYTES];
    unsigned int animation_type;
    char animation[REDDO2D_CHAIN_BYTES];
    unsigned int skin_type;
    unsigned int skin_none;
    char skin[REDDO2D_CHAIN_BYTES];
    unsigned int max_bounds;
    unsigned int images;
    unsigned int bones;
    unsigned int others;
    double scale;
    double fit[2];
    unsigned int enlarge;
    unsigned int pad;
    unsigned int has_background;
    Color background;
    double fps;
    unsigned int last_frame;
    double crop_place[2];
    double crop_size[2];
    double range[2];
    double msaa;
    double smoothing;
    double warm_up;
    unsigned int output_type;
    double repeat;
    double pause;
    unsigned int forever;
    double compression;
    double colors;
    double color_dither;
    double alpha_threshold;
    double alpha_dither;
    unsigned int alpha_dither_type;
    unsigned int alpha_dither_option;
    double quality;
    unsigned int transparent;
    unsigned int encoding;
    Reddo2dPackSettings packer;
} Reddo2dExportSettings;

// the defaults of Spine for the format `format` put into `settings`
void reddo2d_export_settings_begun(const Reddo2dExportSettingsCfg *args);
// The `length` bytes at `text`, a settings file of an export, read into `settings`. A member that the file leaves out
// has its default. The tokens take a cell from `owner` and give it back before the call returns. The answer is
// REDDO2D_READ, or one of these refusals at the line in `line_out`:
// - REDDO2D_MARKUP for a text that is not a JSON object.
// - REDDO2D_UNKNOWN for a class or a word that Spine does not have.
// - REDDO2D_NUMBER for a value that is not a number, a truth or a color.
// - REDDO2D_TEXT_LONG for a text past its bound.
// - REDDO2D_NO_CELL where the pool has no cell.
unsigned int reddo2d_export_settings_read(const Reddo2dExportSettingsCfg *args);
// The settings `settings_read` put on `text_out` as the file that Save gives, one member on a line. The members are
// those of the format of the settings. The answer is REDDO2D_READ, or REDDO2D_TOO_LARGE past the bound of the text
unsigned int reddo2d_export_settings_written(const Reddo2dExportSettingsCfg *args);
// the word of Spine for the format `format`, such as `export-gif`
const char *reddo2d_export_settings_class(const Reddo2dExportSettingsCfg *args);

struct Reddo2dExportSettingsCfg
{
    const char *text;
    unsigned int length;
    unsigned int format;
    Reddo2dExportSettings *settings;
    const Reddo2dExportSettings *settings_read;
    PlatformText *text_out;
    const CellOwner *owner;
    unsigned int *line_out;
};

typedef struct
{
    void (*begun)(const Reddo2dExportSettingsCfg *args);
    unsigned int (*read)(const Reddo2dExportSettingsCfg *args);
    unsigned int (*written)(const Reddo2dExportSettingsCfg *args);
    const char *(*class_word)(const Reddo2dExportSettingsCfg *args);
} Reddo2dExportSettingsNs;
EMBED_TABLE_LAYOUT(Reddo2dExportSettingsNs, begun, read, written, class_word);
EMBED_TABLE_STORAGE Reddo2dExportSettingsNs reddo2d_export_settings EMBED_UNUSED = {
    .begun = reddo2d_export_settings_begun,
    .read = reddo2d_export_settings_read,
    .written = reddo2d_export_settings_written,
    .class_word = reddo2d_export_settings_class,
};

#endif
