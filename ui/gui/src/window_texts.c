// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_texts.c: the calls of window_texts.h, with the steps that only they take
#include "window_texts.h"
#include "../../../includes/base/arith/arith.h"
#include "../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../includes/base/pool/pool.h"
#include "../../../includes/develop/debug/debug_pane.h"
#include "../../../includes/develop/editor/document.h"
#include "../../../includes/develop/runner/job_runs.h"
#include "../../../includes/formats/png/png.h"
#include "../../../includes/graphics/font/font_input.h"
#include "../../../includes/network/comms/comms.h"
#include "../../../includes/program/command_line/command_line.h"
#include "../../../includes/program/command_line/command_line_base.h"
#include "../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../includes/program/command_line/reader_menus.h"
#include "../../../includes/program/command_line/saved_setting.h"
#include "../../../includes/program/install/install.h"
#include "../../../includes/program/machine/overseer.h"
#include "../../../includes/program/machine/reach.h"
#include "../../../includes/program/machine/report.h"
#include "../../../includes/program/machine/settings.h"
#include "../../../includes/program/machine/state.h"
#include "../../../includes/program/plugins/plugins.h"
#include "../../../includes/text/json_tree/json_tree.h"
#include "../../../includes/text/messages/messages.h"
#include "../../../includes/text/reply.h"
#include "../../../includes/text/text.h"
#include "../../../includes/window/backdrop.h"
#include "../../../includes/window/controls.h"
#include "../../../includes/window/faces.h"
#include "../../../includes/window/lights.h"
#include "../../../includes/window/pages.h"
#include "../../../includes/window/top_menu.h"
#include "../../../includes/window/window_ground.h"
#include "../../cli/src/builds/builds.h"
#include "../../cli/src/builds/maven.h"
#include "../../cli/src/builds/maven_internal.h"
#include "../../cli/src/code/crumbs.h"
#include "../../cli/src/code/diff_view.h"
#include "../../cli/src/code/forge_comments.h"
#include "../../cli/src/code/git.h"
#include "../../cli/src/code/line_history.h"
#include "../../cli/src/code/merge_view.h"
#include "../../cli/src/code/references.h"
#include "../../cli/src/code/review.h"
#include "../../cli/src/code/review_comments.h"
#include "../../cli/src/command_line/command_job.h"
#include "../../cli/src/command_line/pane_commands.h"
#include "../../cli/src/command_line/view_commands.h"
#include "../../cli/src/command_line/view_opens.h"
#include "../../cli/src/command_line/view_switches.h"
#include "../../cli/src/comms/link.h"
#include "../../cli/src/comms/macro.h"
#include "../../cli/src/comms/sessions.h"
#include "../../cli/src/databases/db_grid.h"
#include "../../cli/src/databases/db_pane.h"
#include "../../cli/src/debug/breakpoints.h"
#include "../../cli/src/debug/profile_pane.h"
#include "../../cli/src/deploy/containers_pane.h"
#include "../../cli/src/editor/bookmarks.h"
#include "../../cli/src/editor/code_page.h"
#include "../../cli/src/editor/definitions.h"
#include "../../cli/src/editor/document_changes.h"
#include "../../cli/src/editor/files.h"
#include "../../cli/src/editor/history.h"
#include "../../cli/src/editor/marks.h"
#include "../../cli/src/editor/view_edits.h"
#include "../../cli/src/editor/view_tidy.h"
#include "../../cli/src/machine/settings_sync.h"
#include "../../cli/src/machine/trust.h"
#include "../../cli/src/notebooks/notebook_cells.h"
#include "../../cli/src/notebooks/notebook_edit.h"
#include "../../cli/src/notebooks/notebook_kernel.h"
#include "../../cli/src/plugins/templates.h"
#include "../../cli/src/preview/latex_export.h"
#include "../../cli/src/preview/preview.h"
#include "../../cli/src/remote/remote_views.h"
#include "../../cli/src/runs/qry.h"
#include "../../cli/src/scripts/scripts.h"
#include "../../cli/src/tests/testing.h"
#include "../../cli/src/toolchains/format.h"
#include "change_peek.h"
#include "changes.h"
#include "comms.h"
#include "crumbs.h"
#include "dbgrid.h"
#include "definitions.h"
#include "diffview.h"
#include "explorer.h"
#include "git.h"
#include "gutter.h"
#include "mergeview.h"
#include "notebook.h"
#include "plugin_panels.h"
#include "preview.h"
#include "printform.h"
#include "quick.h"
#include "reader_bar.h"
#include "reference_peek.h"
#include "reviewview.h"
#include "run.h"
#include "runs.h"
#include "search.h"
#include "structure.h"
#include "window.h"
#include "window_internal.h"

static void window_joined_notice(const GuiWindowCtx *args);

// whether `name` is `key`
int window_is(const GuiWindowCtx *args)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = args->key, .cap = LABEL_MAX_LEN});
}

unsigned int window_words_split(const GuiWindowCtx *args)
{
    VerbaLinea line = {args->value_out, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->name);
    const unsigned long long length = mmgr_line_finish(&line);
    char *const end = args->value_out + length;
    char *word = args->value_out;
    unsigned int count = 0u;
    while ((word < end) && (count < GUI_WINDOW_WORDS))
    {
        // The word lies inside the copy, and the search stops at the copy's end. The call takes the byte found as its
        // offset from the word, which the call may write
        const char *const found = cellul.chr(&(CatenaFinitaCfg){
            .src = word, .cap = (unsigned long long)(end - word), .byte = (unsigned char)args->byte});
        char *const stop = (found != EMBED_NULL) ? (word + (found - word)) : end;
        *stop = '\0';
        if (stop != word)
        {
            args->words_out[count] = word;
            count += 1u;
        }
        word = stop + 1;
    }
    return count;
}

// a notice of the message with the ID `key`, with `name` in its place {name}. The notice is a failure where `on` is 1
static void window_joined_notice(const GuiWindowCtx *args)
{
    char said[ERR_MSG_MAX_LEN + 256u];
    VerbaLinea line = {said, EMBED_SIZEOF(said), 0ULL};
    command_line_message_put(&(MessageCfg){.id = args->key,
                                           .out = &line,
                                           .names = (const char *const[]){"name"},
                                           .values = (const char *const[]){args->name},
                                           .count = 1u});
    (void)mmgr_line_finish(&line);
    notice_post(&(NoticesCfg){.text = said, .failed = args->on});
}

// a notice of the failure with the message ID `key`, with why, `name`, in its place {name}
void window_failed_notice(const GuiWindowCtx *args)
{
    EMBED_CALL(window_joined_notice, GuiWindowCtx, .key = args->key, .name = args->name, .on = 1);
}

// whether `name` is among `count` names
int window_name_among(const GuiWindowCtx *args)
{
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = args->words[at], .cap = LABEL_MAX_LEN}))
        {
            return 1;
        }
    }
    return 0;
}
