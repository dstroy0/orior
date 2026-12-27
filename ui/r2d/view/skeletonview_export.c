// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_export.c: the floating Export pane of the skeleton view (skeletonview_panes.c), as the Export dialog of
// Spine. The formats stand at the left under Data, Image and Video. The settings of the format stand at their right,
// one line under another, with the names of the lines before them. A line with no more room goes on in the next row.
//
// A press on a check turns it, and a press on a choice goes to its next word. A choice of a line can show each of its
// words. The field of an animation or of a skin has a list of the names (skeletonview_export_names.c). A number has a
// field, and a slider where it has a range. A press on another setting opens its field. Some values have a note beside
// them.
//
// The foot has Save and Load at the left. Open after export, Export and Cancel stand at the right, and Cancel closes
// the pane. Export is lit while an export runs. A refusal of the last export shows under the foot, then its warnings.
//
// Defaults and Preview stand beside the first line of a format of images. Preview opens the preview panel at the right
// of the settings (skeletonview_export_preview.c). Pack Settings opens a pane of its own (skeletonview_pack.c)
#include "skeletonview_internal.h"

#include "../skeleton/skeleton_export.h"

// The widths in pixels of the page: the pane, the formats, the name of a line, the field of a number and its slider.
// Then come the field of a text, the field of a color, and a button
#define EXPORT_WIDTH 640
#define EXPORT_FORMATS 76
#define EXPORT_LABEL 124
#define EXPORT_FIELD 56
#define EXPORT_TRACK 130
#define EXPORT_TEXT 140
#define EXPORT_COLOR 80
#define EXPORT_BUTTON 74
// the least height of a row in a view that is too low for the pane
#define EXPORT_LEAST 17
// the bytes of a warning on show, and of the value or of the name of a setting, at most
#define EXPORT_WARNING_BYTES 512u
#define EXPORT_BYTES 256u

static const char *const s_export_buttons[R2D_SKELETONVIEW_EXPORT_BUTTONS] = {"Defaults", "Preview", "Load",
                                                                              "Save",     "Export",  "Cancel"};
// the places of the buttons
#define EXPORT_DEFAULTS 0u
#define EXPORT_PREVIEW 1u
#define EXPORT_LOAD 2u
#define EXPORT_SAVE 3u
#define EXPORT_RUN 4u
#define EXPORT_CANCEL 5u
// the output of a data format, of one file and of more files
static const char *const s_export_outputs[] = {"Output folder", "Output file", "Output prefix"};
// the head of each format, and the head over the first format of a group
static const char *const s_export_titles[REDDO2D_FORMATS] = {
    "Export JSON", "Export Binary", "Export GIF", "Export PNG",          "Export Animated PNG",
    "Export PSD",  "Export JPEG",   "Export AVI", "Export QuickTime MOV"};
static const char *const s_export_heads[REDDO2D_FORMATS] = {
    [REDDO2D_FORMAT_JSON] = "Data", [REDDO2D_FORMAT_GIF] = "Image", [REDDO2D_FORMAT_AVI] = "Video"};
#define EXPORT_HEADS 3

// the sizes of the pane in pixels of the window: the step of a row, its height, the room between two parts, and the
// widths
typedef struct
{
    int step;
    int high;
    int gap;
    int pad;
    int label;
    int field;
    int track;
    int text;
    int color;
    int button;
} ExportSizes;

// The settings laid from 0, 0: the place of each row on show, and the output with its picker. Then come the rule before
// the settings of the format, and the rows of the pane that they all take
typedef struct
{
    Rect rows[R2D_SKELETON_EXPORT_SHOWN];
    Rect output;
    Rect browse;
    int rule;
    int lines;
} ExportLines;

static int export_scaled(const WorkCfg *work, int pixels)
{
    return EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = pixels);
}

static ExportSizes export_sizes(const WorkCfg *work)
{
    const int gap = export_scaled(work, R2D_SKELETONVIEW_GAP);
    const int step = export_scaled(work, R2D_SKELETONVIEW_BAR) - gap;
    return (ExportSizes){.step = step,
                         .high = step - gap,
                         .gap = gap,
                         .pad = export_scaled(work, R2D_SKELETONVIEW_PAD),
                         .label = export_scaled(work, EXPORT_LABEL),
                         .field = export_scaled(work, EXPORT_FIELD),
                         .track = export_scaled(work, EXPORT_TRACK),
                         .text = export_scaled(work, EXPORT_TEXT),
                         .color = export_scaled(work, EXPORT_COLOR),
                         .button = export_scaled(work, EXPORT_BUTTON)};
}

// the rows of the settings on show into `rows`, and their count
static unsigned int export_rows(const SkeletonviewCtx *args, unsigned int *rows)
{
    return EMBED_CALL(r2d_skeleton_export.rows, R2dSkeletonExportCfg, .settings_read = args->shown->exporter.settings,
                      .rows_out = rows);
}

// the format of `args` has a rule before the settings of its own, which the data formats do not have
static int export_ruled(const SkeletonviewCtx *args)
{
    return args->shown->exporter.settings->format >= REDDO2D_FORMAT_GIF;
}

