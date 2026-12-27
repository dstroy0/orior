// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// scripts_panels.c: the panels that the script plugins show. A plugin's show of a panel takes the whole place of its
// last show of that panel. The window draws the panels in the Plugins tool, one at a time, as the Comms pane draws its
// rows.
//
// The thread of the call writes the show's rows into a movable cell of their count. A job of the panels' ring then
// puts the cell in the table of the panels. The table is a static array at CLI_SCRIPTS_PANELS. Only a job of the ring
// reads and writes it. A press waits in a ring of CLI_SCRIPTS_PRESSES places, and one worker thread takes the presses
// in the order that they came. The worker asks the plugin's command, as scripts_server.c asks a server's message.
//
// The reader types into a field row in the cell, as db_pane.c types into a form's field. The ask of a press also gives
// the text of each field of its panel, as a JSON object by the fields' names
#include <stddef.h>

#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "scripts_internal.h"

_Static_assert((CLI_SCRIPTS_PRESSES & (CLI_SCRIPTS_PRESSES - 1u)) == 0u, "CLI_SCRIPTS_PRESSES is a power of two");

// the place in a panel's cell of the row `at_`
#define CLI_SCRIPTS_ROW_AT(at_) ((unsigned long long)(at_) * EMBED_SIZEOF(CliScriptsPanelRow))

// the bytes of the line that an ask's answer passes through, which the worker does not keep
#define CLI_SCRIPTS_PRESS_ANSWER 64u

// The most bytes that one field takes in the JSON of the fields. Each byte of its name and its text can go as six
// bytes of an escape. Then two quotes about each, the colon and the comma
#define CLI_SCRIPTS_FIELD_JSON (((CLI_SCRIPTS_PANEL_NAME + CLI_SCRIPTS_PANEL_DETAIL) * 6ULL) + 6ULL)

// the max bytes of a character, which an erase reads back over
#define CLI_SCRIPTS_CHARACTER_MAX 4ULL

// One panel: the plugin's id and the panel's id, its title, its tabs and its actions with their counts. Then the cell
// of its rows, their count, and the field that has the keys, CLI_SCRIPTS_PANEL_ROWS for none
typedef struct
{
    char id[NAME_MAX_LEN];
    char panel[NAME_MAX_LEN];
    char title[CLI_SCRIPTS_PANEL_TITLE];
    CliScriptsPanelPart tabs[CLI_SCRIPTS_PANEL_PARTS];
    unsigned int tab_count;
    CliScriptsPanelPart actions[CLI_SCRIPTS_PANEL_PARTS];
    unsigned int action_count;
    const CarcerMovableEntry *cell;
    unsigned int rows;
    unsigned int focused;
} ScriptsPanel;

// One press that waits: the plugin's id and the panel's id, the command, and its value as JSON
typedef struct
{
    char id[NAME_MAX_LEN];
    char panel[NAME_MAX_LEN];
    char command[CLI_SCRIPTS_PANEL_COMMAND];
    char value[CLI_SCRIPTS_PANEL_VALUE];
} ScriptsPress;

// The panels in the order that they came, their count, the panel on display, and what changed after the last step.
// Then the presses that wait, the first place and how many wait, and 1 once a press claimed the worker. Only a job of
// the ring reads and writes them. The worker waits on the wake while no press waits
static ScriptsPanel s_panels[CLI_SCRIPTS_PANELS];
static unsigned int s_panel_count;
static unsigned int s_displayed = CLI_SCRIPTS_PANEL_NONE;
static unsigned int s_changes;
static ScriptsPress s_presses[CLI_SCRIPTS_PRESSES];
static unsigned int s_press_first;
static unsigned int s_press_count;
static int s_press_started;
static JobRing s_panels_jobs = JOB_RING_INIT(s_panels_jobs);
static Wake s_press_wake = WAKE_INIT;
static Thread s_press_worker;

