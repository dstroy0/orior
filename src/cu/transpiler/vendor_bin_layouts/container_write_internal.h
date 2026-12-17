// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// What the container_*.c pieces share. They are the places a layout gives, a part as the emitter stores it, and the
// functions one piece calls in another.
#ifndef CONTAINER_WRITE_INTERNAL_H
#define CONTAINER_WRITE_INTERNAL_H

#include "container_write.h"

// what bounds the sections that a container can hold. The format does not say it: a format says where things are,
// and this says how many of them the write will carry at once
#define CONTAINER_SECTIONS 16384u

// every place this reads or writes, taken out of the layout once
typedef struct
{
    unsigned long long segment_table;
    unsigned long long section_table;
    unsigned long long segment_entry;
    unsigned long long segment_count;

    unsigned long long section_entry;
    unsigned long long section_count;
    unsigned long long strings_index;

    unsigned long long section_name;
    unsigned long long section_type;
    unsigned long long section_offset;
    unsigned long long section_size;
    unsigned long long section_info;
    unsigned long long section_align;

    unsigned long long segment_offset;
    unsigned long long segment_file_size;
    unsigned long long segment_memory_size;

    unsigned long long symbol_size;
    unsigned long long symbol_bytes;

    unsigned int segment_table_width;
    unsigned int section_table_width;
    unsigned int segment_entry_width;
    unsigned int segment_count_width;

    unsigned int section_entry_width;
    unsigned int section_count_width;
    unsigned int strings_index_width;

    unsigned int section_name_width;
    unsigned int section_type_width;
    unsigned int section_offset_width;
    unsigned int section_size_width;
    unsigned int section_info_width;

    unsigned int section_align_width;
    unsigned int segment_offset_width;
    unsigned int segment_file_width;
    unsigned int segment_memory_width;

    unsigned int symbol_size_width;

    unsigned long long header_bytes;
    unsigned long long instruction;
    unsigned long long table_align;
    unsigned long long table_entry;
    unsigned long long section_type_nobits;

    unsigned long long registers_shift;
    unsigned long long registers_symbol_mask;

    unsigned long long attribute_header;
    unsigned long long attribute_format_value;
    unsigned long long attribute_registers;
    unsigned long long attribute_exits;
} Places;

// a part of the container as this stores it: where it was, and its type. Then the bytes that it takes now and how many,
// and where it goes
typedef struct
{
    unsigned long long was_at;
    unsigned long long type;
    const unsigned char *bytes;
    unsigned long long size;
    unsigned long long align;
    unsigned long long goes_at;
} Section;

unsigned long long container_value_read(const unsigned char *bytes, unsigned int width);

int container_places_read(const ContainerLayout *layout, Places *places);

int container_pattern_matches(const Places *places, const unsigned char *pattern, unsigned long long size);

int container_section_takes_bytes(const Places *places, const unsigned char *pattern, unsigned long long at,
                                  unsigned long long index);

unsigned long long container_sections_of(const Places *places, const unsigned char *pattern, unsigned int *count,
                                         unsigned long long *strings, unsigned long long *entry);

unsigned int container_section_named(const Places *places, const unsigned char *pattern, const Section *sections,
                                     unsigned int count, unsigned long long strings, const char *name);

const unsigned char *container_attribute_of(const Places *places, const unsigned char *bytes, unsigned long long size,
                                            unsigned long long attribute, unsigned long long *value_size);

#endif
