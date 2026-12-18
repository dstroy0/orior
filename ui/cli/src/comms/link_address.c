// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// link_address.c: an address of a machine, read and written. Also the programs that run a shell line there, and a line
// that runs there, with what it wrote read back
#include "../../../../includes/machine/net.h"
#include "../../../../includes/runner/runner.h"
#include "../../../../includes/json_tree/json_tree.h"
#include "link.h"
#include "../../../../includes/command_line/cli_internal.h"

#include "../../../../includes/messages/messages.h"
#include "../../../../includes/text/text.h"

void cli_link_quote(const CliLinkTextSizeCfg *args)
{
    mmgr_line_ch(args->out, '\'');
    unsigned long long from = 0ULL;
    for (unsigned long long at = 0ULL; at < args->size; at += 1ULL)
    {
        if (args->text[at] == '\'')
        {
            mmgr_line_put_n(args->out, args->text + from, at - from);
            mmgr_line_put(args->out, "'\\''");
            from = at + 1u;
        }
    }
    mmgr_line_put_n(args->out, args->text + from, args->size - from);
    mmgr_line_ch(args->out, '\'');
}

typedef struct
{
    unsigned int character;
    const char *text;
    unsigned long long *start;
    unsigned long long *size;
    char *field;
    unsigned long long size_value;
} LinkAddressCtx;
// whether a character is white as Rust's char::is_whitespace has it
EMBED_INLINE int address_white(const LinkAddressCtx *args)
{
    return ((args->character >= 0x09u) && (args->character <= 0x0du)) || (args->character == 0x20u) ||
           (args->character == 0x85u) || (args->character == 0xa0u) || (args->character == 0x1680u) ||
           ((args->character >= 0x2000u) && (args->character <= 0x200au)) || (args->character == 0x2028u) ||
           (args->character == 0x2029u) || (args->character == 0x202fu) || (args->character == 0x205fu) ||
           (args->character == 0x3000u);
}

// `text` trimmed of white characters at its two ends, as Rust's str::trim trims it: its start and length
EMBED_INLINE void address_trim(const LinkAddressCtx *args)
{
    const char *text = args->text;
    unsigned long long *start = args->start;
    unsigned long long *size = args->size;
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = CLI_POOL_BYTES});
    unsigned long long begin = 0ULL;
    unsigned int character = 0u;
    while (begin < length)
    {
        const unsigned long long reserved = EMBED_CALL(cli_json_tree_length.lossy_character, CliJsonTreeLengthCfg,
                                                       .text_bytes = (const unsigned char *)text, .length = length,
                                                       .at = begin, .character = &character);
        if (!EMBED_CALL(address_white, LinkAddressCtx, .character = character))
        {
            break;
        }
        begin += reserved;
    }
    unsigned long long end = begin;
    unsigned long long at = begin;
    while (at < length)
    {
        const unsigned long long reserved =
            EMBED_CALL(cli_json_tree_length.lossy_character, CliJsonTreeLengthCfg,
                       .text_bytes = (const unsigned char *)text, .length = length, .at = at, .character = &character);
        at += reserved;
        end = EMBED_CALL(address_white, LinkAddressCtx, .character = character) ? end : at;
    }
    *start = begin;
    *size = end - begin;
}

// `size` bytes of `text` stored as a field of an address: 1, or 0 where they are empty or do not fit
EMBED_INLINE int address_field_set(const LinkAddressCtx *args)
{
    if ((args->size_value == 0u) || (args->size_value >= CLI_PATH_MAX_LEN))
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = args->field, .src = args->text, .bytes = (embed_word)args->size_value});
    args->field[args->size_value] = '\0';
    return 1;
}

