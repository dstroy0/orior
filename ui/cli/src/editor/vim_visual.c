// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// vim_visual.c: visual mode and visual line mode. The selection goes from the anchor to the head, both characters
// taken, or their lines whole, and it becomes the view's selection. Also a text object taken as the selection, the ends
// swapped, and the commands that act on the chosen text
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"
#include "vim_internal.h"

void cli_vim_visual_span(const CliVimCtx *args)
{
    CliVimView view_copy;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = g_cli_vim_state.view,
                            .offset = (unsigned long long)(args->at) * sizeof(CliVimView),
                            .dst = &view_copy,
                            .bytes = sizeof(CliVimView)});
    const CliVimView *const view = &view_copy;
    const CliPosition anchor = view->visual_anchor;
    const CliPosition head = view->visual_head;
    const int ahead = (anchor.line < head.line) || ((anchor.line == head.line) && (anchor.col <= head.col));
    const CliPosition first = ahead ? anchor : head;
    const CliPosition second = ahead ? head : anchor;
    unsigned long long length = 0ULL;
    const unsigned short *const units = EMBED_CALL(cli_vim_motions_internal.line, CliVimCtx, .key = args->key,
                                                   .line = second.line, .length_out = &length);
    EMBED_CALL(cli_vim_motions_internal.line_end, CliVimCtx, .units = units);
    if (view->mode == CLI_VIM_LINE)
    {
        *args->span = (CliVimSpan){1, {first.line, 0ULL}, {second.line, length}, 1};
        return;
    }
    *args->span = (CliVimSpan){1, first, {second.line, (second.col + 1ULL < length) ? second.col + 1ULL : length}, 0};
}

void cli_vim_chosen_drawn(const CliVimCtx *args)
{
    CliVimView view_copy;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = g_cli_vim_state.view,
                            .offset = (unsigned long long)(args->at) * sizeof(CliVimView),
                            .dst = &view_copy,
                            .bytes = sizeof(CliVimView)});
    const CliVimView *const view = &view_copy;
    CliVimSpan span;
    EMBED_CALL(cli_vim_commands_internal.visual_span, CliVimCtx, .at = args->at, .key = args->key, .span = &span);
    const int ahead =
        (view->visual_anchor.line < view->visual_head.line) ||
        ((view->visual_anchor.line == view->visual_head.line) && (view->visual_anchor.col <= view->visual_head.col));
    EMBED_CALL(cli_view_vim.place, CliViewVimCfg, .key = args->key, .anchor = ahead ? span.start : span.end,
               .cursor = ahead ? span.end : span.start);
}

void cli_vim_visual_left(const CliVimCtx *args)
{
    EMBED_CALL(cli_vim_internal.mode_set, CliVimCtx, .at = args->at, .mode = CLI_VIM_NORMAL);
    EMBED_CALL(cli_vim_motions_internal.put, CliVimCtx, .at = args->at, .key = args->key, .place = args->place);
}

// p and P over the selection: what it holds goes into the register ", and the register that the command names goes in
// its place. The cursor goes to its start
EMBED_INLINE void visual_pasted(const CliVimCtx *args)
{
    const CliVimSpan *const span = args->span_read;
    const unsigned int name = args->register_name;
    unsigned int at = CLI_VIM_REGISTERS;
    at = ((name == 0u) || (name == '"')) ? CLI_VIM_REGISTER_UNNAMED : at;
    at = (name == '0') ? CLI_VIM_REGISTER_YANKED : at;
    // Explicit cast reads the byte as its code point
    at = ((name < 0x80u) && ascii.in(&(AsciiCfg){.type = MMGR_ASCII_LOWER, .byte = (embed_u8)name}))
             ? CLI_VIM_REGISTER_CHARACTERS + (name - 'a')
             : at;
    // Explicit cast reads the byte as its code point
    at = ((name < 0x80u) && ascii.in(&(AsciiCfg){.type = MMGR_ASCII_UPPER, .byte = (embed_u8)name}))
             ? CLI_VIM_REGISTER_CHARACTERS + (name - 'A')
             : at;
    CliVimPart part = {0};
    if (at < CLI_VIM_REGISTERS)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = g_cli_vim_state.part,
                                                                     .offset = (unsigned long long)at * sizeof(part),
                                                                     .dst = &part,
                                                                     .bytes = sizeof(part)});
    }
    const unsigned long long retained_length = part.length;
    if (retained_length == 0ULL)
    {
        return;
    }
    const unsigned long long bytes =
        EMBED_CALL(cli_view_vim.span_bytes, CliViewVimCfg, .key = args->key, .from = span->start, .to = span->end);
    // the register's text and the selection's, side by side, copied out of the text cell before the store writes it
    char *const cell = g_platform_guard->temporary_buf_alloc(retained_length + bytes + 2ULL, g_cli_vim_owner);
    if (cell == NULL)
    {
        return;
    }
    (void)EMBED_CALL(cli_vim_internal.part_copy, CliVimCtx, .part = at, .bytes_out = cell,
                     .length = retained_length + 1ULL);
    VerbaLinea out = {cell + retained_length, bytes + 1ULL, 0ULL};
    EMBED_CALL(cli_view_vim.span, CliViewVimCfg, .key = args->key, .from = span->start, .to = span->end, .out = &out);
    const unsigned long long chosen = mmgr_line_finish(&out);
    EMBED_CALL(cli_vim_commands_internal.store, CliVimCtx, .register_name = 0u, .text = cell + retained_length,
               .length = chosen, .lines = span->lines, .yanked = 0);
    (void)EMBED_CALL(cli_view_vim.edit, CliViewVimCfg, .key = args->key, .from = span->start, .to = span->end,
                     .text = cell, .length = retained_length, .err_msg = args->err_msg);
    g_platform_guard->buf_release(cell, g_cli_vim_owner);
    EMBED_CALL(cli_vim_motions_internal.put, CliVimCtx, .at = args->at, .key = args->key, .place = span->start);
}

