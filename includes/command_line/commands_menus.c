// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// commands_menus.c: the menus open in the window. It holds their levels and rows, and the presses and the moves of
// the pointer on them. It also holds the menus of their own rows, and the keys that open and choose their items.
#include "commands_internal.h"
#include "reader_menus.h"

// the menus open, which only the jobs of the menus read and write
static MenusOpen s_menus_open = {.open = -1};

// The token of the cell of the menus open as the jobs of the menus put them last, and 0 before the first. The atomic
// word holds the integer of the token's address. A reader reads the cell inside a pass of these turnstiles, and no call
// writes a cell after its exchange
static embed_atomic_word s_menus_put;
static EmbedTurnstiles s_menus_put_turnstiles;

// The menus open put in a new cell, and the new cell exchanged for the one in place. The passes before the exchange
// drain, and then the old cell goes back. Where the cells cannot meet the new cell, the cell in place stays
static void commands_menus_put(void)
{
    const CarcerMovableEntry *const cell =
        g_platform_guard->movable_buf_alloc(sizeof(s_menus_open), g_command_line_owner);
    if ((cell == NULL) || !g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                              .cell = cell, .offset = 0ULL, .src = &s_menus_open, .bytes = sizeof(s_menus_open)}))
    {
        (void)g_platform_guard->movable_buf_release(cell, g_command_line_owner);
        return;
    }
    // the token goes through the atomic word as the integer of its address
    const CarcerMovableEntry *const before = (const CarcerMovableEntry *)(embed_word)EMBED_CALL(
        embed_atomic_word_exchange, EmbedAtomicWordExchangeCfg, .word = &s_menus_put,
        .value = (embed_atomic_word_value)(embed_word)cell);
    EMBED_CALL(embed_turnstiles_drain, EmbedTurnstilesDrainCfg, &s_menus_put_turnstiles);
    (void)g_platform_guard->movable_buf_release(before, g_command_line_owner);
}

typedef struct
{
    unsigned long long offset;
    void *dst;
    unsigned long long bytes;
} CommandsPutCtx;

// The `bytes` at `offset` of the menus open, as the cell in place holds them, read into `dst` inside one pass. Before
// the first put, `dst` keeps what the caller gave it
EMBED_INLINE void commands_menus_put_read(const CommandsPutCtx *args)
{
    // Explicit cast carries the address of a local of the caller as the place that the pass enters at
    const unsigned int place = EMBED_CALL(embed_turnstile_enter, EmbedTurnstileEnterCfg, &s_menus_put_turnstiles,
                                          (embed_atomic_uptr_value)(embed_word)args->dst);
    // the atomic word holds the integer of the token's address
    const CarcerMovableEntry *const cell = (const CarcerMovableEntry *)(embed_word)EMBED_CALL(
        embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &s_menus_put);
    if (cell != NULL)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = cell, .offset = args->offset, .dst = args->dst, .bytes = args->bytes});
    }
    EMBED_CALL(embed_turnstile_leave, EmbedTurnstileLeaveCfg, &s_menus_put_turnstiles, place);
}

unsigned int menus_levels(void)
{
    unsigned int levels = 0u;
    EMBED_CALL(commands_menus_put_read, CommandsPutCtx, .offset = offsetof(MenusOpen, levels), .dst = &levels,
               .bytes = sizeof(levels));
    return levels;
}

int menus_open_title(void)
{
    int open = -1;
    EMBED_CALL(commands_menus_put_read, CommandsPutCtx, .offset = offsetof(MenusOpen, open), .dst = &open,
               .bytes = sizeof(open));
    return open;
}

unsigned int menus_place(void)
{
    unsigned int place = 0u;
    EMBED_CALL(commands_menus_put_read, CommandsPutCtx, .offset = offsetof(MenusOpen, place), .dst = &place,
               .bytes = sizeof(place));
    return place;
}

int menus_x(void)
{
    int x = 0;
    EMBED_CALL(commands_menus_put_read, CommandsPutCtx, .offset = offsetof(MenusOpen, x), .dst = &x,
               .bytes = sizeof(x));
    return x;
}

int menus_y(void)
{
    int y = 0;
    EMBED_CALL(commands_menus_put_read, CommandsPutCtx, .offset = offsetof(MenusOpen, y), .dst = &y,
               .bytes = sizeof(y));
    return y;
}

unsigned long long menus_rest_due(void)
{
    unsigned long long due_ms = 0ULL;
    EMBED_CALL(commands_menus_put_read, CommandsPutCtx, .offset = offsetof(MenusOpen, rest_due_ms), .dst = &due_ms,
               .bytes = sizeof(due_ms));
    return due_ms;
}

unsigned int menus_level_rows(const MenusCfg *args)
{
    unsigned int rows = 0u;
    if (args->level < MENU_LEVELS)
    {
        EMBED_CALL(commands_menus_put_read, CommandsPutCtx,
                   .offset = offsetof(MenusOpen, level) + ((unsigned long long)args->level * sizeof(MenuOpen)) +
                             offsetof(MenuOpen, rows),
                   .dst = &rows, .bytes = sizeof(rows));
    }
    return rows;
}

int menus_level_pointed(const MenusCfg *args)
{
    int pointed = -1;
    if (args->level < MENU_LEVELS)
    {
        EMBED_CALL(commands_menus_put_read, CommandsPutCtx,
                   .offset = offsetof(MenusOpen, level) + ((unsigned long long)args->level * sizeof(MenuOpen)) +
                             offsetof(MenuOpen, pointed),
                   .dst = &pointed, .bytes = sizeof(pointed));
    }
    return pointed;
}

int menus_level_opened(const MenusCfg *args)
{
    int opened = -1;
    if (args->level < MENU_LEVELS)
    {
        EMBED_CALL(commands_menus_put_read, CommandsPutCtx,
                   .offset = offsetof(MenusOpen, level) + ((unsigned long long)args->level * sizeof(MenuOpen)) +
                             offsetof(MenuOpen, opened),
                   .dst = &opened, .bytes = sizeof(opened));
    }
    return opened;
}

unsigned int menus_level_serial(const MenusCfg *args)
{
    unsigned int serial = 0u;
    if (args->level < MENU_LEVELS)
    {
        EMBED_CALL(commands_menus_put_read, CommandsPutCtx,
                   .offset = offsetof(MenusOpen, level) + ((unsigned long long)args->level * sizeof(MenuOpen)) +
                             offsetof(MenuOpen, serial),
                   .dst = &serial, .bytes = sizeof(serial));
    }
    return serial;
}

static void menus_answers_run(const MenusOpenCfg *args)
{
    s_menus_open.disabled = args->disabled;
    s_menus_open.checked = args->checked;
    s_menus_open.fill = args->fill;
}

// One menus_answers as a job: what the caller asks
typedef struct
{
    const MenusOpenCfg *args;
} MenusAnswersJob;

static void menus_answers_job(void *context)
{
    const MenusAnswersJob *const job = context;
    menus_answers_run(job->args);
    commands_menus_put();
}

void menus_answers(const MenusOpenCfg *args)
{
    MenusAnswersJob job = {args};
    job_ring_run(&g_commands_menus_jobs, menus_answers_job, &job);
}

static int menus_disabled_run(const MenusCfg *args)
{
    return (s_menus_open.disabled != NULL) && s_menus_open.disabled(args->rows);
}

// One menus_disabled as a job: what the caller asks, and what the job gives back
typedef struct
{
    const MenusCfg *args;
    int out;
} MenusDisabledJob;

static void menus_disabled_job(void *context)
{
    MenusDisabledJob *const job = context;
    job->out = menus_disabled_run(job->args);
}

