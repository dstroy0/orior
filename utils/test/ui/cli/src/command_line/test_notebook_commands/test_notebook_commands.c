// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_notebook_commands.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/notebook_commands.c
//
// The start of a program, the kernels and the menu of a cell are stand-ins that keep what they get. Thus no case starts
// reddo or a kernel
#include "base/system_calls/command_line_base.h"
#include "base/system_calls/system_calls.h"
#include "includes/develop/editor/view.h"
#include "program/command_line/command_line.h"
#include "text/messages/messages.h"
#include "ui/cli/src/command_line/notebook_commands.h"
#include "ui/cli/src/notebooks/notebook_cells.h"
#include "ui/cli/src/notebooks/notebook_edit.h"
#include "ui/cli/src/notebooks/notebook_kernel.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static const char s_notebook[] =
    "{\"cells\":[{\"cell_type\":\"code\",\"execution_count\":null,\"metadata\":{},\"outputs\":[],\"source\":[\"x = "
    "1\"]}],\"metadata\":{},\"nbformat\":4,\"nbformat_minor\":5}\n";

// ---- the stand-ins ----

static char s_tree[PATH_MAX_LEN];
static const char *s_root;
static char s_notice[ERR_MSG_MAX_LEN];
static char s_asked[64];
// the program and the file of a start, the width that it gets, and whether it starts
static char s_program[PATH_MAX_LEN];
static char s_file[PATH_MAX_LEN];
static char s_wide[16];
static int s_starts;
// the notebook and the word of a call of the kernels or of the menu, and its answer
static char s_key[NAME_MAX_LEN];
static char s_word[64];
static const char *s_why;
static int s_answer;

static void text_kept(char *out, unsigned long long capacity, const char *text)
{
    VerbaLinea line = {out, (embed_word)capacity, 0ULL};
    mmgr_line_put(&line, text);
    (void)mmgr_line_finish(&line);
}

static void notice_given(const NoticesCfg *args)
{
    text_kept(s_notice, EMBED_SIZEOF(s_notice), args->text);
}

static const char *root_given(void)
{
    return s_root;
}

static int ask_given(const CliViewCommandsCfg *args)
{
    text_kept(s_asked, EMBED_SIZEOF(s_asked), args->name);
    return 1;
}

static int started_given(const WordsIdCtx *args)
{
    text_kept(s_program, EMBED_SIZEOF(s_program), args->words[0]);
    text_kept(s_file, EMBED_SIZEOF(s_file), args->words[1]);
    text_kept(s_wide, EMBED_SIZEOF(s_wide), (args->count > 1u) ? args->settings[1].value : "");
    return s_starts;
}

static int pick_given(const CliNotebookKernelPickCfg *args)
{
    text_kept(s_key, EMBED_SIZEOF(s_key), args->key);
    text_kept(s_word, EMBED_SIZEOF(s_word), args->name);
    mmgr_line_put(args->err_msg, s_why);
    return s_answer;
}

static int named_given(const CliNotebookEditMenuCfg *args)
{
    return cli_notebook_edit_menu.named(args);
}

static unsigned int s_cell;
static unsigned int s_output;

static int add_given(const CliNotebookEditCellCfg *args)
{
    text_kept(s_key, EMBED_SIZEOF(s_key), args->key);
    s_cell = args->cell;
    return s_answer;
}

static int all_given(const CliNotebookKernelRunCfg *args)
{
    text_kept(s_key, EMBED_SIZEOF(s_key), args->key);
    text_kept(s_word, EMBED_SIZEOF(s_word), "all");
    return s_answer;
}

static int stop_given(const CliNotebookKernelStopCfg *args)
{
    text_kept(s_key, EMBED_SIZEOF(s_key), args->key);
    text_kept(s_word, EMBED_SIZEOF(s_word), "stop");
    mmgr_line_put(args->err_msg, s_answer ? "" : s_why);
    return s_answer;
}

