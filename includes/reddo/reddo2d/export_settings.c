// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// export_settings.c: the read and the write of the settings of an export. A row gives a member of the file, and a table
// holds the rows in the order of the write. The JSON goes through the reads of the import (spine_value.c) and the
// writes of the export (spine_write_row.c)
#include "export_settings.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "json_minimal.h"
#include "memoria_operor/memoria_operor.h"
#include "spine_internal.h"
#include "spine_write_internal.h"

// The forms of a member: a number, a truth, a text, a word of a list, a color, and the settings of the packer. Then
// come a version of Spine, and the lists: numbers, texts and words
#define SETTING_NUMBER 0u
#define SETTING_TRUTH 1u
#define SETTING_TEXT 2u
#define SETTING_WORD 3u
#define SETTING_COLOR 4u
#define SETTING_PACKER 5u
#define SETTING_VERSION 6u
#define SETTING_NUMBERS 7u
#define SETTING_TEXTS 8u
#define SETTING_WORDS 9u

// the bits of the formats that have a member
#define SETTING_BIT(format_) (1u << (format_))
#define SETTING_DATA (SETTING_BIT(REDDO2D_FORMAT_JSON) | SETTING_BIT(REDDO2D_FORMAT_BINARY))
#define SETTING_VIDEO (SETTING_BIT(REDDO2D_FORMAT_AVI) | SETTING_BIT(REDDO2D_FORMAT_MOV))
#define SETTING_REPEAT (SETTING_BIT(REDDO2D_FORMAT_GIF) | SETTING_BIT(REDDO2D_FORMAT_APNG) | SETTING_VIDEO)
#define SETTING_MULTI (SETTING_REPEAT | SETTING_BIT(REDDO2D_FORMAT_PSD))
#define SETTING_RENDER (SETTING_MULTI | SETTING_BIT(REDDO2D_FORMAT_PNG) | SETTING_BIT(REDDO2D_FORMAT_JPEG))
#define SETTING_PACKED (SETTING_DATA | SETTING_BIT(REDDO2D_FORMAT_PNG))
#define SETTING_CODED                                                                                                  \
    (SETTING_BIT(REDDO2D_FORMAT_PNG) | SETTING_BIT(REDDO2D_FORMAT_APNG) | SETTING_BIT(REDDO2D_FORMAT_PSD) |            \
     SETTING_VIDEO)
#define SETTING_QUALITY (SETTING_BIT(REDDO2D_FORMAT_GIF) | SETTING_BIT(REDDO2D_FORMAT_JPEG) | SETTING_VIDEO)
#define SETTING_ENCODED (SETTING_BIT(REDDO2D_FORMAT_PSD) | SETTING_VIDEO)
#define SETTING_GIF SETTING_BIT(REDDO2D_FORMAT_GIF)
#define SETTING_EVERY ((1u << REDDO2D_FORMATS) - 1u)

// the most bytes of a word of a list
#define SETTING_WORD_BYTES REDDO2D_SETTING_BYTES
// the room of a settings file at most
#define SETTING_FILE_BYTES (1u << 20u)

// a list of words, with their count
typedef struct
{
    const char *const *words;
    unsigned int count;
} SettingWords;

// A member of the file. It holds its name, its form, the bits of its formats and its place in the record. Then come the
// room of its text, the place of the count of its list, and its words
typedef struct
{
    const char *name;
    unsigned int form;
    unsigned int formats;
    embed_word place;
    unsigned int room;
    embed_word count_place;
    const SettingWords *words;
    unsigned int read_alone;
} SettingRow;

// a table of members
typedef struct
{
    const SettingRow *rows;
    unsigned int count;
} SettingTable;

static const char *const s_classes[REDDO2D_FORMATS] = {"export-json", "export-binary", "export-gif",
                                                       "export-png",  "export-apng",   "export-psd",
                                                       "export-jpeg", "export-avi",    "export-mov"};
// the words of the two data formats with no `export-` before them, which the files of Spine 4.2 have too
static const char *const s_short_classes[] = {"json", "binary"};

static const char *const s_data_formats[] = {"JSON", "JavaScript", "Minimal"};
static const char *const s_versions[REDDO2D_EXPORT_VERSIONS] = {"4.3", "4.2", "4.1", "4.0", "3.8", "3.7", "3.6", "3.5"};
static const char *const s_pack_sources[] = {"attachments", "imagefolders"};
static const char *const s_pack_targets[] = {"single", "perskeleton", "perskin"};
static const char *const s_export_types[] = {"animation", "pose"};
static const char *const s_options[] = {"all", "separate", "single", "current"};
static const char *const s_output_types[] = {"singleFile", "filePerAnimation", "filePerFrame", "frame", "layers"};
static const char *const s_dither_types[] = {"diffusion", "pattern", "noise"};
static const char *const s_dither_options[] = {"normal", "compress", "expand"};
static const char *const s_encodings[] = {"RAW", "PNG", "JPEG", "RLE", "ZLIB"};
static const char *const s_image_formats[] = {"png", "jpg"};
static const char *const s_resamplings[] = {"auto", "nearest", "bilinear", "bicubic"};
static const char *const s_filters[] = {
    "Nearest",           "Linear", "MipMap", "MipMapNearestNearest", "MipMapLinearNearest", "MipMapNearestLinear",
    "MipMapLinearLinear"};
