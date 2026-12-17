// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_toolchains_own.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/toolchains/toolchains_own.c
//
// Its cases come from the first suite test_toolchains.
//
// test_toolchains.c: a login shell's PATH is read; the jobs need git, bash and python; a tree uses only the tools its
// files call for; what each search found is stored for the next, and a changed PATH searches again; the manifest reads
// and each id is one tool; the reader adds and removes toolchains and groups; a star matches any run and versions sort
// as numbers; a folder on the PATH is not added twice; a tool in a chosen folder is found there first; and the PATH a
// step runs with begins with the folders put ahead of it
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/command_line/cli_internal.h"
#include "ui/cli/src/text/text.h"
#include "ui/cli/src/toolchains/toolchains_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- stand-ins ----
//
// Where s_stand is 1, stand-ins take orior's own program and its full path, the reader's HOME and the writes of the
// profiles. They also take the registry's Path, the manifest, the search of a tool and the notice of a change. The
// system's facts are the test's copy, and the pool refuses a temporary cell where the case asks. Where s_stand is 0,
// each calls the tree's own

// whether the stand-ins answer
static int s_stand;
// orior's own program as the case gives it, NULL where the search finds none, and whether the call finds its full path
static const char *s_program;
static int s_full_found;
// whether the reader has no HOME, and whether a write of a file fails
static int s_homeless;
static int s_write_refused;
// the registry's Path, NULL where it has none, whether a set of it fails, the Path set, and the notices of a change
static const char *s_registry;
static int s_set_refused;
static char s_registry_set[1u << 12u];
static unsigned int s_announced;
// whether the search finds the tool's program, and whether the pool refuses the next temporary cell
static int s_found_has;
static int s_temporary_refused;

static int program_own_given(const CliPathCapacityCtx *args)
{
    if (!s_stand)
    {
        return cli_program_own(args);
    }
    if (s_program == NULL)
    {
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->path_out, .src = s_program, .cap = args->capacity_bytes});
    return 1;
}

static const CliPathCapacityNs s_test_path_capacity = {
    .program_own = program_own_given, .folder_current = cli_folder_current, .file_pick = cli_file_pick};

static int path_full_given(const QueryCapacityPathCtx *args)
{
    if (!s_stand)
    {
        return query_path_full(args);
    }
    if (!s_full_found)
    {
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->full, .src = args->path, .cap = args->capacity});
    return 1;
}

static const QueryCapacityPathNs s_test_full = {.path_full = path_full_given};

static int environment_given(const QueryNameValueCtx *args)
{
    if (s_stand && s_homeless)
    {
        return 0;
    }
    return query_environment_read(args);
}

static const QueryNameValueNs s_test_environment = {.environment_read = environment_given};

static int file_write_given(const QueryPathBytesSizeCtx *args)
{
    if (s_stand && s_write_refused)
    {
        return 0;
    }
    return query_file_write(args);
}

static const QueryPathBytesSizeNs s_test_write = {
    .file_write = file_write_given, .writer_file = query_writer_file, .writer_leave = query_writer_leave};

static int registry_given(const CliOutCapacityCtx *args)
{
    if (!s_stand)
    {
        return cli_registry_user_value(args);
    }
    if (s_registry == NULL)
    {
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->out, .src = s_registry, .cap = args->capacity});
    return 1;
}

static const CliOutCapacityNs s_test_registry = {.registry_user_value = registry_given};

static int registry_set_given(const CliErrMsgNameCtx *args)
{
    if (!s_stand)
    {
        return cli_registry_set_user_value(args);
    }
    if (s_set_refused)
    {
        mmgr_line_put(args->err_msg, "the registry refused");
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_registry_set, .src = args->value, .cap = sizeof(s_registry_set)});
    return 1;
}

static const CliErrMsgNameNs s_test_registry_set = {.registry_set_user_value = registry_set_given,
                                                    .unmount = cli_unmount};

static void announce_given(void)
{
    if (!s_stand)
    {
        cli_registry_announce();
        return;
    }
    s_announced += 1u;
}