int menus_disabled(const MenusCfg *args)
{
    MenusDisabledJob job = {args, 0};
    job_ring_run(&g_commands_menus_jobs, menus_disabled_job, &job);
    return job.out;
}

static int menus_checked_run(const MenusCfg *args)
{
    return (s_menus_open.checked != NULL) && s_menus_open.checked(args->rows);
}

// One menus_checked as a job: what the caller asks, and what the job gives back
typedef struct
{
    const MenusCfg *args;
    int out;
} MenusCheckedJob;

static void menus_checked_job(void *context)
{
    MenusCheckedJob *const job = context;
    job->out = menus_checked_run(job->args);
}

int menus_checked(const MenusCfg *args)
{
    MenusCheckedJob job = {args, 0};
    job_ring_run(&g_commands_menus_jobs, menus_checked_job, &job);
    return job.out;
}

static unsigned int menu_titles_run(void)
{
    unsigned int count = 0u;
    // the reader's menus.json sets the bar's titles out where it has menus or hides some
    if (reader_titles(&(ReaderMenusCfg){.count_out = &count}))
    {
        return count;
    }
    for (unsigned int at = 0u; at < g_commands_menus; at += 1u)
    {
        count += menu_displayed(&(MenusCfg){.menu = at}) ? 1u : 0u;
    }
    return count;
}

// One menu_titles as a job: what the job gives back
typedef struct
{
    unsigned int out;
} MenuTitlesJob;

static void menu_titles_job(void *context)
{
    MenuTitlesJob *const job = context;
    job->out = menu_titles_run();
}

unsigned int menu_titles(void)
{
    MenuTitlesJob job = {0};
    job_ring_run(&g_commands_menus_jobs, menu_titles_job, &job);
    return job.out;
}

static unsigned int menu_title_menu_run(const MenusCfg *args)
{
    unsigned int seen = 0u;
    unsigned int titles = 0u;
    if (reader_titles(&(ReaderMenusCfg){.count_out = &titles}))
    {
        return reader_title_menu(&(ReaderMenusCfg){.at = args->at});
    }
    for (unsigned int menu = 0u; menu < g_commands_menus; menu += 1u)
    {
        if (menu_displayed(&(MenusCfg){.menu = menu}))
        {
            if (seen == args->at)
            {
                return menu;
            }
            seen += 1u;
        }
    }
    return 0u;
}

// One menu_title_menu as a job: what the caller asks, and what the job gives back
typedef struct
{
    const MenusCfg *args;
    unsigned int out;
} MenuTitleMenuJob;

static void menu_title_menu_job(void *context)
{
    MenuTitleMenuJob *const job = context;
    job->out = menu_title_menu_run(job->args);
}

unsigned int menu_title_menu(const MenusCfg *args)
{
    MenuTitleMenuJob job = {args, 0};
    job_ring_run(&g_commands_menus_jobs, menu_title_menu_job, &job);
    return job.out;
}

static const char *menu_title_text_run(const MenusCfg *args)
{
    if ((args->menu & MENUS_READER) != 0u)
    {
        return reader_title_text(&(ReaderMenusCfg){.menu = args->menu});
    }
    if (args->menu >= g_commands_menus)
    {
        return "";
    }
    unsigned int menu_token = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = g_commands_menu,
                            .offset = (embed_word)args->menu * sizeof(unsigned int),
                            .dst = &menu_token,
                            .bytes = sizeof(menu_token)});
    return EMBED_CALL(member_string, CommandsCtx, .object = menu_token, .name = "title");
}

// One menu_title_text as a job: what the caller asks, and what the job gives back
typedef struct
{
    const MenusCfg *args;
    const char *out;
} MenuTitleTextJob;

static void menu_title_text_job(void *context)
{
    MenuTitleTextJob *const job = context;
    job->out = menu_title_text_run(job->args);
}

const char *menu_title_text(const MenusCfg *args)
{
    MenuTitleTextJob job = {args, NULL};
    job_ring_run(&g_commands_menus_jobs, menu_title_text_job, &job);
    return job.out;
}

// the row `at` of the list `list` as a menu shows it. That is a line, or an item that is neither hidden nor filled in
// when the menu opens. The code reads it into `item`, where `item` is not NULL. Returns 1, or 0 past them
static int commands_list_row(const CommandsCtx *args)
{
    // a list of the reader's shows each of its rows
    if ((args->list & MENUS_READER) != 0u)
    {
        return reader_list_row(&(ReaderMenusCfg){.list = args->list, .at = args->at, .item = args->item});
    }
    unsigned int seen = 0u;
    unsigned int token = args->list + 1u;
    for (unsigned int each = 0u; (args->list != 0u) && (each < g_commands_tokens[args->list].count); each += 1u)
    {
        CommandLineItem read;
        if (g_commands_tokens[token].type == CFG_JSON_OBJECT)
        {
            EMBED_CALL(command_line_item_read, CommandsCtx, .at = token, .item = &read);
        }
        else
        {
            read = (CommandLineItem){
                .label = "", .command = "", .keys = "", .args = "", .needs = "", .checks = "", .line = 1};
        }
        const int shows = (g_commands_tokens[token].type == CFG_JSON_STRING) ||
                          ((g_commands_tokens[token].type == CFG_JSON_OBJECT) && !read.hidden && !read.fill);
        if (shows && (seen == args->at))
        {
            if (args->item != NULL)
            {
                *args->item = read;
            }
            return 1;
        }
        seen += shows ? 1u : 0u;
        token = g_commands_tokens[token].next;
    }
    return 0;
}

// the name of the `fill` row of the list `list`, the first where it has more than one: the name, or "" where it has
// none
static const char *commands_list_fill(const CommandsCtx *args)
{
    unsigned int token = args->list + 1u;
    // a list of the reader's has no row that the window fills
    const int own = (args->list != 0u) && ((args->list & MENUS_READER) == 0u);
    for (unsigned int each = 0u; own && (each < g_commands_tokens[args->list].count); each += 1u)
    {
        const char *const name = (g_commands_tokens[token].type == CFG_JSON_OBJECT)
                                     ? EMBED_CALL(member_string, CommandsCtx, .object = token, .name = "fill")
                                     : "";
        if (name[0] != '\0')
        {
            return name;
        }
        token = g_commands_tokens[token].next;
    }
    return "";
}

// how many rows the list `list` shows as a menu
static unsigned int commands_list_rows(const CommandsCtx *args)
{
    unsigned int count = 0u;
    while (EMBED_CALL(commands_list_row, CommandsCtx, .list = args->list, .at = count, .item = NULL))
    {
        count += 1u;
    }
    return count;
}

static int menus_row_run(const MenusCfg *args)
{
    const MenuOpen *const menu = &s_menus_open.level[args->level];
    if ((args->level >= s_menus_open.levels) || (args->at >= menu->rows))
    {
        return 0;
    }
    if (menu->own_rows)
    {
        return menus_own_read(&(MenusCfg){.at = args->at, .item = args->item});
    }
    // the rows the window filled in come after the list's rows
    if ((menu->filled != 0u) && (args->at >= menu->rows - menu->filled))
    {
        return menus_own_read(&(MenusCfg){.at = args->at - (menu->rows - menu->filled), .item = args->item});
    }
    if (menu->own != NULL)
    {
        *args->item = menu->own[args->at];
        return 1;
    }
    if (menu->list != 0u)
    {
        return EMBED_CALL(commands_list_row, CommandsCtx, .list = menu->list, .at = args->at, .item = args->item);
    }
    // the titles folded from the bar, each a row of its menu's items
    const unsigned int title_menu = menu_title_menu(&(MenusCfg){.at = s_menus_open.displayed + args->at});
    *args->item = (CommandLineItem){.label = menu_title_text(&(MenusCfg){.menu = title_menu}),
                            .command = "",
                            .keys = "",
                            .args = "",
                            .needs = "",
                            .checks = "",
                            .list = command_line_menu_list(&(MenusCfg){.menu = title_menu})};
    return 1;
}

