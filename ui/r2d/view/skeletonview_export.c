// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_export.c: the floating Export pane of the skeleton view (skeletonview_panes.c), as the Export dialog of
// Spine. Its first row has the formats, and its last rows have the output folder, then the buttons. Export and Cancel
// stand at the right, and Cancel closes the pane.
//
// The settings of the format stand between them in two columns. A press on a check turns it, and a press on a choice
// goes to its next word. A press on another setting opens its field. Some values have a note beside them. Export is lit
// while an export runs. A refusal of the last export shows under the buttons.
//
// Preview opens the preview panel at the right of the settings (skeletonview_export_preview.c), for a format of images.
//
// Pack Settings opens a pane of its own, with the settings of the texture packer in the same two columns
#include "skeletonview_internal.h"

#include "../skeleton/skeleton_export.h"

// The width of the pane, of the label of a setting, of a value with a note beside it, and of a button. They are in
// pixels of the page
#define EXPORT_WIDTH 640
#define EXPORT_NOTED 56
#define EXPORT_LABEL 120
#define EXPORT_BUTTON 84
#define EXPORT_COLUMNS 2u
// the bytes of a warning on show at most
#define EXPORT_WARNING_BYTES 512u
// the bytes of the value of a setting on show
#define EXPORT_BYTES 256u

static const char *const s_export_buttons[R2D_SKELETONVIEW_EXPORT_BUTTONS] = {"Defaults", "Preview", "Load",
                                                                              "Save",     "Export",  "Cancel"};
// the places of Preview, of Load, of Export and of Cancel among the buttons
#define EXPORT_PREVIEW 1u
#define EXPORT_LOAD 2u
#define EXPORT_RUN 4u
#define EXPORT_CANCEL 5u
// the output of a data format, of one file and of more files
static const char *const s_export_outputs[] = {"Output folder", "Output file", "Output prefix"};
static const char *const s_pack_buttons[R2D_SKELETONVIEW_PACK_BUTTONS] = {"Defaults", "Load", "Save"};

// the rows of the settings on show into `rows`, those of the texture packer where `packer` is 1, and their count
static unsigned int export_rows(const SkeletonviewCtx *args, int packer, unsigned int *rows)
{
    const R2dSkeletonExporterShown *const exporter = &args->shown->exporter;
    // the Texture Packer has the rows of the packer and its own
    const int own = (exporter->packs != 0u) ? 2 : 1;
    return EMBED_CALL(r2d_skeleton_export.rows, R2dSkeletonExportCfg,
                      .settings_read = packer ? exporter->packer : exporter->settings, .packer = packer ? own : 0,
                      .rows_out = rows);
}

// the rows of each column for `count` settings
static unsigned int export_height(unsigned int count)
{
    return (count + EXPORT_COLUMNS - 1u) / EXPORT_COLUMNS;
}

// the places of `count` settings into `rows` in two columns from the top of `content` down
static void export_rows_laid(const SkeletonviewCtx *args, Rect content, unsigned int count, Rect *rows)
{
    const WorkCfg *const work = args->work;
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    const int step = bar - gap;
    const int column = content.width / (int)EXPORT_COLUMNS;
    const unsigned int height = export_height(count);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        // a row and a column are one of a few, far inside an int
        const int down = (int)(at % height);
        const int over = (int)(at / height);
        rows[at] = (Rect){content.x + (over * column), content.y + (down * step), column - gap, step - gap};
    }
}

