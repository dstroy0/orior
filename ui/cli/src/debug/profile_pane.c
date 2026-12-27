// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// profile_pane.c: the Profile pane's sink and step, its table of functions, and its commands. The sink puts each report
// in a movable cell of its own. It pushes the cell on a ticket ring, as the Debug pane's sink does. The step pops each
// report in order on the view's thread. A report of counts takes the place of the last one, and the table comes again
// from it
#include "profile_pane.h"
#include "../../../../includes/base/sort/sort.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/command_line/commands.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"

// the bytes of a count with its word, in the status line of a profile
#define PROFILE_PANE_COUNT_TEXT 64u

// the places of the ring of the reports as a shift, also the max reports in flight
#define PROFILE_PANE_EVENTS_SHIFT 8u

// One function of the table: its label, and the looks whose stack holds it. Then the looks that it ran in at the top of
// its stack. Last, the growth of memory that the profiler put to the stacks that hold it
typedef struct
{
    char label[CLI_PROFILE_LABEL];
    unsigned long long time;
    unsigned long long self;
    unsigned long long memory;
} ProfileFunction;

// One report's cell: the run that reported it and its bytes, then the bytes with a 0
typedef struct
{
    unsigned long long run;
    unsigned long long size;
} ProfileEventHead;

// The pane. The last counts in a movable cell, the whole report with its bytes. The table in a movable cell of its
// functions, the most time first, and how many. The zoom chain, each label with the looks and the memory of the stacks
// that hold the chain down to it. The looks of the run, its seconds as the profiler wrote them, and the stacks out of
// the table.
//
// Also the file that runs, the status line, whether it reports a failure, and whether a profile runs. Then the last
// line that the program wrote to its errors. Last, the run that reports, and where the wake goes
typedef struct
{
    const CarcerMovableEntry *counts;
    unsigned long long counts_size;
    const CarcerMovableEntry *functions;
    unsigned int function_count;
    char zoom[CLI_PROFILE_ZOOMS][CLI_PROFILE_LABEL];
    unsigned long long zoom_time[CLI_PROFILE_ZOOMS];
    unsigned long long zoom_memory[CLI_PROFILE_ZOOMS];
    unsigned int zooms;
    unsigned long long samples;
    char seconds[32];
    unsigned long long refused;
    char file[PATH_MAX_LEN];
    char status[ERR_MSG_MAX_LEN];
    unsigned long long status_length;
    int failed;
    int running;
    char error_line[ERR_MSG_MAX_LEN];
    embed_atomic_u32 run;
    void (*woken)(void);
} ProfilePaneState;

static ProfilePaneState s_pane;

// The reports of the sink: a ticket ring of embedded_types over its places, behind its turnstiles. A reader of the
// profile pushes each report's cell under the next ticket, and the step pops them in order. The wake moves at each
// pop. The step alone reads and writes the next ticket that it pops
static EmbedTicketRingSlot s_event_slots[1u << PROFILE_PANE_EVENTS_SHIFT];
static EmbedTicketRing s_events = {.mask = (1u << PROFILE_PANE_EVENTS_SHIFT) - 1u, .slots = s_event_slots};
static EmbedTurnstiles s_event_turnstiles;
static embed_atomic_u32 s_event_ticket;
static embed_u32 s_event_taken;
static Wake s_event_wake = WAKE_INIT;

typedef struct
{
    const char *text;
    unsigned long long length;
    int failed;
    const Json *json;
    unsigned int node;
    const char *name;
    ProfileFunction *functions;
    unsigned int capacity;
    unsigned int *count_out;
    unsigned long long count;
    int memory;
    unsigned long long value;
    VerbaLinea *line;
    const char *label;
    CliProfilePaneRow *row;
    unsigned int depth;
    unsigned int type;
    unsigned long long time;
    unsigned long long self;
    unsigned long long memory_bytes;
    int on;
} ProfilePaneCtx;

// the status line set to `length` bytes of `text`, cut to its bytes, a failure's where `failed`
EMBED_INLINE void profile_status_set(const ProfilePaneCtx *args)
{
    const unsigned long long length =
        (args->length < EMBED_SIZEOF(s_pane.status)) ? args->length : (EMBED_SIZEOF(s_pane.status) - 1ULL);
    memor.cpy(&(MemoriaCfg){.dst = s_pane.status, .src = args->text, .bytes = length});
    s_pane.status[length] = '\0';
    s_pane.status_length = length;
    s_pane.failed = args->failed;
}

// the status line set to what `line` holds
EMBED_INLINE void profile_status_line(const ProfilePaneCtx *args)
{
    EMBED_CALL(profile_status_set, ProfilePaneCtx, .text = args->line->out, .length = args->line->at,
               .failed = args->failed);
}

// the name of the file that runs, past its last slash
EMBED_INLINE const char *profile_file_name(void)
{
    const char *const slash =
        cellul.chr_last(&(CatenaFinitaCfg){.src = s_pane.file, .cap = EMBED_SIZEOF(s_pane.file), .byte = '/'});
    return (slash != EMBED_NULL) ? slash + 1 : s_pane.file;
}

