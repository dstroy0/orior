// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// db_grid.c: a statement's result as the grid draws it. The adopt reads the run's answer into a tree for the call
// alone, and lays out two movable cells. The code lays out each in a cell of the call and writes it once. The first is
// the head: a record of numbers for each column, and one for each message line. Then come every label, type, line and
// the title, as texts with their ends. The second is the stretch: a start, a length and a null flag a cell, then every
// cell's bytes.
//
// Every reader copies out of the cells. The result's sentence is in its own bytes, laid out again as the rows read or
// the end change. The step follows the first row in view with its speed and the smoothed time that a read takes. A
// thread reads the stretch that the view heads into in one read of the run. The step takes its rows, and lets the rows
// outside it go
#include "db_grid.h"

#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "db_pane.h"

// The bytes that a read of rows can answer. Also the mark for a row that waits, and the SQL word for a null cell. The
// row past the read rows takes its words from the catalog
#define GRID_ANSWER (1ULL << 22u)
#define GRID_WAIT "\xE2\x80\xA6"
#define GRID_NULL "NULL"

// A column's numbers: its label's and its type's places in the head's texts, with their bytes, and whether its values
// are numbers. Also its width, and its start in characters from the first column
typedef struct
{
    unsigned long long label;
    unsigned long long label_length;
    unsigned long long type;
    unsigned long long type_length;
    int numeric;
    unsigned int width;
    unsigned long long start;
} GridColumn;

// A message line's place in the head's texts and its bytes
typedef struct
{
    unsigned long long text;
    unsigned long long length;
} GridLine;

// The grid: the head's movable cell, its columns from its start, and its lines from `line_at`, with whether they are a
// failure's. Also its texts from `text_at`. Also the head as the code lays it out in a cell of the call, with its
// columns, lines and texts, EMBED_NULL between layouts. Also the title in its own bytes, and its place and bytes in the
// head's texts, as for the tag and the zone. Also the run's connection.
//
// Then the stretch's movable cell, its first row, and how many rows it stores. Also its cells' starts from its start,
// their lengths from `length_at`, their null flags from `null_at`, and its text from `cell_text_at`. Also the rows read
// and whether the run ended, with its time. Also the sentence in its own bytes with its end, and how many. Also the
// column panned to, and the rows that the view reached. Last are the motion's first row followed, when, its speed in
// rows a second, and the smoothed time that a read takes
typedef struct
{
    const CarcerMovableEntry *head_cell;
    unsigned long long line_at;
    unsigned long long text_at;
    unsigned char *head_positioned;
    unsigned long long head_bytes;
    GridColumn *column;
    unsigned int columns;
    GridLine *line;
    unsigned int lines;
    int failed;
    char *head_text;
    char title_text[NAME_MAX_LEN];
    unsigned long long title;
    unsigned long long title_length;
    unsigned long long tag;
    unsigned long long tag_length;
    unsigned long long zone;
    unsigned long long zone_length;
    unsigned long long ms;
    CliDbOpen *open;
    const CarcerMovableEntry *stretch_cell;
    unsigned long long length_at;
    unsigned long long null_at;
    unsigned long long cell_text_at;
    unsigned long long first;
    unsigned long long stored;
    unsigned long long read;
    int done;
    char sentence[ERR_MSG_MAX_LEN];
    unsigned long long sentence_length;
    unsigned int offset;
    unsigned long long view_first;
    unsigned long long view_last;
    unsigned long long motion_first;
    unsigned long long motion_ms;
    long long speed;
    unsigned long long read_ms;
    int refused;
} Grid;

static Grid s_grid;

// The serial of the result that the grid shows, which moves as it shows another one or none
static unsigned long long s_grid_result;

// One page of a result that a thread reads: `count` rows from `from` of the connection `open`, for the result `result`.
// `answer` is its JSON of `size` bytes in a movable cell, EMBED_NULL where the read failed, after `took_ms`. The thread
// alone has the record from the begin until `ended` is 1, except for `located` and `lets_go`. They tell whether the
// page is out, and whether the pane let the connection go. The view was at `view_first` to `view_last` at the begin
typedef struct
{
    Thread thread;
    int located;
    int lets_go;
    embed_atomic_u32 ended;
    CliDbOpen *open;
    unsigned long long result;
    unsigned long long from;
    unsigned long long count;
    unsigned long long view_first;
    unsigned long long view_last;
    const CarcerMovableEntry *answer;
    unsigned long long size;
    unsigned long long took_ms;
} GridPage;

static GridPage s_page;

// what wakes the view's thread as a page ends
static void (*s_page_woken)(void);

// The jobs of the grid, on a claim and job ring of their own. Only a job reads and writes them
static JobRing s_grid_jobs = JOB_RING_INIT(s_grid_jobs);

// the place of the column `at_`'s numbers in the head cell, and of the line `at_`'s place in it
#define GRID_COLUMN_AT(at_) ((unsigned long long)(at_) * EMBED_SIZEOF(GridColumn))
#define GRID_LINE_AT(at_) (s_grid.line_at + ((unsigned long long)(at_) * EMBED_SIZEOF(GridLine)))

typedef struct
{
    const Json *json;
    unsigned int node;
    unsigned int rows;
    unsigned long long from;
    const char *text;
    unsigned long long size;
    unsigned long long *length_out;
    unsigned long long count;
    char *dst;
    unsigned long long capacity;
    unsigned long long *start_out;
    unsigned long long *length_pointer;
    unsigned char *null_out;
} GridCtx;

// the bytes of a string node, 0 for a null one
EMBED_INLINE unsigned long long string_length(const GridCtx *args)
{
    unsigned long long length = 0ULL;
    const char *const text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg,
                                        .json_read = args->json, .node = args->node, .length_pointer = &length);
    return (text != EMBED_NULL) ? length : 0ULL;
}

// the characters of `size` bytes of `text`, each a lead byte of UTF-8
EMBED_INLINE unsigned long long characters_of(const GridCtx *args)
{
    unsigned long long characters = 0ULL;
    for (unsigned long long at = 0ULL; at < args->size; at += 1ULL)
    {
        // a byte read as its bits
        characters += ((((unsigned char)args->text[at]) & 0xC0u) != 0x80u) ? 1ULL : 0ULL;
    }
    return characters;
}

// `size` bytes of the head's texts from `from` copied into `dst` of `capacity` bytes with its end, cut to fit: how many
EMBED_INLINE unsigned long long head_text_read(const GridCtx *args)
{
    const unsigned long long copied = (args->size < args->capacity) ? args->size : args->capacity - 1ULL;
    if ((copied != 0ULL) && (s_grid.head_cell != EMBED_NULL))
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_grid.head_cell, .offset = s_grid.text_at + args->from, .dst = args->dst, .bytes = copied});
    }
    args->dst[copied] = '\0';
    return copied;
}

// the cell `count` of the stretch read: its start into `start_out`, its bytes into `length_pointer` and whether it is
// null into `null_out`
EMBED_INLINE void cell_numbers_read(const GridCtx *args)
{
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_grid.stretch_cell,
                            .offset = args->count * EMBED_SIZEOF(unsigned long long),
                            .dst = args->start_out,
                            .bytes = EMBED_SIZEOF(unsigned long long)});
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_grid.stretch_cell,
                            .offset = s_grid.length_at + (args->count * EMBED_SIZEOF(unsigned long long)),
                            .dst = args->length_pointer,
                            .bytes = EMBED_SIZEOF(unsigned long long)});
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = s_grid.stretch_cell, .offset = s_grid.null_at + args->count, .dst = args->null_out, .bytes = 1ULL});
}