static R2dSkeletonExportPlace export_place(unsigned int row)
{
    R2dSkeletonExportPlace place = {0};
    EMBED_CALL(r2d_skeleton_export.placed, R2dSkeletonExportCfg, .at = row, .place_out = &place);
    return place;
}

static unsigned int export_form(unsigned int row)
{
    return EMBED_CALL(r2d_skeleton_export.form, R2dSkeletonExportCfg, .at = row);
}

// 1 where the two names of a line are one name
static int export_same(const char *one, const char *other)
{
    return (one != EMBED_NULL) && (other != EMBED_NULL) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one, .other = other, .cap = EXPORT_BYTES);
}

// 1 where the number `row` has a slider
static int export_slides(const SkeletonviewCtx *args, unsigned int row)
{
    return EMBED_CALL(r2d_skeleton_export.share, R2dSkeletonExportCfg, .settings_read = args->shown->exporter.settings,
                      .at = row) >= 0.0f;
}

static int export_word_width(const SkeletonviewCtx *args, const char *text)
{
    return EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = args->work, .text = text);
}

// The name before the field of `row`, for a number or a color that is not the first setting of its line. EMBED_NULL for
// none
static const char *export_inner(const SkeletonviewCtx *args, unsigned int row)
{
    const unsigned int form = export_form(row);
    const R2dSkeletonExportPlace place = export_place(row);
    const char *const label = EMBED_CALL(r2d_skeleton_export.label, R2dSkeletonExportCfg, .at = row);
    const int fielded =
        ((form == R2D_SKELETON_EXPORT_NUMBER) && !export_slides(args, row)) || (form == R2D_SKELETON_EXPORT_COLOR);
    return (fielded && (place.line != EMBED_NULL) && !export_same(place.line, label)) ? label : EMBED_NULL;
}

// The words of the choice `row` side by side from the left of `rect` into `words`. A word that the dialog does not
// offer has no width. Current comes first, as in Spine. The width of them all comes back
static int export_words_laid(const SkeletonviewCtx *args, Rect rect, unsigned int row, Rect *words)
{
    const int gap = export_scaled(args->work, R2D_SKELETONVIEW_GAP);
    int x = rect.x;
    for (unsigned int at = 0u; at < R2D_SKELETON_EXPORT_WORDS; at += 1u)
    {
        const unsigned int word = (at + REDDO2D_EXPORT_CURRENT) % R2D_SKELETON_EXPORT_WORDS;
        const char *const text = EMBED_CALL(r2d_skeleton_export.word, R2dSkeletonExportCfg, .at = row, .word = word);
        const int wide = (text != EMBED_NULL) ? export_word_width(args, text) : 0;
        words[word] = (Rect){x, rect.y, wide, (text != EMBED_NULL) ? rect.height : 0};
        x += (text != EMBED_NULL) ? (wide + gap) : 0;
    }
    return x - rect.x - gap;
}

// the width of the longest word of the choice `row`
static int export_choice_width(const SkeletonviewCtx *args, unsigned int row)
{
    int most = 0;
    for (unsigned int word = 0u; word < R2D_SKELETON_EXPORT_WORDS; word += 1u)
    {
        const char *const text = EMBED_CALL(r2d_skeleton_export.word, R2dSkeletonExportCfg, .at = row, .word = word);
        const int wide = (text != EMBED_NULL) ? export_word_width(args, text) : 0;
        most = (wide > most) ? wide : most;
    }
    return most;
}

// the width of the part of `row`, with no name before it
static int export_row_width(const SkeletonviewCtx *args, const ExportSizes *sizes, unsigned int row)
{
    const unsigned int form = export_form(row);
    if (form == R2D_SKELETON_EXPORT_CHOICE)
    {
        Rect words[R2D_SKELETON_EXPORT_WORDS];
        return (export_place(row).spread != 0u) ? export_words_laid(args, (Rect){0, 0, 0, sizes->high}, row, words)
                                                : export_choice_width(args, row);
    }
    if (form == R2D_SKELETON_EXPORT_NUMBER)
    {
        return sizes->field + (export_slides(args, row) ? (sizes->gap + sizes->track) : 0);
    }
    if (form == R2D_SKELETON_EXPORT_COLOR)
    {
        return sizes->color;
    }
    if (form == R2D_SKELETON_EXPORT_TEXT)
    {
        return sizes->text;
    }
    return export_word_width(args, EMBED_CALL(r2d_skeleton_export.label, R2dSkeletonExportCfg, .at = row));
}

