// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// vim.c: Vim's state and its entries. The views with Vim's keys are records of one movable cell, in the order of their
// keys, and a binary search finds them. Every text, the registers' and each view's, is a part. Its bytes are a movable
// cell of its own with their size. The call takes it as the part gets a write, and gives it back at the next write or
// as it empties. The call takes the views' and the parts' cells once each, at their max, as Vim begins.
//
// A typed key or character becomes a token, a code point. The keys that no character carries become their chords'
// control bytes. The typed tokens of a command are a part, and the call reads them as a command each time one comes. A
// whole command runs, and the call keeps its keys for `.` where it changes the text.
#include "vim_internal.h"

#include "../text/text.h"

CliVimState g_cli_vim_state;

// each mode's label and its bytes; and the value the setting vim reads as on
static const char *const s_mode_label[4] = {"NORMAL", "INSERT", "VISUAL", "VISUAL LINE"};
static const unsigned long long s_mode_label_bytes[4] = {6ULL, 6ULL, 6ULL, 11ULL};
static const char s_setting_on[] = "true";

// the commands that change the text, which `.` does again, `y` among the operators aside
static const char s_changes[] = "dc><xXDCsSJ~rpPiaIAoO";

// the two cells taken once at their max, where they are not there, with the registers' parts each empty. 1, or 0 where
// the cells cannot meet them, with those taken given back
EMBED_INLINE int vim_begun(const CliVimCtx *args)
{
    (void)args;
    CliVimState *const state = &g_cli_vim_state;
    if (state->part != NULL)
    {
        return 1;
    }
    state->part = g_platform_guard->movable_buf_alloc(CLI_VIM_PARTS * sizeof(CliVimPart), g_cli_vim_owner);
    state->view = g_platform_guard->movable_buf_alloc(CLI_VIM_VIEWS * sizeof(CliVimView), g_cli_vim_owner);
    if ((state->part == NULL) || (state->view == NULL))
    {
        (void)g_platform_guard->movable_buf_release(state->part, g_cli_vim_owner);
        (void)g_platform_guard->movable_buf_release(state->view, g_cli_vim_owner);
        state->part = NULL;
        state->view = NULL;
        return 0;
    }
    const CliVimPart empty = {NULL, 0ULL};
    for (unsigned int at = 0u; at < CLI_VIM_REGISTERS; at += 1u)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = g_cli_vim_state.part,
                                .offset = (unsigned long long)at * sizeof(CliVimPart),
                                .src = &empty,
                                .bytes = sizeof(CliVimPart)});
    }
    state->parts = CLI_VIM_REGISTERS;
    state->views = 0u;
    return 1;
}

int cli_vim_part_put(const CliVimCtx *args)
{
    CliVimPart was;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = g_cli_vim_state.part,
                            .offset = (unsigned long long)(args->part) * sizeof(CliVimPart),
                            .dst = &was,
                            .bytes = sizeof(CliVimPart)});
    // the call takes the text's new cell before it gives the old one back. Thus a refusal leaves the part as it was
    const CarcerMovableEntry *const cell =
        (args->length != 0ULL) ? g_platform_guard->movable_buf_alloc(args->length, g_cli_vim_owner) : NULL;
    if ((args->length != 0ULL) && (cell == NULL))
    {
        return 0;
    }
    if (args->length != 0ULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .src = args->text, .bytes = args->length});
    }
    (void)g_platform_guard->movable_buf_release(was.cell, g_cli_vim_owner);
    const CliVimPart put = {cell, args->length};
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = g_cli_vim_state.part,
                            .offset = (unsigned long long)(args->part) * sizeof(CliVimPart),
                            .src = &put,
                            .bytes = sizeof(CliVimPart)});
    return 1;
}

unsigned long long cli_vim_part_copy(const CliVimCtx *args)
{
    CliVimPart part;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = g_cli_vim_state.part,
                            .offset = (unsigned long long)(args->part) * sizeof(CliVimPart),
                            .dst = &part,
                            .bytes = sizeof(CliVimPart)});
    const unsigned long long copied = (part.length < args->length) ? part.length : args->length - 1ULL;
    if (copied != 0ULL)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = part.cell, .offset = 0ULL, .dst = args->bytes_out, .bytes = copied});
    }
    args->bytes_out[copied] = '\0';
    return copied;
}

char *cli_vim_part_alloc(const CliVimCtx *args)
{
    CliVimPart part;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = g_cli_vim_state.part,
                            .offset = (unsigned long long)(args->part) * sizeof(CliVimPart),
                            .dst = &part,
                            .bytes = sizeof(CliVimPart)});
    char *const copy = g_platform_guard->temporary_buf_alloc(part.length + 1ULL, g_cli_vim_owner);
    if (copy == NULL)
    {
        *args->length_out = 0ULL;
        return NULL;
    }
    if (part.length != 0ULL)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = part.cell, .offset = 0ULL, .dst = copy, .bytes = part.length});
    }
    copy[part.length] = '\0';
    *args->length_out = part.length;
    return copy;
}

unsigned int cli_vim_part_of(const CliVimCtx *args)
{
    return CLI_VIM_REGISTERS + (args->at * CLI_VIM_VIEW_PARTS) + args->part;
}

