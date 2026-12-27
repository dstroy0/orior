// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// ipp_jobs.c: what a print requests of a printer by IPP. That is its attributes, a printed job, a job's state, and a
// canceled job. Also the printers that a CUPS server shares
#include "../../../../includes/text/messages/messages.h"
#include "ipp.h"

// The request of one call and the answer to it, which the call holds
typedef struct
{
    CliIppMessage request;
    CliIppMessage answer;
} CliIppJobsExchange;

// the id of the next request, an atomic word that any thread steps
static embed_atomic_u32 s_next = {1u};

// the request and the answer, given back once the call reads the answer
static void cli_jobs_let_go(CliIppJobsExchange *exchange)
{
    g_platform_guard->buf_release(exchange->request.group, g_ipp_owner);
    exchange->request = (CliIppMessage){0u, 0u, EMBED_NULL, 0u, 0u, EMBED_NULL, 0u,   0u, EMBED_NULL,
                                        0u, 0u, EMBED_NULL, 0u, 0u, EMBED_NULL, 0ULL, 0};
    g_platform_guard->buf_release(exchange->answer.group, g_ipp_owner);
    exchange->answer = (CliIppMessage){0u, 0u, EMBED_NULL, 0u, 0u, EMBED_NULL, 0u,   0u, EMBED_NULL,
                                       0u, 0u, EMBED_NULL, 0u, 0u, EMBED_NULL, 0ULL, 0};
}

int cli_ipp_status(const CliIppCodeCfg *args)
{
    if (args->code <= 0x00ffu)
    {
        mmgr_line_put(args->err_msg, command_line_message("ipp-jobs.done"));
        return 1;
    }
    static const unsigned int s_codes[15] = {0x0400u, 0x0401u, 0x0402u, 0x0403u, 0x0404u, 0x0406u, 0x0407u, 0x040au,
                                             0x040bu, 0x0500u, 0x0501u, 0x0502u, 0x0503u, 0x0506u, 0x0507u};
    static const char *const s_status_msgs[15] = {
        "the printer did not understand the request",
        "the printer refuses jobs from this machine",
        "the printer requires a user name, and takes jobs only from a user it knows",
        "the printer requires a user name, and takes jobs only from a user it knows",
        "the printer cannot do what was requested now",
        "the printer has no such job or queue",
        "the job is gone",
        "the printer does not take the document's format",
        "the printer does not take a setting the job requested",
        "the printer failed inside",
        "the printer does not do this",
        "the printer does not support this version of IPP",
        "the printer is not taking jobs now",
        "the printer is not accepting jobs",
        "the printer is busy"};
    for (unsigned int at = 0u; at < 15u; at += 1u)
    {
        if (s_codes[at] == args->code)
        {
            mmgr_line_put(args->err_msg, s_status_msgs[at]);
            return 0;
        }
    }
    static const char s_hex[17] = "0123456789ABCDEF";
    char status[5];
    VerbaLinea status_line = {status, EMBED_SIZEOF(status), 0ULL};
    for (unsigned int shift = 16u; shift > 0u; shift -= 4u)
    {
        mmgr_line_ch(&status_line, s_hex[(args->code >> (shift - 4u)) & 0x0fu]);
    }
    (void)mmgr_line_finish(&status_line);
    command_line_message_put(&(MessageCfg){.id = "ipp-jobs.printer-status",
                                           .out = args->err_msg,
                                           .names = (const char *const[]){"status"},
                                           .values = (const char *const[]){status},
                                           .count = 1u});
    return 0;
}