// The settings on show laid from 0, 0 into `lines`, inside the width `width`. The head has the first row
static void export_lines_laid(const SkeletonviewCtx *args, const ExportSizes *sizes, int width, ExportLines *lines)
{
    unsigned int rows[R2D_SKELETON_EXPORT_SHOWN];
    const unsigned int count = export_rows(args, rows);
    const int start = sizes->label + sizes->gap;
    const char *line = EMBED_NULL;
    unsigned int group = 0u;
    int x = start;
    int y = 0;
    lines->rule = -1;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const R2dSkeletonExportPlace place = export_place(rows[at]);
        lines->rows[at] = (Rect){0, 0, 0, 0};
        if (place.foot != 0u)
        {
            continue;
        }
        const int ruled = export_ruled(args) && (place.group != group);
        // the rule stands in the middle of a row of its own
        y += ruled ? sizes->step : 0;
        lines->rule = ruled ? (y + (sizes->high / 2)) : lines->rule;
        group = place.group;
        const char *const inner = export_inner(args, rows[at]);
        const int named = (inner != EMBED_NULL) ? export_word_width(args, inner) : 0;
        const int wide = export_row_width(args, sizes, rows[at]);
        const int starts = !export_same(place.line, line);
        const int past = (x + named + wide) > width;
        y += (starts || past) ? sizes->step : 0;
        x = (starts || past) ? start : x;
        line = place.line;
        if (export_form(rows[at]) == R2D_SKELETON_EXPORT_OUTPUT)
        {
            lines->output = (Rect){x, y, width - x - sizes->high - sizes->gap, sizes->high};
            lines->browse = (Rect){width - sizes->high, y, sizes->high, sizes->high};
            continue;
        }
        lines->rows[at] = (Rect){x + named, y, wide, sizes->high};
        // the color has its picture beside its text
        const int beside = (export_form(rows[at]) == R2D_SKELETON_EXPORT_COLOR) ? (sizes->gap + sizes->high) : 0;
        x += named + wide + beside + sizes->gap;
    }
    lines->lines = (y / sizes->step) + 1;
}

// `rect` moved by the place of `by`. A part with no width stays at 0
static Rect export_moved(Rect rect, Rect by)
{
    return (rect.width > 0) ? (Rect){rect.x + by.x, rect.y + by.y, rect.width, rect.height} : (Rect){0, 0, 0, 0};
}

// 1 where the last task of the dialog has a refusal
static int export_refused(const R2dSkeletonExporterShown *exporter)
{
    return (exporter->refusal[0] != '\0') && (exporter->dialog == R2D_SKELETON_EXPORTER_EXPORTS);
}

// the formats from the top of `area` down, each group under its head
static void export_formats_laid(const ExportSizes *sizes, Rect area, Rect *formats)
{
    int y = area.y;
    for (unsigned int format = 0u; format < REDDO2D_FORMATS; format += 1u)
    {
        y += (s_export_heads[format] != EMBED_NULL) ? sizes->step : 0;
        const int named = EMBED_CALL(r2d_skeleton_export.format, R2dSkeletonExportCfg, .format = format) != EMBED_NULL;
        formats[format] = named ? (Rect){area.x, y, area.width, sizes->high} : (Rect){0, 0, 0, 0};
        y += named ? sizes->step : 0;
    }
}

// The buttons: Defaults and Preview at the right end of the line at `top` for a format of images, and the others in the
// foot `foot`. Save comes before Load. `opens` is the place of Open after export
static void export_buttons_laid(const SkeletonviewCtx *args, const ExportSizes *sizes, int top, Rect foot,
                                Rect *buttons, Rect *opens)
{
    const int across = sizes->button + sizes->gap;
    const int right = foot.x + foot.width - sizes->button;
    const int images = args->shown->exporter.settings->format >= REDDO2D_FORMAT_GIF;
    const Rect none = {0, 0, 0, 0};
    buttons[EXPORT_DEFAULTS] = images ? (Rect){right - across, top, sizes->button, sizes->high} : none;
    buttons[EXPORT_PREVIEW] = images ? (Rect){right, top, sizes->button, sizes->high} : none;
    buttons[EXPORT_SAVE] = (Rect){foot.x, foot.y, sizes->button, sizes->high};
    buttons[EXPORT_LOAD] = (Rect){foot.x + across, foot.y, sizes->button, sizes->high};
    buttons[EXPORT_RUN] = (Rect){right - across, foot.y, sizes->button, sizes->high};
    buttons[EXPORT_CANCEL] = (Rect){right, foot.y, sizes->button, sizes->high};
    *opens = (Rect){right - across - sizes->gap - opens->width, foot.y, opens->width, sizes->high};
}

