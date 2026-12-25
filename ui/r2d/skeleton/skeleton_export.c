// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_export.c: the table of the rows of the Export dialog, and the calls that read and change the settings
// through it. A row has a bit for each format that shows it. A row can also need a word of another setting. The FPS
// shows for an export of animations alone. Quality of a video shows for the JPEG encoding alone
#include "skeleton_export_internal.h"

#include "../../../includes/arith/arith.h"
#include "../../../includes/reddo/reddo2d/png_write.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "skeleton_number.h"
#include "verba_scribo/verba_linea.h"

// the bit of a format, and the sets of formats that share their rows
#define EXPORT_BIT(format_) (1u << (format_))
#define EXPORT_DATA (EXPORT_BIT(REDDO2D_FORMAT_JSON) | EXPORT_BIT(REDDO2D_FORMAT_BINARY))
#define EXPORT_VIDEO (EXPORT_BIT(REDDO2D_FORMAT_AVI) | EXPORT_BIT(REDDO2D_FORMAT_MOV))
#define EXPORT_LOOPED (EXPORT_BIT(REDDO2D_FORMAT_GIF) | EXPORT_BIT(REDDO2D_FORMAT_APNG))
#define EXPORT_WHOLE (EXPORT_VIDEO | EXPORT_LOOPED)
#define EXPORT_IMAGES                                                                                                  \
    (EXPORT_WHOLE | EXPORT_BIT(REDDO2D_FORMAT_PNG) | EXPORT_BIT(REDDO2D_FORMAT_JPEG) | EXPORT_BIT(REDDO2D_FORMAT_PSD))
// the most digits of a number, and the most bytes of its text
#define EXPORT_DIGITS 15u
#define EXPORT_NUMBER_BYTES 32u

_Static_assert(EXPORT_AT(format) == 0u, "skeleton_export.c: a `when` of 0 is the format, which no row needs");

// the samples of a pixel that Multisample AA offers
static const double s_samples[EXPORT_WORDS] = {0.0, 2.0, 4.0, 8.0, 16.0};