typedef struct
{
    CliIppMessage *request;
    unsigned int code;
    const char *uri;
    int with_uri;
    const unsigned char *document;
    unsigned long long size;
    VerbaLinea *err_msg;
    const CliIppGroup *group;
    const char *name;
    char (*list)[NAME_MAX_LEN];
    int truth;
    CliIppJobsExchange *exchange;
} IppJobsCtx;
// the request begun with the operation group every request opens with, the printer's address in it
EMBED_INLINE void cli_operation(const IppJobsCtx *args)
{
    unsigned int code = args->code;
    char user[NAME_MAX_LEN];
    if (!EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "USERNAME",
                    .value_out = user, .capacity = EMBED_SIZEOF(user)) &&
        !EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "USER", .value_out = user,
                    .capacity = EMBED_SIZEOF(user)))
    {
        memor.cpy(&(MemoriaCfg){.dst = user,
                                .src = "orior",
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = "orior", .cap = POOL_BYTES}) + 1u});
    }
    EMBED_CALL(cli_ipp_message_code.begin, CliIppMessageCodeCfg, .message = args->request, .code = code,
               .request_id = EMBED_ATOMIC_ADD_32(&s_next, 1u));
    EMBED_CALL(cli_ipp_message_tag.group, CliIppMessageTagCfg, .message = args->request, .tag = CLI_IPP_OPERATION);
    EMBED_CALL(cli_ipp_table.attribute, CliIppCfg, .message = args->request, .name = "attributes-charset");
    EMBED_CALL(cli_ipp_message_tag.text, CliIppMessageTagCfg, .message = args->request, .tag = CLI_IPP_CHARSET,
               .text = "utf-8");
    EMBED_CALL(cli_ipp_table.attribute, CliIppCfg, .message = args->request, .name = "attributes-natural-language");
    EMBED_CALL(cli_ipp_message_tag.text, CliIppMessageTagCfg, .message = args->request, .tag = CLI_IPP_LANGUAGE,
               .text = "en");
    if (args->with_uri)
    {
        EMBED_CALL(cli_ipp_table.attribute, CliIppCfg, .message = args->request, .name = "printer-uri");
        EMBED_CALL(cli_ipp_message_tag.text, CliIppMessageTagCfg, .message = args->request, .tag = CLI_IPP_URI,
                   .text = args->uri);
    }
    EMBED_CALL(cli_ipp_table.attribute, CliIppCfg, .message = args->request, .name = "requesting-user-name");
    EMBED_CALL(cli_ipp_message_tag.text, CliIppMessageTagCfg, .message = args->request, .tag = CLI_IPP_NAME,
               .text = user);
}

// the request sent and its answer read, reported where it is no success with the printer's own words after: 1, or 0
EMBED_INLINE int machine_answer(const IppJobsCtx *args)
{
    const char *uri = args->uri;
    const unsigned char *document = args->document;
    unsigned long long size = args->size;
    VerbaLinea *err_msg = args->err_msg;
    if (!EMBED_CALL(cli_ipp_size.exchange, CliIppSizeCfg, .uri = uri, .request = &args->exchange->request,
                    .document = document, .size = size, .answer = &args->exchange->answer, .err_msg = err_msg))
    {
        return 0;
    }
    char words[PATH_MAX_LEN];
    VerbaLinea status = {words, EMBED_SIZEOF(words), 0ULL};
    const int ok =
        EMBED_CALL(cli_ipp_code.status, CliIppCodeCfg, .code = args->exchange->answer.code, .err_msg = &status);
    mmgr_line_finish(&status);
    if (ok)
    {
        return 1;
    }
    mmgr_line_put(err_msg, words);
    char detail[PATH_MAX_LEN];
    if (EMBED_CALL(cli_ipp_name.first_text, CliIppNameCfg, .message_read = &args->exchange->answer,
                   .group = EMBED_CALL(cli_ipp_tag.group_get, CliIppTagCfg, .message_read = &args->exchange->answer,
                                       .tag = CLI_IPP_OPERATION, .after = 0u),
                   .name = "status-message", .out = detail, .capacity = EMBED_SIZEOF(detail)))
    {
        mmgr_line_put(err_msg, ": ");
        mmgr_line_put(err_msg, detail);
    }
    return 0;
}