// the search of a tool: its program found in /found/bin where the case asks
static void find_given(const CliToolchainsJsonCfg *args)
{
    if (!s_stand)
    {
        cli_toolchains_find(args);
        return;
    }
    memor.set(&(MemoriaCfg){.dst = args->found, .val = 0, .bytes = sizeof(*args->found)});
    args->found->has_program = s_found_has;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->found->folder, .src = "/found/bin", .cap = CLI_PATH_MAX_LEN});
}

static const CliToolchainsJsonNs s_test_find = {.find = find_given};

// the manifest's text where the case gives one, as a reader's own toolchains would add it
static const char *s_manifest;

// the manifest: the case's text read as the tree reads toolchains.json, its "tools" given back
static unsigned int manifest_given(const CliToolchainsJsonNodesMoreCfg *args)
{
    if (!s_stand || (s_manifest == NULL))
    {
        return cli_toolchains_manifest(args);
    }
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = args->json_out,
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    const unsigned long long size = CLI_UNITY_LENGTH(s_manifest);
    const unsigned int tokens_max =
        EMBED_CALL(cli_json_tree_text.json_tokens_count, CliJsonTreeTextCfg, .text = s_manifest, .size = size) + 1u;
    CfgJsonToken *const tokens = g_platform_guard->temporary_buf_alloc(
        (unsigned long long)tokens_max * sizeof(CfgJsonToken), g_cli_toolchains_owner);
    TEST_ASSERT_NOT_NULL(tokens);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_json_tree_nodes_max.json_reserve, CliJsonTreeNodesMaxCfg, .json = args->json_out,
                                .nodes_max = tokens_max + 1u, .text_max = size + 1ULL,
                                .owner = g_cli_toolchains_owner));
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const unsigned int root =
        EMBED_CALL(cli_json_tree_text_size_tokens.json_read, CliJsonTreeTextSizeTokensCfg, .json = args->json_out,
                   .text = s_manifest, .size = size, .tokens = tokens, .tokens_max = tokens_max, .err_msg = &err_msg);
    g_platform_guard->buf_release(tokens, g_cli_toolchains_owner);
    TEST_ASSERT_NOT_EQUAL_UINT(CLI_JSON_NONE, root);
    return EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = args->json_out,
                      .object = root, .name = "tools");
}

static const CliToolchainsJsonNodesMoreNs s_test_manifest = {.manifest = manifest_given};

// the system's facts, the tree's own copied before each case
static CliSystemFacts s_test_facts;

// The test's guard: the pool's, which refuses its next temporary cell where the case asks
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *const s_test_guard = &s_guard;

static void *temporary_given(size_t size, const CellOwner *owner)
{
    if (s_temporary_refused)
    {
        s_temporary_refused = 0;
        return NULL;
    }
    return g_platform_guard->temporary_buf_alloc(size, owner);
}

// the source compiled here, with the test's stand-ins, facts and guard
#define cli_path_capacity_internal s_test_path_capacity
#define query_capacity_path_internal s_test_full
#define query_name_value_internal s_test_environment
#define query_path_bytes_size_internal s_test_write
#define cli_out_capacity_internal s_test_registry
#define cli_err_msg_name_internal s_test_registry_set
#define cli_registry_announce announce_given
#define cli_toolchains_json s_test_find
#define cli_toolchains_json_nodes_more s_test_manifest
#define g_cli_system_facts s_test_facts
#define g_platform_guard s_test_guard
#include "ui/cli/src/toolchains/toolchains_own.c"
#undef cli_path_capacity_internal
#undef query_capacity_path_internal
#undef query_name_value_internal
#undef query_path_bytes_size_internal
#undef cli_out_capacity_internal
#undef cli_err_msg_name_internal
#undef cli_registry_announce
#undef cli_toolchains_json
#undef cli_toolchains_json_nodes_more
#undef g_cli_system_facts
#undef g_platform_guard

static char s_out[1u << 18u];

static int s_home_set;

void setUp(void)
{
    char home[CLI_PATH_MAX_LEN];
    cli_unity_begun();
    s_test_facts = g_cli_system_facts;
    s_guard = *g_platform_guard;
    s_guard.temporary_buf_alloc = temporary_given;
    s_stand = 0;
    s_program = NULL;
    s_full_found = 0;
    s_homeless = 0;
    s_write_refused = 0;
    s_registry = NULL;
    s_set_refused = 0;
    s_registry_set[0] = '\0';
    s_announced = 0u;
    s_found_has = 0;
    s_temporary_refused = 0;
    s_manifest = NULL;
    if (!s_home_set)
    {
        s_home_set = 1;
        cli_unity_folder("toolchains_home", home);
        (void)EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = home);
    }
}

