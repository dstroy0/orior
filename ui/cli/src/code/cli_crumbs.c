// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cli_crumbs.c: the crumbs of the displayed file. A read splits the path at its separators, and finds the declarations
// in the outline that the line is inside. A binary search finds the last whose line is at max the cursor's, and their
// depths give the ones it is in before it. Then the read sets out every crumb and its text in one cell with their size.
// The lines that the crumbs answer for are beside the cell, and a read inside them on the same file reads nothing. A
// menu's texts are in a cell of their own, with their size
#include "../../../../includes/job_ring/job_ring.h"
#include "crumbs.h"
#include "embed_types.h"

#include "../../../../includes/command_line/commands.h"
#include "../../../../includes/pool/pool.h"
#include "../editor/files.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "../../../../includes/code/symbols.h"

// no line past the last; and the max digits a line takes as a menu row's word
#define CRUMBS_PAST (~0ULL)
#define CRUMBS_DIGITS 24u

// A crumb as it is in the cell. It holds its type, and where its text starts among the texts with its bytes. Last,
// its depth, and for a declaration its row of the outline
typedef struct
{
    unsigned int type;
    unsigned int text;
    unsigned int length;
    unsigned int depth;
    unsigned int outline;
} CrumbStored;

// The crumbs. They lie in a movable cell sized to them, the rows first and the texts after them at `text_at`, with
// how many. Then the path read, and the lines from `from` to before `to` the declarations answer for. A read inside
// those lines on the same path leaves the crumbs as they are. Last, whether the crumbs show
typedef struct
{
    const CarcerMovableEntry *cell;
    unsigned long long text_at;
    unsigned int count;
    char path[CLI_PATH_MAX_LEN];
    unsigned long long from;
    unsigned long long to;
    int displayed;
} Crumbs;

static Crumbs s_crumbs = {NULL, 0ULL, 0u, {0}, 0ULL, 0ULL, 1};

// The jobs of the crumbs, on a claim and job ring of their own. Only a job reads and writes them
static CliJobRing s_crumbs_jobs = CLI_JOB_RING_INIT(s_crumbs_jobs);

typedef struct
{
    const char *path;
    const char *root;
    unsigned long long line;
    unsigned int at;
    unsigned int depth;
    unsigned int *chain;
    unsigned int *chain_count;
} CrumbsCtx;

// whether the byte at `at` of `path` separates the folders of a path
EMBED_INLINE int crumbs_separator(const CrumbsCtx *args)
{
    return (args->path[args->at] == '/') || (args->path[args->at] == '\\');
}

// the crumbs released, none located
EMBED_INLINE void crumbs_released(const CrumbsCtx *args)
{
    (void)args;
    (void)g_platform_guard->movable_buf_release(s_crumbs.cell, g_cli_widgets_owner);
    s_crumbs.cell = NULL;
    s_crumbs.text_at = 0ULL;
    s_crumbs.count = 0u;
    s_crumbs.path[0] = '\0';
}

// The declarations the line `line` is inside, innermost first, into `chain`, and their count into `chain_count`. The
// lines they answer for go into the crumbs' `from` and `to`. A binary search finds the last row whose line is at max
// the line. Then each row before it that is less deep than the last taken comes next
EMBED_INLINE void crumbs_chain_read(const CrumbsCtx *args)
{
    const unsigned int rows = EMBED_CALL(cli_outline.rows, CliOutlineCfg, .at = 0u);
    unsigned int low = 0u;
    unsigned int high = rows;
    CliOutlineRow row;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        (void)EMBED_CALL(cli_outline.row, CliOutlineCfg, .at = middle, .row = &row);
        if (row.line <= args->line)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    *args->chain_count = 0u;
    s_crumbs.from = 0ULL;
    s_crumbs.to = CRUMBS_PAST;
    if ((low < rows) && EMBED_CALL(cli_outline.row, CliOutlineCfg, .at = low, .row = &row))
    {
        s_crumbs.to = row.line;
    }
    if (low == 0u)
    {
        return;
    }
    unsigned int depth = CLI_OUTLINE_DEEPEST + 1u;
    for (unsigned int at = low; (at > 0u) && (*args->chain_count <= CLI_OUTLINE_DEEPEST); at -= 1u)
    {
        if (!EMBED_CALL(cli_outline.row, CliOutlineCfg, .at = at - 1u, .row = &row) || (row.depth >= depth))
        {
            continue;
        }
        if (*args->chain_count == 0u)
        {
            s_crumbs.from = row.line;
        }
        args->chain[*args->chain_count] = at - 1u;
        *args->chain_count += 1u;
        depth = row.depth;
        if (depth == 0u)
        {
            break;
        }
    }
}

