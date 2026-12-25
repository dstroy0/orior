// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_export.h: the rows of the Export dialog over the settings of an export (export_settings.h). Each row has its
// label and its form, and each format shows its own rows. The calls hold no state (skeleton_export.c)
#ifndef R2D_SKELETON_EXPORT_H
#define R2D_SKELETON_EXPORT_H
#include "../../../includes/reddo/reddo2d/export_settings.h"

// The rows that one dialog shows at most. The rows of the settings of the texture packer start at that number in the
// table. Then the rows of the table at most
#define R2D_SKELETON_EXPORT_SHOWN 64u
#define R2D_SKELETON_EXPORT_ROWS 128u

// The forms of a row. A check turns at a press, and a choice goes to its next word. A number, a text and a color take
// typed text. So does a list of numbers or of texts, with a `,` between two of them. A button opens a pane
#define R2D_SKELETON_EXPORT_CHECK 0u
#define R2D_SKELETON_EXPORT_CHOICE 1u
#define R2D_SKELETON_EXPORT_NUMBER 2u
#define R2D_SKELETON_EXPORT_TEXT 3u
#define R2D_SKELETON_EXPORT_COLOR 4u
#define R2D_SKELETON_EXPORT_NUMBERS 5u
#define R2D_SKELETON_EXPORT_TEXTS 6u
#define R2D_SKELETON_EXPORT_BUTTON 7u

typedef struct R2dSkeletonExportCfg R2dSkeletonExportCfg;

// the name of the format `format` in the Export dialog, NULL for a format that no writer of r2d makes
const char *r2d_skeleton_export_format(const R2dSkeletonExportCfg *args);
// The rows that the settings `settings_read` show, as their places in the table, into `rows_out` of
// R2D_SKELETON_EXPORT_SHOWN. With `packer` at 1, the rows are those of the texture packer, and with 2 those of the
// Texture Packer dialog, which has one row more. The answer is their count
unsigned int r2d_skeleton_export_rows(const R2dSkeletonExportCfg *args);
// the label of the row `at`, and its form
const char *r2d_skeleton_export_label(const R2dSkeletonExportCfg *args);
unsigned int r2d_skeleton_export_form(const R2dSkeletonExportCfg *args);
// 1 where the check of the row `at` is on in `settings_read`
int r2d_skeleton_export_checked(const R2dSkeletonExportCfg *args);
// The value of the row `at` in `settings_read` as text into `text_out` of `room` bytes. A background that is not there
// is an empty text. A text past the room ends at the room
void r2d_skeleton_export_text(const R2dSkeletonExportCfg *args);
// the note beside the value of the row `at` in `settings_read`, as `Bicubic` beside a Smoothing of 11, into `text_out`
// of `room` bytes. A value with no note gives an empty text
void r2d_skeleton_export_note(const R2dSkeletonExportCfg *args);
// the check of the row `at` turned in `settings`, or its choice put to the next word. Another form changes nothing
void r2d_skeleton_export_pressed(const R2dSkeletonExportCfg *args);
// The `length` bytes at `text` put into the row `at` of `settings`. A number outside its range takes the end near it. A
// color is six or eight digits in base 16, and an empty text takes the background off. A list has
// REDDO2D_PACK_SCALES members at most. 1, or 0 for a text that the
// form does not take, which changes nothing
int r2d_skeleton_export_typed(const R2dSkeletonExportCfg *args);

struct R2dSkeletonExportCfg
{
    unsigned int format;
    unsigned int at;
    int packer;
    const Reddo2dExportSettings *settings_read;
    Reddo2dExportSettings *settings;
    unsigned int *rows_out;
    char *text_out;
    size_t room;
    const char *text;
    unsigned int length;
};

typedef struct
{
    const char *(*format)(const R2dSkeletonExportCfg *args);
    unsigned int (*rows)(const R2dSkeletonExportCfg *args);
    const char *(*label)(const R2dSkeletonExportCfg *args);
    unsigned int (*form)(const R2dSkeletonExportCfg *args);
    int (*checked)(const R2dSkeletonExportCfg *args);
    void (*text)(const R2dSkeletonExportCfg *args);
    void (*note)(const R2dSkeletonExportCfg *args);
    void (*pressed)(const R2dSkeletonExportCfg *args);
    int (*typed)(const R2dSkeletonExportCfg *args);
} R2dSkeletonExportNs;
EMBED_TABLE_LAYOUT(R2dSkeletonExportNs, format, rows, label, form, checked, text, note, pressed, typed);
EMBED_TABLE_STORAGE R2dSkeletonExportNs r2d_skeleton_export EMBED_UNUSED = {
    .format = r2d_skeleton_export_format,
    .rows = r2d_skeleton_export_rows,
    .label = r2d_skeleton_export_label,
    .form = r2d_skeleton_export_form,
    .checked = r2d_skeleton_export_checked,
    .text = r2d_skeleton_export_text,
    .note = r2d_skeleton_export_note,
    .pressed = r2d_skeleton_export_pressed,
    .typed = r2d_skeleton_export_typed,
};

#endif
