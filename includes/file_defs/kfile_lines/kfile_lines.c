// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// kfile_lines.c: a k-file that people read and write, open as pages (kfile_lines.h). A walk reads its lines, a who puts
// them, and the file goes whole into a stream of the run
#include "kfile_lines.h"
#include "../../platform/owners.h"
#include "../../platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_scribo.h"

#include "../klang/klang.h"

#include "../../compute/transpiler/transpiler_table_text/transpiler_table_text_calls.h"
#include "../../text/parsers/who.h"

// the bytes of a who line, `who <code>` or `who -`, with its terminator
#define KFILE_WHO_LINE (WHO_CODE_CHARACTERS + 8u)

// the bytes of the name of a stream of the run
#define KFILE_STREAM_NAME 64u

// The pages of `file` open over the file at `whole`, and its index read. Where a run is, a new stream of the run is
// the shadow, and a file that does not end in a newline gets one. With no run there is no shadow. The result is 1, or
// 0 where the pages did not open or read, and the file stays zeros
static int kfile_lines_paged(KfileLines *file, const char *whole)
{
    char stream[KFILE_STREAM_NAME];
    char shadow[PLATFORM_PATH_BYTES];
    if (!qry_member_stream_named(stream, EMBED_SIZEOF(stream), shadow, EMBED_SIZEOF(shadow)))
    {
        shadow[0] = '\0';
    }
    if (EMBED_CALL(file_paging_open, FilePagingOpenCfg, .paged = &file->paged, .path = whole, .shadow = shadow,
                   .owner = g_program_owner) != FILE_PAGE_DONE)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = file, .bytes = EMBED_SIZEOF(*file), .val = 0);
        return 0;
    }
    // a newline alone ends each line of a k-file, whatever ends the first line of the file
    file->paged.eol = "\n";
    EMBED_CALL(file_paging_index_read, FilePagingCfg, .paged = &file->paged);
    int done = 0;
    const unsigned long long total = EMBED_CALL(file_paging_total, FilePagingCfg, .paged = &file->paged, .done = &done);
    // the last line of the pages, which is empty where the file ends in a newline
    FilePageLines last = {.owner = g_program_owner};
    const int read = done && (total != 0ULL) && (total <= 0xffffffffULL) &&
                     (EMBED_CALL(file_paging_lines_get, FilePagingReadCfg, .paged = &file->paged, .from = total - 1ULL,
                                 .to = total, .lines = &last) == FILE_PAGE_DONE) &&
                     (last.count == 1ULL);
    const int empty = read && (last.length[0] == 0ULL);
    EMBED_CALL(file_paging_lines_free, FilePagingLinesCfg, .lines = &last);
    const int ended = read && (empty || (shadow[0] == '\0') ||
                               (EMBED_CALL(file_paging_put, FilePagingPutCfg, .paged = &file->paged, .from = total,
                                           .to = total, .text = "\n", .size = 1ULL) == FILE_PAGE_DONE));
    if (!ended)
    {
        EMBED_CALL(file_paging_close, FilePagingCfg, .paged = &file->paged);
        EMBED_CALL(memor.set, MemoriaCfg, .dst = file, .bytes = EMBED_SIZEOF(*file), .val = 0);
        return 0;
    }
    // the count of the lines is below 2^32, which an unsigned int holds
    file->lines = (unsigned int)(empty ? (total - 1ULL) : total);
    file->opened = 1;
    file->edits = 0ULL;
    return 1;
}

// `file` open as pages. A file that is not open opens over an empty stream of the run. The result is 1, or 0 where
// there is no run or the pages did not open
static int kfile_lines_ready(KfileLines *file)
{
    if (file->opened)
    {
        return 1;
    }
    char stream[KFILE_STREAM_NAME];
    char empty[PLATFORM_PATH_BYTES];
    return qry_member_stream_named(stream, EMBED_SIZEOF(stream), empty, EMBED_SIZEOF(empty)) &&
           platform_file_written(empty, "", 0ULL) && kfile_lines_paged(file, empty);
}