// One menus_row as a job: what the caller asks, and what the job gives back
typedef struct
{
    const MenusCfg *args;
    int out;
} MenusRowJob;

static void menus_row_job(void *context)
{
    MenusRowJob *const job = context;
    job->out = menus_row_run(job->args);
}

int menus_row(const MenusCfg *args)
{
    MenusRowJob job = {args, 0};
    job_ring_run(&g_commands_menus_jobs, menus_row_job, &job);
    return job.out;
}

static int menus_selectable_run(const MenusCfg *args)
{
    CommandLineItem item;
    if (!menus_row(&(MenusCfg){.level = args->level, .at = args->at, .item = &item}) || item.line)
    {
        return 0;
    }
    const int disabled = (item.list == 0u) && ((item.command[0] == '\0') ||
                                               ((s_menus_open.disabled != NULL) && s_menus_open.disabled(&item)));
    return !disabled;
}

// One menus_selectable as a job: what the caller asks, and what the job gives back
typedef struct
{
    const MenusCfg *args;
    int out;
} MenusSelectableJob;

static void menus_selectable_job(void *context)
{
    MenusSelectableJob *const job = context;
    job->out = menus_selectable_run(job->args);
}

int menus_selectable(const MenusCfg *args)
{
    MenusSelectableJob job = {args, 0};
    job_ring_run(&g_commands_menus_jobs, menus_selectable_job, &job);
    return job.out;
}

// the row that the mark steps to from `from` by `by` around the menu at `level`, past lines and rows that the reader
// cannot choose. Returns its place, or -1 where none is there
static int commands_row_step(const CommandsCtx *args)
{
    // the rows are fewer than an int counts
    const int rows = (int)s_menus_open.level[args->level].rows;
    int at = args->from;
    for (int step = 0; (rows != 0) && (step < rows); step += 1)
    {
        at = ((at + args->by) % rows + rows) % rows;
        if (menus_selectable(&(MenusCfg){.level = args->level, .at = (unsigned int)at}))
        {
            return at;
        }
    }
    return -1;
}

// the menu at `level` opened on `list` or `own` rows, the next number taken
static void commands_level_open(const CommandsCtx *args)
{
    s_menus_open.serials += 1u;
    s_menus_open.level[args->level] = (MenuOpen){args->list, args->own, 0, args->rows, -1, -1, s_menus_open.serials};
}

static void menus_close_run(const MenusCfg *args)
{
    s_menus_open.rest_due_ms = 0ULL;
    if (args->level < s_menus_open.levels)
    {
        s_menus_open.levels = args->level;
        if (args->level != 0u)
        {
            s_menus_open.level[args->level - 1u].opened = -1;
        }
    }
    if (args->level == 0u)
    {
        s_menus_open.open = -1;
    }
}

// One menus_close as a job: what the caller asks
typedef struct
{
    const MenusCfg *args;
} MenusCloseJob;

static void menus_close_job(void *context)
{
    const MenusCloseJob *const job = context;
    menus_close_run(job->args);
    commands_menus_put();
}

void menus_close(const MenusCfg *args)
{
    MenusCloseJob job = {args};
    job_ring_run(&g_commands_menus_jobs, menus_close_job, &job);
}

static void menus_bar_run(const MenusCfg *args)
{
    s_menus_open.displayed = args->displayed;
    s_menus_open.folded = args->folded;
}

// One menus_bar as a job: what the caller asks
typedef struct
{
    const MenusCfg *args;
} MenusBarJob;

static void menus_bar_job(void *context)
{
    const MenusBarJob *const job = context;
    menus_bar_run(job->args);
    commands_menus_put();
}

void menus_bar(const MenusCfg *args)
{
    MenusBarJob job = {args};
    job_ring_run(&g_commands_menus_jobs, menus_bar_job, &job);
}

static void menus_title_open_run(const MenusCfg *args)
{
    menus_close(&(MenusCfg){.level = 0u});
    const unsigned int titles = menu_titles();
    if (s_menus_open.folded && (args->at >= s_menus_open.displayed))
    {
        EMBED_CALL(commands_level_open, CommandsCtx, .level = 0u, .list = 0u, .own = NULL,
                   .rows = (titles > s_menus_open.displayed) ? (titles - s_menus_open.displayed) : 0u);
    }
    else
    {
        const unsigned int list =
            (args->at < titles)
                ? command_line_menu_list(&(MenusCfg){.menu = menu_title_menu(&(MenusCfg){.at = args->at})})
                : 0u;
        EMBED_CALL(commands_level_open, CommandsCtx, .level = 0u, .list = list, .own = NULL,
                   .rows = EMBED_CALL(commands_list_rows, CommandsCtx, .list = list));
    }
    s_menus_open.levels = 1u;
    // the titles are fewer than an int counts
    s_menus_open.open = (int)args->at;
    s_menus_open.level[0].pointed =
        args->marked ? EMBED_CALL(commands_row_step, CommandsCtx, .level = 0u, .from = -1, .by = 1) : -1;
}

// One menus_title_open as a job: what the caller asks
typedef struct
{
    const MenusCfg *args;
} MenusTitleOpenJob;

static void menus_title_open_job(void *context)
{
    const MenusTitleOpenJob *const job = context;
    menus_title_open_run(job->args);
    commands_menus_put();
}

void menus_title_open(const MenusCfg *args)
{
    MenusTitleOpenJob job = {args};
    job_ring_run(&g_commands_menus_jobs, menus_title_open_job, &job);
}

static void menus_row_open_run(const MenusCfg *args)
{
    CommandLineItem item;
    if (!menus_row(&(MenusCfg){.level = args->level, .at = args->at, .item = &item}) || (item.list == 0u) ||
        (args->level >= (MENU_LEVELS - 1u)))
    {
        return;
    }
    menus_close(&(MenusCfg){.level = args->level + 1u});
    EMBED_CALL(commands_level_open, CommandsCtx, .level = args->level + 1u, .list = item.list, .own = NULL,
               .rows = EMBED_CALL(commands_list_rows, CommandsCtx, .list = item.list));
    // A list with a `fill` row gets the window's rows for its name after its own rows. A point menu of the part's own
    // rows closes the menus first. The filled rows and a point menu then never share the rows' cell
    const char *const fill = EMBED_CALL(commands_list_fill, CommandsCtx, .list = item.list);
    if ((fill[0] != '\0') && (s_menus_open.fill != NULL))
    {
        menus_own_begin();
        s_menus_open.fill(fill);
        MenuOpen *const opened = &s_menus_open.level[args->level + 1u];
        opened->filled = menus_own_count();
        opened->rows += opened->filled;
    }
    s_menus_open.levels = args->level + 2u;
    // the row is among the rows, which an int counts
    s_menus_open.level[args->level].opened = (int)args->at;
    s_menus_open.level[args->level + 1u].pointed =
        args->marked ? EMBED_CALL(commands_row_step, CommandsCtx, .level = args->level + 1u, .from = -1, .by = 1) : -1;
}

// One menus_row_open as a job: what the caller asks
typedef struct
{
    const MenusCfg *args;
} MenusRowOpenJob;

