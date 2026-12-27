// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// kdm.c: a part's .kdm read, its rows read, its section and its pipes written by a who, and written back whole (kdm.h)
#include "kdm.h"
#include "../../platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#include "../../text/parsers/who.h"

int kdm_read(KdmFile *file, const char *path)
{
    return kfile_lines_read(file, path);
}

int kdm_write_by(KdmFile *file, const char *path, Who who)
{
    return kfile_lines_write_by(file, path, who);
}

void kdm_free(KdmFile *file)
{
    kfile_lines_free(file);
}

int kdm_row_read(const char *line, KdmRow *row)
{
    const char *field[6];
    embed_word length[6];
    const char *at = line;
    unsigned int fields = 0u;
    while (fields < 6u)
    {
        field[fields] = at;
        length[fields] =
            EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "\t");
        at += length[fields];
        fields += 1u;
        if (*at != '\t')
        {
            break;
        }
        at += 1;
    }
    if ((*at != '\0') || (fields < 5u) || (length[0] == 0u) || (field[0][0] == '#') ||
        (length[0] >= EMBED_SIZEOF(row->operation)) || (length[2] >= EMBED_SIZEOF(row->chain)) ||
        (length[3] >= EMBED_SIZEOF(row->cost)))
    {
        return 0;
    }
    // Explicit cast narrows the signed word of the read to the int of a verdict, which holds one of a few values
    row->verdict =
        (fields == 6u) ? (int)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = field[5], .end = EMBED_NULL) : -1;
    // the call cuts each field to its length, which an int counts for a field that fits its room
    {
        VerbaLinea buffer_line = mmgr_line_over(row->operation, EMBED_SIZEOF(row->operation));
        mmgr_line_put_max(&buffer_line, field[0], (embed_word)((int)length[0]));
        (void)mmgr_line_finish(&buffer_line);
    }
    row->nodes =
        (unsigned int)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = field[1], .end = EMBED_NULL, .base = 10);
    {
        VerbaLinea buffer_line = mmgr_line_over(row->chain, EMBED_SIZEOF(row->chain));
        mmgr_line_put_max(&buffer_line, field[2], (embed_word)((int)length[2]));
        (void)mmgr_line_finish(&buffer_line);
    }
    {
        VerbaLinea buffer_line = mmgr_line_over(row->cost, EMBED_SIZEOF(row->cost));
        mmgr_line_put_max(&buffer_line, field[3], (embed_word)((int)length[3]));
        (void)mmgr_line_finish(&buffer_line);
    }
    row->runs =
        (unsigned int)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = field[4], .end = EMBED_NULL, .base = 10);
    return 1;
}

unsigned int kdm_tail_at(KdmFile *file)
{
    KfileLinesWalk walk = {0};
    unsigned int head = file->lines;
    for (unsigned int at = 0u; (at < file->lines) && (head == file->lines); at += 1u)
    {
        const char *const line = kfile_lines_line(file, &walk, at);
        head = ((line != EMBED_NULL) &&
                EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                           .other = KDM_ROWS_HEAD, .ci = EMBED_FALSE))
                   ? at
                   : head;
    }
    static KdmRow s_row;
    unsigned int tail = (head == file->lines) ? file->lines : (head + 1u);
    for (unsigned int at = head + 1u; (head != file->lines) && (at < file->lines); at += 1u)
    {
        const char *const line = kfile_lines_line(file, &walk, at);
        tail = ((line != EMBED_NULL) && kdm_row_read(line, &s_row)) ? (at + 1u) : tail;
    }
    kfile_lines_walk_end(&walk);
    return tail;
}