// `size` bytes of the stretch's text from `from` copied into `dst` of `capacity` bytes with its end, cut to fit: how
// many
EMBED_INLINE unsigned long long cell_text_read(const GridCtx *args)
{
    const unsigned long long copied = (args->size < args->capacity) ? args->size : args->capacity - 1ULL;
    if (copied != 0ULL)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_grid.stretch_cell,
                                                                     .offset = s_grid.cell_text_at + args->from,
                                                                     .dst = args->dst,
                                                                     .bytes = copied});
    }
    args->dst[copied] = '\0';
    return copied;
}

// the stretch's cell released, no row stored
EMBED_INLINE void stretch_released(const GridCtx *args)
{
    (void)args;
    if (s_grid.stretch_cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(s_grid.stretch_cell, g_db_pane_owner);
    }
    s_grid.stretch_cell = EMBED_NULL;
    s_grid.stored = 0ULL;
    s_grid.first = 0ULL;
    s_grid.length_at = 0ULL;
    s_grid.null_at = 0ULL;
    s_grid.cell_text_at = 0ULL;
}

// the rows array `node` of the tree, `rows` of them from the row `from`. The code lays them out as the stretch in a
// cell of this call, and writes them once into a movable cell sized to them. The call gives 1, or 0 where the cells
// cannot meet them, with the stretch as it was
EMBED_INLINE int stretch_positioned(const GridCtx *args)
{
    const unsigned long long cells = (unsigned long long)args->rows * s_grid.columns;
    unsigned long long text_bytes = 0ULL;
    for (unsigned int row = 0u; row < args->rows; row += 1u)
    {
        const unsigned int values = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                               .json_read = args->json, .array = args->node, .index = row);
        for (unsigned int column = 0u; column < s_grid.columns; column += 1u)
        {
            text_bytes += EMBED_CALL(string_length, GridCtx, .json = args->json,
                                     .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                                        .json_read = args->json, .array = values, .index = column)) +
                          1ULL;
        }
    }
    const unsigned long long numbers = cells * 2ULL * EMBED_SIZEOF(unsigned long long);
    const unsigned long long flags = (cells + 7ULL) & ~7ULL;
    const unsigned long long bytes = numbers + flags + text_bytes + 1ULL;
    unsigned char *const stretch = g_platform_guard->temporary_buf_alloc(bytes, g_db_pane_owner);
    if (stretch == EMBED_NULL)
    {
        return 0;
    }
    unsigned long long *const cell_at = (unsigned long long *)(void *)stretch;
    unsigned long long *const cell_length = cell_at + cells;
    unsigned char *const cell_null = stretch + numbers;
    char *const cell_text = (char *)(stretch + numbers + flags);
    unsigned long long used = 0ULL;
    for (unsigned int row = 0u; row < args->rows; row += 1u)
    {
        const unsigned int values = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                               .json_read = args->json, .array = args->node, .index = row);
        for (unsigned int column = 0u; column < s_grid.columns; column += 1u)
        {
            const unsigned int value = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                                  .json_read = args->json, .array = values, .index = column);
            unsigned long long length = 0ULL;
            const char *const text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg,
                                                .json_read = args->json, .node = value, .length_pointer = &length);
            const unsigned long long at = ((unsigned long long)row * s_grid.columns) + column;
            cell_at[at] = used;
            cell_length[at] = (text != EMBED_NULL) ? length : 0ULL;
            cell_null[at] = (text == EMBED_NULL) ? 1u : 0u;
            if ((text != EMBED_NULL) && (length != 0ULL))
            {
                memor.cpy(&(MemoriaCfg){.dst = cell_text + used, .src = text, .bytes = length});
            }
            cell_text[used + cell_length[at]] = '\0';
            used += cell_length[at] + 1ULL;
        }
    }
    const CarcerMovableEntry *const cell = g_platform_guard->movable_buf_alloc(bytes, g_db_pane_owner);
    if (cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .src = stretch, .bytes = bytes});
        EMBED_CALL(stretch_released, GridCtx, .rows = 0u);
        s_grid.stretch_cell = cell;
        s_grid.length_at = cells * EMBED_SIZEOF(unsigned long long);
        s_grid.null_at = numbers;
        s_grid.cell_text_at = numbers + flags;
        s_grid.first = args->from;
        s_grid.stored = args->rows;
    }
    g_platform_guard->buf_release(stretch, g_db_pane_owner);
    return cell != EMBED_NULL;
}

// the result's sentence laid out again in its bytes. That is the title, the rows read, with a plus while the server has
// more, the time, the zone and the tag. Or it is the title and the failure
EMBED_INLINE void sentence_positioned(const GridCtx *args)
{
    (void)args;
    VerbaLinea line = {s_grid.sentence, EMBED_SIZEOF(s_grid.sentence), 0ULL};
    (void)mmgr_line_put_n(&line, s_grid.title_text, s_grid.title_length);
    if (s_grid.failed)
    {
        (void)mmgr_line_put(&line, ": failed");
    }
    else
    {
        (void)mmgr_line_put(&line, ": ");
        mmgr_line_decimal(&line, s_grid.read, 1u);
        (void)mmgr_line_put(&line, s_grid.done ? " rows \xC2\xB7 " : "+ rows \xC2\xB7 ");
        mmgr_line_decimal(&line, s_grid.ms, 1u);
        (void)mmgr_line_put(&line, " ms");
        char text[ERR_MSG_MAX_LEN];
        if (s_grid.zone_length != 0ULL)
        {
            const unsigned long long zone =
                EMBED_CALL(head_text_read, GridCtx, .from = s_grid.zone, .size = s_grid.zone_length, .dst = text,
                           .capacity = EMBED_SIZEOF(text));
            command_line_message_put(&(MessageCfg){.id = "db-grid.time-zone",
                                                   .out = &line,
                                                   .names = (const char *const[]){"zone"},
                                                   .values = (const char *const[]){text},
                                                   .sizes = (const unsigned long long[]){zone},
                                                   .count = 1u});
        }
        if (s_grid.done && (s_grid.tag_length != 0ULL))
        {
            (void)mmgr_line_put(&line, " \xC2\xB7 ");
            (void)mmgr_line_put_n(&line, text,
                                  EMBED_CALL(head_text_read, GridCtx, .from = s_grid.tag, .size = s_grid.tag_length,
                                             .dst = text, .capacity = EMBED_SIZEOF(text)));
        }
    }
    s_grid.sentence_length = mmgr_line_finish(&line);
}

// a text of `size` bytes put, with its end, into the laid-out head's texts at `count` bytes in: the place it is at
EMBED_INLINE unsigned long long head_put(const GridCtx *args)
{
    if (args->size != 0ULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = s_grid.head_text + args->count, .src = args->text, .bytes = args->size});
    }
    s_grid.head_text[args->count + args->size] = '\0';
    return args->count;
}

