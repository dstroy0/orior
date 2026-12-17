// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// latex_include.c: a LaTeX text with the texts that it reads put in the places of the commands that read them. This
// comes before the definitions and the expansion read it. The plugin's commands name the commands that read, as
// latex_command_reads gives them.
//
// A command that reads a file, as \input, \include and \InputIfFileExists, gives way to the file. A name with no file
// of its own takes the ending .tex first, as TeX takes it. Each name reads from the folder of the text's own file. A
// name that the folder does not hold reads the plugin's file of that name, as size10.clo.
//
// A command that loads a package or a class stays. The plugin's text for each package or class that it names comes
// after it. LaTeX reads a .sty or a .cls file there. A package that loads once does not load again. Marks of the join
// go about each such text, with the name and the options of its command. The plugin's kernel comes before the text, as
// LaTeX reads its kernel before a document.
//
// A first walk reads each text once into a temporary cell at its size, in the order of the commands. The texts that a
// text reads come in their turn after it. A second walk counts the joined text. Then the call takes one temporary cell
// at that count, and a third walk fills it. The texts go once the joined text holds them.
//
// The lines that a text brings in are lines of the joined text and of no line of the source. Each command that reads a
// text leaves a span, and the kernel leaves one before the first line. The span holds its first line of the joined text
// that the text adds, and how many it adds. Then the source's line of the command. The layout reads a line of the
// joined text back to the source's line through the spans
#include "latex_internal.h"

#include "../../../../includes/text/text.h"

// One text that a command reads: its bytes in a temporary cell and their count. NULL bytes where no text is there
typedef struct
{
    char *bytes;
    unsigned int length;
} IncludeFile;

static IncludeFile s_files[LATEX_INCLUDES];
static unsigned int s_file_count;
// the plugin's kernel, NULL bytes where the plugin has none
static IncludeFile s_kernel;
// the names of the packages and the classes that the first walk loaded, and how many
static char s_loaded[LATEX_INCLUDES][LATEX_NAME];
static unsigned int s_loaded_count;

// One command that reads: its kind, and the range of the name that it reads, or of the names of the packages that it
// loads. Then the range of the options of a package or a class. For \InputIfFileExists, the ranges of the text that it
// sets where the file is there and where it is not. Then the place past the command
typedef struct
{
    unsigned int kind;
    unsigned int name[2];
    unsigned int options[2];
    unsigned int then[2];
    unsigned int other[2];
    unsigned int past;
} IncludeCommand;

typedef struct
{
    const char *text;
    unsigned int length;
    unsigned int depth;
    const char *folder;
    char *out;
    unsigned long long *at;
    unsigned int *lines;
    unsigned int *next;
    unsigned int *added;
    const char *bytes;
    unsigned long long count;
    const IncludeCommand *command;
} IncludeCtx;

// `count` bytes of `bytes` put after the joined text, counted alone where `out` is NULL. Their newlines go into `lines`
EMBED_INLINE void include_put(const IncludeCtx *args)
{
    if (args->count == 0ULL)
    {
        return;
    }
    if (args->out != NULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = args->out + *args->at, .src = args->bytes, .bytes = (embed_word)args->count});
    }
    *args->at += args->count;
    // a text that the preview sets out is far shorter than four gigabytes, and so is its count of lines
    *args->lines += (unsigned int)EMBED_CALL(cli_text_size_byte.count, CliTextSizeByteCfg, .text = args->bytes,
                                             .size = args->count, .byte = '\n');
}

// The argument of one group at `from` of the text now, or for \input a name that runs to a blank. Its range goes into
// `range_out`. The return is the place past it
static unsigned int include_argument(unsigned int from, unsigned int to, int bare, unsigned int range_out[2])
{
    const char *const text = g_cli_latex.text;
    const unsigned int at = latex_blank_end(from, to);
    if ((at < to) && (text[at] == '{'))
    {
        const unsigned int close = latex_group_end(at, to);
        range_out[0] = at + 1u;
        range_out[1] = close;
        return (close < to) ? close + 1u : to;
    }
    if (!bare || (at >= to) || (text[at] == '\\'))
    {
        range_out[0] = at;
        range_out[1] = at;
        return at;
    }
    const unsigned int end = (unsigned int)EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg,
                                                      .text = text, .at = at, .size = to, .set = " \t\n%{}\\");
    range_out[0] = at;
    range_out[1] = end;
    return end;
}

