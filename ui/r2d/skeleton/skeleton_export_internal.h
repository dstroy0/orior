// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_export_internal.h: a row of the table of the Export dialog, which skeleton_export.c and
// skeleton_export_pack.c share. The rows of the texture packer start at R2D_SKELETON_EXPORT_SHOWN
#ifndef R2D_SKELETON_EXPORT_INTERNAL_H
#define R2D_SKELETON_EXPORT_INTERNAL_H
#include "skeleton_export.h"

// the words of a choice at most
#define EXPORT_WORDS REDDO2D_EXPORT_VERSIONS

// A row: its label, its form, the bits of its formats, and the place of its setting in the record. `moves` is 1 for a
// row of an export of animations. `when` is the place of the setting that the row needs, and `when_is` its value. With
// a `when` of 0 the row needs none. Then come the words of a choice, NULL for a value that the dialog does not offer.
//
// A number has its least and its most, and `whole` is 1 for a whole number. The dialog shows the setting times
// `factor`, where that is not 0. The choice of a number has the `values` of its words, from the least one up.
//
// Last are the room of a text, and the place of the count of a list
typedef struct
{
    const char *label;
    unsigned int form;
    unsigned int formats;
    size_t place;
    unsigned int moves;
    size_t when;
    unsigned int when_is;
    const char *words[EXPORT_WORDS];
    double least;
    double most;
    unsigned int whole;
    double factor;
    const double *values;
    size_t room;
    size_t count_place;
} ExportRow;

#define EXPORT_AT(member_) offsetof(Reddo2dExportSettings, member_)
#define EXPORT_ALL_IN(member_) sizeof(((Reddo2dExportSettings *)0)->member_)

// The row `at` of the texture packer from 0, and the count of those rows (skeleton_export_pack.c)
const ExportRow *skeleton_export_pack_row(unsigned int at);
unsigned int skeleton_export_pack_rows(void);

#endif