// the head laid out in a cell of this call for `count` columns, `rows` lines and `size` bytes of texts. Its columns,
// lines and texts point into it until the code stores it: 1, or 0 where the cell cannot meet it
EMBED_INLINE int head_taken(const GridCtx *args)
{
    const unsigned long long columns = (args->count * EMBED_SIZEOF(GridColumn) + 7ULL) & ~7ULL;
    const unsigned long long lines = (unsigned long long)args->rows * EMBED_SIZEOF(GridLine);
    const unsigned long long bytes = columns + lines + args->size + 1ULL;
    unsigned char *const head = g_platform_guard->temporary_buf_alloc(bytes, g_db_pane_owner);
    if (head == EMBED_NULL)
    {
        return 0;
    }
    s_grid.head_positioned = head;
    s_grid.head_bytes = bytes;
    // the head's columns' count is a node's children, far inside an unsigned int
    s_grid.column = (GridColumn *)(void *)head;
    s_grid.columns = (unsigned int)args->count;
    s_grid.line_at = columns;
    s_grid.line = (GridLine *)(void *)(head + columns);
    s_grid.lines = args->rows;
    s_grid.text_at = columns + lines;
    s_grid.head_text = (char *)(head + columns + lines);
    return 1;
}

// the laid-out head written once into a movable cell sized to it, with the cell from before and the cell of the call
// released. The call gives 1, or 0 where the cell cannot meet it, with the head gone
EMBED_INLINE int head_stored(const GridCtx *args)
{
    (void)args;
    const CarcerMovableEntry *const cell = g_platform_guard->movable_buf_alloc(s_grid.head_bytes, g_db_pane_owner);
    if (cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = cell, .offset = 0ULL, .src = s_grid.head_positioned, .bytes = s_grid.head_bytes});
    }
    if (s_grid.head_cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(s_grid.head_cell, g_db_pane_owner);
    }
    s_grid.head_cell = cell;
    g_platform_guard->buf_release(s_grid.head_positioned, g_db_pane_owner);
    s_grid.head_positioned = EMBED_NULL;
    s_grid.head_bytes = 0ULL;
    s_grid.column = EMBED_NULL;
    s_grid.line = EMBED_NULL;
    s_grid.head_text = EMBED_NULL;
    return cell != EMBED_NULL;
}

// the title `text` of `size` bytes retained in the grid's own bytes
EMBED_INLINE void title_retained(const GridCtx *args)
{
    if (args->size != 0ULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = s_grid.title_text, .src = args->text, .bytes = args->size});
    }
    s_grid.title_text[args->size] = '\0';
    s_grid.title_length = args->size;
}

static void cli_db_grid_clear_run(const CliDbGridCfg *args)
{
    if ((args->open != EMBED_NULL) && (args->open != s_grid.open))
    {
        return;
    }
    EMBED_CALL(stretch_released, GridCtx, .rows = 0u);
    if (s_grid.head_cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(s_grid.head_cell, g_db_pane_owner);
    }
    g_platform_guard->buf_release(s_grid.head_positioned, g_db_pane_owner);
    memor.set(&(MemoriaCfg){.dst = &s_grid, .val = 0, .bytes = EMBED_SIZEOF(s_grid)});
    s_grid_result += 1ULL;
    if (args->title == EMBED_NULL)
    {
        return;
    }
    // a run that has not answered yet: its title, and the sentence of its running
    const unsigned long long title_length = cellul.len(&(CatenaFinitaCfg){.src = args->title, .cap = NAME_MAX_LEN});
    if (!EMBED_CALL(head_taken, GridCtx, .count = 0ULL, .rows = 0u, .size = title_length))
    {
        return;
    }
    s_grid.title = EMBED_CALL(head_put, GridCtx, .text = args->title, .size = title_length, .count = 0ULL);
    EMBED_CALL(title_retained, GridCtx, .text = args->title, .size = title_length);
    (void)EMBED_CALL(head_stored, GridCtx, .rows = 0u);
    VerbaLinea line = {s_grid.sentence, EMBED_SIZEOF(s_grid.sentence), 0ULL};
    command_line_message_put(&(MessageCfg){.id = "db-grid.running-on",
                                           .out = &line,
                                           .names = (const char *const[]){"title"},
                                           .values = (const char *const[]){args->title},
                                           .count = 1u});
    s_grid.sentence_length = mmgr_line_finish(&line);
}

// One cli_db_grid_clear as a job: what the caller asks
typedef struct
{
    const CliDbGridCfg *args;
} CliDbGridClearJob;

static void cli_db_grid_clear_job(void *context)
{
    const CliDbGridClearJob *const job = context;
    cli_db_grid_clear_run(job->args);
}

void cli_db_grid_clear(const CliDbGridCfg *args)
{
    CliDbGridClearJob job = {args};
    job_ring_run(&s_grid_jobs, cli_db_grid_clear_job, &job);
}

// the failure `failure` adopted for the connection `title`: its lines, the message with its code, the detail and the
// hint, each a row
EMBED_INLINE int failure_adopted(const CliDbGridCfg *args)
{
    char written[3u * CLI_DB_FIELD + 128u];
    VerbaLinea out = {written, EMBED_SIZEOF(written), 0ULL};
    EMBED_CALL(cli_db_wire_out.db_failure_write, CliDbWireOutCfg, .failure_read = args->failure, .out = &out);
    const unsigned long long length = mmgr_line_finish(&out);
    // Explicit cast narrows the newline count to the rows' width, which a grid's text stays below
    const unsigned int lines = 1u + (unsigned int)EMBED_CALL(text_size_byte.count, TextSizeByteCfg, .text = written,
                                                             .size = length, .byte = '\n');
    const unsigned long long title_length = cellul.len(&(CatenaFinitaCfg){.src = args->title, .cap = NAME_MAX_LEN});
    if (!EMBED_CALL(head_taken, GridCtx, .count = 0ULL, .rows = lines, .size = title_length + 1ULL + length))
    {
        return 0;
    }
    s_grid.title = EMBED_CALL(head_put, GridCtx, .text = args->title, .size = title_length, .count = 0ULL);
    EMBED_CALL(title_retained, GridCtx, .text = args->title, .size = title_length);
    const unsigned long long text_at =
        EMBED_CALL(head_put, GridCtx, .text = written, .size = length, .count = title_length + 1ULL);
    unsigned int line = 0u;
    unsigned long long start = 0ULL;
    for (unsigned long long at = 0ULL; at <= length; at += 1ULL)
    {
        if ((at == length) || (written[at] == '\n'))
        {
            s_grid.line[line] = (GridLine){text_at + start, at - start};
            line += 1u;
            start = at + 1ULL;
        }
    }
    s_grid.failed = 1;
    s_grid.done = 1;
    if (!EMBED_CALL(head_stored, GridCtx, .rows = 0u))
    {
        return 0;
    }
    EMBED_CALL(sentence_positioned, GridCtx, .rows = 0u);
    return 1;
}

