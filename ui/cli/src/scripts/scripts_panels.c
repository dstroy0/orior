// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// scripts_panels.c: the panels that the script plugins show. A plugin's show of a panel takes the whole place of its
// last show of that panel. The window draws the panels in the Plugins tool, one at a time, as the Comms pane draws its
// rows.
//
// The thread of the call writes the show's rows into a movable cell of their count. A job of the panels' ring then
// puts the cell in the table of the panels. The table is a static array at CLI_SCRIPTS_PANELS. Only a job of the ring
// reads and writes it. A press waits in a ring of CLI_SCRIPTS_PRESSES places, and one worker thread takes the presses
// in the order that they came. The worker asks the plugin's command, as scripts_server.c asks a server's message
#include "../command_line/command_line.h"
#include "../command_line/job_ring.h"
#include "../command_line/pool.h"
#include "../messages/messages.h"
#include "scripts_internal.h"

_Static_assert((CLI_SCRIPTS_PRESSES & (CLI_SCRIPTS_PRESSES - 1u)) == 0u, "CLI_SCRIPTS_PRESSES is a power of two");

// the place in a panel's cell of the row `at_`
#define CLI_SCRIPTS_ROW_AT(at_) ((unsigned long long)(at_) * sizeof(CliScriptsPanelRow))

// the bytes of the line that an ask's answer passes through, which the worker does not keep
#define CLI_SCRIPTS_PRESS_ANSWER 64u

// One panel: the plugin's id and the panel's id, its title, its tabs and its actions with their counts. Then the cell
// of its rows and their count
typedef struct
{
    char id[CLI_NAME_MAX_LEN];
    char panel[CLI_NAME_MAX_LEN];
    char title[CLI_SCRIPTS_PANEL_TITLE];
    CliScriptsPanelPart tabs[CLI_SCRIPTS_PANEL_PARTS];
    unsigned int tab_count;
    CliScriptsPanelPart actions[CLI_SCRIPTS_PANEL_PARTS];
    unsigned int action_count;
    const CarcerMovableEntry *cell;
    unsigned int rows;
} ScriptsPanel;

// One press that waits: the plugin's id, the command, and its value as JSON
typedef struct
{
    char id[CLI_NAME_MAX_LEN];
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
static CliJobRing s_panels_jobs = CLI_JOB_RING_INIT(s_panels_jobs);
static CliWake s_press_wake = CLI_WAKE_INIT;
static CliThread s_press_worker;

// One call of the panels as a job: what the caller asks, and the cell that goes in. Then the cell that goes back after
// the job, the press that goes in or comes out, and the result
typedef struct
{
    const CliScriptsPanelsCfg *args;
    const CarcerMovableEntry *cell;
    const CarcerMovableEntry *released;
    ScriptsPress *press;
    unsigned int result;
    int start;
} ScriptsPanelsJob;

// `text` copied into `out` of `capacity` bytes, cut to the room. The call's caller checks the room first
static void panels_copied(char *out, unsigned long long capacity, const char *text)
{
    VerbaLinea line = {out, capacity, 0ULL};
    mmgr_line_put(&line, (text != NULL) ? text : "");
    (void)mmgr_line_finish(&line);
}

// the place of the panel `panel` of the plugin `id`, the count of the panels where it does not show
static unsigned int panels_found(const CliScriptsPanelsCfg *args)
{
    for (unsigned int at = 0u; at < s_panel_count; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = s_panels[at].id, .other = args->id, .cap = CLI_NAME_MAX_LEN}) &&
            cellul.eq(&(CatenaFinitaCfg){.src = s_panels[at].panel, .other = args->panel, .cap = CLI_NAME_MAX_LEN}))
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
        s_panels[found].cell = NULL;
    }
    ScriptsPanel *const shown = &s_panels[found];
    job->released = shown->cell;
    panels_copied(shown->id, sizeof(shown->id), args->id);
    panels_copied(shown->panel, sizeof(shown->panel), args->panel);
    panels_copied(shown->title, sizeof(shown->title), args->title);
    shown->tab_count = args->tab_count;
    memor.cpy(&(MemoriaCfg){
        .dst = shown->tabs, .src = args->tabs, .bytes = (embed_word)args->tab_count * sizeof(CliScriptsPanelPart)});
    shown->action_count = args->action_count;
    memor.cpy(&(MemoriaCfg){.dst = shown->actions,
                            .src = args->actions,
                            .bytes = (embed_word)args->action_count * sizeof(CliScriptsPanelPart)});
    shown->cell = job->cell;
    shown->rows = args->row_count;
    s_changes |= CLI_SCRIPTS_PANELS_MOVED;
}

