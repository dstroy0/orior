// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_export_internal.h: a row of the tables of the Export dialog. The rows of the dialog are in
// skeleton_export_rows.c. Those of the texture packer are in skeleton_export_pack.c, and they start at
// R2D_SKELETON_EXPORT_SHOWN
#ifndef R2D_SKELETON_EXPORT_INTERNAL_H
#define R2D_SKELETON_EXPORT_INTERNAL_H
#include "skeleton_export.h"

#define EXPORT_WORDS R2D_SKELETON_EXPORT_WORDS

// A row: its label, its form, the bits of its formats, and the place of its setting in the record. `moves` is 1 for a
// row of an export of animations. `when` is the place of the setting that the row needs, and `when_is` its value. With
// a `when` of 0 the row needs none. Then come the words of a choice, EMBED_NULL for a value that the dialog does not
// offer.
//
// A number has its least and its most, and `whole` is 1 for a whole number. The dialog shows the setting times
// `factor`, where that is not 0. The choice of a number has the `values` of its words, from the least one up. A number
// with a `slider` has a slider from its least to that number, in `steps` steps for each unit, 1 for a 0 there.
//
// `line`, `group`, `spread`, `foot` and `names` are those of R2dSkeletonExportPlace. A row with a `derived` has no
// setting of its own, R2D_SKELETON_EXPORT_CROPS and those after it. `needs` is one of these too, and the row shows
// where it is `needs_is`.
//
// Last are the room of a text, and the place of the count of a list
typedef struct
{
    const char *label;
    const char *line;
    unsigned int group;
    unsigned int spread;
    unsigned int foot;
    unsigned int names;
    unsigned int derived;
    unsigned int needs;
    unsigned int needs_is;
    unsigned int form;
    unsigned int formats;
    embed_word place;
    unsigned int moves;
    embed_word when;
    unsigned int when_is;
    const char *words[EXPORT_WORDS];
    double least;
    double most;
    unsigned int whole;
    double factor;
    double slider;
    double steps;
    const double *values;
    embed_word room;
    embed_word count_place;
} ExportRow;

// the bit of a format
#define EXPORT_BIT(format_) (1u << (format_))
#define EXPORT_AT(member_) EMBED_OFFSETOF(Reddo2dExportSettings, member_)
#define EXPORT_ALL_IN(member_) EMBED_SIZEOF(((Reddo2dExportSettings *)0)->member_)

// the row `at` of the dialog from 0, and the count of those rows (skeleton_export_rows.c)
const ExportRow *skeleton_export_dialog_row(unsigned int at);
unsigned int skeleton_export_dialog_rows(void);
// The row `at` of the texture packer from 0, and the count of those rows (skeleton_export_pack.c)
const ExportRow *skeleton_export_pack_row(unsigned int at);
unsigned int skeleton_export_pack_rows(void);

#endif