// each text of an attribute into `list`, sized for CLI_IPP_LISTING: their count
EMBED_INLINE unsigned int cli_texts(const IppJobsCtx *args)
{
    const CliIppGroup *group = args->group;
    const char *name = args->name;
    const CliIppAttribute *const attribute = EMBED_CALL(
        cli_ipp_name.get, CliIppNameCfg, .message_read = &args->exchange->answer, .group = group, .name = name);
    unsigned int count = 0u;
    for (unsigned int at = 0u; (attribute != EMBED_NULL) && (at < attribute->count) && (count < CLI_IPP_LISTING);
         at += 1u)
    {
        count +=
            EMBED_CALL(cli_ipp_message_value.value_text, CliIppMessageValueCfg, .message_read = &args->exchange->answer,
                       .value_ipp_value_pointer = &args->exchange->answer.value[attribute->first + at],
                       .out = args->list[count], .capacity = NAME_MAX_LEN)
                ? 1u
                : 0u;
    }
    return count;
}

int cli_ipp_print(const CliIppSizeErrMsgCfg *args)
{
    // the request of this call and the answer to it
    CliIppJobsExchange record;
    memor.set(&(MemoriaCfg){.dst = &record, .val = 0, .bytes = EMBED_SIZEOF(record)});
    CliIppJobsExchange *const exchange = &record;
    EMBED_CALL(cli_operation, IppJobsCtx, .exchange = exchange, .request = &exchange->request, .code = 0x0002u,
               .uri = args->uri, .with_uri = 1);
    EMBED_CALL(cli_ipp_table.attribute, CliIppCfg, .message = &exchange->request, .name = "job-name");
    EMBED_CALL(cli_ipp_message_tag.text, CliIppMessageTagCfg, .message = &exchange->request, .tag = CLI_IPP_NAME,
               .text = args->job->name);
    EMBED_CALL(cli_ipp_table.attribute, CliIppCfg, .message = &exchange->request, .name = "document-format");
    EMBED_CALL(cli_ipp_message_tag.text, CliIppMessageTagCfg, .message = &exchange->request, .tag = CLI_IPP_MIME,
               .text = args->job->format);
    EMBED_CALL(cli_ipp_message_tag.group, CliIppMessageTagCfg, .message = &exchange->request, .tag = CLI_IPP_JOB);
    EMBED_CALL(cli_ipp_table.attribute, CliIppCfg, .message = &exchange->request, .name = "media");
    EMBED_CALL(cli_ipp_message_tag.text, CliIppMessageTagCfg, .message = &exchange->request, .tag = CLI_IPP_KEYWORD,
               .text = args->job->media);
    EMBED_CALL(cli_ipp_table.attribute, CliIppCfg, .message = &exchange->request, .name = "print-color-mode");
    EMBED_CALL(cli_ipp_message_tag.text, CliIppMessageTagCfg, .message = &exchange->request, .tag = CLI_IPP_KEYWORD,
               .text = args->job->gray ? "monochrome" : "color");
    if (args->job->copies > 1u)
    {
        EMBED_CALL(cli_ipp_table.attribute, CliIppCfg, .message = &exchange->request, .name = "copies");
        // a count of copies is far below what an int represents
        EMBED_CALL(cli_ipp_message_type.number, CliIppMessageTypeCfg, .message = &exchange->request,
                   .type = CLI_IPP_INTEGER, .value = (int)args->job->copies);
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->job->format, .other = "application/pdf", .cap = POOL_BYTES}))
    {
        EMBED_CALL(cli_ipp_table.attribute, CliIppCfg, .message = &exchange->request, .name = "orientation-requested");
        EMBED_CALL(cli_ipp_message_type.number, CliIppMessageTypeCfg, .message = &exchange->request,
                   .type = CLI_IPP_ENUM, .value = args->job->landscape ? 4 : 3);
    }
    const int answered = EMBED_CALL(machine_answer, IppJobsCtx, .exchange = exchange, .uri = args->uri,
                                    .document = args->document, .size = args->size, .err_msg = args->err_msg);
    const int found =
        answered && EMBED_CALL(cli_ipp_name.first_number, CliIppNameCfg, .message_read = &exchange->answer,
                               .group = EMBED_CALL(cli_ipp_tag.group_get, CliIppTagCfg,
                                                   .message_read = &exchange->answer, .tag = CLI_IPP_JOB, .after = 0u),
                               .name = "job-id", .number = args->id_pointer);
    cli_jobs_let_go(exchange);
    if (answered && !found)
    {
        mmgr_line_put(args->err_msg, command_line_message("ipp-jobs.printer-accepted-job-did"));
    }
    return found;
}