static void menus_row_open_job(void *context)
{
    const MenusRowOpenJob *const job = context;
    menus_row_open_run(job->args);
    commands_menus_put();
}

void menus_row_open(const MenusCfg *args)
{
    MenusRowOpenJob job = {args};
    job_ring_run(&g_commands_menus_jobs, menus_row_open_job, &job);
}

static void menus_own_open_run(const MenusCfg *args)
{
    menus_close(&(MenusCfg){.level = 0u});
    EMBED_CALL(commands_level_open, CommandsCtx, .level = 0u, .list = 0u, .own = args->rows, .rows = args->count);
    s_menus_open.level[0].own_rows = args->rows == NULL;
    s_menus_open.levels = 1u;
    s_menus_open.place = args->place;
    s_menus_open.x = args->x;
    s_menus_open.y = args->y;
    s_menus_open.level[0].pointed = EMBED_CALL(commands_row_step, CommandsCtx, .level = 0u, .from = -1, .by = 1);
}

// One menus_own_open as a job: what the caller asks
typedef struct
{
    const MenusCfg *args;
} MenusOwnOpenJob;

static void menus_own_open_job(void *context)
{
    const MenusOwnOpenJob *const job = context;
    menus_own_open_run(job->args);
    commands_menus_put();
}

void menus_own_open(const MenusCfg *args)
{
    MenusOwnOpenJob job = {args};
    job_ring_run(&g_commands_menus_jobs, menus_own_open_job, &job);
}

// A row of a part's own, as built: the item, and where its label and its args stand in the own rows' text. The code
// copies each there, since the part's texts may move or go while the menu is open. That is TEXT_NONE where the item
// has none
typedef struct
{
    CommandLineItem item;
    unsigned long long label_at;
    unsigned long long args_at;
} CommandsOwnRow;

// A part's own rows as built: the rows in a movable cell, and how many there are. Also their texts in a movable cell of
// their own
typedef struct
{
    CommandsCell row;
    unsigned int count;
    CommandsCell text;
} CommandsOwnRows;
static CommandsOwnRows s_own;

// `text` copied to the end of the own rows' text: where the copy starts, or TEXT_NONE where `text` is NULL or
// the cells refuse the copy
static unsigned long long commands_own_text(const CommandsCtx *args)
{
    return (args->text != NULL)
               ? EMBED_CALL(commands_text_put, CommandsCtx, .held = &s_own.text, .text = args->text,
                            .length = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = args->cap}))
               : TEXT_NONE;
}

static void menus_own_begin_run(void)
{
    s_own.count = 0u;
    s_own.row.used = 0ULL;
    s_own.text.used = 0ULL;
}

// menus_own_begin as a job, with no context
static void menus_own_begin_job(void *context)
{
    (void)context;
    menus_own_begin_run();
}

void menus_own_begin(void)
{
    job_ring_run(&g_commands_menus_jobs, menus_own_begin_job, NULL);
}

static void menus_own_row_run(const MenusCfg *args)
{
    const unsigned long long at =
        EMBED_CALL(commands_cell_claim, CommandsCtx, .held = &s_own.row, .bytes = sizeof(CommandsOwnRow));
    if (at == TEXT_NONE)
    {
        return;
    }
    const CommandsOwnRow row = {
        *args->item, EMBED_CALL(commands_own_text, CommandsCtx, .text = args->item->label, .cap = LABEL_MAX_LEN),
        EMBED_CALL(commands_own_text, CommandsCtx, .text = args->item->args, .cap = PATH_MAX_LEN)};
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = s_own.row.cell, .offset = (embed_word)at, .src = &row, .bytes = sizeof(row)});
    s_own.count += 1u;
}

// One menus_own_row as a job: what the caller asks
typedef struct
{
    const MenusCfg *args;
} MenusOwnRowJob;

static void menus_own_row_job(void *context)
{
    const MenusOwnRowJob *const job = context;
    menus_own_row_run(job->args);
}

void menus_own_row(const MenusCfg *args)
{
    MenusOwnRowJob job = {args};
    job_ring_run(&g_commands_menus_jobs, menus_own_row_job, &job);
}

static void menus_own_line_run(void)
{
    menus_own_row(
        &(MenusCfg){.item = &(CommandLineItem){
                        .label = "", .command = "", .keys = "", .args = "", .needs = "", .checks = "", .line = 1}});
}

// menus_own_line as a job, with no context
static void menus_own_line_job(void *context)
{
    (void)context;
    menus_own_line_run();
}

void menus_own_line(void)
{
    job_ring_run(&g_commands_menus_jobs, menus_own_line_job, NULL);
}

static int menus_own_named_run(const MenusCfg *args)
{
    CommandLineItem item;
    if (!menus_named(&(MenusCfg){.name = args->command, .item = &item}))
    {
        return 0;
    }
    item.args = args->item_args;
    menus_own_row(&(MenusCfg){.item = &item});
    return 1;
}

// One menus_own_named as a job: what the caller asks, and what the job gives back
typedef struct
{
    const MenusCfg *args;
    int out;
} MenusOwnNamedJob;

static void menus_own_named_job(void *context)
{
    MenusOwnNamedJob *const job = context;
    job->out = menus_own_named_run(job->args);
}

int menus_own_named(const MenusCfg *args)
{
    MenusOwnNamedJob job = {args, 0};
    job_ring_run(&g_commands_menus_jobs, menus_own_named_job, &job);
    return job.out;
}

static int menus_popup_run(const MenusCfg *args)
{
    for (unsigned int menu = 0u; menu < g_commands_menus; menu += 1u)
    {
        // the word of the menu comes from the catalog ID of its title, and the word is the same in each language
        char word[LABEL_MAX_LEN];
        EMBED_CALL(commands_menu_word.menu_word, CommandsMenuWordCfg, .menu = menu, .word_out = word);
        if (menu_displayed(&(MenusCfg){.menu = menu}) ||
            !cellul.eq(&(CatenaFinitaCfg){.src = word, .other = args->word, .cap = LABEL_MAX_LEN}))
        {
            continue;
        }
        const unsigned int list = command_line_menu_list(&(MenusCfg){.menu = menu});
        const unsigned int rows = EMBED_CALL(commands_list_rows, CommandsCtx, .list = list);
        for (unsigned int at = 0u; at < rows; at += 1u)
        {
            CommandLineItem item;
            (void)EMBED_CALL(commands_list_row, CommandsCtx, .list = list, .at = at, .item = &item);
            // a row runs with the part's word in place of the pattern the list gives
            item.args = item.line ? "" : args->item_args;
            menus_own_row(&(MenusCfg){.item = &item});
        }
        return 1;
    }
    return 0;
}

// One menus_popup as a job: what the caller asks, and what the job gives back
typedef struct
{
    const MenusCfg *args;
    int out;
} MenusPopupJob;

static void menus_popup_job(void *context)
{
    MenusPopupJob *const job = context;
    job->out = menus_popup_run(job->args);
}

int menus_popup(const MenusCfg *args)
{
    MenusPopupJob job = {args, 0};
    job_ring_run(&g_commands_menus_jobs, menus_popup_job, &job);
    return job.out;
}

static void menus_own_relabel_run(const MenusCfg *args)
{
    if (args->at >= s_own.count)
    {
        return;
    }
    CommandsOwnRow row;
    memor.set(&(MemoriaCfg){.dst = &row, .val = 0, .bytes = sizeof(row)});
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = s_own.row.cell, .offset = (embed_word)args->at * sizeof(row), .dst = &row, .bytes = sizeof(row)});
    row.label_at = EMBED_CALL(commands_own_text, CommandsCtx, .text = args->label, .cap = LABEL_MAX_LEN);
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = s_own.row.cell, .offset = (embed_word)args->at * sizeof(row), .src = &row, .bytes = sizeof(row)});
}

