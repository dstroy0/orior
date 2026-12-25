// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// macro_commands.c: a macro is a text with a line for each input, `key <name>` or `text <bytes>`. The bytes of a text
// have a backslash before each backslash, and `\n` for each line break. A retained macro is a setting of its own, and
// its keys are a second one
#include "macro_commands.h"

#include "../../../../includes/program/command_line/saved_setting.h"
#include "column_input.h"

#include "../../../../includes/base/system_calls/system_calls.h"
#include "../../../../includes/develop/editor/view.h"
#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"

// the setting of a retained macro and the setting of its keys, each with the name of the macro after it
#define MACRO_KEY "macro."
#define MACRO_KEYS_KEY "keys.macro."
// the max macros that have keys, and the max rows of each group of the menu
#define MACRO_BOUND 32u
#define MACRO_ROWS 11u

// a macro and the keys that play it
typedef struct
{
    char name[NAME_MAX_LEN];
    char keys[NAME_MAX_LEN];
} MacroBinding;

static MacroBinding s_bound[MACRO_BOUND];
static unsigned int s_bound_count;
static char s_text[CLI_MACRO_BYTES];
static unsigned long long s_length;
static int s_records;
static int s_played;

static int macro_is(const char *one, const char *other)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = one, .other = other, .cap = NAME_MAX_LEN});
}

// the message `id` as the notice of a refusal. Always 0
static int macro_refused(const char *id)
{
    notice_post(&(NoticesCfg){.text = command_line_message(id), .failed = 1});
    return 0;
}

// the setting `prefix` with the name `name` after it, into `key`. 1, or 0 where it does not fit
static int macro_setting(const char *prefix, const char *name, char key[NAME_MAX_LEN])
{
    VerbaLinea line = {key, NAME_MAX_LEN, 0ULL};
    mmgr_line_put(&line, prefix);
    mmgr_line_put(&line, name);
    return mmgr_line_finish(&line) != 0ULL;
}

// the settings in orior's folder, for this call alone. The caller releases them
static StateEntries macro_entries(void)
{
    StateEntries entries = {NULL, g_view_owner, 0u};
    char folder[PATH_MAX_LEN];
    if (EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder))
    {
        entries = state_entries_alloc(&(StateEntriesCfg){.folder = folder, .owner = g_view_owner});
    }
    return entries;
}

// ---- the keys of the retained macros ----

// The macro `name` with the keys `keys`, or with none where `keys` is NULL or empty. 1, or 0 where the table is full or
// a text does not fit
static int macro_bound(const char *name, const char *keys)
{
    unsigned int at = 0u;
    while ((at < s_bound_count) && !macro_is(s_bound[at].name, name))
    {
        at += 1u;
    }
    if ((keys == NULL) || (keys[0] == '\0'))
    {
        if (at < s_bound_count)
        {
            s_bound_count -= 1u;
            s_bound[at] = s_bound[s_bound_count];
        }
        return 1;
    }
    MacroBinding binding;
    VerbaLinea name_line = {binding.name, sizeof(binding.name), 0ULL};
    VerbaLinea keys_line = {binding.keys, sizeof(binding.keys), 0ULL};
    mmgr_line_put(&name_line, name);
    mmgr_line_put(&keys_line, keys);
    if ((at == MACRO_BOUND) || (mmgr_line_finish(&name_line) == 0ULL) || (mmgr_line_finish(&keys_line) == 0ULL))
    {
        return 0;
    }
    s_bound[at] = binding;
    s_bound_count += (at == s_bound_count) ? 1u : 0u;
    return 1;
}