// One call of the panels as a job: what the caller asks, and the cell that goes in. Then the cell that goes back after
// the job, the press that goes in or comes out, and the result. Last, 1 where a field takes the keys, 1 where a key
// sends the field's command, and the line that the fields' JSON goes into
typedef struct
{
    const CliScriptsPanelsCfg *args;
    const CarcerMovableEntry *cell;
    const CarcerMovableEntry *released;
    ScriptsPress *press;
    unsigned int result;
    int start;
    int keys;
    int send;
    VerbaLinea *fields;
} ScriptsPanelsJob;

// `text` copied into `out` of `capacity` bytes, cut to the room. The call's caller checks the room first
static void panels_copied(char *out, unsigned long long capacity, const char *text)
{
    VerbaLinea line = {out, capacity, 0ULL};
    mmgr_line_put(&line, (text != EMBED_NULL) ? text : "");
    (void)mmgr_line_finish(&line);
}

// the place of the panel `panel` of the plugin `id`, the count of the panels where it does not show
static unsigned int panels_found(const CliScriptsPanelsCfg *args)
{
    for (unsigned int at = 0u; at < s_panel_count; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = s_panels[at].id, .other = args->id, .cap = NAME_MAX_LEN}) &&
            cellul.eq(&(CatenaFinitaCfg){.src = s_panels[at].panel, .other = args->panel, .cap = NAME_MAX_LEN}))
        {
            return at;
        }
    }
    return s_panel_count;
}

// The job of a show: the panel put in the place of its last show, whose cell goes back after the job. A panel that is
// new comes after the last and goes on display. The result is 0 where the panel is new and CLI_SCRIPTS_PANELS panels
// show, and the new cell goes back
static void panels_show_job(void *context)
{
    ScriptsPanelsJob *const job = context;
    const CliScriptsPanelsCfg *const args = job->args;
    unsigned int found = panels_found(args);
    job->result = 1u;
    if (found == s_panel_count)
    {
        if (s_panel_count == CLI_SCRIPTS_PANELS)
        {
            job->released = job->cell;
            job->result = 0u;
            return;
        }
        s_panel_count += 1u;
        s_displayed = found;
        s_changes |= CLI_SCRIPTS_PANELS_CAME;
        s_panels[found].cell = EMBED_NULL;
        s_panels[found].focused = CLI_SCRIPTS_PANEL_ROWS;
    }
    ScriptsPanel *const shown = &s_panels[found];
    job->released = shown->cell;
    panels_copied(shown->id, EMBED_SIZEOF(shown->id), args->id);
    panels_copied(shown->panel, EMBED_SIZEOF(shown->panel), args->panel);
    panels_copied(shown->title, EMBED_SIZEOF(shown->title), args->title);
    shown->tab_count = args->tab_count;
    memor.cpy(&(MemoriaCfg){.dst = shown->tabs,
                            .src = args->tabs,
                            .bytes = (embed_word)args->tab_count * EMBED_SIZEOF(CliScriptsPanelPart)});
    shown->action_count = args->action_count;
    memor.cpy(&(MemoriaCfg){.dst = shown->actions,
                            .src = args->actions,
                            .bytes = (embed_word)args->action_count * EMBED_SIZEOF(CliScriptsPanelPart)});
    shown->cell = job->cell;
    shown->rows = args->row_count;
    // the field keeps the keys where the show still has its row
    shown->focused = (shown->focused < shown->rows) ? shown->focused : CLI_SCRIPTS_PANEL_ROWS;
    s_changes |= CLI_SCRIPTS_PANELS_MOVED;
}