void cli_vim_label_settled(const CliVimCtx *args)
{
    CliVimView view;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = g_cli_vim_state.view,
                            .offset = (unsigned long long)(args->at) * sizeof(CliVimView),
                            .dst = &view,
                            .bytes = sizeof(CliVimView)});
    // the keys typed copied out, at max CLI_VIM_TYPED_MAX bytes, and the label positioned in the call's own bytes
    char typed[CLI_VIM_TYPED_MAX + 8ULL];
    const unsigned long long typed_length =
        EMBED_CALL(cli_vim_internal.part_copy, CliVimCtx,
                   .part = EMBED_CALL(cli_vim_internal.part_of, CliVimCtx, .at = args->at, .part = CLI_VIM_PART_TYPED),
                   .bytes_out = typed, .length = sizeof(typed));
    char label[CLI_VIM_LABEL_MAX];
    VerbaLinea line = {label, sizeof(label), 0ULL};
    if (view.on)
    {
        mmgr_line_put(&line, s_mode_label[view.mode]);
        if (typed_length != 0ULL)
        {
            mmgr_line_ch(&line, ' ');
            mmgr_line_put_n(&line, typed, typed_length);
        }
    }
    const unsigned long long written = mmgr_line_finish(&line);
    (void)EMBED_CALL(cli_vim_internal.part_put, CliVimCtx,
                     .part =
                         EMBED_CALL(cli_vim_internal.part_of, CliVimCtx, .at = args->at, .part = CLI_VIM_PART_LABEL),
                     .text = label, .length = written);
}

void cli_vim_mode_set(const CliVimCtx *args)
{
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = g_cli_vim_state.view,
        .offset = ((unsigned long long)(args->at) * sizeof(CliVimView)) + offsetof(CliVimView, mode),
        .src = &(unsigned int){args->mode},
        .bytes = sizeof(unsigned int)});
    EMBED_CALL(cli_vim_internal.label_settled, CliVimCtx, .at = args->at);
}

// whether the key's own name `text` is `required`
EMBED_INLINE int vim_named(const CliVimCtx *args)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = args->text, .other = args->required, .cap = CLI_NAME_MAX_LEN});
}

// whether the key's name `text` starts with `required`
EMBED_INLINE int vim_starts(const CliVimCtx *args)
{
    return cellul.starts(&(CatenaFinitaCfg){.src = args->text, .other = args->required, .cap = CLI_NAME_MAX_LEN});
}

// the order of the key `key` against the view `at`'s: below 0 before it, 0 the same, above 0 after it
EMBED_INLINE int vim_key_compared(const CliVimCtx *args)
{
    char own[CLI_NAME_MAX_LEN];
    const unsigned long long length =
        EMBED_CALL(cli_vim_internal.part_copy, CliVimCtx, .bytes_out = own, .length = sizeof(own),
                   .part = EMBED_CALL(cli_vim_internal.part_of, CliVimCtx, .at = args->at, .part = CLI_VIM_PART_KEY));
    const unsigned long long key_length = cellul.len(&(CatenaFinitaCfg){.src = args->key, .cap = CLI_NAME_MAX_LEN});
    const unsigned long long shorter = (key_length < length) ? key_length : length;
    const long long compared =
        (shorter != 0ULL) ? (long long)memor.cmp(&(MemoriaCfg){.src = args->key, .other = own, .bytes = shorter}) : 0LL;
    if (compared != 0LL)
    {
        return (compared < 0LL) ? -1 : 1;
    }
    if (key_length == length)
    {
        return 0;
    }
    return (key_length < length) ? -1 : 1;
}

// the view under `key` among the views, by a binary search in the order of their keys. 1 with its place into
// `length_out`, or 0 with the place it would be at
EMBED_INLINE int vim_view_found(const CliVimCtx *args)
{
    unsigned int low = 0u;
    unsigned int high = g_cli_vim_state.views;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (EMBED_CALL(vim_key_compared, CliVimCtx, .key = args->key, .at = middle) > 0)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    *args->length_out = low;
    return (low < g_cli_vim_state.views) && (EMBED_CALL(vim_key_compared, CliVimCtx, .key = args->key, .at = low) == 0);
}

// a view under `key` put among the views at `at`, with the views after it one record down. Its parts are empty, and go
// among the parts the same way. The call writes its key, sets Vim's keys `on`, and sets normal mode. 1, or 0 where the
// views are at their max, with the views as they were
EMBED_INLINE int vim_view_added(const CliVimCtx *args)
{
    CliVimState *const state = &g_cli_vim_state;
    if (state->views == CLI_VIM_VIEWS)
    {
        return 0;
    }
    for (unsigned int from = state->views; from > args->at; from -= 1u)
    {
        CliVimView moved;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = g_cli_vim_state.view,
                                .offset = (unsigned long long)(from - 1u) * sizeof(CliVimView),
                                .dst = &moved,
                                .bytes = sizeof(CliVimView)});
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = g_cli_vim_state.view,
                                .offset = (unsigned long long)from * sizeof(CliVimView),
                                .src = &moved,
                                .bytes = sizeof(CliVimView)});
    }
    const CliVimView added = {.on = args->on};
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = g_cli_vim_state.view,
                            .offset = (unsigned long long)(args->at) * sizeof(CliVimView),
                            .src = &added,
                            .bytes = sizeof(CliVimView)});
    const unsigned int first = CLI_VIM_REGISTERS + (args->at * CLI_VIM_VIEW_PARTS);
    for (unsigned int from = state->parts; from > first; from -= 1u)
    {
        CliVimPart moved;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = g_cli_vim_state.part,
                                .offset = (unsigned long long)(from - 1u) * sizeof(CliVimPart),
                                .dst = &moved,
                                .bytes = sizeof(CliVimPart)});
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = g_cli_vim_state.part,
                                .offset = (unsigned long long)(from - 1u + CLI_VIM_VIEW_PARTS) * sizeof(CliVimPart),
                                .src = &moved,
                                .bytes = sizeof(CliVimPart)});
    }
    const CliVimPart empty = {NULL, 0ULL};
    for (unsigned int each = 0u; each < CLI_VIM_VIEW_PARTS; each += 1u)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = g_cli_vim_state.part,
                                .offset = (unsigned long long)(first + each) * sizeof(CliVimPart),
                                .src = &empty,
                                .bytes = sizeof(CliVimPart)});
    }
    state->views += 1u;
    state->parts += CLI_VIM_VIEW_PARTS;
    (void)EMBED_CALL(cli_vim_internal.part_put, CliVimCtx,
                     .part = EMBED_CALL(cli_vim_internal.part_of, CliVimCtx, .at = args->at, .part = CLI_VIM_PART_KEY),
                     .text = args->key,
                     .length = cellul.len(&(CatenaFinitaCfg){.src = args->key, .cap = CLI_NAME_MAX_LEN}));
    EMBED_CALL(cli_vim_internal.label_settled, CliVimCtx, .at = args->at);
    return 1;
}

