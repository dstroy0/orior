// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_builds.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/builds/builds.c
//
// Its cases come from the first suites test_builds, test_gradle, test_maven, test_scons and test_version_catalog.
//
// test_builds.c: build files. The type goes by the file's name, and values complete after the typed text. Positions
// count UTF-16 columns, and the near names come as offers. The update of the snapshots runs the build's program in its
// folder
#include "includes/file_defs/qry/writer/qry_member.h"
#include "ui/cli/src/builds/builds.h"
#include "ui/cli/src/builds/gradle_internal.h"
#include "ui/cli/src/builds/maven.h"
#include "ui/cli/src/builds/maven_internal.h"
#include "ui/cli/src/builds/scons_internal.h"
#include "ui/cli/src/builds/version_catalog_internal.h"
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/command_line/pool.h"
#include "ui/cli/src/messages/messages.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static void builds_set_up(void)
{
    cli_unity_begun();
}

static void builds_tear_down(void)
{
}

void test_gradle_scripts_and_settings_are_gradle(void)
{
    TEST_ASSERT_EQUAL_UINT(CLI_BUILD_GRADLE,
                           EMBED_CALL(cli_builds_path.build_type_get, CliBuildsPathCfg, .path = "a/build.gradle.kts"));
    TEST_ASSERT_EQUAL_UINT(CLI_BUILD_GRADLE,
                           EMBED_CALL(cli_builds_path.build_type_get, CliBuildsPathCfg, .path = "settings.gradle"));
}

void test_a_version_catalog_is_a_catalog(void)
{
    TEST_ASSERT_EQUAL_UINT(CLI_BUILD_CATALOG, EMBED_CALL(cli_builds_path.build_type_get, CliBuildsPathCfg,
                                                         .path = "gradle/libs.versions.toml"));
}

void test_a_pom_is_maven(void)
{
    TEST_ASSERT_EQUAL_UINT(CLI_BUILD_MAVEN,
                           EMBED_CALL(cli_builds_path.build_type_get, CliBuildsPathCfg, .path = "x/pom.xml"));
}

void test_a_sconscript_is_scons(void)
{
    TEST_ASSERT_EQUAL_UINT(CLI_BUILD_SCONS,
                           EMBED_CALL(cli_builds_path.build_type_get, CliBuildsPathCfg, .path = "src/SConscript"));
}

void test_a_cargo_manifest_is_none_of_them(void)
{
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_CALL(cli_builds_path.build_type_get, CliBuildsPathCfg, .path = "Cargo.toml"));
}

void test_an_update_of_the_snapshots_with_no_tree_open_is_refused(void)
{
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    TEST_ASSERT_FALSE(
        EMBED_CALL(cli_builds_path_root.build_snapshots_update, CliBuildsPathRootCfg, .root = NULL, .err_msg = &err_msg));
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_EQUAL_STRING(cli_message("root.no-folder-open"), why);
}

void test_the_update_of_the_snapshots_runs_the_wrapper_on_a_job_in_the_builds_folder_to_its_end(void)
{
    char root[CLI_PATH_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    cli_unity_folder("builds_update_snapshots", root);
    cli_unity_file(root, "pom.xml", "<project/>");
    // each wrapper writes its words into a file of the folder that it runs in
    cli_unity_file(root, "mvnw", "#!/bin/sh\necho \"$@\" > ran.txt\n");
    cli_unity_file(root, "mvnw.cmd", "@echo %* > ran.txt\r\n");
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = root, .relative = "mvnw", .joined = path);
    if (g_cli_system_facts.program_end[0] == '\0')
    {
        const char *const marked[4] = {"chmod", "+x", path, NULL};
        long long code = -1LL;
        TEST_ASSERT_TRUE(platform_program_shared(&(PlatformStart){.words = marked, .err_msg = &err_msg}, &code));
    }
    TEST_ASSERT_TRUE(EMBED_CALL(cli_builds_path_root.build_snapshots_update, CliBuildsPathRootCfg, .root = root,
                                .err_msg = &err_msg));
    cli_build_snapshots_waited();
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = root, .relative = "ran.txt", .joined = path);
    static char s_ran[256];
    const unsigned long long size = qry_member_file_read(path, (unsigned char *)s_ran, sizeof(s_ran) - 1u);
    TEST_ASSERT_NOT_EQUAL(QRY_MEMBER_UNREAD, size);
    s_ran[size] = '\0';
    CLI_TEST_ASSERT_CONTAINS("-U dependency:resolve", s_ran);
}