static int restart_all_given(const CliNotebookKernelRunCfg *args)
{
    const int restarted = all_given(args);
    text_kept(s_word, EMBED_SIZEOF(s_word), "restart all");
    return restarted;
}

static int interrupt_given(const CliNotebookKernelStopCfg *args)
{
    const int interrupted = stop_given(args);
    text_kept(s_word, EMBED_SIZEOF(s_word), "interrupt");
    return interrupted;
}

static int restart_given(const CliNotebookKernelStopCfg *args)
{
    const int restarted = stop_given(args);
    text_kept(s_word, EMBED_SIZEOF(s_word), "restart");
    return restarted;
}

static int cell_given(const CliNotebookEditMenuCfg *args)
{
    s_cell = args->cell;
    s_output = args->output;
    text_kept(s_key, EMBED_SIZEOF(s_key), args->key);
    text_kept(s_word, EMBED_SIZEOF(s_word), args->menu_word);
    return s_answer;
}

static const struct
{
    int (*ask)(const CliViewCommandsCfg *args);
} s_test_view = {ask_given};
static const struct
{
    int (*started_outside)(const WordsIdCtx *args);
} s_test_words = {started_given};
static const struct
{
    int (*pick)(const CliNotebookKernelPickCfg *args);
} s_test_kernels = {pick_given};
static const struct
{
    int (*named)(const CliNotebookEditMenuCfg *args);
    int (*command)(const CliNotebookEditMenuCfg *args);
} s_test_menu = {named_given, cell_given};

static const struct
{
    int (*add)(const CliNotebookEditCellCfg *args);
} s_test_cell = {add_given};
static const struct
{
    int (*run_all)(const CliNotebookKernelRunCfg *args);
    int (*restart_run_all)(const CliNotebookKernelRunCfg *args);
} s_test_run = {all_given, restart_all_given};
static const struct
{
    int (*restart)(const CliNotebookKernelStopCfg *args);
    int (*stop)(const CliNotebookKernelStopCfg *args);
    int (*interrupt)(const CliNotebookKernelStopCfg *args);
} s_test_stop = {restart_given, stop_given, interrupt_given};

#define cli_notebook_edit_cell s_test_cell
#define cli_notebook_kernel_run s_test_run
#define cli_notebook_kernel_stop s_test_stop
#define notice_post notice_given
#define command_line_root root_given
#define cli_view_commands s_test_view
#define words_id_internal s_test_words
#define cli_notebook_kernel_pick s_test_kernels
#define cli_notebook_edit_menu s_test_menu
#include "ui/cli/src/command_line/notebook_commands.c"
#undef cli_notebook_edit_cell
#undef cli_notebook_kernel_run
#undef cli_notebook_kernel_stop
#undef notice_post
#undef command_line_root
#undef cli_view_commands
#undef words_id_internal
#undef cli_notebook_kernel_pick
#undef cli_notebook_edit_menu

// ---- the fixture ----

static void views_ended(void)
{
    while (editor_view_count() != 0u)
    {
        const unsigned int at = editor_view_count() - 1u;
        char key[NAME_MAX_LEN];
        if (editor_view_key(&(ViewAtCfg){.at = at, .key_out = key}) && notebook_modeled(key))
        {
            EMBED_CALL(cli_notebook_cells_open.close, CliNotebookCellsOpenCfg, .key = key);
        }
        view_file_close(&(ViewAtCfg){.at = at});
    }
}

void setUp(void)
{
    cli_unity_begun();
    views_ended();
    cli_unity_folder("build/notebook_tree", s_tree);
    cli_unity_file(s_tree, "a.ipynb", s_notebook);
    cli_unity_file(s_tree, "b.txt", "one\n");
    s_root = s_tree;
    s_notice[0] = '\0';
    s_asked[0] = '\0';
    s_program[0] = '\0';
    s_file[0] = '\0';
    s_wide[0] = '\0';
    s_key[0] = '\0';
    s_word[0] = '\0';
    s_starts = 1;
    s_answer = 1;
    s_why = "";
    s_shown = 0;
    s_width = 0u;
}