static const ExportRow s_rows[] = {
    {.label = "Extension",
     .form = R2D_SKELETON_EXPORT_TEXT,
     .formats = EXPORT_DATA,
     .place = EXPORT_AT(extension),
     .room = EXPORT_ALL_IN(extension)},
    {.label = "Format",
     .form = R2D_SKELETON_EXPORT_CHOICE,
     .formats = EXPORT_BIT(REDDO2D_FORMAT_JSON),
     .place = EXPORT_AT(data_format),
     .words = {"JSON", "JavaScript", "Minimal"}},
    {.label = "Version",
     .form = R2D_SKELETON_EXPORT_CHOICE,
     .formats = EXPORT_BIT(REDDO2D_FORMAT_JSON),
     .place = EXPORT_AT(version),
     .words = {"4.2", "4.1", "4.0", "3.8", "3.7", "3.6", "3.5"}},
    {.label = "Nonessential data", .formats = EXPORT_DATA, .place = EXPORT_AT(nonessential)},
    {.label = "Pretty print", .formats = EXPORT_BIT(REDDO2D_FORMAT_JSON), .place = EXPORT_AT(pretty)},
    {.label = "Animation clean up", .formats = EXPORT_DATA, .place = EXPORT_AT(clean)},
    {.label = "Pack", .formats = EXPORT_DATA | EXPORT_BIT(REDDO2D_FORMAT_PNG), .place = EXPORT_AT(pack)},
    {.label = "Pack source",
     .form = R2D_SKELETON_EXPORT_CHOICE,
     .formats = EXPORT_DATA,
     .place = EXPORT_AT(pack_source),
     .when = EXPORT_AT(pack),
     .when_is = 1u,
     .words = {"Attachments", "Image folders"}},
    {.label = "Pack target",
     .form = R2D_SKELETON_EXPORT_CHOICE,
     .formats = EXPORT_DATA,
     .place = EXPORT_AT(pack_target),
     .when = EXPORT_AT(pack),
     .when_is = 1u,
     .words = {"Single atlas", "Atlas per skeleton"}},
    {.label = "Pack Settings",
     .form = R2D_SKELETON_EXPORT_BUTTON,
     .formats = EXPORT_DATA | EXPORT_BIT(REDDO2D_FORMAT_PNG),
     .place = EXPORT_AT(pack),
     .when = EXPORT_AT(pack),
     .when_is = 1u},
    {.label = "Export all", .formats = EXPORT_BIT(REDDO2D_FORMAT_JSON), .place = EXPORT_AT(every)},
    {.label = "Warnings", .formats = EXPORT_DATA, .place = EXPORT_AT(warnings)},
    {.label = "Export type",
     .form = R2D_SKELETON_EXPORT_CHOICE,
     .formats = EXPORT_IMAGES,
     .place = EXPORT_AT(export_type),
     .words = {"Animation", "Current pose"}},
    {.label = "Animations",
     .form = R2D_SKELETON_EXPORT_CHOICE,
     .formats = EXPORT_IMAGES,
     .place = EXPORT_AT(animation_type),
     .moves = 1u,
     .words = {"All", NULL, "Single", "Current"}},
    {.label = "Animation",
     .form = R2D_SKELETON_EXPORT_TEXT,
     .formats = EXPORT_IMAGES,
     .place = EXPORT_AT(animation),
     .moves = 1u,
     .when = EXPORT_AT(animation_type),
     .when_is = REDDO2D_EXPORT_SINGLE,
     .room = EXPORT_ALL_IN(animation)},
    {.label = "Skins",
     .form = R2D_SKELETON_EXPORT_CHOICE,
     .formats = EXPORT_IMAGES,
     .place = EXPORT_AT(skin_type),
     .words = {"All", NULL, "Single", "Current"}},
    {.label = "Skin",
     .form = R2D_SKELETON_EXPORT_TEXT,
     .formats = EXPORT_IMAGES,
     .place = EXPORT_AT(skin),
     .when = EXPORT_AT(skin_type),
     .when_is = REDDO2D_EXPORT_SINGLE,
     .room = EXPORT_ALL_IN(skin)},
    {.label = "Output type",
     .form = R2D_SKELETON_EXPORT_CHOICE,
     .formats = EXPORT_WHOLE | EXPORT_BIT(REDDO2D_FORMAT_PSD),
     .place = EXPORT_AT(output_type),
     .moves = 1u,
     .words = {"Single file", "File per animation", "File per frame"}},
    {.label = "Encoding",
     .form = R2D_SKELETON_EXPORT_CHOICE,
     .formats = EXPORT_BIT(REDDO2D_FORMAT_PSD),
     .place = EXPORT_AT(encoding),
     .words = {"RAW", NULL, NULL, "RLE", "ZLIB"}},
    {.label = "Encoding",
     .form = R2D_SKELETON_EXPORT_CHOICE,
     .formats = EXPORT_VIDEO,
     .place = EXPORT_AT(encoding),
     .words = {"RAW", "PNG", "JPEG"}},
    {.label = "Compression",
     .form = R2D_SKELETON_EXPORT_NUMBER,
     .formats = EXPORT_BIT(REDDO2D_FORMAT_PNG) | EXPORT_BIT(REDDO2D_FORMAT_APNG),
     .place = EXPORT_AT(compression),
     .most = 9.0,
     .whole = 1u},
    {.label = "Compression",
     .form = R2D_SKELETON_EXPORT_NUMBER,
     .formats = EXPORT_BIT(REDDO2D_FORMAT_PSD),
     .place = EXPORT_AT(compression),
     .when = EXPORT_AT(encoding),
     .when_is = REDDO2D_ENCODING_ZLIB,
     .most = 9.0,
     .whole = 1u},
    {.label = "Compression",
     .form = R2D_SKELETON_EXPORT_NUMBER,
     .formats = EXPORT_VIDEO,
     .place = EXPORT_AT(compression),
     .when = EXPORT_AT(encoding),
     .when_is = REDDO2D_ENCODING_PNG,
     .most = 9.0,
     .whole = 1u},
    {.label = "Quality",
     .form = R2D_SKELETON_EXPORT_NUMBER,
     .formats = EXPORT_BIT(REDDO2D_FORMAT_JPEG),
     .place = EXPORT_AT(quality),
     .least = 1.0,
     .most = 100.0,
     .whole = 1u},
    {.label = "Quality",
     .form = R2D_SKELETON_EXPORT_NUMBER,
     .formats = EXPORT_VIDEO,
     .place = EXPORT_AT(quality),
     .when = EXPORT_AT(encoding),
     .when_is = REDDO2D_ENCODING_JPEG,
     .least = 1.0,
     .most = 100.0,
     .whole = 1u},
    {.label = "Colors",
     .form = R2D_SKELETON_EXPORT_NUMBER,
     .formats = EXPORT_BIT(REDDO2D_FORMAT_GIF),
     .place = EXPORT_AT(colors),
     .least = 2.0,
     .most = 256.0,
     .whole = 1u},
    {.label = "Color dither",
     .form = R2D_SKELETON_EXPORT_NUMBER,
     .formats = EXPORT_BIT(REDDO2D_FORMAT_GIF),
     .place = EXPORT_AT(color_dither),
     .most = 100.0,
     .whole = 1u,
     .factor = 100.0},
    {.label = "Alpha threshold",
     .form = R2D_SKELETON_EXPORT_NUMBER,
     .formats = EXPORT_BIT(REDDO2D_FORMAT_GIF),
     .place = EXPORT_AT(alpha_threshold),
     .most = 255.0,
     .whole = 1u},
    {.label = "Alpha dither",
     .form = R2D_SKELETON_EXPORT_NUMBER,
     .formats = EXPORT_BIT(REDDO2D_FORMAT_GIF),
     .place = EXPORT_AT(alpha_dither),
     .most = 100.0,
     .whole = 1u,
     .factor = 100.0},
    {.label = "Alpha dither type",
     .form = R2D_SKELETON_EXPORT_CHOICE,
     .formats = EXPORT_BIT(REDDO2D_FORMAT_GIF),
     .place = EXPORT_AT(alpha_dither_type),
     .words = {"Diffusion", "Pattern", "Noise"}},
    {.label = "Alpha dither option",
     .form = R2D_SKELETON_EXPORT_CHOICE,
     .formats = EXPORT_BIT(REDDO2D_FORMAT_GIF),
     .place = EXPORT_AT(alpha_dither_option),
     .words = {"Normal", "Compress", "Expand"}},
    {.label = "Transparent", .formats = EXPORT_BIT(REDDO2D_FORMAT_GIF), .place = EXPORT_AT(transparent)},
    // the color of a transparent GIF is under its translucent pixels alone
    {.label = "Matte",
     .form = R2D_SKELETON_EXPORT_COLOR,
     .formats = EXPORT_BIT(REDDO2D_FORMAT_GIF),
     .place = EXPORT_AT(background),
     .when = EXPORT_AT(transparent),
     .when_is = 1u},
    {.label = "Background",
     .form = R2D_SKELETON_EXPORT_COLOR,
     .formats = EXPORT_BIT(REDDO2D_FORMAT_GIF),
     .place = EXPORT_AT(background),
     .when = EXPORT_AT(transparent)},
    {.label = "Background",
     .form = R2D_SKELETON_EXPORT_COLOR,
     .formats = EXPORT_IMAGES & ~EXPORT_BIT(REDDO2D_FORMAT_GIF),
     .place = EXPORT_AT(background)},
    {.label = "Quality",
     .form = R2D_SKELETON_EXPORT_NUMBER,
     .formats = EXPORT_BIT(REDDO2D_FORMAT_GIF),
     .place = EXPORT_AT(quality),
     .least = 1.0,
     .most = 10.0,
     .whole = 1u},
    {.label = "FPS",
     .form = R2D_SKELETON_EXPORT_NUMBER,
     .formats = EXPORT_IMAGES,
     .place = EXPORT_AT(fps),
     .moves = 1u,
     .least = 1.0,
     .most = 1000.0},
    {.label = "Include last frame", .formats = EXPORT_IMAGES, .place = EXPORT_AT(last_frame), .moves = 1u},
    {.label = "Forever", .formats = EXPORT_LOOPED, .place = EXPORT_AT(forever), .moves = 1u},
    {.label = "Include audio", .formats = EXPORT_VIDEO, .place = EXPORT_AT(audio)},
    {.label = "Animation repeat",
     .form = R2D_SKELETON_EXPORT_NUMBER,
     .formats = EXPORT_WHOLE,
     .place = EXPORT_AT(repeat),
     .moves = 1u,
     .least = 1.0,
     .most = 1000.0,
     .whole = 1u},
    {.label = "Pause after",
     .form = R2D_SKELETON_EXPORT_NUMBER,
     .formats = EXPORT_WHOLE,
     .place = EXPORT_AT(pause),
     .moves = 1u,
     .most = 3600.0},
    {.label = "Maximum bounds", .formats = EXPORT_IMAGES, .place = EXPORT_AT(max_bounds), .moves = 1u},
    {.label = "Bones", .formats = EXPORT_IMAGES, .place = EXPORT_AT(bones)},
    {.label = "Images", .formats = EXPORT_IMAGES, .place = EXPORT_AT(images)},
    {.label = "Others", .formats = EXPORT_IMAGES, .place = EXPORT_AT(others)},
    {.label = "Smoothing",
     .form = R2D_SKELETON_EXPORT_NUMBER,
     .formats = EXPORT_IMAGES,
     .place = EXPORT_AT(smoothing),
     .most = 11.0,
     .whole = 1u},
    {.label = "Multisample AA",
     .form = R2D_SKELETON_EXPORT_CHOICE,
     .formats = EXPORT_IMAGES,
     .place = EXPORT_AT(msaa),
     .words = {"None", "2", "4", "8", "16"},
     .values = s_samples},
    {.label = "Scale",
     .form = R2D_SKELETON_EXPORT_NUMBER,
     .formats = EXPORT_IMAGES,
     .place = EXPORT_AT(scale),
     .least = 1.0,
     .most = 10000.0},
    {.label = "Fit width",
     .form = R2D_SKELETON_EXPORT_NUMBER,
     .formats = EXPORT_IMAGES,
     .place = EXPORT_AT(fit[0]),
     .most = REDDO2D_PNG_SIDE,
     .whole = 1u},
    {.label = "Fit height",
     .form = R2D_SKELETON_EXPORT_NUMBER,
     .formats = EXPORT_IMAGES,
     .place = EXPORT_AT(fit[1]),
     .most = REDDO2D_PNG_SIDE,
     .whole = 1u},
    {.label = "Enlarge", .formats = EXPORT_IMAGES, .place = EXPORT_AT(enlarge)},
    {.label = "Pad", .formats = EXPORT_IMAGES, .place = EXPORT_AT(pad)},
    {.label = "Crop X",
     .form = R2D_SKELETON_EXPORT_NUMBER,
     .formats = EXPORT_IMAGES,
     .place = EXPORT_AT(crop_place[0]),
     .least = -1000000.0,
     .most = 1000000.0},
    {.label = "Crop Y",
     .form = R2D_SKELETON_EXPORT_NUMBER,
     .formats = EXPORT_IMAGES,
     .place = EXPORT_AT(crop_place[1]),
     .least = -1000000.0,
     .most = 1000000.0},
    {.label = "Crop width",
     .form = R2D_SKELETON_EXPORT_NUMBER,
     .formats = EXPORT_IMAGES,
     .place = EXPORT_AT(crop_size[0]),
     .most = REDDO2D_PNG_SIDE,
     .whole = 1u},
    {.label = "Crop height",
     .form = R2D_SKELETON_EXPORT_NUMBER,
     .formats = EXPORT_IMAGES,
     .place = EXPORT_AT(crop_size[1]),
     .most = REDDO2D_PNG_SIDE,
     .whole = 1u},
    {.label = "Range start",
     .form = R2D_SKELETON_EXPORT_NUMBER,
     .formats = EXPORT_IMAGES,
     .place = EXPORT_AT(range[0]),
     .moves = 1u,
     .least = -1.0,
     .most = 1000000.0,
     .whole = 1u},
    {.label = "Range end",
     .form = R2D_SKELETON_EXPORT_NUMBER,
     .formats = EXPORT_IMAGES,
     .place = EXPORT_AT(range[1]),
     .moves = 1u,
     .least = -1.0,
     .most = 1000000.0,
     .whole = 1u},
    {.label = "Warm Up",
     .form = R2D_SKELETON_EXPORT_NUMBER,
     .formats = EXPORT_IMAGES,
     .place = EXPORT_AT(warm_up),
     .moves = 1u,
     .most = 1000.0,
     .whole = 1u},
    {.label = "Open after export", .formats = EXPORT_DATA | EXPORT_IMAGES, .place = EXPORT_AT(opens)},
};
#define EXPORT_TABLE_ROWS ((unsigned int)(sizeof(s_rows) / sizeof(s_rows[0])))
_Static_assert(EXPORT_TABLE_ROWS <= R2D_SKELETON_EXPORT_SHOWN,
               "skeleton_export.c: the rows pass R2D_SKELETON_EXPORT_SHOWN");

