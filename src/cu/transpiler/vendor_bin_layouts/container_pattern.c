// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// container_pattern.c: a pattern's tables, sections and attributes read where the layout specifies, each place checked
// inside the pattern
#include "../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "container_write_internal.h"
#include "memoria_operor/memoria_operor.h"

unsigned long long container_value_read(const unsigned char *bytes, unsigned int width)
{
    unsigned long long value = 0ULL;
    for (unsigned int at = 0u; at < width; at += 1u)
    {
        value |= ((unsigned long long)bytes[at]) << (8u * at);
    }
    return value;
}

// every place that the emitter uses, taken out of `layout`. The return is 1, or 0 with the layout itself naming the
// row that it lacks
int container_places_read(const ContainerLayout *layout, Places *places)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = places, .bytes = EMBED_SIZEOF(*places), .val = 0);
    const int read_ok =
        layout_field(layout, "header.segment_table", &places->segment_table, &places->segment_table_width) &&
        layout_field(layout, "header.section_table", &places->section_table, &places->section_table_width) &&
        layout_field(layout, "header.segment_entry", &places->segment_entry, &places->segment_entry_width) &&
        layout_field(layout, "header.segment_count", &places->segment_count, &places->segment_count_width) &&
        layout_field(layout, "header.section_entry", &places->section_entry, &places->section_entry_width) &&
        layout_field(layout, "header.section_count", &places->section_count, &places->section_count_width) &&
        layout_field(layout, "header.strings_index", &places->strings_index, &places->strings_index_width) &&
        layout_field(layout, "section.name", &places->section_name, &places->section_name_width) &&
        layout_field(layout, "section.type", &places->section_type, &places->section_type_width) &&
        layout_field(layout, "section.offset", &places->section_offset, &places->section_offset_width) &&
        layout_field(layout, "section.size", &places->section_size, &places->section_size_width) &&
        layout_field(layout, "section.info", &places->section_info, &places->section_info_width) &&
        layout_field(layout, "section.align", &places->section_align, &places->section_align_width) &&
        layout_field(layout, "segment.offset", &places->segment_offset, &places->segment_offset_width) &&
        layout_field(layout, "segment.file_size", &places->segment_file_size, &places->segment_file_width) &&
        layout_field(layout, "segment.memory_size", &places->segment_memory_size, &places->segment_memory_width) &&
        layout_field(layout, "symbol.size", &places->symbol_size, &places->symbol_size_width);
    if (!read_ok)
    {
        return 0;
    }
    places->header_bytes = layout_number(layout, "header", 0ULL);
    places->symbol_bytes = layout_number(layout, "symbol", 0ULL);
    places->instruction = layout_number(layout, "instruction", 0ULL);
    places->table_align = layout_number(layout, "table.align", 1ULL);
    places->table_entry = layout_number(layout, "table.entry", 8ULL);
    // a layout that names no type that takes no bytes has every section take its bytes
    places->section_type_nobits = layout_number(layout, "section.type_nobits", ~0ULL);
    places->registers_shift = layout_number(layout, "registers.shift", 0ULL);
    places->registers_symbol_mask = layout_number(layout, "registers.symbol_mask", 0ULL);
    places->attribute_header = layout_number(layout, "attribute.header", 0ULL);
    places->attribute_format_value = layout_number(layout, "attribute.format_value", 0ULL);
    places->attribute_registers = layout_number(layout, "attribute.registers", 0ULL);
    places->attribute_exits = layout_number(layout, "attribute.exits", 0ULL);
    if ((places->header_bytes == 0ULL) || (places->symbol_bytes == 0ULL) || (places->attribute_header == 0ULL) ||
        (places->instruction == 0ULL))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  container_write: ");
            mmgr_line_put(output_line, layout->from);
            mmgr_line_put(output_line, " names no header, symbol, attribute or instruction size");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 0;
    }
    return 1;
}

unsigned int container_endings_find(const ContainerLayout *layout, const unsigned char *code,
                                    unsigned long long code_size, unsigned long long ending, unsigned int *exits,
                                    unsigned int room)
{
    const unsigned long long instruction = layout_number(layout, "instruction", 0ULL);
    const unsigned long long key = layout_number(layout, "operation.mask", 0xfffULL);
    unsigned int found = 0u;
    if (instruction == 0ULL)
    {
        return 0u;
    }
    for (unsigned long long at = 0ULL; (at + instruction) <= code_size; at += instruction)
    {
        if (((container_value_read(&code[at], 8u) & key) == (ending & key)) && (found < room))
        {
            exits[found] = (unsigned int)at;
            found += 1u;
        }
    }
    return found;
}