// each column's width, laid out as the longest of its label and its first rows' cells, cut to the max, with the gap
// after. Also its start, the widths before it, into the head as the code lays it out
EMBED_INLINE void widths_positioned(const GridCtx *args)
{
    (void)args;
    const unsigned long long width_rows =
        (s_grid.stored < CLI_DB_GRID_WIDTH_ROWS) ? s_grid.stored : CLI_DB_GRID_WIDTH_ROWS;
    unsigned long long start = 0ULL;
    char text[CLI_DB_GRID_CELL_TEXT];
    for (unsigned int column = 0u; column < s_grid.columns; column += 1u)
    {
        GridColumn *const positioned = &s_grid.column[column];
        unsigned long long widest = EMBED_CALL(characters_of, GridCtx, .text = s_grid.head_text + positioned->label,
                                               .size = positioned->label_length);
        for (unsigned long long row = 0ULL; row < width_rows; row += 1ULL)
        {
            const unsigned long long at = (row * s_grid.columns) + column;
            unsigned long long cell_start = 0ULL;
            unsigned long long cell_length = 0ULL;
            unsigned char null = 0u;
            EMBED_CALL(cell_numbers_read, GridCtx, .count = at, .start_out = &cell_start,
                       .length_pointer = &cell_length, .null_out = &null);
            // the code cuts the width to the max characters, which the cell's first bytes that it copied out hold
            const unsigned long long characters =
                (null != 0u)
                    ? EMBED_SIZEOF(GRID_NULL) - 1ULL
                    : EMBED_CALL(characters_of, GridCtx, .text = text,
                                 .size = EMBED_CALL(cell_text_read, GridCtx, .from = cell_start, .size = cell_length,
                                                    .dst = text, .capacity = EMBED_SIZEOF(text)));
            widest = (characters > widest) ? characters : widest;
        }
        // the code cuts the width to the max, far inside an unsigned int
        positioned->width =
            (unsigned int)((widest < CLI_DB_GRID_WIDTH_MAX) ? widest : CLI_DB_GRID_WIDTH_MAX) + CLI_DB_GRID_WIDTH_GAP;
        positioned->start = start;
        start += positioned->width;
    }
}

static int cli_db_grid_adopt_run(const CliDbGridCfg *args)
{
    EMBED_CALL(cli_db_grid.clear, CliDbGridCfg, .title = EMBED_NULL);
    if (args->answer == EMBED_NULL)
    {
        return (args->failure != EMBED_NULL) && EMBED_CALL(failure_adopted, CliDbGridCfg, .failure = args->failure,
                                                           .title = (args->title != EMBED_NULL) ? args->title : "");
    }
    Json json;
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &json, .node_json_node_pointer = EMBED_NULL,
               .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const unsigned int root = EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg,
                                         .json = &json, .text = args->answer, .size = args->size, .nodes_more = 0u,
                                         .text_more = 0ULL, .err_msg = &err_msg, .owner = g_db_pane_owner);
    if (root == JSON_NONE)
    {
        return 0;
    }
    const unsigned int columns = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                            .object = root, .name = "columns");
    const unsigned int rows =
        EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json, .object = root, .name = "rows");
    const unsigned int done =
        EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json, .object = root, .name = "done");
    const unsigned int notices = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                            .object = root, .name = "notices");
    const unsigned int zone =
        EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json, .object = root, .name = "zone");
    const unsigned int ms =
        EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json, .object = root, .name = "ms");
    const int has_columns = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &json,
                                       .node = columns, .type = CFG_JSON_ARRAY);
    const unsigned int column_count = has_columns ? json.node[columns].count : 0u;
    const unsigned int notice_count = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &json,
                                                 .node = notices, .type = CFG_JSON_ARRAY)
                                          ? json.node[notices].count
                                          : 0u;
    const unsigned long long tag_length = EMBED_CALL(string_length, GridCtx, .json = &json, .node = done);
    const unsigned long long zone_length = EMBED_CALL(string_length, GridCtx, .json = &json, .node = zone);
    // with no columns the rows are the notices, or what the statement did where it gave none
    const unsigned int lines = has_columns ? 0u : ((notice_count != 0u) ? notice_count : 1u);
    const unsigned long long title_length = cellul.len(&(CatenaFinitaCfg){.src = args->title, .cap = NAME_MAX_LEN});
    unsigned long long texts = title_length + 1ULL + tag_length + 1ULL + zone_length + 1ULL;
    for (unsigned int at = 0u; at < column_count; at += 1u)
    {
        const unsigned int column = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                               .json_read = &json, .array = columns, .index = at);
        texts += EMBED_CALL(string_length, GridCtx, .json = &json,
                            .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                               .object = column, .name = "name")) +
                 EMBED_CALL(string_length, GridCtx, .json = &json,
                            .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                               .object = column, .name = "type")) +
                 2ULL;
    }
    for (unsigned int at = 0u; at < notice_count; at += 1u)
    {
        texts += EMBED_CALL(string_length, GridCtx, .json = &json,
                            .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                               .json_read = &json, .array = notices, .index = at)) +
                 1ULL;
    }
    int adopted = EMBED_CALL(head_taken, GridCtx, .count = column_count, .rows = lines, .size = texts);
    unsigned long long used = 0ULL;
    if (adopted)
    {
        s_grid.title = EMBED_CALL(head_put, GridCtx, .text = args->title, .size = title_length, .count = used);
        EMBED_CALL(title_retained, GridCtx, .text = args->title, .size = title_length);
        used += title_length + 1ULL;
        unsigned long long length = 0ULL;
        const char *const tag = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &json,
                                           .node = done, .length_pointer = &length);
        s_grid.tag = EMBED_CALL(head_put, GridCtx, .text = tag, .size = tag_length, .count = used);
        s_grid.tag_length = tag_length;
        used += tag_length + 1ULL;
        const char *const zone_text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg,
                                                 .json_read = &json, .node = zone, .length_pointer = &length);
        s_grid.zone = EMBED_CALL(head_put, GridCtx, .text = zone_text, .size = zone_length, .count = used);
        s_grid.zone_length = zone_length;
        used += zone_length + 1ULL;
        for (unsigned int at = 0u; at < column_count; at += 1u)
        {
            const unsigned int column = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                                   .json_read = &json, .array = columns, .index = at);
            GridColumn *const positioned = &s_grid.column[at];
            *positioned = (GridColumn){0};
            const char *const label =
                EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &json,
                           .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                              .object = column, .name = "name"),
                           .length_pointer = &length);
            positioned->label_length = (label != EMBED_NULL) ? length : 0ULL;
            positioned->label =
                EMBED_CALL(head_put, GridCtx, .text = label, .size = positioned->label_length, .count = used);
            used += positioned->label_length + 1ULL;
            const char *const type =
                EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &json,
                           .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                              .object = column, .name = "type"),
                           .length_pointer = &length);
            positioned->type_length = (type != EMBED_NULL) ? length : 0ULL;
            positioned->type =
                EMBED_CALL(head_put, GridCtx, .text = type, .size = positioned->type_length, .count = used);
            used += positioned->type_length + 1ULL;
            positioned->numeric =
                EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &json,
                           .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                              .object = column, .name = "numeric"),
                           .type = CFG_JSON_TRUE);
        }
        for (unsigned int at = 0u; at < notice_count; at += 1u)
        {
            const char *const notice =
                EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &json,
                           .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                              .json_read = &json, .array = notices, .index = at),
                           .length_pointer = &length);
            const unsigned long long notice_length = (notice != EMBED_NULL) ? length : 0ULL;
            s_grid.line[at] = (GridLine){
                EMBED_CALL(head_put, GridCtx, .text = notice, .size = notice_length, .count = used), notice_length};
            used += notice_length + 1ULL;
        }
        if (!has_columns && (notice_count == 0u))
        {
            s_grid.line[0] = (GridLine){s_grid.tag, s_grid.tag_length};
        }
        // the first page of rows, as many as the answer carries
        const unsigned int page = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &json,
                                             .node = rows, .type = CFG_JSON_ARRAY)
                                      ? json.node[rows].count
                                      : 0u;
        adopted = !has_columns ||
                  EMBED_CALL(stretch_positioned, GridCtx, .json = &json, .node = rows, .rows = page, .from = 0ULL);
        s_grid.read = has_columns ? page : 0ULL;
        s_grid.done = (tag_length != 0ULL) || !has_columns;
        unsigned long long ms_length = 0ULL;
        const char *const ms_text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg,
                                               .json_read = &json, .node = ms, .length_pointer = &ms_length);
        for (unsigned long long at = 0ULL; (ms_text == EMBED_NULL) && (ms != JSON_NONE) && (at < json.node[ms].length);
             at += 1ULL)
        {
            // a digit's value, 0 to 9
            s_grid.ms = (s_grid.ms * 10ULL) + (unsigned long long)(json.text[json.node[ms].text + at] - '0');
        }
    }
    g_platform_guard->buf_release(json.node, g_db_pane_owner);
    if (adopted)
    {
        EMBED_CALL(widths_positioned, GridCtx, .rows = 0u);
        adopted = EMBED_CALL(head_stored, GridCtx, .rows = 0u);
    }
    if (!adopted)
    {
        EMBED_CALL(cli_db_grid.clear, CliDbGridCfg, .title = EMBED_NULL);
        return 0;
    }
    s_grid.open = args->open;
    s_grid_result += 1ULL;
    s_grid.view_first = 0ULL;
    s_grid.view_last = 0ULL;
    s_grid.read_ms = s_grid.ms;
    EMBED_CALL(sentence_positioned, GridCtx, .rows = 0u);
    return 1;
}

