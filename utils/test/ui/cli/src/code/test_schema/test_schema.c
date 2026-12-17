// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_schema.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/code/schema.c
//
// Its cases come from the first suite test_schema.
//
// test_schema.c: JSON schemas. The reader gives the positions and faults of JSON. The check compares a file with the
// schema that it names, and a schema with its own schema. A schema that the store does not hold offers its fetch. Keys
// and values complete from the schema
#include "ui/cli/src/code/schema_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static const char s_own_text[] = "{\n  \"$schema\": \"http://json-schema.org/draft-07/schema#\",\n  \"type\": "
                                 "\"strin\",\n  \"minLength\": -1,\n  \"required\": [\"a\", \"a\"]\n}\n";

static char s_out[1u << 18u];

static char s_dir[CLI_PATH_MAX_LEN];

// the work that the internal calls of each test read and write in
static CliSchemaWork *s_work;

static const CliJson *s_json;

// the findings of `text`, the file `name` of the tree at `root`, read into the shared tree: the array's node
static unsigned int findings_of(const char *root, const char *name, const char *text)
{
    char path[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = root, .relative = name, .joined = path);
    VerbaLinea out = {s_out, sizeof(s_out), 0ULL};
    EMBED_CALL(cli_schema.check, CliSchemaCfg, .root = root, .path = path, .text = text, .size = CLI_UNITY_LENGTH(text),
               .out = &out);
    unsigned int found = CLI_JSON_NONE;
    s_json = cli_unity_parsed(s_out, out.at, &found);
    return found;
}

// the first fix of a finding
static unsigned int first_fix(unsigned int finding)
{
    return EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg, .json_read = s_json,
                      .array = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = s_json,
                                          .object = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                               .json_read = s_json, .object = finding, .name = "data"),
                                          .name = "orior"),
                      .index = 0u);
}

void setUp(void)
{
    cli_unity_begun();
    cli_unity_folder("schema", s_dir);
    s_work = cli_schema_work_taken();
    TEST_ASSERT_NOT_NULL(s_work);
}

void tearDown(void)
{
    cli_schema_free(s_work);
    s_work = NULL;
}

void test_a_type_no_schema_knows_is_found(void)
{
    TEST_ASSERT_NOT_EQUAL(CLI_JSON_NONE, cli_unity_finding(findings_of("/t", "s.json", s_own_text), NULL, "\"strin\""));
}

void test_a_bound_below_its_min_is_found(void)
{
    TEST_ASSERT_NOT_EQUAL(CLI_JSON_NONE, cli_unity_finding(findings_of("/t", "s.json", s_own_text), NULL,
                                                           "-1 is less than the minimum of"));
}

void test_a_name_required_twice_is_found(void)
{
    TEST_ASSERT_NOT_EQUAL(CLI_JSON_NONE,
                          cli_unity_finding(findings_of("/t", "s.json", s_own_text), "schema-unique", NULL));
}

void test_a_2020_12_schema_is_checked_against_its_draft(void)
{
    TEST_ASSERT_NOT_EQUAL(
        CLI_JSON_NONE,
        cli_unity_finding(
            findings_of("/t", "s.json",
                        "{\"$schema\": \"https://json-schema.org/draft/2020-12/schema\", \"prefixItems\": 3}"),
            "schema-type", NULL));
}

void test_a_schema_not_stored_offers_its_fetch(void)
{
    static const char s_end[] = "' 'https://example.com/none.json'";
    const unsigned int found = findings_of("/t", "a.json", "{\"$schema\": \"https://example.com/none.json\"}");
    TEST_ASSERT_EQUAL_UINT(1u, s_json->node[found].count);
    const unsigned int missing = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                            .json_read = s_json, .array = found, .index = 0u);
    TEST_ASSERT_EQUAL_STRING("schema-missing", cli_unity_member_text(missing, "code"));
    const char *const line =
        cli_unity_member_text(EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = s_json,
                                         .object = first_fix(missing), .name = "run"),
                              "line");
    const unsigned long long length = CLI_UNITY_LENGTH(line);
    TEST_ASSERT_TRUE(cellul.starts(
        &(CatenaFinitaCfg){.src = line, .other = "curl -fsSL --create-dirs -o '", .cap = CLI_POOL_BYTES}));
    TEST_ASSERT_GREATER_OR_EQUAL_UINT64(sizeof(s_end) - 1u, length);
    TEST_ASSERT_EQUAL_STRING(s_end, line + length - (sizeof(s_end) - 1u));
}