void cli_macro_commands_read(const StateEntries *entries)
{
    s_bound_count = 0u;
    for (unsigned int at = 0u; at < entries->count; at += 1u)
    {
        char key[PATH_MAX_LEN];
        char value[NAME_MAX_LEN];
        const char *const read =
            state_entry_key(&(StateEntryCfg){.entries = entries, .at = at, .out = key, .capacity = sizeof(key)});
        if ((read == NULL) ||
            !cellul.starts(&(CatenaFinitaCfg){.src = read, .other = MACRO_KEYS_KEY, .cap = PATH_MAX_LEN}))
        {
            continue;
        }
        (void)macro_bound(read + sizeof(MACRO_KEYS_KEY) - 1u,
                          state_entry_value(&(StateEntryCfg){
                              .entries = entries, .key = read, .out = value, .capacity = sizeof(value)}));
    }
}

const char *cli_macro_commands_keyed(const char *keys)
{
    for (unsigned int at = 0u; at < s_bound_count; at += 1u)
    {
        if (menus_keys_name(&(MenusCfg){.keys = s_bound[at].keys, .name = keys}))
        {
            return s_bound[at].name;
        }
    }
    return NULL;
}

// ---- the record ----

int cli_macro_commands_records(void)
{
    return s_records;
}

const char *cli_macro_commands_text(void)
{
    return s_text;
}

void cli_macro_commands_taken(const ViewInput *input)
{
    const int typed = input->type == VIEW_TEXT;
    if (!s_records || (!typed && (input->type != EDITOR_VIEW_KEY)))
    {
        return;
    }
    const char *const text = typed ? input->text : input->name;
    const unsigned long long size =
        typed ? input->length : cellul.len(&(CatenaFinitaCfg){.src = text, .cap = CLI_MACRO_BYTES});
    VerbaLinea line = {s_text + s_length, sizeof(s_text) - s_length, 0ULL};
    mmgr_line_put(&line, typed ? "text " : "key ");
    // the bytes up to each backslash and each line break go whole, and then the two bytes that write it
    unsigned long long at = 0ULL;
    while (at < size)
    {
        const unsigned long long plain = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg,
                                                    .text = text + at, .at = 0ULL, .size = size - at, .set = "\\\n");
        (void)mmgr_line_put_n(&line, text + at, plain);
        at += plain;
        if (at < size)
        {
            mmgr_line_put(&line, (text[at] == '\n') ? "\\n" : "\\\\");
            at += 1ULL;
        }
    }
    mmgr_line_ch(&line, '\n');
    if (mmgr_line_finish(&line) == 0ULL)
    {
        s_text[s_length] = '\0';
        s_records = 0;
        (void)macro_refused("macro.full");
        return;
    }
    s_length += line.at;
}

// the macro begins, and the one before it goes. Or the macro that records ends
static int macro_record(const CliViewCommandsCfg *args)
{
    (void)args;
    s_records = !s_records;
    if (s_records)
    {
        s_length = 0ULL;
        s_text[0] = '\0';
    }
    notice_post(&(NoticesCfg){.text = command_line_message(s_records ? "macro.recording" : "macro.recorded")});
    return 1;
}

// ---- the play ----

// `size` bytes of the line `text` into `out`, with each backslash gone and the byte that it wrote in place. The bytes
// that the call wrote. `out` has a byte for each byte of the line, and one more
static unsigned long long macro_line_read(const char *text, unsigned long long size, char *out)
{
    unsigned long long length = 0ULL;
    unsigned long long at = 0ULL;
    while (at < size)
    {
        const unsigned long long plain = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg,
                                                    .text = text + at, .at = 0ULL, .size = size - at, .set = "\\");
        memor.cpy(&(MemoriaCfg){.dst = out + length, .src = text + at, .bytes = plain});
        length += plain;
        at += plain;
        if (at < size)
        {
            // a backslash at the end of the line stands for itself
            const char byte = (at + 1ULL < size) ? text[at + 1ULL] : '\\';
            out[length] = (byte == 'n') ? '\n' : byte;
            length += 1ULL;
            at += 2ULL;
        }
    }
    out[length] = '\0';
    return length;
}