void skeletonview_export_laid(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    Rect *const parts = args->laid_out->panes[R2D_SKELETON_PANE_EXPORT];
    const R2dSkeletonExporterShown *const exporter = &args->shown->exporter;
    ExportSizes sizes = export_sizes(work);
    const int width = export_scaled(work, EXPORT_WIDTH);
    const int formats = export_scaled(work, EXPORT_FORMATS);
    const int previewed =
        EMBED_CALL(skeletonview_export_preview_width, SkeletonviewCtx, .work = work, .shown = args->shown);
    const int least =
        EMBED_CALL(skeletonview_export_preview_height, SkeletonviewCtx, .work = work, .shown = args->shown);
    // the settings start past the formats and the line at their right
    const int inner = width - (2 * sizes.pad);
    const int over = formats + (2 * sizes.pad);
    ExportLines lines;
    export_lines_laid(args, &sizes, inner - over, &lines);
    const int listed = (int)REDDO2D_FORMATS + EXPORT_HEADS;
    // the warnings are a few, far inside an int
    const int under = (int)exporter->warnings_count + (export_refused(exporter) ? 1 : 0);
    const int rows = ((lines.lines > listed) ? lines.lines : listed) + 1 + under;
    // a low view takes lower rows, and thus the foot stays on show
    const int title = export_scaled(work, R2D_SKELETONVIEW_BAR) + (3 * sizes.pad);
    if (((rows * sizes.step) + title) > work->rect.height)
    {
        const int low = export_scaled(work, EXPORT_LEAST);
        const int step = (work->rect.height - title) / rows;
        sizes.step = (step > low) ? step : low;
        sizes.high = sizes.step - 2;
        export_lines_laid(args, &sizes, inner - over, &lines);
    }
    const int settled = (rows * sizes.step) + sizes.pad;
    const int beside = (previewed != 0) ? (previewed + sizes.pad) : 0;
    const Rect whole = EMBED_CALL(skeletonview_pane_framed, SkeletonviewCtx, .work = work, .shown = args->shown,
                                  .laid_out = args->laid_out, .at = R2D_SKELETON_PANE_EXPORT,
                                  .rect = {0, 0, width + beside, (settled > least) ? settled : least});
    // a narrow view leaves less room for the preview
    const Rect content = {whole.x, whole.y, (inner < whole.width) ? inner : whole.width, whole.height};
    const int left = whole.x + content.width + sizes.pad;
    EMBED_CALL(skeletonview_export_preview_laid, SkeletonviewCtx, .work = work, .shown = args->shown,
               .laid_out = args->laid_out,
               .rect = {left, whole.y, (previewed != 0) ? (whole.x + whole.width - left) : 0, whole.height});
    export_formats_laid(&sizes, (Rect){content.x, content.y, formats, content.height},
                        &parts[R2D_SKELETONVIEW_EXPORT_FORMAT]);
    const Rect settings = {content.x + over, content.y, 0, 0};
    // the foot stands at the end of the pane, over the refusal and the warnings
    const Rect foot = {content.x, content.y + content.height - ((1 + under) * sizes.step) + sizes.gap, content.width,
                       sizes.high};
    parts[R2D_SKELETONVIEW_EXPORT_OUTPUT] = export_moved(lines.output, settings);
    parts[R2D_SKELETONVIEW_EXPORT_BROWSE] = export_moved(lines.browse, settings);
    unsigned int shown[R2D_SKELETON_EXPORT_SHOWN];
    const unsigned int count = export_rows(args, shown);
    Rect opens = {0, 0, 0, 0};
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        parts[R2D_SKELETONVIEW_EXPORT_ROW + at] = export_moved(lines.rows[at], settings);
        opens.width = (export_place(shown[at]).foot != 0u) ? export_row_width(args, &sizes, shown[at]) : opens.width;
    }
    export_buttons_laid(args, &sizes, content.y + sizes.step, foot, &parts[R2D_SKELETONVIEW_EXPORT_BUTTON], &opens);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        Rect *const part = &parts[R2D_SKELETONVIEW_EXPORT_ROW + at];
        *part = (export_place(shown[at]).foot != 0u) ? opens : *part;
    }
    skeletonview_export_names_laid(args);
}

// the press on the button `at`
static void export_buttoned(const SkeletonviewCtx *args, unsigned int at)
{
    if (at == EXPORT_DEFAULTS)
    {
        EMBED_CALL(r2d_skeleton_exporter.defaulted, R2dSkeletonExporterCfg, .at = 0u);
    }
    else if (at == EXPORT_PREVIEW)
    {
        EMBED_CALL(r2d_skeleton_export_preview.turned, R2dSkeletonExportPreviewCfg, .at = 0u);
    }
    else if (at == EXPORT_CANCEL)
    {
        EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_EXPORT);
    }
    else if (at == EXPORT_RUN)
    {
        (void)EMBED_CALL(r2d_skeleton_exports.ran, R2dSkeletonEditorCfg, .key = args->shown->key);
    }
    else
    {
        (void)EMBED_CALL(r2d_skeleton_exporter.asked, R2dSkeletonExporterCfg,
                         .at = (at == EXPORT_LOAD) ? R2D_SKELETON_EXPORTER_LOAD : R2D_SKELETON_EXPORTER_SAVE);
    }
}

// The slider of the number whose part is `rect`, as skeletonview_slider_share takes it: the slider is the right half of
// a row
static Rect export_track(const WorkCfg *work, Rect rect)
{
    const ExportSizes sizes = export_sizes(work);
    return (Rect){rect.x + sizes.field + sizes.gap - sizes.track, rect.y, 2 * sizes.track, rect.height};
}

void skeletonview_export_slid(const SkeletonviewCtx *args)
{
    unsigned int rows[R2D_SKELETON_EXPORT_SHOWN];
    const unsigned int count = export_rows(args, rows);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (rows[at] == args->at)
        {
            const Rect rect = args->laid->panes[R2D_SKELETON_PANE_EXPORT][R2D_SKELETONVIEW_EXPORT_ROW + at];
            EMBED_CALL(r2d_skeleton_exporter.slid, R2dSkeletonExporterCfg, .at = args->at,
                       .share = skeletonview_slider_share(export_track(args->work, rect), args->work->x));
        }
    }
}

// the press on the choice `row` with its words on show in `rect`
static void export_word_pressed(const SkeletonviewCtx *args, Rect rect, unsigned int row)
{
    Rect words[R2D_SKELETON_EXPORT_WORDS];
    (void)export_words_laid(args, rect, row, words);
    for (unsigned int word = 0u; word < R2D_SKELETON_EXPORT_WORDS; word += 1u)
    {
        if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = words[word], .x = args->work->x,
                       .y = args->work->y))
        {
            EMBED_CALL(r2d_skeleton_exporter.chose, R2dSkeletonExporterCfg, .at = row, .word = word);
            skeletonview_export_names_started(args);
        }
    }
}

