// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// text_file_check.h: a text of a check, from a file in the folder of the check, that changes as a whole. Each text of
// the check ends with a line end
#ifndef TEXT_FILE_CHECK_H
#define TEXT_FILE_CHECK_H
#include "../../../../../includes/base/system_calls/query_internal.h"
#include "../../../../../ui/r2d/r2d_text.h"
#include "../cli/cli_check.h"

// the most bytes of a text of a check
#define TEXT_FILE_BYTES 4096u

static embed_word text_file_length(const char *text)
{
    return EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = TEXT_FILE_BYTES);
}

// the file `name` of the folder `root` written with `text` and opened, its key into `key` of NAME_MAX_LEN bytes
static void text_file_opened(const char *root, const char *name, const char *text, char *key)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = name, .joined = path);
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, EMBED_SIZEOF(why));
    cli_check(
        platform_file_written(path, text, text_file_length(text)) &&
            EMBED_CALL(r2d_text.opened, R2dTextCfg, .root = root, .path = name, .key_out = key, .err_msg = &err_msg),
        "the text of the check opens");
}

// the whole text `key` replaced by `text`
static void text_file_changed(const char *key, const char *text)
{
    R2dTextMarks marks = {.lines = 1ULL};
    // the last line of a text of the check is empty, and thus its start is the end of the text
    cli_check(r2d_text_marks(key, &marks) &&
                  EMBED_CALL(r2d_text.replaced, R2dTextCfg, .key = key, .to = {marks.lines - 1ULL, 0ULL}, .text = text,
                             .length = text_file_length(text)),
              "the text of the check changes");
}

#endif