int cli_scripts_panels_show(const CliScriptsPanelsCfg *args)
{
    ScriptsPanelsJob job = {args, EMBED_NULL, EMBED_NULL, EMBED_NULL, 0u, 0, 0, 0, EMBED_NULL};
    if (args->row_count != 0u)
    {
        job.cell = g_platform_guard->movable_buf_alloc(CLI_SCRIPTS_ROW_AT(args->row_count), g_scripts_owner);
        if (job.cell == EMBED_NULL)
        {
            mmgr_line_put(args->err_msg, command_line_message("scripts-calls.no-memory-call"));
            return 0;
        }
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = job.cell, .offset = 0ULL, .src = args->rows, .bytes = CLI_SCRIPTS_ROW_AT(args->row_count)});
    }
    job_ring_run(&s_panels_jobs, panels_show_job, &job);
    if (job.released != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(job.released, g_scripts_owner);
    }
    if (job.result == 0u)
    {
        mmgr_line_put(args->err_msg, command_line_message("scripts-calls.too-many-panels"));
    }
    return (int)job.result;
}

// The job of a hide: the panel taken out, and the table's last panel in its place. Its cell goes back after the job.
// The panel before it goes on display where it was on display
static void panels_hide_job(void *context)
{
    ScriptsPanelsJob *const job = context;
    const unsigned int found = panels_found(job->args);
    if (found == s_panel_count)
    {
        return;
    }
    job->released = s_panels[found].cell;
    const unsigned int last = s_panel_count - 1u;
    s_panels[found] = s_panels[last];
    s_panel_count = last;
    if (s_displayed == found)
    {
        s_displayed = (s_panel_count == 0u) ? CLI_SCRIPTS_PANEL_NONE : ((found > 0u) ? found - 1u : 0u);
    }
    else if (s_displayed == last)
    {
        s_displayed = found;
    }
    s_changes |= CLI_SCRIPTS_PANELS_MOVED;
}

void cli_scripts_panels_hide(const CliScriptsPanelsCfg *args)
{
    ScriptsPanelsJob job = {args, EMBED_NULL, EMBED_NULL, EMBED_NULL, 0u, 0, 0, 0, EMBED_NULL};
    job_ring_run(&s_panels_jobs, panels_hide_job, &job);
    if (job.released != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(job.released, g_scripts_owner);
    }
}

// the job of a step: what changed after the last step, and nothing after
static void panels_step_job(void *context)
{
    ScriptsPanelsJob *const job = context;
    job->result = s_changes;
    s_changes = 0u;
}

unsigned int cli_scripts_panels_step(void)
{
    ScriptsPanelsJob job = {EMBED_NULL, EMBED_NULL, EMBED_NULL, EMBED_NULL, 0u, 0, 0, 0, EMBED_NULL};
    job_ring_run(&s_panels_jobs, panels_step_job, &job);
    return job.result;
}

// the job of a count: how many panels show, or the panel on display where `start`
static void panels_count_job(void *context)
{
    ScriptsPanelsJob *const job = context;
    job->result = job->start ? s_displayed : s_panel_count;
}

unsigned int cli_scripts_panels_count(void)
{
    ScriptsPanelsJob job = {EMBED_NULL, EMBED_NULL, EMBED_NULL, EMBED_NULL, 0u, 0, 0, 0, EMBED_NULL};
    job_ring_run(&s_panels_jobs, panels_count_job, &job);
    return job.result;
}

unsigned int cli_scripts_panels_displayed(void)
{
    ScriptsPanelsJob job = {EMBED_NULL, EMBED_NULL, EMBED_NULL, EMBED_NULL, 0u, 1, 0, 0, EMBED_NULL};
    job_ring_run(&s_panels_jobs, panels_count_job, &job);
    return job.result;
}

// the job of a choice: the panel `at` on display, where it shows
static void panels_choose_job(void *context)
{
    const ScriptsPanelsJob *const job = context;
    if ((job->args->at < s_panel_count) && (job->args->at != s_displayed))
    {
        s_displayed = job->args->at;
        s_changes |= CLI_SCRIPTS_PANELS_MOVED;
    }
}

void cli_scripts_panels_choose(const CliScriptsPanelsCfg *args)
{
    ScriptsPanelsJob job = {args, EMBED_NULL, EMBED_NULL, EMBED_NULL, 0u, 0, 0, 0, EMBED_NULL};
    job_ring_run(&s_panels_jobs, panels_choose_job, &job);
}