// the command whose backslash is at `at` of the text now read into `command_out`, its kind LATEX_READS_NONE where it
// reads nothing. The return is the place past its name, or past the whole command where it reads
static unsigned int include_command(unsigned int at, unsigned int to, IncludeCommand *command_out)
{
    const char *const text = g_cli_latex.text;
    const unsigned int name = at + 1u;
    const unsigned int name_end = latex_name_end(name, to);
    *command_out = (IncludeCommand){.kind = LATEX_READS_NONE, .past = name_end};
    const unsigned int kind = latex_command_reads(text + name, name_end - name);
    if (kind == LATEX_READS_NONE)
    {
        return name_end;
    }
    unsigned int from = name_end;
    if ((kind == LATEX_READS_PACKAGE) || (kind == LATEX_READS_CLASS))
    {
        // the options of a package or a class go to its text through the mark of the join
        const unsigned int open = latex_blank_end(from, to);
        if ((open < to) && (text[open] == '['))
        {
            const unsigned int close = latex_bracket_end(open, to);
            command_out->options[0] = open + 1u;
            command_out->options[1] = close;
            from = (close < to) ? close + 1u : to;
        }
    }
    unsigned int past = include_argument(from, to, kind == LATEX_READS_INPUT, command_out->name);
    if (command_out->name[1] <= command_out->name[0])
    {
        return name_end;
    }
    if (kind == LATEX_READS_IF_EXISTS)
    {
        past = include_argument(past, to, 0, command_out->then);
        past = include_argument(past, to, 0, command_out->other);
    }
    command_out->kind = kind;
    command_out->past = past;
    return past;
}

// The next name of a list of names split at its commas, from `at` to before `to` of the text now. The name's range
// without the blanks about it goes into `name_out`. The return is the place past its comma
static unsigned int include_list_next(unsigned int at, unsigned int to, unsigned int name_out[2])
{
    const char *const text = g_cli_latex.text;
    const unsigned int start = (unsigned int)EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg,
                                                        .text = text, .at = at, .size = to, .set = " \t\n");
    const unsigned int comma = (unsigned int)EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg,
                                                        .text = text, .at = start, .size = to, .set = ", \t\n");
    name_out[0] = start;
    name_out[1] = comma;
    const unsigned int after = (unsigned int)EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg,
                                                        .text = text, .at = comma, .size = to, .set = ",");
    return (after < to) ? after + 1u : to;
}

// The text of `length` bytes that the plugin holds under `name` of `table` read into a temporary cell at its size. A
// name of NULL reads the table itself. NULL bytes where the plugin has no such text
static IncludeFile include_lines_read(const char *table, const char *name, unsigned int length)
{
    unsigned long long size = 0ULL;
    if (!latex_lines_read(&(LatexLinesCfg){.table = table, .name = name, .name_length = length, .bytes_out = &size}) ||
        (size == 0ULL) || (size >= 0x10000000ULL))
    {
        return (IncludeFile){NULL, 0u};
    }
    char *const bytes = g_platform_guard->temporary_buf_alloc(size + 1ULL, g_cli_preview_owner);
    unsigned long long got = 0ULL;
    if ((bytes == NULL) ||
        !latex_lines_read(&(LatexLinesCfg){.table = table,
                                           .name = name,
                                           .name_length = length,
                                           .out = bytes,
                                           .capacity = size + 1ULL,
                                           .bytes_out = &got}) ||
        (got != size))
    {
        g_platform_guard->buf_release(bytes, g_cli_preview_owner);
        return (IncludeFile){NULL, 0u};
    }
    // the size is under the bound above, inside a word
    return (IncludeFile){bytes, (unsigned int)size};
}

static void include_folder_read(const IncludeCtx *args, IncludeFile *file);

