// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// validate_report.c: what the checks found, reported. That is each barrier that the first check stopped at, and what
// its lift came to. Also the mathematics that the last check found wrong, and the flags. Then the axioms that each
// theorem rests on past the trusted ones, and the verdict
#include "validate_internal.h"

#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"

// the bytes of a limit written as `<name> <value>`
#define VALIDATE_REPORT_SETTING 256u

void cli_validate_finding_append(const CliValidateLengthCtx *args)
{
    const char *message = args->message_text;
    const char *lifted = args->lifted;
    const unsigned long long lifted_size =
        (lifted != EMBED_NULL) ? cellul.len(&(CatenaFinitaCfg){.src = lifted, .cap = POOL_BYTES}) + 1ULL : 0ULL;
    if ((args->work->finding_count == CLI_VALIDATE_FINDINGS) ||
        (args->work->finding_used + args->length + 1ULL + lifted_size > CLI_VALIDATE_FINDING_TEXT))
    {
        return;
    }
    CliFinding *const put = &args->work->findings[args->work->finding_count];
    *put = *args->finding;
    put->message = args->work->finding_used;
    memor.cpy(&(MemoriaCfg){.dst = args->work->finding_text + put->message, .src = message, .bytes = args->length});
    args->work->finding_text[put->message + args->length] = '\0';
    args->work->finding_used += args->length + 1ULL;
    put->lifted = CLI_VALIDATE_NONE;
    if (lifted != EMBED_NULL)
    {
        put->lifted = args->work->finding_used;
        memor.cpy(&(MemoriaCfg){.dst = args->work->finding_text + put->lifted, .src = lifted, .bytes = lifted_size});
        args->work->finding_used += lifted_size;
    }
    args->work->finding_count += 1u;
}

typedef struct
{
    VerbaLinea *out;
    unsigned int key;
    unsigned int from;
    unsigned int to;
    unsigned long long count;
    const char *one;
    const char *many;
    int passed;
    unsigned long long math;
    unsigned long long blocked;
    const VerbaLinea *untrusted;
    const CliFinding *finding;
    CliFinding *sorting;
    CliValidateWorkState *work;
} ValidateReportCtx;
// a limit written as `<name> <value>`, nothing where the call did not grow it
EMBED_INLINE void report_setting(const ValidateReportCtx *args)
{
    if (args->work->has_grown[args->key])
    {
        mmgr_line_put(args->out, args->work->tool.barriers[args->key].name);
        mmgr_line_ch(args->out, ' ');
        mmgr_line_decimal(args->out, args->work->grown[args->key], 1u);
    }
}