void tearDown(void)
{
    views_ended();
}

// the command `name` with the words `one` and `two`, EMBED_NULL for none: what it gave, -1 where the module has no
// command of the name
static int ran(const char *name, const char *one, const char *two)
{
    const char *const words[2] = {one, two};
    int answer = -1;
    (void)cli_notebook_commands_command(&(CliViewCommandsCfg){.name = name,
                                                              .words = words,
                                                              .count = (one == EMBED_NULL)   ? 0u
                                                                       : (two == EMBED_NULL) ? 1u
                                                                                             : 2u,
                                                              .root = s_tree,
                                                              .ran_out = &answer});
    return answer;
}

// whether the file on display is `path`, and whether it is a notebook
static void shows(const char *path, int modeled)
{
    char shown[PATH_MAX_LEN] = "";
    char key[NAME_MAX_LEN];
    const int displayed = editor_view_displayed();
    TEST_ASSERT_TRUE_MESSAGE(displayed >= 0, path);
    TEST_ASSERT_TRUE(view_path_at(&(ViewAtCfg){.at = (unsigned int)displayed, .path_out = shown}));
    TEST_ASSERT_EQUAL_STRING(path, shown);
    notebook_displayed(key);
    TEST_ASSERT_EQUAL_INT_MESSAGE(modeled, notebook_modeled(key), path);
}

// ---- the cases ----

void test_open_as_opens_the_file_and_turns_its_tab(void)
{
    TEST_ASSERT_EQUAL_INT(-1, ran("nowhere", EMBED_NULL, EMBED_NULL));
    // a file with no tab opens in one, as a notebook
    TEST_ASSERT_EQUAL_INT(1, ran("tab-open-as", "a.ipynb", "notebook"));
    shows("a.ipynb", 1);
    TEST_ASSERT_TRUE(cli_notebook_commands_shown_taken());
    TEST_ASSERT_FALSE(cli_notebook_commands_shown_taken());
    // the same again changes nothing, and one word turns it to text and back
    TEST_ASSERT_EQUAL_INT(1, ran("tab-open-as", "a.ipynb", "notebook"));
    shows("a.ipynb", 1);
    TEST_ASSERT_EQUAL_INT(1, ran("tab-open-as", "a.ipynb", EMBED_NULL));
    shows("a.ipynb", 0);
    TEST_ASSERT_EQUAL_INT(1, ran("tab-open-as", "a.ipynb", EMBED_NULL));
    shows("a.ipynb", 1);
    TEST_ASSERT_EQUAL_INT(1, ran("tab-open-as", "a.ipynb", "text"));
    shows("a.ipynb", 0);
    TEST_ASSERT_EQUAL_UINT(1u, editor_view_count());
    // the tab of another file goes on display again
    TEST_ASSERT_EQUAL_INT(1, ran("tab-open-as", "b.txt", "text"));
    shows("b.txt", 0);
    TEST_ASSERT_EQUAL_INT(1, ran("tab-open-as", "a.ipynb", "text"));
    shows("a.ipynb", 0);
    TEST_ASSERT_EQUAL_UINT(2u, editor_view_count());
}