void test_the_snapshots_update_is_mavens_at_a_pom_gradles_at_a_gradle_build_and_none_where_no_build_is(void)
{
    char root[CLI_PATH_MAX_LEN];
    char folder[CLI_PATH_MAX_LEN];
    char program[CLI_PATH_MAX_LEN];
    const char *flags[2] = {NULL, NULL};
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    cli_unity_folder("builds_snapshots", root);
    cli_unity_file(root, "pom.xml", "<project/>");
    TEST_ASSERT_TRUE(EMBED_CALL(cli_builds_path_root.build_snapshots_words, CliBuildsPathRootCfg, .path = NULL,
                                .root = root, .folder_out = folder, .program_out = program, .flags_out = flags,
                                .err_msg = &err_msg));
    TEST_ASSERT_EQUAL_STRING("-U", flags[0]);
    TEST_ASSERT_EQUAL_STRING("dependency:resolve", flags[1]);
    CLI_TEST_ASSERT_CONTAINS("mvn", program);
    CLI_TEST_ASSERT_CONTAINS("builds_snapshots", folder);
    cli_unity_folder("builds_gradle_snapshots", root);
    cli_unity_file(root, "build.gradle", "plugins {}\n");
    TEST_ASSERT_TRUE(EMBED_CALL(cli_builds_path_root.build_snapshots_words, CliBuildsPathRootCfg, .path = NULL,
                                .root = root, .folder_out = folder, .program_out = program, .flags_out = flags,
                                .err_msg = &err_msg));
    TEST_ASSERT_EQUAL_STRING("--refresh-dependencies", flags[0]);
    TEST_ASSERT_EQUAL_STRING("dependencies", flags[1]);
    CLI_TEST_ASSERT_CONTAINS("gradle", program);
    CLI_TEST_ASSERT_CONTAINS("builds_gradle_snapshots", folder);
    // a wrapper beside the POM runs by the whole path of its file, as no shell finds `./mvnw` for the start
    cli_unity_folder("builds_wrapped_snapshots", root);
    cli_unity_file(root, "pom.xml", "<project/>");
    cli_unity_file(root, "mvnw", "#!/bin/sh\n");
    cli_unity_file(root, "mvnw.cmd", "@echo off\r\n");
    TEST_ASSERT_TRUE(EMBED_CALL(cli_builds_path_root.build_snapshots_words, CliBuildsPathRootCfg, .path = NULL,
                                .root = root, .folder_out = folder, .program_out = program, .flags_out = flags,
                                .err_msg = &err_msg));
    CLI_TEST_ASSERT_CONTAINS("builds_wrapped_snapshots", program);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = program));
    cli_unity_folder("builds_no_snapshots", root);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_builds_path_root.build_snapshots_words, CliBuildsPathRootCfg, .path = NULL,
                                 .root = root, .folder_out = folder, .program_out = program, .flags_out = flags,
                                 .err_msg = &err_msg));
    TEST_ASSERT_NOT_EQUAL(0ULL, err_msg.at);
}

// ---- the cases of the first suite test_gradle ----

static const char s_script[] =
    "plugins {\n    id(\"java\")\n}\n\ndependencies {\n    implementation(libs.groovy.core)\n"
    "    implementation(libs.groovy.cor)\n    compile(\"a:b:1\")\n    implmentation(\"a:b:1\")\n"
    "    testImplementation(\"org.junit:junit:4.13\")\n    api(\"onlyone\")\n    "
    "runtimeOnly(\"g:a:2.0-SNAPSHOT\")\n"
    "    implementation(libs.versions.groovy.get())\n    integrationTestImplementation(\"x:y:1\")\n"
    "    constraints {\n        implementation(\"c:d:1\")\n    }\n}\n// } a brace in a comment\nval s = \"{\"\n";

static char s_root[CLI_PATH_MAX_LEN];

static char s_path[CLI_PATH_MAX_LEN];

static char s_out[1u << 18u];

static const CliJson *s_json;

// the findings of the script at `path` of the tree at `root`, `text` its text: the array's node in the shared tree
static unsigned int findings_of(const char *root, const char *path, const char *text)
{
    VerbaLinea out = {s_out, sizeof(s_out), 0ULL};
    EMBED_CALL(cli_builds_path.build_check, CliBuildsPathCfg, .root = root, .path = path, .text = text,
               .size = CLI_UNITY_LENGTH(text), .out = &out);
    unsigned int found = CLI_JSON_NONE;
    s_json = cli_unity_parsed(s_out, out.at, &found);
    return found;
}

// the findings of the sample script in a tree with a catalog: the array's node
static unsigned int script_findings(void)
{
    char gradle[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_root, .relative = "gradle", .joined = gradle);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = gradle));
    cli_unity_file(s_root, "settings.gradle.kts", "rootProject.name = \"x\"\n");
    cli_unity_file(
        s_root, "gradle/libs.versions.toml",
        "[versions]\ngroovy = \"3\"\n[libraries]\ngroovy-core = { module = \"g:groovy\", version.ref = \"groovy\" }\n");
    cli_unity_file(s_root, "build.gradle.kts", s_script);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_root, .relative = "build.gradle.kts", .joined = s_path);
    return findings_of(s_root, s_path, s_script);
}