// the barriers the first check stopped at, each a finding with what lifting it came to
static void report_barriers(CliValidateWorkState *work)
{
    const CliProverMessages *const first = &work->first;
    const CliProverMessages *const last = &work->last;
    const Tool *const tool = &work->tool;
    for (unsigned int at = 0u; at < first->count; at += 1u)
    {
        const CliProverMessage *const message = &first->message[at];
        const int barrier = EMBED_CALL(cli_validate_messages_internal.barrier_get, CliValidateMessagesCtx, .work = work,
                                       .messages_read = first, .message = message);
        if ((message->severity != 1u) || (message->line >= work->lines) || (barrier < 0))
        {
            continue;
        }
        const CliBarrier *const stopping = &tool->barriers[barrier];
        const unsigned int key =
            EMBED_CALL(cli_validate_at_internal.key_get, CliValidateAtCtx, .work = work, .at = (unsigned int)barrier);
        int still = 0;
        for (unsigned int now = 0u; !still && (now < last->count); now += 1u)
        {
            const CliProverMessage *const again = &last->message[now];
            const int again_barrier = EMBED_CALL(cli_validate_messages_internal.barrier_get, CliValidateMessagesCtx,
                                                 .work = work, .messages_read = last, .message = again);
            still = (again->severity == 1u) && (again->line == message->line) && (again_barrier >= 0) &&
                    (cellul.eq(&(CatenaFinitaCfg){
                        .src = tool->barriers[again_barrier].name, .other = stopping->name, .cap = POOL_BYTES}));
        }
        char lifted[1024];
        VerbaLinea lifted_line = {lifted, EMBED_SIZEOF(lifted), 0ULL};
        if (work->stuck[key])
        {
            command_line_message_put(
                &(MessageCfg){.id = "validate-report.still-stops-check-ceiling",
                              .out = &lifted_line,
                              .number_names = (const char *const[]){"stuck_at"},
                              .numbers = (const unsigned long long[]){(unsigned long long)(work->stuck_at[key])},
                              .number_count = 1u});
        }
        else if (still)
        {
            mmgr_line_put(&lifted_line, command_line_message("validate-report.still-stops-check-once"));
        }
        else
        {
            work->lifted[key] = 1;
            char setting[VALIDATE_REPORT_SETTING];
            VerbaLinea setting_line = {setting, EMBED_SIZEOF(setting), 0ULL};
            EMBED_CALL(report_setting, ValidateReportCtx, .work = work, .out = &setting_line, .key = key);
            (void)mmgr_line_finish(&setting_line);
            command_line_message_put(&(MessageCfg){.id = "validate-report.passes-at",
                                                   .out = &lifted_line,
                                                   .names = (const char *const[]){"setting"},
                                                   .values = (const char *const[]){setting},
                                                   .count = 1u});
        }
        mmgr_line_finish(&lifted_line);
        const char *const text = first->text + message->text;
        const TextLine bounds =
            EMBED_CALL(platform_text_at.line_at, TextAtCfg, .text = text, .at = 0ULL, .size = message->text_size);
        unsigned long long first_line = bounds.stop;
        first_line -= bounds.stop - bounds.cut;
        char msg_buf[8192];
        VerbaLinea msg = {msg_buf, EMBED_SIZEOF(msg_buf), 0ULL};
        command_line_message_put(&(MessageCfg){.id = "validate-report.stopped-check-here",
                                               .out = &msg,
                                               .names = (const char *const[]){"name", "about"},
                                               .values = (const char *const[]){stopping->name, stopping->about},
                                               .count = 2u});
        mmgr_line_put_n(&msg, text, first_line);
        const CliFinding finding = {
            message->line, message->col, message->end_line, message->end_col, still ? 1u : 3u, "barrier", barrier,
            0ULL,          0ULL};
        EMBED_CALL(cli_validate_length_internal.finding_append, CliValidateLengthCtx, .work = work, .finding = &finding,
                   .message_text = msg_buf, .length = msg.at, .lifted = lifted);
    }
}

// the mathematics a message of the types the audit specifies better goes taken out, the audit naming the gap with what
// fills it
static void report_repeats(CliValidateWorkState *work)
{
    const CliProverMessages *const last = &work->last;
    const Json *const json = &work->json;
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < work->finding_count; at += 1u)
    {
        const CliFinding *const finding = &work->findings[at];
        int repeated = 0;
        for (unsigned int now = 0u;
             !repeated && (cellul.eq(&(CatenaFinitaCfg){.src = finding->type, .other = "math", .cap = POOL_BYTES})) &&
             (now < last->count);
             now += 1u)
        {
            const CliProverMessage *const message = &last->message[now];
            repeated = (message->line == finding->line) && (message->col == finding->col) &&
                       EMBED_CALL(cli_validate_json_internal.in_array, CliValidateJsonCtx, .work = work, .json = json,
                                  .array = work->tool.repeats, .text = last->text + message->type,
                                  .length = message->type_size);
        }
        if (!repeated)
        {
            work->findings[count] = *finding;
            count += 1u;
        }
    }
    work->finding_count = count;
}

// the findings in the order of their places, as a stable sort orders them, from `from` to `to`. The merge goes through
// `sorting`, a cell of as many findings as there are
static void report_sort(const ValidateReportCtx *args)
{
    if (args->to - args->from < 2u)
    {
        return;
    }
    const unsigned int middle = args->from + ((args->to - args->from) / 2u);
    EMBED_CALL(report_sort, ValidateReportCtx, .work = args->work, .from = args->from, .to = middle,
               .sorting = args->sorting);
    EMBED_CALL(report_sort, ValidateReportCtx, .work = args->work, .from = middle, .to = args->to,
               .sorting = args->sorting);
    CliFinding *const found = args->work->findings;
    CliFinding *const sorting = args->sorting;
    unsigned int left = args->from;
    unsigned int right = middle;
    for (unsigned int at = args->from; at < args->to; at += 1u)
    {
        const int take_right =
            (right < args->to) && ((left == middle) || (found[right].line < found[left].line) ||
                                   ((found[right].line == found[left].line) && (found[right].col < found[left].col)));
        sorting[at] = take_right ? found[right] : found[left];
        right += take_right ? 1u : 0u;
        left += take_right ? 0u : 1u;
    }
    memor.cpy(&(MemoriaCfg){.dst = found + args->from,
                            .src = sorting + args->from,
                            .bytes = (args->to - args->from) * EMBED_SIZEOF(found[0])});
}

