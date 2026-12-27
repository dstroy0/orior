// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// constant.c: rule 13. It blocks a read of the constant bank before the part, where the read reaches a bank that the
// container has no section for. It also blocks a read past the bank's end, and a read at an offset that is no multiple
// of its size. The part faults on that read with a misaligned address. The gate reads the instruction through the
// vendor's own instruction set. That set also gives the longest stall that an encoding's class reads, for rule 2 and
// the safety word.
#include "../../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../../../../includes/platform/platform.h"
#include "cubin_safe_internal.h"

#include "../tables/read.h"

// the instruction set of the vendor for the part, read once. It is empty where the tables pass did not pull the tables
// of the part
static TablesSet s_tables;

static int s_tables_ready;

int cubin_safe_tables_read(const char *part)
{
    char named[256];
    {
        VerbaLinea buffer_line = mmgr_line_over(named, EMBED_SIZEOF(named));
        mmgr_line_put(&buffer_line, "build/vendor/nvidia/tables/");
        mmgr_line_put(&buffer_line, part);
        mmgr_line_put(&buffer_line, "_instructions.txt");
        (void)mmgr_line_finish(&buffer_line);
    }
    // The instruction set read once, through the run where the run holds it, as measuring_stick_query.c reads
    // it. The name is a path from the top of the tree, and the run reads a file at the path under its top
    char path[512];
    const unsigned char *text = EMBED_NULL;
    unsigned long long size = 0ULL;
    if (!qry_member_top_path(named, path, EMBED_SIZEOF(path)) || !qry_member_file_blob(path, &text, &size))
    {
        return 0;
    }
    tables_set_freed(&s_tables);
    // a file that the process holds in one cell has a size that an embed_word counts
    const int read = tables_set_read(&s_tables, text, (embed_word)size);
    s_tables_ready = read && (s_tables.count != 0u);
    return s_tables_ready;
}

int cubin_safe_tables_ready(void)
{
    return s_tables_ready;
}

const TablesSet *cubin_safe_tables(void)
{
    return &s_tables;
}

int cubin_constant_unsafe(const struct TablesSetTag *tables, unsigned long long low, unsigned long long high,
                          unsigned long long bank_size)
{
    const TablesClass *const class_ = tables_class_of(tables, low, high);
    if ((class_ == EMBED_NULL) || (class_->bank[0] == '\0'))
    {
        return 0;
    }
    const TablesField *const bank = tables_field_by_operand(class_, class_->bank);
    const TablesField *const offset = tables_field_by_operand(class_, class_->offset);
    if ((bank == EMBED_NULL) || (offset == EMBED_NULL))
    {
        return 0;
    }
    // bank 0 is the parameters' bank, the one section of a bank a container of ours carries
    if (tables_field_read(bank, low, high) != 0ULL)
    {
        return 1;
    }
    // the read starts at the byte offset that the offset field of the class scales to (tables_class_offset). It reads
    // as many bytes as its size operand says, four where it names none. The offset must be a multiple of that size.
    // The read must also end inside the bank, where the call knows the size of the bank
    const unsigned long long bytes = tables_class_offset(class_, low, high);
    const unsigned long long size = (unsigned long long)tables_class_bytes(class_, low, high);
    if ((size != 0ULL) && ((bytes % size) != 0ULL))
    {
        return 1;
    }
    return (bank_size != 0ULL) && (bytes + size > bank_size);
}

unsigned int cubin_stall_longest(const struct TablesSetTag *tables, unsigned long long low, unsigned long long high)
{
    // the stalls that the vendor's disassembler reads legal, then the longest of them
    const unsigned long long legal =
        (tables != EMBED_NULL) ? tables_values_legal(tables, low, high, SASS_STALL_FIRST, 4u, TABLES_PRINT_RULES)
                               : 0ULL;
    for (unsigned int count = SASS_STALL_MAX_LEN + 1u; count > 0u; count -= 1u)
    {
        if ((legal & (1ULL << (count - 1u))) != 0ULL)
        {
            return count - 1u;
        }
    }
    return SASS_STALL_MAX_LEN;
}

unsigned int cubin_safe_stall_longest(unsigned long long low, unsigned long long high)
{
    return cubin_stall_longest(s_tables_ready ? &s_tables : EMBED_NULL, low, high);
}

const char *cubin_class_mnemonic(const struct TablesSetTag *tables, unsigned long long low, unsigned long long high)
{
    const TablesClass *const class_ = (tables != EMBED_NULL) ? tables_class_of(tables, low, high) : EMBED_NULL;
    return (class_ != EMBED_NULL) ? class_->mnemonic : EMBED_NULL;
}

const char *cubin_safe_mnemonic(unsigned long long low, unsigned long long high)
{
    return cubin_class_mnemonic(s_tables_ready ? &s_tables : EMBED_NULL, low, high);
}