// a tree with a catalog of aliases, versions and plugins, s_path its build script
static void catalog_written(void)
{
    char gradle[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_root, .relative = "gradle", .joined = gradle);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = gradle));
    cli_unity_file(s_root, "gradle/libs.versions.toml",
                   "[versions]\ngroovy = \"3\"\n[libraries]\ngroovy-core = \"g:groovy:3\"\ngroovy-json = \"g:json:3\"\n"
                   "[plugins]\nshadow = \"com.github.johnrengelman.shadow:8\"\n");
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_root, .relative = "build.gradle", .joined = s_path);
}

static void gradle_set_up(void)
{
    cli_unity_begun();
    cli_unity_folder("gradle_check", s_root);
}

static void gradle_tear_down(void)
{
}

void test_an_alias_the_catalog_does_not_define_is_found(void)
{
    TEST_ASSERT_NOT_EQUAL(CLI_JSON_NONE, cli_unity_finding(script_findings(), "gradle-catalog", "libs.groovy.cor"));
}

void test_a_configuration_gradle_removed_is_found(void)
{
    TEST_ASSERT_NOT_EQUAL(CLI_JSON_NONE, cli_unity_finding(script_findings(), "gradle-configuration", "`compile`"));
}

void test_a_configuration_no_plugin_makes_is_found(void)
{
    TEST_ASSERT_NOT_EQUAL(CLI_JSON_NONE,
                          cli_unity_finding(script_findings(), "gradle-configuration", "`implmentation`"));
}

void test_a_dependency_of_one_part_is_found(void)
{
    TEST_ASSERT_NOT_EQUAL(CLI_JSON_NONE, cli_unity_finding(script_findings(), "gradle-notation", "onlyone"));
}

void test_a_snapshot_is_found(void)
{
    TEST_ASSERT_NOT_EQUAL(CLI_JSON_NONE, cli_unity_finding(script_findings(), "snapshot", NULL));
}

void test_nothing_else_is_found(void)
{
    const unsigned int found = script_findings();
    TEST_ASSERT_EQUAL_UINT(5u, s_json->node[found].count);
}

void test_the_nearest_configuration_is_offered(void)
{
    const unsigned int typo = cli_unity_finding(script_findings(), "gradle-configuration", "`implmentation`");
    const unsigned int fix =
        EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg, .json_read = s_json,
                   .array = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = s_json,
                                       .object = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                            .json_read = s_json, .object = typo, .name = "data"),
                                       .name = "orior"),
                   .index = 0u);
    TEST_ASSERT_EQUAL_STRING("Change to implementation", cli_unity_member_text(fix, "title"));
}

void test_the_nearest_alias_replaces_the_wrong_one(void)
{
    const unsigned int cor = cli_unity_finding(script_findings(), "gradle-catalog", "libs.groovy.cor");
    const unsigned int fix =
        EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg, .json_read = s_json,
                   .array = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = s_json,
                                       .object = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                            .json_read = s_json, .object = cor, .name = "data"),
                                       .name = "orior"),
                   .index = 0u);
    TEST_ASSERT_EQUAL_STRING(
        "groovy.core",
        cli_unity_member_text(EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                         .json_read = s_json,
                                         .array = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                             .json_read = s_json, .object = fix, .name = "edits"),
                                         .index = 0u),
                              "text"));
}

void test_a_block_left_open_is_the_only_finding(void)
{
    const unsigned int found = findings_of("/none", "/none/build.gradle", "dependencies {\n  implementation 'a:b:1'\n");
    TEST_ASSERT_EQUAL_UINT(1u, s_json->node[found].count);
    TEST_ASSERT_NOT_EQUAL(CLI_JSON_NONE, cli_unity_finding(found, NULL, "`dependencies`"));
}

void test_a_catalogs_aliases_complete_after_a_dot(void)
{
    catalog_written();
    const CliCompletions *const items =
        cli_unity_build_completed(s_root, s_path, "dependencies {\n    implementation libs.groovy.");
    TEST_ASSERT_EQUAL_UINT(2u, items->count);
    TEST_ASSERT_TRUE(cli_unity_completes(items, "core"));
    TEST_ASSERT_TRUE(cli_unity_completes(items, "json"));
}

void test_a_catalogs_versions_complete(void)
{
    catalog_written();
    TEST_ASSERT_TRUE(cli_unity_completes(
        cli_unity_build_completed(s_root, s_path, "dependencies {\n    implementation libs."), "versions.groovy"));
}

void test_a_catalogs_plugins_complete(void)
{
    catalog_written();
    TEST_ASSERT_TRUE(cli_unity_completes(
        cli_unity_build_completed(s_root, s_path, "plugins {\n    alias(libs.plugins.sh"), "shadow"));
}

void test_a_blocks_configurations_complete(void)
{
    catalog_written();
    TEST_ASSERT_TRUE(
        cli_unity_completes(cli_unity_build_completed(s_root, s_path, "dependencies {\n    impl"), "implementation"));
}

void test_a_blocks_own_calls_complete(void)
{
    catalog_written();
    TEST_ASSERT_TRUE(
        cli_unity_completes(cli_unity_build_completed(s_root, s_path, "repositories {\n    mav"), "mavenCentral"));
}