// the view `at` taken out of the views, its parts emptied first, the views and the parts after it moved up
EMBED_INLINE void vim_view_removed(const CliVimCtx *args)
{
    CliVimState *const state = &g_cli_vim_state;
    for (unsigned int each = 0u; each < CLI_VIM_VIEW_PARTS; each += 1u)
    {
        (void)EMBED_CALL(cli_vim_internal.part_put, CliVimCtx,
                         .part = EMBED_CALL(cli_vim_internal.part_of, CliVimCtx, .at = args->at, .part = each),
                         .text = "", .length = 0ULL);
    }
    const unsigned int first = CLI_VIM_REGISTERS + (args->at * CLI_VIM_VIEW_PARTS);
    for (unsigned int from = args->at + 1u; from < state->views; from += 1u)
    {
        CliVimView moved;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = g_cli_vim_state.view,
                                .offset = (unsigned long long)from * sizeof(CliVimView),
                                .dst = &moved,
                                .bytes = sizeof(CliVimView)});
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = g_cli_vim_state.view,
                                .offset = (unsigned long long)(from - 1u) * sizeof(CliVimView),
                                .src = &moved,
                                .bytes = sizeof(CliVimView)});
    }
    for (unsigned int from = first + CLI_VIM_VIEW_PARTS; from < state->parts; from += 1u)
    {
        CliVimPart moved;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = g_cli_vim_state.part,
                                .offset = (unsigned long long)from * sizeof(CliVimPart),
                                .dst = &moved,
                                .bytes = sizeof(CliVimPart)});
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = g_cli_vim_state.part,
                                .offset = (unsigned long long)(from - CLI_VIM_VIEW_PARTS) * sizeof(CliVimPart),
                                .src = &moved,
                                .bytes = sizeof(CliVimPart)});
    }
    state->views -= 1u;
    state->parts -= CLI_VIM_VIEW_PARTS;
}

// the view `at` set back to normal mode with Vim's keys `on`. The call lets go of the typed keys, the prompt, and the
// change in progress
EMBED_INLINE void vim_view_reset(const CliVimCtx *args)
{
    CliVimView view;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = g_cli_vim_state.view,
                            .offset = (unsigned long long)(args->at) * sizeof(CliVimView),
                            .dst = &view,
                            .bytes = sizeof(CliVimView)});
    view.on = args->on;
    view.prompt_open = 0;
    view.goal_set = 0;
    view.taking = 0;
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = g_cli_vim_state.view,
                            .offset = (unsigned long long)(args->at) * sizeof(CliVimView),
                            .src = &view,
                            .bytes = sizeof(CliVimView)});
    (void)EMBED_CALL(cli_vim_internal.part_put, CliVimCtx,
                     .part =
                         EMBED_CALL(cli_vim_internal.part_of, CliVimCtx, .at = args->at, .part = CLI_VIM_PART_TYPED),
                     .text = "", .length = 0ULL);
    (void)EMBED_CALL(cli_vim_internal.part_put, CliVimCtx,
                     .part =
                         EMBED_CALL(cli_vim_internal.part_of, CliVimCtx, .at = args->at, .part = CLI_VIM_PART_PROMPT),
                     .text = "", .length = 0ULL);
    EMBED_CALL(cli_vim_internal.mode_set, CliVimCtx, .at = args->at, .mode = CLI_VIM_NORMAL);
}

// the view under `key` with Vim's keys on. 1 with its place into `length_out`, and a view that the setting turns on
// goes among the views as it first comes. Or 0 where its keys are off
EMBED_INLINE int vim_view_on(const CliVimCtx *args)
{
    unsigned long long place = 0ULL;
    if ((args->key == NULL) || !EMBED_CALL(vim_begun, CliVimCtx, .at = 0u))
    {
        return 0;
    }
    // the place is among the views, or where the call puts one, fewer than an unsigned int counts
    if (!EMBED_CALL(vim_view_found, CliVimCtx, .key = args->key, .length_out = &place) &&
        (!g_cli_vim_state.on ||
         !EMBED_CALL(vim_view_added, CliVimCtx, .key = args->key, .at = (unsigned int)place, .on = 1)))
    {
        return 0;
    }
    *args->length_out = place;
    // the place is among the views, fewer than an unsigned int counts
    CliVimView view;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = g_cli_vim_state.view,
                            .offset = (unsigned long long)((unsigned int)place) * sizeof(CliVimView),
                            .dst = &view,
                            .bytes = sizeof(CliVimView)});
    return view.on;
}

// `length` bytes of `text` put after the part `part`'s bytes, joined in a cell of the call's own: 1, or 0 where the
// cells cannot meet it
EMBED_INLINE int vim_part_added(const CliVimCtx *args)
{
    CliVimPart part = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = g_cli_vim_state.part,
                            .offset = (unsigned long long)args->part * sizeof(part),
                            .dst = &part,
                            .bytes = sizeof(part)});
    const unsigned long long length = part.length;
    char *const joined = g_platform_guard->temporary_buf_alloc(length + args->length + 1ULL, g_cli_vim_owner);
    if (joined == NULL)
    {
        return 0;
    }
    (void)EMBED_CALL(cli_vim_internal.part_copy, CliVimCtx, .part = args->part, .bytes_out = joined,
                     .length = length + 1ULL);
    if (args->length != 0ULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = joined + length, .src = args->text, .bytes = args->length});
    }
    const int put = EMBED_CALL(cli_vim_internal.part_put, CliVimCtx, .part = args->part, .text = joined,
                               .length = length + args->length);
    g_platform_guard->persistent_buf_release(joined, g_cli_vim_owner);
    return put;
}

