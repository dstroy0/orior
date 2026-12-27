// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cli_quick.c: the quick open's whole logic. The typed text is in a cell with its size. Each change of it asks for the
// rows anew. The call writes them into a cell for that ask alone, CLI_QUICK_MAX of them at max, then into one cell with
// their size. Each row is a set of offsets into the cell's text and its marks.
//
// The call reads the menus' commands once into a cell with their size. It finds the best rows of a type in one pass,
// into a bounded list in score order. A binary search finds a row's place in it.
#include "embed_types.h"
#include "quick.h"

#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/develop/editor/view.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/command_line/commands.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../machine/recent.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "files.h"
#include "files_internal.h"

// the sentences of the rows that go nowhere, the details, and the field's sentences while the text is empty
#define QUICK_READING command_line_message("quick.reading")
#define QUICK_LINE_NONE command_line_message("quick.line-none")
#define QUICK_SYMBOLS_NONE command_line_message("quick.symbols-none")
#define QUICK_TREE_NONE command_line_message("quick.tree-none")
#define QUICK_OPENED command_line_message("quick.recently-opened")
#define QUICK_USED command_line_message("quick.recently-used")
#define QUICK_NO_COMMANDS command_line_message("quick.no-matching-commands")
#define QUICK_NO_RESULTS command_line_message("quick.no-matching-results")
#define QUICK_FILES command_line_message("quick.files")
#define QUICK_SYMBOLS command_line_message("quick.symbols")
#define QUICK_ACTIONS command_line_message("quick.actions")

// The max bytes of one row's texts, the max commands the menus carry, and the max lists of rows a read holds at once.
// Then the score a command run lately has over one run before it, with nothing typed
#define QUICK_ROW_BYTES (3u * PATH_MAX_LEN)
#define QUICK_COMMANDS 2048u
#define QUICK_LISTS 256u
#define QUICK_RECENT_SCORE 1000.0

// The commands that open the quick open, and what each puts first in the typed text. Then the one that opens Quick
// Open, and Quick Open Recent, which reads files as Go to File does. With no text it lists the files opened last first
#define QUICK_OPENERS 7u
static const char *const s_openers[QUICK_OPENERS] = {
    "file", "palette", "line", "symbol", "symbol-in-workspace", "quick-open", "quick-open-recent"};
static const char *const s_prefixes[QUICK_OPENERS] = {"", ">", ":", "@", "#", "", ""};
#define QUICK_OPENER_EVERYWHERE 5u
#define QUICK_OPENER_RECENT 6u

// the keys that edit the typed text: Backspace, Delete, Left, Right, Home, End and the paste
#define QUICK_KEYS 7u

// A row as it is in its cell. It holds its type, and its label, detail and keys, each an offset into the cell's text
// with its bytes. Its marks come next: the first is an offset into the cell's marks, the label's pairs then the
// detail's. Then what it opens, a path or a command word, as an offset with its bytes. Last, the place in the path
// where `placed`
typedef struct
{
    unsigned int type;
    unsigned int label;
    unsigned int label_length;
    unsigned int detail;
    unsigned int detail_length;
    unsigned int keys;
    unsigned int keys_length;
    unsigned int marks;
    unsigned int label_marks;
    unsigned int detail_marks;
    unsigned int target;
    unsigned int target_length;
    unsigned int line;
    unsigned int column;
    int placed;
} QuickRow;

// A command of the menus: the title of its menu, how many characters the title has, and the item
typedef struct
{
    const char *title;
    unsigned int title_characters;
    CommandLineItem item;
} QuickCommand;

// The rows of one ask as the build writes them, in a cell for that ask alone. It holds the rows and how many, the
// marks and how many numbers of them, and the text. It holds whether the read of the tree runs still, and the bounded
// list of the places that answer. Last, the places of a match's characters, one for each byte of the typed text
typedef struct
{
    QuickRow *row;
    unsigned int rows;
    unsigned int *mark;
    unsigned int marks;
    VerbaLinea text;
    int reading;
    CliTopPlace *top;
    unsigned int *hit;
} QuickBuild;

// The quick open. It holds whether it is open and whether it is Quick Open. It holds the tree, the displayed
// view's key and its file's path, empty for none. It holds the typed text, bounded by CLI_QUICK_TEXT_MAX and ended,
// its bytes and the caret's byte. The rows are in a movable cell, first in it, their marks from `marks_at` and their
// text from `text_at`, with how many. Then the chosen row, the rows above the top of the box, and the rows the box
// shows.
//
// Then whether an ask for rows came while the read of the tree ran, and its millisecond. Then the first Shift's
// millisecond, 0 for none. Then the menus' commands in a movable cell sized to them, how many, whether their read ran,
// and the last choice's texts. Last, whether a file answers only where its path holds the query's characters in a row.
// It is 0 at the start, and the query's characters then match in order anywhere in the path
typedef struct
{
    int open;
    int everywhere;
    const char *root;
    char key[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    char text[CLI_QUICK_TEXT_MAX + 1u];
    unsigned long long length;
    unsigned long long caret;
    const CarcerMovableEntry *cell;
    unsigned long long marks_at;
    unsigned long long text_at;
    unsigned int rows;
    unsigned int chosen;
    unsigned int scroll;
    unsigned int displayed;
    int reading;
    unsigned long long asked_ms;
    unsigned long long shift_ms;
    const CarcerMovableEntry *command;
    unsigned int commands;
    int commands_read;
    char chosen_path[PATH_MAX_LEN];
    char chosen_command[LABEL_MAX_LEN];
    char chosen_keys[LABEL_MAX_LEN];
    int in_a_row;
} Quick;

static Quick s_quick;

typedef struct
{
    QuickBuild *build;
    QuickRow *row;
    const char *text;
    unsigned long long length;
    const unsigned int *hits;
    unsigned int hit_count;
    unsigned int from;
    unsigned int at;
    unsigned int type;
    unsigned int max;
    unsigned int count;
    int grouped;
    int retain;
    int opened;
    int in_tree;
    double score;
    unsigned long long now_ms;
    unsigned long long first;
    unsigned long long last;
    const char *query;
    const char *type_text;
    const char *path;
    char *label_out;
    unsigned long long *path_length;
    unsigned long long *line;
    unsigned long long *column;
} QuickCtx;

// how many characters `length` bytes of UTF-8 `text` hold: its lead bytes, counted a word at a time. A row's text is
// far shorter than an unsigned int counts
EMBED_INLINE unsigned int quick_characters(const QuickCtx *args)
{
    return (unsigned int)EMBED_CALL(text_size_byte.characters, TextSizeByteCfg, .text = args->text,
                                    .size = args->length);
}

// A row of `type` begun after the build's rows, its texts empty at the text's end and its marks after the build's.
// Returns the row, or EMBED_NULL where the rows are CLI_QUICK_MAX
EMBED_INLINE QuickRow *quick_row_begun(const QuickCtx *args)
{
    QuickBuild *const build = args->build;
    if (build->rows >= CLI_QUICK_MAX)
    {
        return EMBED_NULL;
    }
    QuickRow *const row = &build->row[build->rows];
    build->rows += 1u;
    // the build's text is CLI_QUICK_MAX rows of QUICK_ROW_BYTES at max, far inside an unsigned int
    const unsigned int end = (unsigned int)build->text.at;
    *row = (QuickRow){args->type, end, 0u, end, 0u, end, 0u, build->marks, 0u, 0u, end, 0u, 0u, 0u, 0};
    return row;
}

// the bytes written to the build's text since its offset `at`
EMBED_INLINE unsigned int quick_written(const QuickCtx *args)
{
    // the build's text is far inside an unsigned int, as quick_row_begun reads it
    return (unsigned int)args->build->text.at - args->at;
}

// The marks of the characters `hits`, `hit_count` of them in order, that fall in the `length` bytes of the build's
// text at `at`. The text's first character is the character `from` of what the hits count in. The marks go after the
// build's marks as pairs of a byte offset from `at` and bytes, at max `max` pairs. Characters side by side make one
// pair. Returns how many
EMBED_INLINE unsigned int quick_marked(const QuickCtx *args)
{
    QuickBuild *const build = args->build;
    const char *const text = build->text.out + args->at;
    unsigned int hit = 0u;
    while ((hit < args->hit_count) && (args->hits[hit] < args->from))
    {
        hit += 1u;
    }
    unsigned int character = args->from;
    unsigned int pairs = 0u;
    int marking = 0;
    unsigned int start = 0u;
    unsigned int end = 0u;
    // a row's text is QUICK_ROW_BYTES at max, far inside an unsigned int
    const unsigned int length = (unsigned int)args->length;
    for (unsigned int byte = 0u; byte <= length; byte += 1u)
    {
        const int lead = (byte == length) || (((unsigned char)text[byte] & 0xC0u) != 0x80u);
        if (lead)
        {
            const int marked = (byte < length) && (hit < args->hit_count) && (args->hits[hit] == character);
            hit += marked ? 1u : 0u;
            character += 1u;
            if (marking && !marked && (pairs < args->max))
            {
                build->mark[build->marks + (2u * pairs)] = start;
                build->mark[build->marks + (2u * pairs) + 1u] = end - start;
                pairs += 1u;
            }
            start = (marked && !marking) ? byte : start;
            marking = marked;
        }
        end = marking ? (byte + 1u) : end;
    }
    build->marks += 2u * pairs;
    return pairs;
}

// a row that goes nowhere, of `type`, reading `text`
EMBED_INLINE void quick_said(const QuickCtx *args)
{
    QuickBuild *const build = args->build;
    QuickRow *const row = EMBED_CALL(quick_row_begun, QuickCtx, .build = build, .type = args->type);
    if (row == EMBED_NULL)
    {
        return;
    }
    mmgr_line_put(&build->text, args->text);
    row->label_length = EMBED_CALL(quick_written, QuickCtx, .build = build, .at = row->label);
}

// A file's row for `length` bytes of `text`, its path, with the places `hits` of its characters, `hit_count` of them.
// The row is at the place `line` and `column` from 1 where `line` is not 0. The detail holds QUICK_OPENED after its
// folder where it is one of the files `opened` last. Its name is the label, its folder the detail, and the path what
// it opens
EMBED_INLINE void quick_file_row(const QuickCtx *args)
{
    QuickBuild *const build = args->build;
    QuickRow *const row = EMBED_CALL(quick_row_begun, QuickCtx, .build = build, .type = CLI_QUICK_ROW_FILE);
    if (row == EMBED_NULL)
    {
        return;
    }
    // the name starts past the last slash, at 0 where the path has none
    const unsigned long long name = EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = args->text,
                                               .at = args->length, .set = "/");
    const unsigned int cut = EMBED_CALL(quick_characters, QuickCtx, .text = args->text, .length = name);
    mmgr_line_put_n(&build->text, args->text, args->length);
    row->target_length = EMBED_CALL(quick_written, QuickCtx, .build = build, .at = row->target);
    // the name is within the path, which is a row's text at max
    row->label = row->target + (unsigned int)name;
    row->label_length = row->target_length - (unsigned int)name;
    row->label_marks =
        EMBED_CALL(quick_marked, QuickCtx, .build = build, .at = row->label, .length = row->label_length,
                   .hits = args->hits, .hit_count = args->hit_count, .from = cut, .max = CLI_QUICK_MARKS);
    // the detail: the folder before the name's slash, then the list that holds the row
    row->detail = (unsigned int)build->text.at;
    const unsigned long long folder = (name != 0ULL) ? (name - 1ULL) : 0ULL;
    mmgr_line_put_n(&build->text, args->text, folder);
    row->detail_marks =
        EMBED_CALL(quick_marked, QuickCtx, .build = build, .at = row->detail, .length = folder, .hits = args->hits,
                   .hit_count = args->hit_count, .from = 0u, .max = CLI_QUICK_MARKS - row->label_marks);
    if (args->opened)
    {
        mmgr_line_put(&build->text, (folder != 0ULL) ? "  " : "");
        mmgr_line_put(&build->text, QUICK_OPENED);
    }
    row->detail_length = EMBED_CALL(quick_written, QuickCtx, .build = build, .at = row->detail);
    // the place is the typed number's, which an unsigned int carries
    row->placed = *args->line != 0ULL;
    row->line = row->placed ? (unsigned int)(*args->line - 1ULL) : 0u;
    row->column = (row->placed && (*args->column != 0ULL)) ? (unsigned int)(*args->column - 1ULL) : 0u;
}

