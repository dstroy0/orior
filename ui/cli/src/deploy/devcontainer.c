// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// devcontainer.c: a description's JSON made plain, the description found in the tree, and the container's name
#include "devcontainer.h"
#include "../command_line/callback_cfg.h"
#include "../text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"

typedef struct
{
    char character;
} DevcontainerCtx;

// whether a byte is one of ASCII's spaces
EMBED_INLINE int cli_is_space(const DevcontainerCtx *args)
{
    return (args->character == ' ') || ((args->character >= '\t') && (args->character <= '\r'));
}

void cli_plain_json(const CliDevcontainerTextCfg *args)
{
    unsigned long long at = 0ULL;
    int in_string = 0;
    while (at < args->size)
    {
        const char character = args->text[at];
        if (in_string)
        {
            mmgr_line_ch(args->plain, character);
            if ((character == '\\') && ((at + 1ULL) < args->size))
            {
                mmgr_line_ch(args->plain, args->text[at + 1u]);
                at += 2ULL;
                continue;
            }
            in_string = character != '"';
            at += 1ULL;
        }
        else if (character == '"')
        {
            in_string = 1;
            mmgr_line_ch(args->plain, character);
            at += 1ULL;
        }
        else if ((character == '/') && ((at + 1ULL) < args->size) && (args->text[at + 1u] == '/'))
        {
            at = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = args->text, .at = at,
                            .size = args->size, .set = "\n");
        }
        else if ((character == '/') && ((at + 1ULL) < args->size) && (args->text[at + 1u] == '*'))
        {
            at += 2ULL;
            const unsigned long long closed =
                EMBED_CALL(cli_text_at_size_first.to_pair, CliTextAtSizeFirstCfg, .text = args->text, .at = at,
                           .size = args->size, .first = '*', .second = '/');
            if (closed < args->size)
            {
                at = closed;
            }
            else if (at <= (args->size - 1ULL))
            {
                at = args->size - 1ULL;
            }
            at += 2ULL;
        }
        else if (character == ',')
        {
            unsigned long long next = at + 1ULL;
            while ((next < args->size) && EMBED_CALL(cli_is_space, DevcontainerCtx, .character = args->text[next]))
            {
                next += 1ULL;
            }
            if ((next >= args->size) || ((args->text[next] != ']') && (args->text[next] != '}')))
            {
                mmgr_line_ch(args->plain, character);
            }
            at += 1ULL;
        }
        else
        {
            mmgr_line_ch(args->plain, character);
            at += 1ULL;
        }
    }
}

// The folders under `.devcontainer` looked through for a description: the folder, and the least path of one found
typedef struct
{
    const char *folder;
    char min[CLI_PATH_MAX_LEN];
    int found;
} CliDescriptionFound;

static void cli_description_each(const CliEachNameIsFolderCfg *args)
{
    CliDescriptionFound *const found = (CliDescriptionFound *)args->context;
    char path[CLI_PATH_MAX_LEN];
    VerbaLinea line = {path, sizeof(path), 0ULL};
    mmgr_line_put(&line, found->folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, args->name);
    mmgr_line_put(&line, "/devcontainer.json");
    if (!args->is_folder || (mmgr_line_finish(&line) == 0ULL) ||
        !EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = path))
    {
        return;
    }
    if (!found->found ||
        (EMBED_CALL(cli_text_size_one.order, CliTextSizeOneCfg, .one = path, .other_pointer = found->min) < 0))
    {
        memor.cpy(&(MemoriaCfg){.dst = found->min,
                                .src = path,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = CLI_POOL_BYTES}) + 1u});
        found->found = 1;
    }
}