int cli_scripts_panels_show(const CliScriptsPanelsCfg *args)
{
    ScriptsPanelsJob job = {args, NULL, NULL, NULL, 0u, 0};
    if (args->row_count != 0u)
    {
        job.cell = g_platform_guard->movable_buf_alloc(CLI_SCRIPTS_ROW_AT(args->row_count), g_cli_scripts_owner);
        if (job.cell == NULL)
        {
            mmgr_line_put(args->err_msg, cli_message("scripts-calls.no-memory-call"));
            return 0;
        }
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = job.cell, .offset = 0ULL, .src = args->rows, .bytes = CLI_SCRIPTS_ROW_AT(args->row_count)});
    }
    cli_job_ring_run(&s_panels_jobs, panels_show_job, &job);
    if (job.released != NULL)
    {
        (void)g_platform_guard->movable_buf_release(job.released, g_cli_scripts_owner);
    }
    if (job.result == 0u)
    {
        mmgr_line_put(args->err_msg, cli_message("scripts-calls.too-many-panels"));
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
    ScriptsPanelsJob job = {args, NULL, NULL, NULL, 0u, 0};
    cli_job_ring_run(&s_panels_jobs, panels_hide_job, &job);
    if (job.released != NULL)
    {
        (void)g_platform_guard->movable_buf_release(job.released, g_cli_scripts_owner);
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
    ScriptsPanelsJob job = {NULL, NULL, NULL, NULL, 0u, 0};
    cli_job_ring_run(&s_panels_jobs, panels_step_job, &job);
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
    ScriptsPanelsJob job = {NULL, NULL, NULL, NULL, 0u, 0};
    cli_job_ring_run(&s_panels_jobs, panels_count_job, &job);
    return job.result;
}

unsigned int cli_scripts_panels_displayed(void)
{
    ScriptsPanelsJob job = {NULL, NULL, NULL, NULL, 0u, 1};
    cli_job_ring_run(&s_panels_jobs, panels_count_job, &job);
    return job.result;
}

// the job of a choice: the panel `at` on display, where it shows
static void panels_choose_job(void *context)
{
    ScriptsPanelsJob *const job = context;
    if ((job->args->at < s_panel_count) && (job->args->at != s_displayed))
    {
        s_displayed = job->args->at;
        s_changes |= CLI_SCRIPTS_PANELS_MOVED;
    }
}

void cli_scripts_panels_choose(const CliScriptsPanelsCfg *args)
{
    ScriptsPanelsJob job = {args, NULL, NULL, NULL, 0u, 0};
    cli_job_ring_run(&s_panels_jobs, panels_choose_job, &job);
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
    ScriptsPanelsJob job = {args, NULL, NULL, NULL, 0u, 0};
    cli_job_ring_run(&s_panels_jobs, panels_title_job, &job);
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
                            .bytes = (embed_word)job->result * sizeof(CliScriptsPanelPart)});
}

unsigned int cli_scripts_panels_parts(const CliScriptsPanelsCfg *args)
{
    ScriptsPanelsJob job = {args, NULL, NULL, NULL, 0u, 0};
    cli_job_ring_run(&s_panels_jobs, panels_parts_job, &job);
    return job.result;
}

// The job of the rows: the count of the rows of the panel on display. Where the caller gives a row, the row `at`
// copied out, and the result 1, or 0 past the last
static void panels_row_job(void *context)
{
    ScriptsPanelsJob *const job = context;
    const unsigned int rows = (s_displayed < s_panel_count) ? s_panels[s_displayed].rows : 0u;
    if (job->args == NULL)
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
                                                                     .bytes = sizeof(CliScriptsPanelRow)});
    }
}

unsigned int cli_scripts_panels_rows(void)
{
    ScriptsPanelsJob job = {NULL, NULL, NULL, NULL, 0u, 0};
    cli_job_ring_run(&s_panels_jobs, panels_row_job, &job);
    return job.result;
}

int cli_scripts_panels_row(const CliScriptsPanelsCfg *args)
{
    ScriptsPanelsJob job = {args, NULL, NULL, NULL, 0u, 0};
    cli_job_ring_run(&s_panels_jobs, panels_row_job, &job);
    return (int)job.result;
}