int kfile_lines_read(KfileLines *file, const char *path)
{
    kfile_lines_free(file);
    // the file as the run stores it, whole in a file that the pages open (qry_member_file_stream)
    char whole[PLATFORM_PATH_BYTES];
    if (!qry_member_file_stream(path, whole, EMBED_SIZEOF(whole)))
    {
        return 1;
    }
    return kfile_lines_paged(file, whole);
}

int kfile_lines_write_by(KfileLines *file, const char *path, Who who)
{
    // every piece written into a new stream of the run, then a record that names the stream as the file. The writer
    // places it as the run ends (qry_member_handed)
    char name[QRY_NAME_MAX_LEN + 1u];
    char stream[KFILE_STREAM_NAME];
    char target[PLATFORM_PATH_BYTES];
    const unsigned long long time =
        (kfile_lines_ready(file) && qry_member_file_name(path, name, EMBED_SIZEOF(name)) &&
         qry_member_stream_named(stream, EMBED_SIZEOF(stream), target, EMBED_SIZEOF(target)) &&
         (EMBED_CALL(file_paging_write, FilePagingOpenCfg, .paged = &file->paged, .path = target) == FILE_PAGE_DONE))
            ? qry_member_stream_handed(name, stream)
            : 0ULL;
    if (time != 0ULL)
    {
        // the row of the file in the table files (files.oracle.tsv): the who that wrote it, its record and its name
        unsigned long long row[4] = {
            0ULL, 0ULL, time,
            table_text(name, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR))};
        who_words(who, row);
        qry_member_append(TABLE_FILES, row, EMBED_SIZEOF(row), QRY_CRITICAL);
    }
    return time != 0ULL;
}

void kfile_lines_free(KfileLines *file)
{
    if (file->opened)
    {
        EMBED_CALL(file_paging_close, FilePagingCfg, .paged = &file->paged);
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = file, .bytes = EMBED_SIZEOF(*file), .val = 0);
}

// The window of `walk` filled with the lines of `file` from `from`, as many as one read holds, at max
// KFILE_LINES_WINDOW. The result is 1, or 0 where the read gave no line
static int kfile_lines_window_filled(KfileLines *file, KfileLinesWalk *walk, unsigned long long from)
{
    walk->window.owner = g_program_owner;
    unsigned long long block_max = KFILE_LINES_WINDOW;
    unsigned long long to = from;
    unsigned long long longer = 0ULL;
    walk->filled = (EMBED_CALL(file_paging_block_read, FilePagingBlockCfg, .paged = &file->paged, .from = from,
                               .total = file->lines, .block_max = &block_max, .to = &to, .line = &longer,
                               .lines = &walk->window) == FILE_PAGE_DONE) &&
                   (to > from);
    walk->from = from;
    walk->to = walk->filled ? to : from;
    walk->edits = file->edits;
    return walk->filled;
}

const char *kfile_lines_line(KfileLines *file, KfileLinesWalk *walk, unsigned int at)
{
    if (!file->opened || (at >= file->lines))
    {
        return EMBED_NULL;
    }
    const int held = walk->filled && (walk->edits == file->edits) && (at >= walk->from) && (at < walk->to);
    if (!held)
    {
        // A walk that steps back fills the window that ends at `at`. Each other walk fills the window from `at`. A
        // window that does not reach `at` fills again from `at`
        const int back = walk->filled && (at < walk->from);
        const unsigned long long start =
            !back ? at : ((at >= KFILE_LINES_WINDOW) ? ((unsigned long long)at + 1ULL - KFILE_LINES_WINDOW) : 0ULL);
        int filled = kfile_lines_window_filled(file, walk, start);
        if (filled && ((at < walk->from) || (at >= walk->to)))
        {
            filled = kfile_lines_window_filled(file, walk, at);
        }
        if (!filled)
        {
            return EMBED_NULL;
        }
    }
    const unsigned long long place = at - walk->from;
    const unsigned long long length = walk->window.length[place];
    if (length >= KFILE_LINE_BYTES)
    {
        return EMBED_NULL;
    }
    // a line shorter than KFILE_LINE_BYTES, which an embed_word counts
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = walk->line, .src = walk->window.text + walk->window.start[place],
               .bytes = (embed_word)length);
    walk->line[length] = '\0';
    return walk->line;
}