void skeletonview_setting_press(const SkeletonviewCtx *args)
{
    const unsigned int form = export_form(args->at);
    if (form == R2D_SKELETON_EXPORT_BUTTON)
    {
        EMBED_CALL(skeletonview_pack_turned, SkeletonviewCtx, .shown = args->shown, .at = 0u);
    }
    else if ((form == R2D_SKELETON_EXPORT_CHECK) || (form == R2D_SKELETON_EXPORT_CHOICE))
    {
        EMBED_CALL(r2d_skeleton_exporter.pressed, R2dSkeletonExporterCfg, .at = args->at);
    }
    else
    {
        EMBED_CALL(r2d_skeleton_field.opened, R2dSkeletonEditorCfg, .at = R2D_SKELETON_FIELD_EXPORT + args->at);
    }
}

// the press on the setting `at` of those on show
static void export_row_pressed(const SkeletonviewCtx *args, unsigned int at)
{
    unsigned int rows[R2D_SKELETON_EXPORT_SHOWN];
    if (at >= export_rows(args, rows))
    {
        return;
    }
    const Rect rect = args->laid->panes[R2D_SKELETON_PANE_EXPORT][R2D_SKELETONVIEW_EXPORT_ROW + at];
    const Rect track = export_track(args->work, rect);
    if (export_place(rows[at]).spread != 0u)
    {
        export_word_pressed(args, rect, rows[at]);
    }
    else if (export_slides(args, rows[at]) && (args->work->x >= (track.x + (track.width / 2))))
    {
        // a place in the view is a few thousand pixels, far inside a float
        EMBED_CALL(r2d_skeleton_export_preview.grabbed, R2dSkeletonExportPreviewCfg,
                   .at = R2D_SKELETON_EXPORT_PREVIEW_ROWS + rows[at], .x = (float)args->work->x,
                   .y = (float)args->work->y, .scale = 1.0f, .settings_read = args->shown->exporter.settings);
        EMBED_CALL(skeletonview_export_slid, SkeletonviewCtx, .work = args->work, .shown = args->shown,
                   .laid = args->laid, .at = rows[at]);
    }
    else
    {
        EMBED_CALL(skeletonview_setting_press, SkeletonviewCtx, .shown = args->shown, .at = rows[at]);
    }
}

unsigned int skeletonview_export_press(const SkeletonviewCtx *args)
{
    const unsigned int part = args->at;
    if (part >= R2D_SKELETONVIEW_EXPORT_NAME)
    {
        return EMBED_CALL(skeletonview_export_names_press, SkeletonviewCtx, .shown = args->shown,
                          .at = part - R2D_SKELETONVIEW_EXPORT_NAME);
    }
    if (part >= R2D_SKELETONVIEW_EXPORT_PREVIEW)
    {
        return EMBED_CALL(skeletonview_export_preview_press, SkeletonviewCtx, .work = args->work, .shown = args->shown,
                          .laid = args->laid, .at = part - R2D_SKELETONVIEW_EXPORT_PREVIEW);
    }
    if (part >= R2D_SKELETONVIEW_EXPORT_BUTTON)
    {
        export_buttoned(args, part - R2D_SKELETONVIEW_EXPORT_BUTTON);
        return WORK_TAKEN;
    }
    if (part == R2D_SKELETONVIEW_EXPORT_BROWSE)
    {
        (void)EMBED_CALL(r2d_skeleton_exporter.asked, R2dSkeletonExporterCfg, .at = R2D_SKELETON_EXPORTER_FOLDER);
        return WORK_TAKEN;
    }
    if (part == R2D_SKELETONVIEW_EXPORT_OUTPUT)
    {
        EMBED_CALL(r2d_skeleton_field.opened, R2dSkeletonEditorCfg,
                   .at = R2D_SKELETON_FIELD_EXPORT + R2D_SKELETON_EXPORTER_OUTPUT);
        return WORK_TAKEN;
    }
    if (part < R2D_SKELETONVIEW_EXPORT_ROW)
    {
        EMBED_CALL(r2d_skeleton_exporter.formatted, R2dSkeletonExporterCfg,
                   .at = part - R2D_SKELETONVIEW_EXPORT_FORMAT);
        return WORK_TAKEN;
    }
    export_row_pressed(args, part - R2D_SKELETONVIEW_EXPORT_ROW);
    return WORK_TAKEN;
}

void skeletonview_typed_draw(const SkeletonviewCtx *args)
{
    const R2dSkeletonEditorShown *const shown = args->shown;
    const int open = shown->field_open && (shown->field == args->at);
    EMBED_CALL(skeletonview_box_draw, SkeletonviewCtx, .work = args->work, .shown = shown, .rect = args->rect,
               .text = open ? shown->field_text : args->text,
               .length = open ? (unsigned long long)shown->field_length
                              : EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->text, .cap = REDDO2D_ART_PATH),
               .lit = open ? 1ULL : 0ULL);
}