// The file that the name of `command` names, read from the folder into a temporary cell at its size and kept after the
// files read. It takes the ending .tex first, then the name as it stands. The plugin's file of the name comes where
// the folder holds none, as TeX finds the files of its distribution. A file that neither holds keeps NULL bytes
static void include_file_read(const IncludeCtx *args)
{
    IncludeFile *const file = &s_files[s_file_count];
    s_file_count += 1u;
    *file = (IncludeFile){NULL, 0u};
    const unsigned int name_length = args->command->name[1] - args->command->name[0];
    include_folder_read(args, file);
    if (file->bytes == NULL)
    {
        *file = include_lines_read("files", g_cli_latex.text + args->command->name[0], name_length);
    }
}

// The file that the name of `command` names, read from the folder into `file`, where the folder holds it
static void include_folder_read(const IncludeCtx *args, IncludeFile *file)
{
    const unsigned int name_length = args->command->name[1] - args->command->name[0];
    if ((args->folder == NULL) || (name_length + 6u >= CLI_PATH_MAX_LEN))
    {
        return;
    }
    char path[CLI_PATH_MAX_LEN];
    for (unsigned int ending = 0u; (ending < 2u) && (file->bytes == NULL); ending += 1u)
    {
        VerbaLinea line = {path, sizeof(path), 0ULL};
        mmgr_line_put(&line, args->folder);
        mmgr_line_ch(&line, '/');
        (void)mmgr_line_put_n(&line, g_cli_latex.text + args->command->name[0], name_length);
        mmgr_line_put(&line, (ending == 0u) ? ".tex" : "");
        unsigned long long size = 0ULL;
        if ((mmgr_line_finish(&line) == 0ULL) || !platform_file_size(path, &size) || (size >= 0x10000000ULL))
        {
            continue;
        }
        char *const bytes = g_platform_guard->temporary_buf_alloc(size + 1ULL, g_cli_preview_owner);
        unsigned long long got = 0ULL;
        if ((bytes != NULL) && platform_file_read(path, bytes, size + 1ULL, &got))
        {
            // the size is under the bound above, inside a word
            *file = (IncludeFile){bytes, (unsigned int)got};
        }
        else
        {
            g_platform_guard->buf_release(bytes, g_cli_preview_owner);
        }
    }
}

// Whether the package or class named from `from` to before `to` of the text now loaded before. Where it did not, the
// call keeps the name as loaded. A name past the bound of a name, or past the bound of the table, counts as loaded
static int include_loaded(unsigned int from, unsigned int to)
{
    const unsigned int length = to - from;
    if ((length + 1u >= LATEX_NAME) || (s_loaded_count >= LATEX_INCLUDES))
    {
        return 1;
    }
    for (unsigned int at = 0u; at < s_loaded_count; at += 1u)
    {
        if ((cellul.len(&(CatenaFinitaCfg){.src = s_loaded[at], .cap = LATEX_NAME}) == length) &&
            (memor.cmp(&(MemoriaCfg){.src = s_loaded[at], .other = g_cli_latex.text + from, .bytes = length}) == 0))
        {
            return 1;
        }
    }
    memor.cpy(&(MemoriaCfg){.dst = s_loaded[s_loaded_count], .src = g_cli_latex.text + from, .bytes = length});
    s_loaded[s_loaded_count][length] = '\0';
    s_loaded_count += 1u;
    return 0;
}

static void include_read(const IncludeCtx *args);

// The text that the slot `read` holds walked in its turn, where it is there and the walk is not too deep. The text now
// is `args`'s own again after it
static void include_slot_walked(const IncludeCtx *args, unsigned int read)
{
    if ((s_files[read].bytes != NULL) && (args->depth + 1u < LATEX_INCLUDE_DEPTH))
    {
        include_read(&(IncludeCtx){.text = s_files[read].bytes,
                                   .length = s_files[read].length,
                                   .depth = args->depth + 1u,
                                   .folder = args->folder});
    }
}