void test_the_scripts_blocks_complete(void)
{
    catalog_written();
    TEST_ASSERT_TRUE(cli_unity_completes(cli_unity_build_completed(s_root, s_path, "dep"), "dependencies"));
}

void test_nothing_completes_in_a_string(void)
{
    catalog_written();
    TEST_ASSERT_EQUAL_UINT(0u, cli_unity_build_completed(s_root, s_path, "x = \"dep")->count);
}

void test_every_scripts_memory_is_released(void)
{
    (void)script_findings();
    TEST_ASSERT_EQUAL_UINT64(0ULL, mmgr_owner_in_use(g_cli_gradle_owner));
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_owner_high_water(g_cli_gradle_owner));
}

void test_every_catalogs_memory_is_released(void)
{
    (void)script_findings();
    TEST_ASSERT_EQUAL_UINT64(0ULL, mmgr_owner_in_use(g_cli_versions_owner));
}

void test_the_findings_memory_is_released_once_written(void)
{
    (void)script_findings();
    TEST_ASSERT_EQUAL_UINT64(0ULL, mmgr_owner_in_use(g_cli_build_owner));
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_owner_high_water(g_cli_build_owner));
}

// ---- the cases of the first suite test_maven ----

#define POM_PATH "/t/pom.xml"

static const char s_pom[] =
    "<?xml version=\"1.0\"?>\n<project>\n  <modelVersion>4.0.0</modelVersion>\n  <groupId>g</groupId>\n"
    "  <artifactId>a</artifactId>\n  <version>1.0</version>\n  <properties>\n    <junit.version>4.13</junit.version>\n"
    "  </properties>\n  <dependencyManagement>\n    <dependencies>\n"
    "      <dependency><groupId>m</groupId><artifactId>managed</artifactId><version>2</version></dependency>\n"
    "    </dependencies>\n  </dependencyManagement>\n  <dependencies>\n    <dependency>\n"
    "      <groupId>junit</groupId>\n      <artifactId>junit</artifactId>\n      <version>${junit.verison}</version>\n"
    "      <scope>tset</scope>\n    </dependency>\n"
    "    <dependency><groupId>m</groupId><artifactId>managed</artifactId></dependency>\n"
    "    <dependency><groupId>x</groupId><artifactId>loose</artifactId></dependency>\n"
    "    <dependency><groupId>s</groupId><artifactId>snap</artifactId><version>1.1-SNAPSHOT</version></dependency>\n"
    "    <dependency><groupId>s</groupId><artifactId>snap</artifactId><version>1.1-SNAPSHOT</version></dependency>\n"
    "    <dependency><artifactId>nogroup</artifactId></dependency>\n  </dependencies>\n  <build>\n    <plugins>\n"
    "      <plugin>\n        <artifactId>maven-compiler-plugin</artifactId>\n        <version>3.11.0</version>\n"
    "        <configuration><release>17</release><anything>x</anything></configuration>\n"
    "        <executions><execution><phase>compil</phase></execution></executions>\n      </plugin>\n"
    "    </plugins>\n    <finalname>x</finalname>\n  </build>\n  <!-- ${not.checked} -->\n</project>\n";

static char maven_s_out[1u << 18u];

static const CliJson *maven_s_json;

// the findings of `text`, the POM at `path` of the tree at `root`, read into the shared tree: the array's node
static unsigned int maven_findings_of(const char *root, const char *path, const char *text)
{
    VerbaLinea out = {maven_s_out, sizeof(maven_s_out), 0ULL};
    EMBED_CALL(cli_builds_path.build_check, CliBuildsPathCfg, .root = root, .path = path, .text = text,
               .size = CLI_UNITY_LENGTH(text), .out = &out);
    unsigned int found = CLI_JSON_NONE;
    maven_s_json = cli_unity_parsed(maven_s_out, out.at, &found);
    return found;
}

// the first fix of a finding
static unsigned int first_fix(unsigned int finding)
{
    return EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg, .json_read = maven_s_json,
                      .array =
                          EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = maven_s_json,
                                     .object = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                          .json_read = maven_s_json, .object = finding, .name = "data"),
                                     .name = "orior"),
                      .index = 0u);
}

static void maven_set_up(void)
{
    cli_unity_begun();
}

static void maven_tear_down(void)
{
}

void test_each_fault_of_the_pom_is_found(void)
{
    static const char *const s_faults[8][2] = {{"pom-property", "junit.verison"}, {"pom-scope", "tset"},
                                               {"pom-version", "x:loose"},        {"snapshot", "s:snap:1.1-SNAPSHOT"},
                                               {"pom-duplicate", "s:snap"},       {"pom-dependency", "groupId"},
                                               {"pom-phase", "compil"},           {"pom-element", "finalname"}};
    const unsigned int found = maven_findings_of("/tree", "/tree/pom.xml", s_pom);
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        TEST_ASSERT_NOT_EQUAL_MESSAGE(CLI_JSON_NONE, cli_unity_finding(found, s_faults[at][0], s_faults[at][1]),
                                      s_faults[at][0]);
    }
}