// the job of a title: the title of the panel `at` copied out, 1, or 0 past the last
static void panels_title_job(void *context)
{
    ScriptsPanelsJob *const job = context;
    job->result = job->args->at < s_panel_count;
    if (job->result != 0u)
    {
        memor.cpy(&(MemoriaCfg){
            .dst = job->args->title_out, .src = s_panels[job->args->at].title, .bytes = CLI_SCRIPTS_PANEL_TITLE});
    }
}

int cli_scripts_panels_title(const CliScriptsPanelsCfg *args)
{
    ScriptsPanelsJob job = {args, EMBED_NULL, EMBED_NULL, EMBED_NULL, 0u, 0, 0, 0, EMBED_NULL};
    job_ring_run(&s_panels_jobs, panels_title_job, &job);
    return (int)job.result;
}

// the job of the parts: the tabs of the panel on display, or its actions where `on`, copied out, and their count
static void panels_parts_job(void *context)
{
    ScriptsPanelsJob *const job = context;
    job->result = 0u;
    if (s_displayed >= s_panel_count)
    {
        return;
    }
    const ScriptsPanel *const shown = &s_panels[s_displayed];
    job->result = job->args->on ? shown->action_count : shown->tab_count;
    memor.cpy(&(MemoriaCfg){.dst = job->args->parts_out,
                            .src = job->args->on ? shown->actions : shown->tabs,
                            .bytes = (embed_word)job->result * EMBED_SIZEOF(CliScriptsPanelPart)});
}

unsigned int cli_scripts_panels_parts(const CliScriptsPanelsCfg *args)
{
    ScriptsPanelsJob job = {args, EMBED_NULL, EMBED_NULL, EMBED_NULL, 0u, 0, 0, 0, EMBED_NULL};
    job_ring_run(&s_panels_jobs, panels_parts_job, &job);
    return job.result;
}

// The job of the rows: the count of the rows of the panel on display. Where the caller gives a row, the row `at`
// copied out with whether it has the keys, and the result 1, or 0 past the last
static void panels_row_job(void *context)
{
    ScriptsPanelsJob *const job = context;
    const unsigned int rows = (s_displayed < s_panel_count) ? s_panels[s_displayed].rows : 0u;
    if (job->args == EMBED_NULL)
    {
        job->result = rows;
        return;
    }
    job->result = job->args->at < rows;
    if (job->result != 0u)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_panels[s_displayed].cell,
                                                                     .offset = CLI_SCRIPTS_ROW_AT(job->args->at),
                                                                     .dst = job->args->row_out,
                                                                     .bytes = EMBED_SIZEOF(CliScriptsPanelRow)});
        job->args->row_out->focused = job->args->at == s_panels[s_displayed].focused;
    }
}

unsigned int cli_scripts_panels_rows(void)
{
    ScriptsPanelsJob job = {EMBED_NULL, EMBED_NULL, EMBED_NULL, EMBED_NULL, 0u, 0, 0, 0, EMBED_NULL};
    job_ring_run(&s_panels_jobs, panels_row_job, &job);
    return job.result;
}

int cli_scripts_panels_row(const CliScriptsPanelsCfg *args)
{
    ScriptsPanelsJob job = {args, EMBED_NULL, EMBED_NULL, EMBED_NULL, 0u, 0, 0, 0, EMBED_NULL};
    job_ring_run(&s_panels_jobs, panels_row_job, &job);
    return (int)job.result;
}