static const char *const s_wraps[] = {"ClampToEdge", "Repeat", "MirroredRepeat"};
static const char *const s_pixel_formats[] = {"RGBA8888", "RGBA4444",       "RGB888",   "RGB565",
                                              "Alpha",    "LuminanceAlpha", "Intensity"};
static const char *const s_packings[] = {"rectangles", "polygons", "grid"};

#define SETTING_LIST(words_) {(words_), SPINE_ROWS(words_)}
static const SettingWords s_data_words = SETTING_LIST(s_data_formats);
static const SettingWords s_version_words = SETTING_LIST(s_versions);
static const SettingWords s_source_words = SETTING_LIST(s_pack_sources);
static const SettingWords s_target_words = SETTING_LIST(s_pack_targets);
static const SettingWords s_type_words = SETTING_LIST(s_export_types);
static const SettingWords s_option_words = SETTING_LIST(s_options);
static const SettingWords s_output_words = SETTING_LIST(s_output_types);
static const SettingWords s_dither_words = SETTING_LIST(s_dither_types);
static const SettingWords s_range_words = SETTING_LIST(s_dither_options);
static const SettingWords s_encoding_words = SETTING_LIST(s_encodings);
static const SettingWords s_image_words = SETTING_LIST(s_image_formats);
static const SettingWords s_resampling_words = SETTING_LIST(s_resamplings);
static const SettingWords s_filter_words = SETTING_LIST(s_filters);
static const SettingWords s_wrap_words = SETTING_LIST(s_wraps);
static const SettingWords s_pixel_words = SETTING_LIST(s_pixel_formats);
static const SettingWords s_packing_words = SETTING_LIST(s_packings);

// the rows of a table, each with the member of the record that it fills
#define SETTING_AT(form_, formats_, name_, member_)                                                                    \
    {.name = (name_), .form = (form_), .formats = (formats_), .place = EMBED_OFFSETOF(Reddo2dExportSettings, member_)}
#define SETTING_TEXT_AT(formats_, name_, member_, room_)                                                               \
    {.name = (name_),                                                                                                  \
     .form = SETTING_TEXT,                                                                                             \
     .formats = (formats_),                                                                                            \
     .place = EMBED_OFFSETOF(Reddo2dExportSettings, member_),                                                          \
     .room = (room_)}
#define SETTING_WORD_AT(formats_, name_, member_, words_)                                                              \
    {.name = (name_),                                                                                                  \
     .form = SETTING_WORD,                                                                                             \
     .formats = (formats_),                                                                                            \
     .place = EMBED_OFFSETOF(Reddo2dExportSettings, member_),                                                          \
     .words = &(words_)}