void test_a_dependency_listed_again_past_the_cells_first_size_is_found(void)
{
    static char s_long[1u << 14u];
    VerbaLinea pom = {s_long, sizeof(s_long), 0ULL};
    mmgr_line_put(&pom, "<project>\n  <modelVersion>4.0.0</modelVersion>\n  <groupId>g</groupId>\n  "
                        "<artifactId>a</artifactId>\n  <version>1</version>\n  <dependencies>\n");
    // twenty dependencies, each with its own artifact, then the first again
    for (unsigned int at = 0u; at < 20u; at += 1u)
    {
        mmgr_line_put(&pom, "    <dependency><groupId>g</groupId><artifactId>many");
        mmgr_line_decimal(&pom, at, 1u);
        mmgr_line_put(&pom, "</artifactId><version>1</version></dependency>\n");
    }
    mmgr_line_put(
        &pom, "    <dependency><groupId>g</groupId><artifactId>many0</artifactId><version>1</version></dependency>\n  "
              "</dependencies>\n</project>\n");
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_line_finish(&pom));
    const unsigned int found = maven_findings_of("/tree", "/tree/pom.xml", s_long);
    TEST_ASSERT_NOT_EQUAL(CLI_JSON_NONE, cli_unity_finding(found, "pom-duplicate", "g:many0"));
    TEST_ASSERT_EQUAL_UINT(1u, maven_s_json->node[found].count);
}

void test_maven_nothing_else_is_found(void)
{
    const unsigned int found = maven_findings_of("/tree", "/tree/pom.xml", s_pom);
    TEST_ASSERT_EQUAL_UINT(9u, maven_s_json->node[found].count);
}

void test_a_misnamed_elements_fix_renames_the_opening_and_closing_tag(void)
{
    const unsigned int found = maven_findings_of("/tree", "/tree/pom.xml", s_pom);
    const unsigned int fix = first_fix(cli_unity_finding(found, "pom-element", NULL));
    TEST_ASSERT_EQUAL_UINT(2u, maven_s_json
                                   ->node[EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                     .json_read = maven_s_json, .object = fix, .name = "edits")]
                                   .count);
}

void test_a_propertys_fix_offers_its_nearest_name(void)
{
    const unsigned int found = maven_findings_of("/tree", "/tree/pom.xml", s_pom);
    const unsigned int fix = first_fix(cli_unity_finding(found, "pom-property", NULL));
    TEST_ASSERT_EQUAL_STRING(
        "junit.version",
        cli_unity_member_text(EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                         .json_read = maven_s_json,
                                         .array = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                             .json_read = maven_s_json, .object = fix, .name = "edits"),
                                         .index = 0u),
                              "text"));
}

void test_a_snapshot_offers_the_command_that_fetches_its_newest_build(void)
{
    const unsigned int found = maven_findings_of("/tree", "/tree/pom.xml", s_pom);
    const unsigned int fix = first_fix(cli_unity_finding(found, "snapshot", NULL));
    TEST_ASSERT_EQUAL_STRING("mvn -U dependency:get -Dartifact=s:snap:1.1-SNAPSHOT",
                             cli_unity_member_text(EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                              .json_read = maven_s_json, .object = fix, .name = "run"),
                                                   "line"));
}

void test_broken_xml_is_found(void)
{
    const unsigned int broken = maven_findings_of("/t", POM_PATH, "<project>\n  <dependencies>\n  </project>\n");
    TEST_ASSERT_NOT_EQUAL(CLI_JSON_NONE, cli_unity_finding(broken, NULL, "`<dependencies>` is not closed"));
}

void test_every_xml_files_memory_is_released(void)
{
    (void)maven_findings_of("/tree", "/tree/pom.xml", s_pom);
    TEST_ASSERT_EQUAL_UINT64(0ULL, mmgr_owner_in_use(g_cli_xml_owner));
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_owner_high_water(g_cli_xml_owner));
}

void test_every_models_memory_is_released(void)
{
    (void)maven_findings_of("/tree", "/tree/pom.xml", s_pom);
    TEST_ASSERT_EQUAL_UINT64(0ULL, mmgr_owner_in_use(g_cli_maven_model_owner));
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_owner_high_water(g_cli_maven_model_owner));
}

// ---- the cases of the first suite test_scons ----

static const char s_top[] = "env = Environment(CPPPATH=['include'])\nExport('env')\nSConscript('src/SConscript')\n"
                            "SConscript(['lib/SConscript'], exports='libs')\nSConscript(dirs=['gone'])\n"
                            "# SConscript('commented')\n";

static const char s_sub[] = "Import('env libs tools')\nenv.Program('hello', ['hello.c'])\n";

static char s_dir[CLI_PATH_MAX_LEN];

static char scons_s_out[1u << 18u];

static const CliJson *scons_s_json;

