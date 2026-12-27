// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// deploy_tar.c: the tar stream that a machine's files go in, written to a file. Each file is a ustar header and its
// bytes, with its mode and the given time. A path longer than a ustar header holds goes in a PAX header before it. Two
// blocks of zeros come after the last file
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/text/messages/messages.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "deploy_internal.h"
#include "memoria_operor/memoria_operor.h"

// the bytes of a tar block
#define CLI_DEPLOY_BLOCK 512u

static const unsigned char s_zeros[2u * CLI_DEPLOY_BLOCK];

typedef struct
{
    unsigned char *field;
    unsigned int width;
    unsigned long long value;
    unsigned int digits;
    unsigned char *header;
    const char *name;
    unsigned long long size;
    unsigned int mode;
    unsigned long long time;
    char type;
    const char *path;
    const void *bytes;
    const CliDeployPair *preserved;
    unsigned int count;
    CliDeployRun *run;
    struct CliDeployWork *work;
} DeployTarCtx;
// `value` written in octal, `digits` of them at the fewest, and a 0 after, into `field` of `width` bytes, cut to it
EMBED_INLINE void tar_octal(const DeployTarCtx *args)
{
    char text[32];
    unsigned int length = 0u;
    unsigned long long left = args->value;
    while ((left > 0u) || (length == 0u))
    {
        text[length] = (char)('0' + (left % 8u));
        length += 1u;
        left /= 8u;
    }
    char written[40];
    const unsigned int padding = (length < args->digits) ? args->digits - length : 0u;
    memor.set(&(MemoriaCfg){.dst = written, .val = '0', .bytes = padding});
    unsigned int at = padding;
    for (unsigned int index = length; index > 0u; index -= 1u)
    {
        written[at] = text[index - 1u];
        at += 1u;
    }
    written[at] = '\0';
    at += 1u;
    memor.cpy(&(MemoriaCfg){.dst = args->field, .src = written, .bytes = (at < args->width) ? at : args->width});
}

// the fields of a ustar header, its checksum filled in, into `header`
EMBED_INLINE void tar_header(const DeployTarCtx *args)
{
    memor.set(&(MemoriaCfg){.dst = args->header, .bytes = CLI_DEPLOY_BLOCK, .val = 0u});
    const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = POOL_BYTES});
    memor.cpy(&(MemoriaCfg){.dst = args->header, .src = args->name, .bytes = (length < 100u) ? length : 100u});
    EMBED_CALL(tar_octal, DeployTarCtx, .work = args->work, .run = args->run, .field = args->header + 100, .width = 8u,
               .value = args->mode, .digits = 7u);
    memor.cpy(&(MemoriaCfg){.dst = args->header + 108, .src = "0000000", .bytes = 8u});
    memor.cpy(&(MemoriaCfg){.dst = args->header + 116, .src = "0000000", .bytes = 8u});
    EMBED_CALL(tar_octal, DeployTarCtx, .work = args->work, .run = args->run, .field = args->header + 124, .width = 12u,
               .value = args->size, .digits = 11u);
    EMBED_CALL(tar_octal, DeployTarCtx, .work = args->work, .run = args->run, .field = args->header + 136, .width = 12u,
               .value = args->time, .digits = 11u);
    memor.set(&(MemoriaCfg){.dst = args->header + 148, .bytes = 8u, .val = (embed_u8)' '});
    args->header[156] = (unsigned char)args->type;
    memor.cpy(&(MemoriaCfg){.dst = args->header + 257, .src = "ustar", .bytes = 6u});
    memor.cpy(&(MemoriaCfg){.dst = args->header + 263, .src = "00", .bytes = 2u});
    unsigned long long sum = 0ULL;
    for (unsigned int at = 0u; at < CLI_DEPLOY_BLOCK; at += 1u)
    {
        sum += args->header[at];
    }
    EMBED_CALL(tar_octal, DeployTarCtx, .work = args->work, .run = args->run, .field = args->header + 148, .width = 8u,
               .value = sum, .digits = 6u);
    args->header[155] = ' ';
}

// `size` bytes added to the tar at `path`, then zeros to the end of their last block: 1, or 0 where they could not be
EMBED_INLINE int tar_append(const DeployTarCtx *args)
{
    const char *path = args->path;
    const void *bytes = args->bytes;
    unsigned long long size = args->size;
    const unsigned long long pad = (CLI_DEPLOY_BLOCK - (size % CLI_DEPLOY_BLOCK)) % CLI_DEPLOY_BLOCK;
    return ((size == 0u) || EMBED_CALL(path_bytes_internal.file_append, PathBytesCtx, .path = path, .bytes = bytes,
                                       .size = size, .fresh = 0)) &&
           ((pad == 0u) || EMBED_CALL(path_bytes_internal.file_append, PathBytesCtx, .path = path, .bytes = s_zeros,
                                      .size = pad, .fresh = 0));
}