static void cli_crumbs_begin_run(const CliCrumbsCfg *args)
{
    char saved_text[16];
    const char *const saved = cli_state_entry_value(&(CliStateEntryCfg){
        .entries = args->entries, .key = CLI_CRUMBS_KEY, .out = saved_text, .capacity = sizeof(saved_text)});
    s_crumbs.displayed = (saved == NULL) || !cellul.eq(&(CatenaFinitaCfg){.src = saved, .other = "false", .cap = 8ULL});
}

// One cli_crumbs_begin as a job: what the caller asks
typedef struct
{
    const CliCrumbsCfg *args;
} CliCrumbsBeginJob;

static void cli_crumbs_begin_job(void *context)
{
    const CliCrumbsBeginJob *const job = context;
    cli_crumbs_begin_run(job->args);
}

void cli_crumbs_begin(const CliCrumbsCfg *args)
{
    CliCrumbsBeginJob job = {args};
    cli_job_ring_run(&s_crumbs_jobs, cli_crumbs_begin_job, &job);
}

static void cli_crumbs_read_run(const CliCrumbsCfg *args)
{
    if (!s_crumbs.displayed || (args->path == NULL) || (args->path[0] == '\0'))
    {
        EMBED_CALL(crumbs_released, CrumbsCtx, .at = 0u);
        return;
    }
    const int same =
        (s_crumbs.cell != NULL) &&
        cellul.eq(&(CatenaFinitaCfg){.src = s_crumbs.path, .other = args->path, .cap = CLI_PATH_MAX_LEN}) &&
        (args->line >= s_crumbs.from) && (args->line < s_crumbs.to);
    if (same)
    {
        return;
    }
    // the outline read anew for the file, and the declarations the line is in
    unsigned int chain[CLI_OUTLINE_DEEPEST + 1u];
    unsigned int chained = 0u;
    if (args->key != NULL)
    {
        EMBED_CALL(cli_outline.read, CliOutlineCfg, .key = args->key, .path = args->path);
        EMBED_CALL(crumbs_chain_read, CrumbsCtx, .line = args->line, .chain = chain, .chain_count = &chained);
    }
    else
    {
        s_crumbs.from = 0ULL;
        s_crumbs.to = CRUMBS_PAST;
    }
    // the path's parts counted with their bytes, then the declarations'
    const unsigned long long path_length =
        cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = CLI_PATH_MAX_LEN - 1u});
    unsigned int parts = 1u;
    for (unsigned int at = 0u; at < path_length; at += 1u)
    {
        parts += EMBED_CALL(crumbs_separator, CrumbsCtx, .path = args->path, .at = at) ? 1u : 0u;
    }
    unsigned long long bytes = path_length + parts;
    CliOutlineRow row;
    for (unsigned int each = 0u; each < chained; each += 1u)
    {
        (void)EMBED_CALL(cli_outline.row, CliOutlineCfg, .at = chain[each], .row = &row);
        bytes += row.length + 1ULL;
    }
    const unsigned int count = (parts + chained < CLI_CRUMBS_MAX) ? parts + chained : CLI_CRUMBS_MAX;
    // the rows and texts positioned in a scratch of the temporary tier, then written into a movable cell of their bytes
    const unsigned long long rows_bytes = (unsigned long long)count * sizeof(CrumbStored);
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc(rows_bytes + bytes, g_cli_widgets_owner);
    EMBED_CALL(crumbs_released, CrumbsCtx, .at = 0u);
    if (cell == NULL)
    {
        return;
    }
    CrumbStored *const stored = (CrumbStored *)(void *)cell;
    char *const text = (char *)(cell + rows_bytes);
    // the path copied whole, with a 0 at each separator, and each part is then a text of its own
    memor.cpy(&(MemoriaCfg){.dst = text, .src = args->path, .bytes = path_length});
    text[path_length] = '\0';
    unsigned int positioned = 0u;
    unsigned int start = 0u;
    for (unsigned int at = 0u; (at <= path_length) && (positioned < count); at += 1u)
    {
        const int ends = (at == path_length) || EMBED_CALL(crumbs_separator, CrumbsCtx, .path = args->path, .at = at);
        if (!ends)
        {
            continue;
        }
        text[at] = '\0';
        stored[positioned] =
            (CrumbStored){(at == path_length) ? CLI_CRUMB_FILE : CLI_CRUMB_FOLDER, start, at - start, positioned, 0u};
        positioned += 1u;
        start = at + 1u;
    }
    // the declarations outermost first, each text after the path's
    unsigned long long used = path_length + 1ULL;
    for (unsigned int each = chained; (each > 0u) && (positioned < count); each -= 1u)
    {
        (void)EMBED_CALL(cli_outline.row, CliOutlineCfg, .at = chain[each - 1u], .row = &row);
        memor.cpy(&(MemoriaCfg){.dst = text + used, .src = row.name, .bytes = row.length});
        text[used + row.length] = '\0';
        // the texts are inside a cell no larger than the pool, which an unsigned int counts
        stored[positioned] =
            (CrumbStored){CLI_CRUMB_SYMBOL, (unsigned int)used, (unsigned int)row.length, row.depth, chain[each - 1u]};
        positioned += 1u;
        used += row.length + 1ULL;
    }
    const embed_word positioned_bytes = (embed_word)rows_bytes + (embed_word)used;
    s_crumbs.cell = g_platform_guard->movable_buf_alloc(positioned_bytes, g_cli_widgets_owner);
    if (s_crumbs.cell != NULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = s_crumbs.cell, .src = cell, .bytes = positioned_bytes});
        s_crumbs.text_at = rows_bytes;
        s_crumbs.count = positioned;
        memor.cpy(&(MemoriaCfg){.dst = s_crumbs.path, .src = args->path, .bytes = path_length});
        s_crumbs.path[path_length] = '\0';
    }
    g_platform_guard->buf_release(cell, g_cli_widgets_owner);
}