// The place that ends `length` bytes of `text`: a colon and digits, or two, cut off its end. The path's bytes before
// them go into `path_length`, and the numbers into `line` and `column`, 0 for none
EMBED_INLINE void quick_place(const QuickCtx *args)
{
    unsigned long long end = args->length;
    unsigned long long numbers[2] = {0ULL, 0ULL};
    unsigned int found = 0u;
    for (unsigned int each = 0u; each < 2u; each += 1u)
    {
        unsigned long long digits = end;
        unsigned long long value = 0ULL;
        unsigned long long scale = 1ULL;
        // Explicit cast reads the byte as its code point
        while ((digits > 0ULL) &&
               ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)args->text[digits - 1ULL]}) &&
               ((end - digits) < 9ULL))
        {
            // a digit's value is below ten
            value += (unsigned long long)(args->text[digits - 1ULL] - '0') * scale;
            scale *= 10ULL;
            digits -= 1ULL;
        }
        if ((digits == end) || (digits == 0ULL) || (args->text[digits - 1ULL] != ':'))
        {
            break;
        }
        numbers[found] = value;
        found += 1u;
        end = digits - 1ULL;
    }
    *args->path_length = end;
    *args->line = (found == 2u) ? numbers[1] : numbers[0];
    *args->column = (found == 2u) ? numbers[0] : 0ULL;
}

// The recent list a quick open reads: which list, and what its rows go to with `context`
typedef struct
{
    unsigned int list;
    void (*each)(const EachRowsCountCfg *args);
    void *context;
} QuickRecentCtx;

// The recent list `list` read into a buffer of this call, its rows passed to `each` with `context`. The buffer goes
// back before the call returns. A list with no entries, or one the buffer cannot meet, goes to `each` as 0 rows
EMBED_INLINE void quick_recent_each(const QuickRecentCtx *args)
{
    const unsigned long long bytes = EMBED_CALL(cli_recent.bytes, CliRecentCfg, .list = args->list);
    char *const text = (bytes != 0ULL) ? g_platform_guard->temporary_buf_alloc(bytes, g_quick_owner) : EMBED_NULL;
    const char *rows[CLI_RECENT_MAX];
    const unsigned int count =
        (text != EMBED_NULL) ? EMBED_CALL(cli_recent.read, CliRecentCfg, .list = args->list, .max = CLI_RECENT_MAX,
                                          .text_out = text, .capacity = bytes, .rows_out = rows)
                             : 0u;
    args->each(&(EachRowsCountCfg){.context = args->context, .rows = rows, .count = count});
    g_platform_guard->buf_release(text, g_quick_owner);
}

// The rows of a ranked find for the quick open that `context` builds. Each row's path and places go into buffers of
// this call, and then the row goes into the build. The read's row comes last while the read of the tree runs
static void quick_ranked_rows(const CliFilesRankedEachCfg *each)
{
    const QuickCtx *const args = each->context;
    QuickBuild *const build = args->build;
    const CliFilesRanked *const ranked = each->ranked;
    char path[PATH_MAX_LEN];
    unsigned int hits[CLI_QUICK_TEXT_MAX];
    for (unsigned int at = 0u; at < ranked->count; at += 1u)
    {
        CliFileRanked row = {0ULL, 0.0, 0u, 0u};
        (void)EMBED_CALL(cli_files_root_rows.ranked_at, FilesRankedAtCfg, .ranked = ranked, .index = at,
                         .row_out = &row, .path_out = path, .hits_out = hits, .hits_max = CLI_QUICK_TEXT_MAX);
        EMBED_CALL(quick_file_row, QuickCtx, .build = build, .text = path,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = PATH_MAX_LEN}), .hits = hits,
                   .hit_count = row.hit_count, .from = 0u, .line = args->line, .column = args->column);
    }
    if (ranked->reading)
    {
        build->reading = 1;
        EMBED_CALL(quick_said, QuickCtx, .build = build, .type = CLI_QUICK_ROW_READING, .text = QUICK_READING);
    }
}

// The files' rows for the place `args` holds, with the files opened last as `each`'s rows. With no path they are the
// files opened last. Else they are the tree's files that answer the path, at max `max`, and the read's row while the
// read of the tree runs
static void quick_files_ranked(const EachRowsCountCfg *each)
{
    const QuickCtx *const args = each->context;
    QuickBuild *const build = args->build;
    const char *const *const recent = each->rows;
    const unsigned int recents = each->count;
    unsigned long long *const line = args->line;
    unsigned long long *const column = args->column;
    if (*args->path_length == 0ULL)
    {
        for (unsigned int at = 0u; (at < recents) && (at < args->max); at += 1u)
        {
            EMBED_CALL(quick_file_row, QuickCtx, .build = build, .text = recent[at],
                       .length = cellul.len(&(CatenaFinitaCfg){.src = recent[at], .cap = PATH_MAX_LEN}), .opened = 1,
                       .line = line, .column = column);
        }
        return;
    }
    char query[CLI_QUICK_TEXT_MAX + 1u];
    VerbaLinea typed = {query, EMBED_SIZEOF(query), 0ULL};
    mmgr_line_put_n(&typed, args->text, *args->path_length);
    (void)mmgr_line_finish(&typed);
    (void)EMBED_CALL(cli_files_root_rows.ranked_find, FilesRootRowsCfg, .root = s_quick.root, .query = query,
                     .recent = recent, .recents = recents, .max = args->max, .fuzzy = !s_quick.in_a_row,
                     .each = quick_ranked_rows, .context = each->context);
}

