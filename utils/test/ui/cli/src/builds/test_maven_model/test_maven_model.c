// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_maven_model.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/builds/maven_model.c
//
// Its cases come from the first suite test_maven.
//
// test_maven.c: a POM is checked, broken XML is found, a POM completes its elements, properties and values, and the
// compiler's settings are read and set
//
// The source compiles here too, under stand-ins. The pool's guard refuses the temporary cell that a case names, and a
// model's room for properties and text shrinks where a case says
#include "ui/cli/src/builds/maven.h"
#include "ui/cli/src/builds/maven_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the temporary cell at count `s_refused` that the pool refuses, none where 0
static unsigned int s_refused;
static unsigned int s_taken;
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *s_test_guard = &s_guard;

static void *temporary_given(size_t size, const CellOwner *owner)
{
    s_taken += 1u;
    return (s_taken == s_refused) ? NULL : g_platform_guard->temporary_buf_alloc(size, owner);
}

// the properties, managed dependencies and bytes of text that a model holds, where the case gives them, 0 for the
// tree's own
static unsigned int s_properties_room;
static unsigned int s_text_room;
static int s_pool_filled;
static unsigned int s_managed_room;

static void model_alloc_given(const CliMavenTextSizeModelCtx *args)
{
    // the pool filled where 2, before the model takes its cells, so that it gets none
    if (s_pool_filled == 2)
    {
        cli_unity_pool_filled(g_checks_owner);
    }
    cli_maven_text_size_model_internal.model_alloc(args);
    if (s_properties_room != 0u)
    {
        args->model->property_capacity = s_properties_room;
    }
    if (s_text_room != 0u)
    {
        args->model->text_capacity = s_text_room;
    }
    if (s_managed_room != 0u)
    {
        args->model->managed_capacity = s_managed_room;
    }
    // the pool filled where 1, once the model has its cells, so that the parse of its POM gets none
    if (s_pool_filled == 1)
    {
        cli_unity_pool_filled(g_checks_owner);
    }
}

static const CliMavenTextSizeModelNs s_test_alloc = {.model_alloc = model_alloc_given};

#define g_platform_guard s_test_guard
#define cli_maven_text_size_model_internal s_test_alloc
#include "ui/cli/src/builds/maven_model.c"
#undef g_platform_guard
#undef cli_maven_text_size_model_internal

#define POM_PATH "/t/pom.xml"

// the item of `items` that shows `label`, NULL where none does
static const CliCompletion *item_labeled(const CliCompletions *items, const char *label)
{
    for (unsigned int at = 0u; at < items->count; at += 1u)
    {
        const CliCompletion *const item = &items->item[at];
        if ((item->label_size == CLI_UNITY_LENGTH(label)) &&
            (memor.cmp(&(MemoriaCfg){.src = items->text + item->label_at, .other = label, .bytes = item->label_size}) ==
             0))
        {
            return item;
        }
    }
    return NULL;
}

// the item inserts `required`
static void assert_inserts(const char *required, const CliCompletions *items, const CliCompletion *item)
{
    TEST_ASSERT_NOT_NULL(item);
    CLI_TEST_ASSERT_TEXT(required, items->text + item->insert_at, item->insert_size);
}

// what completes the POM ending in `text`
static const CliCompletions *completed(const char *text)
{
    return cli_unity_build_completed("/t", POM_PATH, text);
}

void setUp(void)
{
    cli_unity_begun();
    s_guard = *g_platform_guard;
    s_guard.temporary_buf_alloc = temporary_given;
    s_refused = 0u;
    s_taken = 0u;
    s_properties_room = 0u;
    s_text_room = 0u;
    s_pool_filled = 0;
    s_managed_room = 0u;
}

// the reader's home given back where a case changed it and ended before it gave it back
static int s_home_kept;
static void home_given_back(void);

void tearDown(void)
{
    if (s_home_kept)
    {
        home_given_back();
    }
    cli_unity_pool_emptied();
}