// A note beside a setting, as the dialog of Spine has it. First are its formats and the place of the setting. Then come
// the least and the most value that it stands for, and its text
typedef struct
{
    unsigned int formats;
    size_t place;
    double least;
    double most;
    const char *text;
} ExportNote;

static const ExportNote s_notes[] = {
    {EXPORT_IMAGES, EXPORT_AT(smoothing), 11.0, 11.0, "Bicubic"},
    {EXPORT_IMAGES, EXPORT_AT(pause), 0.0, 3600.0, "seconds"},
    {EXPORT_IMAGES, EXPORT_AT(compression), 6.0, 6.0, "Medium (default)"},
    {EXPORT_IMAGES, EXPORT_AT(compression), 9.0, 9.0, "Maximum (slowest)"},
    {EXPORT_BIT(REDDO2D_FORMAT_GIF), EXPORT_AT(quality), 8.0, 8.0, "High (default)"},
    {EXPORT_IMAGES & ~EXPORT_BIT(REDDO2D_FORMAT_GIF), EXPORT_AT(quality), 65.0, 70.0, "Medium"},
    {EXPORT_BIT(REDDO2D_FORMAT_PSD), EXPORT_AT(encoding), REDDO2D_ENCODING_RLE, REDDO2D_ENCODING_RLE,
     "Fast, small (default)"},
    {EXPORT_VIDEO, EXPORT_AT(audio), 0.0, 1.0, "PCM, 44.1 kHz, 16-bit, stereo"},
};
#define EXPORT_NOTES ((unsigned int)(sizeof(s_notes) / sizeof(s_notes[0])))
// the least Smoothing and the most one that have a linear filter, and the percent of each step
#define EXPORT_LINEAR_LEAST 1.0
#define EXPORT_LINEAR_MOST 10.0
#define EXPORT_LINEAR_STEP 10.0
// the digits of the seconds of a frame
#define EXPORT_SECONDS_DIGITS 3u

