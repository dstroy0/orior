// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_install.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/develop/install/install.c
//
// The install copies, records and removes in folders of the case. Stand-ins take the part of each system, the PATH
// and the reader's profile. They also take the program's own folder and the reader's orior folder. None of them may
// touch this machine
#include "includes/develop/install/install_internal.h"
#include "includes/develop/toolchains/toolchains.h"
#include "includes/develop/toolchains/toolchains_internal.h"
#include "includes/program/machine/state.h"
#include "includes/text/messages/messages.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// The lines that the install said, each ended by a newline, and the calls of the parts, each a word after a space
static char s_said_text[1u << 18u];
static VerbaLinea s_said = {s_said_text, EMBED_SIZEOF(s_said_text), 0ULL};
static char s_calls[1024];

static void called(const char *word)
{
    VerbaLinea line = {s_calls, EMBED_SIZEOF(s_calls), CLI_UNITY_LENGTH(s_calls)};
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, word);
    (void)mmgr_line_finish(&line);
}

static void said(void *context, const char *text)
{
    (void)context;
    mmgr_line_put(&s_said, text);
    mmgr_line_ch(&s_said, '\n');
    (void)mmgr_line_finish(&s_said);
}

// what the reader answers to each question
static int s_answer;

static int asked(void *context, const char *question)
{
    (void)context;
    said(EMBED_NULL, question);
    return s_answer;
}

// The folders of the case: the program's own, the install's, its default and the reader's orior folder. Then the
// link folder under the reader's home, "" for none
static char s_own[PATH_MAX_LEN];
static char s_into[PATH_MAX_LEN];
static char s_default[PATH_MAX_LEN];
static char s_home[PATH_MAX_LEN];
static char s_links[PATH_MAX_LEN];
// Whether the system finds the program's own folder, a default folder and the reader's orior folder
static int s_own_found;
static int s_default_found;
static int s_home_named;

static int own_given(const ToolchainsErrMsgFolderOnPathCfg *args)
{
    if (!s_own_found)
    {
        mmgr_line_put(args->err_msg, "no folder of its own");
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->folder, .src = s_own, .cap = PATH_MAX_LEN});
    *args->on_path = 0;
    return 1;
}

static int default_found_given(const InstallCfg *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->folder_out, .src = s_default, .cap = PATH_MAX_LEN});
    return s_default_found;
}

// Whether a copy turns runnable, whether a name goes on the PATH, and what a removal of the folder that runs answers
static int s_runnable;
static int s_place_works;
static int s_place_marks;
static int s_removed_later;

static int runnable_given(const InstallCtx *args)
{
    (void)args;
    return s_runnable;
}

static int place_given(InstallCtx *args)
{
    called(args->name);
    args->placed = s_place_marks;
    if (!s_place_works)
    {
        mmgr_line_put(args->cfg->err_msg, "no link could go");
    }
    return s_place_works;
}

static void answers_given(const InstallCtx *args)
{
    mmgr_line_put(args->line, args->into);
    (void)mmgr_line_finish(args->line);
}

static void home_given(const InstallCtx *args)
{
    mmgr_line_put(args->line, s_links);
    (void)mmgr_line_finish(args->line);
}

static int removed_later_given(const InstallCtx *args)
{
    (void)args;
    called("later");
    return s_removed_later;
}

// The PATH's folders, and their count
static char s_path[3][PATH_MAX_LEN];
static unsigned int s_path_count;

static unsigned int find_path_given(const char (**folders_out)[PATH_MAX_LEN])
{
    // Explicit cast adds a const to each folder, which the source does not write
    *folders_out = (const char (*)[PATH_MAX_LEN])s_path;
    return s_path_count;
}

// whether a folder goes on the PATH
static int s_path_added;

static int path_folder_add_given(const ToolchainsErrMsgFolderCfg *args)
{
    called("path-add");
    if (!s_path_added)
    {
        mmgr_line_put(args->err_msg, "the PATH is full");
    }
    return s_path_added;
}

static int path_folder_remove_given(const ToolchainsErrMsgFolderCfg *args)
{
    (void)args;
    called("path-off");
    return 1;
}

static int profile_line_remove_given(const ToolchainsErrMsgFolderCfg *args)
{
    called(args->what);
    return 1;
}

static void find_release_given(const ToolchainsJsonCtx *args)
{
    (void)args;
}

static int home_folder_given(const FolderCtx *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->folder_out, .src = s_home, .cap = PATH_MAX_LEN});
    return s_home_named;
}