// the bytes of the file at `path` compared with `text`: 1 where they are the same
static int file_reads(const char *path, const char *text)
{
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = EMBED_CALL(cli_path_internal.file_alloc, CliPathCtx, .path = path,
                                                  .size_pointer = &size, .owner = g_checks_owner);
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = CLI_POOL_BYTES});
    const int same = (bytes != NULL) && (size == length) &&
                     (memor.cmp(&(MemoriaCfg){.src = bytes, .other = text, .bytes = length}) == 0);
    g_platform_guard->buf_release((void *)(embed_word)bytes, g_checks_owner);
    return same;
}

void test_group_id_is_offered_as_a_snippet(void)
{
    const CliCompletions *const items = completed("<project>\n  <dependencies>\n    <dependency>\n      <gr");
    const CliCompletion *const group = item_labeled(items, "groupId");
    assert_inserts("groupId>$0</groupId>", items, group);
    TEST_ASSERT_TRUE(group->snippet);
}

void test_a_closing_tag_is_offered(void)
{
    const CliCompletions *const items = completed("<project>\n  <build>\n  </");
    TEST_ASSERT_GREATER_THAN_UINT(0u, items->count);
    assert_inserts("build>", items, &items->item[0]);
}

void test_a_property_completes_after_its_dot(void)
{
    const CliCompletions *const items = completed("<project><properties><a.b>1</a.b></properties><version>${a.");
    TEST_ASSERT_EQUAL_UINT(1u, items->count);
    TEST_ASSERT_NOT_NULL(item_labeled(items, "b"));
}

void test_a_scope_completes(void)
{
    TEST_ASSERT_NOT_NULL(item_labeled(completed("<project><dependencies><dependency><scope>te"), "test"));
}

void test_a_compiler_property_completes_inside_the_properties(void)
{
    const CliCompletions *const items = completed("<project><properties><maven.");
    assert_inserts("compiler.release>$0</maven.compiler.release>", items, item_labeled(items, "compiler.release"));
}

void test_mavens_settings_are_made_where_there_are_none_and_left_where_there_are(void)
{
    char home[CLI_PATH_MAX_LEN];
    cli_unity_folder("maven_home", home);
    char was_profile[CLI_PATH_MAX_LEN];
    char was_home[CLI_PATH_MAX_LEN];
    const int had_profile = platform_environment("USERPROFILE", was_profile, sizeof(was_profile)) != 0ULL;
    const int had_home = platform_environment("HOME", was_home, sizeof(was_home)) != 0ULL;
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set("USERPROFILE", home));
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set("HOME", home));
    char path[CLI_PATH_MAX_LEN];
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int found = EMBED_CALL(cli_maven_out_internal.user_settings, CliMavenOutCtx, .out_capacity = path);
    const int made = found && EMBED_CALL(cli_path_text_err_msg_internal.home_file_ensure, CliPathTextErrMsgCtx,
                                         .path = path, .text = CLI_MAVEN_SETTINGS_EMPTY, .err_msg = &err_msg);
    const int empty_document =
        made && file_reads(path, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                                 "<settings xmlns=\"http://maven.apache.org/SETTINGS/1.2.0\"\n"
                                 "          xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\"\n"
                                 "          xsi:schemaLocation=\"http://maven.apache.org/SETTINGS/1.2.0 "
                                 "https://maven.apache.org/xsd/settings-1.2.0.xsd\">\n"
                                 "</settings>\n");
    const int under_m2 =
        cellul.has(&(CatenaFinitaCfg){.src = path, .cap = sizeof(path), .other = ".m2", .other_cap = sizeof(".m2")});
    TEST_ASSERT_TRUE(EMBED_CALL(cli_path_bytes_internal.file_append, CliPathBytesCtx, .path = path,
                                .bytes = "<settings/>\n", .size = 12u, .fresh = 1));
    const int again = EMBED_CALL(cli_path_text_err_msg_internal.home_file_ensure, CliPathTextErrMsgCtx, .path = path,
                                 .text = CLI_MAVEN_SETTINGS_EMPTY, .err_msg = &err_msg);
    const int retained = again && file_reads(path, "<settings/>\n");
    (void)platform_environment_set("USERPROFILE", had_profile ? was_profile : "");
    (void)platform_environment_set("HOME", had_home ? was_home : "");
    TEST_ASSERT_TRUE_MESSAGE(made, why);
    TEST_ASSERT_TRUE_MESSAGE(under_m2, path);
    TEST_ASSERT_TRUE_MESSAGE(empty_document, "Maven's empty settings document is written where none was");
    TEST_ASSERT_TRUE_MESSAGE(retained, "settings already there are kept");
}