// a count in its sentence, from the catalog ID `one` where it is 1 and `many` otherwise. A "; " goes before it where
// the verdict reports something
EMBED_INLINE void report_on_count(const ValidateReportCtx *args)
{
    mmgr_line_put(args->out, (args->out->at > 0ULL) ? "; " : "");
    command_line_message_put(&(MessageCfg){.id = (args->count == 1ULL) ? args->one : args->many,
                                           .out = args->out,
                                           .number_names = (const char *const[]){"count"},
                                           .numbers = (const unsigned long long[]){args->count},
                                           .number_count = 1u});
}

// A raised barrier: its name, and its key in the barriers of the tool
typedef struct
{
    const char *name;
    unsigned int key;
} ValidateRaised;

// the order of two raised barriers, by name: below 0, 0 or above 0
static int report_raised_order(const void *left, const void *right)
{
    const ValidateRaised *const one = (const ValidateRaised *)left;
    const ValidateRaised *const other = (const ValidateRaised *)right;
    return EMBED_CALL(text_size_one.order, TextSizeOneCfg, .one = one->name, .other_pointer = other->name);
}

// the verdict: whether the check ran out of time or passes, the errors, and the places that a limit stops. Also the
// lifted limits, the file's own changed settings, and the theorems that rest on axioms past the trusted ones
EMBED_INLINE void report_verdict(const ValidateReportCtx *args)
{
    const Tool *const tool = &args->work->tool;
    const Json *const json = &args->work->json;
    if (args->work->late)
    {
        command_line_message_put(
            &(MessageCfg){.id = "validate-report.check-ran-past-seconds",
                          .out = args->out,
                          .number_names = (const char *const[]){"patience"},
                          .numbers = (const unsigned long long[]){(unsigned long long)(tool->patience)},
                          .number_count = 1u});
    }
    else if (args->passed && (args->work->theorem_count == 0u))
    {
        mmgr_line_put(args->out, command_line_message("validate-report.checks"));
    }
    else if (args->passed)
    {
        command_line_message_put(
            &(MessageCfg){.id = "validate-report.theorems-check",
                          .out = args->out,
                          .number_names = (const char *const[]){"theorem_count"},
                          .numbers = (const unsigned long long[]){(unsigned long long)(args->work->theorem_count)},
                          .number_count = 1u});
    }
    if (args->math > 0ULL)
    {
        EMBED_CALL(report_on_count, ValidateReportCtx, .work = args->work, .out = args->out, .count = args->math,
                   .one = "validate-report.math-error", .many = "validate-report.math-errors");
    }
    if (args->blocked > 0ULL)
    {
        EMBED_CALL(report_on_count, ValidateReportCtx, .work = args->work, .out = args->out, .count = args->blocked,
                   .one = "validate-report.limit-place", .many = "validate-report.limit-places");
    }
    // the raised barriers, collected and then sorted once by name
    ValidateRaised raised[CLI_VALIDATE_BARRIERS];
    ValidateRaised room[CLI_VALIDATE_BARRIERS];
    unsigned int lifted = 0u;
    for (unsigned int key = 0u; key < tool->barrier_count; key += 1u)
    {
        if (args->work->lifted[key])
        {
            raised[lifted] = (ValidateRaised){tool->barriers[key].name, key};
            lifted += 1u;
        }
    }
    (void)memor.sort(&(MemoriaCfg){.dst = raised,
                                   .scratch = room,
                                   .count = lifted,
                                   .bytes = EMBED_SIZEOF(raised[0]),
                                   .order = report_raised_order});
    if (lifted > 0u)
    {
        char settings[VALIDATE_REPORT_SETTING * CLI_VALIDATE_BARRIERS];
        VerbaLinea settings_line = {settings, EMBED_SIZEOF(settings), 0ULL};
        for (unsigned int at = 0u; at < lifted; at += 1u)
        {
            if (args->work->has_grown[raised[at].key])
            {
                mmgr_line_put(&settings_line, (settings_line.at > 0ULL) ? ", " : "");
                EMBED_CALL(report_setting, ValidateReportCtx, .work = args->work, .out = &settings_line,
                           .key = raised[at].key);
            }
        }
        (void)mmgr_line_finish(&settings_line);
        mmgr_line_put(args->out, (args->out->at > 0ULL) ? "; " : "");
        command_line_message_put(&(MessageCfg){.id = "validate-report.raised-to",
                                               .out = args->out,
                                               .names = (const char *const[]){"settings"},
                                               .values = (const char *const[]){settings},
                                               .count = 1u});
    }
    if (args->work->own_size > 0ULL)
    {
        mmgr_line_put(args->out, (args->out->at > 0ULL) ? "; " : "");
        command_line_message_put(&(MessageCfg){.id = "validate-report.own-settings",
                                               .out = args->out,
                                               .names = (const char *const[]){"settings"},
                                               .values = (const char *const[]){args->work->own},
                                               .sizes = (const unsigned long long[]){args->work->own_size},
                                               .count = 1u});
    }
    if (args->untrusted->at > 0ULL)
    {
        // the trusted axioms as one list, then the sentence that names them and the theorems
        char axioms[ERR_MSG_MAX_LEN];
        VerbaLinea axioms_line = {axioms, EMBED_SIZEOF(axioms), 0ULL};
        for (unsigned int index = 0u;
             EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                        .array = tool->trusted, .index = index) != JSON_NONE;
             index += 1u)
        {
            const char *const axiom =
                EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                           .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                              .array = tool->trusted, .index = index),
                           .length_pointer = EMBED_NULL);
            mmgr_line_put(&axioms_line, (index > 0u) ? ", " : "");
            mmgr_line_put(&axioms_line, axiom);
        }
        (void)mmgr_line_finish(&axioms_line);
        mmgr_line_put(args->out, (args->out->at > 0ULL) ? "; " : "");
        command_line_message_put(
            &(MessageCfg){.id = "validate-report.untrusted-axioms",
                          .out = args->out,
                          .names = (const char *const[]){"theorems", "axioms"},
                          .values = (const char *const[]){args->untrusted->out, axioms},
                          .sizes = (const unsigned long long[]){args->untrusted->at, MESSAGE_WHOLE},
                          .count = 2u});
    }
}

