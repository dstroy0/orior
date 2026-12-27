// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// view_tidy.c: a view's text made ready for its file, and a formatter's answer written back over the lines that differ.
// Every change is one step of the view's, which one undo takes back whole
#include "view_tidy.h"

#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/editor/document.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../toolchains/format.h"
#include "view_edits.h"

// how much room the formatted text gets past twice the text it comes from
#define CLI_VIEW_FORMAT_ROOM 65536ULL

typedef struct
{
    const char *key;
    const char *text;
    char *out;
    unsigned long long size;
    unsigned long long line;
    unsigned long long at;
} ViewTidyCtx;

// the units of the line `line` of the text under `key`, 0 where there is none
EMBED_INLINE unsigned long long tidy_units(const ViewTidyCtx *args)
{
    unsigned long long count = 0ULL;
    (void)EMBED_CALL(document_line.line_units, DocumentLineUnitsCfg, .key = args->key, .line = args->line,
                     .count = &count, .dst = EMBED_NULL, .capacity = 0ULL);
    return count;
}

// the place past the line that starts at `at` of `text`, `size` bytes: the newline's place, or `size` on the last line
EMBED_INLINE unsigned long long tidy_line_end(const ViewTidyCtx *args)
{
    return EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = args->text, .at = args->at,
                      .size = args->size, .set = "\n");
}

// the lines `text`, `size` bytes, holds: one more than its newlines
EMBED_INLINE unsigned long long tidy_lines(const ViewTidyCtx *args)
{
    unsigned long long lines = 1ULL;
    unsigned long long at = 0ULL;
    while (at < args->size)
    {
        const unsigned long long end =
            EMBED_CALL(tidy_line_end, ViewTidyCtx, .text = args->text, .size = args->size, .at = at);
        if (end >= args->size)
        {
            break;
        }
        lines += 1ULL;
        at = end + 1ULL;
    }
    return lines;
}

// the place the line `line` of `text`, `size` bytes, starts at, a line the text holds
EMBED_INLINE unsigned long long tidy_line_start(const ViewTidyCtx *args)
{
    unsigned long long at = 0ULL;
    for (unsigned long long line = 0ULL; line < args->line; line += 1ULL)
    {
        at = EMBED_CALL(tidy_line_end, ViewTidyCtx, .text = args->text, .size = args->size, .at = at) + 1ULL;
    }
    return at;
}

// every carriage return before a newline in `out`, `size` bytes, taken out in place: the bytes left
EMBED_INLINE unsigned long long tidy_unix_ends(const ViewTidyCtx *args)
{
    char *const out = args->out;
    unsigned long long read = 0ULL;
    unsigned long long written = 0ULL;
    while (read < args->size)
    {
        const unsigned long long next = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = out,
                                                   .at = read, .size = args->size, .set = "\r");
        if (written != read)
        {
            memor.move_down(&(MemoriaCfg){.dst = out + written, .src = out + read, .bytes = next - read});
        }
        written += next - read;
        read = next;
        if (read >= args->size)
        {
            break;
        }
        // a carriage return before a newline goes; one on its own stays
        if ((read + 1ULL < args->size) && (out[read + 1ULL] == '\n'))
        {
            read += 1ULL;
        }
        else
        {
            out[written] = '\r';
            written += 1ULL;
            read += 1ULL;
        }
    }
    return written;
}

// The edits a tidy works out: the ask, the edits and their count, and whether the cells could meet them
typedef struct
{
    const CliViewTidyCfg *ask;
    Edit *edits;
    unsigned int count;
    int failed;
} ViewTidied;

// the edits that tidy the text the document gives, worked out and kept for the tidy to apply
static void view_tidy_read(const EachTextLengthCfg *args)
{
    ViewTidied *const tidied = (ViewTidied *)args->context;
    const CliViewTidyCfg *const ask = tidied->ask;
    const char *const text = args->text;
    const unsigned long long size = args->length;
    const unsigned long long lines = EMBED_CALL(tidy_lines, ViewTidyCtx, .text = text, .size = size);
    Edit *const edits = g_platform_guard->temporary_buf_alloc((lines + 1ULL) * EMBED_SIZEOF(Edit), g_view_owner);
    if (edits == EMBED_NULL)
    {
        mmgr_line_put(ask->err_msg, command_line_message("view-tidy.cells-cannot-meet-edits"));
        tidied->failed = 1;
        return;
    }
    unsigned int count = 0u;
    unsigned long long at = 0ULL;
    for (unsigned long long line = 0ULL; line < lines; line += 1ULL)
    {
        const unsigned long long end = EMBED_CALL(tidy_line_end, ViewTidyCtx, .text = text, .size = size, .at = at);
        const unsigned long long units = EMBED_CALL(tidy_units, ViewTidyCtx, .key = ask->key, .line = line);
        // the blanks at the line's end are ASCII, each one unit
        const unsigned long long retained = EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg,
                                                       .text = text + at, .at = end - at, .set = " \t");
        const unsigned long long blanks = end - at - retained;
        if (ask->trim && (blanks != 0ULL) && (units >= blanks))
        {
            edits[count] = (Edit){{line, units - blanks}, {line, units}, "", 0ULL};
            count += 1u;
        }
        if ((end >= size) && ask->final_newline && (size != 0ULL) && (text[size - 1ULL] != '\n'))
        {
            edits[count] = (Edit){{line, units}, {line, units}, "\n", 1ULL};
            count += 1u;
        }
        at = end + 1ULL;
    }
    tidied->edits = edits;
    tidied->count = count;
}