void skeletonview_export_laid(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    Rect *const parts = args->laid_out->panes[R2D_SKELETON_PANE_EXPORT];
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    const int width = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = EXPORT_WIDTH);
    const int label = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = EXPORT_LABEL);
    const int button = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = EXPORT_BUTTON);
    const int step = bar - gap;
    const int high = step - gap;
    unsigned int rows[R2D_SKELETON_EXPORT_SHOWN];
    const unsigned int count = export_rows(args, 0, rows);
    const unsigned int height = export_height(count);
    const unsigned int warnings = args->shown->exporter.warnings_count;
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
    const int previewed =
        EMBED_CALL(skeletonview_export_preview_width, SkeletonviewCtx, .work = work, .shown = args->shown);
    const int least =
        EMBED_CALL(skeletonview_export_preview_height, SkeletonviewCtx, .work = work, .shown = args->shown);
    // the settings are a few dozen and the warnings a few, far inside an int
    const int settled = ((int)height + 4 + (int)warnings) * step;
    const int beside = (previewed != 0) ? (previewed + pad) : 0;
    const Rect whole = EMBED_CALL(skeletonview_pane_framed, SkeletonviewCtx, .work = work, .shown = args->shown,
                                  .laid_out = args->laid_out, .at = R2D_SKELETON_PANE_EXPORT,
                                  .rect = {0, 0, width + beside, (settled > least) ? settled : least});
    // a narrow view leaves less room for the preview
    const int inner = width - (2 * pad);
    const Rect content = {whole.x, whole.y, (inner < whole.width) ? inner : whole.width, whole.height};
    const int left = whole.x + content.width + pad;
    EMBED_CALL(skeletonview_export_preview_laid, SkeletonviewCtx, .work = work, .shown = args->shown,
               .laid_out = args->laid_out,
               .rect = {left, whole.y, (previewed != 0) ? (whole.x + whole.width - left) : 0, whole.height});
    int named = 0;
    for (unsigned int format = 0u; format < REDDO2D_FORMATS; format += 1u)
    {
        named += (EMBED_CALL(r2d_skeleton_export.format, R2dSkeletonExportCfg, .format = format) != NULL) ? 1 : 0;
    }
    const int across = content.width / ((named != 0) ? named : 1);
    int x = content.x;
    for (unsigned int format = 0u; format < REDDO2D_FORMATS; format += 1u)
    {
        if (EMBED_CALL(r2d_skeleton_export.format, R2dSkeletonExportCfg, .format = format) != NULL)
        {
            parts[R2D_SKELETONVIEW_EXPORT_FORMAT + format] = (Rect){x, content.y, across - gap, high};
            x += across;
        }
    }
    const int top = content.y + step;
    export_rows_laid(args, (Rect){content.x, top, content.width, content.height}, count,
                     &parts[R2D_SKELETONVIEW_EXPORT_ROW]);
    const int foot = top + ((int)height * step);
    parts[R2D_SKELETONVIEW_EXPORT_OUTPUT] = (Rect){content.x + label, foot, content.width - label - high - gap, high};
    parts[R2D_SKELETONVIEW_EXPORT_BROWSE] = (Rect){content.x + content.width - high, foot, high, high};
    // Export and Cancel stand at the right, and the other buttons at the left. A data format has no preview
    const int images = args->shown->exporter.settings->format >= REDDO2D_FORMAT_GIF;
    int next = content.x;
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_EXPORT_BUTTONS; at += 1u)
    {
        const int last = at >= EXPORT_RUN;
        const int shows = (at != EXPORT_PREVIEW) || images;
        // the buttons from this one to the end are two at most
        const int right =
            content.x + content.width + gap - ((int)(R2D_SKELETONVIEW_EXPORT_BUTTONS - at) * (button + gap));
        parts[R2D_SKELETONVIEW_EXPORT_BUTTON + at] =
            shows ? (Rect){last ? right : next, foot + step, button, high} : (Rect){0, 0, 0, 0};
        next += shows ? (button + gap) : 0;
    }
}