// the files' rows for `length` bytes of `text`, a path and a place after it, at max `max`
EMBED_INLINE void quick_files(const QuickCtx *args)
{
    unsigned long long path_length = 0ULL;
    unsigned long long line = 0ULL;
    unsigned long long column = 0ULL;
    EMBED_CALL(quick_place, QuickCtx, .text = args->text, .length = args->length, .path_length = &path_length,
               .line = &line, .column = &column);
    QuickCtx placed = {.build = args->build,
                       .text = args->text,
                       .max = args->max,
                       .path_length = &path_length,
                       .line = &line,
                       .column = &column};
    EMBED_CALL(quick_recent_each, QuickRecentCtx, .list = CLI_RECENT_FILES, .each = quick_files_ranked,
               .context = &placed);
}

// The menus' commands read once into a cell sized to them, each with its menu's title. They are every item of a menu
// the bar shows that runs a command, the items of its rows of items among them
EMBED_INLINE void quick_commands_read(const QuickCtx *args)
{
    (void)args;
    const unsigned int menus = command_line_menus();
    if (s_quick.commands_read || (menus == 0u))
    {
        return;
    }
    // The lists still to read with their menus and the commands found, for this read alone. Each list's rows go into a
    // cell of their count as the read reaches the list
    const unsigned long long lists_bytes = (unsigned long long)QUICK_LISTS * EMBED_SIZEOF(unsigned int);
    const unsigned long long found_bytes = (unsigned long long)QUICK_COMMANDS * EMBED_SIZEOF(QuickCommand);
    unsigned char *const scratch = g_platform_guard->temporary_buf_alloc(found_bytes + lists_bytes, g_quick_owner);
    if (scratch == EMBED_NULL)
    {
        return;
    }
    // the commands lie first in the scratch, which its alignment saves aligned, and the lists after them
    QuickCommand *const found = (QuickCommand *)(void *)scratch;
    unsigned int *const lists = (unsigned int *)(void *)(scratch + found_bytes);
    unsigned int count = 0u;
    for (unsigned int menu = 0u; menu < menus; menu += 1u)
    {
        if (!menu_displayed(&(MenusCfg){.menu = menu}))
        {
            continue;
        }
        const char *const title = menu_title_text(&(MenusCfg){.menu = menu});
        const unsigned int title_characters =
            EMBED_CALL(quick_characters, QuickCtx, .text = title,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = title, .cap = LABEL_MAX_LEN}));
        unsigned int pending = 1u;
        lists[0] = command_line_menu_list(&(MenusCfg){.menu = menu});
        while (pending != 0u)
        {
            pending -= 1u;
            const unsigned int rows_count = command_line_rows_count(&(MenusCfg){.list = lists[pending]});
            CommandLineItem *const items = command_line_items_alloc(&(MenusCfg){.count = rows_count});
            const unsigned int rows =
                (items != EMBED_NULL) ? command_line_menu_rows(
                                            &(MenusCfg){.list = lists[pending], .items = items, .capacity = rows_count})
                                      : 0u;
            for (unsigned int at = 0u; at < rows; at += 1u)
            {
                const CommandLineItem *const item = &items[at];
                if ((item->list != 0u) && (pending < QUICK_LISTS))
                {
                    lists[pending] = item->list;
                    pending += 1u;
                }
                else if ((item->list == 0u) && !item->line && !item->hidden && !item->fill &&
                         (item->command[0] != '\0') && (count < QUICK_COMMANDS))
                {
                    found[count] = (QuickCommand){title, title_characters, *item};
                    count += 1u;
                }
            }
            items_release(&(MenusCfg){.items = items});
        }
    }
    // the commands retained in a movable cell of their bytes
    const CarcerMovableEntry *const cell =
        (count != 0u)
            ? g_platform_guard->movable_buf_alloc((embed_word)count * EMBED_SIZEOF(QuickCommand), g_quick_owner)
            : EMBED_NULL;
    if (cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = cell, .src = found, .bytes = (embed_word)count * EMBED_SIZEOF(QuickCommand)});
        (void)g_platform_guard->movable_buf_release(s_quick.command, g_quick_owner);
        s_quick.command = cell;
        s_quick.commands = count;
        s_quick.commands_read = 1;
    }
    g_platform_guard->buf_release(scratch, g_quick_owner);
}

// the label of the command `at`, its menu's title, a colon and its own label, into `label_out`, sized for two labels:
// its bytes
EMBED_INLINE unsigned long long quick_command_label(const QuickCtx *args)
{
    QuickCommand command = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_quick.command,
                            .offset = (unsigned long long)args->at * EMBED_SIZEOF(command),
                            .dst = &command,
                            .bytes = EMBED_SIZEOF(command)});
    VerbaLinea label = {args->label_out, 2ULL * LABEL_MAX_LEN, 0ULL};
    mmgr_line_put(&label, command.title);
    mmgr_line_put(&label, ": ");
    mmgr_line_put(&label, command.item.label);
    return mmgr_line_finish(&label);
}

// What the score of the commands carries: the quick open's args, the query typed, and the count of commands in the top
typedef struct
{
    const QuickCtx *args;
    const char *query;
    unsigned int count;
} QuickScored;

// Each command the menus enable scored against the query, the commands run last as `each`'s rows ahead of the others.
// The best go in the build's top, at max `max`
static void quick_commands_scored(const EachRowsCountCfg *each)
{
    QuickScored *const scored = each->context;
    const QuickCtx *const args = scored->args;
    QuickBuild *const build = args->build;
    const char *const query = scored->query;
    const char *const *const recent = each->rows;
    const unsigned int recents = each->count;
    char label[2u * LABEL_MAX_LEN];
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < s_quick.commands; at += 1u)
    {
        QuickCommand command = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_quick.command,
                                .offset = (unsigned long long)at * EMBED_SIZEOF(command),
                                .dst = &command,
                                .bytes = EMBED_SIZEOF(command)});
        const CommandLineItem *const item = &command.item;
        if (menus_disabled(&(MenusCfg){.rows = item}))
        {
            continue;
        }
        unsigned int ran = CLI_RECENT_MAX;
        for (unsigned int recent_at = 0u; (ran == CLI_RECENT_MAX) && (recent_at < recents); recent_at += 1u)
        {
            ran = cellul.eq(&(CatenaFinitaCfg){.src = recent[recent_at], .other = item->command, .cap = LABEL_MAX_LEN})
                      ? recent_at
                      : CLI_RECENT_MAX;
        }
        double score = (ran < CLI_RECENT_MAX) ? (QUICK_RECENT_SCORE - (double)ran) : 0.0;
        unsigned int hits = 0u;
        if (args->length != 0ULL)
        {
            (void)EMBED_CALL(quick_command_label, QuickCtx, .at = at, .label_out = label);
            if (!EMBED_CALL(cli_files_query.fuzzy, FilesQueryCfg, .query = query, .text = label,
                            .from_u64 = command.title_characters + 2ULL, .score = &score, .hits = build->hit,
                            .count_pointer = &hits, .owner = g_quick_owner))
            {
                continue;
            }
        }
        count = EMBED_CALL(cli_files_top_internal.put, CliFilesTopCtx, .top = build->top, .at = at, .score = score,
                           .count = count, .max = args->max);
    }
    scored->count = count;
}