// the part `part` of the view `at` written as its part `how`'s bytes, copied out of the cell first
EMBED_INLINE void vim_part_copied(const CliVimCtx *args)
{
    unsigned long long length = 0ULL;
    char *const from =
        EMBED_CALL(cli_vim_internal.part_alloc, CliVimCtx, .length_out = &length,
                   .part = EMBED_CALL(cli_vim_internal.part_of, CliVimCtx, .at = args->at, .part = args->how));
    (void)EMBED_CALL(cli_vim_internal.part_put, CliVimCtx,
                     .part = EMBED_CALL(cli_vim_internal.part_of, CliVimCtx, .at = args->at, .part = args->part),
                     .text = (from != NULL) ? from : "", .length = length);
    g_platform_guard->persistent_buf_release(from, g_cli_vim_owner);
}

// whether the command `name` changes the text, so that `.` does it again
EMBED_INLINE int vim_changes(const CliVimCtx *args)
{
    for (unsigned int at = 0u; at < sizeof(s_changes) - 1u; at += 1u)
    {
        // a byte of the commands' text is a character of the basic Latin
        if ((unsigned int)(unsigned char)s_changes[at] == args->name)
        {
            return 1;
        }
    }
    return 0;
}

// whether the command `name` is an operator
EMBED_INLINE int vim_operator(const CliVimCtx *args)
{
    return (args->name == 'd') || (args->name == 'c') || (args->name == 'y') || (args->name == '>') ||
           (args->name == '<');
}

// the parsed command run on the view `at`, with its keys kept as the typed keys. The call keeps them for `.` where the
// command changes the text, and `.` is not the one that runs it again. The change ends where the command leaves a mode
// other than insert
EMBED_INLINE void vim_run(const CliVimCtx *args)
{
    CliVimView view;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = g_cli_vim_state.view,
                            .offset = (unsigned long long)(args->at) * sizeof(CliVimView),
                            .dst = &view,
                            .bytes = sizeof(CliVimView)});
    const CliVimCommand *const command = args->command;
    const int changes = !view.replaying && !command->chosen && (command->name != 'y') &&
                        EMBED_CALL(vim_changes, CliVimCtx, .name = command->name);
    if (changes)
    {
        EMBED_CALL(vim_part_copied, CliVimCtx, .at = args->at, .part = CLI_VIM_PART_TAKING_KEYS,
                   .how = CLI_VIM_PART_TYPED);
        (void)EMBED_CALL(
            cli_vim_internal.part_put, CliVimCtx,
            .part = EMBED_CALL(cli_vim_internal.part_of, CliVimCtx, .at = args->at, .part = CLI_VIM_PART_TAKING_INSERT),
            .text = "", .length = 0ULL);
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = g_cli_vim_state.view,
            .offset = ((unsigned long long)(args->at) * sizeof(CliVimView)) + offsetof(CliVimView, taking),
            .src = &(int){1},
            .bytes = sizeof(int)});
    }
    if (command->chosen || ((command->object_type != 0u) && (command->name == 0u)))
    {
        EMBED_CALL(cli_vim_commands_internal.chosen_run, CliVimCtx, .at = args->at, .key = args->key,
                   .command = command, .err_msg = args->err_msg);
    }
    else if ((command->motion != 0u) && (command->name == 0u))
    {
        EMBED_CALL(cli_vim_motions_internal.move_by, CliVimCtx, .at = args->at, .key = args->key,
                   .name = command->motion, .character = command->character, .count = command->count,
                   .counted = command->counted);
    }
    else if (EMBED_CALL(vim_operator, CliVimCtx, .name = command->name))
    {
        EMBED_CALL(cli_vim_commands_internal.operate, CliVimCtx, .at = args->at, .key = args->key, .command = command,
                   .err_msg = args->err_msg);
    }
    else
    {
        EMBED_CALL(cli_vim_commands_internal.command_run, CliVimCtx, .at = args->at, .key = args->key,
                   .command = command, .err_msg = args->err_msg);
    }
    // the call reads the view again after the command, which can change its mode or end the change
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = g_cli_vim_state.view,
                            .offset = (unsigned long long)(args->at) * sizeof(CliVimView),
                            .dst = &view,
                            .bytes = sizeof(CliVimView)});
    if (changes && view.taking && (view.mode != CLI_VIM_INSERT))
    {
        EMBED_CALL(vim_part_copied, CliVimCtx, .at = args->at, .part = CLI_VIM_PART_LAST_KEYS,
                   .how = CLI_VIM_PART_TAKING_KEYS);
        EMBED_CALL(vim_part_copied, CliVimCtx, .at = args->at, .part = CLI_VIM_PART_LAST_INSERT,
                   .how = CLI_VIM_PART_TAKING_INSERT);
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = g_cli_vim_state.view,
            .offset = ((unsigned long long)(args->at) * sizeof(CliVimView)) + offsetof(CliVimView, taking),
            .src = &(int){0},
            .bytes = sizeof(int)});
    }
}

// the input, `length` bytes of `text` taken in insert mode, played into the view as the reader typed it. A key between
// CLI_VIM_KEY_OPEN and CLI_VIM_KEY_CLOSE goes as a key, and the rest as text
EMBED_INLINE void vim_played(const CliVimCtx *args)
{
    const char *const text = args->text;
    unsigned long long at = 0ULL;
    while (at < args->length)
    {
        const int keyed = text[at] == CLI_VIM_KEY_OPEN;
        const unsigned long long start = keyed ? at + 1ULL : at;
        // the mark that closes a key, or opens the next one, else the end of the text
        const char *const ended =
            (const char *)memor.chr(&(MemoriaCfg){.src = text + start,
                                                  .bytes = (args->length > start) ? (args->length - start) : 0ULL,
                                                  .val = (embed_u8)(keyed ? CLI_VIM_KEY_CLOSE : CLI_VIM_KEY_OPEN)});
        const unsigned long long end = (ended != NULL) ? (unsigned long long)(ended - text) : args->length;
        char name[CLI_NAME_MAX_LEN];
        VerbaLinea named = {name, sizeof(name), 0ULL};
        mmgr_line_put_n(&named, keyed ? text + start : "", keyed ? end - start : 0ULL);
        (void)mmgr_line_finish(&named);
        const CliViewInput input = {
            .type = keyed ? CLI_VIEW_KEY : CLI_VIEW_TEXT, .name = name, .text = text + start, .length = end - start};
        (void)EMBED_CALL(cli_view_input_table.input, CliViewInputCfg, .key = args->key, .input = &input,
                         .err_msg = args->err_msg);
        at = keyed ? end + 1ULL : end;
    }
}

