// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_export.c: the calls that read and change the settings of an export through the rows of the Export dialog
// (skeleton_export_rows.c). A row shows for its formats. A row can also need a word of another setting. The FPS shows
// for an export of animations alone. Quality of a video shows for the JPEG encoding alone
#include "skeleton_export_internal.h"

#include "../../../includes/base/arith/arith.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "skeleton_number.h"
#include "verba_scribo/verba_linea.h"

// the sets of formats that share their notes
#define EXPORT_VIDEO (EXPORT_BIT(REDDO2D_FORMAT_AVI) | EXPORT_BIT(REDDO2D_FORMAT_MOV))
#define EXPORT_IMAGES                                                                                                  \
    (EXPORT_VIDEO | EXPORT_BIT(REDDO2D_FORMAT_GIF) | EXPORT_BIT(REDDO2D_FORMAT_APNG) |                                 \
     EXPORT_BIT(REDDO2D_FORMAT_PNG) | EXPORT_BIT(REDDO2D_FORMAT_JPEG) | EXPORT_BIT(REDDO2D_FORMAT_PSD))
// the most digits of a number, and the most bytes of its text
#define EXPORT_DIGITS 15u
#define EXPORT_NUMBER_BYTES 32u
// the side of a new crop and of a new size to fit, and the color of a ground that has none
#define EXPORT_CROP 100.0
#define EXPORT_FIT 512.0
#define EXPORT_WHITE 0xffffffffu

_Static_assert(EXPORT_AT(format) == 0u, "skeleton_export.c: a `when` of 0 is the format, which no row needs");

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
    return skeleton_export_dialog_row(at);
}

// 1 where the switch `derived` is on in the settings
static unsigned int export_derived(const Reddo2dExportSettings *settings, unsigned int derived)
{
    const int crops = (settings->crop_size[0] > 0.0) && (settings->crop_size[1] > 0.0);
    const int fits = (settings->fit[0] > 0.0) || (settings->fit[1] > 0.0);
    const int ranges = (settings->range[0] >= 0.0) || (settings->range[1] >= 0.0);
    const int on = (derived == R2D_SKELETON_EXPORT_CROPS)    ? crops
                   : (derived == R2D_SKELETON_EXPORT_FITS)   ? fits
                   : (derived == R2D_SKELETON_EXPORT_RANGES) ? ranges
                   : (derived == R2D_SKELETON_EXPORT_MATTES) ? (settings->has_background != 0u)
                                                             : (settings->has_background == 0u);
    return on ? 1u : 0u;
}

