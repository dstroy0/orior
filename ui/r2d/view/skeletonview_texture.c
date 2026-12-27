// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_texture.c: the floating Texture Packer, Texture Unpacker and Import PSD panes of the skeleton view, as
// the dialogs of Spine (skeletonview_panes.c). A row has a label, a field, and a button that opens a picker of the
// system.
//
// The packer takes a folder of images, the folder of the output and the name of the atlas. Its foot has Settings, which
// opens the Pack Settings pane over the settings of this packer, and Pack. The unpacker takes the file of an atlas and
// the folder of the output. Its foot has the check Unpremultiply alpha, and Unpack. A refusal shows under the foot.
//
// Import PSD takes the file, the scale and the padding. Its foot has two checks on each row, and Import. With New
// project off, the import goes into the open skeleton, and Replace attachments counts
#include "skeletonview_internal.h"

// the width of the pane, of the label of a row and of a button of the foot, in pixels of the page
#define TEXTURE_WIDTH 420
#define TEXTURE_LABEL 110
#define TEXTURE_OPTION 150
#define TEXTURE_BUTTON 84

// a row: its label, its text and the task of its picker, R2D_SKELETON_EXPORTER_NONE for a row with no picker
typedef struct
{
    const char *label;
    unsigned int text;
    unsigned int task;
} TextureRow;

// a pane: its rows and their count, the options of its foot, its button, the task of the button and its dialog
typedef struct
{
    TextureRow rows[R2D_SKELETONVIEW_TEXTURE_ROWS];
    unsigned int count;
    const char *options[R2D_SKELETONVIEW_TEXTURE_OPTIONS];
    const char *button;
    unsigned int task;
    unsigned int dialog;
} TexturePane;

static const TexturePane s_packer_pane = {
    {{"Input folder", R2D_SKELETON_EXPORTER_INPUT, R2D_SKELETON_EXPORTER_PACK_INPUT},
     {"Output folder", R2D_SKELETON_EXPORTER_PACKED, R2D_SKELETON_EXPORTER_PACK_OUTPUT},
     {"Atlas name", R2D_SKELETON_EXPORTER_NAME, R2D_SKELETON_EXPORTER_NONE}},
    3u,
    {"Settings"},
    "Pack",
    R2D_SKELETON_EXPORTER_PACK,
    R2D_SKELETON_EXPORTER_PACKS};

static const TexturePane s_unpacker_pane = {
    {{"Atlas file", R2D_SKELETON_EXPORTER_ATLAS, R2D_SKELETON_EXPORTER_UNPACK_ATLAS},
     {"Output folder", R2D_SKELETON_EXPORTER_UNPACKED, R2D_SKELETON_EXPORTER_UNPACK_OUTPUT}},
    2u,
    {"Unpremultiply alpha"},
    "Unpack",
    R2D_SKELETON_EXPORTER_UNPACK,
    R2D_SKELETON_EXPORTER_UNPACKS};

static const TexturePane s_psd_pane = {
    {{"PSD file", R2D_SKELETON_EXPORTER_PSD_PATH, R2D_SKELETON_EXPORTER_PSD_FILE},
     {"Scale", R2D_SKELETON_EXPORTER_PSD_SCALE, R2D_SKELETON_EXPORTER_NONE},
     {"Padding", R2D_SKELETON_EXPORTER_PSD_PAD, R2D_SKELETON_EXPORTER_NONE}},
    3u,
    {"Trim whitespace", "Ignore hidden layers", "New project", "Replace attachments", "Delete previous PNG files"},
    "Import",
    R2D_SKELETON_EXPORTER_PSD,
    R2D_SKELETON_EXPORTER_PSDS};

// the rows of the foot of the pane `own`, with two options on each
static int texture_foot(const TexturePane *own)
{
    unsigned int options = 0u;
    while ((options < R2D_SKELETONVIEW_TEXTURE_OPTIONS) && (own->options[options] != EMBED_NULL))
    {
        options += 1u;
    }
    // the options are a few, far inside an int
    return (int)((options + 1u) / 2u);
}

// the record of the pane `pane`
static const TexturePane *texture_pane(unsigned int pane)
{
    return (pane == R2D_SKELETON_PANE_PACKER) ? &s_packer_pane
           : (pane == R2D_SKELETON_PANE_PSD)  ? &s_psd_pane
                                              : &s_unpacker_pane;
}