void tearDown(void)
{
}

// how many times `line` stands in the reader's ~/.profile under HOME `home`, the file read into s_out
static unsigned int profile_lines(const char *home, const char *line)
{
    char path[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = home, .relative = ".profile", .joined = path);
    unsigned long long size = qry_member_file_read(path, (unsigned char *)s_out, sizeof(s_out));
    size = (size == QRY_MEMBER_UNREAD) ? 0ULL : size;
    const unsigned long long length = CLI_UNITY_LENGTH(line);
    unsigned int found = 0u;
    for (unsigned long long at = 0ULL; (at + length) <= size; at += 1ULL)
    {
        found += (memor.cmp(&(MemoriaCfg){.src = s_out + at, .other = line, .bytes = length}) == 0) ? 1u : 0u;
    }
    return found;
}

// HOME set to a folder of the run, and the HOME before it into `before`, sized for CLI_PATH_MAX_LEN
static void profile_home_set(const char *name, char *home, char *before)
{
    before[0] = '\0';
    (void)EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "HOME", .value_out = before,
                     .capacity = CLI_PATH_MAX_LEN);
    cli_unity_folder(name, home);
    TEST_ASSERT_TRUE(EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "HOME", .value = home));
}

void test_a_line_put_in_the_readers_profile_stands_there_once_and_is_taken_out_again(void)
{
    char home[CLI_PATH_MAX_LEN];
    char before[CLI_PATH_MAX_LEN];
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    profile_home_set("toolchains_profile", home, before);
    static const char s_line[] = "export ORIOR_PROFILE_CHECK=1";
    TEST_ASSERT_TRUE(EMBED_CALL(cli_toolchains_err_msg_folder.profile_line_add, CliToolchainsErrMsgFolderCfg,
                                .err_msg = &err_msg, .what = s_line));
    TEST_ASSERT_EQUAL_UINT(1u, profile_lines(home, s_line));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_toolchains_err_msg_folder.profile_line_add, CliToolchainsErrMsgFolderCfg,
                                .err_msg = &err_msg, .what = s_line));
    TEST_ASSERT_EQUAL_UINT(1u, profile_lines(home, s_line));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_toolchains_err_msg_folder.profile_line_remove, CliToolchainsErrMsgFolderCfg,
                                .err_msg = &err_msg, .what = s_line));
    TEST_ASSERT_EQUAL_UINT(0u, profile_lines(home, s_line));
    (void)EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "HOME", .value = before);
}

void test_posix_a_folder_put_on_the_readers_path_is_in_the_profile_and_taken_off_again(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("the reader's PATH on Windows is the registry's");
#else
    char home[CLI_PATH_MAX_LEN];
    char before[CLI_PATH_MAX_LEN];
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    profile_home_set("toolchains_path", home, before);
    char folder[CLI_PATH_MAX_LEN];
    cli_unity_folder("toolchains_path_folder", folder);
    char line[CLI_PATH_MAX_LEN * 2u];
    VerbaLinea made = {line, sizeof(line), 0ULL};
    mmgr_line_put(&made, "export PATH=\"$PATH:");
    mmgr_line_put(&made, folder);
    mmgr_line_ch(&made, '"');
    (void)mmgr_line_finish(&made);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_toolchains_err_msg_folder.path_folder_add, CliToolchainsErrMsgFolderCfg,
                                .err_msg = &err_msg, .folder = folder));
    TEST_ASSERT_EQUAL_UINT(1u, profile_lines(home, line));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_toolchains_err_msg_folder.path_folder_remove, CliToolchainsErrMsgFolderCfg,
                                .err_msg = &err_msg, .folder = folder));
    TEST_ASSERT_EQUAL_UINT(0u, profile_lines(home, line));
    (void)EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "HOME", .value = before);
#endif
}

// ---- orior's own folder, the registry's Path, the profiles' edges and a toolchain put on the PATH ----

static char s_own_why[1024];

// a VerbaLinea on s_own_why, emptied
static VerbaLinea own_why(void)
{
    s_own_why[0] = '\0';
    return (VerbaLinea){s_own_why, sizeof(s_own_why), 0ULL};
}