// whether a removal fails, as the system refuses it
static int s_remove_fails;

static int remove_given(const QueryPathSecondsCtx *args)
{
    return !s_remove_fails && query_remove(args);
}

static const ToolchainsErrMsgFolderOnPathNs s_test_own = {.own = own_given};
static const InstallSystemNs s_test_system = {.default_found = default_found_given,
                                              .runnable = runnable_given,
                                              .place = place_given,
                                              .answers = answers_given,
                                              .home = home_given,
                                              .removed_later = removed_later_given};
static const ToolchainsErrMsgFolderNs s_test_path_folder = {.path_folder_add = path_folder_add_given,
                                                            .path_folder_remove = path_folder_remove_given,
                                                            .profile_line_remove = profile_line_remove_given};
static const ToolchainsJsonNsTable s_test_json = {.find_release = find_release_given};
static const FolderNs s_test_folder = {.home_folder = home_folder_given};
static const QueryPathSecondsNs s_test_paths = {
    .remove = remove_given, .is_file = query_is_file, .is_folder = query_is_folder, .modify = query_modify};

// the guard of the pool as the tree gives it, read before the test's guard takes its name
static const MinimumSecurityGuard *pool_guard(void)
{
    return g_platform_guard;
}

// The test's guard: the pool's, which refuses each temporary cell of `s_refused_size` bytes. A size of 0 refuses none
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *const s_test_guard = &s_guard;
static embed_word s_refused_size;

static void *temporary_refused(embed_word size, const CellOwner *owner)
{
    return ((s_refused_size != 0u) && (size == s_refused_size)) ? EMBED_NULL
                                                                : pool_guard()->temporary_buf_alloc(size, owner);
}

// the source compiled here, with the test's parts of the system, PATH, folders, removal and guard
#define g_platform_guard s_test_guard
#define toolchains_err_msg_folder_on_path s_test_own
#define install_system s_test_system
#define toolchains_find_path find_path_given
#define toolchains_err_msg_folder s_test_path_folder
#define toolchains_json_internal s_test_json
#define folder_internal s_test_folder
#define query_path_seconds_internal s_test_paths
#include "includes/develop/install/install.c"
#undef g_platform_guard
#undef toolchains_err_msg_folder_on_path
#undef install_system
#undef toolchains_find_path
#undef toolchains_err_msg_folder
#undef toolchains_json_internal
#undef folder_internal
#undef query_path_seconds_internal

// the programs of the cases: one that the install needs, one with a message, and one off the PATH
static const InstallProgram s_programs[] = {
    {.name = "imp", .required = 1, .on_path = 1},
    {.name = "tab", .absent = "install.window-program-absent", .on_path = 1},
    {.name = "r2d"},
};
#define PROGRAMS .programs = s_programs, .program_count = 3u

// the options of the case, and why a call failed
static InstallOptions s_options;
static char s_why[ERR_MSG_MAX_LEN];
static VerbaLinea s_err = {s_why, EMBED_SIZEOF(s_why), 0ULL};

static const char *why_read(void)
{
    (void)mmgr_line_finish(&s_err);
    return s_why;
}

// the run of the case: what an install answers, then an uninstall
static int installed(void)
{
    s_err.at = 0ULL;
    return install_install_run(&(InstallCfg){PROGRAMS, .options = &s_options, .err_msg = &s_err, .say = said,
                                             .asked = asked, .context = EMBED_NULL});
}

static int uninstalled(void)
{
    s_err.at = 0ULL;
    return uninstall_run(&(InstallCfg){PROGRAMS, .options = &s_options, .err_msg = &s_err, .say = said, .asked = asked,
                                       .context = EMBED_NULL});
}

// the words `words` read as options: what the read answers
static int options_read(const char *const *words, unsigned int count)
{
    s_err.at = 0ULL;
    return install_options(
        &(InstallCfg){PROGRAMS, .words = words, .count = count, .options = &s_options, .err_msg = &s_err});
}

// `folder`/`name`
static const char *path_of(const char *folder, const char *name)
{
    static char path[PATH_MAX_LEN];
    VerbaLinea line = {path, EMBED_SIZEOF(path), 0ULL};
    mmgr_line_put(&line, folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, name);
    (void)mmgr_line_finish(&line);
    return path;
}