// One menus_own_relabel as a job: what the caller asks
typedef struct
{
    const MenusCfg *args;
} MenusOwnRelabelJob;

static void menus_own_relabel_job(void *context)
{
    const MenusOwnRelabelJob *const job = context;
    menus_own_relabel_run(job->args);
}

void menus_own_relabel(const MenusCfg *args)
{
    MenusOwnRelabelJob job = {args};
    job_ring_run(&g_commands_menus_jobs, menus_own_relabel_job, &job);
}

static unsigned int menus_own_count_run(void)
{
    return s_own.count;
}

// One menus_own_count as a job: what the job gives back
typedef struct
{
    unsigned int out;
} MenusOwnCountJob;

static void menus_own_count_job(void *context)
{
    MenusOwnCountJob *const job = context;
    job->out = menus_own_count_run();
}

unsigned int menus_own_count(void)
{
    MenusOwnCountJob job = {0};
    job_ring_run(&g_commands_menus_jobs, menus_own_count_job, &job);
    return job.out;
}

static int menus_own_read_run(const MenusCfg *args)
{
    if (args->at >= s_own.count)
    {
        return 0;
    }
    CommandsOwnRow row;
    memor.set(&(MemoriaCfg){.dst = &row, .val = 0, .bytes = sizeof(row)});
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = s_own.row.cell, .offset = (embed_word)args->at * sizeof(row), .dst = &row, .bytes = sizeof(row)});
    *args->item = row.item;
    if (row.label_at != TEXT_NONE)
    {
        const unsigned long long label_measured = g_platform_guard->movable_buf_measure(
            &(CarcerMovableCfg){.cell = s_own.text.cell,
                                .offset = (embed_word)row.label_at,
                                .bytes = (embed_word)(s_own.text.used - row.label_at)});
        const unsigned long long label_length =
            (label_measured < sizeof(g_commands_row_label)) ? label_measured : (sizeof(g_commands_row_label) - 1ULL);
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_own.text.cell,
                                                                     .offset = (embed_word)row.label_at,
                                                                     .dst = g_commands_row_label,
                                                                     .bytes = (embed_word)label_length});
        g_commands_row_label[label_length] = '\0';
        args->item->label = g_commands_row_label;
    }
    if (row.args_at != TEXT_NONE)
    {
        const unsigned long long args_measured = g_platform_guard->movable_buf_measure(
            &(CarcerMovableCfg){.cell = s_own.text.cell,
                                .offset = (embed_word)row.args_at,
                                .bytes = (embed_word)(s_own.text.used - row.args_at)});
        const unsigned long long args_length =
            (args_measured < sizeof(g_commands_row_args)) ? args_measured : (sizeof(g_commands_row_args) - 1ULL);
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_own.text.cell,
                                                                     .offset = (embed_word)row.args_at,
                                                                     .dst = g_commands_row_args,
                                                                     .bytes = (embed_word)args_length});
        g_commands_row_args[args_length] = '\0';
        args->item->args = g_commands_row_args;
    }
    return 1;
}

// One menus_own_read as a job: what the caller asks, and what the job gives back
typedef struct
{
    const MenusCfg *args;
    int out;
} MenusOwnReadJob;

static void menus_own_read_job(void *context)
{
    MenusOwnReadJob *const job = context;
    job->out = menus_own_read_run(job->args);
}

int menus_own_read(const MenusCfg *args)
{
    MenusOwnReadJob job = {args, 0};
    job_ring_run(&g_commands_menus_jobs, menus_own_read_job, &job);
    return job.out;
}

static const char *menus_own_word_run(const MenusCfg *args)
{
    // the catalog's items carry the pattern of their args->item_args in the catalog's strings. A part's row carries the
    // word that it runs with, which stands in the part's own texts
    const char *const strings =
        (g_commands_string != NULL) ? (const char *)(const void *)(g_commands_string + g_commands_count) : NULL;
    const int catalog = (strings != NULL) && ((embed_word)args->item_args >= (embed_word)strings) &&
                        ((embed_word)args->item_args < (embed_word)(strings + g_commands_size + g_commands_count));
    return ((args->item_args == NULL) || (args->item_args[0] == '\0') || catalog) ? NULL : args->item_args;
}

// One menus_own_word as a job: what the caller asks, and what the job gives back
typedef struct
{
    const MenusCfg *args;
    const char *out;
} MenusOwnWordJob;

static void menus_own_word_job(void *context)
{
    MenusOwnWordJob *const job = context;
    job->out = menus_own_word_run(job->args);
}

const char *menus_own_word(const MenusCfg *args)
{
    MenusOwnWordJob job = {args, NULL};
    job_ring_run(&g_commands_menus_jobs, menus_own_word_job, &job);
    return job.out;
}

static void menus_title_press_run(const MenusCfg *args)
{
    // a title's place on the bar is far inside what an int represents
    if (s_menus_open.open == (int)args->at)
    {
        menus_close(&(MenusCfg){.level = 0u});
    }
    else
    {
        menus_title_open(&(MenusCfg){.at = args->at, .marked = 1});
    }
}

// One menus_title_press as a job: what the caller asks
typedef struct
{
    const MenusCfg *args;
} MenusTitlePressJob;

static void menus_title_press_job(void *context)
{
    const MenusTitlePressJob *const job = context;
    menus_title_press_run(job->args);
}

void menus_title_press(const MenusCfg *args)
{
    MenusTitlePressJob job = {args};
    job_ring_run(&g_commands_menus_jobs, menus_title_press_job, &job);
}

// the row `at` of the menu at `level` chosen into `chosen`, every menu closed: 1 where it has a command
static int commands_choose(const CommandsCtx *args)
{
    const int read = menus_row(&(MenusCfg){.level = args->level, .at = args->at, .item = args->chosen});
    menus_close(&(MenusCfg){.level = 0u});
    return read && (args->chosen->command[0] != '\0');
}

static int menus_row_press_run(const MenusCfg *args)
{
    CommandLineItem item;
    if (!menus_selectable(&(MenusCfg){.level = args->level, .at = args->at}) ||
        !menus_row(&(MenusCfg){.level = args->level, .at = args->at, .item = &item}))
    {
        return 0;
    }
    if (item.list != 0u)
    {
        // a row's place is far inside what an int represents
        s_menus_open.level[args->level].pointed = (int)args->at;
        menus_row_open(&(MenusCfg){.level = args->level, .at = args->at, .marked = 1});
        return 0;
    }
    return EMBED_CALL(commands_choose, CommandsCtx, .level = args->level, .at = args->at, .chosen = args->chosen);
}

// One menus_row_press as a job: what the caller asks, and what the job gives back
typedef struct
{
    const MenusCfg *args;
    int out;
} MenusRowPressJob;

static void menus_row_press_job(void *context)
{
    MenusRowPressJob *const job = context;
    job->out = menus_row_press_run(job->args);
    commands_menus_put();
}

int menus_row_press(const MenusCfg *args)
{
    MenusRowPressJob job = {args, 0};
    job_ring_run(&g_commands_menus_jobs, menus_row_press_job, &job);
    return job.out;
}

static void menus_title_move_run(const MenusCfg *args)
{
    // a title's place on the bar is far inside what an int represents
    if ((s_menus_open.open >= 0) && ((int)args->at != s_menus_open.open))
    {
        menus_title_open(&(MenusCfg){.at = args->at, .marked = 0});
    }
}

