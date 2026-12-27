// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// class.c: an instruction's class read off the vendor's instruction set for rules 2 and 3. The class tells whether the
// operation that gives the class its name transfers control or waits, whatever name the machine file's form gives the
// encoding.
#include "../../../../../../includes/platform/platform.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "cubin_safe_internal.h"

#include "../tables/read.h"

int cubin_class_control_or_wait(const struct TablesSetTag *tables, unsigned long long low, unsigned long long high)
{
    const TablesClass *const class_ = tables_class_of(tables, low, high);
    if (class_ == EMBED_NULL)
    {
        return 0;
    }
    // the class takes its name from its operation, the mnemonic in lower case before the first underscore: `bra_`,
    // `exit_`, `iadd3_noimm__RRR_RRR`
    char operation[TABLES_NAME];
    unsigned int length = 0u;
    while ((length + 1u < EMBED_SIZEOF(operation)) && (class_->name[length] != '\0') && (class_->name[length] != '_'))
    {
        // the name's bytes are ASCII characters and digits, which toupper takes as unsigned char
        operation[length] = (char)EMBED_CALL(ascii.upper, AsciiCfg, .byte = (unsigned char)class_->name[length]);
        length += 1u;
    }
    operation[length] = '\0';
    // an EXIT is the walk's own to read: the one with no guard ends the code, and the others fall through
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = operation, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "EXIT",
                   .ci = EMBED_FALSE))
    {
        return 0;
    }
    return sass_operation_control_or_wait(operation);
}

int cubin_class_illegal(const struct TablesSetTag *tables, unsigned long long low, unsigned long long high)
{
    const TablesClass *const class_ = tables_class_of(tables, low, high);
    return (class_ != EMBED_NULL) && !tables_class_legal(tables, class_, low, high, EMBED_NULL);
}
