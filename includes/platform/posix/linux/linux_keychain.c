// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// linux_keychain.c: the keychain on Linux, the Secret Service through `secret-tool`, which reads the secret from its
// input (../posix_systems.h)
#include "../../../base/pool/pool.h"
#include "../../../base/system_calls/system_calls.h"
#include "../posix_systems.h"
#include "cellularum_laboro/cellularum_laboro.h"

#if defined(__linux__)

static const char s_keychain_program[] = "keychain.program-linux";

const char *keychain_program(void)
{
    return s_keychain_program;
}

int keychain_store_started(const char *named, const ErrMsgServiceCtx *args, RunResult *run_result, VerbaLinea *err_buf)
{
    char label[PATH_MAX_LEN];
    VerbaLinea label_line = {label, EMBED_SIZEOF(label), 0ULL};
    mmgr_line_put(&label_line, named);
    mmgr_line_ch(&label_line, ' ');
    mmgr_line_put(&label_line, args->account);
    mmgr_line_finish(&label_line);
    const char *const words[9] = {"secret-tool", "store",   "--label",     label,     "service",
                                  named,         "account", args->account, EMBED_NULL};
    return EMBED_CALL(words_internal.run_result_feed, WordsCtx, .words = words, .folder = EMBED_NULL,
                      .settings = EMBED_NULL, .count = 0u, .input = args->secret,
                      .length = cellul.len(&(CatenaFinitaCfg){.src = args->secret, .cap = POOL_BYTES}),
                      .run_result = run_result, .err_msg = err_buf);
}

void keychain_lookup_words(const char **words, const char *named, const char *account)
{
    const char *const lookup[7] = {"secret-tool", "lookup", "service", named, "account", account, EMBED_NULL};
    for (unsigned int at = 0u; at < 7u; at += 1u)
    {
        words[at] = lookup[at];
    }
}

void keychain_clear_words(const char **words, const char *named, const char *account)
{
    const char *const clear[7] = {"secret-tool", "clear", "service", named, "account", account, EMBED_NULL};
    for (unsigned int at = 0u; at < 7u; at += 1u)
    {
        words[at] = clear[at];
    }
}
#endif