// One menus_title_move as a job: what the caller asks
typedef struct
{
    const MenusCfg *args;
} MenusTitleMoveJob;

static void menus_title_move_job(void *context)
{
    const MenusTitleMoveJob *const job = context;
    menus_title_move_run(job->args);
}

void menus_title_move(const MenusCfg *args)
{
    MenusTitleMoveJob job = {args};
    job_ring_run(&g_commands_menus_jobs, menus_title_move_job, &job);
}

static void menus_row_move_run(const MenusCfg *args)
{
    CommandLineItem item;
    if ((args->level >= s_menus_open.levels) ||
        !menus_selectable(&(MenusCfg){.level = args->level, .at = args->at}) ||
        !menus_row(&(MenusCfg){.level = args->level, .at = args->at, .item = &item}))
    {
        return;
    }
    MenuOpen *const menu = &s_menus_open.level[args->level];
    // a row's place is far inside what an int represents
    const int index = (int)args->at;
    if (menu->pointed == index)
    {
        return;
    }
    menu->pointed = index;
    // the row's items open once the pointer rests on it, unless they are open already. The items open beside a sibling
    // close once the pointer rests on a row with none. The code lets go a rest begun before
    const int more = item.list != 0u;
    const int opens = more && (menu->opened != index);
    const int closes = !more && (s_menus_open.levels > (args->level + 1u));
    s_menus_open.rest_level = args->level;
    s_menus_open.rest_index = opens ? index : -1;
    s_menus_open.rest_due_ms = (opens || closes) ? (clock_milliseconds() + MENU_REST_MS) : 0ULL;
}

// One menus_row_move as a job: what the caller asks
typedef struct
{
    const MenusCfg *args;
} MenusRowMoveJob;

static void menus_row_move_job(void *context)
{
    const MenusRowMoveJob *const job = context;
    menus_row_move_run(job->args);
    commands_menus_put();
}

void menus_row_move(const MenusCfg *args)
{
    MenusRowMoveJob job = {args};
    job_ring_run(&g_commands_menus_jobs, menus_row_move_job, &job);
}

static int menus_rest_run(void)
{
    if ((s_menus_open.rest_due_ms == 0ULL) || (clock_milliseconds() < s_menus_open.rest_due_ms))
    {
        return 0;
    }
    s_menus_open.rest_due_ms = 0ULL;
    if (s_menus_open.rest_index >= 0)
    {
        // the index saved is a row's
        menus_row_open(
            &(MenusCfg){.level = s_menus_open.rest_level, .at = (unsigned int)s_menus_open.rest_index, .marked = 0});
    }
    else
    {
        menus_close(&(MenusCfg){.level = s_menus_open.rest_level + 1u});
    }
    return 1;
}

// One menus_rest as a job: what the job gives back
typedef struct
{
    int out;
} MenusRestJob;

static void menus_rest_job(void *context)
{
    MenusRestJob *const job = context;
    job->out = menus_rest_run();
    commands_menus_put();
}

int menus_rest(void)
{
    MenusRestJob job = {0};
    job_ring_run(&g_commands_menus_jobs, menus_rest_job, &job);
    return job.out;
}

// a character in lower case
EMBED_INLINE char commands_lower(const CommandsCtx *args)
{
    // Explicit cast reads the byte as its code point
    return (ascii.in(&(AsciiCfg){.type = MMGR_ASCII_UPPER, .byte = (embed_u8)args->character}))
               ? (char)(args->character - 'A' + 'a')
               : args->character;
}

// whether the key `name` is `required`
EMBED_INLINE int commands_is(const CommandsCtx *args)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = args->required, .cap = 32ULL});
}

// the title on the bar whose character is the single character `name`, -1 for none. Each title's character is the first
// of its characters from a to z that no title before it has
static int commands_title_character(const CommandsCtx *args)
{
    if ((args->name[0] == '\0') || (args->name[1] != '\0'))
    {
        return -1;
    }
    const char required = EMBED_CALL(commands_lower, CommandsCtx, .character = args->name[0]);
    int taken[26] = {0};
    const unsigned int titles = menu_titles();
    for (unsigned int at = 0u; (at < titles) && (at < s_menus_open.displayed); at += 1u)
    {
        const char *const text =
            menu_title_text(&(MenusCfg){.menu = menu_title_menu(&(MenusCfg){.at = at})});
        char character = '\0';
        unsigned int byte = 0u;
        while ((character == '\0') && (text[byte] != '\0'))
        {
            const char lower = EMBED_CALL(commands_lower, CommandsCtx, .character = text[byte]);
            // Explicit cast reads the folded byte as its code point
            character =
                (ascii.in(&(AsciiCfg){.type = MMGR_ASCII_LOWER, .byte = (embed_u8)lower}) && !taken[lower - 'a'])
                    ? lower
                    : '\0';
            byte += 1u;
        }
        if (character == '\0')
        {
            continue;
        }
        taken[character - 'a'] = 1;
        if (character == required)
        {
            // the titles are fewer than an int counts
            return (int)at;
        }
    }
    return -1;
}

// a key's name read: whether Alt is down, whether any other modifier is, and the key's own name after them
static const char *commands_key_read(const CommandsCtx *args)
{
    const char *name = args->name;
    *args->alt = 0;
    *args->modded = 0;
    for (;;)
    {
        if (cellul.starts(&(CatenaFinitaCfg){.src = name, .other = "Alt+", .cap = 64ULL}))
        {
            *args->alt = 1;
            name += 4;
        }
        else if (cellul.starts(&(CatenaFinitaCfg){.src = name, .other = "Mod+", .cap = 64ULL}))
        {
            *args->modded = 1;
            name += 4;
        }
        else if (cellul.starts(&(CatenaFinitaCfg){.src = name, .other = "Shift+", .cap = 64ULL}))
        {
            *args->modded = 1;
            name += 6;
        }
        else
        {
            return name;
        }
    }
}