// the press on the button `at`
static void export_buttoned(const SkeletonviewCtx *args, unsigned int at)
{
    if (at == 0u)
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

// the press on the setting `at` of those on show, of the texture packer where `packer` is 1
static void export_row_pressed(const SkeletonviewCtx *args, int packer, unsigned int at)
{
    unsigned int rows[R2D_SKELETON_EXPORT_SHOWN];
    if (at >= export_rows(args, packer, rows))
    {
        return;
    }
    const unsigned int form = EMBED_CALL(r2d_skeleton_export.form, R2dSkeletonExportCfg, .at = rows[at]);
    if (form == R2D_SKELETON_EXPORT_BUTTON)
    {
        EMBED_CALL(skeletonview_pack_turned, SkeletonviewCtx, .shown = args->shown, .at = 0u);
    }
    else if ((form == R2D_SKELETON_EXPORT_CHECK) || (form == R2D_SKELETON_EXPORT_CHOICE))
    {
        EMBED_CALL(r2d_skeleton_exporter.pressed, R2dSkeletonExporterCfg, .at = rows[at]);
    }
    else
    {
        EMBED_CALL(r2d_skeleton_field.opened, R2dSkeletonEditorCfg, .at = R2D_SKELETON_FIELD_EXPORT + rows[at]);
    }
}

unsigned int skeletonview_export_press(const SkeletonviewCtx *args)
{
    const unsigned int part = args->at;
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
    export_row_pressed(args, 0, part - R2D_SKELETONVIEW_EXPORT_ROW);
    return WORK_TAKEN;
}

void skeletonview_pack_turned(const SkeletonviewCtx *args)
{
    const int open = args->shown->panes.pane[R2D_SKELETON_PANE_PACK].open;
    const int own = args->shown->exporter.packs == args->at;
    EMBED_CALL(r2d_skeleton_exporter.packing, R2dSkeletonExporterCfg, .at = args->at);
    if (open && !own)
    {
        EMBED_CALL(r2d_skeleton_panes.raised, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_PACK);
        return;
    }
    EMBED_CALL(r2d_skeleton_panes.turned, R2dSkeletonEditorCfg, .at = R2D_SKELETON_PANE_PACK);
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
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    const Rect said = {args->rect.x, args->rect.y + args->rect.height + gap, args->rect.width, args->rect.height};
    if (exporter->dialog == args->at)
    {
        EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = said, .x = said.x,
                   .text = exporter->refusal,
                   .length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = exporter->refusal, .cap = PATH_MAX_LEN),
                   .color = work->palette->error);
    }
}

// the setting `row` of the table in `rect`: its label, its value beside it, and the note of the value where it has one
static void export_row_draw(const SkeletonviewCtx *args, Rect rect, unsigned int row)
{
    const WorkCfg *const work = args->work;
    const R2dSkeletonExporterShown *const exporter = &args->shown->exporter;
    const Reddo2dExportSettings *const settings =
        (row >= R2D_SKELETON_EXPORT_SHOWN) ? exporter->packer : exporter->settings;
    const char *const label = EMBED_CALL(r2d_skeleton_export.label, R2dSkeletonExportCfg, .at = row);
    const unsigned int form = EMBED_CALL(r2d_skeleton_export.form, R2dSkeletonExportCfg, .at = row);
    const int across = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = EXPORT_LABEL);
    char note[EXPORT_BYTES];
    EMBED_CALL(r2d_skeleton_export.note, R2dSkeletonExportCfg, .settings_read = settings, .at = row, .text_out = note,
               .room = sizeof(note));
    if ((form == R2D_SKELETON_EXPORT_CHECK) || (form == R2D_SKELETON_EXPORT_BUTTON))
    {
        // the button is lit while its pane is open over the settings of this pane
        const int on =
            (form == R2D_SKELETON_EXPORT_BUTTON)
                ? (args->shown->panes.pane[R2D_SKELETON_PANE_PACK].open && (exporter->packs == 0u))
                : EMBED_CALL(r2d_skeleton_export.checked, R2dSkeletonExportCfg, .settings_read = settings, .at = row);
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = rect, .text = label,
                   .lit = on ? 1ULL : 0ULL);
        EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = rect, .x = rect.x + across, .text = note,
                   .length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = note, .cap = sizeof(note)),
                   .color = work->palette->text_2);
        return;
    }
    char text[EXPORT_BYTES];
    EMBED_CALL(r2d_skeleton_export.text, R2dSkeletonExportCfg, .settings_read = settings, .at = row, .text_out = text,
               .room = sizeof(text));
    const int noted = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = EXPORT_NOTED);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    const Rect name = {rect.x, rect.y, across, rect.height};
    const Rect value = {rect.x + across, rect.y, (note[0] != '\0') ? noted : (rect.width - across), rect.height};
    if (note[0] != '\0')
    {
        const int left = value.x + value.width + gap;
        const Rect beside = {left, rect.y, rect.x + rect.width - left, rect.height};
        EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = beside, .x = left, .text = note,
                   .length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = note, .cap = sizeof(note)),
                   .color = work->palette->text_2);
    }
    EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = name, .text = label, .lit = 0ULL);
    if (form == R2D_SKELETON_EXPORT_CHOICE)
    {
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = value, .text = text, .lit = 1ULL);
        return;
    }
    EMBED_CALL(skeletonview_typed_draw, SkeletonviewCtx, .work = work, .shown = args->shown, .rect = value,
               .text = text, .at = R2D_SKELETON_FIELD_EXPORT + row);
}