// `.`: the last change's keys read again and run. While `.` runs them again, the call keeps nothing. Where they leave
// insert mode, the call plays the input typed after them and leaves insert mode
EMBED_INLINE void vim_repeated(const CliVimCtx *args)
{
    const unsigned int keys_part =
        EMBED_CALL(cli_vim_internal.part_of, CliVimCtx, .at = args->at, .part = CLI_VIM_PART_LAST_KEYS);
    const unsigned int insert_part =
        EMBED_CALL(cli_vim_internal.part_of, CliVimCtx, .at = args->at, .part = CLI_VIM_PART_LAST_INSERT);
    CliVimPart keys_read = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = g_cli_vim_state.part,
                            .offset = (unsigned long long)keys_part * sizeof(keys_read),
                            .dst = &keys_read,
                            .bytes = sizeof(keys_read)});
    const unsigned long long keys_length = keys_read.length;
    CliVimPart insert_read = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = g_cli_vim_state.part,
                            .offset = (unsigned long long)insert_part * sizeof(insert_read),
                            .dst = &insert_read,
                            .bytes = sizeof(insert_read)});
    const unsigned long long insert_length = insert_read.length;
    if (keys_length == 0ULL)
    {
        return;
    }
    // the keys and the input copied out of the text cell, side by side, which the run writes anew
    char *const copied = g_platform_guard->temporary_buf_alloc(keys_length + insert_length + 2ULL, g_cli_vim_owner);
    if (copied == NULL)
    {
        return;
    }
    (void)EMBED_CALL(cli_vim_internal.part_copy, CliVimCtx, .part = keys_part, .bytes_out = copied,
                     .length = keys_length + 1ULL);
    (void)EMBED_CALL(cli_vim_internal.part_copy, CliVimCtx, .part = insert_part, .bytes_out = copied + keys_length,
                     .length = insert_length + 1ULL);
    CliVimCommand command;
    EMBED_CALL(cli_vim_internal.parse, CliVimCtx, .at = args->at, .text = copied, .length = keys_length,
               .command_out = &command);
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = g_cli_vim_state.view,
        .offset = ((unsigned long long)(args->at) * sizeof(CliVimView)) + offsetof(CliVimView, replaying),
        .src = &(int){1},
        .bytes = sizeof(int)});
    if (command.status == CLI_VIM_PARSE_WHOLE)
    {
        EMBED_CALL(vim_run, CliVimCtx, .at = args->at, .key = args->key, .command = &command, .err_msg = args->err_msg);
    }
    CliVimView view;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = g_cli_vim_state.view,
                            .offset = (unsigned long long)(args->at) * sizeof(CliVimView),
                            .dst = &view,
                            .bytes = sizeof(CliVimView)});
    if (view.mode == CLI_VIM_INSERT)
    {
        EMBED_CALL(vim_played, CliVimCtx, .key = args->key, .text = copied + keys_length, .length = insert_length,
                   .err_msg = args->err_msg);
        EMBED_CALL(cli_vim_commands_internal.insert_left, CliVimCtx, .at = args->at, .key = args->key);
    }
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = g_cli_vim_state.view,
        .offset = ((unsigned long long)(args->at) * sizeof(CliVimView)) + offsetof(CliVimView, replaying),
        .src = &(int){0},
        .bytes = sizeof(int)});
    g_platform_guard->persistent_buf_release(copied, g_cli_vim_owner);
}

unsigned long long cli_vim_character_written(const CliVimCtx *args)
{
    char *const bytes = args->bytes_out;
    const unsigned int character = args->character;
    // each byte written is a code point's bits under its marks, which a byte carries
    if (character < 0x80u)
    {
        bytes[0] = (char)character;
        return 1ULL;
    }
    if (character < 0x800u)
    {
        bytes[0] = (char)(0xc0u | (character >> 6u));
        bytes[1] = (char)(0x80u | (character & 0x3fu));
        return 2ULL;
    }
    if (character < 0x10000u)
    {
        bytes[0] = (char)(0xe0u | (character >> 12u));
        bytes[1] = (char)(0x80u | ((character >> 6u) & 0x3fu));
        bytes[2] = (char)(0x80u | (character & 0x3fu));
        return 3ULL;
    }
    bytes[0] = (char)(0xf0u | (character >> 18u));
    bytes[1] = (char)(0x80u | ((character >> 12u) & 0x3fu));
    bytes[2] = (char)(0x80u | ((character >> 6u) & 0x3fu));
    bytes[3] = (char)(0x80u | (character & 0x3fu));
    return 4ULL;
}