// One cli_crumbs_read as a job: what the caller asks
typedef struct
{
    const CliCrumbsCfg *args;
} CliCrumbsReadJob;

static void cli_crumbs_read_job(void *context)
{
    const CliCrumbsReadJob *const job = context;
    cli_crumbs_read_run(job->args);
}

void cli_crumbs_read(const CliCrumbsCfg *args)
{
    CliCrumbsReadJob job = {args};
    cli_job_ring_run(&s_crumbs_jobs, cli_crumbs_read_job, &job);
}

static unsigned int cli_crumbs_rows_run(const CliCrumbsCfg *args)
{
    (void)args;
    return s_crumbs.displayed ? s_crumbs.count : 0u;
}

// One cli_crumbs_rows as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliCrumbsCfg *args;
    unsigned int out;
} CliCrumbsRowsJob;

static void cli_crumbs_rows_job(void *context)
{
    CliCrumbsRowsJob *const job = context;
    job->out = cli_crumbs_rows_run(job->args);
}

unsigned int cli_crumbs_rows(const CliCrumbsCfg *args)
{
    CliCrumbsRowsJob job = {args, 0};
    cli_job_ring_run(&s_crumbs_jobs, cli_crumbs_rows_job, &job);
    return job.out;
}

static int cli_crumbs_row_run(const CliCrumbsCfg *args)
{
    if (!s_crumbs.displayed || (args->at >= s_crumbs.count))
    {
        return 0;
    }
    CrumbStored stored = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_crumbs.cell,
                            .offset = (unsigned long long)args->at * sizeof(stored),
                            .dst = &stored,
                            .bytes = sizeof(stored)});
    args->row->type = stored.type;
    args->row->length = stored.length;
    args->row->depth = stored.depth;
    {
        const embed_word text_length =
            ((&stored)->length < (CLI_PATH_MAX_LEN - 1u)) ? (&stored)->length : (CLI_PATH_MAX_LEN - 1u);
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_crumbs.cell,
                                .offset = (embed_word)s_crumbs.text_at + (&stored)->text,
                                .dst = args->row->text,
                                .bytes = text_length});
        args->row->text[text_length] = '\0';
    }
    return 1;
}