static const char *const s_formats[REDDO2D_FORMATS] = {"JSON", "Binary", "GIF", "PNG", "APNG",
                                                       "PSD",  "JPEG",   "AVI", "MOV"};

// the row `at` of the table or of the texture packer, and the first row for a place past the table
static const ExportRow *export_row(unsigned int at)
{
    if (at >= R2D_SKELETON_EXPORT_SHOWN)
    {
        return skeleton_export_pack_row(at - R2D_SKELETON_EXPORT_SHOWN);
    }
    return &s_rows[(at < EXPORT_TABLE_ROWS) ? at : 0u];
}

// the setting at the place `place` of the record, a whole number
static unsigned int export_whole(const Reddo2dExportSettings *settings, size_t place)
{
    return *(const unsigned int *)(const void *)((const unsigned char *)settings + place);
}

// The word of the choice `row` in the settings. For the choice of a number, it is that of the greatest value that is
// not above the number
static unsigned int export_word(const Reddo2dExportSettings *settings, const ExportRow *row)
{
    if (row->values == NULL)
    {
        return export_whole(settings, row->place);
    }
    const double number = *(const double *)(const void *)((const unsigned char *)settings + row->place);
    unsigned int word = 0u;
    for (unsigned int at = 1u; (at < EXPORT_WORDS) && (row->words[at] != NULL); at += 1u)
    {
        word = (row->values[at] <= number) ? at : word;
    }
    return word;
}

