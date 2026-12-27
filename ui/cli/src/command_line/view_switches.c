// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// view_switches.c: the switches of the views as one table, each with its command, its setting, and its state where no
// setting names it. A command turns its switch by its word, or to the other state with no word, and saves the setting
#include "view_switches.h"

#include "../../../../includes/program/command_line/saved_setting.h"
#include "item_commands.h"
#include "pane_commands.h"

#include "../../../../includes/program/command_line/command_line.h"

#define SWITCHES 24u

static const struct
{
    const char *name;
    const char *key;
    int first;
} s_switches[SWITCHES] = {
    {"auto-collapse", "panes.auto", 1},
    {"auto-detect-color-scheme", "auto-detect-color-scheme", 0},
    {"auto-save", "autosave", 0},
    {"bracket-pairs", "bracket-pairs", 0},
    {"column-mode", "column-mode", 0},
    {"final-newline", "final-newline", 0},
    {"flick-scroll", "flick-scroll", 0},
    {"focus-follows", "focus-follows", 0},
    {"format-on-save", "format-on-save", 0},
    {"hide-comments", "hide-comments", 0},
    {"operator-next-line", "operator-next-line", 0},
    {"parameter-hints", "parameter-hints", 0},
    {"past-ends", "past-ends", 0},
    {"render-whitespace", "render-whitespace", 0},
    {"rulers", "margin", 0},
    {"side-tabs", "side-tabs", 0},
    {"smooth-scroll", "smooth-scroll", 1},
    {"sticky-scroll", "sticky", 1},
    {"strip-edge", "strip-edge", 0},
    {"system-title", "system-title", 0},
    {"toolbar", "toolbar", 1},
    {"trim", "trim", 0},
    {"type-hints", "type-hints", 0},
    {"word-wrap", "word-wrap", 0},
};

// whether each switch is away from its first state
static int s_turned[SWITCHES];

// whether `one` reads `other` whole
static int switch_is(const char *one, const char *other)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = one, .other = other, .cap = LABEL_MAX_LEN});
}

// the place of the switch whose command is `name`, SWITCHES where none is
static unsigned int switch_named(const char *name)
{
    unsigned int at = 0u;
    while ((at < SWITCHES) && !switch_is(name, s_switches[at].name))
    {
        at += 1u;
    }
    return at;
}

// whether the switch at `at` is on
static int switch_on(unsigned int at)
{
    return s_switches[at].first != s_turned[at];
}

void cli_view_switches_begin(void)
{
    for (unsigned int at = 0u; at < SWITCHES; at += 1u)
    {
        s_turned[at] = 0;
    }
}

int cli_view_switches_setting(const CliViewSwitchesCfg *args)
{
    for (unsigned int at = 0u; at < SWITCHES; at += 1u)
    {
        if (switch_is(args->key, s_switches[at].key))
        {
            const int on =
                (args->value != EMBED_NULL) && (switch_is(args->value, "true") || switch_is(args->value, "on"));
            s_turned[at] = on != s_switches[at].first;
            return 1;
        }
    }
    return 0;
}

int cli_view_switches_checked(const CliViewSwitchesCfg *args)
{
    const unsigned int at = switch_named(args->name);
    if (at == SWITCHES)
    {
        return 0;
    }
    *args->on_out = switch_on(at);
    return 1;
}

// The settings that take words and no switch, each with the max count of its words
static const struct
{
    const char *name;
    unsigned int most;
} s_worded[2] = {
    {"continuation", 3u},
    {"doc-margin", 1u},
};

// the words of `args` saved as the setting of its command, `most` of them at max, a space between them
static int switch_words_saved(const CliViewCommandsCfg *args, unsigned int most)
{
    if (args->count == 0u)
    {
        return EMBED_CALL(cli_view_commands.ask, CliViewCommandsCfg, .name = args->name);
    }
    char value[PATH_MAX_LEN];
    VerbaLinea line = {value, EMBED_SIZEOF(value), 0ULL};
    for (unsigned int at = 0u; (at < args->count) && (at < most); at += 1u)
    {
        mmgr_line_put(&line, (at != 0u) ? " " : "");
        mmgr_line_put(&line, args->words[at]);
    }
    if (mmgr_line_finish(&line) == 0ULL)
    {
        return EMBED_CALL(cli_view_commands.ask, CliViewCommandsCfg, .name = args->name);
    }
    EMBED_CALL(saved_setting.save, SavedSettingCfg, .key = args->name, .value = value);
    return 1;
}

int cli_view_switches_command(const CliViewCommandsCfg *args)
{
    for (unsigned int at = 0u; at < EMBED_SIZEOF(s_worded) / EMBED_SIZEOF(s_worded[0]); at += 1u)
    {
        if (switch_is(args->name, s_worded[at].name))
        {
            *args->ran_out = switch_words_saved(args, s_worded[at].most);
            return 1;
        }
    }
    const unsigned int at = switch_named(args->name);
    if (at == SWITCHES)
    {
        return cli_pane_commands_command(args) || cli_item_commands_command(args);
    }
    const int on = EMBED_CALL(cli_view_commands.switched, CliViewCommandsCfg, .words = args->words,
                              .count = args->count, .on = switch_on(at));
    s_turned[at] = on != s_switches[at].first;
    EMBED_CALL(saved_setting.save, SavedSettingCfg, .key = s_switches[at].key, .value = on ? "true" : "false");
    *args->ran_out = 1;
    return 1;
}