// 1 where the section whose header is at `at`, the `index`th, takes bytes in the file. The first section is no
// section, and one of the type that the layout names takes none
int container_section_takes_bytes(const Places *places, const unsigned char *pattern, unsigned long long at,
                                  unsigned long long index)
{
    return (index != 0ULL) && (container_value_read(&pattern[at + places->section_type], places->section_type_width) !=
                               places->section_type_nobits);
}

// 1 where a place of `width` bytes at `at` lies inside an entry of `entry` bytes, and its value fits a 64-bit word
static int place_inside(unsigned long long at, unsigned int width, unsigned long long entry)
{
    return (width <= 8u) && (at <= entry) && ((unsigned long long)width <= (entry - at));
}

// 1 where every place that the emitter reads in `pattern`, which is `size` bytes, lies inside it:
//
// - every field inside its header, entry or symbol, and both tables
// - the bytes of every section that takes bytes in the file
// - the name of every section, with its end inside the names
int container_pattern_matches(const Places *places, const unsigned char *pattern, unsigned long long size)
{
    if ((places->header_bytes > size) ||
        !place_inside(places->segment_table, places->segment_table_width, places->header_bytes) ||
        !place_inside(places->section_table, places->section_table_width, places->header_bytes) ||
        !place_inside(places->segment_entry, places->segment_entry_width, places->header_bytes) ||
        !place_inside(places->segment_count, places->segment_count_width, places->header_bytes) ||
        !place_inside(places->section_entry, places->section_entry_width, places->header_bytes) ||
        !place_inside(places->section_count, places->section_count_width, places->header_bytes) ||
        !place_inside(places->strings_index, places->strings_index_width, places->header_bytes) ||
        !place_inside(places->symbol_size, places->symbol_size_width, places->symbol_bytes))
    {
        return 0;
    }
    const unsigned long long table = container_value_read(&pattern[places->section_table], places->section_table_width);
    const unsigned long long entry = container_value_read(&pattern[places->section_entry], places->section_entry_width);
    const unsigned long long count = container_value_read(&pattern[places->section_count], places->section_count_width);
    const unsigned long long names_index =
        container_value_read(&pattern[places->strings_index], places->strings_index_width);
    const unsigned long long segment_table =
        container_value_read(&pattern[places->segment_table], places->segment_table_width);
    const unsigned long long segment_entry =
        container_value_read(&pattern[places->segment_entry], places->segment_entry_width);
    const unsigned long long segments =
        container_value_read(&pattern[places->segment_count], places->segment_count_width);
    if (!place_inside(places->section_name, places->section_name_width, entry) ||
        !place_inside(places->section_type, places->section_type_width, entry) ||
        !place_inside(places->section_offset, places->section_offset_width, entry) ||
        !place_inside(places->section_size, places->section_size_width, entry) ||
        !place_inside(places->section_info, places->section_info_width, entry) ||
        !place_inside(places->section_align, places->section_align_width, entry) || (names_index >= count) ||
        (count > CONTAINER_SECTIONS) || (entry == 0ULL) || (table > size) || (count > ((size - table) / entry)))
    {
        return 0;
    }
    if ((segments != 0ULL) &&
        (!place_inside(places->segment_offset, places->segment_offset_width, segment_entry) ||
         !place_inside(places->segment_file_size, places->segment_file_width, segment_entry) ||
         !place_inside(places->segment_memory_size, places->segment_memory_width, segment_entry) ||
         (segment_entry == 0ULL) || (segment_table > size) || (segments > ((size - segment_table) / segment_entry))))
    {
        return 0;
    }
    const unsigned long long names_header = table + (names_index * entry);
    const unsigned long long names_at =
        container_value_read(&pattern[names_header + places->section_offset], places->section_offset_width);
    const unsigned long long names_size =
        container_value_read(&pattern[names_header + places->section_size], places->section_size_width);
    if ((names_at > size) || (names_size > (size - names_at)))
    {
        return 0;
    }
    for (unsigned long long index = 0ULL; index < count; index += 1ULL)
    {
        const unsigned long long at = table + (index * entry);
        const unsigned long long offset =
            container_value_read(&pattern[at + places->section_offset], places->section_offset_width);
        const unsigned long long length =
            container_value_read(&pattern[at + places->section_size], places->section_size_width);
        if (container_section_takes_bytes(places, pattern, at, index) &&
            ((offset > size) || (length > (size - offset))))
        {
            return 0;
        }
        const unsigned long long name =
            container_value_read(&pattern[at + places->section_name], places->section_name_width);
        if ((name >= names_size) || (EMBED_CALL(memor.chr, MemoriaCfg, .src = &pattern[names_at + name],
                                                .bytes = names_size - name, .val = '\0') == EMBED_NULL))
        {
            return 0;
        }
    }
    return 1;
}