// the findings of the file `name` of the folder, `text` its text, read into the shared tree: its node
static unsigned int scons_findings_of(const char *name, const char *text)
{
    char path[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_dir, .relative = name, .joined = path);
    VerbaLinea out = {scons_s_out, sizeof(scons_s_out), 0ULL};
    EMBED_CALL(cli_builds_path.build_check, CliBuildsPathCfg, .root = s_dir, .path = path, .text = text,
               .size = CLI_UNITY_LENGTH(text), .out = &out);
    unsigned int found = CLI_JSON_NONE;
    scons_s_json = cli_unity_parsed(scons_s_out, out.at, &found);
    return found;
}

// the message of a finding
static const char *message_of(unsigned int finding)
{
    return cli_unity_member_text(EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                            .json_read = scons_s_json, .object = finding, .name = "message"),
                                 "value");
}

// a whole number of the range's `end` or `start`
static unsigned long long range_number(unsigned int finding, const char *end, const char *name)
{
    const unsigned int number = EMBED_CALL(
        cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = scons_s_json,
        .object = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = scons_s_json,
                             .object = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                  .json_read = scons_s_json, .object = finding, .name = "range"),
                             .name = end),
        .name = name);
    unsigned long long value = 0ULL;
    for (unsigned long long at = 0ULL; EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg,
                                                  .json_read = scons_s_json, .node = number, .type = CFG_JSON_NUMBER) &&
                                       (at < scons_s_json->node[number].length);
         at += 1ULL)
    {
        value = value * 10ULL + (unsigned long long)(scons_s_json->text[scons_s_json->node[number].text + at] - '0');
    }
    return value;
}

// A name SCons defines for a script, and whether it was found
typedef struct
{
    const char *required;
    int found;
} SconsName;

static void name_defined(const CliEachNameSizeCfg *args)
{
    SconsName *const defined = args->context;
    defined->found |=
        (CLI_UNITY_LENGTH(defined->required) == args->size) &&
        (memor.cmp(&(MemoriaCfg){.src = args->name, .other = defined->required, .bytes = args->size}) == 0);
}

static void scons_set_up(void)
{
    char src[CLI_PATH_MAX_LEN];
    cli_unity_begun();
    cli_unity_folder("scons", s_dir);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_dir, .relative = "src", .joined = src);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = src));
    cli_unity_file(s_dir, "SConstruct", s_top);
    cli_unity_file(s_dir, "src/SConscript", s_sub);
}

static void scons_tear_down(void)
{
}

void test_each_named_script_that_is_missing_is_a_finding(void)
{
    const unsigned int found = scons_findings_of("SConstruct", s_top);
    TEST_ASSERT_EQUAL_UINT(2u, scons_s_json->node[found].count);
    CLI_TEST_ASSERT_CONTAINS("`lib/SConscript`",
                             message_of(EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                                   .json_read = scons_s_json, .array = found, .index = 0u)));
    CLI_TEST_ASSERT_CONTAINS("`gone/SConscript`",
                             message_of(EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                                   .json_read = scons_s_json, .array = found, .index = 1u)));
}

void test_an_imported_name_nothing_exports_is_a_finding(void)
{
    const unsigned int found = scons_findings_of("src/SConscript", s_sub);
    TEST_ASSERT_EQUAL_UINT(1u, scons_s_json->node[found].count);
    TEST_ASSERT_EQUAL_STRING("`tools` is imported here, and no SConstruct or SConscript of the project exports it",
                             message_of(EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                                   .json_read = scons_s_json, .array = found, .index = 0u)));
}

void test_the_finding_is_positioned_on_the_name(void)
{
    const unsigned int found = scons_findings_of("src/SConscript", s_sub);
    const unsigned int finding = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                            .json_read = scons_s_json, .array = found, .index = 0u);
    TEST_ASSERT_EQUAL_UINT64(0ULL, range_number(finding, "start", "line"));
    TEST_ASSERT_EQUAL_UINT64(17ULL, range_number(finding, "start", "character"));
    TEST_ASSERT_EQUAL_UINT64(22ULL, range_number(finding, "end", "character"));
}

void test_an_imported_name_is_defined_for_the_script(void)
{
    char path[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_dir, .relative = "src/SConscript", .joined = path);
    SconsName name = {"libs", 0};
    EMBED_CALL(cli_builds_path_text.build_input_names, CliBuildsPathTextCfg, .path = path, .text = s_sub,
               .size = sizeof(s_sub) - 1u, .each = name_defined, .context = &name);
    TEST_ASSERT_TRUE(name.found);
}

void test_sconss_own_name_is_defined_for_the_script(void)
{
    char path[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_dir, .relative = "src/SConscript", .joined = path);
    SconsName name = {"Program", 0};
    EMBED_CALL(cli_builds_path_text.build_input_names, CliBuildsPathTextCfg, .path = path, .text = s_sub,
               .size = sizeof(s_sub) - 1u, .each = name_defined, .context = &name);
    TEST_ASSERT_TRUE(name.found);
}

// ---- the cases of the first suite test_version_catalog ----