// the file of the program `name` on this system, as install_program_file names it, then `rest`
static const char *program_named(const char *name, const char *rest)
{
    static char named[PATH_MAX_LEN];
    VerbaLinea line = {named, EMBED_SIZEOF(named), 0ULL};
    mmgr_line_put(&line, name);
    mmgr_line_put(&line, system_facts()->program_end);
    mmgr_line_put(&line, rest);
    (void)mmgr_line_finish(&line);
    return named;
}

// the folder `name` made in `folder`
static void folder_made(const char *folder, const char *name)
{
    TEST_ASSERT_TRUE(
        EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = path_of(folder, name)));
}

// whether the output said `text`
static int said_any(const char *text)
{
    return cellul.find(&(CatenaFinitaCfg){
               .src = s_said_text, .cap = s_said.at, .other = text, .other_cap = CLI_UNITY_LENGTH(text) + 1u}) !=
           EMBED_NULL;
}

void setUp(void)
{
    cli_unity_begun();
    s_guard = *pool_guard();
    s_guard.temporary_buf_alloc = temporary_refused;
    s_refused_size = 0u;
    s_said.at = 0ULL;
    s_said_text[0] = '\0';
    s_calls[0] = '\0';
    s_answer = 1;
    cli_unity_folder("install_own", s_own);
    cli_unity_file(s_own, program_named("imp", ""), "imp");
    cli_unity_file(s_own, program_named("tab", ""), "tab");
    cli_unity_file(s_own, "LICENSE", "the license\n");
    folder_made(s_own, "LICENSES");
    folder_made(s_own, "LICENSES/sub");
    cli_unity_file(s_own, "LICENSES/MIT.txt", "mit\n");
    cli_unity_folder("install_into", s_into);
    cli_unity_folder("install_default", s_default);
    cli_unity_folder("install_home", s_home);
    s_links[0] = '\0';
    s_own_found = 1;
    s_default_found = 1;
    s_home_named = 1;
    s_runnable = 1;
    s_place_works = 1;
    s_place_marks = 1;
    s_removed_later = 0;
    s_path_count = 0u;
    s_path_added = 1;
    s_remove_fails = 0;
    memor.set(&(MemoriaCfg){.dst = &s_options, .val = 0, .bytes = EMBED_SIZEOF(s_options)});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_options.folder, .src = s_into, .cap = PATH_MAX_LEN});
    s_options.accepted = 1;
    s_err.at = 0ULL;
    s_why[0] = '\0';
}

void tearDown(void)
{
    cli_unity_pool_emptied();
}

// ---- the options ----

void test_the_options_read_each_flag_the_folder_and_the_host_of_the_checks(void)
{
    static const char *const words[] = {"--accept", "--yes",         "--aliases", "--no-imp",  "--no-tab",
                                        "--files",  "--checks-host", "u@box",     "/opt/orior"};
    TEST_ASSERT_TRUE(options_read(words, 9u));
    TEST_ASSERT_TRUE(s_options.accepted && s_options.yes && s_options.aliases && s_options.files);
    TEST_ASSERT_TRUE(s_options.skipped[0] && s_options.skipped[1]);
    TEST_ASSERT_EQUAL_STRING("u@box", s_options.checks_host);
    TEST_ASSERT_EQUAL_STRING("/opt/orior", s_options.folder);
}

void test_an_option_that_breaks_its_form_says_why(void)
{
    TEST_ASSERT_FALSE(options_read((const char *const[]){"--checks-host"}, 1u));
    TEST_ASSERT_EQUAL_STRING(command_line_message("install.checks-host-needs-host"), why_read());
    static char long_word[PATH_MAX_LEN + 8u];
    memor.set(&(MemoriaCfg){.dst = long_word, .val = 'l', .bytes = PATH_MAX_LEN + 4u});
    long_word[PATH_MAX_LEN + 4u] = '\0';
    TEST_ASSERT_FALSE(options_read((const char *const[]){"--checks-host", long_word}, 2u));
    TEST_ASSERT_FALSE(options_read((const char *const[]){long_word}, 1u));
    TEST_ASSERT_EQUAL_STRING(command_line_message("install.folder-s-path-too"), why_read());
    TEST_ASSERT_FALSE(options_read((const char *const[]){"-x"}, 1u));
    TEST_ASSERT_FALSE(options_read((const char *const[]){"/a", "/b"}, 2u));
    TEST_ASSERT_TRUE(cellul.find(&(CatenaFinitaCfg){
                         .src = why_read(), .cap = EMBED_SIZEOF(s_why), .other = "/b", .other_cap = 3u}) != EMBED_NULL);
}