// the key `name`, taken by the menu open last, `level`. Left and Right step between the menus, or out of and into the
// items under a row. Enter and Space choose or open, and a character marks the next row that it begins
static int commands_level_key(const CommandsCtx *args)
{
    MenuOpen *const menu = &s_menus_open.level[args->level];
    const unsigned int slots = s_menus_open.displayed + (s_menus_open.folded ? 1u : 0u);
    CommandLineItem row;
    const int pointed =
        (menu->pointed >= 0) &&
        menus_row(&(MenusCfg){.level = args->level, .at = (unsigned int)menu->pointed, .item = &row});
    if (EMBED_CALL(commands_is, CommandsCtx, .name = args->name, .required = "Right"))
    {
        if (pointed && (row.list != 0u))
        {
            menus_row_open(&(MenusCfg){.level = args->level, .at = (unsigned int)menu->pointed, .marked = 1});
        }
        else if ((args->level == 0u) && (slots != 0u) && (s_menus_open.open >= 0))
        {
            // the title open is among the titles
            menus_title_open(&(MenusCfg){.at = ((unsigned int)s_menus_open.open + 1u) % slots, .marked = 1});
        }
        return 1;
    }
    if (EMBED_CALL(commands_is, CommandsCtx, .name = args->name, .required = "Left"))
    {
        if (args->level > 0u)
        {
            menus_close(&(MenusCfg){.level = args->level});
        }
        else if ((slots != 0u) && (s_menus_open.open >= 0))
        {
            // the title open is among the titles
            menus_title_open(
                &(MenusCfg){.at = ((unsigned int)s_menus_open.open + slots - 1u) % slots, .marked = 1});
        }
        return 1;
    }
    if (EMBED_CALL(commands_is, CommandsCtx, .name = args->name, .required = "Enter") ||
        EMBED_CALL(commands_is, CommandsCtx, .name = args->name, .required = "Space"))
    {
        if (pointed && (row.list != 0u))
        {
            menus_row_open(&(MenusCfg){.level = args->level, .at = (unsigned int)menu->pointed, .marked = 1});
        }
        else if (pointed &&
                 menus_selectable(&(MenusCfg){.level = args->level, .at = (unsigned int)menu->pointed}))
        {
            *args->chose = EMBED_CALL(commands_choose, CommandsCtx, .level = args->level,
                                      .at = (unsigned int)menu->pointed, .chosen = args->chosen);
        }
        return 1;
    }
    if ((args->name[0] != '\0') && (args->name[1] == '\0'))
    {
        // a character marks the next row it begins, around the end; the rows are fewer than an int counts
        const char required = EMBED_CALL(commands_lower, CommandsCtx, .character = args->name[0]);
        const int rows = (int)menu->rows;
        for (int step = 1; step <= rows; step += 1)
        {
            const int at = ((menu->pointed + step) % rows + rows) % rows;
            CommandLineItem item;
            if (menus_selectable(&(MenusCfg){.level = args->level, .at = (unsigned int)at}) &&
                menus_row(&(MenusCfg){.level = args->level, .at = (unsigned int)at, .item = &item}) &&
                (item.label[0] != '\0') &&
                (EMBED_CALL(commands_lower, CommandsCtx, .character = item.label[0]) == required))
            {
                menu->pointed = at;
                break;
            }
        }
    }
    return 1;
}

static int menus_key_run(const MenusCfg *args)
{
    *args->chose = 0;
    int alt = 0;
    int modded = 0;
    const char *const key =
        EMBED_CALL(commands_key_read, CommandsCtx, .name = args->name, .alt = &alt, .modded = &modded);
    if (alt && !modded)
    {
        const int title = EMBED_CALL(commands_title_character, CommandsCtx, .name = key);
        if (title >= 0)
        {
            // the title is among the titles
            menus_title_open(&(MenusCfg){.at = (unsigned int)title, .marked = 1});
            return 1;
        }
        return 0;
    }
    if ((s_menus_open.levels == 0u) || alt || modded)
    {
        return 0;
    }
    const unsigned int level = s_menus_open.levels - 1u;
    MenuOpen *const menu = &s_menus_open.level[level];
    if (EMBED_CALL(commands_is, CommandsCtx, .name = key, .required = "Escape") ||
        EMBED_CALL(commands_is, CommandsCtx, .name = key, .required = "Tab"))
    {
        menus_close(
            &(MenusCfg){.level = EMBED_CALL(commands_is, CommandsCtx, .name = key, .required = "Tab") ? 0u : level});
        return 1;
    }
    if (EMBED_CALL(commands_is, CommandsCtx, .name = key, .required = "Down") ||
        EMBED_CALL(commands_is, CommandsCtx, .name = key, .required = "Up"))
    {
        menu->pointed =
            EMBED_CALL(commands_row_step, CommandsCtx, .level = level, .from = menu->pointed,
                       .by = EMBED_CALL(commands_is, CommandsCtx, .name = key, .required = "Down") ? 1 : -1);
        return 1;
    }
    if (EMBED_CALL(commands_is, CommandsCtx, .name = key, .required = "Home") ||
        EMBED_CALL(commands_is, CommandsCtx, .name = key, .required = "End"))
    {
        // the rows are fewer than an int counts
        menu->pointed =
            EMBED_CALL(commands_is, CommandsCtx, .name = key, .required = "Home")
                ? EMBED_CALL(commands_row_step, CommandsCtx, .level = level, .from = -1, .by = 1)
                : EMBED_CALL(commands_row_step, CommandsCtx, .level = level, .from = (int)menu->rows, .by = -1);
        return 1;
    }
    return EMBED_CALL(commands_level_key, CommandsCtx, .name = key, .level = level, .chosen = args->chosen,
                      .chose = args->chose);
}

// One command_line_menus_key as a job: what the caller asks, and what the job gives back
typedef struct
{
    const MenusCfg *args;
    int out;
} MenusKeyJob;

static void menus_key_job(void *context)
{
    MenusKeyJob *const job = context;
    job->out = menus_key_run(job->args);
    commands_menus_put();
}

int command_line_menus_key(const MenusCfg *args)
{
    MenusKeyJob job = {args, 0};
    job_ring_run(&g_commands_menus_jobs, menus_key_job, &job);
    return job.out;
}

// the modifiers of a key's name read off its front, into `mods`, with Ctrl and Mod the same bit. Also the key's own
// name after them, with its bytes into `rest`
static const char *commands_mods_read(const CommandsCtx *args)
{
    const char *name = args->name;
    unsigned long long length = args->length;
    static const struct
    {
        const char *mark;
        unsigned long long bytes;
        unsigned int bit;
    } s_marks[] = {{"Ctrl+", 5ULL, 1u}, {"Mod+", 4ULL, 1u}, {"Alt+", 4ULL, 2u}, {"Shift+", 6ULL, 4u}};
    *args->mods = 0u;
    for (unsigned int at = 0u; at < (sizeof(s_marks) / sizeof(s_marks[0]));)
    {
        if ((length >= s_marks[at].bytes) &&
            (memor.cmp(&(MemoriaCfg){.src = name, .other = s_marks[at].mark, .bytes = s_marks[at].bytes}) == 0))
        {
            *args->mods |= s_marks[at].bit;
            name += s_marks[at].bytes;
            length -= s_marks[at].bytes;
            at = 0u;
        }
        else
        {
            at += 1u;
        }
    }
    *args->rest = length;
    return name;
}

// Whether the `bytes` of the stroke `text` name the `length` bytes of the stroke `name`. A stroke is one press, its
// modifiers and its key
static int commands_stroke_is(const CommandsCtx *args)
{
    unsigned int keys_mods = 0u;
    unsigned long long keys_rest = 0ULL;
    const char *const keys_key = EMBED_CALL(commands_mods_read, CommandsCtx, .name = args->text, .length = args->bytes,
                                            .mods = &keys_mods, .rest = &keys_rest);
    unsigned int mods = 0u;
    unsigned long long rest = 0ULL;
    const char *const key = EMBED_CALL(commands_mods_read, CommandsCtx, .name = args->name, .length = args->length,
                                       .mods = &mods, .rest = &rest);
    return (keys_rest != 0ULL) && (keys_rest == rest) && (keys_mods == mods) &&
           (memor.cmp(&(MemoriaCfg){.src = keys_key, .other = key, .bytes = rest}) == 0);
}

// the bytes of the first stroke of `left` bytes at `text`, up to its space, all of them where no space comes
static unsigned long long commands_stroke_bytes(const char *text, unsigned long long left)
{
    const char *const space = cellul.chr(&(CatenaFinitaCfg){.src = text, .cap = (size_t)left, .byte = ' '});
    // a space found lies inside the text
    return (space != NULL) ? (unsigned long long)(space - text) : left;
}