static const SettingRow s_rows[] = {
    SETTING_TEXT_AT(SETTING_DATA, "extension", extension, REDDO2D_SETTING_BYTES),
    SETTING_WORD_AT(SETTING_BIT(REDDO2D_FORMAT_JSON), "format", data_format, s_data_words),
    SETTING_AT(SETTING_TRUTH, SETTING_BIT(REDDO2D_FORMAT_JSON), "prettyPrint", pretty),
    SETTING_AT(SETTING_TRUTH, SETTING_DATA, "nonessential", nonessential),
    SETTING_AT(SETTING_TRUTH, SETTING_DATA, "cleanUp", clean),
    SETTING_WORD_AT(SETTING_RENDER, "exportType", export_type, s_type_words),
    SETTING_WORD_AT(SETTING_RENDER, "skeletonType", skeleton_type, s_option_words),
    SETTING_TEXT_AT(SETTING_RENDER, "skeleton", skeleton, REDDO2D_CHAIN_BYTES),
    SETTING_WORD_AT(SETTING_RENDER, "animationType", animation_type, s_option_words),
    SETTING_TEXT_AT(SETTING_RENDER, "animation", animation, REDDO2D_CHAIN_BYTES),
    SETTING_WORD_AT(SETTING_RENDER, "skinType", skin_type, s_option_words),
    SETTING_AT(SETTING_TRUTH, SETTING_RENDER, "skinNone", skin_none),
    SETTING_TEXT_AT(SETTING_RENDER, "skin", skin, REDDO2D_CHAIN_BYTES),
    SETTING_AT(SETTING_TRUTH, SETTING_RENDER, "maxBounds", max_bounds),
    SETTING_AT(SETTING_TRUTH, SETTING_RENDER, "renderImages", images),
    SETTING_AT(SETTING_TRUTH, SETTING_RENDER, "renderBones", bones),
    SETTING_AT(SETTING_TRUTH, SETTING_RENDER, "renderOthers", others),
    SETTING_AT(SETTING_NUMBER, SETTING_RENDER, "scale", scale),
    SETTING_AT(SETTING_NUMBER, SETTING_RENDER, "fitWidth", fit[0]),
    SETTING_AT(SETTING_NUMBER, SETTING_RENDER, "fitHeight", fit[1]),
    SETTING_AT(SETTING_TRUTH, SETTING_RENDER, "enlarge", enlarge),
    SETTING_AT(SETTING_COLOR, SETTING_RENDER, "background", background),
    SETTING_AT(SETTING_NUMBER, SETTING_RENDER, "fps", fps),
    SETTING_AT(SETTING_TRUTH, SETTING_RENDER, "lastFrame", last_frame),
    SETTING_AT(SETTING_NUMBER, SETTING_RENDER, "cropWidth", crop_size[0]),
    SETTING_AT(SETTING_NUMBER, SETTING_RENDER, "cropHeight", crop_size[1]),
    SETTING_AT(SETTING_NUMBER, SETTING_RENDER, "rangeStart", range[0]),
    SETTING_AT(SETTING_NUMBER, SETTING_RENDER, "rangeEnd", range[1]),
    SETTING_WORD_AT(SETTING_MULTI, "outputType", output_type, s_output_words),
    SETTING_AT(SETTING_NUMBER, SETTING_REPEAT, "animationRepeat", repeat),
    SETTING_AT(SETTING_NUMBER, SETTING_REPEAT, "animationPause", pause),
    SETTING_AT(SETTING_PACKER, SETTING_PACKED, "packAtlas", packer),
    SETTING_WORD_AT(SETTING_DATA, "packSource", pack_source, s_source_words),
    SETTING_WORD_AT(SETTING_DATA, "packTarget", pack_target, s_target_words),
    SETTING_AT(SETTING_TRUTH, SETTING_DATA, "warnings", warnings),
    {.name = "version",
     .form = SETTING_VERSION,
     .formats = SETTING_BIT(REDDO2D_FORMAT_JSON),
     .place = EMBED_OFFSETOF(Reddo2dExportSettings, version),
     .words = &s_version_words},
    // Spine reads this member only between the version and the output
    SETTING_AT(SETTING_TRUTH, SETTING_BIT(REDDO2D_FORMAT_JSON), "all", every),
    SETTING_WORD_AT(SETTING_ENCODED, "encoding", encoding, s_encoding_words),
    SETTING_AT(SETTING_NUMBER, SETTING_CODED, "compression", compression),
    SETTING_AT(SETTING_NUMBER, SETTING_GIF, "colors", colors),
    SETTING_AT(SETTING_NUMBER, SETTING_GIF, "colorDither", color_dither),
    SETTING_AT(SETTING_NUMBER, SETTING_GIF, "alphaThreshold", alpha_threshold),
    SETTING_AT(SETTING_NUMBER, SETTING_GIF, "alphaDither", alpha_dither),
    SETTING_WORD_AT(SETTING_GIF, "alphaDitherType", alpha_dither_type, s_dither_words),
    SETTING_WORD_AT(SETTING_GIF, "alphaDitherOption", alpha_dither_option, s_range_words),
    SETTING_AT(SETTING_NUMBER, SETTING_QUALITY, "quality", quality),
    SETTING_AT(SETTING_TRUTH, SETTING_GIF, "transparency", transparent),
    SETTING_AT(SETTING_TRUTH, SETTING_VIDEO, "audio", audio),
    SETTING_AT(SETTING_TRUTH, SETTING_REPEAT, "repeat", forever),
    SETTING_AT(SETTING_TRUTH, SETTING_RENDER, "pad", pad),
    SETTING_AT(SETTING_NUMBER, SETTING_RENDER, "msaa", msaa),
    SETTING_AT(SETTING_NUMBER, SETTING_RENDER, "smoothing", smoothing),
    SETTING_AT(SETTING_NUMBER, SETTING_RENDER, "cropX", crop_place[0]),
    SETTING_AT(SETTING_NUMBER, SETTING_RENDER, "cropY", crop_place[1]),
    SETTING_AT(SETTING_NUMBER, SETTING_RENDER, "warmUp", warm_up),
    SETTING_TEXT_AT(SETTING_EVERY, "output", output, REDDO2D_ART_PATH),
    SETTING_TEXT_AT(SETTING_EVERY, "input", input, REDDO2D_ART_PATH),
    SETTING_AT(SETTING_TRUTH, SETTING_EVERY, "open", opens),
};
static const SettingTable s_table = {s_rows, SPINE_ROWS(s_rows)};

// the rows of the packer, which each format that packs has
#define PACKER_AT(form_, name_, member_)                                                                               \
    {.name = (name_), .form = (form_), .formats = SETTING_EVERY, .place = EMBED_OFFSETOF(Reddo2dPackSettings, member_)}
#define PACKER_WORD_AT(name_, member_, words_)                                                                         \
    {.name = (name_),                                                                                                  \
     .form = SETTING_WORD,                                                                                             \
     .formats = SETTING_EVERY,                                                                                         \
     .place = EMBED_OFFSETOF(Reddo2dPackSettings, member_),                                                            \
     .words = &(words_)}
#define PACKER_LIST_AT(form_, name_, member_, count_, words_)                                                          \
    {.name = (name_),                                                                                                  \
     .form = (form_),                                                                                                  \
     .formats = SETTING_EVERY,                                                                                         \
     .place = EMBED_OFFSETOF(Reddo2dPackSettings, member_),                                                            \
     .room = REDDO2D_SETTING_BYTES,                                                                                    \
     .count_place = EMBED_OFFSETOF(Reddo2dPackSettings, count_),                                                       \
     .words = (words_)}