int cli_link_address_parse(const CliLinkTextCfg *args)
{
    unsigned long long start = 0ULL;
    unsigned long long size = 0ULL;
    EMBED_CALL(address_trim, LinkAddressCtx, .text = args->text, .start = &start, .size = &size);
    const char *const trimmed = args->text + start;
    const char *const first = memor.chr(&(MemoriaCfg){.src = trimmed, .val = ':', .bytes = (embed_word)size});
    int read = first != NULL;
    if (read)
    {
        const unsigned long long first_size = (unsigned long long)(first - trimmed);
        const int docker =
            (first_size == 6u) && (memor.cmp(&(MemoriaCfg){.src = trimmed, .other = "docker", .bytes = 6u}) == 0);
        const int wsl =
            (first_size == 3u) && (memor.cmp(&(MemoriaCfg){.src = trimmed, .other = "wsl", .bytes = 3u}) == 0);
        const int local =
            (first_size == 5u) && (memor.cmp(&(MemoriaCfg){.src = trimmed, .other = "local", .bytes = 5u}) == 0);
        const char *const rest = first + 1;
        const unsigned long long remainder_size = size - first_size - 1u;
        if (local)
        {
            // this machine has the name `local`, and the rest is the folder on it
            args->address_out->way = CLI_LINK_LOCAL;
            read = EMBED_CALL(address_field_set, LinkAddressCtx, .field = args->address_out->name, .text = trimmed,
                              .size_value = first_size) &&
                   EMBED_CALL(address_field_set, LinkAddressCtx, .field = args->address_out->folder, .text = rest,
                              .size_value = remainder_size);
        }
        else if (docker || wsl)
        {
            const char *const second =
                memor.chr(&(MemoriaCfg){.src = rest, .val = ':', .bytes = (embed_word)remainder_size});
            read = second != NULL;
            if (read)
            {
                args->address_out->way = docker ? CLI_LINK_DOCKER : CLI_LINK_WSL;
                const unsigned long long name_size = (unsigned long long)(second - rest);
                read = EMBED_CALL(address_field_set, LinkAddressCtx, .field = args->address_out->name, .text = rest,
                                  .size_value = name_size) &&
                       EMBED_CALL(address_field_set, LinkAddressCtx, .field = args->address_out->folder,
                                  .text = second + 1, .size_value = remainder_size - name_size - 1u);
            }
        }
        else
        {
            args->address_out->way = CLI_LINK_SSH;
            read = EMBED_CALL(address_field_set, LinkAddressCtx, .field = args->address_out->name, .text = trimmed,
                              .size_value = first_size) &&
                   EMBED_CALL(address_field_set, LinkAddressCtx, .field = args->address_out->folder, .text = rest,
                              .size_value = remainder_size);
        }
    }
    if (!read)
    {
        char address[CLI_PATH_MAX_LEN];
        VerbaLinea address_line = {address, sizeof(address), 0ULL};
        (void)mmgr_line_put_n(&address_line, trimmed, size);
        (void)mmgr_line_finish(&address_line);
        cli_message_put(&(CliMessageCfg){.id = "link.address-not-valid",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"address"},
                                         .values = (const char *const[]){address},
                                         .count = 1u});
    }
    return read;
}

void cli_link_address_text(const CliLinkOutCfg *args)
{
    // the local way's name is `local` already, and it takes no word before it
    static const char *const ways[4] = {"", "docker:", "wsl:", ""};
    mmgr_line_put(args->out, ways[args->address->way]);
    mmgr_line_put(args->out, args->address->name);
    mmgr_line_ch(args->out, ':');
    mmgr_line_put(args->out, args->address->folder);
}

void cli_link_machine(const CliLinkOutCfg *args)
{
    const char *const at = EMBED_CALL(
        cli_text_byte.last, CliTextByteCfg, .text = args->address->name,
        .length_value = cellul.len(&(CatenaFinitaCfg){.src = args->address->name, .cap = CLI_POOL_BYTES}), .byte = '@');
    mmgr_line_put(args->out, ((args->address->way == CLI_LINK_SSH) && (at != NULL)) ? (at + 1) : args->address->name);
}