// the settings on show at their places `rects`, those of the texture packer where `packer` is 1
static void export_rows_draw(const SkeletonviewCtx *args, int packer, const Rect *rects)
{
    unsigned int rows[R2D_SKELETON_EXPORT_SHOWN];
    const unsigned int count = export_rows(args, packer, rows);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        export_row_draw(args, rects[at], rows[at]);
    }
}

// the warnings of the last export, a row for each from the row `rect` down
static void export_warnings_draw(const SkeletonviewCtx *args, Rect rect)
{
    const WorkCfg *const work = args->work;
    const R2dSkeletonExporterShown *const exporter = &args->shown->exporter;
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    const char *at = exporter->warnings;
    for (unsigned int row = 0u; row < exporter->warnings_count; row += 1u)
    {
        const size_t length =
            EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = at, .cap = EXPORT_WARNING_BYTES, .other = "\n");
        // a row is one of a few, far inside an int
        const Rect line = {rect.x, rect.y + ((int)row * (rect.height + gap)), rect.width, rect.height};
        EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = line, .x = line.x, .text = at,
                   .length = length, .color = work->palette->warning);
        // each warning of the text ends with a line end
        at += length + 1u;
    }
}

void skeletonview_export_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Rect *const parts = args->laid->panes[R2D_SKELETON_PANE_EXPORT];
    const R2dSkeletonExporterShown *const exporter = &args->shown->exporter;
    for (unsigned int format = 0u; format < REDDO2D_FORMATS; format += 1u)
    {
        const char *const name = EMBED_CALL(r2d_skeleton_export.format, R2dSkeletonExportCfg, .format = format);
        if (name != NULL)
        {
            EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work,
                       .rect = parts[R2D_SKELETONVIEW_EXPORT_FORMAT + format], .text = name,
                       .lit = (format == exporter->settings->format) ? 1ULL : 0ULL);
        }
    }
    export_rows_draw(args, 0, &parts[R2D_SKELETONVIEW_EXPORT_ROW]);
    const Rect output = parts[R2D_SKELETONVIEW_EXPORT_OUTPUT];
    const int label = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = EXPORT_LABEL);
    const int several =
        EMBED_CALL(reddo2d_export_settings.several, Reddo2dExportSettingsCfg, .settings_read = exporter->settings);
    const unsigned int kind = (exporter->settings->format <= REDDO2D_FORMAT_BINARY) ? 0u : (several ? 2u : 1u);
    EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work,
               .rect = (Rect){output.x - label, output.y, label, output.height}, .text = s_export_outputs[kind],
               .lit = 0ULL);
    EMBED_CALL(skeletonview_typed_draw, SkeletonviewCtx, .work = work, .shown = args->shown, .rect = output,
               .text = exporter->settings->output, .at = R2D_SKELETON_FIELD_EXPORT + R2D_SKELETON_EXPORTER_OUTPUT);
    EMBED_CALL(skeletonview_control_draw, SkeletonviewCtx, .work = work, .rect = parts[R2D_SKELETONVIEW_EXPORT_BROWSE],
               .text = "folder", .lit = (exporter->task == R2D_SKELETON_EXPORTER_FOLDER) ? 1ULL : 0ULL);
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
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work,
                   .rect = parts[R2D_SKELETONVIEW_EXPORT_BUTTON + at], .text = s_export_buttons[at],
                   .lit = runs ? 1ULL : 0ULL);
    }
    // the refusal has the row under the buttons
    const Rect button = parts[R2D_SKELETONVIEW_EXPORT_BUTTON];
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    const Rect browse = parts[R2D_SKELETONVIEW_EXPORT_BROWSE];
    const Rect said = {button.x, button.y + button.height + gap, browse.x + browse.width - button.x, button.height};
    EMBED_CALL(skeletonview_refusal_draw, SkeletonviewCtx, .work = work, .shown = args->shown,
               .rect = (Rect){button.x, button.y, said.width, button.height}, .at = R2D_SKELETON_EXPORTER_EXPORTS);
    const int refused = (exporter->refusal[0] != '\0') && (exporter->dialog == R2D_SKELETON_EXPORTER_EXPORTS);
    export_warnings_draw(args, (Rect){said.x, said.y + (refused ? (said.height + gap) : 0), said.width, said.height});
    skeletonview_export_preview_draw(args);
}

