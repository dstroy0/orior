// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// part_fields.c: the fields and the fixed registers that the .ksc of the part gives (part_fields.h)
#include "part_fields.h"
#include "../../../../../../includes/file_defs/ksc/ksc.h"
#include "../../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "frames_wide.h"

// the path of the .ksc that every read here opens
static char s_ksc_path[1024];

void khw_part_fields_begun(const char *ksc_path)
{
    VerbaLinea buffer_line = mmgr_line_over(s_ksc_path, EMBED_SIZEOF(s_ksc_path));
    mmgr_line_put(&buffer_line, ksc_path);
    (void)mmgr_line_finish(&buffer_line);
}

unsigned int khw_part_register_bits(void)
{
    return khw_register_bits(s_ksc_path);
}

unsigned int khw_fixed_register(const char *name)
{
    static KscFile s_file;
    static KscRow s_row;
    char query_text[64];
    {
        VerbaLinea buffer_line = mmgr_line_over(query_text, EMBED_SIZEOF(query_text));
        mmgr_line_put(&buffer_line, "fixed ");
        mmgr_line_put(&buffer_line, name);
        (void)mmgr_line_finish(&buffer_line);
    }
    unsigned int found = KHW_FIXED_NONE;
    ksc_read(&s_file, s_ksc_path);
    KfileLinesWalk walk = {0};
    for (unsigned int at = 0u; at < s_file.lines; at += 1u)
    {
        if (ksc_row_read(kfile_lines_line(&s_file, &walk, at), "run", &s_row) &&
            (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_row.answer, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "answers", .ci = EMBED_FALSE)) &&
            (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_row.question, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = query_text, .ci = EMBED_FALSE)))
        {
            // a register's number is at max eight hex digits
            found = (unsigned int)s_row.value;
        }
    }
    kfile_lines_walk_end(&walk);
    ksc_free(&s_file);
    return found;
}

int khw_field_read(const char *name, unsigned int *first, unsigned int *bits)
{
    static KscFile s_file;
    int found = 0;
    ksc_read(&s_file, s_ksc_path);
    KfileLinesWalk walk = {0};
    for (unsigned int at = 0u; at < s_file.lines; at += 1u)
    {
        char read[64];
        unsigned int from = 0u;
        unsigned int width = 0u;
        if (ksc_field_read(kfile_lines_line(&s_file, &walk, at), read, EMBED_SIZEOF(read), &from, &width) &&
            (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = read, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = name,
                        .ci = EMBED_FALSE)))
        {
            *first = from;
            *bits = width;
            found = 1;
        }
    }
    kfile_lines_walk_end(&walk);
    ksc_free(&s_file);
    return found;
}

int khw_field_covering(unsigned int first, unsigned int last, char *name, embed_word room, unsigned int *field_first,
                       unsigned int *field_bits)
{
    static KscFile s_file;
    int found = 0;
    unsigned int narrowest = 0u;
    ksc_read(&s_file, s_ksc_path);
    KfileLinesWalk walk = {0};
    for (unsigned int at = 0u; at < s_file.lines; at += 1u)
    {
        char read[64];
        unsigned int from = 0u;
        unsigned int width = 0u;
        if (ksc_field_read(kfile_lines_line(&s_file, &walk, at), read, EMBED_SIZEOF(read), &from, &width) &&
            (width != 0u) && (from <= first) && (last < (from + width)) && (!found || (width < narrowest)))
        {
            {
                VerbaLinea buffer_line = mmgr_line_over(name, room);
                mmgr_line_put(&buffer_line, read);
                (void)mmgr_line_finish(&buffer_line);
            }
            *field_first = from;
            *field_bits = width;
            narrowest = width;
            found = 1;
        }
    }
    kfile_lines_walk_end(&walk);
    ksc_free(&s_file);
    return found;
}

unsigned int khw_fields_listed(unsigned int *first, unsigned int *bits, unsigned int room)
{
    static KscFile s_file;
    unsigned int count = 0u;
    ksc_read(&s_file, s_ksc_path);
    KfileLinesWalk walk = {0};
    for (unsigned int at = 0u; (at < s_file.lines) && (count < room); at += 1u)
    {
        char read[64];
        unsigned int from = 0u;
        unsigned int width = 0u;
        if (ksc_field_read(kfile_lines_line(&s_file, &walk, at), read, EMBED_SIZEOF(read), &from, &width) &&
            (width != 0u))
        {
            first[count] = from;
            bits[count] = width;
            count += 1u;
        }
    }
    kfile_lines_walk_end(&walk);
    ksc_free(&s_file);
    return count;
}