void cli_vim_chosen_run(const CliVimCtx *args)
{
    CliVimView view;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = g_cli_vim_state.view,
                            .offset = (unsigned long long)(args->at) * sizeof(CliVimView),
                            .dst = &view,
                            .bytes = sizeof(CliVimView)});
    const CliVimCommand *const command = args->command;
    if (command->object_type != 0u)
    {
        CliVimSpan object;
        EMBED_CALL(cli_vim_motions_internal.object, CliVimCtx, .key = args->key, .from = view.visual_head,
                   .how = command->object_type, .character = command->object_of, .count = command->count,
                   .counted = command->counted, .span = &object);
        if (!object.found)
        {
            return;
        }
        CliPosition back = object.start;
        const CliPosition head = EMBED_CALL(cli_vim_motions_internal.backward, CliVimCtx, .key = args->key,
                                            .place = object.end, .place_out = &back)
                                     ? back
                                     : object.start;
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = g_cli_vim_state.view,
            .offset = ((unsigned long long)(args->at) * sizeof(CliVimView)) + offsetof(CliVimView, visual_anchor),
            .src = &(CliPosition){(object.start).line, (object.start).col},
            .bytes = sizeof(CliPosition)});
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = g_cli_vim_state.view,
            .offset = ((unsigned long long)(args->at) * sizeof(CliVimView)) + offsetof(CliVimView, visual_head),
            .src = &(CliPosition){head.line, head.col},
            .bytes = sizeof(CliPosition)});
        EMBED_CALL(cli_vim_commands_internal.chosen_drawn, CliVimCtx, .at = args->at, .key = args->key);
        return;
    }
    if (command->name == 'o')
    {
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = g_cli_vim_state.view,
            .offset = ((unsigned long long)(args->at) * sizeof(CliVimView)) + offsetof(CliVimView, visual_anchor),
            .src = &(CliPosition){(view.visual_head).line, (view.visual_head).col},
            .bytes = sizeof(CliPosition)});
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = g_cli_vim_state.view,
            .offset = ((unsigned long long)(args->at) * sizeof(CliVimView)) + offsetof(CliVimView, visual_head),
            .src = &(CliPosition){(view.visual_anchor).line, (view.visual_anchor).col},
            .bytes = sizeof(CliPosition)});
        EMBED_CALL(cli_vim_commands_internal.chosen_drawn, CliVimCtx, .at = args->at, .key = args->key);
        return;
    }
    CliVimSpan span;
    EMBED_CALL(cli_vim_commands_internal.visual_span, CliVimCtx, .at = args->at, .key = args->key, .span = &span);
    unsigned int name = command->name;
    name = (name == 'x') ? 'd' : name;
    name = (name == 's') ? 'c' : name;
    EMBED_CALL(cli_vim_internal.mode_set, CliVimCtx, .at = args->at, .mode = CLI_VIM_NORMAL);
    if ((name == 'd') || (name == 'c') || (name == 'y') || (name == '>') || (name == '<'))
    {
        EMBED_CALL(cli_vim_commands_internal.apply, CliVimCtx, .at = args->at, .key = args->key, .name = name,
                   .span_read = &span, .register_name = command->register_name, .err_msg = args->err_msg);
    }
    else if (name == '~')
    {
        EMBED_CALL(cli_vim_commands_internal.case_turned, CliVimCtx, .key = args->key, .from = span.start,
                   .to = span.end, .err_msg = args->err_msg);
        EMBED_CALL(cli_vim_motions_internal.put, CliVimCtx, .at = args->at, .key = args->key, .place = span.start);
    }
    else if (name == 'J')
    {
        const unsigned long long lines = span.end.line - span.start.line + 1ULL;
        EMBED_CALL(cli_vim_commands_internal.join, CliVimCtx, .at = args->at, .key = args->key, .line = span.start.line,
                   .count = (lines > 2ULL) ? lines : 2ULL, .err_msg = args->err_msg);
    }
    else if ((name == 'p') || (name == 'P'))
    {
        EMBED_CALL(visual_pasted, CliVimCtx, .at = args->at, .key = args->key, .span_read = &span,
                   .register_name = command->register_name, .err_msg = args->err_msg);
    }
}