// The texts of the packages or the class that `command` names read into the table, each in its slot, and each walked
// in its turn. A package that loaded before takes a slot with no text
static void include_packages_read(const IncludeCtx *args, const IncludeCommand *command)
{
    const char *const table = (command->kind == LATEX_READS_CLASS) ? "classes" : "packages";
    for (unsigned int at = command->name[0]; (at < command->name[1]) && (s_file_count < LATEX_INCLUDES);)
    {
        unsigned int name[2];
        at = include_list_next(at, command->name[1], name);
        if (name[1] <= name[0])
        {
            continue;
        }
        const unsigned int read = s_file_count;
        s_files[read] = include_loaded(name[0], name[1])
                            ? (IncludeFile){NULL, 0u}
                            : include_lines_read(table, args->text + name[0], name[1] - name[0]);
        s_file_count += 1u;
        include_slot_walked(args, read);
        g_cli_latex.text = args->text;
        g_cli_latex.length = args->length;
    }
}

// The text of `args` walked once: each command that reads reads its texts into the table and walks each in its turn. A
// comment reads nothing. The walk stops where the table fills, and goes no deeper than LATEX_INCLUDE_DEPTH texts
static void include_read(const IncludeCtx *args)
{
    const char *const text = args->text;
    unsigned int at = 0u;
    while (at < args->length)
    {
        g_cli_latex.text = text;
        g_cli_latex.length = args->length;
        at = (unsigned int)EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = text, .at = at,
                                      .size = args->length, .set = "\\%");
        if (at >= args->length)
        {
            return;
        }
        if (text[at] == '%')
        {
            at = (unsigned int)EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = text,
                                          .at = at, .size = args->length, .set = "\n");
            continue;
        }
        IncludeCommand command;
        at = include_command(at, args->length, &command);
        if ((command.kind == LATEX_READS_NONE) || (s_file_count >= LATEX_INCLUDES))
        {
            continue;
        }
        if ((command.kind == LATEX_READS_PACKAGE) || (command.kind == LATEX_READS_CLASS))
        {
            include_packages_read(args, &command);
            continue;
        }
        const unsigned int read = s_file_count;
        include_file_read(&(IncludeCtx){.folder = args->folder, .command = &command});
        include_slot_walked(args, read);
    }
}

static void include_join(const IncludeCtx *args);
static void include_slot_joined(const IncludeCtx *args);

// The text of the slot `*args->next` for the package or the class named from `name[0]` to before `name[1]` written
// out, and the slot passed. Marks of the join go about a text that is there:
// \@pushfilename[options]{name} before it and \@popfilename after it. The expansion reads the options of the
// command that loads it from them. No mark holds a newline, and so the lines stay as they are
static void include_marked_joined(const IncludeCtx *args, const unsigned int name[2])
{
    const IncludeFile *const file = &s_files[*args->next];
    const int marked = (file->bytes != NULL) && (args->depth + 1u < LATEX_INCLUDE_DEPTH);
    const char *const text = args->text;
    const unsigned int *const options = args->command->options;
    if (marked)
    {
        EMBED_CALL(include_put, IncludeCtx, .out = args->out, .at = args->at, .lines = args->lines,
                   .bytes = "\\@pushfilename[", .count = 15ULL);
        EMBED_CALL(include_put, IncludeCtx, .out = args->out, .at = args->at, .lines = args->lines,
                   .bytes = text + options[0], .count = options[1] - options[0]);
        EMBED_CALL(include_put, IncludeCtx, .out = args->out, .at = args->at, .lines = args->lines, .bytes = "]{",
                   .count = 2ULL);
        EMBED_CALL(include_put, IncludeCtx, .out = args->out, .at = args->at, .lines = args->lines,
                   .bytes = text + name[0], .count = name[1] - name[0]);
        EMBED_CALL(include_put, IncludeCtx, .out = args->out, .at = args->at, .lines = args->lines, .bytes = "}",
                   .count = 1ULL);
    }
    include_slot_joined(args);
    if (marked)
    {
        EMBED_CALL(include_put, IncludeCtx, .out = args->out, .at = args->at, .lines = args->lines,
                   .bytes = "\\@popfilename ", .count = 14ULL);
    }
}