// The job of a press: the command and the value of the row, the tab or the action `at` of the panel on display. A
// press of CLI_SCRIPTS_PRESS_FOCUSED takes the field that has the keys. They go after the last press that waits. The
// press claims the start of the worker where no press claimed it. A press on a field's row gives the field the keys and
// sends nothing. The result is 1, or 0 where the press sends no command or CLI_SCRIPTS_PRESSES presses wait
static void panels_press_job(void *context)
{
    ScriptsPanelsJob *const job = context;
    const CliScriptsPanelsCfg *const args = job->args;
    job->result = 0u;
    if ((s_displayed >= s_panel_count) || (s_press_count == CLI_SCRIPTS_PRESSES))
    {
        return;
    }
    ScriptsPanel *const shown = &s_panels[s_displayed];
    ScriptsPress *const press = &s_presses[(s_press_first + s_press_count) & (CLI_SCRIPTS_PRESSES - 1u)];
    const int focused = args->source == CLI_SCRIPTS_PRESS_FOCUSED;
    if ((args->source == CLI_SCRIPTS_PRESS_ROW) || focused)
    {
        const unsigned int at = focused ? shown->focused : args->at;
        if (at >= shown->rows)
        {
            return;
        }
        CliScriptsPanelRow row;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = shown->cell, .offset = CLI_SCRIPTS_ROW_AT(at), .dst = &row, .bytes = EMBED_SIZEOF(row)});
        const int field = row.type == CLI_SCRIPTS_ROW_FIELD;
        if (field && !focused)
        {
            shown->focused = at;
            job->keys = 1;
            return;
        }
        if (!field && focused)
        {
            return;
        }
        memor.cpy(&(MemoriaCfg){.dst = press->command, .src = row.command, .bytes = EMBED_SIZEOF(press->command)});
        memor.cpy(&(MemoriaCfg){.dst = press->value, .src = row.value, .bytes = EMBED_SIZEOF(press->value)});
    }
    else
    {
        const int action = args->source == CLI_SCRIPTS_PRESS_ACTION;
        if (args->at >= (action ? shown->action_count : shown->tab_count))
        {
            return;
        }
        const CliScriptsPanelPart *const part = action ? &shown->actions[args->at] : &shown->tabs[args->at];
        memor.cpy(&(MemoriaCfg){.dst = press->command, .src = part->command, .bytes = EMBED_SIZEOF(press->command)});
        memor.cpy(&(MemoriaCfg){.dst = press->value, .src = part->value, .bytes = EMBED_SIZEOF(press->value)});
    }
    if (press->command[0] == '\0')
    {
        return;
    }
    memor.cpy(&(MemoriaCfg){.dst = press->id, .src = shown->id, .bytes = EMBED_SIZEOF(press->id)});
    memor.cpy(&(MemoriaCfg){.dst = press->panel, .src = shown->panel, .bytes = EMBED_SIZEOF(press->panel)});
    s_press_count += 1u;
    job->result = 1u;
    job->start = !s_press_started;
    s_press_started = 1;
}

// the job of a take: the first press that waits copied out into `press`, and the result 1, or 0 where none waits
static void panels_taken_job(void *context)
{
    ScriptsPanelsJob *const job = context;
    job->result = s_press_count > 0u;
    if (job->result != 0u)
    {
        *job->press = s_presses[s_press_first];
        s_press_first = (s_press_first + 1u) & (CLI_SCRIPTS_PRESSES - 1u);
        s_press_count -= 1u;
    }
}

// the job of a start that the system refused: the claim given back for the next press
static void panels_unstarted_job(void *context)
{
    (void)context;
    s_press_started = 0;
}

// an answer's bytes let go: the worker keeps no answer of a press
static int panels_answer_dropped(void *context, const char *bytes, embed_word size)
{
    (void)context;
    (void)bytes;
    (void)size;
    return 1;
}