// The commands' rows for `length` bytes of `text` typed, at max `max`, the best match first, each with its keys. With
// nothing typed the ones run last come first
EMBED_INLINE void quick_commands(const QuickCtx *args)
{
    QuickBuild *const build = args->build;
    EMBED_CALL(quick_commands_read, QuickCtx, .build = build);
    char query[CLI_QUICK_TEXT_MAX + 1u];
    VerbaLinea typed = {query, EMBED_SIZEOF(query), 0ULL};
    mmgr_line_put_n(&typed, args->text, args->length);
    (void)mmgr_line_finish(&typed);
    QuickScored scored = {.args = args, .query = query, .count = 0u};
    EMBED_CALL(quick_recent_each, QuickRecentCtx, .list = CLI_RECENT_COMMANDS, .each = quick_commands_scored,
               .context = &scored);
    const unsigned int count = scored.count;
    char label[2u * LABEL_MAX_LEN];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        QuickCommand chosen = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_quick.command,
                                .offset = (unsigned long long)build->top[at].at * EMBED_SIZEOF(chosen),
                                .dst = &chosen,
                                .bytes = EMBED_SIZEOF(chosen)});
        const QuickCommand *const command = &chosen;
        QuickRow *const row = EMBED_CALL(quick_row_begun, QuickCtx, .build = build, .type = CLI_QUICK_ROW_COMMAND);
        if (row == EMBED_NULL)
        {
            return;
        }
        const unsigned long long length =
            EMBED_CALL(quick_command_label, QuickCtx, .at = build->top[at].at, .label_out = label);
        unsigned int hits = 0u;
        double score = 0.0;
        if (args->length != 0ULL)
        {
            (void)EMBED_CALL(cli_files_query.fuzzy, FilesQueryCfg, .query = query, .text = label,
                             .from_u64 = command->title_characters + 2ULL, .score = &score, .hits = build->hit,
                             .count_pointer = &hits, .owner = g_quick_owner);
        }
        mmgr_line_put_n(&build->text, label, length);
        row->label_length = EMBED_CALL(quick_written, QuickCtx, .build = build, .at = row->label);
        row->label_marks =
            EMBED_CALL(quick_marked, QuickCtx, .build = build, .at = row->label, .length = row->label_length,
                       .hits = build->hit, .hit_count = hits, .from = 0u, .max = CLI_QUICK_MARKS);
        row->detail = (unsigned int)build->text.at;
        if ((args->length == 0ULL) && (build->top[at].score >= (QUICK_RECENT_SCORE - (double)CLI_RECENT_MAX)))
        {
            mmgr_line_put(&build->text, QUICK_USED);
        }
        row->detail_length = EMBED_CALL(quick_written, QuickCtx, .build = build, .at = row->detail);
        row->keys = (unsigned int)build->text.at;
        mmgr_line_put(&build->text, command->item.keys);
        row->keys_length = EMBED_CALL(quick_written, QuickCtx, .build = build, .at = row->keys);
        row->target = (unsigned int)build->text.at;
        mmgr_line_put(&build->text, command->item.command);
        row->target_length = EMBED_CALL(quick_written, QuickCtx, .build = build, .at = row->target);
    }
}

// The line's row for `length` bytes of `text` typed, `line` or `line:column` from 1. It holds the line, no further
// than the displayed view's last, and the column. It holds a sentence where the screen shows no view or the text gives
// no line
EMBED_INLINE void quick_line(const QuickCtx *args)
{
    QuickBuild *const build = args->build;
    EditorShape shape = {0ULL, 0ULL};
    if ((s_quick.key[0] == '\0') || (s_quick.path[0] == '\0') ||
        !EMBED_CALL(document_text.shape, DocumentTextCfg, .key = s_quick.key, .shape = &shape))
    {
        EMBED_CALL(quick_said, QuickCtx, .build = build, .type = CLI_QUICK_ROW_TEXT, .text = QUICK_LINE_NONE);
        return;
    }
    // the line, then the column after a colon, each of its digits
    unsigned long long numbers[2] = {0ULL, 0ULL};
    unsigned int found = 0u;
    int whole = args->length != 0ULL;
    for (unsigned long long at = 0ULL; whole && (at < args->length); at += 1ULL)
    {
        const char character = args->text[at];
        // Explicit cast reads the byte as its code point
        const int digit = ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)character}) &&
                          (numbers[found] < 1000000000ULL);
        const int colon = (character == ':') && (found == 0u) && (at != 0ULL);
        // a digit's value is below ten
        numbers[found] = digit ? ((numbers[found] * 10ULL) + (unsigned long long)(character - '0')) : numbers[found];
        found += colon ? 1u : 0u;
        whole = digit || colon;
    }
    const unsigned long long lines = (shape.lines != 0ULL) ? shape.lines : 1ULL;
    if (!whole || (numbers[0] == 0ULL))
    {
        QuickRow *const row = EMBED_CALL(quick_row_begun, QuickCtx, .build = build, .type = CLI_QUICK_ROW_TEXT);
        if (row != EMBED_NULL)
        {
            command_line_message_put(&(MessageCfg){.id = "quick.line-asked",
                                                   .out = &build->text,
                                                   .number_names = (const char *const[]){"lines"},
                                                   .numbers = &lines,
                                                   .number_count = 1u});
            row->label_length = EMBED_CALL(quick_written, QuickCtx, .build = build, .at = row->label);
        }
        return;
    }
    QuickRow *const row = EMBED_CALL(quick_row_begun, QuickCtx, .build = build, .type = CLI_QUICK_ROW_LINE);
    if (row == EMBED_NULL)
    {
        return;
    }
    const unsigned long long displayed = (numbers[0] < lines) ? numbers[0] : lines;
    const unsigned long long place[2] = {displayed, numbers[1]};
    command_line_message_put(&(MessageCfg){.id = (numbers[1] != 0ULL) ? "quick.line-go-column" : "quick.line-go",
                                           .out = &build->text,
                                           .number_names = (const char *const[]){"line", "column"},
                                           .numbers = place,
                                           .number_count = (numbers[1] != 0ULL) ? 2u : 1u});
    row->label_length = EMBED_CALL(quick_written, QuickCtx, .build = build, .at = row->label);
    row->target = (unsigned int)build->text.at;
    mmgr_line_put(&build->text, s_quick.path);
    row->target_length = EMBED_CALL(quick_written, QuickCtx, .build = build, .at = row->target);
    // the line is no further than the text's last and the column below a billion, each inside an unsigned int
    row->line = (unsigned int)(displayed - 1ULL);
    row->column = (numbers[1] != 0ULL) ? (unsigned int)(numbers[1] - 1ULL) : 0u;
    row->placed = 1;
}

// A declaration's row. Its name is `length` bytes of `text`, marked where `query` matches it, its `type_text` and line
// after it. It opens the file `path` at the line `at`, and its detail holds the path where it is one `in_tree`
EMBED_INLINE void quick_symbol_row(const QuickCtx *args)
{
    QuickBuild *const build = args->build;
    QuickRow *const row = EMBED_CALL(quick_row_begun, QuickCtx, .build = build, .type = CLI_QUICK_ROW_SYMBOL);
    if (row == EMBED_NULL)
    {
        return;
    }
    mmgr_line_put_n(&build->text, args->text, args->length);
    row->label_length = EMBED_CALL(quick_written, QuickCtx, .build = build, .at = row->label);
    unsigned int hits = 0u;
    double score = 0.0;
    if (args->query[0] != '\0')
    {
        char name[PATH_MAX_LEN];
        VerbaLinea name_line = {name, EMBED_SIZEOF(name), 0ULL};
        mmgr_line_put_n(&name_line, args->text, args->length);
        (void)mmgr_line_finish(&name_line);
        (void)EMBED_CALL(cli_files_query.fuzzy, FilesQueryCfg, .query = args->query, .text = name, .from_u64 = 0ULL,
                         .score = &score, .hits = build->hit, .count_pointer = &hits, .owner = g_quick_owner);
    }
    row->label_marks = EMBED_CALL(quick_marked, QuickCtx, .build = build, .at = row->label, .length = row->label_length,
                                  .hits = build->hit, .hit_count = hits, .from = 0u, .max = CLI_QUICK_MARKS);
    row->detail = (unsigned int)build->text.at;
    const char *const path = args->path;
    const unsigned long long line_number = args->at + 1ULL;
    command_line_message_put(&(MessageCfg){.id = args->in_tree ? "quick.symbol-place" : "quick.symbol-line",
                                           .out = &build->text,
                                           .names = (const char *const[]){"type", "path"},
                                           .values = (const char *const[]){args->type_text, path},
                                           .count = args->in_tree ? 2u : 1u,
                                           .number_names = (const char *const[]){"line"},
                                           .numbers = &line_number,
                                           .number_count = 1u});
    row->detail_length = EMBED_CALL(quick_written, QuickCtx, .build = build, .at = row->detail);
    row->target = (unsigned int)build->text.at;
    mmgr_line_put(&build->text, path);
    row->target_length = EMBED_CALL(quick_written, QuickCtx, .build = build, .at = row->target);
    row->line = args->at;
    row->placed = 1;
}