void test_open_as_refuses_what_it_cannot_open(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("tab-open-as", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("tab-open-as", s_asked);
    s_asked[0] = '\0';
    // a word that is no kind asks, and opens nothing
    TEST_ASSERT_EQUAL_INT(1, ran("tab-open-as", "a.ipynb", "picture"));
    TEST_ASSERT_EQUAL_STRING("tab-open-as", s_asked);
    TEST_ASSERT_EQUAL_UINT(0u, editor_view_count());
    TEST_ASSERT_EQUAL_INT(0, ran("tab-open-as", "none.txt", "text"));
    TEST_ASSERT_EQUAL_STRING(command_line_message("window-notice.cannot-open-file"), s_notice);
    // an .ipynb whose text is no notebook stays text, and any other text is one cell of code
    s_notice[0] = '\0';
    cli_unity_file(s_tree, "c.ipynb", "one\n");
    TEST_ASSERT_EQUAL_INT(0, ran("tab-open-as", "c.ipynb", "notebook"));
    TEST_ASSERT_TRUE(s_notice[0] != '\0');
    shows("c.ipynb", 0);
    TEST_ASSERT_EQUAL_INT(1, ran("tab-open-as", "b.txt", "notebook"));
    shows("b.txt", 1);
}

// the folder `named` of the build alone on the PATH, with the program reddo in it where `there` is 1
static void path_of_reddo(const char *named, int there)
{
    char folder[PATH_MAX_LEN];
    char program[NAME_MAX_LEN];
    VerbaLinea line = mmgr_line_over(program, EMBED_SIZEOF(program));
    mmgr_line_put(&line, "reddo");
    mmgr_line_put(&line, system_facts()->program_end);
    (void)mmgr_line_finish(&line);
    cli_unity_folder(named, folder);
    if (there)
    {
        cli_unity_file(folder, program, "reddo");
    }
    (void)EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "PATH", .value = folder);
}

void test_a_skeleton_with_no_reddo_on_the_machine_gives_the_notice(void)
{
    path_of_reddo("build/notebook_no_reddo", 0);
    TEST_ASSERT_EQUAL_INT(0, ran("tab-open-as", "b.txt", "skeleton"));
    TEST_ASSERT_EQUAL_STRING("", s_program);
    TEST_ASSERT_EQUAL_STRING(command_line_message("window-notice.cannot-open-file"), s_notice);
}

void test_a_skeleton_opens_in_reddo_and_its_tab_stays_text(void)
{
    path_of_reddo("build/notebook_reddo", 1);
    cli_notebook_commands_width(1280u);
    TEST_ASSERT_EQUAL_INT(1, ran("tab-open-as", "b.txt", "skeleton"));
    TEST_ASSERT_EQUAL_STRING("b.txt", s_file);
    TEST_ASSERT_EQUAL_STRING("1280", s_wide);
    TEST_ASSERT_TRUE(cellul.has(&(CatenaFinitaCfg){.src = s_program,
                                                   .cap = EMBED_SIZEOF(s_program),
                                                   .other = "notebook_reddo/reddo",
                                                   .other_cap = EMBED_SIZEOF("notebook_reddo/reddo")}));
    shows("b.txt", 0);
    // with no window there is no width
    cli_notebook_commands_width(0u);
    TEST_ASSERT_EQUAL_INT(1, ran("tab-open-as", "b.txt", "game"));
    TEST_ASSERT_EQUAL_STRING("", s_wide);
    s_starts = 0;
    TEST_ASSERT_EQUAL_INT(0, ran("tab-open-as", "b.txt", "game"));
    TEST_ASSERT_EQUAL_STRING(command_line_message("window-notice.cannot-open-file"), s_notice);
}