// the status line of a run that goes on or that ended: the file, its looks and its seconds
EMBED_INLINE void profile_status_counted(const ProfilePaneCtx *args)
{
    char text[ERR_MSG_MAX_LEN];
    VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
    // the count of samples and the count of stacks dropped, each with its own singular and plural
    char samples[PROFILE_PANE_COUNT_TEXT];
    char dropped[PROFILE_PANE_COUNT_TEXT];
    VerbaLinea samples_line = {samples, EMBED_SIZEOF(samples), 0ULL};
    VerbaLinea dropped_line = {dropped, EMBED_SIZEOF(dropped), 0ULL};
    command_line_message_put(
        &(MessageCfg){.id = (s_pane.samples == 1ULL) ? "profile-pane.sample" : "profile-pane.samples",
                      .out = &samples_line,
                      .number_names = (const char *const[]){"count"},
                      .numbers = (const unsigned long long[]){s_pane.samples},
                      .number_count = 1u});
    command_line_message_put(
        &(MessageCfg){.id = (s_pane.refused == 1ULL) ? "profile-pane.stack-dropped" : "profile-pane.stacks-dropped",
                      .out = &dropped_line,
                      .number_names = (const char *const[]){"count"},
                      .numbers = (const unsigned long long[]){s_pane.refused},
                      .number_count = 1u});
    (void)mmgr_line_finish(&samples_line);
    (void)mmgr_line_finish(&dropped_line);
    const char *const running = (s_pane.refused != 0ULL) ? "profile-pane.profiling-dropped" : "profile-pane.profiling";
    const char *const ended = (s_pane.refused != 0ULL) ? "profile-pane.profiled-dropped" : "profile-pane.profiled";
    command_line_message_put(
        &(MessageCfg){.id = s_pane.running ? running : ended,
                      .out = &line,
                      .names = (const char *const[]){"file", "samples", "seconds", "dropped"},
                      .values = (const char *const[]){profile_file_name(), samples,
                                                      (s_pane.seconds[0] != '\0') ? s_pane.seconds : "0", dropped},
                      .count = 4u});
    (void)args;
    EMBED_CALL(profile_status_line, ProfilePaneCtx, .line = &line, .failed = 0);
}

// the number member `name` of `node` as a whole number, 0 where it has none
EMBED_INLINE unsigned long long profile_whole(const ProfilePaneCtx *args)
{
    const unsigned int member = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                           .object = args->node, .name = args->name);
    if (!EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json, .node = member,
                    .type = CFG_JSON_NUMBER))
    {
        return 0ULL;
    }
    return cellul.to_ulong(&(TransfiguroCfg){.src = args->json->text + args->json->node[member].text});
}

// the seconds member of the counts `node` kept as its whole part and its first tenth
EMBED_INLINE void profile_seconds_read(const ProfilePaneCtx *args)
{
    s_pane.seconds[0] = '\0';
    const unsigned int member = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                           .object = args->node, .name = "seconds");
    if (!EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json, .node = member,
                    .type = CFG_JSON_NUMBER))
    {
        return;
    }
    const char *const text = args->json->text + args->json->node[member].text;
    const unsigned long long length = args->json->node[member].length;
    const char *const point = cellul.chr(&(CatenaFinitaCfg){.src = text, .cap = length, .byte = '.'});
    // the number's whole part with one digit after its point, where it has one
    const unsigned long long kept =
        (point != EMBED_NULL)
            ? (unsigned long long)(point - text) + ((length > (unsigned long long)(point - text) + 1ULL) ? 2ULL : 0ULL)
            : length;
    const unsigned long long bytes =
        (kept < EMBED_SIZEOF(s_pane.seconds)) ? kept : (EMBED_SIZEOF(s_pane.seconds) - 1ULL);
    memor.cpy(&(MemoriaCfg){.dst = s_pane.seconds, .src = text, .bytes = bytes});
    s_pane.seconds[bytes] = '\0';
}

// whether the label `label` is a record of `functions` from `depth` on to `capacity`, at the place it goes into
// `count_out`
EMBED_INLINE int profile_label_held(const ProfilePaneCtx *args)
{
    for (unsigned int at = args->depth; at < args->capacity; at += 1u)
    {
        if (memor.cmp(
                &(MemoriaCfg){.src = args->functions[at].label, .other = args->label, .bytes = CLI_PROFILE_LABEL}) == 0)
        {
            *args->count_out = at;
            return 1;
        }
    }
    return 0;
}

// The stack `text`, `length` bytes, walked for the zoom chain, with `value` its looks, or its bytes where `memory`.
// Where `on` is 0, the call counts into `count_out` the frames below the chain. Else it puts each function below the
// chain once into `functions` from `*count_out` on, to `capacity`, and adds to the chain's totals. A stack with a label
// past its bound counts as refused
EMBED_INLINE void profile_stack_walk(const ProfilePaneCtx *args)
{
    const char *at = args->text;
    const char *const end = args->text + args->length;
    unsigned int matched = 0u;
    const unsigned int first = args->on ? *args->count_out : 0u;
    unsigned int frames = 0u;
    while (at < end)
    {
        const char *const newline =
            cellul.chr(&(CatenaFinitaCfg){.src = at, .cap = (unsigned long long)(end - at), .byte = '\n'});
        const char *const line_end = (newline != EMBED_NULL) ? newline : end;
        // the line lies inside the stack's bytes
        const unsigned long long bytes = (unsigned long long)(line_end - at);
        if (bytes >= CLI_PROFILE_LABEL)
        {
            s_pane.refused += args->on ? 0ULL : 1ULL;
            return;
        }
        char label[CLI_PROFILE_LABEL] = {0};
        memor.cpy(&(MemoriaCfg){.dst = label, .src = at, .bytes = bytes});
        if (matched < s_pane.zooms)
        {
            if (memor.cmp(&(MemoriaCfg){.src = label, .other = s_pane.zoom[matched], .bytes = CLI_PROFILE_LABEL}) == 0)
            {
                if (args->on)
                {
                    s_pane.zoom_time[matched] += args->memory ? 0ULL : args->value;
                    s_pane.zoom_memory[matched] += args->memory ? args->value : 0ULL;
                }
                matched += 1u;
            }
        }
        else if (!args->on)
        {
            frames += 1u;
        }
        else
        {
            const int last = (newline == EMBED_NULL) || (newline + 1 >= end);
            unsigned int place = 0u;
            // a function that the stack holds above this frame counts once for the stack, and its own time here
            const int held =
                EMBED_CALL(profile_label_held, ProfilePaneCtx, .functions = args->functions, .depth = first,
                           .capacity = *args->count_out, .label = label, .count_out = &place);
            if (!held)
            {
                place = *args->count_out;
                if (place >= args->capacity)
                {
                    return;
                }
                memor.cpy(&(MemoriaCfg){.dst = args->functions[place].label, .src = label, .bytes = CLI_PROFILE_LABEL});
                args->functions[place].time = args->memory ? 0ULL : args->value;
                args->functions[place].self = 0ULL;
                args->functions[place].memory = args->memory ? args->value : 0ULL;
                *args->count_out = place + 1u;
            }
            args->functions[place].self += (last && !args->memory) ? args->value : 0ULL;
        }
        at = line_end + ((newline != EMBED_NULL) ? 1 : 0);
    }
    if (!args->on && (matched == s_pane.zooms))
    {
        *args->count_out += frames;
    }
}