// The rows of what the displayed view declares for `length` bytes of `text` typed, at max `max`, the best match first.
// With nothing typed they come in the order of their lines. A sentence takes their place where the screen shows no
// view and the rows are not `grouped`
EMBED_INLINE void quick_outline(const QuickCtx *args)
{
    QuickBuild *const build = args->build;
    if ((s_quick.key[0] == '\0') || (s_quick.path[0] == '\0'))
    {
        if (!args->grouped)
        {
            EMBED_CALL(quick_said, QuickCtx, .build = build, .type = CLI_QUICK_ROW_TEXT, .text = QUICK_SYMBOLS_NONE);
        }
        return;
    }
    char query[CLI_QUICK_TEXT_MAX + 1u];
    VerbaLinea typed = {query, EMBED_SIZEOF(query), 0ULL};
    mmgr_line_put_n(&typed, args->text, args->length);
    (void)mmgr_line_finish(&typed);
    EMBED_CALL(code_outline.read, OutlineCfg, .key = s_quick.key, .path = s_quick.path);
    const unsigned int rows = EMBED_CALL(code_outline.rows, OutlineCfg, .at = 0u);
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < rows; at += 1u)
    {
        CodeOutlineRow row;
        if (!EMBED_CALL(code_outline.row, OutlineCfg, .at = at, .row = &row))
        {
            continue;
        }
        // the line counts as a score below every match's, the lines far fewer than a double counts exactly
        double score = -(double)row.line;
        if (args->length != 0ULL)
        {
            char name[PATH_MAX_LEN];
            VerbaLinea name_line = {name, EMBED_SIZEOF(name), 0ULL};
            mmgr_line_put_n(&name_line, row.name, row.length);
            (void)mmgr_line_finish(&name_line);
            unsigned int hits = 0u;
            if (!EMBED_CALL(cli_files_query.fuzzy, FilesQueryCfg, .query = query, .text = name, .from_u64 = 0ULL,
                            .score = &score, .hits = build->hit, .count_pointer = &hits, .owner = g_quick_owner))
            {
                continue;
            }
        }
        count = EMBED_CALL(cli_files_top_internal.put, CliFilesTopCtx, .top = build->top, .at = at, .score = score,
                           .count = count, .max = args->max);
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        CodeOutlineRow row;
        if (EMBED_CALL(code_outline.row, OutlineCfg, .at = build->top[at].at, .row = &row))
        {
            // an outline's line is below OUTLINE_LINES_MAX, inside an unsigned int
            EMBED_CALL(quick_symbol_row, QuickCtx, .build = build, .text = row.name, .length = row.length,
                       .query = query, .type_text = row.type, .path = s_quick.path, .at = (unsigned int)row.line);
        }
    }
}

// The rows a tree search builds: the build they go into and the query typed
typedef struct
{
    QuickBuild *build;
    const char *query;
} QuickTreeFound;

// one declaration the tree finds made a row
static void quick_tree_found(const EachFoundCfg *args)
{
    const QuickTreeFound *const found = (const QuickTreeFound *)args->context;
    EMBED_CALL(quick_symbol_row, QuickCtx, .build = found->build, .text = args->name, .length = args->name_length,
               .query = found->query, .type_text = args->type, .path = args->path, .at = args->line, .in_tree = 1);
}

// The rows of what the tree's files declare for `length` bytes of `text` typed, at max `max`, the best first. The
// read's row comes too while the read of the tree runs. A sentence takes their place where no tree is open and the
// rows are not `grouped`
EMBED_INLINE void quick_tree(const QuickCtx *args)
{
    QuickBuild *const build = args->build;
    if (s_quick.root == EMBED_NULL)
    {
        if (!args->grouped)
        {
            EMBED_CALL(quick_said, QuickCtx, .build = build, .type = CLI_QUICK_ROW_TEXT, .text = QUICK_TREE_NONE);
        }
        return;
    }
    char query[CLI_QUICK_TEXT_MAX + 1u];
    VerbaLinea typed = {query, EMBED_SIZEOF(query), 0ULL};
    mmgr_line_put_n(&typed, args->text, args->length);
    (void)mmgr_line_finish(&typed);
    QuickTreeFound found = {build, query};
    if (EMBED_CALL(symbols_query_max.tree_declarations_each, SymbolsQueryMaxCfg, .query = query, .max = args->max,
                   .each = quick_tree_found, .context = &found))
    {
        build->reading = 1;
        EMBED_CALL(quick_said, QuickCtx, .build = build, .type = CLI_QUICK_ROW_READING, .text = QUICK_READING);
    }
}

// Quick Open's rows for `length` bytes of `text`. The files come first. With something typed, what the tree
// declares comes next, and with nothing typed, what the displayed view declares. The commands come last. Each type
// has CLI_QUICK_EACH rows at max under its heading, and a type with no rows has no heading
EMBED_INLINE void quick_everywhere(const QuickCtx *args)
{
    QuickBuild *const build = args->build;
    const char *const headings[3] = {QUICK_FILES, QUICK_SYMBOLS, QUICK_ACTIONS};
    for (unsigned int group = 0u; group < 3u; group += 1u)
    {
        const unsigned int rows = build->rows;
        const unsigned int marks = build->marks;
        const unsigned long long text = build->text.at;
        EMBED_CALL(quick_said, QuickCtx, .build = build, .type = CLI_QUICK_ROW_HEADING, .text = headings[group]);
        if (group == 0u)
        {
            EMBED_CALL(quick_files, QuickCtx, .build = build, .text = args->text, .length = args->length,
                       .max = CLI_QUICK_EACH);
        }
        else if ((group == 1u) && (args->length != 0ULL))
        {
            EMBED_CALL(quick_tree, QuickCtx, .build = build, .text = args->text, .length = args->length,
                       .max = CLI_QUICK_EACH, .grouped = 1);
        }
        else if (group == 1u)
        {
            EMBED_CALL(quick_outline, QuickCtx, .build = build, .text = args->text, .length = args->length,
                       .max = CLI_QUICK_EACH, .grouped = 1);
        }
        else
        {
            EMBED_CALL(quick_commands, QuickCtx, .build = build, .text = args->text, .length = args->length,
                       .max = CLI_QUICK_EACH);
        }
        if (build->rows == (rows + 1u))
        {
            build->rows = rows;
            build->marks = marks;
            build->text.at = text;
        }
    }
}

// what the quick open reads from its typed text: Quick Open's, else by the text's first character
EMBED_INLINE unsigned int quick_mode(const QuickCtx *args)
{
    (void)args;
    const char first = (s_quick.length != 0ULL) ? s_quick.text[0] : '\0';
    if (s_quick.everywhere)
    {
        return CLI_QUICK_EVERYWHERE;
    }
    switch (first)
    {
    case '>':
        return CLI_QUICK_COMMANDS;
    case ':':
        return CLI_QUICK_LINE;
    case '@':
        return CLI_QUICK_SYMBOLS;
    case '#':
        return CLI_QUICK_TREE;
    default:
        return CLI_QUICK_FILES;
    }
}

// the row `at` of the cell located has the label and detail of the build's row `count`
EMBED_INLINE int quick_same(const QuickCtx *args)
{
    const QuickBuild *const build = args->build;
    QuickRow was = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_quick.cell,
                            .offset = (unsigned long long)args->at * EMBED_SIZEOF(was),
                            .dst = &was,
                            .bytes = EMBED_SIZEOF(was)});
    const QuickRow *const now = &build->row[args->count];
    return (was.type == now->type) && (was.label_length == now->label_length) &&
           (was.detail_length == now->detail_length) &&
           (g_platform_guard->movable_buf_compare(
                &(CarcerMovableCfg){.cell = s_quick.cell,
                                    .offset = (embed_word)(s_quick.text_at + was.label),
                                    .src = build->text.out + now->label,
                                    .bytes = was.label_length}) == 0) &&
           (g_platform_guard->movable_buf_compare(
                &(CarcerMovableCfg){.cell = s_quick.cell,
                                    .offset = (embed_word)(s_quick.text_at + was.detail),
                                    .src = build->text.out + now->detail,
                                    .bytes = was.detail_length}) == 0);
}

// the chosen row located in sight of the rows the box shows, the scroll no further than the last rows fill the box
EMBED_INLINE void quick_followed(const QuickCtx *args)
{
    (void)args;
    const unsigned int displayed = (s_quick.displayed != 0u) ? s_quick.displayed : 1u;
    const unsigned int max = (s_quick.rows > displayed) ? (s_quick.rows - displayed) : 0u;
    s_quick.scroll = (s_quick.chosen < s_quick.scroll) ? s_quick.chosen : s_quick.scroll;
    s_quick.scroll =
        (s_quick.chosen >= (s_quick.scroll + displayed)) ? ((s_quick.chosen + 1u) - displayed) : s_quick.scroll;
    s_quick.scroll = (s_quick.scroll > max) ? max : s_quick.scroll;
}