void cli_link_runs(const CliLinkAddressCfg *args)
{
    CliWords *words = args->words;
    memor.set(&(MemoriaCfg){.dst = words, .val = 0, .bytes = sizeof(*words)});
    if (args->address->way == CLI_LINK_SSH)
    {
        if (!EMBED_CALL(cli_runner_variable.program_words, CliRunnerVariableCfg, .variable = "ORIOR_SSH",
                        .words = words))
        {
            memor.set(&(MemoriaCfg){.dst = words, .val = 0, .bytes = sizeof(*words)});
            EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = words,
                       .word_text = "ssh");
        }
        if (args->terminal)
        {
            EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = words,
                       .word_text = "-tt");
        }
        else
        {
            EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = words,
                       .word_text = "-T");
            EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = words,
                       .word_text = "-o");
            EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = words,
                       .word_text = "BatchMode=yes");
        }
        static const char *const alive[4] = {"-o", "ServerAliveInterval=15", "-o", "ServerAliveCountMax=3"};
        for (unsigned int at = 0u; at < 4u; at += 1u)
        {
            EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = words,
                       .word_text = alive[at]);
        }
        if (args->forward != NULL)
        {
            EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = words,
                       .word_text = "-R");
            EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = words,
                       .word_text = args->forward);
        }
        EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = words,
                   .word_text = args->address->name);
        EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = words,
                   .word_text = args->line);
        return;
    }
    if (args->address->way == CLI_LINK_DOCKER)
    {
        EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = words,
                   .word_text = "docker");
        EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = words,
                   .word_text = "exec");
        EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = words,
                   .word_text = args->terminal ? "-it" : "-i");
        EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = words,
                   .word_text = args->address->name);
    }
    else if (args->address->way == CLI_LINK_WSL)
    {
        EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = words,
                   .word_text = "wsl");
        EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = words,
                   .word_text = "-d");
        EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = words,
                   .word_text = args->address->name);
        EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = words,
                   .word_text = "--");
    }
    EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = words,
               .word_text = "sh");
    EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = words,
               .word_text = "-c");
    EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = words,
               .word_text = args->line);
}

int cli_link_remote_run(const CliLinkSizeCfg *args)
{
    if ((args->address->way == CLI_LINK_SSH) &&
        !EMBED_CALL(cli_net_address.reach, CliNetAddressCfg, .address = args->address->name,
                    .purpose = cli_message("link-address.ssh-command"), .err_msg = args->err_msg))
    {
        return 0;
    }
    CliWords words;
    EMBED_CALL(cli_link_address_table.runs, CliLinkAddressCfg, .address = args->address, .line = args->line,
               .terminal = 0, .words = &words);
    CliRunResult *const run_result = cli_run_result_alloc();
    const int started = !words.full && EMBED_CALL(cli_words_internal.run_result_feed, CliWordsCtx,
                                                  .words = words.word_text, .folder = NULL, .settings = NULL,
                                                  .count = 0u, .input = (args->input != NULL) ? args->input : "",
                                                  .length = (args->input != NULL) ? args->size : 0ULL,
                                                  .run_result = run_result, .err_msg = args->err_msg);
    if (words.full)
    {
        mmgr_line_put(args->err_msg, cli_message("link-address.line-longer-than-impero"));
    }
    const int done = started && (run_result->code == 0);
    if (started && !done)
    {
        unsigned long long start = 0ULL;
        unsigned long long length = 0ULL;
        EMBED_CALL(address_trim, LinkAddressCtx, .text = run_result->err, .start = &start, .size = &length);
        if (length > 0u)
        {
            EMBED_CALL(cli_json_tree_length_out.lossy, CliJsonTreeLengthOutCfg, .out = args->err_msg,
                       .text_bytes = (const unsigned char *)run_result->err + start, .length = length);
        }
        else
        {
            char machine[CLI_PATH_MAX_LEN];
            VerbaLinea machine_line = {machine, sizeof(machine), 0ULL};
            EMBED_CALL(cli_link_out.machine, CliLinkOutCfg, .address = args->address, .out = &machine_line);
            (void)mmgr_line_finish(&machine_line);
            cli_message_put(&(CliMessageCfg){.id = "link.machine-unreachable",
                                             .out = args->err_msg,
                                             .names = (const char *const[]){"machine"},
                                             .values = (const char *const[]){machine},
                                             .count = 1u});
        }
    }
    if (done)
    {
        EMBED_CALL(cli_json_tree_length_out.lossy, CliJsonTreeLengthOutCfg, .out = args->out,
                   .text_bytes = (const unsigned char *)run_result->out, .length = run_result->out_size);
    }
    EMBED_CALL(cli_words_internal.run_result_free, CliWordsCtx, .run_result = run_result);
    return done;
}
