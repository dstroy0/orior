// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// qry_rows_check.c: a text of the run's table of texts checked against table_text.h
//
//   texts      a text's number is the 64-bit FNV-1a hash of its bytes, its row passed once however often this process
//              numbers it: of no who, its number, its length and its bytes filled out to a whole word with zeros; an
//              empty text has no number
//   bare       a row of check_rows, a table with no oracle and no head, is passed to the run, which kdecode_check.sh
//              reads raw and decoded
//
//     qry_rows_check
//
// It runs in a query run (qry_run.sh).
#include "../../../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../../../../../includes/platform/platform.h"

#include "../../../../../../../src/cu/transpiler/lstar/protocol/table_text.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

static unsigned int s_checks = 0u;
static unsigned int s_failed = 0u;

static void check_that(int passed, const char *what)
{
    s_checks += 1u;
    if (passed == 0)
    {
        s_failed += 1u;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  FAILED: ");
            mmgr_line_put(output_line, what);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
}

// the 64-bit FNV-1a hash of the text `text`
static unsigned long long check_hash(const char *text)
{
    unsigned long long hash = 0xcbf29ce484222325ULL;
    for (const char *at = text; *at != '\0'; at += 1)
    {
        hash = (hash ^ (unsigned char)*at) * 0x100000001b3ULL;
    }
    return hash;
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    if (qry_member_run() == EMBED_NULL)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "qry_rows_check: no run's writer runs");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 2;
    }

    // texts
    const char *const text = "a text the check numbers twice";
    const unsigned long long number =
        table_text(text, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR));
    check_that(number == check_hash(text), "texts: a text's number is the FNV-1a hash of its bytes");
    check_that(table_text(text, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text,
                                           .cap = PLATFORM_TEXT_TO_TERMINATOR)) == number,
               "texts: numbered again, it has the same number");
    check_that(table_text(text, 0ULL) == 0ULL, "texts: an empty text has no number");
    // the table's rows walked, each its opening and its bytes filled out to a whole word, and this text's counted
    unsigned int rows = 0u;
    int whole = 1;
    int filled = 1;
    static unsigned char s_texts[QRY_WRITER_RING_BYTES / 2ULL];
    const unsigned char *const bytes = s_texts;
    qry_member_settled();
    const unsigned long long size = qry_member_gathered(TABLE_TEXTS, s_texts, EMBED_SIZEOF(s_texts));
    const int joined = (size != QRY_MEMBER_UNREAD);
    for (unsigned long long at = 0ULL; joined && whole && (at < size);)
    {
        unsigned long long opening[4];
        whole = ((size - at) >= EMBED_SIZEOF(opening));
        if (!whole)
        {
            break;
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = opening, .src = bytes + at, .bytes = EMBED_SIZEOF(opening));
        const unsigned long long padded = ((opening[3] + 7ULL) / 8ULL) * 8ULL;
        whole = ((size - at - EMBED_SIZEOF(opening)) >= padded);
        if (whole && (opening[2] == number))
        {
            rows += 1u;
            whole = (opening[0] == 0ULL) && (opening[1] == 0ULL) &&
                    (opening[3] ==
                     EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR)) &&
                    (EMBED_CALL(memor.cmp, MemoriaCfg, .src = bytes + at + EMBED_SIZEOF(opening), .other = text,
                                .bytes = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text,
                                                    .cap = PLATFORM_TEXT_TO_TERMINATOR)) == 0);
            for (unsigned long long place = opening[3]; whole && (place < padded); place += 1ULL)
            {
                filled = filled && (bytes[at + EMBED_SIZEOF(opening) + place] == 0u);
            }
        }
        at += EMBED_SIZEOF(opening) + padded;
    }
    check_that(joined && whole && (rows == 1u),
               "texts: the table contains its row once, of no who, its number, its length and its bytes");
    check_that(filled, "texts: and the bytes filled out to a whole word with zeros");

    // bare
    const unsigned long long row[3] = {1ULL, 2ULL, 3ULL};
    check_that(qry_member_append("check_rows", row, EMBED_SIZEOF(row), QRY_ORDINARY) != 0ULL,
               "bare: a row of a table with no oracle and no head is passed to the run");

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "qry_rows_check: ");
        mmgr_line_decimal(output_line, s_checks, 1u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, s_failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (s_failed == 0u) ? 0 : 1;
}