// what the dialog shows of a number of `row`, for each unit of its setting
static double export_factor(const ExportRow *row)
{
    return (row->factor != 0.0) ? row->factor : 1.0;
}

// the setting of `row` in the record `settings`, which the caller can write
static void *export_place(Reddo2dExportSettings *settings, const ExportRow *row)
{
    return (unsigned char *)settings + row->place;
}

const char *r2d_skeleton_export_format(const R2dSkeletonExportCfg *args)
{
    return (args->format < REDDO2D_FORMATS) ? s_formats[args->format] : NULL;
}

unsigned int r2d_skeleton_export_rows(const R2dSkeletonExportCfg *args)
{
    const Reddo2dExportSettings *const settings = args->settings_read;
    const unsigned int first = args->packer ? R2D_SKELETON_EXPORT_SHOWN : 0u;
    const unsigned int rows = args->packer ? skeleton_export_pack_rows() : EXPORT_TABLE_ROWS;
    unsigned int count = 0u;
    for (unsigned int at = first; at < (first + rows); at += 1u)
    {
        const ExportRow *const row = export_row(at);
        // a row of the packer with formats is one of the Texture Packer dialog alone
        const int own = args->packer ? ((row->formats == 0u) || (args->packer == 2))
                                     : ((row->formats & EXPORT_BIT(settings->format)) != 0u);
        const int moves = (row->moves == 0u) || (settings->export_type == REDDO2D_EXPORT_ANIMATION);
        const int needed = (row->when == 0u) || (export_whole(settings, row->when) == row->when_is);
        args->rows_out[count] = at;
        count += (own && moves && needed) ? 1u : 0u;
    }
    return count;
}