// The job of the fields of the panel that the caller names. Where the job has no line, the result is the count of the
// panel's fields. Where it has one, the fields go into it as a JSON object of each field's text by its name
static void panels_fields_job(void *context)
{
    ScriptsPanelsJob *const job = context;
    job->result = 0u;
    const unsigned int found = panels_found(job->args);
    if (found == s_panel_count)
    {
        return;
    }
    const ScriptsPanel *const shown = &s_panels[found];
    if (job->fields != EMBED_NULL)
    {
        mmgr_line_put(job->fields, "{");
    }
    for (unsigned int at = 0u; at < shown->rows; at += 1u)
    {
        CliScriptsPanelRow row;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = shown->cell,
                                .offset = CLI_SCRIPTS_ROW_AT(at) + EMBED_OFFSETOF(CliScriptsPanelRow, type),
                                .dst = &row.type,
                                .bytes = EMBED_SIZEOF(row.type)});
        if (row.type != CLI_SCRIPTS_ROW_FIELD)
        {
            continue;
        }
        if (job->fields != EMBED_NULL)
        {
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                .cell = shown->cell, .offset = CLI_SCRIPTS_ROW_AT(at), .dst = &row, .bytes = EMBED_SIZEOF(row)});
            mmgr_line_put(job->fields, (job->result != 0u) ? "," : "");
            EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = job->fields,
                       .text_bytes = (const unsigned char *)row.name,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = row.name, .cap = EMBED_SIZEOF(row.name)}));
            mmgr_line_put(job->fields, ":");
            EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = job->fields,
                       .text_bytes = (const unsigned char *)row.detail,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = row.detail, .cap = EMBED_SIZEOF(row.detail)}));
        }
        job->result += 1u;
    }
    if (job->fields != EMBED_NULL)
    {
        mmgr_line_put(job->fields, "}");
    }
}

// The fields of the panel of `press` as a JSON object in a temporary cell, into `text_out`, which the caller gives
// back. The bytes, 0 where the panel has no fields. Where the panel gains fields between the count and the write, the
// call counts them again. 1, or 0 with why given where the pool has no cell
static int panels_fields_gathered(const ScriptsPress *press, char **text_out, unsigned long long *length_out,
                                  VerbaLinea *err_msg)
{
    const CliScriptsPanelsCfg named = {.id = press->id, .panel = press->panel};
    *text_out = EMBED_NULL;
    *length_out = 0ULL;
    for (;;)
    {
        ScriptsPanelsJob counted = {&named, EMBED_NULL, EMBED_NULL, EMBED_NULL, 0u, 0, 0, 0, EMBED_NULL};
        job_ring_run(&s_panels_jobs, panels_fields_job, &counted);
        if (counted.result == 0u)
        {
            return 1;
        }
        const unsigned long long capacity = ((unsigned long long)counted.result * CLI_SCRIPTS_FIELD_JSON) + 3ULL;
        char *const text = g_platform_guard->temporary_buf_alloc(capacity, g_scripts_owner);
        if (text == EMBED_NULL)
        {
            mmgr_line_put(err_msg, command_line_message("scripts-calls.no-memory-call"));
            return 0;
        }
        VerbaLinea line = mmgr_line_over(text, capacity);
        ScriptsPanelsJob written = {&named, EMBED_NULL, EMBED_NULL, EMBED_NULL, 0u, 0, 0, 0, &line};
        job_ring_run(&s_panels_jobs, panels_fields_job, &written);
        if (mmgr_line_ok(&line))
        {
            *text_out = text;
            *length_out = line.at;
            return 1;
        }
        g_platform_guard->buf_release(text, g_scripts_owner);
    }
}

// The worker: each press taken in the order that it came, and a wait while no press waits. The ask works in cells of
// the pool, and so each press holds a pass of the pool. The worker holds no pass while it waits. A notice tells why an
// ask failed
static void panels_work(void *context)
{
    (void)context;
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_press_wake);
        ScriptsPress press;
        ScriptsPanelsJob taken = {EMBED_NULL, EMBED_NULL, EMBED_NULL, &press, 0u, 0, 0, 0, EMBED_NULL};
        job_ring_run(&s_panels_jobs, panels_taken_job, &taken);
        if (taken.result == 0u)
        {
            EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &s_press_wake, .seen = seen);
            continue;
        }
        PlatformPoolPass pass;
        if (!platform_pool_pass_entered(&pass))
        {
            return;
        }
        char answer_text[CLI_SCRIPTS_PRESS_ANSWER];
        VerbaLinea answer = {answer_text, EMBED_SIZEOF(answer_text), 0ULL, panels_answer_dropped, EMBED_NULL, 0ULL};
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
        const int valued = press.value[0] != '\0';
        char *fields = EMBED_NULL;
        unsigned long long fields_length = 0ULL;
        if ((!panels_fields_gathered(&press, &fields, &fields_length, &err_msg) ||
             !EMBED_CALL(cli_scripts.ask, CliScriptsCfg, .id = press.id, .source = CLI_SCRIPTS_COMMAND,
                         .name = press.command, .value = valued ? press.value : "null",
                         .length = cellul.len(
                             &(CatenaFinitaCfg){.src = valued ? press.value : "null", .cap = CLI_SCRIPTS_PANEL_VALUE}),
                         .fields = fields, .fields_length = fields_length, .answer = &answer, .err_msg = &err_msg)) &&
            (mmgr_line_finish(&err_msg) != 0ULL))
        {
            notice_post(&(NoticesCfg){.text = why, .failed = 1});
        }
        g_platform_guard->buf_release(fields, g_scripts_owner);
        platform_pool_pass_left(&pass);
    }
}