// the section table of `pattern`, with the count and where the names lie
unsigned long long container_sections_of(const Places *places, const unsigned char *pattern, unsigned int *count,
                                         unsigned long long *strings, unsigned long long *entry)
{
    const unsigned long long table = container_value_read(&pattern[places->section_table], places->section_table_width);
    *entry = container_value_read(&pattern[places->section_entry], places->section_entry_width);
    *count = (unsigned int)container_value_read(&pattern[places->section_count], places->section_count_width);
    const unsigned long long names =
        table + (container_value_read(&pattern[places->strings_index], places->strings_index_width) * *entry);
    *strings = container_value_read(&pattern[names + places->section_offset], places->section_offset_width);
    return table;
}

unsigned int container_registers_read(const ContainerLayout *layout, const unsigned char *pattern,
                                      unsigned long long pattern_size, const char *part)
{
    Places places;
    char named[256];
    if (!container_places_read(layout, &places) || !container_pattern_matches(&places, pattern, pattern_size) ||
        !layout_text(layout, "section.code", part, named, EMBED_SIZEOF(named)))
    {
        return 0u;
    }
    unsigned int count = 0u;
    unsigned long long strings = 0ULL;
    unsigned long long entry = 0ULL;
    const unsigned long long table = container_sections_of(&places, pattern, &count, &strings, &entry);
    unsigned int found = 0u;
    for (unsigned int index = 0u; index < count; index += 1u)
    {
        const unsigned long long at = table + ((unsigned long long)index * entry);
        const unsigned long long name =
            strings + container_value_read(&pattern[at + places.section_name], places.section_name_width);
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = (const char *)&pattern[name],
                       .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = named, .ci = EMBED_FALSE))
        {
            found =
                (unsigned int)(container_value_read(&pattern[at + places.section_info], places.section_info_width) >>
                               places.registers_shift);
        }
    }
    return found;
}

int container_part_code(const ContainerLayout *layout, const unsigned char *pattern, unsigned long long pattern_size,
                        const char *part, unsigned long long *offset, unsigned long long *size)
{
    Places places;
    char named[256];
    if (!container_places_read(layout, &places) || !container_pattern_matches(&places, pattern, pattern_size) ||
        !layout_text(layout, "section.code", part, named, EMBED_SIZEOF(named)))
    {
        return 0;
    }
    unsigned int count = 0u;
    unsigned long long strings = 0ULL;
    unsigned long long entry = 0ULL;
    const unsigned long long table = container_sections_of(&places, pattern, &count, &strings, &entry);
    for (unsigned int index = 0u; index < count; index += 1u)
    {
        const unsigned long long at = table + ((unsigned long long)index * entry);
        const unsigned long long name =
            strings + container_value_read(&pattern[at + places.section_name], places.section_name_width);
        if (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = (const char *)&pattern[name],
                        .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = named, .ci = EMBED_FALSE))
        {
            continue;
        }
        *offset = container_value_read(&pattern[at + places.section_offset], places.section_offset_width);
        *size = container_value_read(&pattern[at + places.section_size], places.section_size_width);
        return (*offset <= pattern_size) && (*size <= (pattern_size - *offset));
    }
    return 0;
}

unsigned int container_exits_read(const ContainerLayout *layout, const unsigned char *pattern,
                                  unsigned long long pattern_size, const char *part, unsigned int *exits,
                                  unsigned int room)
{
    Places places;
    char named[256];
    if (!container_places_read(layout, &places) || !container_pattern_matches(&places, pattern, pattern_size) ||
        !layout_text(layout, "section.part_info", part, named, EMBED_SIZEOF(named)))
    {
        return 0u;
    }
    unsigned int count = 0u;
    unsigned long long strings = 0ULL;
    unsigned long long entry = 0ULL;
    const unsigned long long table = container_sections_of(&places, pattern, &count, &strings, &entry);
    unsigned int found = 0u;
    for (unsigned int index = 0u; index < count; index += 1u)
    {
        const unsigned long long at = table + ((unsigned long long)index * entry);
        const unsigned long long name =
            strings + container_value_read(&pattern[at + places.section_name], places.section_name_width);
        if (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = (const char *)&pattern[name],
                        .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = named, .ci = EMBED_FALSE))
        {
            continue;
        }
        const unsigned long long offset =
            container_value_read(&pattern[at + places.section_offset], places.section_offset_width);
        const unsigned long long size =
            container_value_read(&pattern[at + places.section_size], places.section_size_width);
        unsigned long long value_size = 0ULL;
        const unsigned char *const attribute =
            container_attribute_of(&places, &pattern[offset], size, places.attribute_exits, &value_size);
        for (unsigned long long number = 0ULL; (attribute != EMBED_NULL) && (((number + 1ULL) * 4ULL) <= value_size);
             number += 1ULL)
        {
            if (found == room)
            {
                return found;
            }
            exits[found] =
                (unsigned int)container_value_read(&attribute[places.attribute_header + (4ULL * number)], 4u);
            found += 1u;
        }
    }
    return found;
}