// The text of the slot `*args->next` written out where it is there and the walk is not too deep, and the slot passed.
// The text now is `args`'s own again after it
static void include_slot_joined(const IncludeCtx *args)
{
    const IncludeFile *const file = &s_files[*args->next];
    *args->next += 1u;
    if ((file->bytes != NULL) && (args->depth + 1u < LATEX_INCLUDE_DEPTH))
    {
        include_join(&(IncludeCtx){.text = file->bytes,
                                   .length = file->length,
                                   .depth = args->depth + 1u,
                                   .out = args->out,
                                   .at = args->at,
                                   .lines = args->lines,
                                   .next = args->next,
                                   .added = args->added});
        g_cli_latex.text = args->text;
        g_cli_latex.length = args->length;
    }
}

// The text of `args` written out with each text that a command reads in its place, in the order of the first walk. A
// command that loads packages stays, and their texts come after it. A command at the top level leaves a span of the
// lines that its texts add
static void include_join(const IncludeCtx *args)
{
    const char *const text = args->text;
    unsigned int at = 0u;
    while (at < args->length)
    {
        g_cli_latex.text = text;
        g_cli_latex.length = args->length;
        unsigned int next = (unsigned int)EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg,
                                                     .text = text, .at = at, .size = args->length, .set = "\\%");
        if ((next < args->length) && (text[next] == '%'))
        {
            next = (unsigned int)EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = text,
                                            .at = next, .size = args->length, .set = "\n");
            EMBED_CALL(include_put, IncludeCtx, .out = args->out, .at = args->at, .lines = args->lines,
                       .bytes = text + at, .count = next - at);
            at = next;
            continue;
        }
        EMBED_CALL(include_put, IncludeCtx, .out = args->out, .at = args->at, .lines = args->lines, .bytes = text + at,
                   .count = next - at);
        if (next >= args->length)
        {
            return;
        }
        IncludeCommand command;
        const unsigned int past = include_command(next, args->length, &command);
        if ((command.kind == LATEX_READS_NONE) || (*args->next >= s_file_count))
        {
            EMBED_CALL(include_put, IncludeCtx, .out = args->out, .at = args->at, .lines = args->lines,
                       .bytes = text + next, .count = past - next);
            at = past;
            continue;
        }
        const int loads = (command.kind == LATEX_READS_PACKAGE) || (command.kind == LATEX_READS_CLASS);
        if (loads)
        {
            EMBED_CALL(include_put, IncludeCtx, .out = args->out, .at = args->at, .lines = args->lines,
                       .bytes = text + next, .count = past - next);
        }
        const unsigned int line = *args->lines;
        if (loads)
        {
            IncludeCtx marking = *args;
            marking.command = &command;
            for (unsigned int name_at = command.name[0]; (name_at < command.name[1]) && (*args->next < s_file_count);)
            {
                unsigned int name[2];
                name_at = include_list_next(name_at, command.name[1], name);
                if (name[1] > name[0])
                {
                    include_marked_joined(&marking, name);
                }
            }
        }
        else
        {
            const IncludeFile *const file = &s_files[*args->next];
            if (command.kind == LATEX_READS_IF_EXISTS)
            {
                const unsigned int *const kept = (file->bytes != NULL) ? command.then : command.other;
                EMBED_CALL(include_put, IncludeCtx, .out = args->out, .at = args->at, .lines = args->lines,
                           .bytes = text + kept[0], .count = kept[1] - kept[0]);
            }
            // \include starts its file on a page of its own, and ends that page after it
            const char *const clear = (command.kind == LATEX_READS_INCLUDE) ? "\\clearpage " : "";
            const unsigned long long clear_bytes = (command.kind == LATEX_READS_INCLUDE) ? 11ULL : 0ULL;
            EMBED_CALL(include_put, IncludeCtx, .out = args->out, .at = args->at, .lines = args->lines, .bytes = clear,
                       .count = clear_bytes);
            include_slot_joined(args);
            EMBED_CALL(include_put, IncludeCtx, .out = args->out, .at = args->at, .lines = args->lines, .bytes = clear,
                       .count = clear_bytes);
        }
        if ((args->depth == 0u) && (args->out != NULL) && (*args->lines != line) &&
            (g_cli_latex.spans < LATEX_INCLUDES))
        {
            g_cli_latex.span[g_cli_latex.spans] = (LatexSpan){.first = line + 1u,
                                                              .count = *args->lines - line,
                                                              .source = line - *args->added,
                                                              .before = *args->added};
            g_cli_latex.spans += 1u;
        }
        *args->added += (args->depth == 0u) ? (*args->lines - line) : 0u;
        at = command.past;
    }
}