// The switch `derived` of the settings turned. A crop starts as a square round the origin, and a size to fit as a
// square. A range starts at the first frame and has no end. A ground that is not clear is white where the settings have
// no color
static void export_derive(Reddo2dExportSettings *settings, unsigned int derived)
{
    const int on = export_derived(settings, derived) == 0u;
    if (derived == R2D_SKELETON_EXPORT_CROPS)
    {
        for (unsigned int axis = 0u; axis < 2u; axis += 1u)
        {
            settings->crop_place[axis] = on ? (-EXPORT_CROP / 2.0) : 0.0;
            settings->crop_size[axis] = on ? EXPORT_CROP : 0.0;
        }
    }
    else if (derived == R2D_SKELETON_EXPORT_FITS)
    {
        settings->fit[0] = on ? EXPORT_FIT : 0.0;
        settings->fit[1] = settings->fit[0];
    }
    else if (derived == R2D_SKELETON_EXPORT_RANGES)
    {
        settings->range[0] = on ? 0.0 : -1.0;
        settings->range[1] = -1.0;
    }
    else
    {
        // the settings have a color where the ground is not clear, and where a GIF has a matte
        settings->has_background ^= 1u;
        settings->background = (settings->background != 0u) ? settings->background : EXPORT_WHITE;
    }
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
    if (row->derived != 0u)
    {
        return export_derived(settings, row->derived);
    }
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
    const unsigned int rows = args->packer ? skeleton_export_pack_rows() : skeleton_export_dialog_rows();
    unsigned int count = 0u;
    for (unsigned int at = first; at < (first + rows); at += 1u)
    {
        const ExportRow *const row = export_row(at);
        // a row of the packer with formats is one of the Texture Packer dialog alone
        const int own = args->packer ? ((row->formats == 0u) || (args->packer == 2))
                                     : ((row->formats & EXPORT_BIT(settings->format)) != 0u);
        const int moves = (row->moves == 0u) || (settings->export_type == REDDO2D_EXPORT_ANIMATION);
        const int switched = (row->needs == 0u) || (export_derived(settings, row->needs) == row->needs_is);
        const int needed = switched && ((row->when == 0u) || (export_whole(settings, row->when) == row->when_is));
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
    const unsigned int on = (row->derived != 0u) ? export_derived(args->settings_read, row->derived)
                                                 : export_whole(args->settings_read, row->place);
    return (row->form == R2D_SKELETON_EXPORT_CHECK) && (on != 0u);
}

void r2d_skeleton_export_placed(const R2dSkeletonExportCfg *args)
{
    const ExportRow *const row = export_row(args->at);
    *args->place_out = (R2dSkeletonExportPlace){.line = row->line,
                                                .group = row->group,
                                                .spread = row->spread,
                                                .foot = row->foot,
                                                .derived = row->derived,
                                                .names = row->names};
}

const char *r2d_skeleton_export_word(const R2dSkeletonExportCfg *args)
{
    return (args->word < EXPORT_WORDS) ? export_row(args->at)->words[args->word] : NULL;
}

unsigned int r2d_skeleton_export_chosen(const R2dSkeletonExportCfg *args)
{
    return export_word(args->settings_read, export_row(args->at));
}

// the choice `row` of the settings put to its word `word`
static void export_word_put(Reddo2dExportSettings *settings, const ExportRow *row, unsigned int word)
{
    void *const place = export_place(settings, row);
    if (row->derived != 0u)
    {
        if (word != export_derived(settings, row->derived))
        {
            export_derive(settings, row->derived);
        }
    }
    else if (row->values != NULL)
    {
        *(double *)place = row->values[word];
    }
    else
    {
        *(unsigned int *)place = word;
    }
}

void r2d_skeleton_export_chose(const R2dSkeletonExportCfg *args)
{
    const ExportRow *const row = export_row(args->at);
    if ((row->form == R2D_SKELETON_EXPORT_CHOICE) && (args->word < EXPORT_WORDS) && (row->words[args->word] != NULL))
    {
        export_word_put(args->settings, row, args->word);
    }
}

float r2d_skeleton_export_share(const R2dSkeletonExportCfg *args)
{
    const ExportRow *const row = export_row(args->at);
    if ((row->form != R2D_SKELETON_EXPORT_NUMBER) || (row->slider == 0.0))
    {
        return -1.0f;
    }
    const unsigned char *const place = (const unsigned char *)args->settings_read + row->place;
    const double shown = *(const double *)(const void *)place * export_factor(row);
    // the share is from 0 to 1, and a number past the slider stands at its end
    return arith_clamp_f32((float)((shown - row->least) / (row->slider - row->least)), 0.0f, 1.0f);
}

void r2d_skeleton_export_slid(const R2dSkeletonExportCfg *args)
{
    const ExportRow *const row = export_row(args->at);
    if ((row->form != R2D_SKELETON_EXPORT_NUMBER) || (row->slider == 0.0))
    {
        return;
    }
    const double steps = (row->steps != 0.0) ? row->steps : 1.0;
    const double shown = row->least + ((double)args->share * (row->slider - row->least));
    *(double *)export_place(args->settings, row) = (arith_round(shown * steps) / steps) / export_factor(row);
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
    else if (row->form == R2D_SKELETON_EXPORT_COLOR)
    {
        // The ground of a format with no clear pixel is white where the settings have no color. A color of the raster
        // has its alpha first, and the text of a color has it last
        const unsigned int color = (settings->has_background != 0u) ? settings->background : EXPORT_WHITE;
        mmgr_line_hex(&line, (color << 8u) | (color >> 24u), 8u);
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
        : check ? (double)EMBED_CALL(r2d_skeleton_export.checked, R2dSkeletonExportCfg, .settings_read = settings,
                                     .at = args->at)
                : (double)export_word(settings, row);
    const char *text = "";
    for (unsigned int at = 0u; at < EXPORT_NOTES; at += 1u)
    {
        const ExportNote *const note = &s_notes[at];
        const int own = (row->derived == 0u) && (note->place == row->place) &&
                        ((note->formats & EXPORT_BIT(settings->format)) != 0u) && (value >= note->least) &&
                        (value <= note->most);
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
    if (row->derived != 0u)
    {
        export_derive(args->settings, row->derived);
    }
    else if (row->form == R2D_SKELETON_EXPORT_CHECK)
    {
        *(unsigned int *)export_place(args->settings, row) ^= 1u;
    }
    else if (row->form == R2D_SKELETON_EXPORT_CHOICE)
    {
        // each choice of the table has a word, and the turn thus ends
        unsigned int word = (export_word(args->settings, row) + 1u) % EXPORT_WORDS;
        while (row->words[word] == NULL)
        {
            word = (word + 1u) % EXPORT_WORDS;
        }
        export_word_put(args->settings, row, word);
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