unsigned int container_code_sections(const ContainerLayout *layout, const unsigned char *container,
                                     unsigned long long size, unsigned long long *offsets, unsigned long long *sizes,
                                     unsigned int room)
{
    return container_named_sections(layout, container, size, "section.code", offsets, sizes, room);
}

unsigned int container_named_sections(const ContainerLayout *layout, const unsigned char *container,
                                      unsigned long long size, const char *key, unsigned long long *offsets,
                                      unsigned long long *sizes, unsigned int room)
{
    Places places;
    char code[256];
    // the section's name with no part is what every such section's name begins with
    if (!container_places_read(layout, &places) || !layout_text(layout, key, "", code, EMBED_SIZEOF(code)) ||
        (places.header_bytes > size) ||
        !place_inside(places.section_table, places.section_table_width, places.header_bytes) ||
        !place_inside(places.section_entry, places.section_entry_width, places.header_bytes) ||
        !place_inside(places.section_count, places.section_count_width, places.header_bytes) ||
        !place_inside(places.strings_index, places.strings_index_width, places.header_bytes))
    {
        return 0u;
    }
    const unsigned long long table = container_value_read(&container[places.section_table], places.section_table_width);
    const unsigned long long entry = container_value_read(&container[places.section_entry], places.section_entry_width);
    const unsigned long long count = container_value_read(&container[places.section_count], places.section_count_width);
    const unsigned long long names_index =
        container_value_read(&container[places.strings_index], places.strings_index_width);
    // every header read below lies inside the table, and the table inside the container
    if (!place_inside(places.section_name, places.section_name_width, entry) ||
        !place_inside(places.section_offset, places.section_offset_width, entry) ||
        !place_inside(places.section_size, places.section_size_width, entry) || (names_index >= count) ||
        (entry == 0ULL) || (table > size) || (count > ((size - table) / entry)))
    {
        return 0u;
    }
    const unsigned long long names_header = table + (names_index * entry);
    const unsigned long long names_at =
        container_value_read(&container[names_header + places.section_offset], places.section_offset_width);
    const unsigned long long names_size =
        container_value_read(&container[names_header + places.section_size], places.section_size_width);
    if ((names_at > size) || (names_size > (size - names_at)))
    {
        return 0u;
    }
    const unsigned long long length =
        (unsigned long long)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = code, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    unsigned int found = 0u;
    for (unsigned long long index = 0ULL; index < count; index += 1ULL)
    {
        const unsigned long long at = table + (index * entry);
        const unsigned long long name =
            container_value_read(&container[at + places.section_name], places.section_name_width);
        if ((name >= names_size) || (length > (names_size - name)) ||
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &container[names_at + name], .other = code, .bytes = length) !=
             0))
        {
            continue;
        }
        const unsigned long long found_at =
            container_value_read(&container[at + places.section_offset], places.section_offset_width);
        const unsigned long long found_size =
            container_value_read(&container[at + places.section_size], places.section_size_width);
        if ((found_at > size) || (found_size > (size - found_at)) || (found >= room))
        {
            return 0u;
        }
        offsets[found] = found_at;
        sizes[found] = found_size;
        found += 1u;
    }
    return found;
}

// the place of the section named `name`, or `count` where the pattern contains none
unsigned int container_section_named(const Places *places, const unsigned char *pattern, const Section *sections,
                                     unsigned int count, unsigned long long strings, const char *name)
{
    unsigned int found = count;
    for (unsigned int index = 0u; index < count; index += 1u)
    {
        const unsigned long long at =
            strings +
            container_value_read(&pattern[sections[index].was_at + places->section_name], places->section_name_width);
        found = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = (const char *)&pattern[at],
                            .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = name, .ci = EMBED_FALSE))
                    ? index
                    : found;
    }
    return found;
}

// the attribute `attribute` of these bytes, or EMBED_NULL where they contain none; its value's size through
// `value_size`
const unsigned char *container_attribute_of(const Places *places, const unsigned char *bytes, unsigned long long size,
                                            unsigned long long attribute, unsigned long long *value_size)
{
    unsigned long long at = 0ULL;
    while ((at + places->attribute_header) <= size)
    {
        const unsigned long long format = bytes[at];
        const unsigned long long named = bytes[at + 1u];
        const unsigned long long retained =
            (format == places->attribute_format_value) ? container_value_read(&bytes[at + 2u], 2u) : 0ULL;
        // a value that runs past the section ends the read, and the section contains no attribute past it
        if (retained > (size - (at + places->attribute_header)))
        {
            break;
        }
        if (named == attribute)
        {
            *value_size = retained;
            return &bytes[at];
        }
        at += places->attribute_header + retained;
    }
    *value_size = 0ULL;
    return EMBED_NULL;
}