int kdm_section_written_by(KdmFile *file, const char *part, const char *const *lines, unsigned int count, Who who)
{
    const unsigned int tail = kdm_tail_at(file);
    Who there = {0};
    const int there_has_who = (tail < file->lines) && kfile_lines_who_at(file, tail, &there);
    // the line at the tail, then the first line, each read and judged before the next read takes the room
    KfileLinesWalk walk = {0};
    const char *const at_tail = (tail < file->lines) ? kfile_lines_line(file, &walk, tail) : EMBED_NULL;
    Who own;
    int own_has_who = 0;
    const int tail_own = (at_tail != EMBED_NULL) && kfile_lines_who_line(at_tail, &own, &own_has_who);
    const char *const head = (file->lines != 0u) ? kfile_lines_line(file, &walk, 0u) : EMBED_NULL;
    const int headed =
        (head != EMBED_NULL) && (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = head,
                                            .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "kdm ", .ci = EMBED_FALSE));
    const int read =
        ((tail >= file->lines) || (at_tail != EMBED_NULL)) && ((file->lines == 0u) || (head != EMBED_NULL));
    kfile_lines_walk_end(&walk);
    char first[KDM_OPERATOR + 8u];
    {
        VerbaLinea buffer_line = mmgr_line_over(first, EMBED_SIZEOF(first));
        mmgr_line_put(&buffer_line, "kdm ");
        mmgr_line_put(&buffer_line, part);
        (void)mmgr_line_finish(&buffer_line);
    }
    char code[WHO_CODE_CHARACTERS + 1u];
    char whose[WHO_CODE_CHARACTERS + 8u];
    char again[WHO_CODE_CHARACTERS + 8u];
    who_code(who, code, EMBED_SIZEOF(code));
    {
        VerbaLinea buffer_line = mmgr_line_over(whose, EMBED_SIZEOF(whose));
        mmgr_line_put(&buffer_line, "who ");
        mmgr_line_put(&buffer_line, code);
        (void)mmgr_line_finish(&buffer_line);
    }
    const int restored =
        (tail < file->lines) && !tail_own &&
        (!there_has_who || (there.source != who.source) || (there.line != who.line) || (there.program != who.program));
    if (restored)
    {
        who_code(there, code, EMBED_SIZEOF(code));
        VerbaLinea buffer_line = mmgr_line_over(again, EMBED_SIZEOF(again));
        mmgr_line_put(&buffer_line, "who ");
        mmgr_line_put(&buffer_line, there_has_who ? code : "-");
        (void)mmgr_line_finish(&buffer_line);
    }
    // The lines put in place of the section, in one cell of pointers on the temporary tier. They are `kdm <part>` where
    // the file has no such first line. Then they are a who line of `who`, the lines, and the who that was in force at
    // the tail
    const unsigned int put = (headed ? 0u : 1u) + ((count != 0u) ? (count + 1u) : 0u) + (restored ? 1u : 0u);
    const char **const made =
        (put == 0u) ? EMBED_NULL
                    : (const char **)platform_cell_taken((unsigned long long)put * EMBED_SIZEOF(char *),
                                                         platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (!read || ((put != 0u) && (made == EMBED_NULL)))
    {
        platform_cell_released(made, platform_place_g_program_owner);
        return 0;
    }
    unsigned int next = 0u;
    if (!headed)
    {
        made[next] = first; // NOSONAR
        next += 1u;
    }
    if (count != 0u)
    {
        made[next] = whose; // NOSONAR
        next += 1u;
    }
    for (unsigned int line = 0u; line < count; line += 1u)
    {
        made[next] = lines[line];
        next += 1u;
    }
    if (restored)
    {
        made[next] = again;
        next += 1u;
    }
    const unsigned int from = headed ? 1u : 0u;
    const int ok = kfile_lines_replaced(file, from, (tail > from) ? tail : from, made, next);
    platform_cell_released(made, platform_place_g_program_owner);
    return ok;
}

int kdm_pipes_replaced_by(KdmFile *file, const char *const *comment, unsigned int comments, const char *const *pipes,
                          unsigned int count, Who who)
{
    // the lines put, made before the call touches the file: a blank line, the comment and the pipes
    const char **const put = (const char **)platform_cell_cleared(
        (unsigned long long)((embed_word)comments + count + 2u), (unsigned long long)(EMBED_SIZEOF(char *)),
        (unsigned int)platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (put == EMBED_NULL)
    {
        return 0;
    }
    unsigned int putting = 0u;
    put[putting] = "";
    putting += 1u;
    for (unsigned int at = 0u; at < comments; at += 1u)
    {
        put[putting] = comment[at];
        putting += 1u;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        put[putting] = pipes[at];
        putting += 1u;
    }
    const unsigned int tail = kdm_tail_at(file);
    KfileLinesWalk walk = {0};
    int ok = 1;
    unsigned int at = file->lines;
    while (ok && (at > tail))
    {
        at -= 1u;
        const char *const line = kfile_lines_line(file, &walk, at);
        ok = line != EMBED_NULL;
        int dropped = ok && (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                        .other = "pipe ", .ci = EMBED_FALSE));
        for (unsigned int each = 0u; ok && (each < comments) && !dropped; each += 1u)
        {
            dropped = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                  .other = comment[each], .ci = EMBED_FALSE));
        }
        ok = ok && (!dropped || kfile_lines_line_drop(file, at));
    }
    ok = ok && kfile_lines_who_tidied(file);
    // the blank lines at the end of the file let go
    int blank = 1;
    while (ok && blank && (file->lines != 0u))
    {
        const char *const line = kfile_lines_line(file, &walk, file->lines - 1u);
        ok = line != EMBED_NULL;
        blank = ok && (line[0] == '\0');
        ok = ok && (!blank || kfile_lines_line_drop(file, file->lines - 1u));
    }
    kfile_lines_walk_end(&walk);
    ok = ok && ((count == 0u) || (kfile_lines_put_by(file, file->lines, put, putting, who) != 0u));
    platform_cell_released(put, (unsigned int)platform_place_g_program_owner);
    return ok;
}