// ---- the names on the PATH ----

void test_a_name_that_another_folder_of_the_path_holds_collides(void)
{
    static char other[PATH_MAX_LEN];
    cli_unity_folder("install_other", other);
    cli_unity_file(other, "imp.cmd", "x");
    static char long_folder[PATH_MAX_LEN];
    memor.set(&(MemoriaCfg){.dst = long_folder, .val = 'f', .bytes = PATH_MAX_LEN - 2u});
    long_folder[PATH_MAX_LEN - 2u] = '\0';
    static char folders[5][PATH_MAX_LEN];
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = folders[0], .src = "", .cap = PATH_MAX_LEN});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = folders[1], .src = s_own, .cap = PATH_MAX_LEN});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = folders[2], .src = s_into, .cap = PATH_MAX_LEN});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = folders[3], .src = long_folder, .cap = PATH_MAX_LEN});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = folders[4], .src = other, .cap = PATH_MAX_LEN});
    TEST_ASSERT_EQUAL_UINT(
        5u, install_collision(
                &(InstallCfg){.name = "imp", .folders = folders, .folder_count = 5u, .own = s_own, .into = s_into}));
    // with no folder of its own named, the program's own tab collides
    TEST_ASSERT_EQUAL_UINT(
        2u, install_collision(&(InstallCfg){
                .name = "tab", .folders = folders, .folder_count = 5u, .own = EMBED_NULL, .into = EMBED_NULL}));
    TEST_ASSERT_EQUAL_UINT(
        0u, install_collision(&(InstallCfg){
                .name = "none", .folders = folders, .folder_count = 5u, .own = EMBED_NULL, .into = EMBED_NULL}));
    // with its own folder named and no install folder, the install folder's imp collides
    cli_unity_file(s_into, "imp", "imp");
    TEST_ASSERT_EQUAL_UINT(
        3u, install_collision(&(InstallCfg){
                .name = "imp", .folders = folders, .folder_count = 5u, .own = s_own, .into = EMBED_NULL}));
}

// ---- the install ----

void test_an_install_copies_the_programs_and_the_licenses_and_keeps_its_record(void)
{
    TEST_ASSERT_TRUE(installed());
    TEST_ASSERT_TRUE(said_any("the license\n"));
    TEST_ASSERT_TRUE(query_is_file(&(QueryPathSecondsCtx){.path = path_of(s_into, program_named("imp", ""))}));
    TEST_ASSERT_TRUE(query_is_file(&(QueryPathSecondsCtx){.path = path_of(s_into, program_named("tab", ""))}));
    TEST_ASSERT_TRUE(query_is_file(&(QueryPathSecondsCtx){.path = path_of(s_into, "LICENSE")}));
    TEST_ASSERT_TRUE(query_is_file(&(QueryPathSecondsCtx){.path = path_of(s_into, "LICENSES/MIT.txt")}));
    TEST_ASSERT_TRUE(query_is_file(&(QueryPathSecondsCtx){.path = path_of(s_into, INSTALL_RECORD)}));
    TEST_ASSERT_EQUAL_STRING(" imp tab path-add", s_calls);
    TEST_ASSERT_TRUE(said_any(command_line_message("install.done")));
}

void test_an_install_with_no_license_beside_it_says_its_line_and_asks(void)
{
    TEST_ASSERT_TRUE(query_remove(&(QueryPathSecondsCtx){.path = path_of(s_own, "LICENSE")}));
    TEST_ASSERT_TRUE(query_remove(&(QueryPathSecondsCtx){.path = path_of(s_own, "LICENSES")}));
    s_options.accepted = 0;
    TEST_ASSERT_TRUE(installed());
    TEST_ASSERT_TRUE(said_any(INSTALL_LICENSE_LINE));
    TEST_ASSERT_TRUE(said_any(command_line_message("install.ask-accept-license")));
    // a license of no bytes says the line too, and a reader who refuses it ends the install
    cli_unity_file(s_own, "LICENSE", "");
    s_answer = 0;
    TEST_ASSERT_FALSE(installed());
    TEST_ASSERT_EQUAL_STRING(command_line_message("install.license-not-accepted-accept"), why_read());
}

void test_an_install_with_no_folder_of_its_own_ends_at_once(void)
{
    s_own_found = 0;
    TEST_ASSERT_FALSE(installed());
    TEST_ASSERT_EQUAL_STRING("no folder of its own", why_read());
    TEST_ASSERT_FALSE(uninstalled());
}