// One cli_crumbs_row as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliCrumbsCfg *args;
    int out;
} CliCrumbsRowJob;

static void cli_crumbs_row_job(void *context)
{
    CliCrumbsRowJob *const job = context;
    job->out = cli_crumbs_row_run(job->args);
}

int cli_crumbs_row(const CliCrumbsCfg *args)
{
    CliCrumbsRowJob job = {args, 0};
    cli_job_ring_run(&s_crumbs_jobs, cli_crumbs_row_job, &job);
    return job.out;
}

// A menu row as the crumbs position it: its label and its word, each `length` bytes
typedef struct
{
    const char *label;
    unsigned long long label_length;
    const char *word_text;
    unsigned long long word_length;
} CrumbsMenuRow;

typedef struct
{
    const CrumbsMenuRow *rows;
    unsigned int count;
    const char *command;
} CrumbsMenuCtx;

// The menu's rows, `count` of them, built as the menus' own, each running `command` with its word. Their texts, each
// with a 0, lie in a cell of this call, which the menus copy. Returns 1, or 0 where none is or the cell is not there
EMBED_INLINE int crumbs_menu_built(const CrumbsMenuCtx *args)
{
    unsigned long long bytes = 0ULL;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        bytes += args->rows[at].label_length + args->rows[at].word_length + 2ULL;
    }
    char *const texts = (args->count != 0u) ? g_platform_guard->temporary_buf_alloc(bytes, g_cli_widgets_owner) : NULL;
    if (texts == NULL)
    {
        return 0;
    }
    cli_menus_own_begin();
    unsigned long long used = 0ULL;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const CrumbsMenuRow *const row = &args->rows[at];
        char *const label = texts + used;
        memor.cpy(&(MemoriaCfg){.dst = label, .src = row->label, .bytes = row->label_length});
        label[row->label_length] = '\0';
        char *const word_copy = label + row->label_length + 1ULL;
        memor.cpy(&(MemoriaCfg){.dst = word_copy, .src = row->word_text, .bytes = row->word_length});
        word_copy[row->word_length] = '\0';
        used += row->label_length + row->word_length + 2ULL;
        cli_menus_own_row(
            &(CliMenusCfg){.item = &(CliItem){label, args->command, "", word_copy, "", "", 0, 0, 0, 0, 0u}});
    }
    g_platform_guard->buf_release(texts, g_cli_widgets_owner);
    return 1;
}

// A folder's entries as the menu's rows, at max CLI_MENU_OWN_ROWS of them. Each entry's name and path go into buffers
// of this call, and the menu copies them into its own rows. `context` gets 1 where the menu has rows
static void crumbs_folder_rows(const CliFilesListedEachCfg *each)
{
    int *const built = each->context;
    const CliFilesListed *const listed = each->listed;
    if (listed->count == 0u)
    {
        return;
    }
    cli_menus_own_begin();
    for (unsigned int at = 0u; (at < listed->count) && (at < CLI_MENU_OWN_ROWS); at += 1u)
    {
        char name[CLI_PATH_MAX_LEN];
        char path[CLI_PATH_MAX_LEN];
        CliFileEntry entry;
        (void)EMBED_CALL(cli_files_listed.at, CliFilesListedAtCfg, .listed = listed, .index = at, .entry_out = &entry,
                         .name_out = name, .path_out = path);
        cli_menus_own_row(&(CliMenusCfg){.item = &(CliItem){name, "file-open", "", path, "", "", 0, 0, 0, 0, 0u}});
    }
    *built = 1;
}

