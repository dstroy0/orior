// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// krf.c: a part's .krf read, its rows read, a removal stored, and written back whole (krf.h)
#include "krf.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"

#include "file_defs/qry/writer/qry_member.h"
#include "text/parsers/who.h"

// the longest head line, `krf <part>`
#define KRF_HEAD 256u

int krf_read(KrfFile *file, const char *path)
{
    return kfile_lines_read(file, path);
}

int krf_write_by(KrfFile *file, const char *path, Who who)
{
    return kfile_lines_write_by(file, path, who);
}

void krf_free(KrfFile *file)
{
    kfile_lines_free(file);
}

int krf_line_add(KrfFile *file, const char *text)
{
    return kfile_lines_line_add(file, text);
}

// the word of `text` at `*at` into `word`, which has room for `room`. The call skips the spaces before it and moves
// `*at` past it. The return is 1, or 0 where there is no word or it does not fit
static int krf_word_read(const char *text, embed_word *at, char *word, embed_word room)
{
    *at +=
        EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text + *at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " \t");
    const embed_word length = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text + *at,
                                         .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " \t");
    if ((length == 0u) || (length >= room))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = word, .src = text + *at, .bytes = length);
    word[length] = '\0';
    *at += length;
    return 1;
}

int krf_row_read(const char *line, KrfRow *row)
{
    embed_word at = 0u;
    char type[KRF_TYPE];
    if (!krf_word_read(line, &at, type, EMBED_SIZEOF(type)) ||
        (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = type, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "removed",
                     .ci = EMBED_FALSE)) ||
        !krf_word_read(line, &at, row->type, EMBED_SIZEOF(row->type)) ||
        !krf_word_read(line, &at, row->query, EMBED_SIZEOF(row->query)) ||
        !krf_word_read(line, &at, row->reason, EMBED_SIZEOF(row->reason)))
    {
        return 0;
    }
    at +=
        EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = line + at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " \t");
    {
        VerbaLinea buffer_line = mmgr_line_over(row->row, EMBED_SIZEOF(row->row));
        mmgr_line_put(&buffer_line, line + at);
        (void)mmgr_line_finish(&buffer_line);
    }
    return 1;
}

// the name a path ends in, after its last separator, a slash written either way
static const char *krf_base_of(const char *path)
{
    const char *const slash =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '/');
    const char *const backslash =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '\\');
    const char *const separator =
        ((slash == EMBED_NULL) || ((backslash != EMBED_NULL) && (backslash > slash))) ? backslash : slash;
    return (separator == EMBED_NULL) ? path : (separator + 1);
}

// how many characters of `base` are before its last extension, every one where it has none
static embed_word krf_stem_length(const char *base)
{
    const char *const dot =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = base, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '.');
    // a name is shorter than an embed_word counts, and the dot is at or past the name's start
    return (dot == EMBED_NULL)
               ? EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = base, .cap = PLATFORM_TEXT_TO_TERMINATOR)
               : (embed_word)(dot - base);
}

int krf_query_named(char *name, embed_word room)
{
    const char *const path = qry_member_path();
    if (path == EMBED_NULL)
    {
        {
            VerbaLinea buffer_line = mmgr_line_over(name, room);
            mmgr_line_put(&buffer_line, "-");
            (void)mmgr_line_finish(&buffer_line);
        }
        return 0;
    }
    const char *const base = krf_base_of(path);
    // the stem is shorter than an int counts
    {
        VerbaLinea buffer_line = mmgr_line_over(name, room);
        mmgr_line_put_max(&buffer_line, base, (embed_word)((int)krf_stem_length(base)));
        (void)mmgr_line_finish(&buffer_line);
    }
    return 1;
}

void krf_path_beside(const char *path, char *krf, embed_word room)
{
    const char *const base = krf_base_of(path);
    // the path up to the base's last extension is shorter than an int counts
    const int stem = (int)((embed_word)(base - path) + krf_stem_length(base));
    {
        VerbaLinea buffer_line = mmgr_line_over(krf, room);
        mmgr_line_put_max(&buffer_line, path, (embed_word)(stem));
        mmgr_line_put(&buffer_line, ".krf");
        (void)mmgr_line_finish(&buffer_line);
    }
}

int krf_removed_by(const char *path, const char *type, const char *reason, const char *const *rows, unsigned int count,
                   Who who)
{
    KrfFile file = {0};
    if (!kfile_lines_read(&file, path))
    {
        return 0;
    }
    if (file.lines == 0u)
    {
        const char *const base = krf_base_of(path);
        char head[KRF_HEAD];
        // the part's name is shorter than an int counts
        {
            VerbaLinea buffer_line = mmgr_line_over(head, EMBED_SIZEOF(head));
            mmgr_line_put(&buffer_line, "krf ");
            mmgr_line_put_max(&buffer_line, base, (embed_word)((int)krf_stem_length(base)));
            (void)mmgr_line_finish(&buffer_line);
        }
        if (!kfile_lines_line_add(&file, head))
        {
            kfile_lines_free(&file);
            return 0;
        }
    }
    char query[KRF_QUERY];
    krf_query_named(query, EMBED_SIZEOF(query));
    // the removal lines, in one table sized at the count of the rows and the longest of them
    const embed_word fixed =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = "removed ", .cap = PLATFORM_TEXT_TO_TERMINATOR) +
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = type, .cap = PLATFORM_TEXT_TO_TERMINATOR) +
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = query, .cap = PLATFORM_TEXT_TO_TERMINATOR) +
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = reason, .cap = PLATFORM_TEXT_TO_TERMINATOR) + 4u;
    embed_word longest = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const embed_word length =
            fixed + EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = rows[at], .cap = PLATFORM_TEXT_TO_TERMINATOR);
        longest = (length > longest) ? length : longest;
    }
    KfileLineTable lines = {0};
    int made = kfile_line_table_taken(&lines, count, longest);
    char line[KFILE_LINE_BYTES];
    for (unsigned int at = 0u; made && (at < count); at += 1u)
    {
        VerbaLinea buffer_line = mmgr_line_over(line, EMBED_SIZEOF(line));
        mmgr_line_put(&buffer_line, "removed ");
        mmgr_line_put(&buffer_line, type);
        mmgr_line_put(&buffer_line, " ");
        mmgr_line_put(&buffer_line, query);
        mmgr_line_put(&buffer_line, " ");
        mmgr_line_put(&buffer_line, reason);
        mmgr_line_put(&buffer_line, " ");
        mmgr_line_put(&buffer_line, rows[at]);
        (void)mmgr_line_finish(&buffer_line);
        made = mmgr_line_ok(&buffer_line) && kfile_line_table_add(&lines, line);
    }
    const unsigned int put = made ? kfile_lines_put_by(&file, file.lines, lines.line, count, who) : 0u;
    const int written = made && ((put != 0u) || (count == 0u)) && kfile_lines_write_by(&file, path, who);
    kfile_line_table_free(&lines);
    kfile_lines_free(&file);
    return written;
}