int cli_scripts_panels_press(const CliScriptsPanelsCfg *args)
{
    ScriptsPanelsJob job = {args, EMBED_NULL, EMBED_NULL, EMBED_NULL, 0u, 0, 0, 0, EMBED_NULL};
    job_ring_run(&s_panels_jobs, panels_press_job, &job);
    if (job.start)
    {
        s_press_worker = (Thread){panels_work, EMBED_NULL, 0u};
        if (!EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = &s_press_worker))
        {
            job_ring_run(&s_panels_jobs, panels_unstarted_job, EMBED_NULL);
        }
    }
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_press_wake);
    if (args->keys_out != EMBED_NULL)
    {
        *args->keys_out = job.keys;
    }
    return (int)job.result;
}

// The field that has the keys in the panel on display, read into `row` with its place into `at`. 1, or 0 where no
// field has the keys
static int panels_focused_read(CliScriptsPanelRow *row, unsigned int *at)
{
    if (s_displayed >= s_panel_count)
    {
        return 0;
    }
    const ScriptsPanel *const shown = &s_panels[s_displayed];
    *at = shown->focused;
    if (*at >= shown->rows)
    {
        return 0;
    }
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = shown->cell, .offset = CLI_SCRIPTS_ROW_AT(*at), .dst = row, .bytes = EMBED_SIZEOF(*row)});
    return row->type == CLI_SCRIPTS_ROW_FIELD;
}

// the row `row` written back into its place `at` of the panel on display
static void panels_focused_written(const CliScriptsPanelRow *row, unsigned int at)
{
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = s_panels[s_displayed].cell, .offset = CLI_SCRIPTS_ROW_AT(at), .src = row, .bytes = EMBED_SIZEOF(*row)});
}

// The job of a type: the text put after the text of the field that has the keys. A text that does not fit the field
// changes nothing
static void panels_type_job(void *context)
{
    const ScriptsPanelsJob *const job = context;
    CliScriptsPanelRow row;
    unsigned int at = 0u;
    if (!panels_focused_read(&row, &at))
    {
        return;
    }
    const unsigned long long length =
        cellul.len(&(CatenaFinitaCfg){.src = row.detail, .cap = EMBED_SIZEOF(row.detail)});
    if (length + job->args->size + 1ULL > EMBED_SIZEOF(row.detail))
    {
        return;
    }
    memor.cpy(&(MemoriaCfg){.dst = &row.detail[length], .src = job->args->text, .bytes = job->args->size});
    row.detail[length + job->args->size] = '\0';
    panels_focused_written(&row, at);
}

void cli_scripts_panels_type(const CliScriptsPanelsCfg *args)
{
    // a control character typed, a tab or a return, is no part of the text. The call puts the bytes before the first
    const unsigned long long size = EMBED_CALL(text_at_size_classes.to_class, TextAtSizeClassesCfg, .text = args->text,
                                               .at = 0ULL, .size = args->size, .classes = TEXT_CONTROLS, .set = "");
    if (size == 0ULL)
    {
        return;
    }
    const CliScriptsPanelsCfg typed = {.text = args->text, .size = size};
    ScriptsPanelsJob job = {&typed, EMBED_NULL, EMBED_NULL, EMBED_NULL, 0u, 0, 0, 0, EMBED_NULL};
    job_ring_run(&s_panels_jobs, panels_type_job, &job);
}