// the first folder of the PATH, into `folder`, sized for CLI_PATH_MAX_LEN
static void path_first(char *folder)
{
    TEST_ASSERT_NOT_EQUAL_UINT(0u, cli_toolchains_find_path());
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = folder, .src = g_cli_toolchains_path[0], .cap = CLI_PATH_MAX_LEN});
    EMBED_CALL(cli_toolchains_json_internal.find_release, CliToolchainsJsonCtx, .json = NULL);
}

void test_orior_s_own_folder_is_its_program_s_and_on_the_path_where_the_path_names_it(void)
{
    s_stand = 1;
    char folder[CLI_PATH_MAX_LEN];
    int on_path = 0;
    VerbaLinea why = own_why();
    // with no program of its own found, or a program with no folder, orior has no folder
    TEST_ASSERT_FALSE(cli_toolchains_own(
        &(CliToolchainsErrMsgFolderOnPathCfg){.folder = folder, .on_path = &on_path, .err_msg = &why}));
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, why.at);
    s_program = "orior";
    why = own_why();
    TEST_ASSERT_FALSE(cli_toolchains_own(
        &(CliToolchainsErrMsgFolderOnPathCfg){.folder = folder, .on_path = &on_path, .err_msg = &why}));
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, why.at);
    // a program in a folder of the PATH is on it
    char first[CLI_PATH_MAX_LEN];
    path_first(first);
    char program[CLI_PATH_MAX_LEN];
    VerbaLinea named = {program, sizeof(program), 0ULL};
    mmgr_line_put(&named, first);
    mmgr_line_put(&named, "/orior");
    (void)mmgr_line_finish(&named);
    s_program = program;
    s_full_found = 1;
    TEST_ASSERT_TRUE(cli_toolchains_own(
        &(CliToolchainsErrMsgFolderOnPathCfg){.folder = folder, .on_path = &on_path, .err_msg = &why}));
    TEST_ASSERT_EQUAL_STRING(first, folder);
    TEST_ASSERT_TRUE(on_path);
    // a program in a folder that the PATH does not name is not on it
    s_program = "/no/such/folder/of/the/path/orior";
    TEST_ASSERT_TRUE(cli_toolchains_own(
        &(CliToolchainsErrMsgFolderOnPathCfg){.folder = folder, .on_path = &on_path, .err_msg = &why}));
    TEST_ASSERT_EQUAL_STRING("/no/such/folder/of/the/path", folder);
    TEST_ASSERT_FALSE(on_path);
}

// the text of the file `name` under `home` into s_out, empty where it is not there
static const char *profile_text(const char *home, const char *name)
{
    char path[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = home, .relative = name, .joined = path);
    unsigned long long size = qry_member_file_read(path, (unsigned char *)s_out, sizeof(s_out) - 1u);
    size = (size == QRY_MEMBER_UNREAD) ? 0ULL : size;
    s_out[size] = '\0';
    return s_out;
}

// the line `line` put in each profile, or taken out where `remove`: whether the call did it
static int profile_line(const char *line, int remove)
{
    VerbaLinea why = own_why();
    return remove ? cli_toolchains_profile_line_remove(&(CliToolchainsErrMsgFolderCfg){.what = line, .err_msg = &why})
                  : cli_toolchains_profile_line_add(&(CliToolchainsErrMsgFolderCfg){.what = line, .err_msg = &why});
}

