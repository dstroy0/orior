// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// constant.c: rule 13. It blocks a read of the constant bank before the part, where the read reaches a bank that the
// container has no section for. It also blocks a read past the bank's end. The gate reads the instruction through the
// vendor's own instruction set.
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
        VerbaLinea buffer_line = mmgr_line_over(named, sizeof(named));
        mmgr_line_put(&buffer_line, "build/vendor/nvidia/tables/");
        mmgr_line_put(&buffer_line, part);
        mmgr_line_put(&buffer_line, "_instructions.txt");
        (void)mmgr_line_finish(&buffer_line);
    }
    // The instruction set read once, through the run where the run holds it, as measuring_stick_query/vendor.c reads
    // it. The name is a path from the top of the tree, and the run reads a file at the path under its top
    char path[512];
    const unsigned char *text = NULL;
    unsigned long long size = 0ULL;
    if (!qry_member_top_path(named, path, sizeof(path)) || !qry_member_file_blob(path, &text, &size))
    {
        return 0;
    }
    tables_set_freed(&s_tables);
    // a file that the process holds in one cell has a size that a size_t counts
    const int read = tables_set_read(&s_tables, text, (size_t)size);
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

int cubin_constant_out_of_bank(const struct TablesSetTag *tables, unsigned long long low, unsigned long long high,
                               unsigned long long bank_size)
{
    const TablesClass *const class_ = tables_class_of(tables, low, high);
    if ((class_ == NULL) || (class_->bank[0] == '\0'))
    {
        return 0;
    }
    const TablesField *const bank = tables_field_by_operand(class_, class_->bank);
    const TablesField *const offset = tables_field_by_operand(class_, class_->offset);
    if ((bank == NULL) || (offset == NULL))
    {
        return 0;
    }
    // bank 0 is the parameters' bank, the one section of a bank a container of ours carries
    if (tables_field_read(bank, low, high) != 0ULL)
    {
        return 1;
    }
    // the read must end inside the bank, where the call knows the size of the bank. It starts at the byte offset that
    // the offset field of the class scales to (tables_class_offset). It reads as many bytes as its size operand says,
    // four where it names none
    const unsigned long long bytes = tables_class_offset(class_, low, high);
    return (bank_size != 0ULL) && (bytes + (unsigned long long)tables_class_bytes(class_, low, high) > bank_size);
}