static const SettingRow s_packer_rows[] = {
    PACKER_AT(SETTING_TRUTH, "stripWhitespaceX", strip_x),
    PACKER_AT(SETTING_TRUTH, "stripWhitespaceY", strip_y),
    PACKER_AT(SETTING_TRUTH, "rotation", rotation),
    PACKER_AT(SETTING_TRUTH, "alias", alias),
    PACKER_AT(SETTING_TRUTH, "ignoreBlankImages", ignore_blank),
    PACKER_AT(SETTING_NUMBER, "alphaThreshold", alpha_threshold),
    PACKER_AT(SETTING_NUMBER, "minWidth", least[0]),
    PACKER_AT(SETTING_NUMBER, "minHeight", least[1]),
    PACKER_AT(SETTING_NUMBER, "maxWidth", most[0]),
    PACKER_AT(SETTING_NUMBER, "maxHeight", most[1]),
    PACKER_AT(SETTING_TRUTH, "pot", power_of_two),
    PACKER_AT(SETTING_TRUTH, "multipleOfFour", multiple_of_four),
    PACKER_AT(SETTING_TRUTH, "square", square),
    PACKER_WORD_AT("outputFormat", output_format, s_image_words),
    PACKER_AT(SETTING_NUMBER, "jpegQuality", jpeg_quality),
    PACKER_AT(SETTING_TRUTH, "premultiplyAlpha", premultiply),
    PACKER_AT(SETTING_TRUTH, "bleed", bleed),
    PACKER_AT(SETTING_NUMBER, "bleedIterations", bleed_steps),
    PACKER_LIST_AT(SETTING_NUMBERS, "scale", scales, scales_count, EMBED_NULL),
    PACKER_LIST_AT(SETTING_TEXTS, "scaleSuffix", suffixes, suffixes_count, EMBED_NULL),
    PACKER_LIST_AT(SETTING_WORDS, "scaleResampling", resamplings, resamplings_count, &s_resampling_words),
    PACKER_AT(SETTING_NUMBER, "paddingX", padding[0]),
    PACKER_AT(SETTING_NUMBER, "paddingY", padding[1]),
    PACKER_AT(SETTING_TRUTH, "edgePadding", edge_padding),
    PACKER_AT(SETTING_TRUTH, "duplicatePadding", duplicate_padding),
    PACKER_WORD_AT("filterMin", filters[0], s_filter_words),
    PACKER_WORD_AT("filterMag", filters[1], s_filter_words),
    PACKER_WORD_AT("wrapX", wraps[0], s_wrap_words),
    PACKER_WORD_AT("wrapY", wraps[1], s_wrap_words),
    PACKER_WORD_AT("format", pixel_format, s_pixel_words),
    {.name = "atlasExtension",
     .form = SETTING_TEXT,
     .formats = SETTING_EVERY,
     .place = EMBED_OFFSETOF(Reddo2dPackSettings, atlas_extension),
     .room = REDDO2D_SETTING_BYTES},
    PACKER_AT(SETTING_TRUTH, "combineSubdirectories", combine_folders),
    PACKER_AT(SETTING_TRUTH, "flattenPaths", flatten_paths),
    PACKER_AT(SETTING_TRUTH, "useIndexes", use_indexes),
    PACKER_AT(SETTING_TRUTH, "debug", debug),
    PACKER_AT(SETTING_TRUTH, "fast", fast),
    PACKER_AT(SETTING_TRUTH, "limitMemory", limit_memory),
    PACKER_AT(SETTING_TRUTH, "currentProject", current_project),
    PACKER_WORD_AT("packing", packing, s_packing_words),
    PACKER_AT(SETTING_TRUTH, "prettyPrint", pretty),
    PACKER_AT(SETTING_TRUTH, "legacyOutput", legacy),
    PACKER_AT(SETTING_TRUTH, "autoScale", auto_scale),
    // Spine takes these two from a `pack.json` alone, and its dialog does not save them
    {.name = "separator",
     .form = SETTING_TEXT,
     .formats = SETTING_EVERY,
     .place = EMBED_OFFSETOF(Reddo2dPackSettings, separator),
     .room = REDDO2D_SETTING_BYTES,
     .read_alone = 1u},
    {.name = "ignore",
     .form = SETTING_TRUTH,
     .formats = SETTING_EVERY,
     .place = EMBED_OFFSETOF(Reddo2dPackSettings, ignore),
     .read_alone = 1u},
};
static const SettingTable s_packer_table = {s_packer_rows, SPINE_ROWS(s_packer_rows)};

// the defaults of the packer of Spine
static const Reddo2dPackSettings s_packer = {.strip_x = 1u,
                                             .strip_y = 1u,
                                             .rotation = 1u,
                                             .alias = 1u,
                                             .alpha_threshold = 3.0,
                                             .least = {16.0, 16.0},
                                             .most = {2048.0, 2048.0},
                                             .jpeg_quality = 0.9,
                                             .premultiply = 1u,
                                             .bleed_steps = 2.0,
                                             .scales = {1.0},
                                             .scales_count = 1u,
                                             .suffixes_count = 1u,
                                             .resamplings_count = 1u,
                                             .padding = {2.0, 2.0},
                                             .edge_padding = 1u,
                                             .filters = {1u, 1u},
                                             .atlas_extension = ".atlas",
                                             .limit_memory = 1u,
                                             .current_project = 1u,
                                             .separator = "_"};