int cli_view_tidy(const CliViewTidyCfg *args)
{
    ViewTidied tidied = {args, EMBED_NULL, 0u, 0};
    if (!EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = view_tidy_read,
                    .context = &tidied))
    {
        // a paged text, or none: nothing to tidy
        return 1;
    }
    if (tidied.failed)
    {
        return 0;
    }
    const int applied =
        (tidied.count == 0u) || EMBED_CALL(cli_view_edits.apply, CliViewEditsCfg, .key = args->key,
                                           .edit = tidied.edits, .count = tidied.count, .err_msg = args->err_msg);
    g_platform_guard->buf_release(tidied.edits, g_view_owner);
    return applied;
}

// The edit a replace works out: the ask, the edit, and whether the two texts are the same
typedef struct
{
    const CliViewReplaceCfg *ask;
    Edit edit;
    int same;
} ViewReplaced;

// the one edit that turns the text the document gives into the ask's text, worked out and kept for the replace to
// apply
static void view_replace_read(const EachTextLengthCfg *args)
{
    ViewReplaced *const replaced = (ViewReplaced *)args->context;
    const CliViewReplaceCfg *const ask = replaced->ask;
    const char *const before = args->text;
    const unsigned long long size = args->length;
    const char *const after = ask->text;
    const unsigned long long after_size = ask->length;
    // the lines alike at the texts' starts, each followed by a newline in both
    unsigned long long prefix = 0ULL;
    unsigned long long before_at = 0ULL;
    unsigned long long after_at = 0ULL;
    for (;;)
    {
        const unsigned long long before_end =
            EMBED_CALL(tidy_line_end, ViewTidyCtx, .text = before, .size = size, .at = before_at);
        const unsigned long long after_end =
            EMBED_CALL(tidy_line_end, ViewTidyCtx, .text = after, .size = after_size, .at = after_at);
        if ((before_end >= size) || (after_end >= after_size) || ((before_end - before_at) != (after_end - after_at)) ||
            (memor.cmp(&(MemoriaCfg){
                 .src = before + before_at, .other = after + after_at, .bytes = before_end - before_at}) != 0))
        {
            break;
        }
        prefix += 1ULL;
        before_at = before_end + 1ULL;
        after_at = after_end + 1ULL;
    }
    const unsigned long long before_lines = EMBED_CALL(tidy_lines, ViewTidyCtx, .text = before, .size = size);
    const unsigned long long after_lines = EMBED_CALL(tidy_lines, ViewTidyCtx, .text = after, .size = after_size);
    // the lines alike at the texts' ends, each whole, none of the prefix among them
    unsigned long long suffix = 0ULL;
    unsigned long long before_stop = size;
    unsigned long long after_stop = after_size;
    while ((prefix + suffix < before_lines) && (prefix + suffix < after_lines))
    {
        const unsigned long long before_start = EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg,
                                                           .text = before, .at = before_stop, .set = "\n");
        const unsigned long long after_start = EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg,
                                                          .text = after, .at = after_stop, .set = "\n");
        if (((before_stop - before_start) != (after_stop - after_start)) ||
            (memor.cmp(&(MemoriaCfg){.src = before + before_start,
                                     .other = after + after_start,
                                     .bytes = before_stop - before_start}) != 0))
        {
            break;
        }
        suffix += 1ULL;
        if ((before_start == 0ULL) || (after_start == 0ULL))
        {
            break;
        }
        before_stop = before_start - 1ULL;
        after_stop = after_start - 1ULL;
    }
    if ((prefix + suffix == before_lines) && (prefix + suffix == after_lines))
    {
        replaced->same = 1;
        return;
    }
    // the lines of the text from `prefix` to before `before_lines - suffix`, replaced by the other's from `prefix` to
    // before `after_lines - suffix`. They are whole lines with their newlines where lines follow the run, else to the
    // text's end
    const unsigned long long after_from =
        EMBED_CALL(tidy_line_start, ViewTidyCtx, .text = after, .size = after_size, .line = prefix);
    if (suffix != 0ULL)
    {
        const unsigned long long after_to =
            EMBED_CALL(tidy_line_start, ViewTidyCtx, .text = after, .size = after_size, .line = after_lines - suffix);
        replaced->edit =
            (Edit){{prefix, 0ULL}, {before_lines - suffix, 0ULL}, after + after_from, after_to - after_from};
    }
    else
    {
        const unsigned long long last_units =
            EMBED_CALL(tidy_units, ViewTidyCtx, .key = ask->key, .line = before_lines - 1ULL);
        replaced->edit =
            (Edit){{prefix, 0ULL}, {before_lines - 1ULL, last_units}, after + after_from, after_size - after_from};
    }
}