// ---- the model of a POM ----

// The reader's home made the folder `home`, its old values kept to give back, or no home at all where `home` is NULL
static char s_was_profile[CLI_PATH_MAX_LEN];
static char s_was_home[CLI_PATH_MAX_LEN];
static int s_had_profile;
static int s_had_home;

static void home_set(const char *home)
{
    // the reader's own values kept once, before the first change
    if (!s_home_kept)
    {
        s_had_profile = platform_environment("USERPROFILE", s_was_profile, sizeof(s_was_profile)) != 0ULL;
        s_had_home = platform_environment("HOME", s_was_home, sizeof(s_was_home)) != 0ULL;
        s_home_kept = 1;
    }
    (void)platform_environment_set("USERPROFILE", (home != NULL) ? home : "");
    (void)platform_environment_set("HOME", (home != NULL) ? home : "");
}

static void home_given_back(void)
{
    (void)platform_environment_set("USERPROFILE", s_had_profile ? s_was_profile : "");
    (void)platform_environment_set("HOME", s_had_home ? s_was_home : "");
    s_home_kept = 0;
}

// the POM `text` written at `relative` under `root`, and its path into `path`
static void pom_written(const char *root, const char *relative, const char *text, char *path)
{
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = root, .relative = relative, .joined = path);
    char folder[CLI_PATH_MAX_LEN];
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_path_out_type_internal.path_parent, CliPathOutTypeCtx, .path = path, .out = folder));
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder));
    cli_unity_file(root, relative, text);
}

// the model of the POM at `path` reading `text`, in a static model
static CliMavenModel *model_of(const char *path, const char *text)
{
    static CliMavenModel s_model;
    cli_maven_model_get(
        &(CliMavenTextSizeModelCtx){.path = path, .text = text, .size = CLI_UNITY_LENGTH(text), .model = &s_model});
    return &s_model;
}

// the property `name` of the model resolved, in a static text
static const char *resolved(const CliMavenModel *model, const char *name)
{
    static char s_value[256];
    VerbaLinea out = {s_value, sizeof(s_value), 0ULL};
    cli_maven_resolve(
        &(CliMavenSizeOutCtx){.value = name, .size = CLI_UNITY_LENGTH(name), .model_read = model, .out = &out});
    (void)mmgr_line_finish(&out);
    return s_value;
}

static const char s_parent_pom[] =
    "<project><groupId>g</groupId><artifactId>parent</artifactId><version>1.0</version>"
    "<properties><x>px</x><v>${x}-v</v><loop>${loop}</loop></properties>"
    "<dependencyManagement><dependencies><dependency><groupId>${project.groupId}</groupId>"
    "<artifactId>lib</artifactId><scope>import</scope></dependency><other/>"
    "<dependency><groupId>g</groupId></dependency></dependencies></dependencyManagement>"
    "<profiles><profile><properties><prof>p</prof></properties></profile><other/></profiles></project>";