void skeletonview_pack_laid(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    Rect *const parts = args->laid_out->panes[R2D_SKELETON_PANE_PACK];
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    const int width = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = EXPORT_WIDTH);
    const int button = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = EXPORT_BUTTON);
    const int step = bar - gap;
    unsigned int rows[R2D_SKELETON_EXPORT_SHOWN];
    const unsigned int count = export_rows(args, 1, rows);
    // the settings are a few dozen, far inside an int
    const int height = (int)export_height(count) * step;
    const Rect content = EMBED_CALL(skeletonview_pane_framed, SkeletonviewCtx, .work = work, .shown = args->shown,
                                    .laid_out = args->laid_out, .at = R2D_SKELETON_PANE_PACK,
                                    .rect = {0, 0, width, height + (2 * step)});
    export_rows_laid(args, content, count, &parts[R2D_SKELETONVIEW_PACK_ROW]);
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_PACK_BUTTONS; at += 1u)
    {
        parts[R2D_SKELETONVIEW_PACK_DEFAULTS + at] =
            (Rect){content.x + ((int)at * (button + gap)), content.y + height, button, step - gap};
    }
}

unsigned int skeletonview_pack_press(const SkeletonviewCtx *args)
{
    if (args->at == R2D_SKELETONVIEW_PACK_DEFAULTS)
    {
        EMBED_CALL(r2d_skeleton_exporter.defaulted, R2dSkeletonExporterCfg, .at = R2D_SKELETON_EXPORT_SHOWN);
        return WORK_TAKEN;
    }
    if (args->at > R2D_SKELETONVIEW_PACK_DEFAULTS)
    {
        const int loads = args->at == (R2D_SKELETONVIEW_PACK_DEFAULTS + 1u);
        (void)EMBED_CALL(r2d_skeleton_exporter.asked, R2dSkeletonExporterCfg,
                         .at = loads ? R2D_SKELETON_EXPORTER_PACK_LOAD : R2D_SKELETON_EXPORTER_PACK_SAVE);
        return WORK_TAKEN;
    }
    export_row_pressed(args, 1, args->at - R2D_SKELETONVIEW_PACK_ROW);
    return WORK_TAKEN;
}

void skeletonview_pack_draw(const SkeletonviewCtx *args)
{
    const Rect *const parts = args->laid->panes[R2D_SKELETON_PANE_PACK];
    export_rows_draw(args, 1, &parts[R2D_SKELETONVIEW_PACK_ROW]);
    static const unsigned int s_tasks[R2D_SKELETONVIEW_PACK_BUTTONS] = {
        R2D_SKELETON_EXPORTER_NONE, R2D_SKELETON_EXPORTER_PACK_LOAD, R2D_SKELETON_EXPORTER_PACK_SAVE};
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_PACK_BUTTONS; at += 1u)
    {
        const int runs = (at != 0u) && (args->shown->exporter.task == s_tasks[at]);
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = args->work,
                   .rect = parts[R2D_SKELETONVIEW_PACK_DEFAULTS + at], .text = s_pack_buttons[at],
                   .lit = runs ? 1ULL : 0ULL);
    }
    const Rect first = parts[R2D_SKELETONVIEW_PACK_DEFAULTS];
    const Rect ground = parts[0];
    EMBED_CALL(skeletonview_refusal_draw, SkeletonviewCtx, .work = args->work, .shown = args->shown,
               .rect = (Rect){first.x, first.y, ground.x + ground.width - first.x, first.height},
               .at = R2D_SKELETON_EXPORTER_SETTINGS);
}