// One cli_db_grid_adopt as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliDbGridCfg *args;
    int out;
} CliDbGridAdoptJob;

static void cli_db_grid_adopt_job(void *context)
{
    CliDbGridAdoptJob *const job = context;
    job->out = cli_db_grid_adopt_run(job->args);
}

int cli_db_grid_adopt(const CliDbGridCfg *args)
{
    CliDbGridAdoptJob job = {args, 0};
    job_ring_run(&s_grid_jobs, cli_db_grid_adopt_job, &job);
    return job.out;
}

static const char *cli_db_grid_title_run(const CliDbGridCfg *args)
{
    *args->length_out = s_grid.title_length;
    return s_grid.title_text;
}

// One cli_db_grid_title as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliDbGridCfg *args;
    const char *out;
} CliDbGridTitleJob;

static void cli_db_grid_title_job(void *context)
{
    CliDbGridTitleJob *const job = context;
    job->out = cli_db_grid_title_run(job->args);
}

const char *cli_db_grid_title(const CliDbGridCfg *args)
{
    CliDbGridTitleJob job = {args, EMBED_NULL};
    job_ring_run(&s_grid_jobs, cli_db_grid_title_job, &job);
    return job.out;
}

static const char *cli_db_grid_head_text_run(const CliDbGridCfg *args)
{
    *args->length_out = s_grid.sentence_length;
    return s_grid.sentence;
}

// One cli_db_grid_head_text as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliDbGridCfg *args;
    const char *out;
} CliDbGridHeadTextJob;

static void cli_db_grid_head_text_job(void *context)
{
    CliDbGridHeadTextJob *const job = context;
    job->out = cli_db_grid_head_text_run(job->args);
}

const char *cli_db_grid_head_text(const CliDbGridCfg *args)
{
    CliDbGridHeadTextJob job = {args, EMBED_NULL};
    job_ring_run(&s_grid_jobs, cli_db_grid_head_text_job, &job);
    return job.out;
}

static unsigned int cli_db_grid_columns_run(const CliDbGridCfg *args)
{
    (void)args;
    return s_grid.columns;
}

// One cli_db_grid_columns as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliDbGridCfg *args;
    unsigned int out;
} CliDbGridColumnsJob;

static void cli_db_grid_columns_job(void *context)
{
    CliDbGridColumnsJob *const job = context;
    job->out = cli_db_grid_columns_run(job->args);
}

unsigned int cli_db_grid_columns(const CliDbGridCfg *args)
{
    CliDbGridColumnsJob job = {args, 0};
    job_ring_run(&s_grid_jobs, cli_db_grid_columns_job, &job);
    return job.out;
}

static int cli_db_grid_column_run(const CliDbGridCfg *args)
{
    if ((args->column_at >= s_grid.columns) || (s_grid.head_cell == EMBED_NULL))
    {
        return 0;
    }
    GridColumn positioned;
    GridColumn panned;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_grid.head_cell,
                                                                 .offset = GRID_COLUMN_AT(args->column_at),
                                                                 .dst = &positioned,
                                                                 .bytes = EMBED_SIZEOF(GridColumn)});
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_grid.head_cell,
                                                                 .offset = GRID_COLUMN_AT(s_grid.offset),
                                                                 .dst = &panned,
                                                                 .bytes = EMBED_SIZEOF(GridColumn)});
    CliDbGridColumn *const column = args->column;
    *column = (CliDbGridColumn){0};
    column->label_length =
        EMBED_CALL(head_text_read, GridCtx, .from = positioned.label, .size = positioned.label_length,
                   .dst = column->label_copied, .capacity = EMBED_SIZEOF(column->label_copied));
    column->label = column->label_copied;
    column->type_length = EMBED_CALL(head_text_read, GridCtx, .from = positioned.type, .size = positioned.type_length,
                                     .dst = column->type_copied, .capacity = EMBED_SIZEOF(column->type_copied));
    column->type = column->type_copied;
    column->numeric = positioned.numeric;
    column->width = positioned.width;
    // the starts are sums of widths of at max forty characters, far inside a signed count
    column->start = (long long)positioned.start - (long long)panned.start;
    return 1;
}

// One cli_db_grid_column as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliDbGridCfg *args;
    int out;
} CliDbGridColumnJob;

static void cli_db_grid_column_job(void *context)
{
    CliDbGridColumnJob *const job = context;
    job->out = cli_db_grid_column_run(job->args);
}

int cli_db_grid_column(const CliDbGridCfg *args)
{
    CliDbGridColumnJob job = {args, 0};
    job_ring_run(&s_grid_jobs, cli_db_grid_column_job, &job);
    return job.out;
}

static unsigned long long cli_db_grid_rows_run(const CliDbGridCfg *args)
{
    (void)args;
    if (s_grid.columns == 0u)
    {
        return s_grid.lines;
    }
    return s_grid.read + (s_grid.done ? 0ULL : 1ULL);
}

// One cli_db_grid_rows as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliDbGridCfg *args;
    unsigned long long out;
} CliDbGridRowsJob;

static void cli_db_grid_rows_job(void *context)
{
    CliDbGridRowsJob *const job = context;
    job->out = cli_db_grid_rows_run(job->args);
}

unsigned long long cli_db_grid_rows(const CliDbGridCfg *args)
{
    CliDbGridRowsJob job = {args, 0};
    job_ring_run(&s_grid_jobs, cli_db_grid_rows_job, &job);
    return job.out;
}

// the row `row` set to `type` with `size` bytes of `text`, which are as long as the program
EMBED_INLINE void row_worded(const GridCtx *args)
{
    CliDbGridRow *const row = (CliDbGridRow *)(void *)args->dst;
    *row = (CliDbGridRow){0};
    row->type = (unsigned int)args->count;
    row->text = args->text;
    row->length = args->size;
}