void skeletonview_refusal_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const R2dSkeletonExporterShown *const exporter = &args->shown->exporter;
    const int gap = export_scaled(work, R2D_SKELETONVIEW_GAP);
    const Rect said = {args->rect.x, args->rect.y + args->rect.height + gap, args->rect.width, args->rect.height};
    if (exporter->dialog == args->at)
    {
        EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = said, .x = said.x,
                   .text = exporter->refusal,
                   .length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = exporter->refusal, .cap = PATH_MAX_LEN),
                   .color = work->palette->error);
    }
}

// `text` from the left of `rect` in `color`
static void export_text_draw(const WorkCfg *work, Rect rect, const char *text, Color color)
{
    EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = rect, .x = rect.x, .text = text,
               .length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = EXPORT_BYTES), .color = color);
}

void skeletonview_setting_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const R2dSkeletonExporterShown *const exporter = &args->shown->exporter;
    const unsigned int row = args->at;
    const Reddo2dExportSettings *const settings =
        (row >= R2D_SKELETON_EXPORT_SHOWN) ? exporter->packer : exporter->settings;
    const unsigned int form = export_form(row);
    if ((form == R2D_SKELETON_EXPORT_CHECK) || (form == R2D_SKELETON_EXPORT_BUTTON))
    {
        // the button is lit while its pane is open over the settings of this pane
        const int on =
            (form == R2D_SKELETON_EXPORT_BUTTON)
                ? (args->shown->panes.pane[R2D_SKELETON_PANE_PACK].open && (exporter->packs == 0u))
                : EMBED_CALL(r2d_skeleton_export.checked, R2dSkeletonExportCfg, .settings_read = settings, .at = row);
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = args->rect,
                   .text = EMBED_CALL(r2d_skeleton_export.label, R2dSkeletonExportCfg, .at = row),
                   .lit = on ? 1ULL : 0ULL);
        return;
    }
    char text[EXPORT_BYTES];
    EMBED_CALL(r2d_skeleton_export.text, R2dSkeletonExportCfg, .settings_read = settings, .at = row, .text_out = text,
               .room = EMBED_SIZEOF(text));
    if (form == R2D_SKELETON_EXPORT_CHOICE)
    {
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = args->rect, .text = text,
                   .lit = 1ULL);
        return;
    }
    EMBED_CALL(skeletonview_typed_draw, SkeletonviewCtx, .work = work, .shown = args->shown, .rect = args->rect,
               .text = text, .at = R2D_SKELETON_FIELD_EXPORT + row);
}

// the number `row` with its slider in `rect`
static void export_slider_draw(const SkeletonviewCtx *args, Rect rect, unsigned int row)
{
    const WorkCfg *const work = args->work;
    const R2dSkeletonExporterShown *const exporter = &args->shown->exporter;
    EMBED_CALL(skeletonview_setting_draw, SkeletonviewCtx, .work = work, .shown = args->shown,
               .rect = {rect.x, rect.y, export_scaled(work, EXPORT_FIELD), rect.height}, .at = row);
    const SkeletonviewSlider slider = {.rect = export_track(work, rect),
                                       .text = "",
                                       .share = EMBED_CALL(r2d_skeleton_export.share, R2dSkeletonExportCfg,
                                                           .settings_read = exporter->settings, .at = row),
                                       .held = exporter->preview.hold == (R2D_SKELETON_EXPORT_PREVIEW_ROWS + row)};
    skeletonview_slider_draw(work, &slider);
}

// the words of the choice `row` in `rect`, with its own word lit
static void export_words_draw(const SkeletonviewCtx *args, Rect rect, unsigned int row)
{
    Rect words[R2D_SKELETON_EXPORT_WORDS];
    (void)export_words_laid(args, rect, row, words);
    const unsigned int chosen = EMBED_CALL(r2d_skeleton_export.chosen, R2dSkeletonExportCfg,
                                           .settings_read = args->shown->exporter.settings, .at = row);
    for (unsigned int word = 0u; word < R2D_SKELETON_EXPORT_WORDS; word += 1u)
    {
        if (words[word].width > 0)
        {
            EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = args->work, .rect = words[word],
                       .text = EMBED_CALL(r2d_skeleton_export.word, R2dSkeletonExportCfg, .at = row, .word = word),
                       .lit = (word == chosen) ? 1ULL : 0ULL);
        }
    }
}

// the name `name` with a colon, with its end at the start of the settings at `x`
static void export_name_draw(const SkeletonviewCtx *args, int x, Rect row, const char *name)
{
    char text[EXPORT_BYTES];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&line, name);
    mmgr_line_ch(&line, ':');
    (void)mmgr_line_finish(&line);
    const int gap = export_scaled(args->work, R2D_SKELETONVIEW_GAP);
    const int pad = export_scaled(args->work, R2D_SKELETONVIEW_PAD);
    const int wide = export_word_width(args, text) - (2 * pad);
    export_text_draw(args->work, (Rect){x - gap - wide, row.y, wide + 1, row.height}, text, args->work->palette->text);
}