#define CATALOG_PATH "/tree/gradle/libs.versions.toml"

static const char s_catalog[] =
    "[versions]\ngroovy = \"3.0.5\"\ncheckstyle = \"8.37\"\nmine = \"1.2-SNAPSHOT\"\n\n[libraries]\n"
    "groovy-core = { module = \"org.codehaus.groovy:groovy\", version.ref = \"groovy\" }\n"
    "groovy-json = { module = \"org.codehaus.groovy:groovy-json\", version.ref = \"grovy\" }\n"
    "commons-lang3 = { group = \"org.apache.commons\", name = \"commons-lang3\", version = { strictly = \"[3.8, "
    "4.0[\", "
    "prefer = \"3.9\" } }\nbad = \"only:two\"\n\n[bundles]\ngroovy = [\"groovy-core\", \"groovy-jsn\"]\n\n[plugins]\n"
    "versions = { id = \"com.github.ben-manes.versions\", version = \"0.45.0\" }\n\n[librarys]\n";

static char version_catalog_s_out[1u << 18u];

static const CliJson *version_catalog_s_json;

// the findings of the catalog: the array's node in the shared tree
static unsigned int catalog_findings(void)
{
    VerbaLinea out = {version_catalog_s_out, sizeof(version_catalog_s_out), 0ULL};
    EMBED_CALL(cli_builds_path.build_check, CliBuildsPathCfg, .root = "/tree", .path = CATALOG_PATH, .text = s_catalog,
               .size = sizeof(s_catalog) - 1u, .out = &out);
    unsigned int found = CLI_JSON_NONE;
    version_catalog_s_json = cli_unity_parsed(version_catalog_s_out, out.at, &found);
    return found;
}

static void version_catalog_set_up(void)
{
    cli_unity_begun();
}

static void version_catalog_tear_down(void)
{
}

void test_a_version_reference_no_version_names_is_found(void)
{
    TEST_ASSERT_NOT_EQUAL(CLI_JSON_NONE, cli_unity_finding(catalog_findings(), "catalog-reference", "`grovy`"));
}

void test_a_bundles_library_no_library_names_is_found(void)
{
    TEST_ASSERT_NOT_EQUAL(CLI_JSON_NONE, cli_unity_finding(catalog_findings(), "catalog-reference", "`groovy-jsn`"));
}

void test_a_library_of_two_parts_is_found(void)
{
    TEST_ASSERT_NOT_EQUAL(CLI_JSON_NONE, cli_unity_finding(catalog_findings(), "catalog-library", "only:two"));
}

void test_a_snapshot_is_a_note(void)
{
    const unsigned int snapshot = cli_unity_finding(catalog_findings(), "snapshot", NULL);
    TEST_ASSERT_NOT_EQUAL(CLI_JSON_NONE, snapshot);
    const unsigned int severity =
        EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = version_catalog_s_json,
                   .object = snapshot, .name = "severity");
    TEST_ASSERT_TRUE(EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg,
                                .json_read = version_catalog_s_json, .node = severity, .type = CFG_JSON_NUMBER));
    TEST_ASSERT_EQUAL_CHAR('3', version_catalog_s_json->text[version_catalog_s_json->node[severity].text]);
}

void test_a_section_no_catalog_has_is_found(void)
{
    TEST_ASSERT_NOT_EQUAL(CLI_JSON_NONE, cli_unity_finding(catalog_findings(), "catalog-section", NULL));
}

void test_the_nearest_version_is_offered(void)
{
    const unsigned int grovy = cli_unity_finding(catalog_findings(), "catalog-reference", "`grovy`");
    const unsigned int fixes =
        EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = version_catalog_s_json,
                   .object = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                        .json_read = version_catalog_s_json, .object = grovy, .name = "data"),
                   .name = "orior");
    TEST_ASSERT_EQUAL_STRING(
        "Change to groovy",
        cli_unity_member_text(EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                         .json_read = version_catalog_s_json, .array = fixes, .index = 0u),
                              "title"));
}

void test_a_snapshot_offers_the_command_that_refreshes_it(void)
{
    const unsigned int snapshot = cli_unity_finding(catalog_findings(), "snapshot", NULL);
    const unsigned int refresh =
        EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg, .json_read = version_catalog_s_json,
                   .array = EMBED_CALL(
                       cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = version_catalog_s_json,
                       .object = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                            .json_read = version_catalog_s_json, .object = snapshot, .name = "data"),
                       .name = "orior"),
                   .index = 0u);
    TEST_ASSERT_EQUAL_STRING(
        "gradle --refresh-dependencies dependencies",
        cli_unity_member_text(EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                         .json_read = version_catalog_s_json, .object = refresh, .name = "run"),
                              "line"));
}

void test_version_catalog_nothing_else_is_found(void)
{
    const unsigned int found = catalog_findings();
    TEST_ASSERT_EQUAL_UINT(5u, version_catalog_s_json->node[found].count);
}