void kfile_lines_walk_end(KfileLinesWalk *walk)
{
    EMBED_CALL(file_paging_lines_free, FilePagingLinesCfg, .lines = &walk->window);
    walk->window = (FilePageLines){0};
    walk->from = 0ULL;
    walk->to = 0ULL;
    walk->edits = 0ULL;
    walk->filled = 0;
}

int kfile_lines_replaced(KfileLines *file, unsigned int from, unsigned int to, const char *const *lines,
                         unsigned int count)
{
    if ((from > to) || (to > file->lines) || !kfile_lines_ready(file))
    {
        return 0;
    }
    // the bytes of the lines with their newlines, counted before the call takes their cell
    unsigned long long size = 0ULL;
    for (unsigned int line = 0u; line < count; line += 1u)
    {
        const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = lines[line], .cap = KFILE_LINE_BYTES);
        if ((length >= KFILE_LINE_BYTES) ||
            (EMBED_CALL(memor.chr, MemoriaCfg, .src = lines[line], .bytes = length, .val = '\n') != EMBED_NULL))
        {
            return 0;
        }
        size += (unsigned long long)length + 1ULL;
    }
    char *const text = (size == 0ULL)
                           ? EMBED_NULL
                           : (char *)platform_cell_taken(size, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if ((size != 0ULL) && (text == EMBED_NULL))
    {
        return 0;
    }
    unsigned long long at = 0ULL;
    for (unsigned int line = 0u; line < count; line += 1u)
    {
        const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = lines[line], .cap = KFILE_LINE_BYTES);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = text + at, .src = lines[line], .bytes = length);
        text[at + length] = '\n';
        at += (unsigned long long)length + 1ULL;
    }
    const int put = EMBED_CALL(file_paging_put, FilePagingPutCfg, .paged = &file->paged, .from = from, .to = to,
                               .text = (text != EMBED_NULL) ? text : "", .size = size) == FILE_PAGE_DONE;
    platform_cell_released(text, platform_place_g_program_owner);
    if (put)
    {
        file->lines = (file->lines - (to - from)) + count;
        file->edits += 1ULL;
    }
    return put;
}

int kfile_lines_line_add(KfileLines *file, const char *text)
{
    return kfile_lines_replaced(file, file->lines, file->lines, &text, 1u);
}

int kfile_lines_line_replaced(KfileLines *file, unsigned int at, const char *text)
{
    return (at < file->lines) && kfile_lines_replaced(file, at, at + 1u, &text, 1u);
}

int kfile_lines_line_drop(KfileLines *file, unsigned int at)
{
    return (at < file->lines) && kfile_lines_replaced(file, at, at + 1u, EMBED_NULL, 0u);
}

int kfile_lines_who_line(const char *line, Who *who, int *has_who)
{
    if (!EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "who ",
                    .ci = EMBED_FALSE))
    {
        return 0;
    }
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = line + 4, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "-",
                   .ci = EMBED_FALSE))
    {
        *has_who = 0;
        return 1;
    }
    *has_who = who_read(line + 4, who) && (line[4u + WHO_CODE_CHARACTERS] == '\0');
    return *has_who;
}

int kfile_lines_who_at(KfileLines *file, unsigned int at, Who *who)
{
    KfileLinesWalk walk = {0};
    int found = 0;
    int has_who = 0;
    for (unsigned int before = (at < file->lines) ? at : file->lines; (before != 0u) && !found; before -= 1u)
    {
        const char *const line = kfile_lines_line(file, &walk, before - 1u);
        found = (line == EMBED_NULL) || kfile_lines_who_line(line, who, &has_who);
    }
    kfile_lines_walk_end(&walk);
    return found && has_who;
}

// The who line of `who` into `line`, which has room for KFILE_WHO_LINE, `who -` where `has_who` is 0. No read of a who
// line or of `who -` writes the record of no who, and the call then does not read it
static void kfile_lines_who_written(const Who *who, int has_who, char *line, embed_word room)
{
    VerbaLinea buffer_line = mmgr_line_over(line, room);
    mmgr_line_put(&buffer_line, "who ");
    if (has_who)
    {
        char code[WHO_CODE_CHARACTERS + 1u];
        who_code(*who, code, EMBED_SIZEOF(code));
        mmgr_line_put(&buffer_line, code);
    }
    else
    {
        mmgr_line_put(&buffer_line, "-");
    }
    (void)mmgr_line_finish(&buffer_line);
}