const char *r2d_skeleton_export_label(const R2dSkeletonExportCfg *args)
{
    return export_row(args->at)->label;
}

unsigned int r2d_skeleton_export_form(const R2dSkeletonExportCfg *args)
{
    return export_row(args->at)->form;
}

int r2d_skeleton_export_checked(const R2dSkeletonExportCfg *args)
{
    const ExportRow *const row = export_row(args->at);
    return (row->form == R2D_SKELETON_EXPORT_CHECK) && (export_whole(args->settings_read, row->place) != 0u);
}

// The list of `row` in the settings put on `line`, with a `,` between two members. A list with one empty text is empty
static void export_list_put(VerbaLinea *line, const Reddo2dExportSettings *settings, const ExportRow *row)
{
    const unsigned char *const place = (const unsigned char *)settings + row->place;
    const unsigned int count = export_whole(settings, row->count_place);
    for (unsigned int at = 0u; (at < count) && (at < REDDO2D_PACK_SCALES); at += 1u)
    {
        mmgr_line_put(line, (at == 0u) ? "" : ", ");
        if (row->form == R2D_SKELETON_EXPORT_NUMBERS)
        {
            mmgr_line_general(line, ((const double *)(const void *)place)[at], EXPORT_DIGITS, 0u, EMBED_FALSE);
        }
        else
        {
            mmgr_line_put(line, (const char *)place + ((size_t)at * REDDO2D_SETTING_BYTES));
        }
    }
}

void r2d_skeleton_export_text(const R2dSkeletonExportCfg *args)
{
    const Reddo2dExportSettings *const settings = args->settings_read;
    const ExportRow *const row = export_row(args->at);
    const unsigned char *const place = (const unsigned char *)settings + row->place;
    VerbaLinea line = mmgr_line_over(args->text_out, args->room);
    args->text_out[0] = '\0';
    if (row->form == R2D_SKELETON_EXPORT_CHOICE)
    {
        const unsigned int word = export_word(settings, row);
        const char *const text = (word < EXPORT_WORDS) ? row->words[word] : NULL;
        mmgr_line_put(&line, (text != NULL) ? text : "");
    }
    else if (row->form == R2D_SKELETON_EXPORT_NUMBER)
    {
        mmgr_line_general(&line, *(const double *)(const void *)place * export_factor(row), EXPORT_DIGITS, 0u,
                          EMBED_FALSE);
    }
    else if (row->form == R2D_SKELETON_EXPORT_TEXT)
    {
        mmgr_line_put(&line, (const char *)place);
    }
    else if ((row->form == R2D_SKELETON_EXPORT_NUMBERS) || (row->form == R2D_SKELETON_EXPORT_TEXTS))
    {
        export_list_put(&line, settings, row);
    }
    else if ((row->form == R2D_SKELETON_EXPORT_COLOR) && (settings->has_background != 0u))
    {
        // a color of the raster has its alpha first, and the text of a color has it last
        mmgr_line_hex(&line, (settings->background << 8u) | (settings->background >> 24u), 8u);
    }
    (void)mmgr_line_finish(&line);
}

