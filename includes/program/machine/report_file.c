// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// report_file.c: a report filed. That is through the reporter's GitHub CLI where the CLI holds a sign-in, and as
// nothing where its error is already an open issue. Otherwise it is the new-issue page filled in, opened in the browser
#include "../../base/job_ring/job_ring.h"
#include "../../text/messages/messages.h"
#include "../../text/text.h"
#include "net.h"
#include "report_internal.h"

// The jobs that file reports, one at a time, on a claim and job ring of their own
static JobRing s_report_file_jobs = JOB_RING_INIT(s_report_file_jobs);

// `run` with `context` run as one job that files reports, one at a time
static void filing_run(void (*run)(void *context), void *context)
{
    job_ring_run(&s_report_file_jobs, run, context);
}

// the max reports that a run files on its own, and the bytes that the call writes a struck field of a report in
#define REPORT_AUTO 5u

#define REPORT_FIELD_CAPACITY (4ULL << 20u)

// the fingerprints of the errors this run filed, which only a job that files reports reads and writes
static char s_filed[REPORT_AUTO][17];
static unsigned int s_filed_count;

typedef struct
{
    const char *const *request;
    unsigned int count;
    const char *input;
    char *out;
    unsigned long long capacity;
    const char *text;
    const char *root;
    PlatformText *into;
    const Report *report;
    const char *print;
    Filed *filed;
    const Report *supplied;
    int open;
} ReportFileCtx;
// the GitHub CLI run with `args`, `count` of them, with `input` on its standard input where the caller gives it. What
// it wrote, trimmed, goes into `out`, sized for `capacity`. 1 where it ends well, or 0
EMBED_INLINE int machine_gh(const ReportFileCtx *args)
{
    unsigned int count = args->count;
    const char *input = args->input;
    const char *words[20] = {"gh"};
    for (unsigned int at = 0u; (at < count) && (at < 18u); at += 1u)
    {
        words[at + 1u] = args->request[at];
    }
    words[((count < 18u) ? count : 18u) + 1u] = EMBED_NULL;
    RunResult *const run_result = run_result_alloc();
    char why[NAME_MAX_LEN];
    VerbaLinea unstarted = {why, EMBED_SIZEOF(why), 0ULL};
    const int run_result_well =
        EMBED_CALL(words_internal.run_result_feed, WordsCtx, .words = words, .folder = EMBED_NULL,
                   .settings = EMBED_NULL, .count = 0u, .input = input,
                   .length =
                       (input != EMBED_NULL) ? cellul.len(&(CatenaFinitaCfg){.src = input, .cap = POOL_BYTES}) : 0ULL,
                   .run_result = run_result, .err_msg = &unstarted) &&
        (run_result->code == 0LL);
    if (run_result_well)
    {
        const char *from = run_result->out;
        const char *to = run_result->out + run_result->out_size;
        from += EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = from, .at = 0ULL,
                           .size = (unsigned long long)(to - from), .set = TEXT_WHITE);
        to = from + EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg, .text = from,
                               .at = (unsigned long long)(to - from), .set = TEXT_WHITE);
        VerbaLinea line = {args->out, args->capacity, 0ULL};
        mmgr_line_put_n(&line, from, (unsigned long long)(to - from));
        mmgr_line_finish(&line);
    }
    EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
    return run_result_well;
}

int report_open_page(const ReportErrMsgCfg *args)
{
    static const char s_home[] = "https://github.com/" REPORT_REPOSITORY;
    const unsigned long long length = EMBED_SIZEOF(s_home) - 1u;
    if ((!cellul.eq(&(CatenaFinitaCfg){.src = args->url, .other = s_home, .cap = POOL_BYTES})) &&
        !(EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = args->url, .other_pointer = s_home, .size = length) &&
          (args->url[length] == '/')))
    {
        command_line_message_put(&(MessageCfg){.id = "report-file.not-page",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"url", "repository"},
                                               .values = (const char *const[]){args->url, REPORT_REPOSITORY},
                                               .count = 2u});
        return 0;
    }
    return report_err_msg.open_url(args);
}

int report_open_url(const ReportErrMsgCfg *args)
{
    // the reader's own opener, its word where it takes one, and the address
    const char *const word = system_facts()->opener_word;
    const char *const words[4] = {system_facts()->opener, (word != EMBED_NULL) ? word : args->url,
                                  (word != EMBED_NULL) ? args->url : EMBED_NULL, EMBED_NULL};
    // the browser is the reader's, and stays as the program ends
    unsigned int id = 0u;
    if (!EMBED_CALL(words_id_internal.started_outside, WordsIdCtx, .words = words, .id = &id))
    {
        command_line_message_put(&(MessageCfg){.id = "report-file.did-not-start",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"words"},
                                               .values = (const char *const[]){words[0]},
                                               .count = 1u});
        return 0;
    }
    return 1;
}

