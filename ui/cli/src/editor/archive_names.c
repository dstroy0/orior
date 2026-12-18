// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// archive_names.c: the code page of a zip's names, as orior's state holds it for the zip's file. Each open of the zip
// reads the state, so that every program of orior reads the names the same way
#include "../../../../includes/machine/state.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "archive.h"
#include "code_page.h"

typedef struct
{
    const char *file;
    char *key_out;
} ArchiveNamesCtx;

// the state key of the zip `file` into `key_out`, sized CLI_PATH_MAX_LEN and the key's start: 1 where it fits
EMBED_INLINE int archive_names_key(const ArchiveNamesCtx *args)
{
    VerbaLinea line = {args->key_out, CLI_PATH_MAX_LEN + sizeof(CLI_ARCHIVE_NAMES_KEY), 0ULL};
    mmgr_line_put(&line, CLI_ARCHIVE_NAMES_KEY);
    mmgr_line_put(&line, args->file);
    return mmgr_line_finish(&line) != 0ULL;
}

unsigned int cli_archive_names_page(const CliArchiveNamesCfg *args)
{
    char folder[CLI_PATH_MAX_LEN];
    char key[CLI_PATH_MAX_LEN + sizeof(CLI_ARCHIVE_NAMES_KEY)];
    if (!EMBED_CALL(cli_folder_internal.home_folder, CliFolderCtx, .folder_out = folder) ||
        !EMBED_CALL(archive_names_key, ArchiveNamesCtx, .file = args->file, .key_out = key))
    {
        return 0u;
    }
    CliStateEntries entries =
        cli_state_entries_alloc(&(CliStateEntriesCfg){.folder = folder, .owner = g_cli_editor_owner});
    char word[CLI_CODE_PAGE_WORD_MAX];
    const char *const value = cli_state_entry_value(
        &(CliStateEntryCfg){.entries = &entries, .key = key, .out = word, .capacity = sizeof(word)});
    cli_state_entries_release(&(CliStateEntriesCfg){.entries = &entries});
    if ((value == NULL) || (value[0] == '\0'))
    {
        return 0u;
    }
    // a page that the system no longer has leaves the zip its own reading
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    return cli_code_page_read(&(CliCodePageCfg){.word = word, .err_msg = &err_msg});
}

int cli_archive_names_set(const CliArchiveNamesCfg *args)
{
    char file[CLI_PATH_MAX_LEN];
    char inner[CLI_PATH_MAX_LEN];
    const char *const base = (args->path != NULL) ? args->path : "";
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = base, .cap = CLI_PATH_MAX_LEN});
    const char *const slash = EMBED_CALL(cli_text_byte.last, CliTextByteCfg, .text = base, .length_value = length,
                                         .byte = '/');
    const char *const name = (slash != NULL) ? (slash + 1) : base;
    if (!EMBED_CALL(cli_archive_root.split, CliArchiveRootCfg, .root = args->root, .path = base, .file = file,
                    .inner = inner) ||
        (inner[0] != '\0') || (EMBED_CALL(cli_archive.type_get, CliArchiveCfg, .name = name) != CLI_ARCHIVE_ZIP))
    {
        cli_message_put(&(CliMessageCfg){.id = "archive-path.not-archive",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"path"},
                                         .values = (const char *const[]){base},
                                         .count = 1u});
        return 0;
    }
    const int named = (args->word != NULL) && (args->word[0] != '\0');
    if (named && (cli_code_page_read(&(CliCodePageCfg){.word = args->word, .err_msg = args->err_msg}) == 0u))
    {
        return 0;
    }
    char folder[CLI_PATH_MAX_LEN];
    char key[CLI_PATH_MAX_LEN + sizeof(CLI_ARCHIVE_NAMES_KEY)];
    if (!EMBED_CALL(cli_folder_internal.home_folder, CliFolderCtx, .folder_out = folder) ||
        !EMBED_CALL(archive_names_key, ArchiveNamesCtx, .file = file, .key_out = key))
    {
        return 0;
    }
    return cli_state_value_save(&(CliStateValueCfg){
        .folder = folder, .key = key, .value = named ? args->word : NULL, .err_msg = args->err_msg});
}
