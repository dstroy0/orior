// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_export.h: the rows of the Export dialog over the settings of an export (export_settings.h). Each row has its
// label and its form, and each format shows its own rows. The calls hold no state (skeleton_export.c)
#ifndef R2D_SKELETON_EXPORT_H
#define R2D_SKELETON_EXPORT_H
#include "../../../includes/reddo/reddo2d/export_settings.h"

// The rows that one dialog shows at most. The rows of the settings of the texture packer start at that number in the
// table. Then the rows of the table at most
#define R2D_SKELETON_EXPORT_SHOWN 80u
#define R2D_SKELETON_EXPORT_ROWS 128u

// The forms of a row. A check turns at a press, and a choice goes to its next word. A number, a text and a color take
// typed text. So does a list of numbers or of texts, with a `,` between two of them. A button opens a pane. Last is the
// output of the export, a folder or a file
#define R2D_SKELETON_EXPORT_CHECK 0u
#define R2D_SKELETON_EXPORT_CHOICE 1u
#define R2D_SKELETON_EXPORT_NUMBER 2u
#define R2D_SKELETON_EXPORT_TEXT 3u
#define R2D_SKELETON_EXPORT_COLOR 4u
#define R2D_SKELETON_EXPORT_NUMBERS 5u
#define R2D_SKELETON_EXPORT_TEXTS 6u
#define R2D_SKELETON_EXPORT_BUTTON 7u
#define R2D_SKELETON_EXPORT_OUTPUT 8u

// The switches that no member of the settings has. The export crops, it fits a size, or it takes a range of the frames.
// Its ground is clear, or the translucent pixels of a GIF have a matte
#define R2D_SKELETON_EXPORT_CROPS 1u
#define R2D_SKELETON_EXPORT_FITS 2u
#define R2D_SKELETON_EXPORT_RANGES 3u
#define R2D_SKELETON_EXPORT_CLEARS 4u
#define R2D_SKELETON_EXPORT_MATTES 5u
// the words of a choice at most
#define R2D_SKELETON_EXPORT_WORDS REDDO2D_EXPORT_VERSIONS

// Where a row stands in the dialog. The rows with one `line` in turn stand side by side after that name, and a `line`
// of EMBED_NULL is a line of its own. `group` is 1 for the settings of one format, which stand under a rule. `spread`
// is 1 for a choice with each of its words on show, and `foot` for a row between the buttons of the foot. `derived` is
// one of the switches, or 0. `names` tells which names the text of the row is one of, R2D_SKELETON_EXPORT_ANIMATIONS or
// R2D_SKELETON_EXPORT_SKINS, and 0 for another text
#define R2D_SKELETON_EXPORT_ANIMATIONS 1u
#define R2D_SKELETON_EXPORT_SKINS 2u
typedef struct
{
    const char *line;
    unsigned int names;
    unsigned int group;
    unsigned int spread;
    unsigned int foot;
    unsigned int derived;
} R2dSkeletonExportPlace;

typedef struct R2dSkeletonExportCfg R2dSkeletonExportCfg;

// the name of the format `format` in the Export dialog, EMBED_NULL for a format that no writer of r2d makes
const char *r2d_skeleton_export_format(const R2dSkeletonExportCfg *args);
// The rows that the settings `settings_read` show, as their places in the table, into `rows_out` of
// R2D_SKELETON_EXPORT_SHOWN. With `packer` at 1, the rows are those of the texture packer, and with 2 those of the
// Texture Packer dialog, which has one row more. The answer is their count
unsigned int r2d_skeleton_export_rows(const R2dSkeletonExportCfg *args);
// the label of the row `at`, and its form
const char *r2d_skeleton_export_label(const R2dSkeletonExportCfg *args);
unsigned int r2d_skeleton_export_form(const R2dSkeletonExportCfg *args);
// the place of the row `at` in the dialog into `place_out`
void r2d_skeleton_export_placed(const R2dSkeletonExportCfg *args);
// The word `word` of the choice `at`, or EMBED_NULL for a word that the dialog does not offer. Then comes the word that
// the choice has in `settings_read`
const char *r2d_skeleton_export_word(const R2dSkeletonExportCfg *args);
unsigned int r2d_skeleton_export_chosen(const R2dSkeletonExportCfg *args);
// the choice `at` of `settings` put to its word `word`. A word that the dialog does not offer changes nothing
void r2d_skeleton_export_chose(const R2dSkeletonExportCfg *args);
// The place of the number `at` of `settings_read` on its slider, from 0 to 1, and -1 for a row with no slider. Then
// comes the number put at the place `share` of its slider
float r2d_skeleton_export_share(const R2dSkeletonExportCfg *args);
void r2d_skeleton_export_slid(const R2dSkeletonExportCfg *args);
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
    embed_word room;
    const char *text;
    unsigned int length;
    unsigned int word;
    float share;
    R2dSkeletonExportPlace *place_out;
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
    void (*placed)(const R2dSkeletonExportCfg *args);
    const char *(*word)(const R2dSkeletonExportCfg *args);
    unsigned int (*chosen)(const R2dSkeletonExportCfg *args);
    void (*chose)(const R2dSkeletonExportCfg *args);
    float (*share)(const R2dSkeletonExportCfg *args);
    void (*slid)(const R2dSkeletonExportCfg *args);
} R2dSkeletonExportNs;
EMBED_TABLE_LAYOUT(R2dSkeletonExportNs, format, rows, label, form, checked, text, note, pressed, typed, placed, word,
                   chosen, chose, share, slid);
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
    .placed = r2d_skeleton_export_placed,
    .word = r2d_skeleton_export_word,
    .chosen = r2d_skeleton_export_chosen,
    .chose = r2d_skeleton_export_chose,
    .share = r2d_skeleton_export_share,
    .slid = r2d_skeleton_export_slid,
};

#endif