// the token `character` taken by the view `at`. Escape lets the typed keys go and ends visual mode. Another token goes
// after the typed keys, which run as a command once they are whole, and go where they are none
EMBED_INLINE void vim_taken(const CliVimCtx *args)
{
    CliVimView view;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = g_cli_vim_state.view,
                            .offset = (unsigned long long)(args->at) * sizeof(CliVimView),
                            .dst = &view,
                            .bytes = sizeof(CliVimView)});
    const unsigned int typed_part =
        EMBED_CALL(cli_vim_internal.part_of, CliVimCtx, .at = args->at, .part = CLI_VIM_PART_TYPED);
    if (args->character == CLI_VIM_ESCAPE)
    {
        (void)EMBED_CALL(cli_vim_internal.part_put, CliVimCtx, .part = typed_part, .text = "", .length = 0ULL);
        if ((view.mode == CLI_VIM_VISUAL) || (view.mode == CLI_VIM_LINE))
        {
            EMBED_CALL(cli_vim_commands_internal.visual_left, CliVimCtx, .at = args->at, .key = args->key,
                       .place = view.visual_head);
        }
        EMBED_CALL(cli_vim_internal.label_settled, CliVimCtx, .at = args->at);
        return;
    }
    CliVimPart part_next = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = g_cli_vim_state.part,
                            .offset = (unsigned long long)typed_part * sizeof(part_next),
                            .dst = &part_next,
                            .bytes = sizeof(part_next)});
    if (part_next.length + 4ULL > CLI_VIM_TYPED_MAX)
    {
        (void)EMBED_CALL(cli_vim_internal.part_put, CliVimCtx, .part = typed_part, .text = "", .length = 0ULL);
    }
    char bytes[4];
    const unsigned long long length =
        EMBED_CALL(cli_vim_internal.character_written, CliVimCtx, .character = args->character, .bytes_out = bytes);
    (void)EMBED_CALL(vim_part_added, CliVimCtx, .part = typed_part, .text = bytes, .length = length);
    CliVimCommand command;
    char typed[CLI_VIM_TYPED_MAX + 8ULL];
    const unsigned long long typed_length = EMBED_CALL(cli_vim_internal.part_copy, CliVimCtx, .part = typed_part,
                                                       .bytes_out = typed, .length = sizeof(typed));
    EMBED_CALL(cli_vim_internal.parse, CliVimCtx, .at = args->at, .text = typed, .length = typed_length,
               .command_out = &command);
    if (command.status == CLI_VIM_PARSE_WAIT)
    {
        EMBED_CALL(cli_vim_internal.label_settled, CliVimCtx, .at = args->at);
        return;
    }
    if ((command.status == CLI_VIM_PARSE_WHOLE) && (command.name == '.'))
    {
        (void)EMBED_CALL(cli_vim_internal.part_put, CliVimCtx, .part = typed_part, .text = "", .length = 0ULL);
        EMBED_CALL(vim_repeated, CliVimCtx, .at = args->at, .key = args->key, .err_msg = args->err_msg);
    }
    else if (command.status == CLI_VIM_PARSE_WHOLE)
    {
        EMBED_CALL(vim_run, CliVimCtx, .at = args->at, .key = args->key, .command = &command, .err_msg = args->err_msg);
    }
    // the keys typed let go once a command ran or none is to come
    (void)EMBED_CALL(cli_vim_internal.part_put, CliVimCtx, .part = typed_part, .text = "", .length = 0ULL);
    EMBED_CALL(cli_vim_internal.label_settled, CliVimCtx, .at = args->at);
}

// the token that a key's own name `text` reads as, a chord with Ctrl where `on`. 0 for a key that the typed text
// carries or that does nothing, and CLI_VIM_LINE_END for a key that is the view's
EMBED_INLINE unsigned int vim_token(const CliVimCtx *args)
{
    static const struct
    {
        const char *name;
        unsigned int token;
    } s_keys[] = {{"Escape", CLI_VIM_ESCAPE},
                  {"Left", 'h'},
                  {"Right", 'l'},
                  {"Up", 'k'},
                  {"Down", 'j'},
                  {"Home", '0'},
                  {"End", '$'},
                  {"Delete", 'x'},
                  {"Enter", 'j'},
                  {"Tab", 0u},
                  {"Backspace", 0u},
                  {"Space", 0u}};
    static const struct
    {
        const char *name;
        unsigned int token;
    } s_chords[] = {{"[", CLI_VIM_ESCAPE}, {"R", CLI_VIM_REDO}, {"D", CLI_VIM_DOWN}, {"U", CLI_VIM_UP}};
    if (args->on)
    {
        for (unsigned int at = 0u; at < sizeof(s_chords) / sizeof(s_chords[0]); at += 1u)
        {
            if (EMBED_CALL(vim_named, CliVimCtx, .text = args->text, .required = s_chords[at].name))
            {
                return s_chords[at].token;
            }
        }
        return CLI_VIM_LINE_END;
    }
    for (unsigned int at = 0u; at < sizeof(s_keys) / sizeof(s_keys[0]); at += 1u)
    {
        if (EMBED_CALL(vim_named, CliVimCtx, .text = args->text, .required = s_keys[at].name))
        {
            return s_keys[at].token;
        }
    }
    // a key of one character types it, and the text carries it
    return (cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = CLI_NAME_MAX_LEN}) == 1ULL) ? 0u : CLI_VIM_LINE_END;
}

// a key while the prompt is open on the view `at`. Escape closes it, and Enter closes it and searches for its text.
// Backspace takes its last character out, and every other key does nothing
EMBED_INLINE void vim_prompt_key(const CliVimCtx *args)
{
    CliVimView view;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = g_cli_vim_state.view,
                            .offset = (unsigned long long)(args->at) * sizeof(CliVimView),
                            .dst = &view,
                            .bytes = sizeof(CliVimView)});
    const unsigned int prompt_part =
        EMBED_CALL(cli_vim_internal.part_of, CliVimCtx, .at = args->at, .part = CLI_VIM_PART_PROMPT);
    // the prompt's text copied out of the cell for the call
    unsigned long long length = 0ULL;
    char *const prompt = EMBED_CALL(cli_vim_internal.part_alloc, CliVimCtx, .part = prompt_part, .length_out = &length);
    if (prompt == NULL)
    {
        return;
    }
    if (EMBED_CALL(vim_named, CliVimCtx, .text = args->text, .required = "Backspace"))
    {
        unsigned long long cut = length;
        while ((cut > 0ULL) && ((((unsigned char)prompt[cut - 1ULL]) & 0xc0u) == 0x80u))
        {
            cut -= 1ULL;
        }
        cut -= (cut > 0ULL) ? 1ULL : 0ULL;
        (void)EMBED_CALL(cli_vim_internal.part_put, CliVimCtx, .part = prompt_part, .text = prompt, .length = cut);
        g_platform_guard->persistent_buf_release(prompt, g_cli_vim_owner);
        return;
    }
    const int entered = EMBED_CALL(vim_named, CliVimCtx, .text = args->text, .required = "Enter");
    if (!entered && !EMBED_CALL(vim_named, CliVimCtx, .text = args->text, .required = "Escape"))
    {
        g_platform_guard->persistent_buf_release(prompt, g_cli_vim_owner);
        return;
    }
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = g_cli_vim_state.view,
        .offset = ((unsigned long long)(args->at) * sizeof(CliVimView)) + offsetof(CliVimView, prompt_open),
        .src = &(int){0},
        .bytes = sizeof(int)});
    if (entered && (length != 0ULL))
    {
        EMBED_CALL(cli_vim_commands_internal.search, CliVimCtx, .at = args->at, .key = args->key, .text = prompt,
                   .length = length, .back = view.prompt_back, .word_text = 0);
    }
    (void)EMBED_CALL(cli_vim_internal.part_put, CliVimCtx, .part = prompt_part, .text = "", .length = 0ULL);
    g_platform_guard->persistent_buf_release(prompt, g_cli_vim_owner);
}