void r2d_skeleton_export_note(const R2dSkeletonExportCfg *args)
{
    const Reddo2dExportSettings *const settings = args->settings_read;
    const ExportRow *const row = export_row(args->at);
    const int number = row->form == R2D_SKELETON_EXPORT_NUMBER;
    const int check = row->form == R2D_SKELETON_EXPORT_CHECK;
    VerbaLinea line = mmgr_line_over(args->text_out, args->room);
    args->text_out[0] = '\0';
    if (!number && !check && (row->form != R2D_SKELETON_EXPORT_CHOICE))
    {
        return;
    }
    const double value =
        number  ? *(const double *)(const void *)((const unsigned char *)settings + row->place) * export_factor(row)
        : check ? (double)export_whole(settings, row->place)
                : (double)export_word(settings, row);
    const char *text = "";
    for (unsigned int at = 0u; at < EXPORT_NOTES; at += 1u)
    {
        const ExportNote *const note = &s_notes[at];
        const int own = (note->place == row->place) && ((note->formats & EXPORT_BIT(settings->format)) != 0u) &&
                        (value >= note->least) && (value <= note->most);
        text = own ? note->text : text;
    }
    mmgr_line_put(&line, text);
    if ((row->place == EXPORT_AT(smoothing)) && (value >= EXPORT_LINEAR_LEAST) && (value <= EXPORT_LINEAR_MOST))
    {
        mmgr_line_put(&line, "Bilinear ");
        mmgr_line_general(&line, value * EXPORT_LINEAR_STEP, EXPORT_DIGITS, 0u, EMBED_FALSE);
        mmgr_line_ch(&line, '%');
    }
    if ((row->place == EXPORT_AT(fps)) && (value > 0.0))
    {
        mmgr_line_general(&line, 1.0 / value, EXPORT_SECONDS_DIGITS, 0u, EMBED_FALSE);
        mmgr_line_put(&line, " seconds/frame");
    }
    (void)mmgr_line_finish(&line);
}

void r2d_skeleton_export_pressed(const R2dSkeletonExportCfg *args)
{
    const ExportRow *const row = export_row(args->at);
    unsigned int *const place = (unsigned int *)export_place(args->settings, row);
    if (row->form == R2D_SKELETON_EXPORT_CHECK)
    {
        *place ^= 1u;
    }
    else if (row->form == R2D_SKELETON_EXPORT_CHOICE)
    {
        // each choice of the table has a word, and the turn thus ends
        unsigned int word = (export_word(args->settings, row) + 1u) % EXPORT_WORDS;
        while (row->words[word] == NULL)
        {
            word = (word + 1u) % EXPORT_WORDS;
        }
        if (row->values != NULL)
        {
            *(double *)(void *)place = row->values[word];
            return;
        }
        *place = word;
    }
}

// the `length` digits in base 16 at `text` as the background of `settings`
static int export_color_typed(Reddo2dExportSettings *settings, const char *text, unsigned int length)
{
    if (length == 0u)
    {
        settings->has_background = 0u;
        return 1;
    }
    const unsigned long long digits =
        EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text, .cap = length, .other = "0123456789abcdefABCDEF");
    if ((digits != length) || ((length != 6u) && (length != 8u)))
    {
        return 0;
    }
    char word[EXPORT_NUMBER_BYTES];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = word, .src = text, .bytes = length);
    word[length] = '\0';
    // eight digits in base 16 fit an unsigned int
    const unsigned int color = (unsigned int)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = word, .base = 16u);
    settings->background = (length == 6u) ? (0xff000000u | color) : ((color >> 8u) | (color << 24u));
    settings->has_background = 1u;
    return 1;
}

// The number of the `length` bytes at `word` into `number_out`: 1, or 0 where they are no number alone
static int export_number_read(const char *word, size_t length, double *number_out)
{
    char act = '=';
    float number = 0.0f;
    char text[EXPORT_NUMBER_BYTES];
    // a word is below EXPORT_NUMBER_BYTES, which an unsigned int holds
    if ((length >= EXPORT_NUMBER_BYTES) ||
        !EMBED_CALL(r2d_skeleton_number.read, R2dSkeletonNumberCfg, .text = word, .length = (unsigned int)length,
                    .act_out = &act, .number_out = &number) ||
        (act != '='))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = text, .src = word, .bytes = length);
    text[length] = '\0';
    *number_out = EMBED_CALL(cellul.to_double, TransfiguroCfg, .src = text);
    return 1;
}