// Each stack of the member `name` of the counts `node`, the looks or the bytes where `memory`, walked as
// profile_stack_walk walks one
EMBED_INLINE void profile_stacks_walk(const ProfilePaneCtx *args)
{
    const unsigned int object = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                           .object = args->node, .name = args->name);
    if (!EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json, .node = object,
                    .type = CFG_JSON_OBJECT))
    {
        return;
    }
    for (unsigned int child = args->json->node[object].first; child != JSON_NONE; child = args->json->node[child].next)
    {
        const char *const stack = args->json->text + args->json->node[child].key;
        const unsigned long long value =
            EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json, .node = child,
                       .type = CFG_JSON_NUMBER)
                ? cellul.to_ulong(&(TransfiguroCfg){.src = args->json->text + args->json->node[child].text})
                : 0ULL;
        EMBED_CALL(profile_stack_walk, ProfilePaneCtx, .text = stack,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = stack, .cap = POOL_BYTES}), .value = value,
                   .memory = args->memory, .on = args->on, .functions = args->functions, .capacity = args->capacity,
                   .count_out = args->count_out);
    }
}

// two functions in the order of their labels
static int profile_by_label(const void *one, const void *other)
{
    const ProfileFunction *const first = one;
    const ProfileFunction *const second = other;
    // Explicit cast narrows the difference of one byte pair, which is in the range of int
    return (int)memor.cmp(&(MemoriaCfg){.src = first->label, .other = second->label, .bytes = CLI_PROFILE_LABEL});
}

// two functions in the order of the table: the most time first, then the most memory, then by their labels
static int profile_by_time(const void *one, const void *other)
{
    const ProfileFunction *const first = one;
    const ProfileFunction *const second = other;
    if (first->time != second->time)
    {
        return (first->time > second->time) ? -1 : 1;
    }
    if (first->memory != second->memory)
    {
        return (first->memory > second->memory) ? -1 : 1;
    }
    return profile_by_label(one, other);
}

// the table's cell given back, with the table empty
EMBED_INLINE void profile_table_empty(void)
{
    if (s_pane.functions != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(s_pane.functions, g_profile_pane_owner);
    }
    s_pane.functions = EMBED_NULL;
    s_pane.function_count = 0u;
}

// The table made again from the last counts, under the zoom chain. The counts go into a tree of this call. The call
// counts the frames below the chain first. It puts them into one cell of this call at that count, sorts them by their
// labels and joins them. Then it sorts them the most time first, and writes them into the table's cell
static void profile_table_build(void)
{
    profile_table_empty();
    s_pane.refused = 0ULL;
    for (unsigned int at = 0u; at < CLI_PROFILE_ZOOMS; at += 1u)
    {
        s_pane.zoom_time[at] = 0ULL;
        s_pane.zoom_memory[at] = 0ULL;
    }
    if (s_pane.counts == EMBED_NULL)
    {
        return;
    }
    char *const text = g_platform_guard->temporary_buf_alloc(s_pane.counts_size + 1ULL, g_profile_pane_owner);
    if ((text == EMBED_NULL) || !g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                                    .cell = s_pane.counts, .offset = 0ULL, .dst = text, .bytes = s_pane.counts_size}))
    {
        g_platform_guard->buf_release(text, g_profile_pane_owner);
        return;
    }
    text[s_pane.counts_size] = '\0';
    Json json = {0};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const unsigned int root =
        EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = &json, .text = text,
                   .size = s_pane.counts_size, .err_msg = &err_msg, .owner = g_profile_pane_owner);
    const unsigned int counts = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                           .object = root, .name = "counts");
    if (EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &json, .node = counts,
                   .type = CFG_JSON_OBJECT))
    {
        s_pane.samples = EMBED_CALL(profile_whole, ProfilePaneCtx, .json = &json, .node = counts, .name = "samples");
        EMBED_CALL(profile_seconds_read, ProfilePaneCtx, .json = &json, .node = counts);
        unsigned int frames = 0u;
        EMBED_CALL(profile_stacks_walk, ProfilePaneCtx, .json = &json, .node = counts, .name = "time",
                   .count_out = &frames);
        EMBED_CALL(profile_stacks_walk, ProfilePaneCtx, .json = &json, .node = counts, .name = "memory", .memory = 1,
                   .count_out = &frames);
        ProfileFunction *const functions =
            (frames != 0u) ? g_platform_guard->temporary_buf_alloc(
                                 (unsigned long long)frames * EMBED_SIZEOF(ProfileFunction), g_profile_pane_owner)
                           : EMBED_NULL;
        // the chain's totals count where no frame is below it, with no room for a function
        unsigned int filled = 0u;
        const unsigned int capacity = (functions != EMBED_NULL) ? frames : 0u;
        EMBED_CALL(profile_stacks_walk, ProfilePaneCtx, .json = &json, .node = counts, .name = "time", .on = 1,
                   .functions = functions, .capacity = capacity, .count_out = &filled);
        EMBED_CALL(profile_stacks_walk, ProfilePaneCtx, .json = &json, .node = counts, .name = "memory", .memory = 1,
                   .on = 1, .functions = functions, .capacity = capacity, .count_out = &filled);
        if (functions != EMBED_NULL)
        {
            sort_records(&(SortRecordsCfg){
                .base = functions, .count = filled, .size = EMBED_SIZEOF(ProfileFunction), .order = profile_by_label});
            unsigned int joined = 0u;
            for (unsigned int at = 0u; at < filled; at += 1u)
            {
                if ((joined != 0u) && (profile_by_label(&functions[joined - 1u], &functions[at]) == 0))
                {
                    functions[joined - 1u].time += functions[at].time;
                    functions[joined - 1u].self += functions[at].self;
                    functions[joined - 1u].memory += functions[at].memory;
                    continue;
                }
                if (joined != at)
                {
                    functions[joined] = functions[at];
                }
                joined += 1u;
            }
            sort_records(&(SortRecordsCfg){
                .base = functions, .count = joined, .size = EMBED_SIZEOF(ProfileFunction), .order = profile_by_time});
            const unsigned long long bytes = (unsigned long long)joined * EMBED_SIZEOF(ProfileFunction);
            const CarcerMovableEntry *const cell =
                (joined != 0u) ? g_platform_guard->movable_buf_alloc(bytes, g_profile_pane_owner) : EMBED_NULL;
            if ((cell != EMBED_NULL) && g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                                            .cell = cell, .offset = 0ULL, .src = functions, .bytes = bytes}))
            {
                s_pane.functions = cell;
                s_pane.function_count = joined;
            }
            else if (cell != EMBED_NULL)
            {
                (void)g_platform_guard->movable_buf_release(cell, g_profile_pane_owner);
            }
        }
        g_platform_guard->buf_release(functions, g_profile_pane_owner);
    }
    g_platform_guard->buf_release(json.node, g_profile_pane_owner);
    g_platform_guard->buf_release(text, g_profile_pane_owner);
}