// the content of the pane `pane` laid out
static void texture_laid(const SkeletonviewCtx *args, unsigned int pane)
{
    const WorkCfg *const work = args->work;
    const TexturePane *const own = texture_pane(pane);
    Rect *const parts = args->laid_out->panes[pane];
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    const int width = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = TEXTURE_WIDTH);
    const int label = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = TEXTURE_LABEL);
    const int option = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = TEXTURE_OPTION);
    const int button = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = TEXTURE_BUTTON);
    const int step = bar - gap;
    const int high = step - gap;
    // the rows are a few, far inside an int. The foot and the refusal have a row each
    const Rect content = EMBED_CALL(skeletonview_pane_framed, SkeletonviewCtx, .work = work, .shown = args->shown,
                                    .laid_out = args->laid_out, .at = pane,
                                    .rect = {0, 0, width, ((int)own->count + texture_foot(own) + 1) * step});
    for (unsigned int row = 0u; row < own->count; row += 1u)
    {
        const int y = content.y + ((int)row * step);
        const int picks = own->rows[row].task != R2D_SKELETON_EXPORTER_NONE;
        parts[R2D_SKELETONVIEW_TEXTURE_ROW + row] =
            (Rect){content.x + label, y, content.width - label - high - gap, high};
        parts[R2D_SKELETONVIEW_TEXTURE_BROWSE + row] =
            (Rect){content.x + content.width - high, y, picks ? high : 0, picks ? high : 0};
    }
    const int foot = content.y + ((int)own->count * step);
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_TEXTURE_OPTIONS; at += 1u)
    {
        const int has = own->options[at] != EMBED_NULL;
        parts[R2D_SKELETONVIEW_TEXTURE_OPTION + at] =
            (Rect){content.x + ((int)(at % 2u) * option), foot + ((int)(at / 2u) * step), has ? (option - gap) : 0,
                   has ? high : 0};
    }
    parts[R2D_SKELETONVIEW_TEXTURE_RUN] =
        (Rect){content.x + content.width - button, foot + ((texture_foot(own) - 1) * step), button, high};
}

// the press on the part of the pane `pane`
static unsigned int texture_press(const SkeletonviewCtx *args, unsigned int pane)
{
    const TexturePane *const own = texture_pane(pane);
    const unsigned int part = args->at;
    if (part == R2D_SKELETONVIEW_TEXTURE_RUN)
    {
        (void)EMBED_CALL(r2d_skeleton_exporter.asked, R2dSkeletonExporterCfg, .at = own->task);
    }
    else if ((part == R2D_SKELETONVIEW_TEXTURE_OPTION) && (pane == R2D_SKELETON_PANE_PACKER))
    {
        EMBED_CALL(skeletonview_pack_turned, SkeletonviewCtx, .shown = args->shown, .at = 1u);
    }
    else if ((part >= R2D_SKELETONVIEW_TEXTURE_OPTION) && (pane == R2D_SKELETON_PANE_PSD))
    {
        EMBED_CALL(r2d_skeleton_exporter.checked, R2dSkeletonExporterCfg, .at = part - R2D_SKELETONVIEW_TEXTURE_OPTION);
    }
    else if (part == R2D_SKELETONVIEW_TEXTURE_OPTION)
    {
        EMBED_CALL(r2d_skeleton_exporter.straightened, R2dSkeletonExporterCfg, .at = 0u);
    }
    else if (part >= R2D_SKELETONVIEW_TEXTURE_BROWSE)
    {
        (void)EMBED_CALL(r2d_skeleton_exporter.asked, R2dSkeletonExporterCfg,
                         .at = own->rows[part - R2D_SKELETONVIEW_TEXTURE_BROWSE].task);
    }
    else
    {
        EMBED_CALL(r2d_skeleton_field.opened, R2dSkeletonEditorCfg,
                   .at = R2D_SKELETON_FIELD_EXPORT + own->rows[part - R2D_SKELETONVIEW_TEXTURE_ROW].text);
    }
    return WORK_TAKEN;
}