// The members of the text of `args` put into the list of `row`, each without the blanks round it. 1, or 0 for a member
// that the list does not take, and the list then stays
static int export_list_typed(const R2dSkeletonExportCfg *args, const ExportRow *row)
{
    double numbers[REDDO2D_PACK_SCALES] = {0.0};
    char texts[REDDO2D_PACK_SCALES][REDDO2D_SETTING_BYTES] = {{0}};
    unsigned int count = 0u;
    size_t at = 0u;
    int more = 1;
    while (more && (count < REDDO2D_PACK_SCALES))
    {
        const size_t left = args->length - at;
        const size_t blanks =
            EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = args->text + at, .cap = left, .other = " ");
        const char *const member = args->text + at + blanks;
        const size_t whole =
            EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = member, .cap = left - blanks, .other = ",");
        // a member ends at its last blank, and a name of a file has none in it
        const size_t length = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = member, .cap = whole, .other = " ");
        if (row->form == R2D_SKELETON_EXPORT_NUMBERS)
        {
            if (!export_number_read(member, length, &numbers[count]) || (numbers[count] < row->least) ||
                (numbers[count] > row->most))
            {
                return 0;
            }
        }
        else if (length >= REDDO2D_SETTING_BYTES)
        {
            return 0;
        }
        else
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = texts[count], .src = member, .bytes = length);
        }
        count += 1u;
        at += blanks + whole;
        more = at < args->length;
        // the step past the `,` is at the end of the text at most
        at += more ? 1u : 0u;
    }
    void *const place = export_place(args->settings, row);
    if (row->form == R2D_SKELETON_EXPORT_NUMBERS)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = place, .src = numbers, .bytes = sizeof(numbers));
    }
    else
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = place, .src = texts, .bytes = sizeof(texts));
    }
    *(unsigned int *)(void *)((unsigned char *)args->settings + row->count_place) = count;
    return 1;
}

int r2d_skeleton_export_typed(const R2dSkeletonExportCfg *args)
{
    const ExportRow *const row = export_row(args->at);
    void *const place = export_place(args->settings, row);
    if (row->form == R2D_SKELETON_EXPORT_COLOR)
    {
        return export_color_typed(args->settings, args->text, args->length);
    }
    if ((row->form == R2D_SKELETON_EXPORT_NUMBERS) || (row->form == R2D_SKELETON_EXPORT_TEXTS))
    {
        return export_list_typed(args, row);
    }
    if (row->form == R2D_SKELETON_EXPORT_TEXT)
    {
        if (args->length >= row->room)
        {
            return 0;
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = place, .src = args->text, .bytes = args->length);
        ((char *)place)[args->length] = '\0';
        return 1;
    }
    char act = '=';
    float number = 0.0f;
    if ((row->form != R2D_SKELETON_EXPORT_NUMBER) || (args->length >= EXPORT_NUMBER_BYTES) ||
        !EMBED_CALL(r2d_skeleton_number.read, R2dSkeletonNumberCfg, .text = args->text, .length = args->length,
                    .act_out = &act, .number_out = &number))
    {
        return 0;
    }
    // the read above takes a text of a number alone, and a double keeps each digit of it
    char word[EXPORT_NUMBER_BYTES];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = word, .src = args->text, .bytes = args->length);
    word[args->length] = '\0';
    double *const setting = (double *)place;
    const double typed = EMBED_CALL(cellul.to_double, TransfiguroCfg, .src = word + ((act == '=') ? 0u : 1u));
    const double shown = *setting * export_factor(row);
    const double divided = (typed != 0.0) ? (shown / typed) : shown;
    const double acted = (act == '+')   ? (shown + typed)
                         : (act == '*') ? (shown * typed)
                         : (act == '/') ? divided
                                        : typed;
    const double whole = (row->whole != 0u) ? arith_round(acted) : acted;
    const double kept = (whole < row->least) ? row->least : ((whole > row->most) ? row->most : whole);
    *setting = kept / export_factor(row);
    return 1;
}