void test_a_profile_line_goes_after_a_last_line_with_no_end_and_in_each_profile_there(void)
{
    char home[CLI_PATH_MAX_LEN];
    char before[CLI_PATH_MAX_LEN];
    profile_home_set("toolchains_profile_edges", home, before);
    s_stand = 1;
    // with no HOME, the call finds no profile
    s_homeless = 1;
    TEST_ASSERT_FALSE(profile_line("export A=1", 0));
    TEST_ASSERT_NOT_EQUAL_UINT8('\0', s_own_why[0]);
    s_homeless = 0;
    // the call makes zsh's profile, puts the line in ~/.bash_profile where it is there, and leaves out ~/.bash_login
    s_test_facts.zsh_default = 1;
    cli_unity_file(home, ".profile", "x");
    cli_unity_file(home, ".bash_profile", "y\n");
    TEST_ASSERT_TRUE(profile_line("export A=1", 0));
    TEST_ASSERT_EQUAL_STRING("x\nexport A=1\n", profile_text(home, ".profile"));
    TEST_ASSERT_EQUAL_STRING("export A=1\n", profile_text(home, ".zprofile"));
    TEST_ASSERT_EQUAL_STRING("y\nexport A=1\n", profile_text(home, ".bash_profile"));
    TEST_ASSERT_EQUAL_STRING("", profile_text(home, ".bash_login"));
    // on removal, a profile that is not there stays so, and one without the line stays as it is
    char zprofile[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = home, .relative = ".zprofile", .joined = zprofile);
    (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = zprofile);
    cli_unity_file(home, ".bash_profile", "y\n");
    TEST_ASSERT_TRUE(profile_line("export A=1", 1));
    TEST_ASSERT_EQUAL_STRING("x\n", profile_text(home, ".profile"));
    TEST_ASSERT_EQUAL_STRING("y\n", profile_text(home, ".bash_profile"));
    TEST_ASSERT_FALSE(EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = zprofile));
    // a profile that the call cannot write, or a cell the pool refuses, fails the call
    s_write_refused = 1;
    TEST_ASSERT_FALSE(profile_line("export B=1", 0));
    TEST_ASSERT_NOT_NULL(cellul.find(&(CatenaFinitaCfg){
        .src = s_own_why, .cap = sizeof(s_own_why), .other = ".profile", .other_cap = CLI_POOL_BYTES}));
    s_write_refused = 0;
    s_temporary_refused = 1;
    TEST_ASSERT_FALSE(profile_line("export B=1", 0));
    (void)EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "HOME", .value = before);
}

// `text` with the build's separator of a list where it has ';', in one of four places that the calls take in turn
static const char *listed(const char *text)
{
    static char s_listed[4][256];
    static unsigned int s_turn;
    char *const out = s_listed[s_turn];
    s_turn = (s_turn + 1u) % 4u;
    unsigned int at = 0u;
    for (; (text[at] != '\0') && (at + 1u < sizeof(s_listed[0])); at += 1u)
    {
        out[at] = (text[at] == ';') ? g_cli_system_facts.list_separator : text[at];
    }
    out[at] = '\0';
    return out;
}

// the folder `folder` put on the registry's Path, or taken off where `remove`: whether the call did it
static int registry_folder(const char *folder, int remove)
{
    VerbaLinea why = own_why();
    return remove ? cli_toolchains_path_folder_remove(
                        &(CliToolchainsErrMsgFolderCfg){.folder = (char *)(embed_word)folder, .err_msg = &why})
                  : cli_toolchains_path_folder_add(
                        &(CliToolchainsErrMsgFolderCfg){.folder = (char *)(embed_word)folder, .err_msg = &why});
}

void test_a_folder_goes_on_the_registrys_path_once_and_comes_off_it_again(void)
{
    s_stand = 1;
    s_test_facts.path_in_profiles = 0;
    // a reader with no Path gets one of the folder, and every open program a notice
    TEST_ASSERT_TRUE(registry_folder("/f/one", 0));
    TEST_ASSERT_EQUAL_STRING("/f/one", s_registry_set);
    TEST_ASSERT_EQUAL_UINT(1u, s_announced);
    // a Path that names the folder already stays as it is
    s_registry = listed("/a;/f/one");
    TEST_ASSERT_TRUE(registry_folder("/f/one", 0));
    TEST_ASSERT_EQUAL_UINT(1u, s_announced);
    // a Path the registry refuses to set, or a cell the pool refuses, fails the call
    s_registry = "/a";
    s_set_refused = 1;
    TEST_ASSERT_FALSE(registry_folder("/f/one", 0));
    s_set_refused = 0;
    s_temporary_refused = 1;
    TEST_ASSERT_FALSE(registry_folder("/f/one", 0));
}

// a Path with an empty entry and an entry past a path's room around the folder /f/one
static char s_long_registry[CLI_PATH_MAX_LEN + 64u];