// The rows asked anew for the typed text at `now_ms`. The chosen row stays chosen where `retain` is 1 and it is among
// them, else the first row that is no heading. The rows stay as they were where the cells cannot meet the ask
EMBED_INLINE void quick_asked(const QuickCtx *args)
{
    const unsigned long long top_bytes = (unsigned long long)CLI_QUICK_MAX * EMBED_SIZEOF(CliTopPlace);
    const unsigned long long row_bytes = (unsigned long long)CLI_QUICK_MAX * EMBED_SIZEOF(QuickRow);
    const unsigned long long mark_bytes = 2ULL * CLI_QUICK_MAX * CLI_QUICK_MARKS * EMBED_SIZEOF(unsigned int);
    const unsigned long long hit_bytes = s_quick.length * EMBED_SIZEOF(unsigned int);
    const unsigned long long text_bytes = (unsigned long long)CLI_QUICK_MAX * QUICK_ROW_BYTES;
    unsigned char *const scratch = g_platform_guard->temporary_buf_alloc(
        top_bytes + row_bytes + mark_bytes + hit_bytes + text_bytes, g_quick_owner);
    if (scratch == EMBED_NULL)
    {
        return;
    }
    // The bounded list lies first in the scratch, which its alignment keeps aligned. The rows come after it, then the
    // marks, the places of a match's characters, and the text last
    QuickBuild build = {(QuickRow *)(void *)(scratch + top_bytes),
                        0u,
                        (unsigned int *)(void *)(scratch + top_bytes + row_bytes),
                        0u,
                        {(char *)(scratch + top_bytes + row_bytes + mark_bytes + hit_bytes), text_bytes, 0ULL},
                        0,
                        (CliTopPlace *)(void *)scratch,
                        (unsigned int *)(void *)(scratch + top_bytes + row_bytes + mark_bytes)};
    const unsigned int mode = EMBED_CALL(quick_mode, QuickCtx, .build = &build);
    // the text read past its first character where it reads one, its spaces at either end left out
    const unsigned long long skip = ((mode == CLI_QUICK_FILES) || (mode == CLI_QUICK_EVERYWHERE)) ? 0ULL : 1ULL;
    const unsigned long long from =
        EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = s_quick.text,
                   .at = (skip < s_quick.length) ? skip : s_quick.length, .size = s_quick.length, .set = " ");
    // The first byte past the spaces at the start is no space. The spaces at the end start at or after it
    const unsigned long long to = (from < s_quick.length)
                                      ? EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg,
                                                   .text = s_quick.text, .at = s_quick.length, .set = " ")
                                      : s_quick.length;
    const char *const query = s_quick.text + from;
    switch (mode)
    {
    case CLI_QUICK_COMMANDS:
        EMBED_CALL(quick_commands, QuickCtx, .build = &build, .text = query, .length = to - from, .max = CLI_QUICK_MAX);
        break;
    case CLI_QUICK_LINE:
        EMBED_CALL(quick_line, QuickCtx, .build = &build, .text = query, .length = to - from);
        break;
    case CLI_QUICK_SYMBOLS:
        EMBED_CALL(quick_outline, QuickCtx, .build = &build, .text = query, .length = to - from, .max = CLI_QUICK_MAX);
        break;
    case CLI_QUICK_TREE:
        EMBED_CALL(quick_tree, QuickCtx, .build = &build, .text = query, .length = to - from, .max = CLI_QUICK_MAX);
        break;
    case CLI_QUICK_EVERYWHERE:
        EMBED_CALL(quick_everywhere, QuickCtx, .build = &build, .text = query, .length = to - from);
        break;
    default:
        EMBED_CALL(quick_files, QuickCtx, .build = &build, .text = query, .length = to - from, .max = CLI_QUICK_MAX);
        break;
    }
    if (build.rows == 0u)
    {
        EMBED_CALL(quick_said, QuickCtx, .build = &build, .type = CLI_QUICK_ROW_TEXT,
                   .text = (mode == CLI_QUICK_COMMANDS) ? QUICK_NO_COMMANDS : QUICK_NO_RESULTS);
    }
    // the chosen row found again among the new, else the first that is no heading
    unsigned int chosen = build.rows;
    for (unsigned int at = 0u;
         args->retain && (s_quick.chosen < s_quick.rows) && (at < build.rows) && (chosen == build.rows); at += 1u)
    {
        chosen = EMBED_CALL(quick_same, QuickCtx, .build = &build, .at = s_quick.chosen, .count = at) ? at : chosen;
    }
    for (unsigned int at = 0u; (chosen == build.rows) && (at < build.rows); at += 1u)
    {
        chosen = (build.row[at].type != CLI_QUICK_ROW_HEADING) ? at : chosen;
    }
    // the rows, their marks and their text written into a movable cell of their bytes
    const embed_word rows_bytes = (embed_word)build.rows * EMBED_SIZEOF(QuickRow);
    const embed_word marks_bytes = (embed_word)build.marks * EMBED_SIZEOF(unsigned int);
    const CarcerMovableEntry *const cell =
        g_platform_guard->movable_buf_alloc(rows_bytes + marks_bytes + (embed_word)build.text.at, g_quick_owner);
    if (cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = cell, .src = build.row, .bytes = rows_bytes});
        if (marks_bytes != 0u)
        {
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = cell, .offset = rows_bytes, .src = build.mark, .bytes = marks_bytes});
        }
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = cell,
                                                                      .offset = rows_bytes + marks_bytes,
                                                                      .src = build.text.out,
                                                                      .bytes = (embed_word)build.text.at});
        (void)g_platform_guard->movable_buf_release(s_quick.cell, g_quick_owner);
        s_quick.cell = cell;
        s_quick.marks_at = rows_bytes;
        s_quick.text_at = rows_bytes + marks_bytes;
        s_quick.rows = build.rows;
        s_quick.chosen = (chosen < build.rows) ? chosen : 0u;
        s_quick.reading = build.reading;
        s_quick.asked_ms = args->now_ms;
        EMBED_CALL(quick_followed, QuickCtx, .build = &build);
    }
    g_platform_guard->buf_release(scratch, g_quick_owner);
}

// The typed text positioned anew from `length` bytes of `text` with the caret at the byte `first`. It goes in a cell
// sized to it with its end, none where it is empty. The text stays as it was where the cells cannot meet it
EMBED_INLINE void quick_text_positioned(const QuickCtx *args)
{
    // CLI_QUICK_TEXT_MAX bounds the typed text, and the text lives in the store itself
    if (args->length > CLI_QUICK_TEXT_MAX)
    {
        return;
    }
    memor.cpy(&(MemoriaCfg){.dst = s_quick.text, .src = args->text, .bytes = args->length});
    s_quick.text[args->length] = '\0';
    s_quick.length = args->length;
    s_quick.caret = (args->first < args->length) ? args->first : args->length;
}

// `length` bytes of `text` put at the caret, a control character and what follows it left out. They are no more than
// the max bytes typed take, and the caret goes after them
EMBED_INLINE void quick_text_put(const QuickCtx *args)
{
    unsigned long long length = 0ULL;
    while ((length < args->length) && ((unsigned char)args->text[length] >= 0x20u) && (args->text[length] != 0x7f))
    {
        length += 1ULL;
    }
    const unsigned long long space_left = CLI_QUICK_TEXT_MAX - s_quick.length;
    length = (length < space_left) ? length : space_left;
    // the length cut back to the lead byte of a character: the cut parts no character in two
    while ((length > 0ULL) && (length < args->length) && (((unsigned char)args->text[length] & 0xC0u) == 0x80u))
    {
        length -= 1ULL;
    }
    char joined[CLI_QUICK_TEXT_MAX + 1u];
    VerbaLinea line = {joined, EMBED_SIZEOF(joined), 0ULL};
    mmgr_line_put_n(&line, s_quick.text, s_quick.caret);
    mmgr_line_put_n(&line, args->text, length);
    mmgr_line_put_n(&line, s_quick.text + s_quick.caret, s_quick.length - s_quick.caret);
    EMBED_CALL(quick_text_positioned, QuickCtx, .text = joined, .length = s_quick.length + length,
               .first = s_quick.caret + length);
}

// the byte the character before the caret starts at, and the byte after the character at the caret
EMBED_INLINE unsigned long long quick_before(const QuickCtx *args)
{
    (void)args;
    unsigned long long at = s_quick.caret;
    at -= (at > 0ULL) ? 1ULL : 0ULL;
    while ((at > 0ULL) && (((unsigned char)s_quick.text[at] & 0xC0u) == 0x80u))
    {
        at -= 1ULL;
    }
    return at;
}