// the defaults of an export of Spine, for the formats that share them
static const Reddo2dExportSettings s_defaults = {.nonessential = 1u,
                                                 .warnings = 1u,
                                                 .skeleton_type = REDDO2D_EXPORT_SINGLE,
                                                 .animation_type = REDDO2D_EXPORT_CURRENT,
                                                 .skin_type = REDDO2D_EXPORT_CURRENT,
                                                 .images = 1u,
                                                 .scale = 100.0,
                                                 .fps = 30.0,
                                                 .range = {-1.0, -1.0},
                                                 .smoothing = 8.0,
                                                 .repeat = 1.0,
                                                 .warm_up = 1.0,
                                                 .forever = 1u,
                                                 .compression = 6.0,
                                                 .colors = 256.0,
                                                 .color_dither = 0.5,
                                                 .alpha_threshold = 8.0,
                                                 .alpha_dither = 0.4,
                                                 .alpha_dither_type = 1u,
                                                 .quality = 90.0,
                                                 .transparent = 1u,
                                                 .audio = 1u};

void reddo2d_export_settings_begun(const Reddo2dExportSettingsCfg *args)
{
    Reddo2dExportSettings *const settings = args->settings;
    *settings = s_defaults;
    settings->packer = s_packer;
    settings->format = args->format;
    const int binary = args->format == REDDO2D_FORMAT_BINARY;
    (void)EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = settings->extension, .src = binary ? ".skel" : ".json",
                     .cap = REDDO2D_SETTING_BYTES);
    // a binary has no nonessential data, a GIF plays best at 50 frames a second, and a video packs its frames as PNG
    settings->nonessential = binary ? 0u : 1u;
    settings->fps = (args->format == REDDO2D_FORMAT_GIF) ? 50.0 : settings->fps;
    // the quality of a GIF goes to 10, and that of a JPEG to 100
    settings->quality = (args->format == REDDO2D_FORMAT_GIF) ? 8.0 : settings->quality;
    settings->encoding = (args->format == REDDO2D_FORMAT_PSD) ? REDDO2D_ENCODING_RLE : REDDO2D_ENCODING_PNG;
    settings->output_type = REDDO2D_OUTPUT_FILE;
}

const char *reddo2d_export_settings_class(const Reddo2dExportSettingsCfg *args)
{
    return s_classes[(args->format < REDDO2D_FORMATS) ? args->format : REDDO2D_FORMAT_JSON];
}

// the place of the member of `row` in the record `record`
static void *setting_place(void *record, const SettingRow *row)
{
    return (unsigned char *)record + row->place;
}

// the word of the token `node` found in `words`, into `place`. The answer is REDDO2D_READ, or a refusal
static unsigned int setting_word_read(SpineImport *import, unsigned int node, const char *const *words,
                                      unsigned int count, unsigned int *place)
{
    char word[SETTING_WORD_BYTES];
    const unsigned int answer = spine_text(import, node, EMBED_NULL, SPINE_TEXT, word, SETTING_WORD_BYTES);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word, .other = words[at], .cap = SETTING_WORD_BYTES, .ci = 1))
        {
            *place = at;
            return REDDO2D_READ;
        }
    }
    return REDDO2D_UNKNOWN;
}

// The version of the token `node` as its place among `words`, by the major and the minor number before its patch. A
// version after the newest one is the newest one. The answer is REDDO2D_READ, or a refusal
static unsigned int setting_version_read(SpineImport *import, unsigned int node, const SettingWords *words,
                                         unsigned int *place)
{
    char word[SETTING_WORD_BYTES];
    const unsigned int answer = spine_text(import, node, EMBED_NULL, SPINE_TEXT, word, SETTING_WORD_BYTES);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    for (unsigned int at = 0u; at < words->count; at += 1u)
    {
        const char *const version = words->words[at];
        // a version of the list is one digit, a dot and one digit
        if (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = word, .other = version, .cap = SETTING_WORD_BYTES) &&
            ((word[3] == '.') || (word[3] == '\0')))
        {
            *place = at;
            return REDDO2D_READ;
        }
    }
    const char *end = EMBED_NULL;
    const double number = EMBED_CALL(cellul.to_double, TransfiguroCfg, .src = word, .end = &end);
    const double newest = EMBED_CALL(cellul.to_double, TransfiguroCfg, .src = words->words[0], .end = &end);
    *place = 0u;
    return (number > newest) ? REDDO2D_READ : REDDO2D_UNKNOWN;
}

// The channel `share`, from 0 to 1, as a byte. A share outside 0 to 1 takes the end near it
static unsigned int setting_channel(double share)
{
    const double kept = (share < 0.0) ? 0.0 : ((share > 1.0) ? 1.0 : share);
    // a share of 0 to 1 is 0 to 255 once scaled and rounded
    return (unsigned int)((kept * 255.0) + 0.5);
}