void test_a_folder_comes_off_the_registrys_path_and_a_longer_entry_stays(void)
{
    s_stand = 1;
    s_test_facts.path_in_profiles = 0;
    // a reader with no Path, or a Path without the folder, has nothing to take off
    TEST_ASSERT_TRUE(registry_folder("/f/one", 1));
    s_registry = listed("/a;/b");
    TEST_ASSERT_TRUE(registry_folder("/f/one", 1));
    TEST_ASSERT_EQUAL_UINT(0u, s_announced);
    // the folder comes off, the empty entry goes, and the entry past a path's room stays as it is
    VerbaLinea path = {s_long_registry, sizeof(s_long_registry), 0ULL};
    mmgr_line_put(&path, listed("/a;;/"));
    for (unsigned int at = 0u; at < CLI_PATH_MAX_LEN + 8u; at += 1u)
    {
        mmgr_line_ch(&path, 'l');
    }
    mmgr_line_put(&path, listed(";/f/one;/b"));
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&path));
    s_registry = s_long_registry;
    TEST_ASSERT_TRUE(registry_folder("/f/one", 1));
    TEST_ASSERT_EQUAL_UINT(1u, s_announced);
    TEST_ASSERT_EQUAL_STRING_LEN(listed("/a;/l"), s_registry_set, 5u);
    TEST_ASSERT_EQUAL_UINT64(CLI_UNITY_LENGTH(s_long_registry) - 8u, CLI_UNITY_LENGTH(s_registry_set));
    TEST_ASSERT_NULL(cellul.find(&(CatenaFinitaCfg){
        .src = s_registry_set, .cap = sizeof(s_registry_set), .other = "/f/one", .other_cap = CLI_POOL_BYTES}));
    // a Path the registry refuses to set, or a cell the pool refuses, fails the call
    s_registry = listed("/a;/f/one");
    s_set_refused = 1;
    TEST_ASSERT_FALSE(registry_folder("/f/one", 1));
    s_set_refused = 0;
    s_temporary_refused = 1;
    TEST_ASSERT_FALSE(registry_folder("/f/one", 1));
}

// `what` put on the PATH, its folder into `folder`: whether the call did it
static int put_on_path(const char *what, char *folder)
{
    VerbaLinea why = own_why();
    const int done =
        cli_toolchains_add_to_path(&(CliToolchainsErrMsgFolderCfg){.what = what, .folder = folder, .err_msg = &why});
    (void)mmgr_line_finish(&why);
    return done;
}

void test_orior_or_a_toolchain_goes_on_the_path_where_its_folder_is_found(void)
{
    s_stand = 1;
    s_test_facts.path_in_profiles = 0;
    char folder[CLI_PATH_MAX_LEN];
    // the call puts neither orior with no folder of its own, nor a toolchain that the manifest does not name, on it
    TEST_ASSERT_FALSE(put_on_path("orior", folder));
    TEST_ASSERT_FALSE(put_on_path("no-such-toolchain", folder));
    TEST_ASSERT_NOT_EQUAL_UINT8('\0', s_own_why[0]);
    // orior's own folder goes on it
    s_program = "/o/bin/orior";
    s_full_found = 1;
    TEST_ASSERT_TRUE(put_on_path("orior", folder));
    TEST_ASSERT_EQUAL_STRING("/o/bin", folder);
    TEST_ASSERT_EQUAL_STRING("/o/bin", s_registry_set);
    // a toolchain whose program the search does not find names itself in why, and one it finds goes on
    TEST_ASSERT_FALSE(put_on_path("llvm", folder));
    TEST_ASSERT_NOT_EQUAL_UINT8('\0', s_own_why[0]);
    s_found_has = 1;
    TEST_ASSERT_TRUE(put_on_path("llvm", folder));
    TEST_ASSERT_EQUAL_STRING("/found/bin", folder);
    TEST_ASSERT_EQUAL_STRING("/found/bin", s_registry_set);
    // a reader's own toolchain with no name, whose program the search does not find, names itself by its id
    s_manifest = "{\"tools\":[{\"id\":\"nameless-tool\"}]}";
    s_found_has = 0;
    TEST_ASSERT_FALSE(put_on_path("nameless-tool", folder));
    TEST_ASSERT_NOT_NULL(cellul.find(&(CatenaFinitaCfg){
        .src = s_own_why, .cap = sizeof(s_own_why), .other = "nameless-tool", .other_cap = CLI_POOL_BYTES}));
}