EMBED_INLINE unsigned long long quick_after(const QuickCtx *args)
{
    (void)args;
    unsigned long long at = s_quick.caret;
    at += (at < s_quick.length) ? 1ULL : 0ULL;
    while ((at < s_quick.length) && (((unsigned char)s_quick.text[at] & 0xC0u) == 0x80u))
    {
        at += 1ULL;
    }
    return at;
}

// the bytes of the typed text from `first` to before `last` taken out, the caret at `first`
EMBED_INLINE void quick_text_cut(const QuickCtx *args)
{
    char joined[CLI_QUICK_TEXT_MAX + 1u];
    VerbaLinea line = {joined, EMBED_SIZEOF(joined), 0ULL};
    mmgr_line_put_n(&line, s_quick.text, args->first);
    mmgr_line_put_n(&line, s_quick.text + args->last, s_quick.length - args->last);
    EMBED_CALL(quick_text_positioned, QuickCtx, .text = joined, .length = s_quick.length - (args->last - args->first),
               .first = args->first);
}

// the displayed view's key and its file's path taken from `text`, EMBED_NULL for none
EMBED_INLINE void quick_view_taken(const QuickCtx *args)
{
    s_quick.key[0] = '\0';
    s_quick.path[0] = '\0';
    if (args->text == EMBED_NULL)
    {
        return;
    }
    VerbaLinea key = {s_quick.key, EMBED_SIZEOF(s_quick.key), 0ULL};
    mmgr_line_put(&key, args->text);
    if (mmgr_line_finish(&key) == 0ULL)
    {
        s_quick.key[0] = '\0';
        return;
    }
    if (!EMBED_CALL(view_path_type.path, ViewPathTypeCfg, .key = s_quick.key, .path_out = s_quick.path))
    {
        s_quick.path[0] = '\0';
    }
}

int cli_quick_open(const CliQuickCfg *args)
{
    unsigned int opener = QUICK_OPENERS;
    for (unsigned int at = 0u; (opener == QUICK_OPENERS) && (args->command != EMBED_NULL) && (at < QUICK_OPENERS);
         at += 1u)
    {
        opener = cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = s_openers[at], .cap = LABEL_MAX_LEN})
                     ? at
                     : QUICK_OPENERS;
    }
    if (opener == QUICK_OPENERS)
    {
        return 0;
    }
    s_quick.open = 1;
    s_quick.everywhere = opener == QUICK_OPENER_EVERYWHERE;
    s_quick.root = args->root;
    s_quick.displayed = (args->displayed != 0u) ? args->displayed : s_quick.displayed;
    s_quick.chosen = 0u;
    s_quick.scroll = 0u;
    s_quick.shift_ms = 0ULL;
    EMBED_CALL(quick_view_taken, QuickCtx, .text = args->key);
    EMBED_CALL(quick_text_positioned, QuickCtx, .text = s_prefixes[opener],
               .length = cellul.len(&(CatenaFinitaCfg){.src = s_prefixes[opener], .cap = 2ULL}), .first = 2ULL);
    if ((args->text != EMBED_NULL) && (args->length != 0ULL))
    {
        EMBED_CALL(quick_text_put, QuickCtx, .text = args->text, .length = args->length);
    }
    if ((args->root != EMBED_NULL) && ((opener == 0u) || (opener == QUICK_OPENER_RECENT) || s_quick.everywhere))
    {
        EMBED_CALL(cli_files_root_paths.read_behind, FilesRootPathsCfg, .root = args->root);
    }
    EMBED_CALL(quick_asked, QuickCtx, .now_ms = args->now_ms);
    return 1;
}

void cli_quick_type(const CliQuickCfg *args)
{
    if (!s_quick.open || (args->text == EMBED_NULL))
    {
        return;
    }
    EMBED_CALL(quick_text_put, QuickCtx, .text = args->text, .length = args->length);
    EMBED_CALL(quick_asked, QuickCtx, .now_ms = args->now_ms);
}

int cli_quick_key(const CliQuickCfg *args)
{
    if (args->name == EMBED_NULL)
    {
        return 0;
    }
    if (!s_quick.open)
    {
        CommandLineItem item;
        return menus_keyed(&(MenusCfg){.name = args->name, .item = &item}) &&
               EMBED_CALL(cli_quick.open, CliQuickCfg, .command = item.command, .root = args->root, .key = args->key,
                          .displayed = args->displayed, .now_ms = args->now_ms);
    }
    static const char *const s_keys[QUICK_KEYS] = {"Backspace", "Delete", "Left", "Right", "Home", "End", "Mod+V"};
    unsigned int which = QUICK_KEYS;
    for (unsigned int at = 0u; (which == QUICK_KEYS) && (at < QUICK_KEYS); at += 1u)
    {
        which = cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = s_keys[at], .cap = 32ULL}) ? at : QUICK_KEYS;
    }
    const unsigned long long before = EMBED_CALL(quick_before, QuickCtx, .now_ms = 0ULL);
    const unsigned long long after = EMBED_CALL(quick_after, QuickCtx, .now_ms = 0ULL);
    switch (which)
    {
    case 0u:
        if (s_quick.caret == 0ULL)
        {
            return 1;
        }
        EMBED_CALL(quick_text_cut, QuickCtx, .first = before, .last = s_quick.caret);
        break;
    case 1u:
        if (s_quick.caret == s_quick.length)
        {
            return 1;
        }
        EMBED_CALL(quick_text_cut, QuickCtx, .first = s_quick.caret, .last = after);
        break;
    case 2u:
        s_quick.caret = before;
        return 1;
    case 3u:
        s_quick.caret = after;
        return 1;
    case 4u:
        s_quick.caret = 0ULL;
        return 1;
    case 5u:
        s_quick.caret = s_quick.length;
        return 1;
    case 6u: {
        char pasted[CLI_QUICK_TEXT_MAX + 1u];
        VerbaLinea line = {pasted, EMBED_SIZEOF(pasted), 0ULL};
        (void)EMBED_CALL(internal_table.clipboard_text_read, Ctx, .text_verba_linea_pointer = &line);
        (void)mmgr_line_finish(&line);
        // the read of a clipboard past the max bytes typed stops at as many as the line takes, and the put cuts them
        // again
        const unsigned long long length = mmgr_line_ok(&line) ? line.at : (EMBED_SIZEOF(pasted) - 1ULL);
        if (length == 0ULL)
        {
            return 1;
        }
        EMBED_CALL(quick_text_put, QuickCtx, .text = pasted, .length = length);
        break;
    }
    default:
        return 0;
    }
    EMBED_CALL(quick_asked, QuickCtx, .now_ms = args->now_ms);
    return 1;
}

void cli_quick_step(const CliQuickCfg *args)
{
    s_quick.displayed = (args->displayed != 0u) ? args->displayed : s_quick.displayed;
    if (!s_quick.open || (s_quick.rows == 0u))
    {
        return;
    }
    if (args->by != 0)
    {
        // the rows are fewer than an int counts
        const int count = (int)s_quick.rows;
        const int way = (args->by > 0) ? 1 : -1;
        int next = (int)s_quick.chosen + args->by;
        next = (next < 0) ? 0 : ((next >= count) ? (count - 1) : next);
        // the next is among the rows, as clamped, and a step passes over a heading to the row after it
        QuickRow next_row = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_quick.cell,
                                .offset = (embed_word)(unsigned int)next * EMBED_SIZEOF(next_row),
                                .dst = &next_row,
                                .bytes = EMBED_SIZEOF(next_row)});
        while ((next_row.type == CLI_QUICK_ROW_HEADING) && ((next + way) >= 0) && ((next + way) < count))
        {
            next += way;
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = s_quick.cell,
                                    .offset = (embed_word)(unsigned int)next * EMBED_SIZEOF(next_row),
                                    .dst = &next_row,
                                    .bytes = EMBED_SIZEOF(next_row)});
        }
        s_quick.chosen = (next_row.type != CLI_QUICK_ROW_HEADING) ? (unsigned int)next : s_quick.chosen;
        EMBED_CALL(quick_followed, QuickCtx, .now_ms = 0ULL);
    }
    if (args->scroll_by != 0)
    {
        const unsigned int displayed = (s_quick.displayed != 0u) ? s_quick.displayed : 1u;
        // the rows and the scroll are fewer than an int counts
        const int max = (s_quick.rows > displayed) ? (int)(s_quick.rows - displayed) : 0;
        const int scroll = (int)s_quick.scroll + args->scroll_by;
        s_quick.scroll = (scroll < 0) ? 0u : ((scroll > max) ? (unsigned int)max : (unsigned int)scroll);
    }
}