int cli_ipp_job_state(const CliIppErrMsgUriCfg *args)
{
    // the request of this call and the answer to it
    CliIppJobsExchange record;
    memor.set(&(MemoriaCfg){.dst = &record, .val = 0, .bytes = EMBED_SIZEOF(record)});
    CliIppJobsExchange *const exchange = &record;
    int *state = args->state;
    EMBED_CALL(cli_operation, IppJobsCtx, .exchange = exchange, .request = &exchange->request, .code = 0x0009u,
               .uri = args->uri, .with_uri = 1);
    EMBED_CALL(cli_ipp_table.attribute, CliIppCfg, .message = &exchange->request, .name = "job-id");
    EMBED_CALL(cli_ipp_message_type.number, CliIppMessageTypeCfg, .message = &exchange->request,
               .type = CLI_IPP_INTEGER, .value = args->id);
    EMBED_CALL(cli_ipp_table.attribute, CliIppCfg, .message = &exchange->request, .name = "requested-attributes");
    EMBED_CALL(cli_ipp_message_tag.text, CliIppMessageTagCfg, .message = &exchange->request, .tag = CLI_IPP_KEYWORD,
               .text = "job-state");
    EMBED_CALL(cli_ipp_message_tag.text, CliIppMessageTagCfg, .message = &exchange->request, .tag = CLI_IPP_KEYWORD,
               .text = "job-state-reasons");
    if (!EMBED_CALL(machine_answer, IppJobsCtx, .exchange = exchange, .uri = args->uri, .document = EMBED_NULL,
                    .size = 0ULL, .err_msg = args->err_msg))
    {
        cli_jobs_let_go(exchange);
        return 0;
    }
    const CliIppGroup *const group = EMBED_CALL(cli_ipp_tag.group_get, CliIppTagCfg, .message_read = &exchange->answer,
                                                .tag = CLI_IPP_JOB, .after = 0u);
    *state = 3;
    EMBED_CALL(cli_ipp_name.first_number, CliIppNameCfg, .message_read = &exchange->answer, .group = group,
               .name = "job-state", .number = state);
    char list_entries[CLI_IPP_LISTING][NAME_MAX_LEN];
    const unsigned int count = EMBED_CALL(cli_texts, IppJobsCtx, .exchange = exchange, .group = group,
                                          .name = "job-state-reasons", .list = list_entries);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mmgr_line_put(args->reasons, (at != 0u) ? ", " : "");
        mmgr_line_put(args->reasons, list_entries[at]);
    }
    cli_jobs_let_go(exchange);
    return 1;
}

int cli_ipp_cancel(const CliIppErrMsgUriCfg *args)
{
    // the request of this call and the answer to it
    CliIppJobsExchange record;
    memor.set(&(MemoriaCfg){.dst = &record, .val = 0, .bytes = EMBED_SIZEOF(record)});
    CliIppJobsExchange *const exchange = &record;
    EMBED_CALL(cli_operation, IppJobsCtx, .exchange = exchange, .request = &exchange->request, .code = 0x0008u,
               .uri = args->uri, .with_uri = 1);
    EMBED_CALL(cli_ipp_table.attribute, CliIppCfg, .message = &exchange->request, .name = "job-id");
    EMBED_CALL(cli_ipp_message_type.number, CliIppMessageTypeCfg, .message = &exchange->request,
               .type = CLI_IPP_INTEGER, .value = args->id);
    const int done = EMBED_CALL(machine_answer, IppJobsCtx, .exchange = exchange, .uri = args->uri,
                                .document = EMBED_NULL, .size = 0ULL, .err_msg = args->err_msg);
    cli_jobs_let_go(exchange);
    return done;
}