static void texture_draw(const SkeletonviewCtx *args, unsigned int pane)
{
    const WorkCfg *const work = args->work;
    const TexturePane *const own = texture_pane(pane);
    const Rect *const parts = args->laid->panes[pane];
    const R2dSkeletonExporterShown *const exporter = &args->shown->exporter;
    const int label = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = TEXTURE_LABEL);
    for (unsigned int row = 0u; row < own->count; row += 1u)
    {
        const TextureRow *const entry = &own->rows[row];
        const Rect field = parts[R2D_SKELETONVIEW_TEXTURE_ROW + row];
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work,
                   .rect = (Rect){field.x - label, field.y, label, field.height}, .text = entry->label, .lit = 0ULL);
        EMBED_CALL(skeletonview_typed_draw, SkeletonviewCtx, .work = work, .shown = args->shown, .rect = field,
                   .text = exporter->texts[entry->text - R2D_SKELETON_EXPORTER_INPUT],
                   .at = R2D_SKELETON_FIELD_EXPORT + entry->text);
        if (entry->task != R2D_SKELETON_EXPORTER_NONE)
        {
            EMBED_CALL(skeletonview_control_draw, SkeletonviewCtx, .work = work,
                       .rect = parts[R2D_SKELETONVIEW_TEXTURE_BROWSE + row], .text = "folder",
                       .lit = (exporter->task == entry->task) ? 1ULL : 0ULL);
        }
    }
    const int set = args->shown->panes.pane[R2D_SKELETON_PANE_PACK].open && (exporter->packs == 1u);
    const int psd = pane == R2D_SKELETON_PANE_PSD;
    const int first = (pane == R2D_SKELETON_PANE_PACKER) ? set : (exporter->straight != 0u);
    const int on[R2D_SKELETONVIEW_TEXTURE_OPTIONS] = {psd ? (exporter->psd.trim != 0u) : first,
                                                      exporter->psd.hidden != 0u, exporter->psd.into == 0u,
                                                      exporter->psd.replace != 0u, exporter->psd.clears != 0u};
    for (unsigned int at = 0u; (at < R2D_SKELETONVIEW_TEXTURE_OPTIONS) && (own->options[at] != EMBED_NULL); at += 1u)
    {
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work,
                   .rect = parts[R2D_SKELETONVIEW_TEXTURE_OPTION + at], .text = own->options[at],
                   .lit = on[at] ? 1ULL : 0ULL);
    }
    const Rect run = parts[R2D_SKELETONVIEW_TEXTURE_RUN];
    EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = run, .text = own->button,
               .lit = (exporter->task == own->task) ? 1ULL : 0ULL);
    const Rect option = parts[R2D_SKELETONVIEW_TEXTURE_OPTION];
    EMBED_CALL(skeletonview_refusal_draw, SkeletonviewCtx, .work = work, .shown = args->shown, .at = own->dialog,
               .rect = (Rect){option.x, run.y, run.x + run.width - option.x, option.height});
}

void skeletonview_packer_laid(const SkeletonviewCtx *args)
{
    texture_laid(args, R2D_SKELETON_PANE_PACKER);
}

unsigned int skeletonview_packer_press(const SkeletonviewCtx *args)
{
    return texture_press(args, R2D_SKELETON_PANE_PACKER);
}

void skeletonview_packer_draw(const SkeletonviewCtx *args)
{
    texture_draw(args, R2D_SKELETON_PANE_PACKER);
}

void skeletonview_unpacker_laid(const SkeletonviewCtx *args)
{
    texture_laid(args, R2D_SKELETON_PANE_UNPACKER);
}

unsigned int skeletonview_unpacker_press(const SkeletonviewCtx *args)
{
    return texture_press(args, R2D_SKELETON_PANE_UNPACKER);
}

void skeletonview_unpacker_draw(const SkeletonviewCtx *args)
{
    texture_draw(args, R2D_SKELETON_PANE_UNPACKER);
}

void skeletonview_psd_laid(const SkeletonviewCtx *args)
{
    texture_laid(args, R2D_SKELETON_PANE_PSD);
}

unsigned int skeletonview_psd_press(const SkeletonviewCtx *args)
{
    return texture_press(args, R2D_SKELETON_PANE_PSD);
}

void skeletonview_psd_draw(const SkeletonviewCtx *args)
{
    texture_draw(args, R2D_SKELETON_PANE_PSD);
}