// the function `at` of the table into `functions`. 1, or 0 where there is none
EMBED_INLINE int profile_function_at(const ProfilePaneCtx *args)
{
    return (args->count < s_pane.function_count) &&
           g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_pane.functions,
                                                                  .offset = args->count * EMBED_SIZEOF(ProfileFunction),
                                                                  .dst = args->functions,
                                                                  .bytes = EMBED_SIZEOF(ProfileFunction)});
}

// the share `value` of the run's looks written as a percent with a tenth
EMBED_INLINE void profile_percent_put(const ProfilePaneCtx *args)
{
    const unsigned long long samples = (s_pane.samples != 0ULL) ? s_pane.samples : 1ULL;
    const unsigned long long tenths = ((args->value * 1000ULL) + (samples / 2ULL)) / samples;
    mmgr_line_decimal(args->line, tenths / 10ULL, 1u);
    mmgr_line_ch(args->line, '.');
    mmgr_line_decimal(args->line, tenths % 10ULL, 1u);
    mmgr_line_ch(args->line, '%');
}

// `value` bytes written as a size: bytes below a KB, else KB or MB with a tenth
EMBED_INLINE void profile_bytes_put(const ProfilePaneCtx *args)
{
    if (args->value < 1024ULL)
    {
        mmgr_line_decimal(args->line, args->value, 1u);
        mmgr_line_put(args->line, " B");
        return;
    }
    const int mega = args->value >= (1ULL << 20u);
    const unsigned long long unit = mega ? (1ULL << 20u) : 1024ULL;
    const unsigned long long tenths = ((args->value * 10ULL) + (unit / 2ULL)) / unit;
    mmgr_line_decimal(args->line, tenths / 10ULL, 1u);
    mmgr_line_ch(args->line, '.');
    mmgr_line_decimal(args->line, tenths % 10ULL, 1u);
    mmgr_line_put(args->line, mega ? " MB" : " KB");
}