// each input of the macro `text`, `size` bytes, given to the view `key` once
static void macro_inputs(const char *key, const char *text, unsigned long long size)
{
    unsigned long long at = 0ULL;
    while (at < size)
    {
        const unsigned long long length = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg,
                                                     .text = text + at, .at = 0ULL, .size = size - at, .set = "\n");
        const int typed = cellul.starts(&(CatenaFinitaCfg){.src = text + at, .other = "text ", .cap = length});
        const int keyed = cellul.starts(&(CatenaFinitaCfg){.src = text + at, .other = "key ", .cap = length});
        if (typed || keyed)
        {
            char line[CLI_MACRO_BYTES];
            const unsigned long long before = typed ? (sizeof("text ") - 1u) : (sizeof("key ") - 1u);
            const unsigned long long bytes = macro_line_read(text + at + before, length - before, line);
            const ViewInput input = typed ? (ViewInput){.type = VIEW_TEXT, .text = line, .length = bytes}
                                          : (ViewInput){.type = EDITOR_VIEW_KEY, .name = line};
            char why[ERR_MSG_MAX_LEN];
            VerbaLinea err_msg = {why, sizeof(why), 0ULL};
            if (!cli_column_input(key, &input))
            {
                (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = &input,
                                 .err_msg = &err_msg);
            }
        }
        at += length + 1ULL;
    }
}

// The macro played in the view on display. A word that is a number gives the count of the plays, and any other word
// names a retained macro. With no name the macro recorded last plays
static int macro_play(const CliViewCommandsCfg *args)
{
    unsigned long long times = 1ULL;
    const char *name = NULL;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = args->words[at], .cap = PATH_MAX_LEN});
        unsigned long long end = 0ULL;
        const unsigned long long number = EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = args->words[at],
                                                     .at = 0ULL, .size = size, .end = &end);
        const int counts = (size != 0ULL) && (end == size);
        times = counts ? number : times;
        name = counts ? name : args->words[at];
    }
    char retained[CLI_MACRO_BYTES];
    const char *text = s_text;
    if (name != NULL)
    {
        char key[NAME_MAX_LEN];
        StateEntries entries = macro_entries();
        text = macro_setting(MACRO_KEY, name, key)
                   ? state_entry_value(&(StateEntryCfg){
                         .entries = &entries, .key = key, .out = retained, .capacity = sizeof(retained)})
                   : NULL;
        state_entries_release(&(StateEntriesCfg){.entries = &entries});
    }
    if ((text == NULL) || (text[0] == '\0'))
    {
        return macro_refused((name != NULL) ? "window-notice.no-macro-named" : "window-notice.no-macro");
    }
    const int displayed = editor_view_displayed();
    char view[NAME_MAX_LEN];
    // the view on display is among the views where it is not negative
    if ((displayed < 0) || !editor_view_key(&(ViewAtCfg){.at = (unsigned int)displayed, .key_out = view}))
    {
        return macro_refused("editor.no-file");
    }
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = CLI_MACRO_BYTES});
    for (unsigned long long played = 0ULL; played < times; played += 1ULL)
    {
        macro_inputs(view, text, size);
    }
    s_played = 1;
    return 1;
}

int cli_macro_commands_played_taken(void)
{
    const int played = s_played;
    s_played = 0;
    return played;
}

// ---- the retained macros ----

static int macro_retain(const CliViewCommandsCfg *args)
{
    char key[NAME_MAX_LEN];
    if (s_length == 0ULL)
    {
        return macro_refused("macro.none");
    }
    if (!macro_setting(MACRO_KEY, args->words[0], key))
    {
        return EMBED_CALL(cli_view_commands.ask, CliViewCommandsCfg, .name = args->name);
    }
    EMBED_CALL(saved_setting.save, SavedSettingCfg, .key = key, .value = s_text);
    return 1;
}