void test_a_poms_model_takes_its_parents_properties_profiles_and_managed_dependencies(void)
{
    char root[CLI_PATH_MAX_LEN];
    char parent[CLI_PATH_MAX_LEN];
    char child[CLI_PATH_MAX_LEN];
    cli_unity_folder("maven_model_tree", root);
    pom_written(root, "parent/pom.xml", s_parent_pom, parent);
    static const char s_child[] = "<project><parent><groupId>g</groupId><artifactId>parent</artifactId>"
                                  "<version>1.0</version><relativePath>../parent</relativePath></parent>"
                                  "<artifactId>child</artifactId><properties><x>cx</x></properties></project>";
    pom_written(root, "child/pom.xml", s_child, child);
    const CliMavenModel *const model = model_of(child, s_child);
    TEST_ASSERT_TRUE(model->whole);
    TEST_ASSERT_TRUE(model->imports);
    TEST_ASSERT_EQUAL_UINT(1u, model->managed);
    CLI_TEST_ASSERT_TEXT("g:lib", model->text + model->managed_at[0], model->managed_size[0]);
    TEST_ASSERT_EQUAL_STRING("1.0", resolved(model, "${project.parent.version}"));
    TEST_ASSERT_EQUAL_STRING("1.0", resolved(model, "${project.version}"));
    TEST_ASSERT_EQUAL_STRING("child", resolved(model, "${project.artifactId}"));
    TEST_ASSERT_EQUAL_STRING("p", resolved(model, "${prof}"));
    // a value of values resolves in turns, and one that names itself stops after its turns
    TEST_ASSERT_EQUAL_STRING("cx-v", resolved(model, "${v}"));
    TEST_ASSERT_EQUAL_STRING("${loop}", resolved(model, "${loop}"));
    TEST_ASSERT_EQUAL_STRING("${none}", resolved(model, "${none}"));
    TEST_ASSERT_EQUAL_STRING("${open", resolved(model, "${open"));
    unsigned long long size = 1ULL;
    TEST_ASSERT_NULL(EMBED_CALL(cli_maven_size_internal.property, CliMavenSizeCtx, .model_read = model, .name = "none",
                                .size = 4u, .value_size = &size));
    TEST_ASSERT_EQUAL_UINT64(0ULL, size);
}

void test_a_parent_found_by_the_default_path_or_in_the_local_repository_or_not_at_all(void)
{
    char root[CLI_PATH_MAX_LEN];
    char parent[CLI_PATH_MAX_LEN];
    char child[CLI_PATH_MAX_LEN];
    cli_unity_folder("maven_model_parents", root);
    pom_written(root, "pom.xml", s_parent_pom, parent);
    // a parent with no relative path is the POM of the folder above
    static const char s_default[] = "<project><parent><groupId>g</groupId><artifactId>parent</artifactId>"
                                    "<version>1.0</version></parent></project>";
    pom_written(root, "a/pom.xml", s_default, child);
    TEST_ASSERT_TRUE(model_of(child, s_default)->whole);
    // an empty relative path finds the parent in the local repository that the settings name
    char home[CLI_PATH_MAX_LEN];
    cli_unity_folder("maven_model_home", home);
    home_set(home);
    char repository[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = home, .relative = "repo", .joined = repository);
    char settings[CLI_PATH_MAX_LEN];
    char text[CLI_PATH_MAX_LEN + 64u];
    VerbaLinea line = {text, sizeof(text), 0ULL};
    mmgr_line_put(&line, "<settings><localRepository>");
    mmgr_line_put(&line, repository);
    mmgr_line_put(&line, "</localRepository></settings>");
    (void)mmgr_line_finish(&line);
    pom_written(home, ".m2/settings.xml", text, settings);
    char stored[CLI_PATH_MAX_LEN];
    pom_written(home, "repo/g/sub/parent/1.0/parent-1.0.pom", s_parent_pom, stored);
    static const char s_stored[] = "<project><parent><groupId>g.sub</groupId><artifactId>parent</artifactId>"
                                   "<version>1.0</version><relativePath/></parent></project>";
    pom_written(root, "b/pom.xml", s_stored, child);
    const CliMavenModel *const from_repository = model_of(child, s_stored);
    TEST_ASSERT_TRUE(from_repository->whole);
    TEST_ASSERT_EQUAL_STRING("px", resolved(from_repository, "${x}"));
    // a parent named by no coordinates, a POM past the max bytes of one, and a parent that is the POM itself
    static const char s_bare[] = "<project><parent><relativePath>../none</relativePath></parent></project>";
    pom_written(root, "c/pom.xml", s_bare, child);
    TEST_ASSERT_FALSE(model_of(child, s_bare)->whole);
    static char s_large[CLI_MAVEN_POM_TEXT + 64u];
    memor.set(&(MemoriaCfg){.dst = s_large, .val = ' ', .bytes = sizeof(s_large) - 1u});
    memor.cpy(&(MemoriaCfg){.dst = s_large, .src = "<project/>", .bytes = 10u});
    char large[CLI_PATH_MAX_LEN];
    pom_written(root, "large/pom.xml", s_large, large);
    static const char s_to_large[] = "<project><parent><relativePath>../large</relativePath></parent></project>";
    pom_written(root, "d/pom.xml", s_to_large, child);
    TEST_ASSERT_FALSE(model_of(child, s_to_large)->whole);
    static const char s_self[] = "<project><parent><relativePath>pom.xml</relativePath></parent></project>";
    pom_written(root, "e/pom.xml", s_self, child);
    TEST_ASSERT_FALSE(model_of(child, s_self)->whole);
    // settings that name no repository fall back to the home's own, and no home names none
    pom_written(home, ".m2/settings.xml", "<settings/>", settings);
    char named[CLI_PATH_MAX_LEN];
    TEST_ASSERT_TRUE(EMBED_CALL(cli_maven_out_internal.local_repository, CliMavenOutCtx, .out_capacity = named));
    CLI_TEST_ASSERT_CONTAINS(".m2/repository", named);
    home_set(NULL);
    const int none = EMBED_CALL(cli_maven_out_internal.local_repository, CliMavenOutCtx, .out_capacity = named);
    const int no_settings = EMBED_CALL(cli_maven_out_internal.user_settings, CliMavenOutCtx, .out_capacity = named);
    home_given_back();
    TEST_ASSERT_FALSE(none);
    TEST_ASSERT_FALSE(no_settings);
}

