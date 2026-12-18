// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// scripts.h: the script plugins. Each one's code runs in a Node process of its own, the host. The window starts it with
// Node's permission model, as it starts a language server. An ask starts the host where it does not run, and the answer
// comes back. A quiet stores the state that the plugin keeps and stops the host, and the next start hands that state
// back. The overseer holds each host to the resources of its plugin.json (scripts.c, host.js)
//
// plugin.json's `resources` gives `memoryMiB` of working set, `cpuPercent` of one processor and `askSeconds` for one
// ask. Each is optional, and CLI_SCRIPTS_MEMORY_MIB, CLI_SCRIPTS_CPU_PERCENT and CLI_SCRIPTS_ASK_SECONDS stand in for
// one that is absent
#ifndef SCRIPTS_H
#define SCRIPTS_H
#include "../../../../includes/command_line/cli_internal.h"
#include "embed_dispatch_layout.h"

#ifdef __cplusplus
extern "C"
{
#endif

    typedef struct CliScriptsCfg CliScriptsCfg;

// the most hosts that run at once and the resources of a plugin that names none. Then how long a host stays quiet
// before it stops, in milliseconds
#define CLI_SCRIPTS_HOSTS 8u
#define CLI_SCRIPTS_MEMORY_MIB 512ULL
#define CLI_SCRIPTS_CPU_PERCENT 100u
#define CLI_SCRIPTS_ASK_SECONDS 30ULL
#define CLI_SCRIPTS_QUIET_MS 30000ULL
// the most plugins whose asks have a record of their time
#define CLI_SCRIPTS_TIMED 256u

    // The time of one plugin's asks: its id and the count of its asks. Then the milliseconds of all of them, and the
    // milliseconds of its slowest ask
    typedef struct
    {
        char id[CLI_NAME_MAX_LEN];
        unsigned long long asks;
        unsigned long long spent_ms;
        unsigned long long most_ms;
    } CliScriptsTimed;

// the values of an ask's `source`: a command that the plugin registered, an event that it listens to, and a message of
// its server
#define CLI_SCRIPTS_COMMAND 0u
#define CLI_SCRIPTS_EVENT 1u
#define CLI_SCRIPTS_SERVER 2u

// The rights of a plugin.json, in the order of the store. The plugin reads the tree's files, writes them, reaches
// hosts on the network, and keeps secrets in the system's keychain. It also asks orior to start programs. Then the
// reader's answer for one right. The window did not ask yet, the reader refused the right, or the reader allowed it
#define CLI_SCRIPTS_READS 0u
#define CLI_SCRIPTS_WRITES 1u
#define CLI_SCRIPTS_REACHES 2u
#define CLI_SCRIPTS_SECRETS 3u
#define CLI_SCRIPTS_STARTS 4u
#define CLI_SCRIPTS_RIGHTS 5u
#define CLI_SCRIPTS_UNASKED 0u
#define CLI_SCRIPTS_REFUSED 1u
#define CLI_SCRIPTS_ALLOWED 2u

    typedef struct CliScriptsRightsCfg CliScriptsRightsCfg;
    // plugins.h gives its members
    typedef struct CliPluginsEachIdCfg CliPluginsEachIdCfg;

    // whether the list of the right `right` in the plugin.json of `id` names `name`. For reads and writes, `name` is a
    // path from the tree's top with `/` between its names. For reaches, `name` is a host. For secrets, `name` is a key,
    // and an item `*` names every key (scripts_rights.c)
    int cli_scripts_rights_named(const CliScriptsRightsCfg *args);
    // the reader's answer for the right `right` of the plugin `id`, from the store in plugin_state/<id>.rights.json
    unsigned int cli_scripts_rights_answer(const CliScriptsRightsCfg *args);
    // the answer `answer` for the right `right` of the plugin `id` put in the store: 1, or 0 with why given
    int cli_scripts_rights_answer_set(const CliScriptsRightsCfg *args);
    // The rights that the plugin.json of `id` declares, a bit at 1 << right for each list that holds an item. Then the
    // name of the right `right` as plugin.json writes it, empty for no such right
    unsigned int cli_scripts_rights_declared(const CliScriptsRightsCfg *args);
    const char *cli_scripts_rights_right_name(const CliScriptsRightsCfg *args);
    // the id of each plugin whose plugin.json declares a right, passed to `each` with `context`, in the order of the
    // plugins. A reader's plugin that takes the place of one that comes with orior comes after it
    void cli_scripts_rights_plugins_each(const CliPluginsEachIdCfg *args);

    struct CliScriptsRightsCfg
    {
        const char *id;
        unsigned int right;
        const char *name;
        unsigned int answer;
        VerbaLinea *err_msg;
    };

    typedef struct
    {
        int (*named)(const CliScriptsRightsCfg *args);
        unsigned int (*answer)(const CliScriptsRightsCfg *args);
        int (*answer_set)(const CliScriptsRightsCfg *args);
        unsigned int (*declared)(const CliScriptsRightsCfg *args);
        const char *(*right_name)(const CliScriptsRightsCfg *args);
    } CliScriptsRightsNs;
    EMBED_TABLE_LAYOUT(CliScriptsRightsNs, named, answer, answer_set, declared, right_name);
    EMBED_TABLE_STORAGE CliScriptsRightsNs cli_scripts_rights EMBED_UNUSED = {
        .named = cli_scripts_rights_named,
        .answer = cli_scripts_rights_answer,
        .answer_set = cli_scripts_rights_answer_set,
        .declared = cli_scripts_rights_declared,
        .right_name = cli_scripts_rights_right_name,
    };

    typedef struct
    {
        void (*plugins_each)(const CliPluginsEachIdCfg *args);
    } CliScriptsRightsEachNs;
    EMBED_TABLE_LAYOUT(CliScriptsRightsEachNs, plugins_each);
    EMBED_TABLE_STORAGE CliScriptsRightsEachNs cli_scripts_rights_each EMBED_UNUSED = {
        .plugins_each = cli_scripts_rights_plugins_each,
    };

    typedef struct CliScriptsTreeCfg CliScriptsTreeCfg;
    typedef struct CliScriptsQuestionCfg CliScriptsQuestionCfg;

    // the tree that a plugin's files calls read and write in, a copy of `root` kept, none where `root` is NULL
    // (scripts_calls.c)
    void cli_scripts_set_tree(const CliScriptsTreeCfg *args);
    // A call that needs a right that the reader did not answer yet waits, and the window asks the reader in a dialog.
    // The question of the first such call goes into `title` and `body`, once for each question: 1, or 0 where no
    // question waits or one shows now. Then the reader's answer `answer` to the question that shows. An allow or a
    // refusal goes into the store, and each call of that right gets its answer. CLI_SCRIPTS_UNASKED refuses those
    // calls and stores nothing
    int cli_scripts_question(const CliScriptsQuestionCfg *args);
    void cli_scripts_question_answered(const CliScriptsQuestionCfg *args);

    struct CliScriptsTreeCfg
    {
        const char *root;
    };

    struct CliScriptsQuestionCfg
    {
        VerbaLinea *title;
        VerbaLinea *body;
        unsigned int answer;
    };

    typedef struct CliScriptsWindowCfg CliScriptsWindowCfg;

// the most plugins whose chromes the window shows at once. Then the most bytes of a badge and of an accent, each with
// its end. Last, the most bytes of the badges of every plugin, with two spaces between them
#define CLI_SCRIPTS_CHROMES 16u
#define CLI_SCRIPTS_BADGE 256u
#define CLI_SCRIPTS_ACCENT 16u
#define CLI_SCRIPTS_BADGES (CLI_SCRIPTS_CHROMES * (CLI_SCRIPTS_BADGE + 2u))

    // The window's part of the plugins' calls (scripts_calls.c). At its start, the window gives `woken`, which wakes
    // its thread as a call gives the window work. Then the window takes the open of a file that a plugin asks for,
    // once, on its thread. The path goes into `path_out`, sized for CLI_PATH_MAX_LEN. The line goes into `line_out` and
    // the column into `column_out`, each from 0, the column in UTF-16 units. 1, or 0 where no open waits
    void cli_scripts_window_begin(const CliScriptsWindowCfg *args);
    int cli_scripts_window_opened(const CliScriptsWindowCfg *args);
    // The calls of theme.colors that wait for the window, which answers them on its thread: first their count. Then
    // each of them answered with `colors_length` bytes of `colors`, a JSON object of the palette's colors by their
    // names, and none waits after
    unsigned int cli_scripts_window_colors_asked(void);
    void cli_scripts_window_colors_answered(const CliScriptsWindowCfg *args);
    // The plugins' chromes, where one changed after the last take. The badges go into `badge_out`, sized for
    // CLI_SCRIPTS_BADGES, two spaces between them. The accent of the last plugin that set one goes into `accent_out`,
    // sized for CLI_SCRIPTS_ACCENT, empty for none. 1, or 0 where no chrome changed and the call writes nothing
    int cli_scripts_window_chrome(const CliScriptsWindowCfg *args);

    struct CliScriptsWindowCfg
    {
        void (*woken)(void);
        char *path_out;
        unsigned long long *line_out;
        unsigned long long *column_out;
        const char *colors;
        unsigned long long colors_length;
        char *badge_out;
        char *accent_out;
    };

    typedef struct
    {
        void (*begin)(const CliScriptsWindowCfg *args);
        int (*opened)(const CliScriptsWindowCfg *args);
        void (*colors_answered)(const CliScriptsWindowCfg *args);
        int (*chrome)(const CliScriptsWindowCfg *args);
    } CliScriptsWindowNs;
    EMBED_TABLE_LAYOUT(CliScriptsWindowNs, begin, opened, colors_answered, chrome);
    EMBED_TABLE_STORAGE CliScriptsWindowNs cli_scripts_window EMBED_UNUSED = {
        .begin = cli_scripts_window_begin,
        .opened = cli_scripts_window_opened,
        .colors_answered = cli_scripts_window_colors_answered,
        .chrome = cli_scripts_window_chrome,
    };

// the most bytes of a mark's text, with its end. Then the most marks of one plugin on one file, and the most files
// that hold the marks of a plugin at once
#define CLI_SCRIPTS_MARK_TEXT 512u
#define CLI_SCRIPTS_MARKS 1024u
#define CLI_SCRIPTS_MARKED 64u

    // One mark of a plugin: its line, from 0, and its text, one line
    typedef struct
    {
        unsigned long long line;
        char text[CLI_SCRIPTS_MARK_TEXT];
    } CliScriptsMark;

    typedef struct CliScriptsMarksCfg CliScriptsMarksCfg;

    // The marks of the plugin `id` on the file at `path`, a path from the tree's top (scripts_marks.c). The call puts
    // the `count` marks at `marks` in the order of their lines. They take the place of the plugin's last marks on the
    // file, and no marks take the last out. 1, or 0 with why given where the pool has no cell or CLI_SCRIPTS_MARKED
    // files hold marks
    int cli_scripts_marks_set(const CliScriptsMarksCfg *args);
    // The marks of every plugin on the file at `path`, on the lines from `line` for `lines`. First their count. Then
    // the marks copied into `marks_out`, sized for `capacity`, in the order of their lines: their count
    unsigned int cli_scripts_marks_counted(const CliScriptsMarksCfg *args);
    unsigned int cli_scripts_marks_read(const CliScriptsMarksCfg *args);
    // whether a plugin changed its marks after the last step
    int cli_scripts_marks_step(void);

    struct CliScriptsMarksCfg
    {
        const char *id;
        const char *path;
        CliScriptsMark *marks;
        unsigned int count;
        unsigned long long line;
        unsigned long long lines;
        CliScriptsMark *marks_out;
        unsigned int capacity;
        VerbaLinea *err_msg;
    };

    typedef struct
    {
        unsigned int (*counted)(const CliScriptsMarksCfg *args);
        unsigned int (*read)(const CliScriptsMarksCfg *args);
    } CliScriptsMarksNs;
    EMBED_TABLE_LAYOUT(CliScriptsMarksNs, counted, read);
    EMBED_TABLE_STORAGE CliScriptsMarksNs cli_scripts_marks EMBED_UNUSED = {
        .counted = cli_scripts_marks_counted,
        .read = cli_scripts_marks_read,
    };

// The most panels that show at once, and the most tabs and the most actions of one panel. Then the most rows of one
// panel. Then the most bytes, each with its end: a panel's title, and a tab's or an action's label. Then a row's name
// or status, a row's detail, a command, and the JSON of a value. Last, the most presses that wait for the plugins, a
// power of two
#define CLI_SCRIPTS_PANELS 16u
#define CLI_SCRIPTS_PRESSES 16u
#define CLI_SCRIPTS_PANEL_PARTS 8u
#define CLI_SCRIPTS_PANEL_ROWS 4096u
#define CLI_SCRIPTS_PANEL_TITLE 128u
#define CLI_SCRIPTS_PANEL_LABEL 64u
#define CLI_SCRIPTS_PANEL_NAME 256u
#define CLI_SCRIPTS_PANEL_DETAIL 512u
#define CLI_SCRIPTS_PANEL_COMMAND 128u
#define CLI_SCRIPTS_PANEL_VALUE 512u

// A row's type: a heading, an item under it, or a field that the reader types into. A field's name is the key of its
// text in the fields of a press. Its status is its label, and its detail is its text
#define CLI_SCRIPTS_ROW_HEADING 0u
#define CLI_SCRIPTS_ROW_ITEM 1u
#define CLI_SCRIPTS_ROW_FIELD 2u

// What a press sends its command from: a row, a tab of the head, or an action of the head. Last, the field that has
// the keys, as Enter sends it
#define CLI_SCRIPTS_PRESS_ROW 0u
#define CLI_SCRIPTS_PRESS_TAB 1u
#define CLI_SCRIPTS_PRESS_ACTION 2u
#define CLI_SCRIPTS_PRESS_FOCUSED 3u

// what a step of the panels finds: a panel changed, and a panel came that did not show before
#define CLI_SCRIPTS_PANELS_MOVED 1u
#define CLI_SCRIPTS_PANELS_CAME 2u

// no panel
#define CLI_SCRIPTS_PANEL_NONE CLI_SCRIPTS_PANELS

    // One tab or action of a panel's head: its label, and the command that a press sends with its value as JSON. Last,
    // whether the head lights the tab. The head never lights an action
    typedef struct
    {
        char label[CLI_SCRIPTS_PANEL_LABEL];
        char command[CLI_SCRIPTS_PANEL_COMMAND];
        char value[CLI_SCRIPTS_PANEL_VALUE];
        int chosen;
    } CliScriptsPanelPart;

    // One row of a panel: its type, and whether it failed. A field also has whether it shows a star for each
    // character, and whether it has the keys, which a row's read gives. Then its name, its status and its detail, each
    // one line. Last, the command that a press sends with its value as JSON, the command empty where a press sends none
    typedef struct
    {
        unsigned int type;
        int failed;
        int secret;
        int focused;
        char name[CLI_SCRIPTS_PANEL_NAME];
        char status[CLI_SCRIPTS_PANEL_NAME];
        char detail[CLI_SCRIPTS_PANEL_DETAIL];
        char command[CLI_SCRIPTS_PANEL_COMMAND];
        char value[CLI_SCRIPTS_PANEL_VALUE];
    } CliScriptsPanelRow;

    typedef struct CliScriptsPanelsCfg CliScriptsPanelsCfg;

    // The panels that the script plugins show, which the window draws in the Plugins tool (scripts_panels.c).
    //
    // The panel `panel` of the plugin `id` shown with its title, its `tab_count` tabs, its `action_count` actions and
    // its `row_count` rows. It takes the whole place of the plugin's last show of the panel. A panel that did not show
    // before comes after the last, and goes on display. 1, or 0 with why given where the pool has no cell or
    // CLI_SCRIPTS_PANELS panels show
    int cli_scripts_panels_show(const CliScriptsPanelsCfg *args);
    // The panel `panel` of the plugin `id` hidden, where it shows. The panel before it is on display where it was
    void cli_scripts_panels_hide(const CliScriptsPanelsCfg *args);
    // What changed after the last step, CLI_SCRIPTS_PANELS_MOVED and CLI_SCRIPTS_PANELS_CAME or 0, and nothing after
    unsigned int cli_scripts_panels_step(void);
    // how many panels show, and the panel on display, CLI_SCRIPTS_PANEL_NONE for none
    unsigned int cli_scripts_panels_count(void);
    unsigned int cli_scripts_panels_displayed(void);
    // the panel `at` put on display
    void cli_scripts_panels_choose(const CliScriptsPanelsCfg *args);
    // the title of the panel `at` into `title_out`, sized for CLI_SCRIPTS_PANEL_TITLE: 1, or 0 past the last
    int cli_scripts_panels_title(const CliScriptsPanelsCfg *args);
    // The tabs of the panel on display, or its actions where `actions`, copied into `parts_out`, sized for
    // CLI_SCRIPTS_PANEL_PARTS: their count
    unsigned int cli_scripts_panels_parts(const CliScriptsPanelsCfg *args);
    // how many rows the panel on display has, and its row `at` copied into `row_out`: 1, or 0 past the last
    unsigned int cli_scripts_panels_rows(void);
    int cli_scripts_panels_row(const CliScriptsPanelsCfg *args);
    // The press of the row, the tab or the action `at` of the panel on display, by `source`. A worker thread asks the
    // plugin's command with the value and the panel's fields, and a notice tells where the ask fails. A press on a
    // field gives it the keys and sends nothing, and `keys_out` gets 1 where the caller gives it. 1, or 0 where the
    // press sends no command or CLI_SCRIPTS_PRESSES presses wait
    int cli_scripts_panels_press(const CliScriptsPanelsCfg *args);
    // The `size` bytes of `text` typed into the field that has the keys, up to the first control character. A text
    // that does not fit the field's CLI_SCRIPTS_PANEL_DETAIL bytes changes nothing
    void cli_scripts_panels_type(const CliScriptsPanelsCfg *args);
    // The key `name` given to the field that has the keys. Backspace erases its last character, Tab gives the keys to
    // the next field, and Enter sends the field's command. 1 where the call takes the key, or 0
    int cli_scripts_panels_key(const CliScriptsPanelsCfg *args);
    // every panel's cell let go as the program ends
    void cli_scripts_panels_end(void);

    struct CliScriptsPanelsCfg
    {
        const char *id;
        const char *panel;
        const char *title;
        const CliScriptsPanelPart *tabs;
        unsigned int tab_count;
        const CliScriptsPanelPart *actions;
        unsigned int action_count;
        const CliScriptsPanelRow *rows;
        unsigned int row_count;
        unsigned int at;
        unsigned int source;
        int on;
        const char *text;
        unsigned long long size;
        const char *name;
        char *title_out;
        CliScriptsPanelPart *parts_out;
        CliScriptsPanelRow *row_out;
        int *keys_out;
        VerbaLinea *err_msg;
    };

    typedef struct
    {
        int (*show)(const CliScriptsPanelsCfg *args);
        void (*hide)(const CliScriptsPanelsCfg *args);
        void (*choose)(const CliScriptsPanelsCfg *args);
        int (*title)(const CliScriptsPanelsCfg *args);
        unsigned int (*parts)(const CliScriptsPanelsCfg *args);
        int (*row)(const CliScriptsPanelsCfg *args);
        int (*press)(const CliScriptsPanelsCfg *args);
        void (*type)(const CliScriptsPanelsCfg *args);
        int (*key)(const CliScriptsPanelsCfg *args);
    } CliScriptsPanelsNs;
    EMBED_TABLE_LAYOUT(CliScriptsPanelsNs, show, hide, choose, title, parts, row, press, type, key);
    EMBED_TABLE_STORAGE CliScriptsPanelsNs cli_scripts_panels EMBED_UNUSED = {
        .show = cli_scripts_panels_show,
        .hide = cli_scripts_panels_hide,
        .choose = cli_scripts_panels_choose,
        .title = cli_scripts_panels_title,
        .parts = cli_scripts_panels_parts,
        .row = cli_scripts_panels_row,
        .press = cli_scripts_panels_press,
        .type = cli_scripts_panels_type,
        .key = cli_scripts_panels_key,
    };

    typedef struct
    {
        void (*set_tree)(const CliScriptsTreeCfg *args);
    } CliScriptsTreeNs;
    EMBED_TABLE_LAYOUT(CliScriptsTreeNs, set_tree);
    EMBED_TABLE_STORAGE CliScriptsTreeNs cli_scripts_tree EMBED_UNUSED = {
        .set_tree = cli_scripts_set_tree,
    };

    typedef struct
    {
        int (*question)(const CliScriptsQuestionCfg *args);
        void (*answered)(const CliScriptsQuestionCfg *args);
    } CliScriptsQuestionNs;
    EMBED_TABLE_LAYOUT(CliScriptsQuestionNs, question, answered);
    EMBED_TABLE_STORAGE CliScriptsQuestionNs cli_scripts_question_table EMBED_UNUSED = {
        .question = cli_scripts_question,
        .answered = cli_scripts_question_answered,
    };

    // the bytes of host.js, built into the program by bundle/plugins_bundle.c, and their count
    extern const unsigned char g_cli_scripts_host[];
    extern const unsigned long long g_cli_scripts_host_size;

    // The ask `name` of the `source` given to the plugin `id`, with `length` bytes of JSON `value`, "null" where it
    // has none. A press of a panel also gives `fields_length` bytes of `fields`, a JSON object of the panel's fields.
    // The host starts first where it does not run. The answer's JSON goes into `answer`. 1, or 0 with why given.
    //
    // An ask past the plugin's seconds ends the host and posts a notice of the end. A host that ends during its ask
    // posts the same notice. The ask then gives 0 with no why
    int cli_scripts_ask(const CliScriptsCfg *args);
    // The time of the asks of each plugin since the program started, slowest first. The slowest plugin is the plugin
    // whose code took the most milliseconds over all its asks. The records go into `timed_out`, sized for
    // CLI_SCRIPTS_TIMED, and the call gives their count. The count is 0 where the pool has no cell for the sort. The
    // asks of plugins past CLI_SCRIPTS_TIMED have no record. Their count goes into `untimed_out`
    unsigned int cli_scripts_timed(const CliScriptsCfg *args);
    // the host of the plugin `id` stopped where it runs, and the state that the plugin keeps stored first
    void cli_scripts_stop(const CliScriptsCfg *args);
    // whether the host of the plugin `id` runs
    int cli_scripts_running(const CliScriptsCfg *args);
    // each host quiet for CLI_SCRIPTS_QUIET_MS at `now_ms` stopped, its state stored first
    void cli_scripts_quiet(const CliScriptsCfg *args);
    // every host stopped as the program ends, each state stored first. Then the cells of the panels go back
    void cli_scripts_end(void);

    struct CliScriptsCfg
    {
        const char *id;
        unsigned int source;
        const char *name;
        const char *value;
        unsigned long long length;
        const char *fields;
        unsigned long long fields_length;
        VerbaLinea *answer;
        VerbaLinea *err_msg;
        unsigned long long now_ms;
        CliScriptsTimed *timed_out;
        unsigned long long *untimed_out;
    };

    typedef struct
    {
        int (*ask)(const CliScriptsCfg *args);
        void (*stop)(const CliScriptsCfg *args);
        int (*running)(const CliScriptsCfg *args);
        void (*quiet)(const CliScriptsCfg *args);
        unsigned int (*timed)(const CliScriptsCfg *args);
    } CliScriptsNs;
    EMBED_TABLE_LAYOUT(CliScriptsNs, ask, stop, running, quiet, timed);
    EMBED_TABLE_STORAGE CliScriptsNs cli_scripts EMBED_UNUSED = {
        .ask = cli_scripts_ask,
        .stop = cli_scripts_stop,
        .running = cli_scripts_running,
        .quiet = cli_scripts_quiet,
        .timed = cli_scripts_timed,
    };

#ifdef __cplusplus
}
#endif

#endif