// a field of a report struck into `into`, a line begun here, grown to the field, and ended with platform_text_ended.
// The field, "" where the pool refuses its cells
EMBED_INLINE const char *on_strike(const ReportFileCtx *args)
{
    const char *text = args->text;
    const char *root = args->root;
    PlatformText *into = args->into;
    platform_text_begun(into, REPORT_FIELD_CAPACITY, platform_place_g_machine_owner, PLATFORM_TIER_TEMPORARY);
    if (into->cell == EMBED_NULL)
    {
        return "";
    }
    EMBED_CALL(machine_report_text.scrub, ReportTextCfg, .text = text, .root = root, .out = &into->line);
    return (mmgr_line_finish(&into->line) != 0ULL) ? into->cell : "";
}

// the report struck as `report`, filed through the reporter's GitHub CLI, in a job that files reports. Where its error
// is already an open issue, it files as nothing. 1 with `filed` set, or 0 where the CLI holds no sign-in or did not
// file it
EMBED_INLINE int file_by_gh(const ReportFileCtx *args)
{
    const Report *report = args->report;
    const char *root = args->root;
    const char *print = args->print;
    char why[PATH_MAX_LEN];
    VerbaLinea gh_err = {why, EMBED_SIZEOF(why), 0ULL};
    static const char *const s_auth[2] = {"auth", "status"};
    char unused[PATH_MAX_LEN];
    if (!EMBED_CALL(net_address.reach, NetAddressCfg, .address = "https://github.com/" REPORT_REPOSITORY,
                    .purpose = command_line_message("report-file.error-report"), .err_msg = &gh_err) ||
        !EMBED_CALL(machine_gh, ReportFileCtx, .request = s_auth, .count = 2u, .input = EMBED_NULL, .out = unused,
                    .capacity = EMBED_SIZEOF(unused)))
    {
        return 0;
    }
    char search[64];
    VerbaLinea searched = {search, EMBED_SIZEOF(search), 0ULL};
    mmgr_line_put(&searched, "\"orior-report ");
    mmgr_line_put(&searched, print);
    mmgr_line_put(&searched, "\" in:body");
    mmgr_line_finish(&searched);
    const char *const list_entries[12] = {"issue",   "list", "--repo",   REPORT_REPOSITORY,
                                          "--state", "open", "--search", search,
                                          "--json",  "url",  "--jq",     ".[0].url"};
    if (EMBED_CALL(machine_gh, ReportFileCtx, .request = list_entries, .count = 12u, .input = EMBED_NULL,
                   .out = args->filed->url, .capacity = EMBED_SIZEOF(args->filed->url)) &&
        (args->filed->url[0] != '\0'))
    {
        args->filed->type = FILED_KNOWN;
        return 1;
    }
    const unsigned long long body_capacity = 5ULL * REPORT_FIELD_CAPACITY;
    char *const body_cell = g_platform_guard->temporary_buf_alloc(body_capacity, g_machine_owner);
    VerbaLinea body = mmgr_line_over(body_cell, body_capacity);
    if (body.out == EMBED_NULL)
    {
        return 0;
    }
    EMBED_CALL(report_internal.body, MachineReportCtx, .report = report, .root = root, .print = print, .out = &body);
    const char *const written = (mmgr_line_finish(&body) != 0ULL) ? body.out : "";
    char title[REPORT_URL];
    VerbaLinea titled = {title, EMBED_SIZEOF(title), 0ULL};
    mmgr_line_put(&titled, "[bug] ");
    mmgr_line_put(&titled, report->title);
    mmgr_line_finish(&titled);
    const char *const labelled[12] = {"issue",   "create", "--repo",      REPORT_REPOSITORY,
                                      "--title", title,    "--body-file", "-",
                                      "--label", "bug",    "--label",     report->category};
    // a repository without a category's label still takes the issue, unlabelled
    const int made = EMBED_CALL(machine_gh, ReportFileCtx, .request = labelled, .count = 12u, .input = written,
                                .out = args->filed->url, .capacity = EMBED_SIZEOF(args->filed->url)) ||
                     EMBED_CALL(machine_gh, ReportFileCtx, .request = labelled, .count = 8u, .input = written,
                                .out = args->filed->url, .capacity = EMBED_SIZEOF(args->filed->url));
    g_platform_guard->buf_release(body.out, g_machine_owner);
    if (made)
    {
        // the last line gh writes, the issue's address
        const char *const last = EMBED_CALL(
            text_byte.last, TextByteCfg, .text = args->filed->url,
            .length_value = cellul.len(&(CatenaFinitaCfg){.src = args->filed->url, .cap = POOL_BYTES}), .byte = '\n');
        if (last != EMBED_NULL)
        {
            char url_buf[REPORT_URL];
            memor.cpy(&(MemoriaCfg){.dst = url_buf,
                                    .src = last + 1,
                                    .bytes = cellul.len(&(CatenaFinitaCfg){.src = last + 1, .cap = POOL_BYTES}) + 1u});
            memor.cpy(&(MemoriaCfg){.dst = args->filed->url,
                                    .src = url_buf,
                                    .bytes = cellul.len(&(CatenaFinitaCfg){.src = url_buf, .cap = POOL_BYTES}) + 1u});
        }
        args->filed->type = FILED_FILED;
        return 1;
    }
    return 0;
}