// The color of the token `node`: an object of `r`, `g`, `b` and `a` from 0 to 1, or a text of six or eight digits in
// base 16. The answer is REDDO2D_READ, or a refusal
static unsigned int setting_color_read(SpineImport *import, unsigned int node, Color *color)
{
    if (import->tokens[node].type == CFG_JSON_OBJECT)
    {
        // a channel that the object leaves out is 0, as Spine writes the ones that are not 0
        double share[4] = {0.0, 0.0, 0.0, 0.0};
        static const char *const s_channels[4] = {"r", "g", "b", "a"};
        unsigned int answer = REDDO2D_READ;
        for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < 4u); at += 1u)
        {
            answer = spine_number(import, node, s_channels[at], &share[at]);
        }
        *color = (setting_channel(share[3]) << 24u) | (setting_channel(share[0]) << 16u) |
                 (setting_channel(share[1]) << 8u) | setting_channel(share[2]);
        return answer;
    }
    char digits[SETTING_WORD_BYTES];
    const unsigned int answer = spine_text(import, node, EMBED_NULL, SPINE_TEXT, digits, SETTING_WORD_BYTES);
    // a text of the cell is shorter than the cell
    const unsigned int length =
        (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = digits, .cap = SETTING_WORD_BYTES);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    const unsigned int count = (length == 6u) ? 6u : 8u;
    double value = 0.0;
    if (statement_color((StatementWord){digits, length}, count, &value) != REDDO2D_READ)
    {
        return REDDO2D_NUMBER;
    }
    // A color is 32 bits in a double. The text gives red first and the alpha last, and the pixels of a raster hold the
    // alpha first. Six digits are an opaque color
    const unsigned int bits = (unsigned int)value;
    *color = (count == 6u) ? (0xff000000u | bits) : ((bits << 24u) | (bits >> 8u));
    return REDDO2D_READ;
}

// The list of the token `node` read into the member of `row` in `record`. The answer is REDDO2D_READ, or a refusal
static unsigned int setting_list_read(SpineImport *import, unsigned int node, const SettingRow *row, void *record)
{
    void *const place = setting_place(record, row);
    unsigned int *const count_out = (unsigned int *)(void *)((unsigned char *)record + row->count_place);
    const unsigned int count = spine_count(import, node);
    import->node = node;
    if ((import->tokens[node].type != CFG_JSON_ARRAY) || (count > REDDO2D_PACK_SCALES))
    {
        return REDDO2D_RANGE;
    }
    unsigned int answer = REDDO2D_READ;
    unsigned int element = node + 1u;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < count); at += 1u)
    {
        if (row->form == SETTING_NUMBERS)
        {
            answer = spine_number(import, element, EMBED_NULL, (double *)place + at);
        }
        else if (row->form == SETTING_TEXTS)
        {
            answer = spine_text(import, element, EMBED_NULL, SPINE_TEXT, (char *)place + ((embed_word)at * row->room),
                                row->room);
        }
        else
        {
            answer =
                setting_word_read(import, element, row->words->words, row->words->count, (unsigned int *)place + at);
        }
        element = import->tokens[element].next;
    }
    *count_out = count;
    return answer;
}

// The members of the token `object` read into `record` through the rows of `table` for the format `format`. The packer
// of a row is the caller's to read, and its token goes into `packer_out`. The answer is REDDO2D_READ, or a refusal
static unsigned int setting_rows_read(SpineImport *import, unsigned int object, const SettingTable *table,
                                      unsigned int format, void *record, unsigned int *packer_out)
{
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < table->count); at += 1u)
    {
        const SettingRow *const row = &table->rows[at];
        const unsigned int node =
            ((row->formats & SETTING_BIT(format)) != 0u) ? spine_member(import, object, row->name) : 0u;
        if ((node == 0u) || (import->tokens[node].type == CFG_JSON_NULL))
        {
            continue;
        }
        void *const place = setting_place(record, row);
        embed_bool truth = EMBED_FALSE;
        switch (row->form)
        {
        case SETTING_NUMBER:
            answer = spine_number(import, node, EMBED_NULL, (double *)place);
            break;
        case SETTING_TRUTH:
            answer = spine_truth(import, node, EMBED_NULL, &truth);
            *(unsigned int *)place = truth ? 1u : 0u;
            break;
        case SETTING_TEXT:
            answer = spine_text(import, node, EMBED_NULL, SPINE_TEXT, (char *)place, row->room);
            break;
        case SETTING_WORD:
            answer = setting_word_read(import, node, row->words->words, row->words->count, (unsigned int *)place);
            break;
        case SETTING_VERSION:
            answer = setting_version_read(import, node, row->words, (unsigned int *)place);
            break;
        case SETTING_COLOR:
            answer = setting_color_read(import, node, (Color *)place);
            ((Reddo2dExportSettings *)record)->has_background = 1u;
            break;
        case SETTING_PACKER:
            *packer_out = node;
            break;
        default:
            answer = setting_list_read(import, node, row, record);
            break;
        }
    }
    return answer;
}