void cli_vim_begin(const CliVimCfg *args)
{
    char value_text[16];
    const char *const value = cli_state_entry_value(
        &(CliStateEntryCfg){.entries = args->entries, .key = "vim", .out = value_text, .capacity = sizeof(value_text)});
    g_cli_vim_state.on =
        (value != NULL) && cellul.eq(&(CatenaFinitaCfg){.src = value, .other = s_setting_on, .cap = 8u});
}

void cli_vim_set(const CliVimCfg *args)
{
    if (!EMBED_CALL(vim_begun, CliVimCtx, .at = 0u))
    {
        return;
    }
    if (args->key == NULL)
    {
        g_cli_vim_state.on = args->on;
        for (unsigned int at = 0u; at < g_cli_vim_state.views; at += 1u)
        {
            EMBED_CALL(vim_view_reset, CliVimCtx, .at = at, .on = args->on);
        }
        return;
    }
    unsigned long long place = 0ULL;
    // the place is among the views, or where the call puts one, fewer than an unsigned int counts
    if (!EMBED_CALL(vim_view_found, CliVimCtx, .key = args->key, .length_out = &place) &&
        !EMBED_CALL(vim_view_added, CliVimCtx, .key = args->key, .at = (unsigned int)place, .on = args->on))
    {
        return;
    }
    EMBED_CALL(vim_view_reset, CliVimCtx, .at = (unsigned int)place, .on = args->on);
}

void cli_vim_close(const CliVimCfg *args)
{
    unsigned long long place = 0ULL;
    if ((args->key == NULL) || (g_cli_vim_state.part == NULL) ||
        !EMBED_CALL(vim_view_found, CliVimCtx, .key = args->key, .length_out = &place))
    {
        return;
    }
    // the place is among the views, fewer than an unsigned int counts
    EMBED_CALL(vim_view_removed, CliVimCtx, .at = (unsigned int)place);
}

int cli_vim_key(const CliVimCfg *args)
{
    unsigned long long place = 0ULL;
    if (!EMBED_CALL(vim_view_on, CliVimCtx, .key = args->key, .length_out = &place))
    {
        return 0;
    }
    // the place is among the views, fewer than an unsigned int counts
    const unsigned int at = (unsigned int)place;
    CliVimView view;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = g_cli_vim_state.view,
                                                                 .offset = (unsigned long long)at * sizeof(CliVimView),
                                                                 .dst = &view,
                                                                 .bytes = sizeof(CliVimView)});
    // the modifier keys read off the key's name, Mod and Ctrl the same
    const char *name = args->name;
    int chord = 0;
    int alt = 0;
    for (int reading = 1; reading;)
    {
        if (EMBED_CALL(vim_starts, CliVimCtx, .text = name, .required = "Mod+"))
        {
            chord = 1;
            name += 4;
        }
        else if (EMBED_CALL(vim_starts, CliVimCtx, .text = name, .required = "Ctrl+"))
        {
            chord = 1;
            name += 5;
        }
        else if (EMBED_CALL(vim_starts, CliVimCtx, .text = name, .required = "Alt+"))
        {
            alt = 1;
            name += 4;
        }
        else if (EMBED_CALL(vim_starts, CliVimCtx, .text = name, .required = "Shift+"))
        {
            name += 6;
        }
        else
        {
            reading = 0;
        }
    }
    if (view.mode == CLI_VIM_INSERT)
    {
        const int leaves = !alt && ((!chord && EMBED_CALL(vim_named, CliVimCtx, .text = name, .required = "Escape")) ||
                                    (chord && EMBED_CALL(vim_named, CliVimCtx, .text = name, .required = "[")));
        if (leaves)
        {
            EMBED_CALL(cli_vim_commands_internal.insert_left, CliVimCtx, .at = at, .key = args->key);
            EMBED_CALL(cli_vim_internal.label_settled, CliVimCtx, .at = at);
            return 1;
        }
        const int edits = !chord && !alt &&
                          (EMBED_CALL(vim_named, CliVimCtx, .text = name, .required = "Enter") ||
                           EMBED_CALL(vim_named, CliVimCtx, .text = name, .required = "Backspace") ||
                           EMBED_CALL(vim_named, CliVimCtx, .text = name, .required = "Delete") ||
                           EMBED_CALL(vim_named, CliVimCtx, .text = name, .required = "Tab"));
        if (edits && view.taking && !view.replaying)
        {
            const unsigned int taking =
                EMBED_CALL(cli_vim_internal.part_of, CliVimCtx, .at = at, .part = CLI_VIM_PART_TAKING_INSERT);
            const char open = CLI_VIM_KEY_OPEN;
            const char close = CLI_VIM_KEY_CLOSE;
            (void)EMBED_CALL(vim_part_added, CliVimCtx, .part = taking, .text = &open, .length = 1ULL);
            (void)EMBED_CALL(vim_part_added, CliVimCtx, .part = taking, .text = name,
                             .length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = CLI_NAME_MAX_LEN}));
            (void)EMBED_CALL(vim_part_added, CliVimCtx, .part = taking, .text = &close, .length = 1ULL);
        }
        return 0;
    }
    if (view.prompt_open)
    {
        EMBED_CALL(vim_prompt_key, CliVimCtx, .at = at, .key = args->key, .text = name);
        return 1;
    }
    if (alt)
    {
        return 0;
    }
    const unsigned int token = EMBED_CALL(vim_token, CliVimCtx, .text = name, .on = chord);
    if (token == CLI_VIM_LINE_END)
    {
        return 0;
    }
    if (token != 0u)
    {
        EMBED_CALL(vim_taken, CliVimCtx, .at = at, .key = args->key, .character = token, .err_msg = args->err_msg);
    }
    return 1;
}