void test_version_catalog_every_catalogs_memory_is_released(void)
{
    (void)catalog_findings();
    TEST_ASSERT_EQUAL_UINT64(0ULL, mmgr_owner_in_use(g_cli_versions_owner));
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_owner_high_water(g_cli_versions_owner));
}

// ---- each first suite's fixture, by the cases that came from it ----

static const char *const s_fixture_builds[] = {
    "test_a_cargo_manifest_is_none_of_them",
    "test_a_pom_is_maven",
    "test_a_sconscript_is_scons",
    "test_a_version_catalog_is_a_catalog",
    "test_gradle_scripts_and_settings_are_gradle",
    "test_the_snapshots_update_is_mavens_at_a_pom_gradles_at_a_gradle_build_and_none_where_no_build_is",
    "test_the_update_of_the_snapshots_runs_the_wrapper_on_a_job_in_the_builds_folder_to_its_end",
    "test_an_update_of_the_snapshots_with_no_tree_open_is_refused",
    NULL};
static const char *const s_fixture_gradle[] = {"test_an_alias_the_catalog_does_not_define_is_found",
                                               "test_a_configuration_gradle_removed_is_found",
                                               "test_a_configuration_no_plugin_makes_is_found",
                                               "test_a_dependency_of_one_part_is_found",
                                               "test_a_snapshot_is_found",
                                               "test_nothing_else_is_found",
                                               "test_the_nearest_configuration_is_offered",
                                               "test_the_nearest_alias_replaces_the_wrong_one",
                                               "test_a_block_left_open_is_the_only_finding",
                                               "test_a_catalogs_aliases_complete_after_a_dot",
                                               "test_a_catalogs_versions_complete",
                                               "test_a_catalogs_plugins_complete",
                                               "test_a_blocks_configurations_complete",
                                               "test_a_blocks_own_calls_complete",
                                               "test_the_scripts_blocks_complete",
                                               "test_nothing_completes_in_a_string",
                                               "test_every_scripts_memory_is_released",
                                               "test_every_catalogs_memory_is_released",
                                               "test_the_findings_memory_is_released_once_written",
                                               NULL};
static const char *const s_fixture_maven[] = {"test_each_fault_of_the_pom_is_found",
                                              "test_a_dependency_listed_again_past_the_cells_first_size_is_found",
                                              "test_maven_nothing_else_is_found",
                                              "test_a_misnamed_elements_fix_renames_the_opening_and_closing_tag",
                                              "test_a_propertys_fix_offers_its_nearest_name",
                                              "test_a_snapshot_offers_the_command_that_fetches_its_newest_build",
                                              "test_broken_xml_is_found",
                                              "test_every_xml_files_memory_is_released",
                                              "test_every_models_memory_is_released",
                                              NULL};
static const char *const s_fixture_scons[] = {
    "test_each_named_script_that_is_missing_is_a_finding", "test_an_imported_name_nothing_exports_is_a_finding",
    "test_the_finding_is_positioned_on_the_name",          "test_an_imported_name_is_defined_for_the_script",
    "test_sconss_own_name_is_defined_for_the_script",      NULL};
static const char *const s_fixture_version_catalog[] = {"test_a_version_reference_no_version_names_is_found",
                                                        "test_a_bundles_library_no_library_names_is_found",
                                                        "test_a_library_of_two_parts_is_found",
                                                        "test_a_snapshot_is_a_note",
                                                        "test_a_section_no_catalog_has_is_found",
                                                        "test_the_nearest_version_is_offered",
                                                        "test_a_snapshot_offers_the_command_that_refreshes_it",
                                                        "test_version_catalog_nothing_else_is_found",
                                                        "test_version_catalog_every_catalogs_memory_is_released",
                                                        NULL};

// whether the case that runs is among `cases`
static int fixture_holds(const char *const *cases)
{
    for (unsigned int at = 0u; cases[at] != NULL; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = Unity.CurrentTestName, .other = cases[at], .cap = CLI_POOL_BYTES}))
        {
            return 1;
        }
    }
    return 0;
}

void setUp(void)
{
    if (fixture_holds(s_fixture_builds))
    {
        builds_set_up();
    }
    if (fixture_holds(s_fixture_gradle))
    {
        gradle_set_up();
    }
    if (fixture_holds(s_fixture_maven))
    {
        maven_set_up();
    }
    if (fixture_holds(s_fixture_scons))
    {
        scons_set_up();
    }
    if (fixture_holds(s_fixture_version_catalog))
    {
        version_catalog_set_up();
    }
}

void tearDown(void)
{
    if (fixture_holds(s_fixture_builds))
    {
        builds_tear_down();
    }
    if (fixture_holds(s_fixture_gradle))
    {
        gradle_tear_down();
    }
    if (fixture_holds(s_fixture_maven))
    {
        maven_tear_down();
    }
    if (fixture_holds(s_fixture_scons))
    {
        scons_tear_down();
    }
    if (fixture_holds(s_fixture_version_catalog))
    {
        version_catalog_tear_down();
    }
}