// the texts read released, newest first, and the kernel after them
static void include_files_released(void)
{
    while (s_file_count != 0u)
    {
        s_file_count -= 1u;
        g_platform_guard->buf_release(s_files[s_file_count].bytes, g_cli_preview_owner);
        s_files[s_file_count] = (IncludeFile){NULL, 0u};
    }
    g_platform_guard->buf_release(s_kernel.bytes, g_cli_preview_owner);
    s_kernel = (IncludeFile){NULL, 0u};
}

// The kernel and the text joined into `out`, NULL to count alone, at `at_out` bytes and `lines_out` lines. The kernel
// walks one deep, so that its commands leave no span of their own, and leaves one span of its lines
static void include_whole_joined(const char *text, unsigned int length, char *out, unsigned long long *at_out)
{
    unsigned int lines = 0u;
    unsigned int next = 0u;
    unsigned int added = 0u;
    if (s_kernel.bytes != NULL)
    {
        include_join(&(IncludeCtx){.text = s_kernel.bytes,
                                   .length = s_kernel.length,
                                   .depth = 1u,
                                   .out = out,
                                   .at = at_out,
                                   .lines = &lines,
                                   .next = &next,
                                   .added = &added});
        if ((out != NULL) && (lines != 0u))
        {
            g_cli_latex.span[0] = (LatexSpan){.first = 1u, .count = lines, .source = 0u, .before = 0u};
            g_cli_latex.spans = 1u;
        }
        added = lines;
        g_cli_latex.kernel_lines = lines;
    }
    include_join(&(IncludeCtx){
        .text = text, .length = length, .out = out, .at = at_out, .lines = &lines, .next = &next, .added = &added});
}

char *latex_joined(const char *text, unsigned int length, const char *folder, unsigned int *length_out)
{
    *length_out = length;
    g_cli_latex.spans = 0u;
    g_cli_latex.kernel_lines = 0u;
    s_file_count = 0u;
    s_loaded_count = 0u;
    s_kernel = include_lines_read("kernel", NULL, 0u);
    if (s_kernel.bytes != NULL)
    {
        include_read(&(IncludeCtx){.text = s_kernel.bytes, .length = s_kernel.length, .depth = 1u, .folder = folder});
    }
    include_read(&(IncludeCtx){.text = text, .length = length, .depth = 0u, .folder = folder});
    if ((s_file_count == 0u) && (s_kernel.bytes == NULL))
    {
        return NULL;
    }
    unsigned long long counted = 0ULL;
    include_whole_joined(text, length, NULL, &counted);
    char *const joined =
        (counted < 0xfffffff0ULL) ? g_platform_guard->temporary_buf_alloc(counted + 1ULL, g_cli_preview_owner) : NULL;
    if (joined == NULL)
    {
        include_files_released();
        return NULL;
    }
    unsigned long long written = 0ULL;
    g_cli_latex.spans = 0u;
    include_whole_joined(text, length, joined, &written);
    joined[written] = '\0';
    include_files_released();
    // the count is under the bound above, inside a word
    *length_out = (unsigned int)written;
    return joined;
}

unsigned int latex_line_source(unsigned int line)
{
    unsigned int low = 0u;
    unsigned int high = g_cli_latex.spans;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (g_cli_latex.span[middle].first <= line)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    if (low == 0u)
    {
        return line;
    }
    const LatexSpan *const span = &g_cli_latex.span[low - 1u];
    return (line < span->first + span->count) ? span->source : line - (span->before + span->count);
}