// the entries of the folder of the first `length` bytes of the path read, the top where 0, in the tree at `root`, as
// the menu's rows
EMBED_INLINE int crumbs_folder_menu(const CrumbsCtx *args)
{
    char folder[CLI_PATH_MAX_LEN];
    memor.cpy(&(MemoriaCfg){.dst = folder, .src = s_crumbs.path, .bytes = args->at});
    folder[args->at] = '\0';
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    int built = 0;
    (void)EMBED_CALL(cli_files_listing.entries_each, CliFilesEntriesCfg, .root = args->root, .dir = folder,
                     .each = crumbs_folder_rows, .context = &built, .err_msg = &err_msg);
    return built;
}

// The declarations at the depth `depth` under the one the outline's row `at` is in, or at the top where it is in
// none. They become the menu's rows, each word its line
EMBED_INLINE int crumbs_symbol_menu(const CrumbsCtx *args)
{
    const unsigned int rows = EMBED_CALL(cli_outline.rows, CliOutlineCfg, .at = 0u);
    CliOutlineRow row;
    // the row the declaration is in: the nearest before it located less deep
    unsigned int first = 0u;
    unsigned int parent_depth = 0u;
    int parented = 0;
    for (unsigned int at = args->at; (at > 0u) && !parented; at -= 1u)
    {
        if (EMBED_CALL(cli_outline.row, CliOutlineCfg, .at = at - 1u, .row = &row) && (row.depth < args->depth))
        {
            first = at;
            parent_depth = row.depth;
            parented = 1;
        }
    }
    CrumbsMenuRow menu[CLI_MENU_OWN_ROWS];
    char digits[CLI_MENU_OWN_ROWS][CRUMBS_DIGITS];
    // each row's name copied beside its digits, as the row read is one for every pass
    char names[CLI_MENU_OWN_ROWS][CLI_PATH_MAX_LEN];
    unsigned int count = 0u;
    for (unsigned int at = first; (at < rows) && (count < CLI_MENU_OWN_ROWS); at += 1u)
    {
        if (!EMBED_CALL(cli_outline.row, CliOutlineCfg, .at = at, .row = &row) ||
            (parented && (row.depth <= parent_depth)))
        {
            break;
        }
        if (row.depth != args->depth)
        {
            continue;
        }
        VerbaLinea line = {digits[count], CRUMBS_DIGITS, 0ULL};
        mmgr_line_decimal(&line, row.line, 1u);
        memor.cpy(&(MemoriaCfg){.dst = names[count], .src = row.name, .bytes = sizeof(names[count])});
        menu[count] = (CrumbsMenuRow){names[count], row.length, digits[count], mmgr_line_finish(&line)};
        count += 1u;
    }
    return EMBED_CALL(crumbs_menu_built, CrumbsMenuCtx, .rows = menu, .count = count, .command = "symbol-go");
}

static int cli_crumbs_menu_run(const CliCrumbsCfg *args)
{
    if (!s_crumbs.displayed || (args->at >= s_crumbs.count))
    {
        return 0;
    }
    CrumbStored stored = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_crumbs.cell,
                            .offset = (unsigned long long)args->at * sizeof(stored),
                            .dst = &stored,
                            .bytes = sizeof(stored)});
    if (stored.type == CLI_CRUMB_SYMBOL)
    {
        return EMBED_CALL(crumbs_symbol_menu, CrumbsCtx, .at = stored.outline, .depth = stored.depth);
    }
    // a folder's own entries, and a file's folder's: the path up to the crumb's end, or up to the separator before it
    const unsigned int end =
        (stored.type == CLI_CRUMB_FOLDER) ? stored.text + stored.length : ((stored.text > 0u) ? stored.text - 1u : 0u);
    return EMBED_CALL(crumbs_folder_menu, CrumbsCtx, .root = args->root, .at = end);
}

