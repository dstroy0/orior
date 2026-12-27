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
#include "../../graphics/raster/raster.h"
#include "../../platform/platform.h"
#include "art.h"
#include "embed_dispatch_layout.h"
#include "locus_carcerum/locus_carcerum.h"
#include "pack_settings.h"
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

// the values of `pack_source`: the images that the attachments show, or each image file of the folder of the images
#define REDDO2D_PACK_ATTACHMENTS 0u
#define REDDO2D_PACK_FOLDERS 1u
// The values of `pack_target`. One is an atlas with the name of the file of the project. Another is an atlas for each
// skeleton, with the name of that skeleton. The last one is an atlas for each skin beside that of the skeleton, as
// Spine 4.3 has it (export.h)
#define REDDO2D_PACK_SINGLE 0u
#define REDDO2D_PACK_SKELETONS 1u
#define REDDO2D_PACK_SKINS 2u

// The versions of Spine that the export writes as a JSON, from the newest one. The place of a version is its
// number: 4.3, 4.2, 4.1, 4.0, 3.8, 3.7, 3.6 and 3.5
#define REDDO2D_EXPORT_VERSIONS 8u

// The settings of an export. A format reads its own members alone, and the others keep their defaults. The numbers are
// those of Spine: a scale in percent, a range in frames with -1 for none, and a pause in seconds.
//
// `background` is a straight color where `has_background` is 1, and the export is transparent where it is 0. `packer`
// has the settings of the packer where `pack` is 1. With `opens` at 1, the output opens after the export. `input` is
// the path of the skeleton, or of a folder of skeletons, which the command line reads. `every` is Export all, which
// only the JSON of Spine has
typedef struct
{
    unsigned int format;
    char output[REDDO2D_ART_PATH];
    char input[REDDO2D_ART_PATH];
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
    unsigned int every;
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
    unsigned int audio;
    unsigned int opens;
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
// The members of the `pack.json` in the `length` bytes at `text` put over the settings `packer`. A member that the file
// leaves out stays as it is. The answer is that of the read above
unsigned int reddo2d_export_settings_packer_read(const Reddo2dExportSettingsCfg *args);
// The settings `settings_read` put on `text_out` as the file that Save gives, one member on a line. The members are
// those of the format of the settings. The answer is REDDO2D_READ, or REDDO2D_TOO_LARGE past the bound of the text
unsigned int reddo2d_export_settings_written(const Reddo2dExportSettingsCfg *args);
// the settings of the packer at `packer` put on `text_out` as a `pack.json`, with the answer of the write above
unsigned int reddo2d_export_settings_packer_written(const Reddo2dExportSettingsCfg *args);
// the word of Spine for the format `format`, such as `export-gif`
const char *reddo2d_export_settings_class(const Reddo2dExportSettingsCfg *args);
// 1 where an export of images by `settings_read` can make more than one file. Its output then begins the path of each
// file, and else it is the path of the file
int reddo2d_export_settings_several(const Reddo2dExportSettingsCfg *args);

struct Reddo2dExportSettingsCfg
{
    const char *text;
    unsigned int length;
    unsigned int format;
    Reddo2dExportSettings *settings;
    const Reddo2dExportSettings *settings_read;
    Reddo2dPackSettings *packer;
    PlatformText *text_out;
    const CellOwner *owner;
    unsigned int *line_out;
};

typedef struct
{
    void (*begun)(const Reddo2dExportSettingsCfg *args);
    unsigned int (*read)(const Reddo2dExportSettingsCfg *args);
    unsigned int (*packer_read)(const Reddo2dExportSettingsCfg *args);
    unsigned int (*written)(const Reddo2dExportSettingsCfg *args);
    unsigned int (*packer_written)(const Reddo2dExportSettingsCfg *args);
    const char *(*class_word)(const Reddo2dExportSettingsCfg *args);
    int (*several)(const Reddo2dExportSettingsCfg *args);
} Reddo2dExportSettingsNs;
EMBED_TABLE_LAYOUT(Reddo2dExportSettingsNs, begun, read, packer_read, written, packer_written, class_word, several);
EMBED_TABLE_STORAGE Reddo2dExportSettingsNs reddo2d_export_settings EMBED_UNUSED = {
    .begun = reddo2d_export_settings_begun,
    .read = reddo2d_export_settings_read,
    .packer_read = reddo2d_export_settings_packer_read,
    .written = reddo2d_export_settings_written,
    .packer_written = reddo2d_export_settings_packer_written,
    .class_word = reddo2d_export_settings_class,
    .several = reddo2d_export_settings_several,
};

#endif