void test_an_install_with_no_folder_named_takes_the_default_or_says_there_is_none(void)
{
    s_options.folder[0] = '\0';
    TEST_ASSERT_TRUE(installed());
    TEST_ASSERT_TRUE(query_is_file(&(QueryPathSecondsCtx){.path = path_of(s_default, program_named("imp", ""))}));
    s_default_found = 0;
    TEST_ASSERT_FALSE(installed());
    TEST_ASSERT_EQUAL_STRING(command_line_message("install.no-default-install-folder"), why_read());
}

void test_an_install_into_its_own_folder_copies_none(void)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_options.folder, .src = s_own, .cap = PATH_MAX_LEN});
    s_runnable = 0;
    TEST_ASSERT_TRUE(installed());
    TEST_ASSERT_TRUE(query_is_file(&(QueryPathSecondsCtx){.path = path_of(s_own, INSTALL_RECORD)}));
}

void test_an_install_whose_folder_cannot_be_made_says_so(void)
{
    (void)cellul.copy(&(CatenaFinitaCfg){
        .dst = s_options.folder, .src = path_of(s_own, program_named("imp", "/inside")), .cap = PATH_MAX_LEN});
    TEST_ASSERT_FALSE(installed());
}

void test_an_install_with_no_command_line_refuses_and_with_no_window_goes_on(void)
{
    TEST_ASSERT_TRUE(query_remove(&(QueryPathSecondsCtx){.path = path_of(s_own, program_named("tab", ""))}));
    TEST_ASSERT_TRUE(installed());
    TEST_ASSERT_TRUE(said_any(command_line_message("install.window-program-absent")));
    TEST_ASSERT_EQUAL_STRING(" imp path-add", s_calls);
    TEST_ASSERT_TRUE(query_remove(&(QueryPathSecondsCtx){.path = path_of(s_own, program_named("imp", ""))}));
    TEST_ASSERT_FALSE(installed());
}

void test_an_install_whose_copy_fails_or_stays_unrunnable_says_so(void)
{
    folder_made(s_into, program_named("imp", ""));
    TEST_ASSERT_FALSE(installed());
    TEST_ASSERT_TRUE(query_remove(&(QueryPathSecondsCtx){.path = path_of(s_into, program_named("imp", ""))}));
    s_runnable = 0;
    TEST_ASSERT_FALSE(installed());
}

void test_an_install_passes_over_licenses_that_it_cannot_copy(void)
{
    cli_unity_file(s_into, "LICENSES", "a file in the way");
    TEST_ASSERT_TRUE(installed());
}

void test_an_install_leaves_each_name_that_another_program_takes(void)
{
    static char other[PATH_MAX_LEN];
    cli_unity_folder("install_other", other);
    cli_unity_file(other, "imp", "x");
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_path[0], .src = other, .cap = PATH_MAX_LEN});
    s_path_count = 1u;
    s_options.skipped[1] = 1;
    TEST_ASSERT_TRUE(installed());
    TEST_ASSERT_TRUE(said_any(other));
    TEST_ASSERT_EQUAL_STRING("", s_calls);
}

void test_an_install_whose_folder_is_on_the_path_adds_it_no_more(void)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_path[0], .src = s_default, .cap = PATH_MAX_LEN});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_path[1], .src = s_into, .cap = PATH_MAX_LEN});
    s_path_count = 2u;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_links, .src = s_home, .cap = PATH_MAX_LEN});
    TEST_ASSERT_TRUE(installed());
    TEST_ASSERT_EQUAL_STRING(" imp tab", s_calls);
}

void test_an_install_whose_link_or_path_fails_says_why(void)
{
    s_place_works = 0;
    TEST_ASSERT_FALSE(installed());
    TEST_ASSERT_EQUAL_STRING(" imp", s_calls);
    s_place_works = 1;
    s_path_added = 0;
    TEST_ASSERT_FALSE(installed());
    TEST_ASSERT_EQUAL_STRING("the PATH is full", why_read());
    // a system that put no name in place adds no folder
    s_calls[0] = '\0';
    s_place_marks = 0;
    TEST_ASSERT_TRUE(installed());
    TEST_ASSERT_EQUAL_STRING(" imp tab", s_calls);
}