unsigned int kfile_lines_put_by(KfileLines *file, unsigned int at, const char *const *lines, unsigned int count,
                                Who who)
{
    at = (at < file->lines) ? at : file->lines;
    Who there;
    const int there_has_who = kfile_lines_who_at(file, at, &there);
    const int own =
        there_has_who && (there.source == who.source) && (there.line == who.line) && (there.program == who.program);
    // lines of the file follow where `at` is before a line that is no who line
    KfileLinesWalk walk = {0};
    const char *const next = (at < file->lines) ? kfile_lines_line(file, &walk, at) : EMBED_NULL;
    Who next_who;
    int next_has_who = 0;
    const int read = (at >= file->lines) || (next != EMBED_NULL);
    const int follows = (next != EMBED_NULL) && !kfile_lines_who_line(next, &next_who, &next_has_who);
    kfile_lines_walk_end(&walk);
    // the lines put, in one cell of pointers: the who line, the lines, and the who line that was in force
    const unsigned int put = count + (own ? 0u : 1u) + ((!own && follows) ? 1u : 0u);
    const char **const made = (const char **)platform_cell_taken(
        (unsigned long long)put * EMBED_SIZEOF(char *), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (!read || (made == EMBED_NULL))
    {
        platform_cell_released(made, platform_place_g_program_owner);
        return 0u;
    }
    char whose[KFILE_WHO_LINE];
    char again[KFILE_WHO_LINE];
    unsigned int next_made = 0u;
    if (!own)
    {
        kfile_lines_who_written(&who, 1, whose, EMBED_SIZEOF(whose));
        made[next_made] = whose;
        next_made += 1u;
    }
    for (unsigned int line = 0u; line < count; line += 1u)
    {
        made[next_made] = lines[line];
        next_made += 1u;
    }
    if (!own && follows)
    {
        kfile_lines_who_written(&there, there_has_who, again, EMBED_SIZEOF(again));
        made[next_made] = again;
        next_made += 1u;
    }
    const int ok = kfile_lines_replaced(file, at, at, made, next_made);
    platform_cell_released(made, platform_place_g_program_owner);
    return ok ? put : 0u;
}

int kfile_lines_who_tidied(KfileLines *file)
{
    KfileLinesWalk walk = {0};
    int ok = 1;
    unsigned int at = 0u;
    // the who line in force, and none before the first who line
    char in_force[KFILE_WHO_LINE] = {0};
    while (ok && (at < file->lines))
    {
        Who who;
        int has_who = 0;
        const char *const line = kfile_lines_line(file, &walk, at);
        ok = line != EMBED_NULL;
        if (!ok || !kfile_lines_who_line(line, &who, &has_who))
        {
            at += 1u;
            continue;
        }
        // the run of who lines from `at` to before `past`
        unsigned int past = at + 1u;
        int run = 1;
        while (ok && run && (past < file->lines))
        {
            const char *const after = kfile_lines_line(file, &walk, past);
            ok = after != EMBED_NULL;
            run = ok && kfile_lines_who_line(after, &who, &has_who);
            past += run ? 1u : 0u;
        }
        // each who line of the run is over no line, but the last where a line follows it
        const unsigned int dropped = (past < file->lines) ? (past - 1u) : past;
        if (ok && (dropped > at))
        {
            ok = kfile_lines_replaced(file, at, dropped, EMBED_NULL, 0u);
        }
        // the who line that the run keeps. Where it names the who in force, it says nothing, and it goes
        const char *const kept = (ok && (past < file->lines)) ? kfile_lines_line(file, &walk, at) : EMBED_NULL;
        ok = ok && ((past >= file->lines) || (kept != EMBED_NULL));
        if ((kept != EMBED_NULL) &&
            EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = kept, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = in_force,
                       .ci = EMBED_FALSE))
        {
            ok = kfile_lines_replaced(file, at, at + 1u, EMBED_NULL, 0u);
            continue;
        }
        if (kept != EMBED_NULL)
        {
            VerbaLinea in_force_line = mmgr_line_over(in_force, EMBED_SIZEOF(in_force));
            mmgr_line_put(&in_force_line, kept);
            (void)mmgr_line_finish(&in_force_line);
        }
        at += 1u;
    }
    kfile_lines_walk_end(&walk);
    return ok;
}