// The job of a press: the command and the value of the row, the tab or the action `at` of the panel on display. They
// go after the last press that waits. The press claims the start of the worker where no press claimed it. The result is
// 1, or 0 where the press has no command or CLI_SCRIPTS_PRESSES presses wait
static void panels_press_job(void *context)
{
    ScriptsPanelsJob *const job = context;
    const CliScriptsPanelsCfg *const args = job->args;
    job->result = 0u;
    if ((s_displayed >= s_panel_count) || (s_press_count == CLI_SCRIPTS_PRESSES))
    {
        return;
    }
    const ScriptsPanel *const shown = &s_panels[s_displayed];
    ScriptsPress *const press = &s_presses[(s_press_first + s_press_count) & (CLI_SCRIPTS_PRESSES - 1u)];
    if (args->source == CLI_SCRIPTS_PRESS_ROW)
    {
        if (args->at >= shown->rows)
        {
            return;
        }
        CliScriptsPanelRow row;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = shown->cell, .offset = CLI_SCRIPTS_ROW_AT(args->at), .dst = &row, .bytes = sizeof(row)});
        memor.cpy(&(MemoriaCfg){.dst = press->command, .src = row.command, .bytes = sizeof(press->command)});
        memor.cpy(&(MemoriaCfg){.dst = press->value, .src = row.value, .bytes = sizeof(press->value)});
    }
    else
    {
        const int action = args->source == CLI_SCRIPTS_PRESS_ACTION;
        if (args->at >= (action ? shown->action_count : shown->tab_count))
        {
            return;
        }
        const CliScriptsPanelPart *const part = action ? &shown->actions[args->at] : &shown->tabs[args->at];
        memor.cpy(&(MemoriaCfg){.dst = press->command, .src = part->command, .bytes = sizeof(press->command)});
        memor.cpy(&(MemoriaCfg){.dst = press->value, .src = part->value, .bytes = sizeof(press->value)});
    }
    if (press->command[0] == '\0')
    {
        return;
    }
    memor.cpy(&(MemoriaCfg){.dst = press->id, .src = shown->id, .bytes = sizeof(press->id)});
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
static int panels_answer_dropped(void *context, const char *bytes, size_t size)
{
    (void)context;
    (void)bytes;
    (void)size;
    return 1;
}

// The worker: each press taken in the order that it came, and a wait while no press waits. The ask works in cells of
// the pool, and so each press holds a pass of the pool. The worker holds no pass while it waits. A notice tells why an
// ask failed
static void panels_work(void *context)
{
    (void)context;
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &s_press_wake);
        ScriptsPress press;
        ScriptsPanelsJob taken = {NULL, NULL, NULL, &press, 0u, 0};
        cli_job_ring_run(&s_panels_jobs, panels_taken_job, &taken);
        if (taken.result == 0u)
        {
            EMBED_CALL(cli_wake_internal.wake_wait_seen, CliWakeCtx, .wake = &s_press_wake, .seen = seen);
            continue;
        }
        PlatformPoolPass pass;
        if (!platform_pool_pass_entered(&pass))
        {
            return;
        }
        char answer_text[CLI_SCRIPTS_PRESS_ANSWER];
        VerbaLinea answer = {answer_text, sizeof(answer_text), 0ULL, panels_answer_dropped, NULL, 0ULL};
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        const int valued = press.value[0] != '\0';
        if (!EMBED_CALL(cli_scripts.ask, CliScriptsCfg, .id = press.id, .source = CLI_SCRIPTS_COMMAND,
                        .name = press.command, .value = valued ? press.value : "null",
                        .length = cellul.len(
                            &(CatenaFinitaCfg){.src = valued ? press.value : "null", .cap = CLI_SCRIPTS_PANEL_VALUE}),
                        .answer = &answer, .err_msg = &err_msg) &&
            (mmgr_line_finish(&err_msg) != 0ULL))
        {
            cli_notice_post(&(CliNoticesCfg){.text = why, .failed = 1});
        }
        platform_pool_pass_left(&pass);
    }
}

int cli_scripts_panels_press(const CliScriptsPanelsCfg *args)
{
    ScriptsPanelsJob job = {args, NULL, NULL, NULL, 0u, 0};
    cli_job_ring_run(&s_panels_jobs, panels_press_job, &job);
    if (job.start)
    {
        s_press_worker = (CliThread){panels_work, NULL, 0u};
        if (!EMBED_CALL(cli_thread_internal.thread_start, CliThreadCtx, .thread = &s_press_worker))
        {
            cli_job_ring_run(&s_panels_jobs, panels_unstarted_job, NULL);
        }
    }
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_press_wake);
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
    const CarcerMovableEntry *cells[CLI_SCRIPTS_PANELS] = {NULL};
    cli_job_ring_run(&s_panels_jobs, panels_end_job, cells);
    for (unsigned int at = 0u; at < CLI_SCRIPTS_PANELS; at += 1u)
    {
        if (cells[at] != NULL)
        {
            (void)g_platform_guard->movable_buf_release(cells[at], g_cli_scripts_owner);
        }
    }
}