static int cli_db_grid_row_run(const CliDbGridCfg *args)
{
    CliDbGridRow *const row = args->row;
    if (s_grid.columns == 0u)
    {
        if ((args->at >= s_grid.lines) || (s_grid.head_cell == EMBED_NULL))
        {
            return 0;
        }
        GridLine line;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_grid.head_cell, .offset = GRID_LINE_AT(args->at), .dst = &line, .bytes = EMBED_SIZEOF(line)});
        *row = (CliDbGridRow){0};
        row->type = s_grid.failed ? CLI_DB_GRID_ROW_FAILURE : CLI_DB_GRID_ROW_NOTICE;
        row->length = EMBED_CALL(head_text_read, GridCtx, .from = line.text, .size = line.length,
                                 .dst = row->text_copied, .capacity = EMBED_SIZEOF(row->text_copied));
        row->text = row->text_copied;
        return 1;
    }
    if (args->at >= EMBED_CALL(cli_db_grid.rows, CliDbGridCfg, .at = 0ULL))
    {
        return 0;
    }
    if (args->at >= s_grid.read)
    {
        EMBED_CALL(row_worded, GridCtx, .dst = (char *)(void *)row, .count = CLI_DB_GRID_ROW_MORE,
                   .text = command_line_message("db-grid.loading-more"),
                   .size = cellul.len(
                       &(CatenaFinitaCfg){.src = command_line_message("db-grid.loading-more"), .cap = POOL_BYTES}));
        return 1;
    }
    const int stored = (args->at >= s_grid.first) && (args->at < s_grid.first + s_grid.stored);
    if (stored)
    {
        EMBED_CALL(row_worded, GridCtx, .dst = (char *)(void *)row, .count = CLI_DB_GRID_ROW_CELLS, .text = "",
                   .size = 0ULL);
    }
    else
    {
        EMBED_CALL(row_worded, GridCtx, .dst = (char *)(void *)row, .count = CLI_DB_GRID_ROW_WAIT, .text = GRID_WAIT,
                   .size = EMBED_SIZEOF(GRID_WAIT) - 1ULL);
    }
    return 1;
}

// One cli_db_grid_row as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliDbGridCfg *args;
    int out;
} CliDbGridRowJob;

static void cli_db_grid_row_job(void *context)
{
    CliDbGridRowJob *const job = context;
    job->out = cli_db_grid_row_run(job->args);
}

int cli_db_grid_row(const CliDbGridCfg *args)
{
    CliDbGridRowJob job = {args, 0};
    job_ring_run(&s_grid_jobs, cli_db_grid_row_job, &job);
    return job.out;
}

static int cli_db_grid_cell_run(const CliDbGridCfg *args)
{
    if ((args->column_at >= s_grid.columns) || (args->at < s_grid.first) ||
        (args->at >= s_grid.first + s_grid.stored) || (s_grid.stretch_cell == EMBED_NULL) ||
        (s_grid.head_cell == EMBED_NULL))
    {
        return 0;
    }
    const unsigned long long at = ((args->at - s_grid.first) * s_grid.columns) + args->column_at;
    unsigned long long start = 0ULL;
    unsigned long long length = 0ULL;
    unsigned char null = 0u;
    EMBED_CALL(cell_numbers_read, GridCtx, .count = at, .start_out = &start, .length_pointer = &length,
               .null_out = &null);
    GridColumn column;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_grid.head_cell,
                                                                 .offset = GRID_COLUMN_AT(args->column_at),
                                                                 .dst = &column,
                                                                 .bytes = EMBED_SIZEOF(GridColumn)});
    CliDbGridCell *const cell = args->cell;
    *cell = (CliDbGridCell){0};
    cell->null = null != 0u;
    cell->numeric = column.numeric;
    if (cell->null)
    {
        cell->text = GRID_NULL;
        cell->length = EMBED_SIZEOF(GRID_NULL) - 1ULL;
        return 1;
    }
    cell->length = EMBED_CALL(cell_text_read, GridCtx, .from = start, .size = length, .dst = cell->text_copied,
                              .capacity = EMBED_SIZEOF(cell->text_copied));
    cell->text = cell->text_copied;
    return 1;
}

// One cli_db_grid_cell as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliDbGridCfg *args;
    int out;
} CliDbGridCellJob;

static void cli_db_grid_cell_job(void *context)
{
    CliDbGridCellJob *const job = context;
    job->out = cli_db_grid_cell_run(job->args);
}

int cli_db_grid_cell(const CliDbGridCfg *args)
{
    CliDbGridCellJob job = {args, 0};
    job_ring_run(&s_grid_jobs, cli_db_grid_cell_job, &job);
    return job.out;
}

static void cli_db_grid_reach_run(const CliDbGridCfg *args)
{
    const unsigned long long last = (args->last >= args->first) ? args->last : args->first;
    s_grid.refused = s_grid.refused && (args->first == s_grid.view_first) && (last == s_grid.view_last);
    s_grid.view_first = args->first;
    s_grid.view_last = last;
}

// One cli_db_grid_reach as a job: what the caller asks
typedef struct
{
    const CliDbGridCfg *args;
} CliDbGridReachJob;

static void cli_db_grid_reach_job(void *context)
{
    const CliDbGridReachJob *const job = context;
    cli_db_grid_reach_run(job->args);
}

void cli_db_grid_reach(const CliDbGridCfg *args)
{
    CliDbGridReachJob job = {args};
    job_ring_run(&s_grid_jobs, cli_db_grid_reach_job, &job);
}

// whether the stretch stored covers the rows in view the run has or can give
EMBED_INLINE int view_covered(const GridCtx *args)
{
    (void)args;
    const unsigned long long top = s_grid.done ? s_grid.read : s_grid.read + CLI_DB_GRID_PAGE;
    const unsigned long long seen_last = (s_grid.view_last < top) ? s_grid.view_last + 1ULL : top;
    return (s_grid.view_first >= top) ||
           ((s_grid.view_first >= s_grid.first) && (seen_last <= s_grid.first + s_grid.stored));
}

static unsigned long long cli_db_grid_deadline_ms_run(const CliDbGridStepCfg *args)
{
    const int wanting = !s_page.located && (s_grid.open != EMBED_NULL) && (s_grid.columns != 0u) && !s_grid.refused &&
                        !EMBED_CALL(view_covered, GridCtx, .rows = 0u);
    return wanting ? args->now_ms : 0ULL;
}

// One cli_db_grid_deadline_ms as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliDbGridStepCfg *args;
    unsigned long long out;
} CliDbGridDeadlineMsJob;

static void cli_db_grid_deadline_ms_job(void *context)
{
    CliDbGridDeadlineMsJob *const job = context;
    job->out = cli_db_grid_deadline_ms_run(job->args);
}

unsigned long long cli_db_grid_deadline_ms(const CliDbGridStepCfg *args)
{
    CliDbGridDeadlineMsJob job = {args, 0};
    job_ring_run(&s_grid_jobs, cli_db_grid_deadline_ms_job, &job);
    return job.out;
}

static unsigned long long cli_db_grid_stored_run(const CliDbGridCfg *args)
{
    *args->first_out = s_grid.first;
    return s_grid.stored;
}

// One cli_db_grid_stored as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliDbGridCfg *args;
    unsigned long long out;
} CliDbGridStoredJob;

static void cli_db_grid_stored_job(void *context)
{
    CliDbGridStoredJob *const job = context;
    job->out = cli_db_grid_stored_run(job->args);
}

unsigned long long cli_db_grid_stored(const CliDbGridCfg *args)
{
    CliDbGridStoredJob job = {args, 0};
    job_ring_run(&s_grid_jobs, cli_db_grid_stored_job, &job);
    return job.out;
}

static CliDbOpen *cli_db_grid_open_run(const CliDbGridCfg *args)
{
    (void)args;
    return s_grid.open;
}