// a finding written as `{"line", "col", "end_line", "end_col", "severity", "type", "barrier", "message", "lifted"}`
EMBED_INLINE void report_finding_write(const ValidateReportCtx *args)
{
    VerbaLinea *out = args->out;
    static const char *const keys[4] = {"{\"line\":", ",\"col\":", ",\"end_line\":", ",\"end_col\":"};
    const unsigned int positions[4] = {args->finding->line, args->finding->col, args->finding->end_line,
                                       args->finding->end_col};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        mmgr_line_put(out, keys[at]);
        mmgr_line_decimal(out, positions[at], 1u);
    }
    mmgr_line_put(out, ",\"severity\":");
    mmgr_line_decimal(out, args->finding->severity, 1u);
    mmgr_line_put(out, ",\"type\":");
    EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = out, .text = args->finding->type,
               .length = cellul.len(&(CatenaFinitaCfg){.src = args->finding->type, .cap = POOL_BYTES}));
    mmgr_line_put(out, ",\"barrier\":");
    if (args->finding->barrier < 0)
    {
        mmgr_line_put(out, "null");
    }
    else
    {
        const char *const name = args->work->tool.barriers[args->finding->barrier].name;
        EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = out, .text = name,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES}));
    }
    const char *const message = args->work->finding_text + args->finding->message;
    mmgr_line_put(out, ",\"message\":");
    EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = out, .text = message,
               .length = cellul.len(&(CatenaFinitaCfg){.src = message, .cap = POOL_BYTES}));
    mmgr_line_put(out, ",\"lifted\":");
    if (args->finding->lifted == CLI_VALIDATE_NONE)
    {
        mmgr_line_put(out, "null");
    }
    else
    {
        const char *const lifted = args->work->finding_text + args->finding->lifted;
        EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = out, .text = lifted,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = lifted, .cap = POOL_BYTES}));
    }
    mmgr_line_ch(out, '}');
}

// What one call of cli_validate_report works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    char verdict[1u << 18u];
} CliValidateReportCell;