// The row of the label `label` of `type` at `depth`, with its time, its own time and its memory. The name, then
// `file:line`, then the counts, each in the row's own bytes. The file and its line, counted from 0, for an Open
EMBED_INLINE void profile_row_made(const ProfilePaneCtx *args)
{
    CliProfilePaneRow *const row = args->row;
    row->type = args->type;
    row->depth = args->depth;
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->label, .cap = CLI_PROFILE_LABEL});
    const char *const tab = cellul.chr(&(CatenaFinitaCfg){.src = args->label, .cap = length, .byte = '\t'});
    const char *const file = (tab != EMBED_NULL) ? tab + 1 : args->label + length;
    const char *const tab_line = cellul.chr(
        &(CatenaFinitaCfg){.src = file, .cap = (unsigned long long)(args->label + length - file), .byte = '\t'});
    const char *const line = (tab_line != EMBED_NULL) ? tab_line + 1 : args->label + length;
    // the parts lie inside the label, and each is shorter than the row's texts
    row->text_length = (unsigned long long)(((tab != EMBED_NULL) ? tab : args->label + length) - args->label);
    memor.cpy(&(MemoriaCfg){.dst = row->text, .src = args->label, .bytes = row->text_length});
    row->text[row->text_length] = '\0';
    const unsigned long long file_length =
        (unsigned long long)(((tab_line != EMBED_NULL) ? tab_line : args->label + length) - file);
    memor.cpy(&(MemoriaCfg){.dst = row->path, .src = file, .bytes = file_length});
    row->path[file_length] = '\0';
    // The profiler writes a file of the tree from the tree's top, and any other as it came. A name in angle brackets is
    // code with no file
    row->placed = (file_length != 0ULL) && (row->path[0] != '<') &&
                  (EMBED_CALL(path_internal.top, CommandLinePathCtx, .path = row->path) == 0ULL);
    const unsigned long long number = cellul.to_ulong(&(TransfiguroCfg){.src = line});
    // Explicit cast narrows a line of a source file, far inside an unsigned int
    row->line = (number != 0ULL) ? (unsigned int)(number - 1ULL) : 0u;
    VerbaLinea second = {row->second, EMBED_SIZEOF(row->second), 0ULL};
    mmgr_line_put_n(&second, file, file_length);
    mmgr_line_ch(&second, ':');
    mmgr_line_put(&second, line);
    row->second_length = mmgr_line_finish(&second);
    VerbaLinea third = {row->third, EMBED_SIZEOF(row->third), 0ULL};
    EMBED_CALL(profile_percent_put, ProfilePaneCtx, .line = &third, .value = args->time);
    if (args->type == CLI_PROFILE_ROW_FUNCTION)
    {
        mmgr_line_put(&third, ", own ");
        EMBED_CALL(profile_percent_put, ProfilePaneCtx, .line = &third, .value = args->self);
    }
    if (args->memory_bytes != 0ULL)
    {
        mmgr_line_put(&third, ", ");
        EMBED_CALL(profile_bytes_put, ProfilePaneCtx, .line = &third, .value = args->memory_bytes);
    }
    row->third_length = mmgr_line_finish(&third);
}

// the notice row of `length` bytes of `text`
EMBED_INLINE void profile_notice_made(const ProfilePaneCtx *args)
{
    CliProfilePaneRow *const row = args->row;
    row->type = CLI_PROFILE_ROW_NOTICE;
    row->depth = 0u;
    memor.cpy(&(MemoriaCfg){.dst = row->text, .src = args->text, .bytes = args->length});
    row->text[args->length] = '\0';
    row->text_length = args->length;
    row->second[0] = '\0';
    row->second_length = 0ULL;
    row->third[0] = '\0';
    row->third_length = 0ULL;
    row->path[0] = '\0';
    row->line = 0u;
    row->placed = 0;
}

// A report, `length` bytes of `text`, read. A line of the program's errors stays. The counts stay, and the table comes
// again from them. The end goes on the status line. 1 where the rows or the status line changed
EMBED_INLINE int profile_event_read(const ProfilePaneCtx *args)
{
    Json json = {0};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const unsigned int root =
        EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = &json, .text = args->text,
                   .size = args->length, .err_msg = &err_msg, .owner = g_profile_pane_owner);
    unsigned long long type_length = 0ULL;
    const char *const type = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &json,
                                        .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                           .json_read = &json, .object = root, .name = "type"),
                                        .length_pointer = &type_length);
    int changed = 0;
    if ((type != EMBED_NULL) && cellul.eq(&(CatenaFinitaCfg){.src = type, .other = "output", .cap = 8ULL}))
    {
        const unsigned int error = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                              .object = root, .name = "error");
        unsigned long long length = 0ULL;
        const char *const line =
            EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &json,
                       .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                          .object = root, .name = "text"),
                       .length_pointer = &length);
        if (EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &json, .node = error,
                       .type = CFG_JSON_TRUE) &&
            (line != EMBED_NULL) && (length != 0ULL))
        {
            const unsigned long long kept =
                (length < EMBED_SIZEOF(s_pane.error_line)) ? length : (EMBED_SIZEOF(s_pane.error_line) - 1ULL);
            memor.cpy(&(MemoriaCfg){.dst = s_pane.error_line, .src = line, .bytes = kept});
            s_pane.error_line[kept] = '\0';
        }
    }
    else if ((type != EMBED_NULL) && cellul.eq(&(CatenaFinitaCfg){.src = type, .other = "counts", .cap = 8ULL}))
    {
        const CarcerMovableEntry *const cell = g_platform_guard->movable_buf_alloc(args->length, g_profile_pane_owner);
        if ((cell != EMBED_NULL) && g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                                        .cell = cell, .offset = 0ULL, .src = args->text, .bytes = args->length}))
        {
            if (s_pane.counts != EMBED_NULL)
            {
                (void)g_platform_guard->movable_buf_release(s_pane.counts, g_profile_pane_owner);
            }
            s_pane.counts = cell;
            s_pane.counts_size = args->length;
            profile_table_build();
            EMBED_CALL(profile_status_counted, ProfilePaneCtx, .count = 0ULL);
            changed = 1;
        }
        else if (cell != EMBED_NULL)
        {
            (void)g_platform_guard->movable_buf_release(cell, g_profile_pane_owner);
        }
    }
    else if ((type != EMBED_NULL) && cellul.eq(&(CatenaFinitaCfg){.src = type, .other = "done", .cap = 8ULL}))
    {
        s_pane.running = 0;
        const unsigned long long code =
            EMBED_CALL(profile_whole, ProfilePaneCtx, .json = &json, .node = root, .name = "code");
        if (code == 0ULL)
        {
            EMBED_CALL(profile_status_counted, ProfilePaneCtx, .count = 0ULL);
        }
        else
        {
            char text[ERR_MSG_MAX_LEN];
            VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
            command_line_message_put(&(MessageCfg){.id = "profile-pane.ended-error",
                                                   .out = &line,
                                                   .names = (const char *const[]){"profile_file_name"},
                                                   .values = (const char *const[]){profile_file_name()},
                                                   .count = 1u});
            if (s_pane.error_line[0] != '\0')
            {
                mmgr_line_put(&line, ": ");
                mmgr_line_put(&line, s_pane.error_line);
            }
            EMBED_CALL(profile_status_line, ProfilePaneCtx, .line = &line, .failed = 1);
        }
        changed = 1;
    }
    g_platform_guard->buf_release(json.node, g_profile_pane_owner);
    return changed;
}