void test_an_empty_pom_or_one_the_pool_cannot_read_gives_its_model_what_it_can(void)
{
    char root[CLI_PATH_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    cli_unity_folder("maven_model_cells", root);
    pom_written(root, "pom.xml", s_parent_pom, path);
    // no root element
    TEST_ASSERT_TRUE(model_of(path, "")->whole);
    // the value's cell, then the cell of the holder's texts
    for (unsigned int at = 1u; at <= 2u; at += 1u)
    {
        s_taken = 0u;
        s_refused = at;
        TEST_ASSERT_FALSE(model_of(path, s_parent_pom)->whole);
    }
    // a model with room for one property and one with no room for its texts keep what fits
    s_refused = 0u;
    s_properties_room = 1u;
    TEST_ASSERT_EQUAL_UINT(1u, model_of(path, s_parent_pom)->properties);
    s_properties_room = 0u;
    s_text_room = 4u;
    TEST_ASSERT_EQUAL_UINT(0u, model_of(path, s_parent_pom)->managed);
    // a value resolved with no cell for its turns goes out as it is
    s_text_room = 0u;
    const CliMavenModel *const model = model_of(path, s_parent_pom);
    s_taken = 0u;
    s_refused = 1u;
    TEST_ASSERT_EQUAL_STRING("${x}", resolved(model, "${x}"));
}

void test_the_names_that_maven_gives_a_pom_are_free(void)
{
    static const char *const s_free[4] = {"project.version", "env", "sha1", "basedir"};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        TEST_ASSERT_TRUE(EMBED_CALL(cli_maven_size_name_internal.free, CliMavenSizeNameCtx, .name = s_free[at],
                                    .size = CLI_UNITY_LENGTH(s_free[at])));
    }
    TEST_ASSERT_FALSE(EMBED_CALL(cli_maven_size_name_internal.free, CliMavenSizeNameCtx, .name = "mine.x", .size = 6u));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_maven_size_name_internal.free, CliMavenSizeNameCtx, .name = "sha2", .size = 4u));
}

