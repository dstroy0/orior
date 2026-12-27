// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// view_keys.c: the calls of view_keys.h, with the steps that only they take
#include "view_keys.h"
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/develop/editor/view.h"
#include "../../../../includes/develop/servers/servers_internal.h"
#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/program/plugins/plugins.h"
#include "../../../../includes/text/edits.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/regexp/regexp.h"
#include "../../../../includes/text/text.h"
#include "../preview/preview.h"
#include "../remote/remote_views.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "document_internal.h"
#include "editorconfig.h"
#include "embed_types.h"
#include "pages.h"
#include "view_edits.h"
#include "view_pairs.h"
#include "view_rows.h"
#include "view_sort.h"
#include "view_types.h"
#include "view_units.h"
#include "vim.h"

// The names of the menus' commands that view_command_run takes, in byte order for a binary search. Each name here has
// its branch there, and each branch there has its name here
static const char *const s_view_commands[] = {"all-occurrences",
                                              "bracket",
                                              "comment",
                                              "copy",
                                              "copy-line-down",
                                              "copy-line-up",
                                              "cursor-above",
                                              "cursor-below",
                                              "cut",
                                              "delete-line",
                                              "delete-word-end",
                                              "delete-word-start",
                                              "expand-line-selection",
                                              "expand-selection",
                                              "fill-paragraph",
                                              "find",
                                              "fold",
                                              "fold-all",
                                              "indent-line",
                                              "insert-line-above",
                                              "insert-line-below",
                                              "join-lines",
                                              "lower-case",
                                              "move-line-down",
                                              "move-line-up",
                                              "next-match",
                                              "next-occurrence",
                                              "outdent-line",
                                              "paste",
                                              "previous-match",
                                              "redo",
                                              "replace",
                                              "replace-all",
                                              "replace-one",
                                              "scroll-line-down",
                                              "scroll-line-up",
                                              "select-all",
                                              "shrink-selection",
                                              "sort-ascending",
                                              "sort-descending",
                                              "title-case",
                                              "undo",
                                              "unfold",
                                              "unfold-all",
                                              "unique-lines",
                                              "upper-case"};

// whether a key's own name is `required`
int view_by_name(const ViewCtx *args)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = args->required, .cap = 64ULL});
}

// whether the name `key` is a command of the view: a binary search of the sorted names
int view_command_listed(const ViewAtCfg *args)
{
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->key, .cap = NAME_MAX_LEN});
    unsigned int low = 0u;
    unsigned int high = (unsigned int)(EMBED_SIZEOF(s_view_commands) / EMBED_SIZEOF(s_view_commands[0]));
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const char *const name = s_view_commands[middle];
        const unsigned long long other = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = NAME_MAX_LEN});
        // the compare reads the shorter name and its terminator, and stops there
        const unsigned long long bound = ((length < other) ? length : other) + 1ULL;
        const unsigned long long differs =
            cellul.diff(&(CatenaFinitaCfg){.src = args->key, .cap = bound, .other = name, .other_cap = bound});
        if (differs == bound)
        {
            return 1;
        }
        if ((unsigned char)args->key[differs] < (unsigned char)name[differs])
        {
            high = middle;
        }
        else
        {
            low = middle + 1u;
        }
    }
    return 0;
}

// a key's name parsed: the modifier keys down into `mod`, `shift` and `alt`, and the key's own name
const char *view_key_read(const ViewCtx *args)
{
    const char *name = args->name;
    int *mod = args->mod_pointer;
    int *shift = args->shift_pointer;
    int *alt = args->alt_pointer;
    *mod = 0;
    *shift = 0;
    *alt = 0;
    for (;;)
    {
        if (memor.cmp(&(MemoriaCfg){.src = name, .other = "Mod+", .bytes = 4u}) == 0)
        {
            *mod = 1;
            name += 4;
        }
        else if (memor.cmp(&(MemoriaCfg){.src = name, .other = "Shift+", .bytes = 6u}) == 0)
        {
            *shift = 1;
            name += 6;
        }
        else if (memor.cmp(&(MemoriaCfg){.src = name, .other = "Alt+", .bytes = 4u}) == 0)
        {
            *alt = 1;
            name += 4;
        }
        else if (memor.cmp(&(MemoriaCfg){.src = name, .other = "Ctrl+", .bytes = 5u}) == 0)
        {
            *mod = 1;
            name += 5;
        }
        else
        {
            return name;
        }
    }
}

// Whether the input `input` runs at each cursor of the view where it holds more than one, as VS Code runs it. That is
// text typed, and a key that moves a cursor or edits at it. Find's bar takes its keys at the view's own cursor alone
int view_input_each(const ViewCtx *args)
{
    if (args->view_read->find_open && args->view_read->find_focus)
    {
        return 0;
    }
    if (args->input->type == VIEW_TEXT)
    {
        return 1;
    }
    if (args->input->type != EDITOR_VIEW_KEY)
    {
        return 0;
    }
    int mod = 0;
    int shift = 0;
    int alt = 0;
    const char *const name = EMBED_CALL(view_key_read, ViewCtx, .name = args->input->name, .mod_pointer = &mod,
                                        .shift_pointer = &shift, .alt_pointer = &alt);
    const int across = EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Left") ||
                       EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Right") ||
                       EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Home") ||
                       EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "End") ||
                       EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Backspace") ||
                       EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Delete");
    const int down = EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Up") ||
                     EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Down") ||
                     EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "PageUp") ||
                     EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "PageDown");
    const int line = EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Enter") ||
                     EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Tab");
    return !alt && (across || (down && !mod) || (line && !mod && !shift));
}