// a report filed as report_file files it, the page it falls back to opened only where `open`
static void file_as(const ReportFileCtx *args)
{
    const char *root = args->root;
    PlatformText field[4];
    const Report report = {
        EMBED_CALL(report_internal.category_get, MachineReportCtx, .report = args->supplied),
        EMBED_CALL(on_strike, ReportFileCtx, .text = args->supplied->title, .root = root, .into = &field[0]),
        EMBED_CALL(on_strike, ReportFileCtx, .text = args->supplied->what, .root = root, .into = &field[1]),
        EMBED_CALL(on_strike, ReportFileCtx, .text = args->supplied->steps, .root = root, .into = &field[2]),
        EMBED_CALL(on_strike, ReportFileCtx, .text = args->supplied->logs, .root = root, .into = &field[3]),
        args->supplied->program};
    char print[17];
    PlatformText joined;
    platform_text_begun(&joined, 2ULL * REPORT_FIELD_CAPACITY, platform_place_g_machine_owner, PLATFORM_TIER_TEMPORARY);
    if (joined.cell != EMBED_NULL)
    {
        mmgr_line_put(&joined.line, report.title);
        mmgr_line_ch(&joined.line, '\n');
        mmgr_line_put(&joined.line, report.logs);
        EMBED_CALL(report_category_text.fingerprint, ReportCategoryTextCfg, .category = report.category,
                   .text = (mmgr_line_finish(&joined.line) != 0ULL) ? joined.cell : "", .out_capacity = print);
        platform_text_ended(&joined);
    }
    else
    {
        EMBED_CALL(report_category_text.fingerprint, ReportCategoryTextCfg, .category = report.category, .text = "",
                   .out_capacity = print);
    }
    const int by_gh =
        EMBED_CALL(file_by_gh, ReportFileCtx, .report = &report, .root = root, .print = print, .filed = args->filed);
    if (!by_gh)
    {
        VerbaLinea page = {args->filed->url, EMBED_SIZEOF(args->filed->url), 0ULL};
        EMBED_CALL(report_root_out.page, ReportRootOutCfg, .report = &report, .root = root, .out = &page);
        mmgr_line_finish(&page);
        args->filed->type = FILED_PAGE;
    }
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        platform_text_ended(&field[at]);
    }
    if (!by_gh && args->open)
    {
        char unopened[PATH_MAX_LEN];
        VerbaLinea refused = {unopened, EMBED_SIZEOF(unopened), 0ULL};
        EMBED_CALL(report_err_msg.open_page, ReportErrMsgCfg, .url = args->filed->url, .err_msg = &refused);
    }
}

static void report_file_run(const ReportRootCfg *args)
{
    EMBED_CALL(file_as, ReportFileCtx, .supplied = args->report, .root = args->root, .open = 1, .filed = args->filed);
}

// One call of report_file as a job that files reports: its arguments, and its result as the job ends
typedef struct
{
    const ReportRootCfg *args;
} FilingJobReportFile;

// the job of report_file, run by the thread that holds the claim of the jobs that file reports
static void report_file_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const FilingJobReportFile *const call = (const FilingJobReportFile *)context;
    report_file_run(call->args);
}

void report_file(const ReportRootCfg *args)
{
    FilingJobReportFile call = {args};
    filing_run(report_file_job, &call);
}