int cli_devcontainer_find(const CliDevcontainerCfg *args)
{
    static const char *const s_named[2] = {"/.devcontainer/devcontainer.json", "/.devcontainer.json"};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        VerbaLinea line = {args->file, CLI_PATH_MAX_LEN, 0ULL};
        mmgr_line_put(&line, args->root);
        mmgr_line_put(&line, s_named[at]);
        if ((mmgr_line_finish(&line) != 0ULL) &&
            EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = args->file))
        {
            return 1;
        }
    }
    CliDescriptionFound found_read;
    VerbaLinea line = {args->file, CLI_PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->root);
    mmgr_line_put(&line, "/.devcontainer");
    if (mmgr_line_finish(&line) == 0ULL)
    {
        return 0;
    }
    found_read.folder = args->file;
    found_read.found = 0;
    EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = args->file,
               .each = cli_description_each, .context_bytess = &found_read);
    if (found_read.found)
    {
        memor.cpy(
            &(MemoriaCfg){.dst = args->file,
                          .src = found_read.min,
                          .bytes = cellul.len(&(CatenaFinitaCfg){.src = found_read.min, .cap = CLI_POOL_BYTES}) + 1u});
    }
    return found_read.found;
}

void cli_devcontainer_name(const CliDevcontainerRootNameCfg *args)
{
    // the tree's folder: its path's last part, the separators after it left off
    const char *end = args->root + cellul.len(&(CatenaFinitaCfg){.src = args->root, .cap = CLI_POOL_BYTES});
    end = args->root + EMBED_CALL(cli_text_at_size_classes.back_end, CliTextAtSizeClassesCfg, .text = args->root,
                                  .at = (unsigned long long)(end - args->root), .set = "/\\");
    const char *base = end;
    base = args->root + EMBED_CALL(cli_text_at_size_classes.back_any, CliTextAtSizeClassesCfg, .text = args->root,
                                   .at = (unsigned long long)(base - args->root), .set = "/\\");
    // a last part that is the top of a drive names no folder
    base += ((base < end) && (end - base == 2) && (EMBED_CALL(cli_path_internal.top, CliPathCtx, .path = base) >= 2ULL))
                ? 2
                : 0;
    // Each character goes in lower case where docker takes it in a name. Each other character becomes a '-', one for
    // each character past ASCII. The name keeps no '-' at either end
    char docker_name[CLI_PATH_MAX_LEN];
    unsigned long long length = 0ULL;
    {
        const char *at = base;
        while ((at < end) && (length + 1ULL < sizeof(docker_name)))
        {
            const unsigned char byte = (unsigned char)at[0];
            if ((byte >= 0x80u) && (byte < 0xc0u))
            {
                at += 1;
                continue;
            }
            // Explicit cast reads the byte as its code point
            const char lower = (char)ascii.lower(&(AsciiCfg){.byte = (embed_u8)byte});
            // Explicit cast reads the byte as its code point
            const int reserved = (ascii.in(&(AsciiCfg){.type = MMGR_ASCII_LOWER, .byte = (embed_u8)lower})) ||
                                 (ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)lower})) ||
                                 (lower == '-') || (lower == '_');
            docker_name[length] = reserved ? lower : '-';
            length += 1ULL;
            at += 1;
        }
    }
    unsigned long long from = 0ULL;
    from = EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg, .text = docker_name, .at = from,
                      .size = length, .set = "-");
    length = (from + EMBED_CALL(cli_text_at_size_classes.back_end, CliTextAtSizeClassesCfg, .text = docker_name + from,
                                .at = length - from, .set = "-"));
    // FNV-1a over the path's bytes: the same tree gets the same name again from one run to the next
    unsigned long long hash = 0xcbf29ce484222325ULL;
    for (const char *at = args->root; at[0] != '\0'; at += 1)
    {
        hash = (hash ^ (unsigned char)at[0]) * 0x100000001b3ULL;
    }
    VerbaLinea line = {args->name, CLI_PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, "orior-");
    mmgr_line_put_n(&line, docker_name + from, length - from);
    mmgr_line_ch(&line, '-');
    mmgr_line_hex(&line, hash & 0xffffffffULL, 8u);
    mmgr_line_finish(&line);
}

const char *cli_plan_text(const CliDevcontainerPlanAtCfg *args)
{
    return args->plan->text + args->at;
}