int cli_quick_row(const CliQuickCfg *args)
{
    if (!s_quick.open || (args->at >= s_quick.rows))
    {
        return 0;
    }
    QuickRow row = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_quick.cell,
                            .offset = (unsigned long long)args->at * EMBED_SIZEOF(row),
                            .dst = &row,
                            .bytes = EMBED_SIZEOF(row)});
    CliQuickRow *const out = args->row_out;
    out->type = row.type;
    // each text read off the rows' cell, cut to its field less the end
    out->label_length =
        (row.label_length < (EMBED_SIZEOF(out->label) - 1ULL)) ? row.label_length : (EMBED_SIZEOF(out->label) - 1ULL);
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_quick.cell,
                                                                 .offset = (embed_word)(s_quick.text_at + row.label),
                                                                 .dst = out->label,
                                                                 .bytes = (embed_word)out->label_length});
    out->label[out->label_length] = '\0';
    out->detail_length = (row.detail_length < (EMBED_SIZEOF(out->detail) - 1ULL)) ? row.detail_length
                                                                                  : (EMBED_SIZEOF(out->detail) - 1ULL);
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_quick.cell,
                                                                 .offset = (embed_word)(s_quick.text_at + row.detail),
                                                                 .dst = out->detail,
                                                                 .bytes = (embed_word)out->detail_length});
    out->detail[out->detail_length] = '\0';
    out->keys_length =
        (row.keys_length < (EMBED_SIZEOF(out->keys) - 1ULL)) ? row.keys_length : (EMBED_SIZEOF(out->keys) - 1ULL);
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_quick.cell,
                                                                 .offset = (embed_word)(s_quick.text_at + row.keys),
                                                                 .dst = out->keys,
                                                                 .bytes = (embed_word)out->keys_length});
    out->keys[out->keys_length] = '\0';
    // the marks are pairs, no more than CLI_QUICK_MARKS a text
    out->label_mark_count = (row.label_marks < CLI_QUICK_MARKS) ? row.label_marks : CLI_QUICK_MARKS;
    out->detail_mark_count = (row.detail_marks < CLI_QUICK_MARKS) ? row.detail_marks : CLI_QUICK_MARKS;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = s_quick.cell,
        .offset = (embed_word)s_quick.marks_at + ((embed_word)row.marks * EMBED_SIZEOF(unsigned int)),
        .dst = out->label_marks,
        .bytes = (embed_word)out->label_mark_count * 2u * EMBED_SIZEOF(unsigned int)});
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_quick.cell,
                            .offset = (embed_word)s_quick.marks_at +
                                      ((embed_word)(row.marks + (2u * row.label_marks)) * EMBED_SIZEOF(unsigned int)),
                            .dst = out->detail_marks,
                            .bytes = (embed_word)out->detail_mark_count * 2u * EMBED_SIZEOF(unsigned int)});
    return 1;
}

void cli_quick_view(const CliQuickCfg *args)
{
    const unsigned int mode = EMBED_CALL(quick_mode, QuickCtx, .now_ms = 0ULL);
    const char *const placeholder = command_line_message((mode == CLI_QUICK_EVERYWHERE) ? "quick.placeholder-everywhere"
                                                         : (mode == CLI_QUICK_COMMANDS) ? "quick.placeholder-commands"
                                                                                        : "quick.placeholder-files");
    const unsigned long long placeholder_length =
        cellul.len(&(CatenaFinitaCfg){.src = placeholder, .cap = ERR_MSG_MAX_LEN});
    *args->view_out =
        (CliQuickView){s_quick.open,   mode,          s_quick.text,       s_quick.length,
                       s_quick.caret,  placeholder,   placeholder_length, s_quick.open ? s_quick.rows : 0u,
                       s_quick.chosen, s_quick.scroll};
}

int cli_quick_choose(const CliQuickCfg *args)
{
    const unsigned int at = (args->at == CLI_QUICK_CHOSEN) ? s_quick.chosen : args->at;
    if (!s_quick.open || (at >= s_quick.rows))
    {
        return 0;
    }
    QuickRow chosen_row = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_quick.cell,
                            .offset = (unsigned long long)at * EMBED_SIZEOF(chosen_row),
                            .dst = &chosen_row,
                            .bytes = EMBED_SIZEOF(chosen_row)});
    const QuickRow *const row = &chosen_row;
    const int path = ((row->type == CLI_QUICK_ROW_FILE) || (row->type == CLI_QUICK_ROW_LINE) ||
                      (row->type == CLI_QUICK_ROW_SYMBOL)) &&
                     (row->target_length != 0u) && (row->target_length < EMBED_SIZEOF(s_quick.chosen_path));
    const int command = (row->type == CLI_QUICK_ROW_COMMAND) &&
                        (row->target_length < EMBED_SIZEOF(s_quick.chosen_command)) &&
                        (row->keys_length < EMBED_SIZEOF(s_quick.chosen_keys));
    if (!path && !command)
    {
        return 0;
    }
    char *const into = path ? s_quick.chosen_path : s_quick.chosen_command;
    const unsigned long long into_capacity =
        path ? EMBED_SIZEOF(s_quick.chosen_path) : EMBED_SIZEOF(s_quick.chosen_command);
    const unsigned long long target_read =
        (row->target_length < (into_capacity - 1ULL)) ? row->target_length : (into_capacity - 1ULL);
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_quick.cell,
                                                                 .offset = (embed_word)(s_quick.text_at + row->target),
                                                                 .dst = into,
                                                                 .bytes = (embed_word)target_read});
    into[target_read] = '\0';
    const unsigned long long keys_read = (row->keys_length < (EMBED_SIZEOF(s_quick.chosen_keys) - 1ULL))
                                             ? row->keys_length
                                             : (EMBED_SIZEOF(s_quick.chosen_keys) - 1ULL);
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_quick.cell,
                                                                 .offset = (embed_word)(s_quick.text_at + row->keys),
                                                                 .dst = s_quick.chosen_keys,
                                                                 .bytes = (embed_word)keys_read});
    s_quick.chosen_keys[keys_read] = '\0';
    *args->choice_out = (CliQuickChoice){path ? CLI_QUICK_CHOSE_PATH : CLI_QUICK_CHOSE_COMMAND,
                                         path ? s_quick.chosen_path : "",
                                         {row->line, row->column},
                                         row->placed,
                                         command ? s_quick.chosen_command : "",
                                         s_quick.chosen_keys};
    EMBED_CALL(cli_recent.push, CliRecentCfg, .list = path ? CLI_RECENT_FILES : CLI_RECENT_COMMANDS, .entry = into);
    EMBED_CALL(cli_quick.close, CliQuickCfg, .at = 0u);
    return 1;
}

int cli_quick_again(const CliQuickCfg *args)
{
    if (!s_quick.open || !s_quick.reading || (args->now_ms < (s_quick.asked_ms + CLI_QUICK_AGAIN_MS)))
    {
        return 0;
    }
    EMBED_CALL(quick_asked, QuickCtx, .now_ms = args->now_ms, .retain = 1);
    return 1;
}

unsigned long long cli_quick_deadline_ms(const CliQuickCfg *args)
{
    (void)args;
    return (s_quick.open && s_quick.reading) ? (s_quick.asked_ms + CLI_QUICK_AGAIN_MS) : 0ULL;
}

int cli_quick_shift(const CliQuickCfg *args)
{
    const int shift =
        (args->name != EMBED_NULL) && cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Shift", .cap = 8ULL});
    if (!shift)
    {
        s_quick.shift_ms = 0ULL;
        return 0;
    }
    if ((s_quick.shift_ms == 0ULL) || (args->now_ms >= (s_quick.shift_ms + CLI_QUICK_SHIFT_MS)))
    {
        s_quick.shift_ms = args->now_ms;
        return 0;
    }
    return EMBED_CALL(cli_quick.open, CliQuickCfg, .command = s_openers[QUICK_OPENER_EVERYWHERE], .root = args->root,
                      .key = args->key, .displayed = args->displayed, .now_ms = args->now_ms);
}

void cli_quick_close(const CliQuickCfg *args)
{
    (void)args;
    (void)g_platform_guard->movable_buf_release(s_quick.cell, g_quick_owner);
    s_quick.cell = EMBED_NULL;
    s_quick.marks_at = 0ULL;
    s_quick.text_at = 0ULL;
    s_quick.rows = 0u;
    s_quick.text[0] = '\0';
    s_quick.length = 0ULL;
    s_quick.caret = 0ULL;
    s_quick.chosen = 0u;
    s_quick.scroll = 0u;
    s_quick.reading = 0;
    s_quick.open = 0;
    s_quick.everywhere = 0;
}

int cli_quick_fuzzy(void)
{
    return !s_quick.in_a_row;
}

void cli_quick_fuzzy_set(const CliQuickCfg *args)
{
    s_quick.in_a_row = !args->on;
}