void test_an_install_saves_the_host_of_the_checks(void)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_options.checks_host, .src = "u@box", .cap = PATH_MAX_LEN});
    TEST_ASSERT_TRUE(installed());
    TEST_ASSERT_TRUE(said_any("u@box"));
    // the files of the settings turned to folders, which take no setting
    TEST_ASSERT_TRUE(query_remove(&(QueryPathSecondsCtx){.path = path_of(s_home, "settings.json")}));
    TEST_ASSERT_TRUE(query_remove(&(QueryPathSecondsCtx){.path = path_of(s_home, "state.json")}));
    folder_made(s_home, "settings.json");
    folder_made(s_home, "state.json");
    TEST_ASSERT_FALSE(installed());
}

void test_an_install_with_no_orior_folder_says_so(void)
{
    s_home_named = 0;
    TEST_ASSERT_FALSE(installed());
    TEST_ASSERT_EQUAL_STRING(command_line_message("install.orior-s-folder-could"), why_read());
    s_home_named = 1;
    (void)cellul.copy(
        &(CatenaFinitaCfg){.dst = s_home, .src = path_of(s_own, program_named("imp", "/home")), .cap = PATH_MAX_LEN});
    TEST_ASSERT_FALSE(installed());
}

void test_an_install_whose_record_cannot_be_written_says_so(void)
{
    folder_made(s_into, INSTALL_RECORD);
    TEST_ASSERT_FALSE(installed());
}

void test_an_install_with_no_cell_to_say_a_line_says_none(void)
{
    s_refused_size = EMBED_SIZEOF(InstallSaidCell);
    TEST_ASSERT_TRUE(installed());
    TEST_ASSERT_FALSE(said_any(command_line_message("install.done")));
}

// ---- the uninstall ----

// the record of the install in `folder`: each line a type, a tab and a value
static void record_written(const char *folder, const char *text)
{
    cli_unity_file(folder, INSTALL_RECORD, text);
}

void test_an_uninstall_undoes_each_line_of_its_record_and_removes_the_folder(void)
{
    cli_unity_file(s_into, "link", "x");
    static char record[4096];
    VerbaLinea line = {record, EMBED_SIZEOF(record), 0ULL};
    mmgr_line_put(&line, "into\t");
    mmgr_line_put(&line, s_into);
    mmgr_line_put(&line, "\nlink\t");
    mmgr_line_put(&line, path_of(s_into, "link"));
    mmgr_line_put(&line, "\nshim\t/none\nprofile\timp\npath\t/opt/bin\nother\tx\nno tab here\n");
    (void)mmgr_line_finish(&line);
    record_written(s_own, record);
    TEST_ASSERT_TRUE(uninstalled());
    TEST_ASSERT_EQUAL_STRING(" imp path-off later", s_calls);
    TEST_ASSERT_FALSE(query_is_folder(&(QueryPathSecondsCtx){.path = s_into}));
}

void test_an_uninstall_finds_its_record_in_the_default_folder(void)
{
    static char record[PATH_MAX_LEN + 8u];
    VerbaLinea line = {record, EMBED_SIZEOF(record), 0ULL};
    mmgr_line_put(&line, "into\t");
    mmgr_line_put(&line, s_default);
    (void)mmgr_line_finish(&line);
    record_written(s_default, record);
    s_answer = 0;
    TEST_ASSERT_TRUE(uninstalled());
    TEST_ASSERT_TRUE(query_is_folder(&(QueryPathSecondsCtx){.path = s_default}));
}

void test_the_shared_parts_say_join_record_and_compare_for_each_system(void)
{
    const InstallCfg cfg = {.options = &s_options, .err_msg = &s_err, .say = said, .asked = asked};
    install_install_said(&(InstallCtx){.cfg = &cfg,
                                       .message = "install.removed",
                                       .names = (const char *const[]){"path"},
                                       .values = (const char *const[]){"/x"},
                                       .count = 1u});
    TEST_ASSERT_TRUE(said_any("/x"));
    char joined[PATH_MAX_LEN];
    VerbaLinea line = {joined, EMBED_SIZEOF(joined), 0ULL};
    TEST_ASSERT_EQUAL_UINT64(5ULL, install_install_joined(&(InstallCtx){.line = &line, .folder = "/a", .name = "bc"}));
    TEST_ASSERT_EQUAL_STRING("/a/bc", joined);
    char record[64];
    VerbaLinea recorded = {record, EMBED_SIZEOF(record), 0ULL};
    install_install_recorded(&(InstallCtx){.record = &recorded, .text = "link", .other = "/l"});
    (void)mmgr_line_finish(&recorded);
    TEST_ASSERT_EQUAL_STRING("link\t/l\n", record);
    TEST_ASSERT_TRUE(install_install_same_folder(&(InstallCtx){.folder = s_own, .other = s_own}));
    TEST_ASSERT_FALSE(install_install_same_folder(&(InstallCtx){.folder = s_own, .other = s_into}));
}