// The settings of the JSON of `import` into those of `args`. The answer is REDDO2D_READ, or a refusal
static unsigned int setting_file_read(const Reddo2dExportSettingsCfg *args, SpineImport *import)
{
    if (args->packer != EMBED_NULL)
    {
        // the rows of the packer hold no packer
        unsigned int none = 0u;
        return setting_rows_read(import, 0u, &s_packer_table, REDDO2D_FORMAT_JSON, args->packer, &none);
    }
    const unsigned int node = spine_member(import, 0u, "class");
    unsigned int format = REDDO2D_FORMATS;
    unsigned int answer =
        (node == 0u) ? REDDO2D_NO_HEAD : setting_word_read(import, node, s_classes, REDDO2D_FORMATS, &format);
    answer = (answer == REDDO2D_UNKNOWN)
                 ? setting_word_read(import, node, s_short_classes, SPINE_ROWS(s_short_classes), &format)
                 : answer;
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    Reddo2dExportSettings *const settings = args->settings;
    EMBED_CALL(reddo2d_export_settings_begun, Reddo2dExportSettingsCfg, .format = format, .settings = settings);
    unsigned int packer = 0u;
    answer = setting_rows_read(import, 0u, &s_table, format, settings, &packer);
    if ((answer == REDDO2D_READ) && (packer != 0u))
    {
        import->node = packer;
        settings->pack = 1u;
        answer = (import->tokens[packer].type == CFG_JSON_OBJECT)
                     ? setting_rows_read(import, packer, &s_packer_table, format, &settings->packer, &packer)
                     : REDDO2D_UNKNOWN;
    }
    return answer;
}

// The JSON of the call `args` read into its settings. The answer is REDDO2D_READ, or a refusal
static unsigned int setting_json_read(const Reddo2dExportSettingsCfg *args)
{
    *args->line_out = 0u;
    const unsigned int bound = cfg_json_tokens_counted(args->text, args->length);
    // the tokens are no more than the bytes of the file, and so their bytes fit a size
    CfgJsonToken *const tokens =
        g_platform_guard->temporary_buf_alloc(((embed_word)bound * EMBED_SIZEOF(CfgJsonToken)) + 8u, args->owner);
    if (tokens == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    CfgJsonParse parsed;
    unsigned int answer = REDDO2D_MARKUP;
    if (cfg_json_parse_metadata(args->text, args->length, tokens, bound, &parsed))
    {
        SpineImport import;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &import, .val = 0u, .bytes = EMBED_SIZEOF(import));
        import.text = args->text;
        import.tokens = tokens;
        answer = (tokens[0].type == CFG_JSON_OBJECT) ? setting_file_read(args, &import) : REDDO2D_MARKUP;
        *args->line_out = (answer == REDDO2D_READ) ? 0u : spine_line(&import, import.node);
    }
    else
    {
        // a line of a file of 1 MiB fits an unsigned int
        *args->line_out = (unsigned int)parsed.line;
    }
    g_platform_guard->buf_release(tokens, args->owner);
    return answer;
}

// the settings of the call `args` read from any form of JSON, as reddo2d_export_settings_read gives it
static unsigned int setting_text_read(const Reddo2dExportSettingsCfg *args)
{
    if (args->length > SETTING_FILE_BYTES)
    {
        *args->line_out = 0u;
        return REDDO2D_TOO_LARGE;
    }
    unsigned int answer = setting_json_read(args);
    if (answer != REDDO2D_MARKUP)
    {
        return answer;
    }
    // A file of Spine can have the JavaScript form or the Minimal form. Its JSON grows across many writes, and so it
    // takes the movable tier, as the JSON of an import does
    PlatformText json;
    // the place of an owner is a row of the list of owners, which an unsigned int holds
    platform_text_begun(&json, 2ULL * SETTING_FILE_BYTES, platform_owner_place(args->owner), PLATFORM_TIER_MOVABLE);
    answer = EMBED_CALL(reddo2d_json_minimal.put, Reddo2dJsonMinimalCfg, .text = args->text, .length = args->length,
                        .text_out = &json, .line_out = args->line_out);
    const char *const bytes = (answer == REDDO2D_READ) ? platform_text_bytes(&json) : EMBED_NULL;
    answer = ((answer == REDDO2D_READ) && (bytes == EMBED_NULL)) ? REDDO2D_NO_CELL : answer;
    if (answer == REDDO2D_READ)
    {
        Reddo2dExportSettingsCfg read = *args;
        read.text = bytes;
        // the text is two times SETTING_FILE_BYTES at most, which an unsigned int holds
        read.length = (unsigned int)platform_text_size(&json);
        answer = setting_json_read(&read);
    }
    platform_text_ended(&json);
    return answer;
}

unsigned int reddo2d_export_settings_read(const Reddo2dExportSettingsCfg *args)
{
    Reddo2dExportSettingsCfg read = *args;
    read.packer = EMBED_NULL;
    return setting_text_read(&read);
}

unsigned int reddo2d_export_settings_packer_read(const Reddo2dExportSettingsCfg *args)
{
    return setting_text_read(args);
}

// the terminated text `text`, shorter than `room` bytes, in quotes
static void setting_quoted(SpineWrite *write, const char *text, unsigned int room)
{
    // the length is below the room
    spine_write_string(write, text, (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = room));
}

// the member `name` of a table begun
static void setting_member(SpineWrite *write, const char *name)
{
    // the name of a member is below REDDO2D_SETTING_BYTES bytes
    const unsigned int length =
        (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = REDDO2D_SETTING_BYTES);
    spine_write_member(write, name, length);
}