void test_a_build_runs_the_nearest_wrapper_inside_the_tree_or_maven(void)
{
    char root[CLI_PATH_MAX_LEN];
    char inner[CLI_PATH_MAX_LEN];
    char out[CLI_PATH_MAX_LEN];
    cli_unity_folder("maven_model_program", root);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = root, .relative = "a/b", .joined = inner);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = inner));
    // no wrapper: maven itself; a wrapper at the top: two folders up; a wrapper in the folder: its own
    EMBED_CALL(cli_maven_out_internal.program, CliMavenOutCtx, .out_capacity = out, .root = root, .folder = inner);
    TEST_ASSERT_EQUAL_STRING("mvn", out);
    cli_unity_file(root, "mvnw", "");
    EMBED_CALL(cli_maven_out_internal.program, CliMavenOutCtx, .out_capacity = out, .root = root, .folder = inner);
    TEST_ASSERT_EQUAL_STRING("../../mvnw", out);
    cli_unity_file(inner, "mvnw", "");
    EMBED_CALL(cli_maven_out_internal.program, CliMavenOutCtx, .out_capacity = out, .root = root, .folder = inner);
    TEST_ASSERT_EQUAL_STRING("./mvnw", out);
    // the tree's own folder, and a folder after a `\`, which POSIX keeps in its name, look no higher
    EMBED_CALL(cli_maven_out_internal.program, CliMavenOutCtx, .out_capacity = out, .root = inner, .folder = inner);
    TEST_ASSERT_EQUAL_STRING("./mvnw", out);
    char back[CLI_PATH_MAX_LEN];
    VerbaLinea named = {back, sizeof(back), 0ULL};
    mmgr_line_put(&named, root);
    mmgr_line_put(&named, "\\x");
    (void)mmgr_line_finish(&named);
    EMBED_CALL(cli_maven_out_internal.program, CliMavenOutCtx, .out_capacity = out, .root = root, .folder = back);
    // a folder outside the tree looks no higher
    char beside[CLI_PATH_MAX_LEN];
    cli_unity_folder("maven_model_beside", beside);
    EMBED_CALL(cli_maven_out_internal.program, CliMavenOutCtx, .out_capacity = out, .root = root, .folder = beside);
    TEST_ASSERT_EQUAL_STRING("mvn", out);
    // a tree with no root of its own climbs to the top of the file system, which has no folder above it
    EMBED_CALL(cli_maven_out_internal.program, CliMavenOutCtx, .out_capacity = out, .root = "", .folder = beside);
    TEST_ASSERT_EQUAL_STRING("mvn", out);
}

void test_settings_with_no_repository_in_them_give_the_homes_own(void)
{
    char home[CLI_PATH_MAX_LEN];
    char settings[CLI_PATH_MAX_LEN];
    char named[CLI_PATH_MAX_LEN];
    cli_unity_folder("maven_model_settings", home);
    home_set(home);
    // no settings, settings with no element, and settings whose repository is empty
    const int none = EMBED_CALL(cli_maven_out_internal.local_repository, CliMavenOutCtx, .out_capacity = named);
    pom_written(home, ".m2/settings.xml", "<!-- none -->", settings);
    const int no_element = EMBED_CALL(cli_maven_out_internal.local_repository, CliMavenOutCtx, .out_capacity = named);
    pom_written(home, ".m2/settings.xml", "<settings><localRepository></localRepository></settings>", settings);
    const int empty = EMBED_CALL(cli_maven_out_internal.local_repository, CliMavenOutCtx, .out_capacity = named);
    home_given_back();
    TEST_ASSERT_TRUE(none && no_element && empty);
    CLI_TEST_ASSERT_CONTAINS(".m2/repository", named);
}