void test_an_uninstall_with_no_record_or_no_folder_in_it_says_so(void)
{
    record_written(s_own, "");
    TEST_ASSERT_FALSE(uninstalled());
    TEST_ASSERT_EQUAL_STRING(command_line_message("install.no-install-record-found"), why_read());
    record_written(s_own, "path\t/opt/bin\n");
    TEST_ASSERT_FALSE(uninstalled());
    TEST_ASSERT_EQUAL_STRING(command_line_message("install.install-record-no-folder"), why_read());
}

// a record that names the install folder of the case alone
static void into_recorded(void)
{
    static char record[PATH_MAX_LEN + 8u];
    VerbaLinea line = {record, EMBED_SIZEOF(record), 0ULL};
    mmgr_line_put(&line, "into\t");
    mmgr_line_put(&line, s_into);
    mmgr_line_ch(&line, '\n');
    (void)mmgr_line_finish(&line);
    record_written(s_own, record);
}

void test_an_uninstall_leaves_the_folder_to_the_system_or_says_why_it_stays(void)
{
    into_recorded();
    s_removed_later = 1;
    TEST_ASSERT_TRUE(uninstalled());
    TEST_ASSERT_TRUE(query_is_folder(&(QueryPathSecondsCtx){.path = s_into}));
    s_removed_later = -1;
    TEST_ASSERT_FALSE(uninstalled());
    s_removed_later = 0;
    s_remove_fails = 1;
    TEST_ASSERT_FALSE(uninstalled());
}

void test_an_uninstall_removes_the_reader_s_files_where_asked(void)
{
    into_recorded();
    s_options.files = 1;
    s_options.yes = 1;
    TEST_ASSERT_TRUE(uninstalled());
    TEST_ASSERT_FALSE(query_is_folder(&(QueryPathSecondsCtx){.path = s_home}));
}

void test_an_uninstall_keeps_the_reader_s_files_where_it_finds_none_or_the_reader_says_no(void)
{
    s_options.files = 1;
    into_recorded();
    s_home_named = 0;
    TEST_ASSERT_TRUE(uninstalled());
    into_recorded();
    s_home_named = 1;
    s_answer = 0;
    TEST_ASSERT_TRUE(uninstalled());
    TEST_ASSERT_TRUE(query_is_folder(&(QueryPathSecondsCtx){.path = s_home}));
}

void test_an_uninstall_whose_files_stay_says_why(void)
{
    into_recorded();
    s_options.files = 1;
    s_removed_later = 1;
    s_remove_fails = 1;
    TEST_ASSERT_FALSE(uninstalled());
}

// ---- the cases of the first suite of install.c ----

void test_the_words_fill_the_options(void)
{
    const char *const words[] = {"--accept", "--no-tab", "D:/somewhere/orior", "--checks-host", "me@box", "--yes"};
    InstallOptions options;
    TEST_ASSERT_TRUE(EMBED_CALL(install_install.options, InstallCfg, PROGRAMS, .words = words, .count = 6u,
                                .options = &options, .err_msg = &s_err));
    TEST_ASSERT_EQUAL_INT(1, options.accepted);
    TEST_ASSERT_EQUAL_INT(1, options.yes);
    TEST_ASSERT_EQUAL_INT(0, options.skipped[0]);
    TEST_ASSERT_EQUAL_INT(1, options.skipped[1]);
    TEST_ASSERT_EQUAL_STRING("D:/somewhere/orior", options.folder);
    TEST_ASSERT_EQUAL_STRING("me@box", options.checks_host);
    TEST_ASSERT_EQUAL_INT(0, options.aliases);
    TEST_ASSERT_EQUAL_INT(0, options.files);
}

void test_the_checks_host_without_a_host_is_refused(void)
{
    const char *const words[] = {"--checks-host"};
    InstallOptions options;
    TEST_ASSERT_FALSE(EMBED_CALL(install_install.options, InstallCfg, PROGRAMS, .words = words, .count = 1u,
                                 .options = &options, .err_msg = &s_err));
    CLI_TEST_ASSERT_CONTAINS("--checks-host needs a host", s_why);
}