// the retained macro of the first word taken out of the settings, with its keys
static int macro_forget(const CliViewCommandsCfg *args)
{
    char key[NAME_MAX_LEN];
    char keys[NAME_MAX_LEN];
    if (!macro_setting(MACRO_KEY, args->words[0], key) || !macro_setting(MACRO_KEYS_KEY, args->words[0], keys))
    {
        return macro_refused("window-notice.no-macro-named");
    }
    EMBED_CALL(saved_setting.save, SavedSettingCfg, .key = key, .value = NULL);
    EMBED_CALL(saved_setting.save, SavedSettingCfg, .key = keys, .value = NULL);
    (void)macro_bound(args->words[0], NULL);
    return 1;
}

// the retained macro of the first word with the keys of the second, or with none where there is no second word
static int macro_keys(const CliViewCommandsCfg *args)
{
    const char *const keys = (args->count > 1u) ? args->words[1] : NULL;
    char key[NAME_MAX_LEN];
    if (!macro_setting(MACRO_KEYS_KEY, args->words[0], key) || !macro_bound(args->words[0], keys))
    {
        return macro_refused("macro.keys-full");
    }
    EMBED_CALL(saved_setting.save, SavedSettingCfg, .key = key, .value = keys);
    return 1;
}

// The rows of the retained macros of `entries`, MACRO_ROWS of them at max, each with the command `command`. The text
// `before` goes before the name of each, and a line before the first row where `lined`
static void macro_rows(const StateEntries *entries, const char *command, const char *before, int lined)
{
    unsigned int rows = 0u;
    for (unsigned int at = 0u; (at < entries->count) && (rows < MACRO_ROWS); at += 1u)
    {
        char key[PATH_MAX_LEN];
        const char *const read =
            state_entry_key(&(StateEntryCfg){.entries = entries, .at = at, .out = key, .capacity = sizeof(key)});
        if ((read == NULL) || !cellul.starts(&(CatenaFinitaCfg){.src = read, .other = MACRO_KEY, .cap = PATH_MAX_LEN}))
        {
            continue;
        }
        const char *const name = read + sizeof(MACRO_KEY) - 1u;
        if (lined && (rows == 0u))
        {
            menus_own_line();
        }
        char label[LABEL_MAX_LEN];
        VerbaLinea line = {label, sizeof(label), 0ULL};
        mmgr_line_put(&line, before);
        mmgr_line_put(&line, (before[0] != '\0') ? "  " : "");
        mmgr_line_put(&line, name);
        if (mmgr_line_finish(&line) != 0ULL)
        {
            menus_own_row(&(MenusCfg){
                .item = &(CommandLineItem){
                    .label = label, .command = command, .keys = "", .args = name, .needs = "", .checks = ""}});
            rows += 1u;
        }
    }
}

void cli_macro_commands_rows(void)
{
    StateEntries entries = macro_entries();
    macro_rows(&entries, "macro-play", "", 0);
    CommandLineItem forget;
    if (menus_named(&(MenusCfg){.name = "macro-forget", .item = &forget}))
    {
        macro_rows(&entries, "macro-forget", forget.label, 1);
    }
    state_entries_release(&(StateEntriesCfg){.entries = &entries});
}

// ---- the table ----

int cli_macro_commands_command(const CliViewCommandsCfg *args)
{
    // `least` is the count of the words that the command needs
    static const struct
    {
        const char *name;
        unsigned int least;
        int (*run)(const CliViewCommandsCfg *args);
    } s_commands[] = {
        {"macro-forget", 1u, macro_forget}, {"macro-keys", 1u, macro_keys},     {"macro-play", 0u, macro_play},
        {"macro-record", 0u, macro_record}, {"macro-retain", 1u, macro_retain},
    };
    for (unsigned int at = 0u; at < sizeof(s_commands) / sizeof(s_commands[0]); at += 1u)
    {
        if (macro_is(args->name, s_commands[at].name))
        {
            *args->ran_out = (args->count < s_commands[at].least)
                                 ? EMBED_CALL(cli_view_commands.ask, CliViewCommandsCfg, .name = args->name)
                                 : s_commands[at].run(args);
            return 1;
        }
    }
    return 0;
}