static int report_error_run(const ReportCategoryCfg *args)
{
    char scrubbed_read[NAME_MAX_LEN * 2u];
    PlatformText report_line;
    platform_text_begun(&report_line, 2ULL * REPORT_FIELD_CAPACITY, platform_place_g_machine_owner,
                        PLATFORM_TIER_TEMPORARY);
    mmgr_line_put(&report_line.line, args->message);
    mmgr_line_ch(&report_line.line, '\n');
    mmgr_line_put(&report_line.line, args->detail);
    if (mmgr_line_finish(&report_line.line) != 0ULL)
    {
        EMBED_CALL(machine_report_text.save, ReportTextCfg, .text = report_line.cell, .root = args->root);
    }
    platform_text_ended(&report_line);
    if (!report_auto() || net_is_disable())
    {
        return 0;
    }
    // the message's first line, trimmed, and the title its category and that line, a hundred characters at max
    const char *first = args->message;
    const char *end = args->message;
    end += EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = end, .at = 0ULL,
                      .size = cellul.len(&(CatenaFinitaCfg){.src = end, .cap = POOL_BYTES}), .set = "\n");
    end -= ((end > first) && (end[-1] == '\r')) ? 1 : 0;
    first += EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = first, .at = 0ULL,
                        .size = (unsigned long long)(end - first), .set = TEXT_WHITE);
    end = first + EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg, .text = first,
                             .at = (unsigned long long)(end - first), .set = TEXT_WHITE);
    char full[NAME_MAX_LEN * 2u];
    VerbaLinea titled = {full, EMBED_SIZEOF(full), 0ULL};
    mmgr_line_put(&titled, args->category);
    mmgr_line_put(&titled, ": ");
    if (args->message[0] == '\0')
    {
        mmgr_line_put(&titled, "error");
    }
    else
    {
        mmgr_line_put_n(&titled, first, (unsigned long long)(end - first));
    }
    mmgr_line_finish(&titled);
    char title[NAME_MAX_LEN * 2u];
    unsigned long long characters = 0ULL;
    unsigned long long at = 0ULL;
    for (; full[at] != '\0'; at += 1ULL)
    {
        const int starts = ((unsigned char)full[at] & 0xc0u) != 0x80u;
        if (starts && (characters == 100ULL))
        {
            break;
        }
        characters += starts ? 1ULL : 0ULL;
    }
    VerbaLinea cut = {title, EMBED_SIZEOF(title), 0ULL};
    mmgr_line_put_n(&cut, full, at);
    mmgr_line_finish(&cut);
    VerbaLinea scrubbed = {scrubbed_read, EMBED_SIZEOF(scrubbed_read), 0ULL};
    EMBED_CALL(machine_report_text.scrub, ReportTextCfg, .text = title, .root = args->root, .out = &scrubbed);
    mmgr_line_finish(&scrubbed);
    char print[17];
    EMBED_CALL(report_category_text.fingerprint, ReportCategoryTextCfg, .category = args->category,
               .text = scrubbed_read, .out_capacity = print);
    int known = 0;
    unsigned int each = 0u;
    while (!known && (each < s_filed_count))
    {
        known = cellul.eq(&(CatenaFinitaCfg){.src = s_filed[each], .other = print, .cap = POOL_BYTES});
        each += 1u;
    }
    const int files = !known && (s_filed_count < REPORT_AUTO);
    if (files)
    {
        memor.cpy(&(MemoriaCfg){.dst = s_filed[s_filed_count],
                                .src = print,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = print, .cap = POOL_BYTES}) + 1u});
        s_filed_count += 1u;
    }
    if (!files)
    {
        return 0;
    }
    PlatformText what;
    platform_text_begun(&what, REPORT_FIELD_CAPACITY, platform_place_g_machine_owner, PLATFORM_TIER_TEMPORARY);
    const char *err_text = "";
    if (what.cell != EMBED_NULL)
    {
        command_line_message_put(&(MessageCfg){.id = "report-file.reported-error-own",
                                               .out = &what.line,
                                               .names = (const char *const[]){"message"},
                                               .values = (const char *const[]){args->message},
                                               .count = 1u});
        err_text = (mmgr_line_finish(&what.line) != 0ULL) ? what.cell : "";
    }
    const Report report = {args->category, title, err_text, "", args->detail, args->program};
    EMBED_CALL(file_as, ReportFileCtx, .supplied = &report, .root = args->root, .open = 0, .filed = args->filed);
    platform_text_ended(&what);
    return 1;
}

// One call of report_error as a job that files reports: its arguments, and its result as the job ends
typedef struct
{
    const ReportCategoryCfg *args;
    int result;
} FilingJobReportError;

// the job of report_error, run by the thread that holds the claim of the jobs that file reports
static void report_error_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    FilingJobReportError *const call = (FilingJobReportError *)context;
    call->result = report_error_run(call->args);
}

int report_error(const ReportCategoryCfg *args)
{
    FilingJobReportError call = {args, 0};
    filing_run(report_error_job, &call);
    return call.result;
}