// One cli_crumbs_menu as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliCrumbsCfg *args;
    int out;
} CliCrumbsMenuJob;

static void cli_crumbs_menu_job(void *context)
{
    CliCrumbsMenuJob *const job = context;
    job->out = cli_crumbs_menu_run(job->args);
}

int cli_crumbs_menu(const CliCrumbsCfg *args)
{
    CliCrumbsMenuJob job = {args, 0};
    cli_job_ring_run(&s_crumbs_jobs, cli_crumbs_menu_job, &job);
    return job.out;
}

int cli_crumbs_go(const CliCrumbsCfg *args)
{
    if ((args->text == NULL) || (args->text[0] == '\0'))
    {
        return 0;
    }
    unsigned long long line = 0ULL;
    for (unsigned int at = 0u; args->text[at] != '\0'; at += 1u)
    {
        const char digit = args->text[at];
        // Explicit cast reads the byte as its code point
        if (!ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)digit}) || (at >= CRUMBS_DIGITS))
        {
            return 0;
        }
        // a digit's value is 0 to 9, which the byte less '0' is
        line = (line * 10ULL) + (unsigned long long)(digit - '0');
    }
    *args->place_out = (CliPosition){line, 0ULL};
    return 1;
}

static int cli_crumbs_displayed_run(const CliCrumbsCfg *args)
{
    (void)args;
    return s_crumbs.displayed;
}

// One cli_crumbs_displayed as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliCrumbsCfg *args;
    int out;
} CliCrumbsDisplayedJob;

static void cli_crumbs_displayed_job(void *context)
{
    CliCrumbsDisplayedJob *const job = context;
    job->out = cli_crumbs_displayed_run(job->args);
}

int cli_crumbs_displayed(const CliCrumbsCfg *args)
{
    CliCrumbsDisplayedJob job = {args, 0};
    cli_job_ring_run(&s_crumbs_jobs, cli_crumbs_displayed_job, &job);
    return job.out;
}

static void cli_crumbs_displayed_set_run(const CliCrumbsCfg *args)
{
    s_crumbs.displayed = args->on;
    if (!args->on)
    {
        EMBED_CALL(crumbs_released, CrumbsCtx, .at = 0u);
    }
    // the folder the save writes into and the error line, for the save alone
    char *const folder =
        g_platform_guard->temporary_buf_alloc(CLI_PATH_MAX_LEN + CLI_ERR_MSG_MAX_LEN, g_cli_widgets_owner);
    if (folder == NULL)
    {
        return;
    }
    VerbaLinea err_msg = {folder + CLI_PATH_MAX_LEN, CLI_ERR_MSG_MAX_LEN, 0ULL};
    if (EMBED_CALL(cli_folder_internal.home_folder, CliFolderCtx, .folder_out = folder))
    {
        (void)cli_state_value_save(&(CliStateValueCfg){
            .folder = folder, .key = CLI_CRUMBS_KEY, .value = args->on ? "true" : "false", .err_msg = &err_msg});
    }
    g_platform_guard->buf_release(folder, g_cli_widgets_owner);
}

// One cli_crumbs_displayed_set as a job: what the caller asks
typedef struct
{
    const CliCrumbsCfg *args;
} CliCrumbsDisplayedSetJob;

static void cli_crumbs_displayed_set_job(void *context)
{
    const CliCrumbsDisplayedSetJob *const job = context;
    cli_crumbs_displayed_set_run(job->args);
}

void cli_crumbs_displayed_set(const CliCrumbsCfg *args)
{
    CliCrumbsDisplayedSetJob job = {args};
    cli_job_ring_run(&s_crumbs_jobs, cli_crumbs_displayed_set_job, &job);
}