int cli_view_replace(const CliViewReplaceCfg *args)
{
    ViewReplaced replaced = {args, {{0ULL, 0ULL}, {0ULL, 0ULL}, "", 0ULL}, 0};
    if (!EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = view_replace_read,
                    .context = &replaced))
    {
        mmgr_line_put(args->err_msg, command_line_message("view-tidy.no-text-read-whole"));
        return 0;
    }
    return replaced.same || EMBED_CALL(cli_view_edits.apply, CliViewEditsCfg, .key = args->key, .edit = &replaced.edit,
                                       .count = 1u, .err_msg = args->err_msg);
}

int cli_view_difference(const CliViewDifferenceCfg *args)
{
    const CliViewReplaceCfg ask = {
        .key = args->key,
        .text = args->file,
        .length = EMBED_CALL(tidy_unix_ends, ViewTidyCtx, .out = args->file, .size = args->length)};
    ViewReplaced replaced = {&ask, {{0ULL, 0ULL}, {0ULL, 0ULL}, "", 0ULL}, 0};
    const int read = EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = view_replace_read,
                                .context = &replaced);
    *args->edit = replaced.edit;
    *args->same = replaced.same;
    return read;
}

// The text a format makes: the ask, the formatted text's cell and its length, whether the formatter ran, and whether
// the text fit
typedef struct
{
    const CliViewFormatCfg *ask;
    char *formatted;
    unsigned long long length;
    int ran;
    int fits;
} ViewFormatted;

// the text the document gives run through the formatter into a cell kept for the format to put in place
static void view_format_read(const EachTextLengthCfg *args)
{
    ViewFormatted *const formatted = (ViewFormatted *)args->context;
    const CliViewFormatCfg *const ask = formatted->ask;
    const unsigned long long capacity = (args->length * 2ULL) + CLI_VIEW_FORMAT_ROOM;
    formatted->formatted = g_platform_guard->temporary_buf_alloc(capacity, g_view_owner);
    if (formatted->formatted == EMBED_NULL)
    {
        mmgr_line_put(ask->err_msg, command_line_message("view-tidy.cells-cannot-meet-formatted"));
        return;
    }
    VerbaLinea out = {formatted->formatted, capacity, 0ULL};
    formatted->ran =
        EMBED_CALL(cli_format_path.format, CliFormatPathCfg, .path = ask->full, .language = ask->language,
                   .text = args->text, .length = args->length, .out = &out, .raw = 1, .err_msg = ask->err_msg);
    formatted->fits = mmgr_line_ok(&out);
    formatted->length = out.at;
}

int cli_view_format(const CliViewFormatCfg *args)
{
    ViewFormatted text = {args, EMBED_NULL, 0ULL, 0, 0};
    if (!EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = view_format_read,
                    .context = &text))
    {
        mmgr_line_put(args->err_msg, command_line_message("view-tidy.no-text-read-whole"));
        return 0;
    }
    char *const formatted = text.formatted;
    if (formatted == EMBED_NULL)
    {
        return 0;
    }
    int replaced = 0;
    if (text.ran && !text.fits)
    {
        mmgr_line_put(args->err_msg, command_line_message("view-tidy.not-enough-memory-formatted"));
    }
    else if (text.ran)
    {
        const unsigned long long length =
            EMBED_CALL(tidy_unix_ends, ViewTidyCtx, .out = formatted, .size = text.length);
        replaced = EMBED_CALL(cli_view_replace_table.replace, CliViewReplaceCfg, .key = args->key, .text = formatted,
                              .length = length, .err_msg = args->err_msg);
    }
    g_platform_guard->buf_release(formatted, g_view_owner);
    return replaced;
}