// the setting `row` in `rect`: the name before it, its value, and its note
static void export_row_draw(const SkeletonviewCtx *args, Rect rect, unsigned int row)
{
    const WorkCfg *const work = args->work;
    const Reddo2dExportSettings *const settings = args->shown->exporter.settings;
    const int gap = export_scaled(work, R2D_SKELETONVIEW_GAP);
    const char *const inner = export_inner(args, row);
    if (inner != EMBED_NULL)
    {
        const int named = export_word_width(args, inner);
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work,
                   .rect = {rect.x - named, rect.y, named, rect.height}, .text = inner, .lit = 0ULL);
    }
    if (export_place(row).spread != 0u)
    {
        export_words_draw(args, rect, row);
    }
    else if (export_slides(args, row))
    {
        export_slider_draw(args, rect, row);
    }
    else
    {
        EMBED_CALL(skeletonview_setting_draw, SkeletonviewCtx, .work = work, .shown = args->shown, .rect = rect,
                   .at = row);
    }
    const Rect beside = {rect.x + rect.width + gap, rect.y, rect.height, rect.height};
    if (export_form(row) == R2D_SKELETON_EXPORT_COLOR)
    {
        // the ground of a format is white where the settings have no color
        const Color color = (settings->has_background != 0u) ? settings->background : 0xffffffffu;
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = beside, .color = work->palette->line);
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
                   .rect = {beside.x + 1, beside.y + 1, beside.width - 2, beside.height - 2},
                   .color = color | 0xff000000u);
        return;
    }
    char note[EXPORT_BYTES];
    EMBED_CALL(r2d_skeleton_export.note, R2dSkeletonExportCfg, .settings_read = settings, .at = row, .text_out = note,
               .room = EMBED_SIZEOF(note));
    const Rect ground = args->laid->panes[R2D_SKELETON_PANE_EXPORT][0];
    export_text_draw(work, (Rect){beside.x, beside.y, ground.x + ground.width - beside.x, beside.height}, note,
                     work->palette->text_2);
}

// the settings on show at their places, with the name of each line at its first setting
static void export_rows_draw(const SkeletonviewCtx *args)
{
    const Rect *const parts = args->laid->panes[R2D_SKELETON_PANE_EXPORT];
    const R2dSkeletonExporterShown *const exporter = &args->shown->exporter;
    const Rect output = parts[R2D_SKELETONVIEW_EXPORT_OUTPUT];
    const int several =
        EMBED_CALL(reddo2d_export_settings.several, Reddo2dExportSettingsCfg, .settings_read = exporter->settings);
    const unsigned int kind = (exporter->settings->format <= REDDO2D_FORMAT_BINARY) ? 0u : (several ? 2u : 1u);
    unsigned int rows[R2D_SKELETON_EXPORT_SHOWN];
    const unsigned int count = export_rows(args, rows);
    const char *line = EMBED_NULL;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const R2dSkeletonExportPlace place = export_place(rows[at]);
        const int outputs = export_form(rows[at]) == R2D_SKELETON_EXPORT_OUTPUT;
        const Rect rect = outputs ? output : parts[R2D_SKELETONVIEW_EXPORT_ROW + at];
        const char *const label = outputs ? s_export_outputs[kind]
                                          : EMBED_CALL(r2d_skeleton_export.label, R2dSkeletonExportCfg, .at = rows[at]);
        if ((place.foot == 0u) && !export_same(place.line, line))
        {
            export_name_draw(args, output.x, rect, (place.line != EMBED_NULL) ? place.line : label);
        }
        line = place.line;
        if (!outputs)
        {
            export_row_draw(args, rect, rows[at]);
        }
    }
    EMBED_CALL(skeletonview_typed_draw, SkeletonviewCtx, .work = args->work, .shown = args->shown, .rect = output,
               .text = exporter->settings->output, .at = R2D_SKELETON_FIELD_EXPORT + R2D_SKELETON_EXPORTER_OUTPUT);
    EMBED_CALL(skeletonview_control_draw, SkeletonviewCtx, .work = args->work,
               .rect = parts[R2D_SKELETONVIEW_EXPORT_BROWSE], .text = "folder",
               .lit = (exporter->task == R2D_SKELETON_EXPORTER_FOLDER) ? 1ULL : 0ULL);
}

// the warnings of the last export, a row for each from the row `rect` down
static void export_warnings_draw(const SkeletonviewCtx *args, Rect rect)
{
    const WorkCfg *const work = args->work;
    const R2dSkeletonExporterShown *const exporter = &args->shown->exporter;
    const int gap = export_scaled(work, R2D_SKELETONVIEW_GAP);
    const char *at = exporter->warnings;
    for (unsigned int row = 0u; row < exporter->warnings_count; row += 1u)
    {
        const embed_word length =
            EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = at, .cap = EXPORT_WARNING_BYTES, .other = "\n");
        // a row is one of a few, far inside an int
        const Rect line = {rect.x, rect.y + ((int)row * (rect.height + gap)), rect.width, rect.height};
        EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = line, .x = line.x, .text = at,
                   .length = length, .color = work->palette->warning);
        // each warning of the text ends with a line end
        at += length + 1u;
    }
}