int cli_vim_text(const CliVimCfg *args)
{
    unsigned long long place = 0ULL;
    if (!EMBED_CALL(vim_view_on, CliVimCtx, .key = args->key, .length_out = &place))
    {
        return 0;
    }
    // the place is among the views, fewer than an unsigned int counts
    const unsigned int at = (unsigned int)place;
    CliVimView view;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = g_cli_vim_state.view,
                                                                 .offset = (unsigned long long)at * sizeof(CliVimView),
                                                                 .dst = &view,
                                                                 .bytes = sizeof(CliVimView)});
    if (view.mode == CLI_VIM_INSERT)
    {
        if (view.taking && !view.replaying)
        {
            (void)EMBED_CALL(
                vim_part_added, CliVimCtx,
                .part = EMBED_CALL(cli_vim_internal.part_of, CliVimCtx, .at = at, .part = CLI_VIM_PART_TAKING_INSERT),
                .text = args->text, .length = args->length);
        }
        return 0;
    }
    const unsigned int prompt_part =
        EMBED_CALL(cli_vim_internal.part_of, CliVimCtx, .at = at, .part = CLI_VIM_PART_PROMPT);
    // each character a token. What follows a character that opens insert mode or the prompt goes into the view or the
    // prompt. The call reads the view again after each token
    for (unsigned long long read = 0ULL; read < args->length;)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = g_cli_vim_state.view,
                                .offset = (unsigned long long)at * sizeof(CliVimView),
                                .dst = &view,
                                .bytes = sizeof(CliVimView)});
        if (view.prompt_open)
        {
            (void)EMBED_CALL(vim_part_added, CliVimCtx, .part = prompt_part, .text = args->text + read,
                             .length = args->length - read);
            break;
        }
        if (view.mode == CLI_VIM_INSERT)
        {
            const CliViewInput rest = {.type = CLI_VIEW_TEXT, .text = args->text + read, .length = args->length - read};
            (void)EMBED_CALL(cli_view_input_table.input, CliViewInputCfg, .key = args->key, .input = &rest,
                             .err_msg = args->err_msg);
            break;
        }
        unsigned long long bytes = 0ULL;
        const unsigned int character = EMBED_CALL(cli_text_at.character, CliTextAtCfg, .text = args->text,
                                                  .size = args->length, .at = read, .length = &bytes);
        read += (bytes != 0ULL) ? bytes : 1ULL;
        EMBED_CALL(vim_taken, CliVimCtx, .at = at, .key = args->key, .character = character, .err_msg = args->err_msg);
    }
    return 1;
}

const CliVimShape *cli_vim_shape(const CliVimCfg *args)
{
    CliVimState *const state = &g_cli_vim_state;
    state->shape = (CliVimShape){0, CLI_VIM_NORMAL, 0, "", 0ULL, 0, 0, "", 0ULL};
    unsigned long long place = 0ULL;
    if ((args->key == NULL) || (state->part == NULL) ||
        !EMBED_CALL(vim_view_found, CliVimCtx, .key = args->key, .length_out = &place))
    {
        // a view not yet among the views takes the setting, in normal mode
        state->shape.on = (args->key != NULL) && state->on;
        state->shape.block = state->shape.on;
        state->shape.label = state->shape.on ? s_mode_label[CLI_VIM_NORMAL] : "";
        state->shape.label_length = state->shape.on ? s_mode_label_bytes[CLI_VIM_NORMAL] : 0ULL;
        return &state->shape;
    }
    // the place is among the views, fewer than an unsigned int counts
    const unsigned int at = (unsigned int)place;
    CliVimView view;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = g_cli_vim_state.view,
                                                                 .offset = (unsigned long long)at * sizeof(CliVimView),
                                                                 .dst = &view,
                                                                 .bytes = sizeof(CliVimView)});
    if (!view.on)
    {
        return &state->shape;
    }
    // the label and the prompt copied out of the text cell into the state's own bytes, which the shape points into
    state->shape.on = 1;
    state->shape.mode = view.mode;
    state->shape.block = view.mode != CLI_VIM_INSERT;
    state->shape.label_length = EMBED_CALL(
        cli_vim_internal.part_copy, CliVimCtx, .bytes_out = state->label_text, .length = sizeof(state->label_text),
        .part = EMBED_CALL(cli_vim_internal.part_of, CliVimCtx, .at = at, .part = CLI_VIM_PART_LABEL));
    state->shape.label = state->label_text;
    state->shape.prompt_open = view.prompt_open;
    state->shape.prompt_back = view.prompt_back;
    state->shape.prompt_length = EMBED_CALL(
        cli_vim_internal.part_copy, CliVimCtx, .bytes_out = state->prompt_text, .length = sizeof(state->prompt_text),
        .part = EMBED_CALL(cli_vim_internal.part_of, CliVimCtx, .at = at, .part = CLI_VIM_PART_PROMPT));
    state->shape.prompt = state->prompt_text;
    return &state->shape;
}