// One cli_db_grid_open as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliDbGridCfg *args;
    CliDbOpen *out;
} CliDbGridOpenJob;

static void cli_db_grid_open_job(void *context)
{
    CliDbGridOpenJob *const job = context;
    job->out = cli_db_grid_open_run(job->args);
}

CliDbOpen *cli_db_grid_open(const CliDbGridCfg *args)
{
    CliDbGridOpenJob job = {args, EMBED_NULL};
    job_ring_run(&s_grid_jobs, cli_db_grid_open_job, &job);
    return job.out;
}

// The page read, a job of the jobs' ring of threads.c. It reads the rows from the connection into a cell of its own,
// and puts the answer in a movable cell of its size. Then it wakes the view's thread. It holds a pass of the pool, and
// a close of the pool stops the read first (page_closed)
static void page_read_run(void *context)
{
    GridPage *const page = context;
    PlatformPoolPass pass;
    if (!platform_pool_pass_entered(&pass))
    {
        return;
    }
    char *const answer = g_platform_guard->temporary_buf_alloc(GRID_ANSWER, g_db_pane_owner);
    VerbaLinea out = {answer, (answer != EMBED_NULL) ? GRID_ANSWER : 0ULL, 0ULL};
    CliDbFailure failure;
    const unsigned long long started = clock_milliseconds();
    const int read = (answer != EMBED_NULL) &&
                     EMBED_CALL(cli_db_out_failure_open.rows, CliDbOutFailureOpenCfg, .open = page->open,
                                .from = page->from, .count_u64 = page->count, .out = &out, .failure = &failure) &&
                     mmgr_line_ok(&out);
    page->took_ms = clock_milliseconds() - started;
    page->answer = read ? g_platform_guard->movable_buf_alloc(out.at + 1ULL, g_db_pane_owner) : EMBED_NULL;
    if (page->answer != EMBED_NULL)
    {
        page->size = out.at;
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = page->answer, .offset = 0ULL, .src = answer, .bytes = (embed_word)out.at});
    }
    g_platform_guard->buf_release(answer, g_db_pane_owner);
    void (*const woken)(void) = s_page_woken;
    EMBED_ATOMIC_STORE(&page->ended, 1u);
    if (woken != EMBED_NULL)
    {
        woken();
    }
    platform_pool_pass_left(&pass);
}

// the hook that the close of the pool runs before it drains the passes: the read of a page stopped at the server
static void page_closed(void)
{
    if (s_page.located)
    {
        char why[NAME_MAX_LEN];
        VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
        (void)EMBED_CALL(cli_db_err_msg.stop, CliDbErrMsgCfg, .err_msg = &err_msg, .open = s_page.open);
    }
}

// the page of `count` rows from `from` given to a thread, or read here where the jobs' ring cannot start one
static void page_begun(unsigned long long from, unsigned long long count)
{
    static int s_close_hooked;
    if (!s_close_hooked)
    {
        s_close_hooked = platform_at_close(page_closed);
    }
    memor.set(&(MemoriaCfg){.dst = &s_page, .val = 0, .bytes = EMBED_SIZEOF(s_page)});
    s_page.open = s_grid.open;
    s_page.result = s_grid_result;
    s_page.from = from;
    s_page.count = count;
    s_page.view_first = s_grid.view_first;
    s_page.view_last = s_grid.view_last;
    s_page.located = 1;
    s_page.thread = (Thread){page_read_run, &s_page, PLATFORM_PRIORITY_WORK, {0}, 0u};
    if (!EMBED_CALL(thread_internal.job_start, ThreadCtx, .thread = &s_page.thread))
    {
        page_read_run(&s_page);
    }
}

// the answer `answer` of `size` bytes, the rows from `from`, put in the grid: 1 where the rows or their count changed
static int page_stored(const char *answer, unsigned long long size, unsigned long long from)
{
    int changed = 0;
    Json json;
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &json, .node_json_node_pointer = EMBED_NULL,
               .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const unsigned int root = (size != 0ULL)
                                  ? EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg,
                                               .json = &json, .text = answer, .size = size, .nodes_more = 0u,
                                               .text_more = 0ULL, .err_msg = &err_msg, .owner = g_db_pane_owner)
                                  : JSON_NONE;
    if (root != JSON_NONE)
    {
        const unsigned int rows = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                             .object = root, .name = "rows");
        const unsigned int count = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &json,
                                              .node = rows, .type = CFG_JSON_ARRAY)
                                       ? json.node[rows].count
                                       : 0u;
        changed = EMBED_CALL(stretch_positioned, GridCtx, .json = &json, .node = rows, .rows = count, .from = from);
        const unsigned int read_node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                                  .object = root, .name = "read");
        unsigned long long read_rows = 0ULL;
        for (unsigned long long at = 0ULL; (read_node != JSON_NONE) && (at < json.node[read_node].length); at += 1ULL)
        {
            // a digit's value, 0 to 9
            read_rows = (read_rows * 10ULL) + (unsigned long long)(json.text[json.node[read_node].text + at] - '0');
        }
        const unsigned int done = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                             .object = root, .name = "done");
        const unsigned long long tag_length = EMBED_CALL(string_length, GridCtx, .json = &json, .node = done);
        const int ended = tag_length != 0ULL;
        if ((read_rows != s_grid.read) || (ended != s_grid.done))
        {
            s_grid.read = read_rows;
            s_grid.done = ended;
            EMBED_CALL(sentence_positioned, GridCtx, .rows = 0u);
            changed = 1;
        }
        g_platform_guard->buf_release(json.node, g_db_pane_owner);
    }
    return changed;
}

// The page that ended taken: its rows put in the grid, where the grid still shows the result that it is of. The
// connection closes where the pane let it go. 1 where the rows changed
static int page_ended(void)
{
    // the page ended as its last act but the wake, and its ticket ends at once after
    EMBED_CALL(thread_internal.job_waited, ThreadCtx, .thread = &s_page.thread);
    s_page.located = 0;
    int changed = 0;
    const int shown = s_page.result == s_grid_result;
    char *const answer = (shown && (s_page.answer != EMBED_NULL))
                             ? g_platform_guard->temporary_buf_alloc(s_page.size + 1ULL, g_db_pane_owner)
                             : EMBED_NULL;
    if (answer != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_page.answer, .offset = 0ULL, .dst = answer, .bytes = (embed_word)s_page.size});
        answer[s_page.size] = '\0';
        changed = page_stored(answer, s_page.size, s_page.from);
    }
    g_platform_guard->buf_release(answer, g_db_pane_owner);
    if (s_page.answer != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(s_page.answer, g_db_pane_owner);
        s_page.answer = EMBED_NULL;
    }
    if (shown)
    {
        s_grid.read_ms =
            ((s_grid.read_ms * (100ULL - CLI_DB_GRID_SHARE)) + (s_page.took_ms * CLI_DB_GRID_SHARE)) / 100ULL;
        // A read can leave part of the view without rows, or the pool can refuse it. The code does not try that read
        // again until the view moves
        s_grid.refused = (s_grid.view_first == s_page.view_first) && (s_grid.view_last == s_page.view_last) &&
                         !EMBED_CALL(view_covered, GridCtx, .rows = 0u);
    }
    if (s_page.lets_go)
    {
        EMBED_CALL(cli_db_err_msg.close, CliDbErrMsgCfg, .open = s_page.open);
    }
    // a statement of the pane can wait for the connection
    if (s_page_woken != EMBED_NULL)
    {
        s_page_woken();
    }
    return changed;
}