// the formats with their heads, the head of the settings, and the thin lines between the groups of the pane
static void export_formats_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const Rect *const parts = args->laid->panes[R2D_SKELETON_PANE_EXPORT];
    const unsigned int shown = args->shown->exporter.settings->format;
    const ExportSizes sizes = export_sizes(work);
    // the first format stands one row under the first head
    const Rect first = parts[R2D_SKELETONVIEW_EXPORT_FORMAT + REDDO2D_FORMAT_JSON];
    const int step = parts[R2D_SKELETONVIEW_EXPORT_FORMAT + REDDO2D_FORMAT_BINARY].y - first.y;
    const Rect output = parts[R2D_SKELETONVIEW_EXPORT_OUTPUT];
    const Rect browse = parts[R2D_SKELETONVIEW_EXPORT_BROWSE];
    const Rect save = parts[R2D_SKELETONVIEW_EXPORT_BUTTON + EXPORT_SAVE];
    const int left = output.x - sizes.gap - sizes.label;
    const int right = browse.x + browse.width;
    for (unsigned int format = 0u; format < REDDO2D_FORMATS; format += 1u)
    {
        const Rect rect = parts[R2D_SKELETONVIEW_EXPORT_FORMAT + format];
        const char *const name = EMBED_CALL(r2d_skeleton_export.format, R2dSkeletonExportCfg, .format = format);
        if (s_export_heads[format] != EMBED_NULL)
        {
            export_text_draw(work, (Rect){rect.x, rect.y - step, rect.width, rect.height}, s_export_heads[format],
                             palette->link);
        }
        if (name != EMBED_NULL)
        {
            EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = rect, .text = name,
                       .lit = (format == shown) ? 1ULL : 0ULL);
        }
    }
    export_text_draw(work, (Rect){left, first.y - step, right - left, first.height},
                     s_export_titles[(shown < REDDO2D_FORMATS) ? shown : 0u], palette->link);
    const int ends = save.y - sizes.gap;
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
               .rect = {left - sizes.pad, first.y - step, 1, ends - sizes.gap - (first.y - step)},
               .color = palette->line);
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = {first.x, ends, right - first.x, 1},
               .color = palette->line);
    // the rule stands in the middle of the row before the first setting of the format
    unsigned int rows[R2D_SKELETON_EXPORT_SHOWN];
    const unsigned int count = export_rows(args, rows);
    unsigned int at = 0u;
    while ((at < count) && (!export_ruled(args) || (export_place(rows[at]).group == 0u)))
    {
        at += 1u;
    }
    if (at < count)
    {
        const Rect row = parts[R2D_SKELETONVIEW_EXPORT_ROW + at];
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
                   .rect = {left, row.y - step + (row.height / 2), right - left, 1}, .color = palette->line);
    }
}

// the buttons, each of them lit while its task runs
static void export_buttons_draw(const SkeletonviewCtx *args)
{
    const Rect *const parts = args->laid->panes[R2D_SKELETON_PANE_EXPORT];
    const R2dSkeletonExporterShown *const exporter = &args->shown->exporter;
    static const unsigned int s_tasks[R2D_SKELETONVIEW_EXPORT_BUTTONS] = {
        R2D_SKELETON_EXPORTER_NONE, R2D_SKELETON_EXPORTER_NONE,   R2D_SKELETON_EXPORTER_LOAD,
        R2D_SKELETON_EXPORTER_SAVE, R2D_SKELETON_EXPORTER_EXPORT, R2D_SKELETON_EXPORTER_NONE};
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_EXPORT_BUTTONS; at += 1u)
    {
        if (parts[R2D_SKELETONVIEW_EXPORT_BUTTON + at].width == 0)
        {
            continue;
        }
        const int runs = (at == EXPORT_PREVIEW)
                             ? (exporter->preview.open != 0u)
                             : ((s_tasks[at] != R2D_SKELETON_EXPORTER_NONE) && (exporter->task == s_tasks[at]));
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = args->work,
                   .rect = parts[R2D_SKELETONVIEW_EXPORT_BUTTON + at], .text = s_export_buttons[at],
                   .lit = runs ? 1ULL : 0ULL);
    }
}

void skeletonview_export_draw(const SkeletonviewCtx *args)
{
    const Rect *const parts = args->laid->panes[R2D_SKELETON_PANE_EXPORT];
    const R2dSkeletonExporterShown *const exporter = &args->shown->exporter;
    export_formats_draw(args);
    export_rows_draw(args);
    export_buttons_draw(args);
    // the refusal has the row under the foot
    const Rect save = parts[R2D_SKELETONVIEW_EXPORT_BUTTON + EXPORT_SAVE];
    const Rect cancel = parts[R2D_SKELETONVIEW_EXPORT_BUTTON + EXPORT_CANCEL];
    const int gap = export_scaled(args->work, R2D_SKELETONVIEW_GAP);
    const Rect foot = {save.x, save.y, cancel.x + cancel.width - save.x, save.height};
    EMBED_CALL(skeletonview_refusal_draw, SkeletonviewCtx, .work = args->work, .shown = args->shown, .rect = foot,
               .at = R2D_SKELETON_EXPORTER_EXPORTS);
    const int under = export_refused(exporter) ? 2 : 1;
    export_warnings_draw(args, (Rect){foot.x, foot.y + (under * (foot.height + gap)), foot.width, foot.height});
    skeletonview_export_preview_draw(args);
    skeletonview_export_names_draw(args);
}