// the list of the member of `row` in `record` put in its brackets
static void setting_list_put(SpineWrite *write, const SettingRow *row, const unsigned char *record)
{
    const void *const place = record + row->place;
    const unsigned int count = *(const unsigned int *)(const void *)(record + row->count_place);
    spine_write_opened(write, row->name, '[');
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        spine_write_member(write, EMBED_NULL, 0u);
        if (row->form == SETTING_NUMBERS)
        {
            spine_write_number(write, ((const double *)place)[at]);
        }
        else if (row->form == SETTING_TEXTS)
        {
            setting_quoted(write, (const char *)place + ((embed_word)at * row->room), row->room);
        }
        else
        {
            setting_quoted(write, row->words->words[((const unsigned int *)place)[at]], SETTING_WORD_BYTES);
        }
    }
    spine_write_closed(write, ']');
}

// The members of `record` put through the rows of `table` for the format `format`. A text with no byte and a color that
// is not there go out as null
static void setting_rows_put(SpineWrite *write, const SettingTable *table, unsigned int format, const void *record)
{
    for (unsigned int at = 0u; at < table->count; at += 1u)
    {
        const SettingRow *const row = &table->rows[at];
        if (((row->formats & SETTING_BIT(format)) == 0u) || (row->read_alone != 0u))
        {
            continue;
        }
        const void *const place = (const unsigned char *)record + row->place;
        if (row->form >= SETTING_NUMBERS)
        {
            setting_list_put(write, row, (const unsigned char *)record);
            continue;
        }
        const Reddo2dExportSettings *const settings = (const Reddo2dExportSettings *)record;
        if ((row->form == SETTING_PACKER) && (settings->pack != 0u))
        {
            spine_write_opened(write, row->name, '{');
            setting_rows_put(write, &s_packer_table, format, place);
            spine_write_closed(write, '}');
            continue;
        }
        setting_member(write, row->name);
        const int none = ((row->form == SETTING_TEXT) && (*(const char *)place == '\0')) ||
                         (row->form == SETTING_PACKER) ||
                         ((row->form == SETTING_COLOR) && (settings->has_background == 0u));
        if (none)
        {
            mmgr_line_put(write->out, "null");
        }
        else if (row->form == SETTING_NUMBER)
        {
            spine_write_number(write, *(const double *)place);
        }
        else if (row->form == SETTING_TRUTH)
        {
            mmgr_line_put(write->out, (*(const unsigned int *)place != 0u) ? "true" : "false");
        }
        else if (row->form == SETTING_TEXT)
        {
            setting_quoted(write, (const char *)place, row->room);
        }
        else if ((row->form == SETTING_WORD) || (row->form == SETTING_VERSION))
        {
            setting_quoted(write, row->words->words[*(const unsigned int *)place], SETTING_WORD_BYTES);
        }
        else
        {
            const Color color = *(const Color *)place;
            mmgr_line_ch(write->out, '"');
            mmgr_line_hex(write->out, (color << 8u) | (color >> 24u), 8u);
            mmgr_line_ch(write->out, '"');
        }
    }
}

// The object of the file closed. A text past its bound goes back to its `size` bytes. The answer is REDDO2D_READ, or
// REDDO2D_TOO_LARGE for that text
static unsigned int setting_file_closed(const Reddo2dExportSettingsCfg *args, SpineWrite *write,
                                        unsigned long long size)
{
    spine_write_closed(write, '}');
    mmgr_line_ch(write->out, '\n');
    if (!mmgr_line_ok(write->out))
    {
        platform_text_cut(args->text_out, size);
        return REDDO2D_TOO_LARGE;
    }
    return REDDO2D_READ;
}

unsigned int reddo2d_export_settings_written(const Reddo2dExportSettingsCfg *args)
{
    const Reddo2dExportSettings *const settings = args->settings_read;
    const unsigned long long size = platform_text_size(args->text_out);
    SpineWrite write = {.out = &args->text_out->line, .first = 1, .pretty = 1};
    spine_write_opened(&write, EMBED_NULL, '{');
    setting_member(&write, "class");
    setting_quoted(&write,
                   EMBED_CALL(reddo2d_export_settings_class, Reddo2dExportSettingsCfg, .format = settings->format),
                   SETTING_WORD_BYTES);
    setting_rows_put(&write, &s_table, settings->format, settings);
    return setting_file_closed(args, &write, size);
}

int reddo2d_export_settings_several(const Reddo2dExportSettingsCfg *args)
{
    const Reddo2dExportSettings *const settings = args->settings_read;
    const int apart = (settings->format == REDDO2D_FORMAT_PNG) || (settings->format == REDDO2D_FORMAT_JPEG);
    const int alone =
        (settings->export_type == REDDO2D_EXPORT_POSE) || (!apart && (settings->output_type == REDDO2D_OUTPUT_FRAME));
    // the current pose, or one frame, has a file for each skin
    const int skins = settings->skin_type < REDDO2D_EXPORT_SINGLE;
    const int files = apart || (settings->output_type == REDDO2D_OUTPUT_ANIMATIONS) ||
                      (settings->output_type == REDDO2D_OUTPUT_FRAMES);
    return alone ? skins : files;
}

unsigned int reddo2d_export_settings_packer_written(const Reddo2dExportSettingsCfg *args)
{
    const unsigned long long size = platform_text_size(args->text_out);
    SpineWrite write = {.out = &args->text_out->line, .first = 1, .pretty = 1};
    spine_write_opened(&write, EMBED_NULL, '{');
    setting_rows_put(&write, &s_packer_table, REDDO2D_FORMAT_JSON, args->packer);
    return setting_file_closed(args, &write, size);
}