// the PAX header that names a long path, written before its file
EMBED_INLINE int tar_pax(const DeployTarCtx *args)
{
    char record[PATH_MAX_LEN + 16u];
    VerbaLinea record_line = {record, EMBED_SIZEOF(record), 0ULL};
    mmgr_line_put(&record_line, " path=");
    mmgr_line_put(&record_line, args->name);
    mmgr_line_ch(&record_line, '\n');
    // the record's length counts the digits that write it
    unsigned long long length = record_line.at;
    for (;;)
    {
        char digits[24];
        VerbaLinea digits_line = {digits, EMBED_SIZEOF(digits), 0ULL};
        mmgr_line_decimal(&digits_line, length, 1u);
        if (digits_line.at + record_line.at == length)
        {
            break;
        }
        length = digits_line.at + record_line.at;
    }
    char pax[PATH_MAX_LEN + 48u];
    VerbaLinea pax_line = {pax, EMBED_SIZEOF(pax), 0ULL};
    mmgr_line_decimal(&pax_line, length, 1u);
    mmgr_line_put_n(&pax_line, record, record_line.at);
    unsigned char header[CLI_DEPLOY_BLOCK];
    EMBED_CALL(tar_header, DeployTarCtx, .work = args->work, .run = args->run, .header = header, .name = "PaxHeader",
               .size = pax_line.at, .mode = 0644u, .time = args->time, .type = 'x');
    return mmgr_line_ok(&pax_line) &&
           EMBED_CALL(tar_append, DeployTarCtx, .work = args->work, .run = args->run, .path = args->path,
                      .bytes = header, .size = EMBED_SIZEOF(header)) &&
           EMBED_CALL(tar_append, DeployTarCtx, .work = args->work, .run = args->run, .path = args->path, .bytes = pax,
                      .size = pax_line.at);
}

// whether `name` is among the paths of `preserved`, sorted by their bytes
EMBED_INLINE int tar_is_preserve(const DeployTarCtx *args)
{
    unsigned int low = 0u;
    unsigned int high = args->count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int order = EMBED_CALL(cli_deploy_left_internal.order, CliDeployLeftCtx, .work = args->work,
                                     .run = args->run, .left = args->preserved[middle].path, .right = args->name);
        if (order == 0)
        {
            return 1;
        }
        low = (order < 0) ? (middle + 1u) : low;
        high = (order < 0) ? high : middle;
    }
    return 0;
}

int cli_deploy_tar(const CliDeployErrMsgPathCtx *args)
{
    const CliDeployRun *const run = args->run;
    if (!EMBED_CALL(path_bytes_internal.file_append, PathBytesCtx, .path = args->path, .bytes = "", .size = 0ULL,
                    .fresh = 1))
    {
        command_line_message_put(&(MessageCfg){.id = "deploy-tar.cannot-write",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"path"},
                                               .values = (const char *const[]){args->path},
                                               .count = 1u});
        return 0;
    }
    for (unsigned int index = 0u; index < run->sents; index += 1u)
    {
        const CliDeploySent *const file = &run->sent[index];
        if (EMBED_CALL(tar_is_preserve, DeployTarCtx, .work = args->work, .run = args->run, .name = file->path,
                       .preserved = args->preserved, .count = args->preserved_count))
        {
            continue;
        }
        char full[(2u * PATH_MAX_LEN) + 2u];
        VerbaLinea full_line = {full, EMBED_SIZEOF(full), 0ULL};
        EMBED_CALL(cli_deploy_out_index_internal.full, CliDeployOutIndexCtx, .work = args->work, .run = args->run,
                   .index = index, .out = &full_line);
        mmgr_line_finish(&full_line);
        unsigned long long size = 0ULL;
        const unsigned char *const bytes = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = full,
                                                      .size_pointer = &size, .owner = g_deploy_owner);
        if (bytes == EMBED_NULL)
        {
            command_line_message_put(&(MessageCfg){.id = "deploy-tar.cannot-read",
                                                   .out = args->err_msg,
                                                   .names = (const char *const[]){"full"},
                                                   .values = (const char *const[]){full},
                                                   .count = 1u});
            return 0;
        }
        unsigned char header[CLI_DEPLOY_BLOCK];
        EMBED_CALL(tar_header, DeployTarCtx, .work = args->work, .run = args->run, .header = header, .name = file->path,
                   .size = size, .mode = file->mode, .time = args->time, .type = '0');
        const int written = ((cellul.len(&(CatenaFinitaCfg){.src = file->path, .cap = POOL_BYTES}) <= 99u) ||
                             EMBED_CALL(tar_pax, DeployTarCtx, .work = args->work, .run = args->run, .path = args->path,
                                        .name = file->path, .time = args->time)) &&
                            EMBED_CALL(tar_append, DeployTarCtx, .work = args->work, .run = args->run,
                                       .path = args->path, .bytes = header, .size = EMBED_SIZEOF(header)) &&
                            EMBED_CALL(tar_append, DeployTarCtx, .work = args->work, .run = args->run,
                                       .path = args->path, .bytes = bytes, .size = size);
        g_platform_guard->buf_release((void *)(embed_word)bytes, g_deploy_owner);
        if (!written)
        {
            command_line_message_put(&(MessageCfg){.id = "deploy-tar.cannot-write",
                                                   .out = args->err_msg,
                                                   .names = (const char *const[]){"path"},
                                                   .values = (const char *const[]){args->path},
                                                   .count = 1u});
            return 0;
        }
    }
    if (!EMBED_CALL(path_bytes_internal.file_append, PathBytesCtx, .path = args->path, .bytes = s_zeros,
                    .size = EMBED_SIZEOF(s_zeros), .fresh = 0))
    {
        command_line_message_put(&(MessageCfg){.id = "deploy-tar.cannot-write",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"path"},
                                               .values = (const char *const[]){args->path},
                                               .count = 1u});
        return 0;
    }
    return 1;
}