int kfile_lines_cut(char *text, unsigned long long size, const char ***lines, unsigned int *count) // NOSONAR
{
    *lines = EMBED_NULL;
    *count = 0u;
    unsigned int ends = 0u;
    for (const char *end = EMBED_CALL(memor.chr, MemoriaCfg, .src = text, .bytes = size, .val = '\n');
         end != EMBED_NULL; end = EMBED_CALL(memor.chr, MemoriaCfg, .src = end + 1,
                                             .bytes = size - (unsigned long long)(end + 1 - text), .val = '\n'))
    {
        ends += 1u;
    }
    const char **const cut = (const char **)platform_cell_cleared(
        (embed_word)ends + 1u, EMBED_SIZEOF(char *), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (cut == EMBED_NULL)
    {
        return 0;
    }
    const char *start = text;
    for (char *end = (char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = text, .bytes = size, .val = '\n');
         (end != EMBED_NULL) && (*count < ends);
         end = (char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = end + 1,
                                  .bytes = size - (unsigned long long)(end + 1 - text), .val = '\n'))
    {
        *end = '\0';
        cut[*count] = start;
        *count += 1u;
        start = end + 1;
    }
    *lines = cut;
    return 1;
}

// the text `before`, then `lang`, then `after`, into `token` of KLANG_NAME + 8 bytes
static void kfile_lines_token(const char *before, const char *lang, const char *after, char *token)
{
    VerbaLinea buffer_line = mmgr_line_over(token, KLANG_NAME + 8u);
    mmgr_line_put(&buffer_line, before);
    mmgr_line_put(&buffer_line, lang);
    mmgr_line_put(&buffer_line, after);
    (void)mmgr_line_finish(&buffer_line);
}

int kfile_lines_block_lines(KfileLines *file, const char *lang, unsigned int from, unsigned int *first,
                            unsigned int *past)
{
    const embed_word name = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = lang, .cap = KLANG_NAME);
    if ((name == 0u) || (name >= KLANG_NAME))
    {
        return 0;
    }
    char opener[KLANG_NAME + 8u];
    char closer[KLANG_NAME + 8u];
    kfile_lines_token("__", lang, "__(", opener);
    kfile_lines_token(")__", lang, "__", closer);
    // An opener counts one deeper, and a closer one less. The closer that brings the depth to 0 ends the block
    KfileLinesWalk walk = {0};
    unsigned int depth = 0u;
    unsigned int opened = 0u;
    int found = 0;
    int ok = 1;
    for (unsigned int at = from; ok && !found && (at < file->lines); at += 1u)
    {
        const char *const line = kfile_lines_line(file, &walk, at);
        ok = line != EMBED_NULL;
        if (ok && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = opener, .ci = EMBED_FALSE))
        {
            opened = (depth == 0u) ? at : opened;
            depth += 1u;
        }
        else if (ok && (depth != 0u) &&
                 EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = closer, .ci = EMBED_FALSE))
        {
            depth -= 1u;
            found = depth == 0u;
            *first = found ? (opened + 1u) : *first;
            *past = found ? at : *past;
        }
    }
    kfile_lines_walk_end(&walk);
    return found;
}

// A line of the file that is no who line: the hash of its text, its line, and the who in force over it. Also 1 where
// that who is a who and not `who -`, and 1 where a line written took the line
typedef struct
{
    unsigned long long hash;
    unsigned int at;
    unsigned char has_who;
    unsigned char taken;
    Who who;
} KfileLinesKept;

// the FNV-1a hash of the `length` bytes at `bytes`, each byte a step of the hash (krep_hash)
static unsigned long long kfile_lines_hash(const char *bytes, embed_word length)
{
    unsigned long long hash = 0xcbf29ce484222325ULL;
    for (embed_word at = 0u; at < length; at += 1u)
    {
        hash = (hash ^ (unsigned char)bytes[at]) * 0x100000001b3ULL;
    }
    return hash;
}