void test_a_program_off_the_path_is_copied_and_has_no_word(void)
{
    // An install without it is no refusal and has no message. An install with it copies it beside the others
    s_options.accepted = 1;
    TEST_ASSERT_TRUE(query_remove(&(QueryPathSecondsCtx){.path = path_of(s_own, program_named("tab", ""))}));
    TEST_ASSERT_TRUE(installed());
    TEST_ASSERT_FALSE(query_is_file(&(QueryPathSecondsCtx){.path = path_of(s_into, program_named("r2d", ""))}));
    cli_unity_file(s_own, program_named("r2d", ""), "r2d");
    TEST_ASSERT_TRUE(installed());
    TEST_ASSERT_TRUE(query_is_file(&(QueryPathSecondsCtx){.path = path_of(s_into, program_named("r2d", ""))}));
    const char *const words[] = {"--no-r2d"};
    TEST_ASSERT_FALSE(options_read(words, 1u));
}

void test_a_word_not_taken_is_refused(void)
{
    const char *const words[] = {"--bogus"};
    InstallOptions options;
    TEST_ASSERT_FALSE(EMBED_CALL(install_install.options, InstallCfg, PROGRAMS, .words = words, .count = 1u,
                                 .options = &options, .err_msg = &s_err));
    TEST_ASSERT_TRUE(mmgr_line_finish(&s_err) > 0ULL);
}

void test_the_default_folder_is_under_the_readers_programs(void)
{
    char folder[PATH_MAX_LEN];
    TEST_ASSERT_TRUE(EMBED_CALL(install_install.default_folder, InstallCfg, .home = "/home/reader",
                                .local_app_data = "C:/Users/reader/AppData/Local", .folder_out = folder));
#if defined(_WIN32)
    TEST_ASSERT_EQUAL_STRING("C:/Users/reader/AppData/Local/Programs/orior", folder);
#else
    TEST_ASSERT_EQUAL_STRING("/home/reader/.local/orior", folder);
#endif
}

void test_no_base_gives_no_default_folder(void)
{
    char folder[PATH_MAX_LEN];
    TEST_ASSERT_FALSE(
        EMBED_CALL(install_install.default_folder, InstallCfg, .home = "", .local_app_data = "", .folder_out = folder));
}

void test_a_name_another_folder_answers_to_collides(void)
{
    char taken[PATH_MAX_LEN];
    char empty[PATH_MAX_LEN];
    cli_unity_folder("build/install_test/taken", taken);
    cli_unity_folder("build/install_test/empty", empty);
#if defined(_WIN32)
    cli_unity_file(taken, "imp.exe", "not a program");
#else
    cli_unity_file(taken, "imp", "not a program");
#endif
    char folders[2][PATH_MAX_LEN];
    memor.cpy(&(MemoriaCfg){.dst = folders[0], .src = empty, .bytes = EMBED_SIZEOF(folders[0])});
    memor.cpy(&(MemoriaCfg){.dst = folders[1], .src = taken, .bytes = EMBED_SIZEOF(folders[1])});
    TEST_ASSERT_EQUAL_UINT(2u, EMBED_CALL(install_install.collision, InstallCfg, .name = "imp",
                                          .folders = (const char (*)[PATH_MAX_LEN])folders, .folder_count = 2u,
                                          .own = "build/install_test/own", .into = "build/install_test/into"));
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_CALL(install_install.collision, InstallCfg, .name = "tab",
                                          .folders = (const char (*)[PATH_MAX_LEN])folders, .folder_count = 2u,
                                          .own = "build/install_test/own", .into = "build/install_test/into"));
}

void test_the_own_and_install_folders_do_not_collide(void)
{
    char taken[PATH_MAX_LEN];
    cli_unity_folder("build/install_test/taken", taken);
#if defined(_WIN32)
    cli_unity_file(taken, "tab.exe", "not a program");
#else
    cli_unity_file(taken, "tab", "not a program");
#endif
    char folders[1][PATH_MAX_LEN];
    memor.cpy(&(MemoriaCfg){.dst = folders[0], .src = taken, .bytes = EMBED_SIZEOF(folders[0])});
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_CALL(install_install.collision, InstallCfg, .name = "tab",
                                          .folders = (const char (*)[PATH_MAX_LEN])folders, .folder_count = 1u,
                                          .own = taken, .into = "build/install_test/into"));
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_CALL(install_install.collision, InstallCfg, .name = "tab",
                                          .folders = (const char (*)[PATH_MAX_LEN])folders, .folder_count = 1u,
                                          .own = "build/install_test/own", .into = taken));
}