// A report of a run, in a movable cell of its own. The reader's thread pushes it on the ring under the next ticket. The
// reader waits while the place of the ticket holds the ticket of one lap before. Then the view's thread wakes. The
// code passes over a report that the cells cannot meet, whole
static void profile_emitted(const EachJsonSizeCfg *args)
{
    // Explicit cast reads the context as the number of the run that the sink reports for
    const ProfileEventHead head = {(unsigned long long)(embed_word)args->context, args->size};
    const unsigned long long bytes = EMBED_SIZEOF(head) + head.size + 1ULL;
    const CarcerMovableEntry *const cell = g_platform_guard->movable_buf_alloc(bytes, g_profile_pane_owner);
    static const char s_end = '\0';
    const int written =
        (cell != EMBED_NULL) &&
        g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .src = &head, .bytes = EMBED_SIZEOF(head)}) &&
        ((head.size == 0ULL) ||
         g_platform_guard->movable_buf_write(
             &(CarcerMovableCfg){.cell = cell, .offset = EMBED_SIZEOF(head), .src = args->json, .bytes = head.size})) &&
        g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = cell, .offset = bytes - 1ULL, .src = &s_end, .bytes = EMBED_SIZEOF(s_end)});
    if (!written)
    {
        (void)g_platform_guard->movable_buf_release(cell, g_profile_pane_owner);
        return;
    }
    const embed_u32 ticket = EMBED_ATOMIC_ADD_32(&s_event_ticket, 1u);
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_event_wake);
        if (ticket_order_room(&s_events, ticket))
        {
            break;
        }
        EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &s_event_wake, .seen = seen);
    }
    const embed_u64 stamp = EMBED_CALL(embed_ticket_stamp, EmbedTicketStampCfg, ticket_order_epoch(), ticket);
    // Explicit cast carries the token of the cell as the place that the passes enter at, and as the job of the place
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)cell;
    embed_u64 found = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_grant, EmbedTicketRingPassGrantCfg, &s_event_turnstiles, address, &s_events,
                     stamp, &found);
    (void)EMBED_CALL(embed_ticket_ring_pass_push, EmbedTicketRingPassPushCfg, &s_event_turnstiles, address, &s_events,
                     stamp, (void *)(embed_word)cell, &found);
    if (s_pane.woken != EMBED_NULL)
    {
        s_pane.woken();
    }
}

// The cell of the next report on the ring, which the step pops, and its place released. The cell, or EMBED_NULL where
// no report waits. The caller gives the cell back
static const CarcerMovableEntry *profile_event_taken(void)
{
    embed_word stamp = 0u;
    if (!ticket_order_pushed(&s_events, s_event_taken, &stamp))
    {
        return EMBED_NULL;
    }
    // Explicit cast carries the address of a local of this thread as the place that the passes enter at
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)&stamp;
    void *popped = EMBED_NULL;
    embed_u64 found = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_pop, EmbedTicketRingPassPopCfg, &s_event_turnstiles, address, &s_events,
                     stamp, &popped, &found);
    (void)EMBED_CALL(embed_ticket_ring_drain_release, EmbedTicketRingDrainReleaseCfg, &s_event_turnstiles, &s_events,
                     stamp, &found);
    s_event_taken += 1u;
    // the reader that waits for the room of its place
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_event_wake);
    // Explicit cast reads the job of the place as the token of the cell that the reader pushed
    return (const CarcerMovableEntry *)popped;
}

void cli_profile_pane_begin(const CliProfilePaneCfg *args)
{
    for (const CarcerMovableEntry *cell = profile_event_taken(); cell != EMBED_NULL; cell = profile_event_taken())
    {
        (void)g_platform_guard->movable_buf_release(cell, g_profile_pane_owner);
    }
    if (s_pane.counts != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(s_pane.counts, g_profile_pane_owner);
    }
    s_pane.counts = EMBED_NULL;
    s_pane.counts_size = 0ULL;
    profile_table_empty();
    s_pane.zooms = 0u;
    s_pane.samples = 0ULL;
    s_pane.seconds[0] = '\0';
    s_pane.refused = 0ULL;
    s_pane.file[0] = '\0';
    s_pane.error_line[0] = '\0';
    s_pane.running = 0;
    s_pane.woken = args->woken;
    EMBED_CALL(profile_status_set, ProfilePaneCtx, .text = command_line_message("profile-pane.opening"),
               .length = cellul.len(
                   &(CatenaFinitaCfg){.src = command_line_message("profile-pane.opening"), .cap = CLI_PROFILE_LABEL}),
               .failed = 0);
}

CliJsonSink cli_profile_pane_sink(const CliProfilePaneCfg *args)
{
    (void)args;
    // Explicit cast carries the number of the run as the sink's context
    return (CliJsonSink){profile_emitted, (void *)(embed_word)EMBED_ATOMIC_LOAD(&s_pane.run)};
}

