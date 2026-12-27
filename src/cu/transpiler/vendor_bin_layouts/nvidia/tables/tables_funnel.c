// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tables_funnel.c: the two tables of the vendor, written out of a capture of its disassembler. They are the
// instruction set and the latencies
//
//     orior_tables_funnel <capture> <instructions.txt> <latencies.txt>
//
// Exit 0 where the program wrote both tables, and 1 where it could not read the capture or write a table. Exit 2 where
// the capture holds no instruction archive that unpacks whole, and 3 where it holds no copies of the latencies.
#include "../../../../../../includes/base/error_frame/error_note.h"
#include "../../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../../../../includes/platform/platform.h"
#include "funnel.h"

// The pool of the program. The capture goes whole into one cell, and a capture of one architecture passes 130 MB. The
// instruction set grows beside it to a few MB
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 29u;
}

// a table written whole through the run's writer
static int tables_file_written(const char *path, const TablesText *text)
{
    return qry_member_written(path, text->bytes, text->length) != 0ULL;
}

int program_main(int count, char **words)
{
    if (count != 4)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "orior_tables_funnel <capture> <instructions.txt> <latencies.txt>");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 1;
    }
    // the capture read once into a cell that lives as long as the process
    const unsigned char *bytes = EMBED_NULL;
    unsigned long long size = 0ULL;
    if (!qry_member_file_blob(words[1], &bytes, &size))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "orior_tables_funnel: ");
            mmgr_line_put(&engine_note.line, words[1]);
            mmgr_line_put(&engine_note.line, " could not be read");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 1;
    }
    TablesText instructions = {EMBED_NULL, 0u, 0u};
    TablesText latencies = {EMBED_NULL, 0u, 0u};
    // a capture that the process holds in one cell has a size that an embed_word counts
    tables_funnelled(bytes, (embed_word)size, &instructions, &latencies);
    int code = 0;
    if (instructions.length == 0u)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "orior_tables_funnel: ");
            mmgr_line_put(&engine_note.line, words[1]);
            mmgr_line_put(&engine_note.line, " contains no instruction archive that unpacks whole");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        code = 2;
    }
    else if (latencies.length == 0u)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "orior_tables_funnel: ");
            mmgr_line_put(&engine_note.line, words[1]);
            mmgr_line_put(&engine_note.line, " contains no copies of the latencies");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        code = 3;
    }
    else if (!tables_file_written(words[2], &instructions) || !tables_file_written(words[3], &latencies))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "orior_tables_funnel: ");
            mmgr_line_put(&engine_note.line, words[2]);
            mmgr_line_put(&engine_note.line, " or ");
            mmgr_line_put(&engine_note.line, words[3]);
            mmgr_line_put(&engine_note.line, " could not be written");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        code = 1;
    }
    else
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "orior_tables_funnel: ");
        mmgr_line_decimal(output_line, instructions.length, 1u);
        mmgr_line_put(output_line, " bytes of instructions, ");
        mmgr_line_decimal(output_line, latencies.length, 1u);
        mmgr_line_put(output_line, " of latencies");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    tables_text_freed(&instructions);
    tables_text_freed(&latencies);
    return code;
}