// The job of a key given to the field that has the keys. Backspace erases the field's last character, and Tab gives
// the keys to the next field, the first after the last. Enter marks the field's command to send. The result is 1 where
// the job takes the key
static void panels_key_job(void *context)
{
    ScriptsPanelsJob *const job = context;
    const char *const name = job->args->name;
    job->result = 0u;
    CliScriptsPanelRow row;
    unsigned int at = 0u;
    if (!panels_focused_read(&row, &at))
    {
        return;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "Enter", .cap = 16ULL}))
    {
        job->send = 1;
        job->result = 1u;
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "Tab", .cap = 16ULL}))
    {
        ScriptsPanel *const shown = &s_panels[s_displayed];
        // The field that has the keys is a field. The walk comes back to it at the step of the row count at the latest.
        // Thus the walk ends at a field
        for (unsigned int step = 1u; step <= shown->rows; step += 1u) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
        {
            const unsigned int next = (at + step) % shown->rows;
            unsigned int type = CLI_SCRIPTS_ROW_HEADING;
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = shown->cell,
                                    .offset = CLI_SCRIPTS_ROW_AT(next) + EMBED_OFFSETOF(CliScriptsPanelRow, type),
                                    .dst = &type,
                                    .bytes = EMBED_SIZEOF(type)});
            if (type == CLI_SCRIPTS_ROW_FIELD)
            {
                shown->focused = next;
                break;
            }
        }
        job->result = 1u;
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "Backspace", .cap = 16ULL}))
    {
        // the last character's bytes read back: a continuation byte each until its lead byte
        unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = row.detail, .cap = EMBED_SIZEOF(row.detail)});
        const unsigned long long from =
            (length > CLI_SCRIPTS_CHARACTER_MAX) ? length - CLI_SCRIPTS_CHARACTER_MAX : 0ULL;
        while (length > from)
        {
            length -= 1ULL;
            if ((((unsigned char)row.detail[length]) & 0xC0u) != 0x80u)
            {
                break;
            }
        }
        row.detail[length] = '\0';
        panels_focused_written(&row, at);
        job->result = 1u;
    }
}

int cli_scripts_panels_key(const CliScriptsPanelsCfg *args)
{
    ScriptsPanelsJob job = {args, EMBED_NULL, EMBED_NULL, EMBED_NULL, 0u, 0, 0, 0, EMBED_NULL};
    job_ring_run(&s_panels_jobs, panels_key_job, &job);
    if (job.send)
    {
        (void)cli_scripts_panels_press(&(CliScriptsPanelsCfg){.source = CLI_SCRIPTS_PRESS_FOCUSED});
    }
    return (int)job.result;
}

// the job of the end: every panel taken out, and its cell into the place of its own
static void panels_end_job(void *context)
{
    const CarcerMovableEntry **const cells = context;
    for (unsigned int at = 0u; at < s_panel_count; at += 1u)
    {
        cells[at] = s_panels[at].cell;
    }
    s_panel_count = 0u;
    s_displayed = CLI_SCRIPTS_PANEL_NONE;
    s_changes |= CLI_SCRIPTS_PANELS_MOVED;
}

void cli_scripts_panels_end(void)
{
    const CarcerMovableEntry *cells[CLI_SCRIPTS_PANELS] = {EMBED_NULL};
    job_ring_run(&s_panels_jobs, panels_end_job, cells);
    for (unsigned int at = 0u; at < CLI_SCRIPTS_PANELS; at += 1u)
    {
        if (cells[at] != EMBED_NULL)
        {
            (void)g_platform_guard->movable_buf_release(cells[at], g_scripts_owner);
        }
    }
}
