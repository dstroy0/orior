// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// What the dicom_*.c pieces share: its includes, types and the functions one piece calls in another
#ifndef DICOM_INTERNAL_H
#define DICOM_INTERNAL_H

#include "dicom.h"

#include "../../codecs/zip/zip.h"
#include "../../exact_types/integers/exact_integer.h"
#include "endian/endian.h"

#define DICOM_CHECK(condition_, evacaddr_, error_, type_)                                                              \
    engine_error_check((condition_), (type_), ENGINE_MODULE_DICOM, (unsigned int)__LINE__, (const void *)(evacaddr_),  \
                       (error_))

#define DICOM_PREAMBLE ((unsigned long long)DICOM_PREAMBLE_BYTES)
#define DICOM_UNDEFINED 0xFFFFFFFFULL
#define DICOM_ITEM_GROUP 0xFFFEu
#define DICOM_ITEM 0xE000u
#define DICOM_ITEM_END 0xE00Du
#define DICOM_SEQUENCE_END 0xE0DDu

// what a leaf's pixel_stored says. Its pixels go in the gap of its side bytes, or the side bytes keep the member
// whole. Else the side bytes keep the recipe of its lossless JPEG frame (dicom_write.c), and the pixels give the frame
#define DICOM_STORED_PIXELS 0ULL
#define DICOM_STORED_WHOLE 1ULL
#define DICOM_STORED_LJPEG 2ULL

typedef struct
{
    unsigned char *member;
    unsigned long long member_bytes;
    unsigned long long member_crc;
    char *name;
    unsigned long long name_length;
    unsigned long long pixel_at;
    unsigned long long pixel_bytes;
    unsigned int rows;
    unsigned int columns;
    unsigned int bits_allocated;
    unsigned int bits_stored;
    unsigned int high_bit;
    unsigned int has_stored;
    unsigned int has_high;
    unsigned int pixel_representation;
    unsigned int samples;
    unsigned long long pixel_stored;
    unsigned int has_position;
    unsigned int has_orientation;
    unsigned int has_instance;
    DicomDecimal position[3];
    DicomDecimal orientation[6];
    DicomDecimal instance;
    DicomDecimal key;
    const unsigned char *sop;
    unsigned long long sop_length;
    // an encapsulated member (PS3.5 A.4) of one lossless JPEG frame. Its fragments' values, with the item headers
    // between them, run from `stream_at` to `stream_end`. The read keeps the frame's recipe (ljpeg_record)
    unsigned int encapsulated;
    unsigned int frames_other;
    // the end of an encapsulated pixel data element of a defined length. Some writers give it one in place of the
    // undefined length and sequence delimiter of PS3.5 A.4. 0 where the element states no length
    unsigned long long pixel_end;
    unsigned long long stream_at;
    unsigned long long stream_end;
    unsigned long long stream_bytes;
    unsigned char *recipe;
    unsigned long long recipe_bytes;
    unsigned int stream_sample_bytes;
} DicomSlice;

typedef struct
{
    char *path;
    char *member;
    DicomSlice *slices;
    unsigned long long *order;
    unsigned long long count;
    unsigned int keyed;
    int valid;
} DicomResident;

typedef struct
{
    const unsigned char *bytes;
    unsigned long long length;
    unsigned long long at;
} DicomWalk;

typedef struct
{
    unsigned int group;
    unsigned int element;
    char vr[2];
    unsigned long long value_at;
    unsigned long long value_length;
    int undefined;
} DicomElement;

extern DicomResident g_dicom_resident;

extern const DicomSlice *g_dicom_sorting;

extern unsigned int g_dicom_keyed;

int dicom_element(DicomWalk *walk, int explicit_vr, DicomElement *element, EngineError *error);

int dicom_skip_sequence(DicomWalk *walk, int explicit_vr, EngineError *error);

// the end of the value from `from` to `end` before its padding of spaces and NULs
unsigned long long dicom_padded_end(const unsigned char *value, unsigned long long from, unsigned long long end);

int dicom_decimal_list(const unsigned char *text, unsigned long long length, unsigned int want, DicomDecimal *out,
                       EngineError *error);

int dicom_decimal_align(DicomDecimal *value, long long exponent, EngineError *error);

int dicom_slice_key(const DicomDecimal *orientation, DicomSlice *slice, EngineError *error);

// the slice's member parsed: its pixels' place and bytes, and the words of its image. The read and the rebuild of a
// member (dicom_write.c) both parse it, and so they find its pixels in one place
int dicom_parse(DicomSlice *slice, EngineError *error);

// the items of an encapsulated member's pixel data (PS3.5 A.4): the offset table, then one or more fragments, then the
// sequence delimiter. Sets the slice's stream_at, stream_end and stream_bytes
int dicom_fragments(DicomSlice *slice, EngineError *error);

// the fragments' values of an encapsulated member side by side in `out`, which holds stream_bytes
void dicom_fragments_joined(const DicomSlice *slice, unsigned char *out);

int dicom_order_slices(const void *left, const void *right);

void dicom_resident_release(void);

int dicom_gather(const EngineIngestTools *tools, const char *path, const ZipArchive *archive, unsigned long long first,
                 unsigned long long count, EngineError *error);

// a DICOM file alone, as a series of one member named by the file's name. 1, or 0 with the error set
int dicom_gather_file(const EngineIngestTools *tools, const char *path, EngineError *error);

int dicom_agree(EngineError *error);

int dicom_sort(EngineError *error);

#endif