void test_the_kernel_goes_to_the_notebook_on_display(void)
{
    char key[NAME_MAX_LEN];
    TEST_ASSERT_EQUAL_INT(1, ran("notebook-kernel", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("notebook-kernel", s_asked);
    TEST_ASSERT_EQUAL_INT(1, ran("tab-open-as", "a.ipynb", "notebook"));
    notebook_displayed(key);
    TEST_ASSERT_EQUAL_INT(1, ran("notebook-kernel", "python3", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(key, s_key);
    TEST_ASSERT_EQUAL_STRING("python3", s_word);
    s_answer = 0;
    s_why = "no kernel here";
    TEST_ASSERT_EQUAL_INT(0, ran("notebook-kernel", "python3", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("no kernel here", s_notice);
    s_why = "";
    TEST_ASSERT_EQUAL_INT(0, ran("notebook-kernel", "python3", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("notebook-kernel", s_notice);
}

void test_a_row_of_the_menu_of_a_cell_goes_to_its_notebook(void)
{
    char key[NAME_MAX_LEN];
    // with no view on display there is no key
    TEST_ASSERT_EQUAL_INT(1, ran("notebook-run", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("", s_key);
    TEST_ASSERT_EQUAL_INT(1, ran("tab-open-as", "a.ipynb", "notebook"));
    notebook_displayed(key);
    TEST_ASSERT_EQUAL_INT(1, ran("notebook-clear", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(key, s_key);
    TEST_ASSERT_EQUAL_STRING("notebook-clear", s_word);
    s_answer = 0;
    TEST_ASSERT_EQUAL_INT(0, ran("notebook-up", "other", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("other", s_key);
}

void test_a_cell_and_its_output_are_the_words_after_the_notebook(void)
{
    const char *const words[3] = {"key", "2", "3"};
    int answer = -1;
    (void)cli_notebook_commands_command(
        &(CliViewCommandsCfg){.name = "notebook-show-all", .words = words, .count = 3u, .ran_out = &answer});
    TEST_ASSERT_EQUAL_INT(1, answer);
    TEST_ASSERT_TRUE((s_cell == 1u) && (s_output == 2u));
    TEST_ASSERT_EQUAL_INT(1, ran("tab-open-as", "a.ipynb", "notebook"));
    char key[NAME_MAX_LEN];
    notebook_displayed(key);
    TEST_ASSERT_EQUAL_INT(1, ran("notebook-add", key, "1"));
    TEST_ASSERT_EQUAL_UINT(0u, s_cell);
    TEST_ASSERT_EQUAL_INT(1, ran("notebook-add", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(CLI_NOTEBOOK_NONE, s_cell);
    TEST_ASSERT_EQUAL_INT(1, ran("notebook-add", key, "last"));
    TEST_ASSERT_EQUAL_STRING("notebook-add", s_asked);
}

void test_each_command_of_the_kernel_goes_to_the_notebook(void)
{
    static const struct
    {
        const char *name;
        const char *word;
    } s_calls[5] = {{"notebook-interrupt", "interrupt"},
                    {"notebook-restart", "restart"},
                    {"notebook-restart-run-all", "restart all"},
                    {"notebook-run-all", "all"},
                    {"notebook-stop", "stop"}};
    char key[NAME_MAX_LEN];
    TEST_ASSERT_EQUAL_INT(1, ran("tab-open-as", "a.ipynb", "notebook"));
    notebook_displayed(key);
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        TEST_ASSERT_EQUAL_INT_MESSAGE(1, ran(s_calls[at].name, EMBED_NULL, EMBED_NULL), s_calls[at].name);
        TEST_ASSERT_EQUAL_STRING(s_calls[at].word, s_word);
        TEST_ASSERT_EQUAL_STRING(key, s_key);
    }
    // no notebook is open under the key
    s_word[0] = '\0';
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        s_notice[0] = '\0';
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, ran(s_calls[at].name, "other", EMBED_NULL), s_calls[at].name);
        TEST_ASSERT_TRUE_MESSAGE(s_notice[0] != '\0', s_calls[at].name);
    }
    TEST_ASSERT_EQUAL_STRING("", s_word);
}

void test_a_refusal_of_the_kernel_gives_one_notice(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("tab-open-as", "a.ipynb", "notebook"));
    s_answer = 0;
    s_why = "no kernel runs";
    TEST_ASSERT_EQUAL_INT(0, ran("notebook-interrupt", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("no kernel runs", s_notice);
    s_notice[0] = '\0';
    // the kernel posts why it did not restart, and the command posts no notice
    TEST_ASSERT_EQUAL_INT(0, ran("notebook-restart", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(0, ran("notebook-restart-run-all", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("", s_notice);
    // a stop with no kernel gives no reason of its own
    s_why = "";
    TEST_ASSERT_EQUAL_INT(0, ran("notebook-stop", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_TRUE(s_notice[0] != '\0');
}