// the order of two kept lines, by their hash and then by their line
static int kfile_lines_kept_order(const void *left, const void *right)
{
    const KfileLinesKept *const one = (const KfileLinesKept *)left;
    const KfileLinesKept *const other = (const KfileLinesKept *)right;
    if (one->hash != other->hash)
    {
        return (one->hash < other->hash) ? -1 : 1;
    }
    return (one->at < other->at) ? -1 : ((one->at > other->at) ? 1 : 0);
}

// 1 where the two are one who: the same code, in the same program, at the same time
static int kfile_lines_who_equal(Who one, Who other)
{
    return (one.source == other.source) && (one.line == other.line) && (one.program == other.program) &&
           (one.time == other.time);
}

int kfile_lines_written_by(KfileLines *file, unsigned int first, const char *const *lines, unsigned int count, Who who)
{
    // Three cells on the temporary tier, each sized once at a count known before it fills. The kept lines are one
    // record for each line of the file. The lines put are at most a who line before each line. The who lines are
    // records of KFILE_WHO_LINE bytes
    const unsigned int before = file->lines;
    KfileLinesKept *const kept =
        (before == 0u)
            ? EMBED_NULL
            : (KfileLinesKept *)platform_cell_taken((unsigned long long)before * EMBED_SIZEOF(KfileLinesKept),
                                                    platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const char **const made =
        (count == 0u) ? EMBED_NULL
                      : (const char **)platform_cell_taken(2ULL * count * EMBED_SIZEOF(char *),
                                                           platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    char *const whose = (count == 0u)
                            ? EMBED_NULL
                            : (char *)platform_cell_taken((unsigned long long)count * KFILE_WHO_LINE,
                                                          platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int written =
        ((before == 0u) || (kept != EMBED_NULL)) && ((count == 0u) || ((made != EMBED_NULL) && (whose != EMBED_NULL)));
    KfileLinesWalk walk = {0};
    unsigned int kept_count = 0u;
    Who now = {0u, 0u, 0u, 0ULL};
    int now_has_who = 0;
    for (unsigned int at = 0u; written && (at < before); at += 1u)
    {
        const char *const line = kfile_lines_line(file, &walk, at);
        written = line != EMBED_NULL;
        Who read;
        int read_has_who = 0;
        if (written && kfile_lines_who_line(line, &read, &read_has_who))
        {
            now = read;
            now_has_who = read_has_who;
        }
        else if (written)
        {
            kept[kept_count] = (KfileLinesKept){
                kfile_lines_hash(line, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = line, .cap = KFILE_LINE_BYTES)),
                at, (unsigned char)now_has_who, 0u, now};
            kept_count += 1u;
        }
    }
    if (written && (kept_count != 0u))
    {
        // the room of the sort, on the temporary tier, which goes back as the sort ends
        void *const sort_room = platform_cell_taken((unsigned long long)kept_count * EMBED_SIZEOF(KfileLinesKept),
                                                    platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        written = sort_room != EMBED_NULL;
        if (written)
        {
            (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = kept, .bytes = EMBED_SIZEOF(KfileLinesKept),
                             .scratch = sort_room, .count = kept_count, .order = kfile_lines_kept_order);
        }
        platform_cell_released(sort_room, platform_place_g_program_owner);
    }
    unsigned int made_count = 0u;
    unsigned int whose_count = 0u;
    Who in_force = {0u, 0u, 0u, 0ULL};
    int in_force_has_who = 0;
    for (unsigned int line = 0u; written && (line < count); line += 1u)
    {
        // The first kept line of the hash of this line, then each kept line of that hash in the order of the file. A
        // read confirms each that no line took yet. The first that holds the same text is the match
        const unsigned long long hash = kfile_lines_hash(
            lines[line], EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = lines[line], .cap = KFILE_LINE_BYTES));
        unsigned int low = 0u;
        unsigned int high = kept_count;
        while (low < high)
        {
            const unsigned int middle = low + ((high - low) / 2u);
            low = (kept[middle].hash < hash) ? (middle + 1u) : low;
            high = (kept[middle].hash < hash) ? high : middle;
        }
        unsigned int match = kept_count;
        for (unsigned int each = low;
             written && (match == kept_count) && (each < kept_count) && (kept[each].hash == hash); each += 1u)
        {
            const char *const there = kept[each].taken ? EMBED_NULL : kfile_lines_line(file, &walk, kept[each].at);
            written = kept[each].taken || (there != EMBED_NULL);
            match = (written && !kept[each].taken &&
                     EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = there, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                .other = lines[line], .ci = EMBED_FALSE))
                        ? each
                        : match;
        }
        const int found = match != kept_count;
        if (found)
        {
            kept[match].taken = 1u;
        }
        const Who wanted = found ? kept[match].who : who;
        const int wanted_has_who = found ? (int)kept[match].has_who : 1;
        const int same =
            (wanted_has_who == in_force_has_who) && (!wanted_has_who || kfile_lines_who_equal(wanted, in_force));
        if (written && (line >= first) && !same)
        {
            char *const record = whose + ((embed_word)whose_count * KFILE_WHO_LINE);
            kfile_lines_who_written(&wanted, wanted_has_who, record, KFILE_WHO_LINE);
            whose_count += 1u;
            made[made_count] = record;
            made_count += 1u;
            in_force = wanted;
            in_force_has_who = wanted_has_who;
        }
        if (written)
        {
            made[made_count] = lines[line];
            made_count += 1u;
        }
    }
    kfile_lines_walk_end(&walk);
    written = written && kfile_lines_replaced(file, 0u, before, made, made_count);
    platform_cell_released(whose, platform_place_g_program_owner);
    platform_cell_released(made, platform_place_g_program_owner);
    platform_cell_released(kept, platform_place_g_program_owner);
    return written;
}

int kfile_line_table_taken(KfileLineTable *table, unsigned int room, embed_word bytes)
{
    kfile_line_table_free(table);
    if ((room == 0u) || (bytes == 0u))
    {
        return 1;
    }
    char *const cell = (char *)platform_cell_taken((unsigned long long)room * (EMBED_SIZEOF(char *) + bytes),
                                                   platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    table->cell = cell;
    // the pointers lie first in the cell, which the pool aligns for them
    table->line = (const char **)(void *)cell;
    table->room = room;
    table->bytes = bytes;
    table->lines = 0u;
    return 1;
}

int kfile_lines_table(KfileLines *file, KfileLineTable *table)
{
    kfile_line_table_free(table);
    if (!kfile_lines_ready(file))
    {
        return 0;
    }
    // the first walk counts the longest line, and the second copies each line into the table
    KfileLinesWalk walk = {0};
    embed_word longest = 0u;
    int read = 1;
    for (unsigned int at = 0u; read && (at < file->lines); at += 1u)
    {
        const char *const line = kfile_lines_line(file, &walk, at);
        read = line != EMBED_NULL;
        const embed_word length =
            read ? EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = line, .cap = KFILE_LINE_BYTES) : 0u;
        longest = (length > longest) ? length : longest;
    }
    read = read && kfile_line_table_taken(table, file->lines, longest + 1u);
    for (unsigned int at = 0u; read && (at < file->lines); at += 1u)
    {
        const char *const line = kfile_lines_line(file, &walk, at);
        read = (line != EMBED_NULL) && kfile_line_table_add(table, line);
    }
    kfile_lines_walk_end(&walk);
    if (!read)
    {
        kfile_line_table_free(table);
    }
    return read;
}

int kfile_line_table_add(KfileLineTable *table, const char *text)
{
    if (table->lines >= table->room)
    {
        return 0;
    }
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = table->bytes);
    if (length >= table->bytes)
    {
        return 0;
    }
    char *const record = (char *)table->cell + ((embed_word)table->room * EMBED_SIZEOF(char *)) +
                         ((embed_word)table->lines * table->bytes);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = record, .src = text, .bytes = length);
    record[length] = '\0';
    table->line[table->lines] = record;
    table->lines += 1u;
    return 1;
}

void kfile_line_table_free(KfileLineTable *table)
{
    platform_cell_released(table->cell, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = table, .bytes = EMBED_SIZEOF(*table), .val = 0);
}
