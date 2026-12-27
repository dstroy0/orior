// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_text.c: the text of the file that r2d has open, in the store of the documents and in the view of its key. No
// other file of r2d calls the two
#include "r2d_text.h"

#include "../../includes/develop/editor/document.h"
#include "../../includes/program/command_line/command_line_base.h"

int r2d_text_marks(const char *key, R2dTextMarks *marks)
{
    DocumentMarks stored;
    const int held = document_marks(key, &stored);
    *marks = (R2dTextMarks){.lines = stored.lines, .serial = stored.serial};
    return held;
}

int r2d_text_read(const R2dTextCfg *args)
{
    return EMBED_CALL(document_key.lines_read, DocumentKeyCfg, .key = args->key, .first = args->first,
                      .last = args->last, .out = args->out);
}

int r2d_text_spanned(const R2dTextCfg *args)
{
    return EMBED_CALL(document_key.lines_each, DocumentKeyCfg, .key = args->key, .first = args->first,
                      .last = args->last, .each = args->each, .context = args->context);
}

int r2d_text_whole(const R2dTextCfg *args)
{
    return EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = args->each,
                      .context = args->context);
}

// the input `input` given to the view `key`: 1, or 0 where the view refuses it. No caller says the reason
static int text_input_put(const char *key, const ViewInput *input)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
    return EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = input, .err_msg = &err_msg) != 0;
}

int r2d_text_replaced(const R2dTextCfg *args)
{
    return text_input_put(args->key, &(ViewInput){.type = VIEW_REPLACE,
                                                  .text = args->text,
                                                  .length = args->length,
                                                  .from = args->from,
                                                  .to = args->to,
                                                  .drag = args->drag});
}

int r2d_text_cursor(const R2dTextCfg *args)
{
    return EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = args->key, .cursor = args->cursor);
}

int r2d_text_placed(const R2dTextCfg *args)
{
    return text_input_put(args->key,
                          &(ViewInput){.type = VIEW_POSITION, .row = args->from.line, .column = args->from.col});
}

int r2d_text_stepped(const R2dTextCfg *args)
{
    const ViewInput keyed = {.type = EDITOR_VIEW_KEY, .name = args->name};
    return EMBED_CALL(view_input_table.input, ViewInputCfg, .key = args->key, .input = &keyed,
                      .err_msg = args->err_msg) != 0;
}

int r2d_text_saved(const R2dTextCfg *args)
{
    return EMBED_CALL(view_save_table.save, ViewSaveCfg, .key = args->key, .full = args->path,
                      .err_msg = args->err_msg);
}

int r2d_text_modified(const R2dTextCfg *args)
{
    return EMBED_CALL(view_table.modified, ViewCfg, .key = args->key);
}