void test_a_parent_that_names_too_little_or_too_much_is_not_found(void)
{
    char root[CLI_PATH_MAX_LEN];
    char child[CLI_PATH_MAX_LEN];
    cli_unity_folder("maven_model_names", root);
    char home[CLI_PATH_MAX_LEN];
    cli_unity_folder("maven_model_names_home", home);
    home_set(home);
    // a POM's path with no folder in it, and parents that name a group alone, or a group and an artifact
    const int no_folder = model_of("pom.xml", "<project><parent/></project>")->whole;
    static const char s_group[] = "<project><parent><relativePath/><groupId>g</groupId></parent></project>";
    pom_written(root, "a/pom.xml", s_group, child);
    const int group = model_of(child, s_group)->whole;
    static const char s_artifact[] =
        "<project><parent><relativePath/><groupId>g</groupId><artifactId>a</artifactId></parent></project>";
    const int artifact = model_of(child, s_artifact)->whole;
    // a relative path past the room of a path, and coordinates whose place in the repository is past it
    static char s_long[CLI_PATH_MAX_LEN + 128u];
    VerbaLinea line = {s_long, sizeof(s_long), 0ULL};
    mmgr_line_put(&line, "<project><parent><relativePath>");
    for (unsigned int at = 0u; at < CLI_PATH_MAX_LEN; at += 1u)
    {
        mmgr_line_ch(&line, 'r');
    }
    mmgr_line_put(&line, "</relativePath></parent></project>");
    (void)mmgr_line_finish(&line);
    const int long_relative = model_of(child, s_long)->whole;
    line.at = 0ULL;
    mmgr_line_put(&line, "<project><parent><relativePath/><groupId>g</groupId><artifactId>");
    for (unsigned int at = 0u; at < 500u; at += 1u)
    {
        mmgr_line_ch(&line, 'a');
    }
    mmgr_line_put(&line, "</artifactId><version>1</version></parent></project>");
    (void)mmgr_line_finish(&line);
    const int long_place = model_of(child, s_long)->whole;
    // a parent named in full, read with no home to find the repository in
    static const char s_full[] = "<project><parent><relativePath/><groupId>g</groupId><artifactId>a</artifactId>"
                                 "<version>1</version></parent></project>";
    home_set(NULL);
    const int no_home = model_of(child, s_full)->whole;
    home_given_back();
    TEST_ASSERT_FALSE(no_folder);
    TEST_ASSERT_FALSE(group);
    TEST_ASSERT_FALSE(artifact);
    TEST_ASSERT_FALSE(long_relative);
    TEST_ASSERT_FALSE(long_place);
    TEST_ASSERT_FALSE(no_home);
}

void test_properties_and_dependencies_the_model_cannot_hold_are_left_out(void)
{
    char root[CLI_PATH_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    cli_unity_folder("maven_model_holds", root);
    // A property with elements inside it is empty, and so is one past the room of a value. The model manages no
    // dependency with no group, none whose key is past the room of a value, and none past its room
    static char s_pom[(1u << 17u) + 1024u];
    VerbaLinea line = {s_pom, sizeof(s_pom), 0ULL};
    mmgr_line_put(&line, "<project><properties><inner><b/></inner><big>");
    for (unsigned int at = 0u; at < (1u << 15u) + 16u; at += 1u)
    {
        mmgr_line_ch(&line, 'h');
    }
    mmgr_line_put(&line, "</big><bigger>");
    for (unsigned int at = 0u; at < (1u << 16u) + 16u; at += 1u)
    {
        mmgr_line_ch(&line, 'h');
    }
    mmgr_line_put(&line, "</bigger></properties><dependencyManagement><dependencies>"
                         "<dependency><artifactId>a</artifactId><scope>system</scope></dependency>"
                         "<dependency><groupId>${big}</groupId><artifactId>${big}</artifactId><scope>test</scope>"
                         "</dependency><dependency><groupId>g</groupId><artifactId>a</artifactId></dependency>"
                         "<dependency><groupId>g</groupId><artifactId>b</artifactId></dependency>"
                         "</dependencies></dependencyManagement></project>");
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&line));
    pom_written(root, "pom.xml", "<project/>", path);
    s_managed_room = 1u;
    const CliMavenModel *const model = model_of(path, s_pom);
    TEST_ASSERT_FALSE(model->imports);
    TEST_ASSERT_EQUAL_STRING("", resolved(model, "${inner}"));
    TEST_ASSERT_EQUAL_STRING("", resolved(model, "${bigger}"));
    TEST_ASSERT_EQUAL_UINT(1u, model->managed);
    // the parse of a POM with no cell left to it leaves the model not whole
    s_pool_filled = 1;
    TEST_ASSERT_FALSE(model_of(path, "<project/>")->whole);
    // and so does a model whose own cell the pool refuses
    cli_unity_pool_emptied();
    s_pool_filled = 2;
    TEST_ASSERT_FALSE(model_of(path, "<project/>")->whole);
}