static int cli_db_grid_read_ahead_run(const CliDbGridStepCfg *args)
{
    const int changed = s_page.located && (EMBED_ATOMIC_LOAD(&s_page.ended) != 0u) && page_ended();
    if ((s_grid.open == EMBED_NULL) || (s_grid.columns == 0u))
    {
        return changed;
    }
    // the motion followed: the rows the view moved a second, smoothed, stationary after a rest
    const unsigned long long since = args->now_ms - s_grid.motion_ms;
    if (s_grid.view_first != s_grid.motion_first)
    {
        // the rows moved and the milliseconds between are far inside a signed count
        const long long moved = (long long)s_grid.view_first - (long long)s_grid.motion_first;
        const long long rate = (since != 0ULL) ? (moved * 1000LL) / (long long)since : moved * 1000LL;
        s_grid.speed =
            ((s_grid.speed * (100LL - (long long)CLI_DB_GRID_SHARE)) + (rate * (long long)CLI_DB_GRID_SHARE)) / 100LL;
        s_grid.motion_first = s_grid.view_first;
        s_grid.motion_ms = args->now_ms;
    }
    else if (since > CLI_DB_GRID_REST_MS)
    {
        s_grid.speed = 0LL;
    }
    // the stretch: the rows in view, the spare behind the motion, and ahead as far as the speed carries over two reads
    const unsigned long long speed =
        (s_grid.speed < 0LL) ? (unsigned long long)(-s_grid.speed) : (unsigned long long)s_grid.speed;
    const unsigned long long carried = (speed * 2ULL * s_grid.read_ms) / 1000ULL;
    const unsigned long long ahead = (carried < CLI_DB_GRID_SPARE)           ? CLI_DB_GRID_SPARE
                                     : (carried > (3ULL * CLI_DB_GRID_PAGE)) ? (3ULL * CLI_DB_GRID_PAGE)
                                                                             : carried;
    const int upward = s_grid.speed < 0LL;
    const unsigned long long before = upward ? ahead : CLI_DB_GRID_SPARE;
    const unsigned long long after = upward ? CLI_DB_GRID_SPARE : ahead;
    const unsigned long long top = s_grid.done ? s_grid.read : s_grid.read + CLI_DB_GRID_PAGE;
    const unsigned long long from = (s_grid.view_first > before) ? s_grid.view_first - before : 0ULL;
    const unsigned long long reach = s_grid.view_last + after + 1ULL;
    const unsigned long long to = (reach < top) ? reach : top;
    // nothing to read where the stretch stored covers the rows in view that the run has or can give, or while a
    // page reads
    if (!s_page.located && !s_grid.refused && !EMBED_CALL(view_covered, GridCtx, .rows = 0u) && (from < to))
    {
        page_begun(from, to - from);
    }
    return changed;
}

// One cli_db_grid_read_ahead as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliDbGridStepCfg *args;
    int out;
} CliDbGridReadAheadJob;

static void cli_db_grid_read_ahead_job(void *context)
{
    CliDbGridReadAheadJob *const job = context;
    job->out = cli_db_grid_read_ahead_run(job->args);
}

int cli_db_grid_read_ahead(const CliDbGridStepCfg *args)
{
    CliDbGridReadAheadJob job = {args, 0};
    job_ring_run(&s_grid_jobs, cli_db_grid_read_ahead_job, &job);
    return job.out;
}

static void cli_db_grid_begin_job(void *context)
{
    const CliDbGridCfg *const args = context;
    s_page_woken = args->woken;
}

void cli_db_grid_begin(const CliDbGridCfg *args)
{
    CliDbGridCfg begun = *args;
    job_ring_run(&s_grid_jobs, cli_db_grid_begin_job, &begun);
}

// One question about the page that reads from `open`: whether it is out, after `lets_go` marks the connection to close
typedef struct
{
    const CliDbOpen *open;
    int lets_go;
    int out;
} CliDbGridPagingJob;

static void cli_db_grid_paging_job(void *context)
{
    CliDbGridPagingJob *const job = context;
    job->out = s_page.located && (job->open != EMBED_NULL) && (s_page.open == job->open);
    s_page.lets_go = s_page.lets_go || (job->out && job->lets_go);
}

int cli_db_grid_paging(const CliDbGridCfg *args)
{
    CliDbGridPagingJob job = {args->open, 0, 0};
    job_ring_run(&s_grid_jobs, cli_db_grid_paging_job, &job);
    return job.out;
}

int cli_db_grid_let_go(const CliDbGridCfg *args)
{
    CliDbGridPagingJob job = {args->open, 1, 0};
    job_ring_run(&s_grid_jobs, cli_db_grid_paging_job, &job);
    return job.out;
}

void cli_db_grid_waited(const CliDbGridCfg *args)
{
    (void)args;
    if (s_page.located)
    {
        EMBED_CALL(thread_internal.job_waited, ThreadCtx, .thread = &s_page.thread);
    }
}

static int cli_db_grid_pan_run(const CliDbGridStepCfg *args)
{
    if (s_grid.columns == 0u)
    {
        return 0;
    }
    // the columns are far fewer than a signed count reaches
    const long long wanted = (long long)s_grid.offset + (long long)args->columns;
    const long long last = (long long)s_grid.columns - 1LL;
    const long long panned = (wanted < 0LL) ? 0LL : ((wanted > last) ? last : wanted);
    // the offset is inside the columns, as clamped above
    const unsigned int offset = (unsigned int)panned;
    const int moved = offset != s_grid.offset;
    s_grid.offset = offset;
    return moved;
}

// One cli_db_grid_pan as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliDbGridStepCfg *args;
    int out;
} CliDbGridPanJob;

static void cli_db_grid_pan_job(void *context)
{
    CliDbGridPanJob *const job = context;
    job->out = cli_db_grid_pan_run(job->args);
}

int cli_db_grid_pan(const CliDbGridStepCfg *args)
{
    CliDbGridPanJob job = {args, 0};
    job_ring_run(&s_grid_jobs, cli_db_grid_pan_job, &job);
    return job.out;
}

static int cli_db_grid_key_run(const CliDbGridStepCfg *args)
{
    // the columns are far fewer than a signed count reaches
    const int all = (int)s_grid.columns;
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Left", .cap = 16ULL}))
    {
        (void)EMBED_CALL(cli_db_grid_step.pan, CliDbGridStepCfg, .columns = -1);
        return 1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Right", .cap = 16ULL}))
    {
        (void)EMBED_CALL(cli_db_grid_step.pan, CliDbGridStepCfg, .columns = 1);
        return 1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Home", .cap = 16ULL}))
    {
        (void)EMBED_CALL(cli_db_grid_step.pan, CliDbGridStepCfg, .columns = -all);
        return 1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "End", .cap = 16ULL}))
    {
        (void)EMBED_CALL(cli_db_grid_step.pan, CliDbGridStepCfg, .columns = all);
        return 1;
    }
    return 0;
}

// One cli_db_grid_key as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliDbGridStepCfg *args;
    int out;
} CliDbGridKeyJob;

static void cli_db_grid_key_job(void *context)
{
    CliDbGridKeyJob *const job = context;
    job->out = cli_db_grid_key_run(job->args);
}

int cli_db_grid_key(const CliDbGridStepCfg *args)
{
    CliDbGridKeyJob job = {args, 0};
    job_ring_run(&s_grid_jobs, cli_db_grid_key_job, &job);
    return job.out;
}