// The keys of a chord are strokes after spaces, as Ctrl+K V. `keys` names `name` where each stroke names its stroke
// and the two have as many
static int menus_keys_name_run(const MenusCfg *args)
{
    const char *keys = args->keys;
    const char *name = args->name;
    unsigned long long keys_left = cellul.len(&(CatenaFinitaCfg){.src = keys, .cap = LABEL_MAX_LEN});
    unsigned long long name_left = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = 64ULL});
    while (1)
    {
        const unsigned long long keys_stroke = commands_stroke_bytes(keys, keys_left);
        const unsigned long long name_stroke = commands_stroke_bytes(name, name_left);
        if (!EMBED_CALL(commands_stroke_is, CommandsCtx, .text = keys, .bytes = keys_stroke, .name = name,
                        .length = name_stroke))
        {
            return 0;
        }
        const int keys_more = keys_stroke < keys_left;
        const int name_more = name_stroke < name_left;
        if (!keys_more || !name_more)
        {
            return keys_more == name_more;
        }
        keys += keys_stroke + 1ULL;
        keys_left -= keys_stroke + 1ULL;
        name += name_stroke + 1ULL;
        name_left -= name_stroke + 1ULL;
    }
}

// Whether the keys `keys` are a chord whose first stroke names the one stroke `name`
static int commands_chord_first(const char *keys, const char *name)
{
    const unsigned long long keys_left = cellul.len(&(CatenaFinitaCfg){.src = keys, .cap = LABEL_MAX_LEN});
    const unsigned long long keys_stroke = commands_stroke_bytes(keys, keys_left);
    return (keys_stroke < keys_left) &&
           EMBED_CALL(commands_stroke_is, CommandsCtx, .text = keys, .bytes = keys_stroke, .name = name,
                      .length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = 64ULL}));
}

// One menus_keys_name as a job: what the caller asks, and what the job gives back
typedef struct
{
    const MenusCfg *args;
    int out;
} MenusKeysNameJob;

static void menus_keys_name_job(void *context)
{
    MenusKeysNameJob *const job = context;
    job->out = menus_keys_name_run(job->args);
}

int menus_keys_name(const MenusCfg *args)
{
    MenusKeysNameJob job = {args, 0};
    job_ring_run(&g_commands_menus_jobs, menus_keys_name_job, &job);
    return job.out;
}

// Whether the reader can choose `item` by its second keys: it is on, and what the second keys need on top is there
EMBED_INLINE int commands_also_on(const CommandsCtx *args)
{
    if ((s_menus_open.disabled == NULL) || (args->item->also_needs == NULL) || (args->item->also_needs[0] == '\0'))
    {
        return 1;
    }
    CommandLineItem needed = *args->item;
    needed.needs = args->item->also_needs;
    return !s_menus_open.disabled(&needed);
}

// The item among the entries of the array at token `list`, those of its groups among them, read into `item`. That item
// has the keys `name`, or its second keys are `name` and what they need on top is there. The reader can choose it.
// Where `by_command` is 1, the item's command is `name`. Where `by_first` is 1, the item's keys or its second keys
// are a chord whose first stroke is `name`. Returns 1, or 0 where none is
static int commands_flat_keyed(const CommandsCtx *args)
{
    unsigned int at = args->list + 1u;
    for (unsigned int each = 0u; each < g_commands_tokens[args->list].count; each += 1u)
    {
        if (g_commands_tokens[at].type == CFG_JSON_OBJECT)
        {
            const unsigned int command = cfg_json_member(g_commands_text, g_commands_tokens, at, "command");
            const unsigned int nested = cfg_json_member(g_commands_text, g_commands_tokens, at, "items");
            if (command != 0u)
            {
                EMBED_CALL(command_line_item_read, CommandsCtx, .at = at, .item = args->item);
                const int first = args->by_first &&
                                  ((commands_chord_first(args->item->keys, args->name)) ||
                                   (commands_chord_first(args->item->also, args->name) &&
                                    EMBED_CALL(commands_also_on, CommandsCtx, .item = args->item))) &&
                                  ((s_menus_open.disabled == NULL) || !s_menus_open.disabled(args->item));
                const int matched =
                    args->by_first ? first
                    : args->by_command
                        ? cellul.eq(&(CatenaFinitaCfg){.src = args->item->command, .other = args->name, .cap = 64ULL})
                        : (((args->item->keys[0] != '\0') &&
                            menus_keys_name(&(MenusCfg){.keys = args->item->keys, .name = args->name})) ||
                           ((args->item->also[0] != '\0') &&
                            menus_keys_name(&(MenusCfg){.keys = args->item->also, .name = args->name}) &&
                            EMBED_CALL(commands_also_on, CommandsCtx, .item = args->item))) &&
                              ((s_menus_open.disabled == NULL) || !s_menus_open.disabled(args->item));
                if (matched)
                {
                    return 1;
                }
            }
            else if ((nested != 0u) && (g_commands_tokens[nested].type == CFG_JSON_ARRAY) &&
                     EMBED_CALL(commands_flat_keyed, CommandsCtx, .list = nested, .name = args->name,
                                .by_command = args->by_command, .by_first = args->by_first, .item = args->item))
            {
                return 1;
            }
        }
        at = g_commands_tokens[at].next;
    }
    return 0;
}

static int menus_keyed_run(const MenusCfg *args)
{
    for (unsigned int menu = 0u; menu < g_commands_menus; menu += 1u)
    {
        const unsigned int list = command_line_menu_list(&(MenusCfg){.menu = menu});
        if ((list != 0u) && EMBED_CALL(commands_flat_keyed, CommandsCtx, .list = list, .name = args->name,
                                       .by_command = 0, .item = args->item))
        {
            return 1;
        }
    }
    return 0;
}

// One menus_keyed as a job: what the caller asks, and what the job gives back
typedef struct
{
    const MenusCfg *args;
    int out;
} MenusKeyedJob;

static void menus_keyed_job(void *context)
{
    MenusKeyedJob *const job = context;
    job->out = menus_keyed_run(job->args);
}

int menus_keyed(const MenusCfg *args)
{
    MenusKeyedJob job = {args, 0};
    job_ring_run(&g_commands_menus_jobs, menus_keyed_job, &job);
    return job.out;
}

// whether a chord of an item of any menu that the reader can choose starts with the stroke `name`
static void menus_chord_first_job(void *context)
{
    MenusKeyedJob *const job = context;
    CommandLineItem item;
    job->out = 0;
    for (unsigned int menu = 0u; (menu < g_commands_menus) && !job->out; menu += 1u)
    {
        const unsigned int list = command_line_menu_list(&(MenusCfg){.menu = menu});
        job->out = (list != 0u) && EMBED_CALL(commands_flat_keyed, CommandsCtx, .list = list, .name = job->args->name,
                                              .by_first = 1, .item = &item);
    }
}

int menus_chord_first(const MenusCfg *args)
{
    MenusKeyedJob job = {args, 0};
    job_ring_run(&g_commands_menus_jobs, menus_chord_first_job, &job);
    return job.out;
}

static int menus_named_run(const MenusCfg *args)
{
    for (unsigned int menu = 0u; menu < g_commands_menus; menu += 1u)
    {
        const unsigned int list = command_line_menu_list(&(MenusCfg){.menu = menu});
        if ((list != 0u) && EMBED_CALL(commands_flat_keyed, CommandsCtx, .list = list, .name = args->name,
                                       .by_command = 1, .item = args->item))
        {
            return 1;
        }
    }
    return 0;
}

// One menus_named as a job: what the caller asks, and what the job gives back
typedef struct
{
    const MenusCfg *args;
    int out;
} MenusNamedJob;

static void menus_named_job(void *context)
{
    MenusNamedJob *const job = context;
    job->out = menus_named_run(job->args);
}

int menus_named(const MenusCfg *args)
{
    MenusNamedJob job = {args, 0};
    job_ring_run(&g_commands_menus_jobs, menus_named_job, &job);
    return job.out;
}