int cli_ipp_cups_printers(const CliIppErrMsgHostCfg *args)
{
    // the request of this call and the answer to it
    CliIppJobsExchange record;
    memor.set(&(MemoriaCfg){.dst = &record, .val = 0, .bytes = EMBED_SIZEOF(record)});
    CliIppJobsExchange *const exchange = &record;
    static const char *const s_requested[4] = {"printer-name", "printer-uri-supported", "printer-info",
                                               "printer-make-and-model"};
    char uri[PATH_MAX_LEN];
    VerbaLinea line = {uri, EMBED_SIZEOF(uri), 0ULL};
    mmgr_line_put(&line, "ipp://");
    mmgr_line_put(&line, args->host_read);
    mmgr_line_ch(&line, ':');
    mmgr_line_decimal(&line, args->port_value, 1u);
    mmgr_line_ch(&line, '/');
    mmgr_line_finish(&line);
    EMBED_CALL(cli_operation, IppJobsCtx, .exchange = exchange, .request = &exchange->request, .code = 0x4002u,
               .uri = uri, .with_uri = 0);
    EMBED_CALL(cli_ipp_table.attribute, CliIppCfg, .message = &exchange->request, .name = "requested-attributes");
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        EMBED_CALL(cli_ipp_message_tag.text, CliIppMessageTagCfg, .message = &exchange->request, .tag = CLI_IPP_KEYWORD,
                   .text = s_requested[at]);
    }
    if (!EMBED_CALL(machine_answer, IppJobsCtx, .exchange = exchange, .uri = uri, .document = EMBED_NULL, .size = 0ULL,
                    .err_msg = args->err_msg))
    {
        cli_jobs_let_go(exchange);
        return -1;
    }
    int count = 0;
    for (unsigned int at = 0u; at < exchange->answer.groups; at += 1u)
    {
        const CliIppGroup *const group = &exchange->answer.group[at];
        if ((group->tag != CLI_IPP_PRINTER) || ((unsigned int)count >= args->capacity_u32))
        {
            continue;
        }
        CliIppShared *const one = &args->shared[count];
        if (!EMBED_CALL(cli_ipp_name.first_text, CliIppNameCfg, .message_read = &exchange->answer, .group = group,
                        .name = "printer-name", .out = one->name, .capacity = EMBED_SIZEOF(one->name)))
        {
            continue;
        }
        const CliIppAttribute *const uris =
            EMBED_CALL(cli_ipp_name.get, CliIppNameCfg, .message_read = &exchange->answer, .group = group,
                       .name = "printer-uri-supported");
        int found = 0;
        for (unsigned int each = 0u; !found && (uris != EMBED_NULL) && (each < uris->count); each += 1u)
        {
            found =
                EMBED_CALL(cli_ipp_message_value.value_text, CliIppMessageValueCfg, .message_read = &exchange->answer,
                           .value_ipp_value_pointer = &exchange->answer.value[uris->first + each], .out = one->uri,
                           .capacity = EMBED_SIZEOF(one->uri)) &&
                (cellul.starts(&(CatenaFinitaCfg){.src = one->uri, .other = "ipp://", .cap = POOL_BYTES}));
        }
        if (!found &&
            !EMBED_CALL(cli_ipp_name.first_text, CliIppNameCfg, .message_read = &exchange->answer, .group = group,
                        .name = "printer-uri-supported", .out = one->uri, .capacity = EMBED_SIZEOF(one->uri)))
        {
            continue;
        }
        if (!EMBED_CALL(cli_ipp_name.first_text, CliIppNameCfg, .message_read = &exchange->answer, .group = group,
                        .name = "printer-info", .out = one->about, .capacity = EMBED_SIZEOF(one->about)) ||
            (one->about[0] == '\0'))
        {
            one->about[0] = '\0';
            EMBED_CALL(cli_ipp_name.first_text, CliIppNameCfg, .message_read = &exchange->answer, .group = group,
                       .name = "printer-make-and-model", .out = one->about, .capacity = EMBED_SIZEOF(one->about));
        }
        count += 1;
    }
    cli_jobs_let_go(exchange);
    return count;
}