int cli_profile_pane_step(const CliProfilePaneCfg *args)
{
    (void)args;
    int changed = 0;
    for (const CarcerMovableEntry *cell = profile_event_taken(); cell != EMBED_NULL; cell = profile_event_taken())
    {
        ProfileEventHead head = {0ULL, 0ULL};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .dst = &head, .bytes = EMBED_SIZEOF(head)});
        const unsigned long long bytes = EMBED_SIZEOF(head) + head.size + 1ULL;
        char *const read = (head.run == EMBED_ATOMIC_LOAD(&s_pane.run))
                               ? g_platform_guard->temporary_buf_alloc(bytes, g_profile_pane_owner)
                               : EMBED_NULL;
        if ((read != EMBED_NULL) && g_platform_guard->movable_buf_read(
                                        &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .dst = read, .bytes = bytes}))
        {
            changed = EMBED_CALL(profile_event_read, ProfilePaneCtx, .text = read + EMBED_SIZEOF(head),
                                 .length = head.size) ||
                      changed;
        }
        g_platform_guard->buf_release(read, g_profile_pane_owner);
        (void)g_platform_guard->movable_buf_release(cell, g_profile_pane_owner);
    }
    return changed;
}

unsigned long long cli_profile_pane_deadline_ms(const CliProfilePaneCfg *args)
{
    // a report that waits at the next ticket that the step pops
    embed_word stamp = 0u;
    return ticket_order_pushed(&s_events, s_event_taken, &stamp) ? args->now_ms : 0ULL;
}

unsigned int cli_profile_pane_rows(const CliProfilePaneCfg *args)
{
    (void)args;
    if (s_pane.counts == EMBED_NULL)
    {
        return 1u;
    }
    return s_pane.zooms + ((s_pane.function_count != 0u) ? s_pane.function_count : 1u);
}

int cli_profile_pane_row(const CliProfilePaneCfg *args)
{
    if (s_pane.counts == EMBED_NULL)
    {
        if (args->at != 0u)
        {
            return 0;
        }
        const char *const text =
            s_pane.running ? command_line_message("profile-pane.waits") : command_line_message("profile-pane.opening");
        EMBED_CALL(profile_notice_made, ProfilePaneCtx, .row = args->row, .text = text,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = CLI_PROFILE_LABEL}));
        return 1;
    }
    if (args->at < s_pane.zooms)
    {
        EMBED_CALL(profile_row_made, ProfilePaneCtx, .row = args->row, .label = s_pane.zoom[args->at],
                   .type = CLI_PROFILE_ROW_ZOOM, .depth = args->at, .time = s_pane.zoom_time[args->at],
                   .memory_bytes = s_pane.zoom_memory[args->at]);
        return 1;
    }
    const unsigned int at = args->at - s_pane.zooms;
    if ((s_pane.function_count == 0u) && (at == 0u))
    {
        EMBED_CALL(profile_notice_made, ProfilePaneCtx, .row = args->row,
                   .text = command_line_message("profile-pane.none-below-zoom"),
                   .length = cellul.len(&(CatenaFinitaCfg){.src = command_line_message("profile-pane.none-below-zoom"),
                                                           .cap = CLI_PROFILE_LABEL}));
        args->row->depth = s_pane.zooms;
        return 1;
    }
    ProfileFunction function;
    if (!EMBED_CALL(profile_function_at, ProfilePaneCtx, .count = at, .functions = &function))
    {
        return 0;
    }
    EMBED_CALL(profile_row_made, ProfilePaneCtx, .row = args->row, .label = function.label,
               .type = CLI_PROFILE_ROW_FUNCTION, .depth = s_pane.zooms, .time = function.time, .self = function.self,
               .memory_bytes = function.memory);
    return 1;
}

void cli_profile_pane_status(const CliProfilePaneCfg *args)
{
    *args->status_out = (CliProfilePaneStatus){s_pane.status, s_pane.status_length, s_pane.failed, s_pane.running};
}

int cli_profile_pane_start(const CliProfilePaneCfg *args)
{
    VerbaLinea file = {s_pane.file, EMBED_SIZEOF(s_pane.file), 0ULL};
    mmgr_line_put(&file, args->path);
    if (mmgr_line_finish(&file) == 0ULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("profile-pane.file-s-path-past"));
        return 0;
    }
    // the reports of a run before this one go back unread
    (void)EMBED_ATOMIC_ADD_32(&s_pane.run, 1u);
    if (s_pane.counts != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(s_pane.counts, g_profile_pane_owner);
    }
    s_pane.counts = EMBED_NULL;
    s_pane.counts_size = 0ULL;
    profile_table_empty();
    s_pane.zooms = 0u;
    s_pane.samples = 0ULL;
    s_pane.seconds[0] = '\0';
    s_pane.error_line[0] = '\0';
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const int started = cli_profile_start(&(CliProfileCfg){.root = args->root,
                                                           .file = args->path,
                                                           .remote = args->remote,
                                                           .sink = cli_profile_pane_sink(args),
                                                           .err_msg = &err_msg});
    s_pane.running = started;
    if (!started)
    {
        EMBED_CALL(profile_status_line, ProfilePaneCtx, .line = &err_msg, .failed = 1);
        mmgr_line_put_n(args->err_msg, err_msg.out, err_msg.at);
        return 0;
    }
    char text[ERR_MSG_MAX_LEN];
    VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
    mmgr_line_put(&line, "Profiling ");
    mmgr_line_put(&line, profile_file_name());
    if ((args->remote != EMBED_NULL) && (args->remote[0] != '\0'))
    {
        mmgr_line_put(&line, " on ");
        mmgr_line_put(&line, args->remote);
    }
    EMBED_CALL(profile_status_line, ProfilePaneCtx, .line = &line, .failed = 0);
    return 1;
}

void cli_profile_pane_stop(const CliProfilePaneCfg *args)
{
    (void)args;
    // the reports that the stop brings go back unread
    (void)EMBED_ATOMIC_ADD_32(&s_pane.run, 1u);
    cli_profile_stop();
    const int was = s_pane.running;
    s_pane.running = 0;
    if (was && (s_pane.counts != EMBED_NULL))
    {
        EMBED_CALL(profile_status_counted, ProfilePaneCtx, .count = 0ULL);
        return;
    }
    if (was)
    {
        EMBED_CALL(profile_status_set, ProfilePaneCtx, .text = command_line_message("profile-pane.stopped"),
                   .length = cellul.len(
                       &(CatenaFinitaCfg){.src = command_line_message("profile-pane.stopped"), .cap = ERR_MSG_MAX_LEN}),
                   .failed = 0);
    }
}