// cli_validate_report, working in `cell`
static void cli_validate_report_with(const CliValidateProjectCtx *args, CliValidateReportCell *cell)
{
    char untrusted_text[1u << 16u];
    VerbaLinea untrusted = {untrusted_text, EMBED_SIZEOF(untrusted_text), 0ULL};
    report_barriers(args->work);
    // the axiom answers in a cell of the call, one at most for each of the last check's messages
    const unsigned long long counted = (args->work->last.count != 0u) ? args->work->last.count : 1u;
    CliAxioms *const axioms = g_platform_guard->temporary_buf_alloc(counted * EMBED_SIZEOF(CliAxioms), g_plugins_owner);
    if (axioms == EMBED_NULL)
    {
        return;
    }
    const unsigned int answers =
        cli_validate_mathematics(&(CliValidateAnswersCtx){.work = args->work, .axioms = axioms});
    cli_validate_flags_in(args->work);
    if (args->work->tool.audited)
    {
        report_repeats(args->work);
        EMBED_CALL(cli_validate_answers_internal.axioms_report, CliValidateAnswersCtx, .work = args->work,
                   .answers = answers, .untrusted = &untrusted, .axioms = axioms);
    }
    g_platform_guard->buf_release(axioms, g_plugins_owner);
    // the findings as the sort merges them, in a cell of this call sized to their count
    CliFinding *const sorting =
        (args->work->finding_count != 0u)
            ? g_platform_guard->temporary_buf_alloc(
                  (unsigned long long)args->work->finding_count * EMBED_SIZEOF(CliFinding), g_plugins_owner)
            : EMBED_NULL;
    if (sorting != EMBED_NULL)
    {
        EMBED_CALL(report_sort, ValidateReportCtx, .work = args->work, .from = 0u, .to = args->work->finding_count,
                   .sorting = sorting);
    }
    g_platform_guard->buf_release(sorting, g_plugins_owner);
    unsigned long long math = 0ULL;
    unsigned long long blocked = 0ULL;
    unsigned long long gaps = 0ULL;
    for (unsigned int at = 0u; at < args->work->finding_count; at += 1u)
    {
        const CliFinding *const finding = &args->work->findings[at];
        const int error = (finding->severity == 1u);
        math += (error && (cellul.eq(&(CatenaFinitaCfg){.src = finding->type, .other = "math", .cap = POOL_BYTES})))
                    ? 1ULL
                    : 0ULL;
        blocked +=
            (error && (cellul.eq(&(CatenaFinitaCfg){.src = finding->type, .other = "barrier", .cap = POOL_BYTES})))
                ? 1ULL
                : 0ULL;
        gaps += (error && ((cellul.eq(&(CatenaFinitaCfg){.src = finding->type, .other = "flag", .cap = POOL_BYTES})) ||
                           (cellul.eq(&(CatenaFinitaCfg){.src = finding->type, .other = "axiom", .cap = POOL_BYTES}))))
                    ? 1ULL
                    : 0ULL;
    }
    const int passed = !args->work->late && (math == 0ULL) && (blocked == 0ULL) && (gaps == 0ULL);
    VerbaLinea verdict = {cell->verdict, EMBED_SIZEOF(cell->verdict), 0ULL};
    EMBED_CALL(report_verdict, ValidateReportCtx, .work = args->work, .out = &verdict, .passed = passed, .math = math,
               .blocked = blocked, .untrusted = &untrusted);
    const char *const name = args->work->tool.name;
    mmgr_line_put(args->report, "{\"tool\":");
    EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = args->report, .text = name,
               .length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES}));
    mmgr_line_put(args->report, ",\"file\":");
    EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = args->report, .text = args->path,
               .length = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}));
    mmgr_line_put(args->report, ",\"project\":");
    if (args->project == EMBED_NULL)
    {
        mmgr_line_put(args->report, "null");
    }
    else
    {
        EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = args->report, .text = args->project,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = args->project, .cap = POOL_BYTES}));
    }
    mmgr_line_put(args->report, passed ? ",\"passes\":true,\"verdict\":" : ",\"passes\":false,\"verdict\":");
    EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = args->report, .text = verdict.out,
               .length = verdict.at);
    mmgr_line_put(args->report, ",\"checks\":[");
    mmgr_line_put_n(args->report, args->work->checks, args->work->checks_size);
    mmgr_line_put(args->report, "],\"findings\":[");
    for (unsigned int at = 0u; at < args->work->finding_count; at += 1u)
    {
        mmgr_line_put(args->report, (at > 0u) ? "," : "");
        EMBED_CALL(report_finding_write, ValidateReportCtx, .work = args->work, .finding = &args->work->findings[at],
                   .out = args->report);
    }
    mmgr_line_put(args->report, "]}");
}

void cli_validate_report(const CliValidateProjectCtx *args)
{
    CliValidateReportCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_plugins_owner);
    if (cell == EMBED_NULL)
    {
        return;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    cli_validate_report_with(args, cell);
    g_platform_guard->buf_release(cell, g_plugins_owner);
}