int cli_profile_pane_function(const CliProfilePaneCfg *args)
{
    if (args->count == 0u)
    {
        mmgr_line_put(args->err_msg, command_line_message("profile-pane.name-function"));
        return 0;
    }
    const char *const name = args->words[0];
    const char *const place = (args->count > 1u) ? args->words[1] : EMBED_NULL;
    CliProfilePaneRow row;
    unsigned int found = 0u;
    const unsigned int rows = cli_profile_pane_rows(args);
    for (unsigned int at = 0u; at < rows; at += 1u)
    {
        if (!EMBED_CALL(cli_profile_pane.row, CliProfilePaneCfg, .at = at, .row = &row) ||
            (row.type == CLI_PROFILE_ROW_NOTICE) ||
            !cellul.eq(&(CatenaFinitaCfg){.src = row.text, .other = name, .cap = EMBED_SIZEOF(row.text)}) ||
            ((place != EMBED_NULL) &&
             !cellul.eq(&(CatenaFinitaCfg){.src = row.second, .other = place, .cap = EMBED_SIZEOF(row.second)})))
        {
            continue;
        }
        if ((found != 0u) && (place == EMBED_NULL))
        {
            command_line_message_put(&(MessageCfg){.id = "profile-pane.two-functions-named-give",
                                                   .out = args->err_msg,
                                                   .names = (const char *const[]){"name"},
                                                   .values = (const char *const[]){name},
                                                   .count = 1u});
            return 0;
        }
        found += 1u;
        if (args->row != EMBED_NULL)
        {
            *args->row = row;
        }
    }
    if (found == 0u)
    {
        command_line_message_put(&(MessageCfg){.id = "profile-pane.profile-no-function",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){name},
                                               .count = 1u});
        return 0;
    }
    return 1;
}

int cli_profile_pane_zoom(const CliProfilePaneCfg *args)
{
    CliProfilePaneRow row;
    if (!cli_profile_pane_function(
            &(CliProfilePaneCfg){.words = args->words, .count = args->count, .row = &row, .err_msg = args->err_msg}))
    {
        return 0;
    }
    if (row.type == CLI_PROFILE_ROW_ZOOM)
    {
        // a function of the chain: the chain cut back to it
        s_pane.zooms = row.depth + 1u;
        profile_table_build();
        return 1;
    }
    if (s_pane.zooms >= CLI_PROFILE_ZOOMS)
    {
        mmgr_line_put(args->err_msg, command_line_message("profile-pane.zoom-depth"));
        return 0;
    }
    VerbaLinea label = {s_pane.zoom[s_pane.zooms], CLI_PROFILE_LABEL, 0ULL};
    memor.set(&(MemoriaCfg){.dst = s_pane.zoom[s_pane.zooms], .val = 0, .bytes = CLI_PROFILE_LABEL});
    // the label again as the profiler wrote it: the name, the file, and the line as the row's second text writes it
    const char *const colon =
        cellul.chr_last(&(CatenaFinitaCfg){.src = row.second, .cap = row.second_length, .byte = ':'});
    mmgr_line_put(&label, row.text);
    mmgr_line_ch(&label, '\t');
    mmgr_line_put(&label, row.path);
    mmgr_line_ch(&label, '\t');
    mmgr_line_put(&label, (colon != EMBED_NULL) ? colon + 1 : "");
    if (mmgr_line_finish(&label) == 0ULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("profile-pane.function-s-label-past"));
        return 0;
    }
    s_pane.zooms += 1u;
    profile_table_build();
    return 1;
}

int cli_profile_pane_zoom_out(const CliProfilePaneCfg *args)
{
    if (s_pane.zooms == 0u)
    {
        mmgr_line_put(args->err_msg, command_line_message("profile-pane.table-shows-whole-run"));
        return 0;
    }
    s_pane.zooms -= 1u;
    profile_table_build();
    return 1;
}

void cli_profile_pane_whole(const CliProfilePaneCfg *args)
{
    (void)args;
    s_pane.zooms = 0u;
    profile_table_build();
}

int cli_profile_pane_menu(const CliProfilePaneCfg *args)
{
    CliProfilePaneRow row;
    const int function = EMBED_CALL(cli_profile_pane.row, CliProfilePaneCfg, .at = args->at, .row = &row) &&
                         (row.type != CLI_PROFILE_ROW_NOTICE);
    if (!function && (s_pane.zooms == 0u))
    {
        return 0;
    }
    menus_own_begin();
    if (function)
    {
        // a tab parts the function's name from its file and line, two words of the command
        char words[(2u * CLI_PROFILE_LABEL) + 2u];
        VerbaLinea line = {words, EMBED_SIZEOF(words), 0ULL};
        mmgr_line_put(&line, row.text);
        mmgr_line_ch(&line, '\t');
        mmgr_line_put(&line, row.second);
        if (mmgr_line_finish(&line) != 0ULL)
        {
            (void)menus_own_named(&(MenusCfg){.command = "profile-open", .item_args = words});
            (void)menus_own_named(&(MenusCfg){.command = "profile-zoom", .item_args = words});
        }
    }
    if (s_pane.zooms != 0u)
    {
        if (function)
        {
            menus_own_line();
        }
        (void)menus_own_named(&(MenusCfg){.command = "profile-zoom-out", .item_args = ""});
        (void)menus_own_named(&(MenusCfg){.command = "profile-whole", .item_args = ""});
    }
    return 1;
}
