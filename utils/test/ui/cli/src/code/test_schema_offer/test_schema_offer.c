// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_schema_offer.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/code/schema_offer.c
//
// Its cases come from the first suite test_schema.
//
// test_schema.c: JSON schemas. The reader gives the positions and faults of JSON. The check compares a file with the
// schema that it names, and a schema with its own schema. A schema that the store does not hold offers its fetch. Keys
// and values complete from the schema
#include "ui/cli/src/code/schema_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static const char s_schema[] =
    "{\n  \"$schema\": \"http://json-schema.org/draft-07/schema#\",\n  \"type\": \"object\",\n"
    "  \"required\": [\"name\", \"version\"],\n  \"additionalProperties\": false,\n"
    "  \"definitions\": {\"level\": {\"type\": \"string\", \"enum\": [\"low\", \"medium\", \"high\"], \"description\": "
    "\"How loud\"}},\n  \"properties\": {\n    \"$schema\": {\"type\": \"string\"},\n"
    "    \"name\": {\"type\": \"string\", \"minLength\": 2, \"description\": \"The name\"},\n"
    "    \"version\": {\"type\": \"string\", \"pattern\": \"^\\\\d+\\\\.\\\\d+\\\\.\\\\d+$\"},\n"
    "    \"count\": {\"type\": \"integer\", \"minimum\": 1, \"max\": 10},\n"
    "    \"level\": {\"$ref\": \"#/definitions/level\"},\n"
    "    \"tags\": {\"type\": \"array\", \"items\": {\"type\": \"string\"}, \"uniqueItems\": true},\n"
    "    \"old\": {\"type\": \"boolean\", \"deprecated\": true},\n"
    "    \"server\": {\"type\": \"object\", \"properties\": {\"port\": {\"type\": \"integer\"}, \"host\": {\"type\": "
    "\"string\"}}, \"required\": [\"port\"]},\n"
    "    \"pairs\": {\"type\": \"array\", \"prefixItems\": [{\"enum\": [\"one\", \"two\"]}], \"items\": {\"enum\": "
    "[\"rest\"]}},\n"
    "    \"named\": {\"type\": \"object\", \"patternProperties\": {\"^x_\": {\"enum\": [\"px\"]}}}\n  }\n}";

static const char s_file_text[] =
    "{\n  \"$schema\": \"./schema.json\",\n  \"name\": \"x\",\n  \"version\": \"1.0\",\n  \"count\": 12,\n"
    "  \"level\": \"loud\",\n  \"tags\": [\"a\", \"a\"],\n  \"old\": true,\n  \"server\": {\"host\": 1},\n"
    "  \"nmae\": 1\n}\n";

static char s_out[1u << 18u];

static Completions s_items;

static char s_dir[PATH_MAX_LEN];

// the work that the internal calls of each test read and write in
static CliSchemaWork *s_work;

static const Json *s_json;

// the findings of `text`, the file `name` of the tree at `root`, read into the shared tree: the array's node
static unsigned int findings_of(const char *root, const char *name, const char *text)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = name, .joined = path);
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    EMBED_CALL(cli_schema.check, CliSchemaCfg, .root = root, .path = path, .text = text, .size = CLI_UNITY_LENGTH(text),
               .out = &out);
    unsigned int found = JSON_NONE;
    s_json = cli_unity_parsed(s_out, out.at, &found);
    return found;
}

// the first fix of a finding
static unsigned int first_fix(unsigned int finding)
{
    return EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = s_json,
                      .array = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = s_json,
                                          .object = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                               .json_read = s_json, .object = finding, .name = "data"),
                                          .name = "orior"),
                      .index = 0u);
}

// the findings of the sample file against the schema it names: the array's node
static unsigned int file_findings(void)
{
    cli_unity_file(s_dir, "schema.json", s_schema);
    return findings_of(s_dir, "a.json", s_file_text);
}

// what completes the end of `text`, the file a.json of the tree, with the schema written
static const Completions *completed(const char *text)
{
    char path[PATH_MAX_LEN];
    cli_unity_file(s_dir, "schema.json", s_schema);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_dir, .relative = "a.json", .joined = path);
    unsigned int line = 0u;
    unsigned int col = 0u;
    for (const char *at = text; at[0] != '\0'; at += 1)
    {
        line += (at[0] == '\n') ? 1u : 0u;
        col = (at[0] == '\n') ? 0u : col + 1u;
    }
    EMBED_CALL(edits_items.completions_begin, EditsItemsCfg, .items = &s_items);
    EMBED_CALL(cli_schema_line.complete, CliSchemaLineCfg, .path = path, .text = text, .size = CLI_UNITY_LENGTH(text),
               .line = line, .col = col, .items = &s_items);
    return &s_items;
}

// whether an item shows `label` and, where `insert` is not EMBED_NULL, inserts it
static int offers(const Completions *items, const char *label, const char *insert)
{
    for (unsigned int at = 0u; at < items->count; at += 1u)
    {
        const Completion *const item = &items->item[at];
        const int labeled =
            (item->label_size == CLI_UNITY_LENGTH(label)) &&
            (memor.cmp(&(MemoriaCfg){.src = items->text + item->label_at, .other = label, .bytes = item->label_size}) ==
             0);
        if (labeled && ((insert == EMBED_NULL) || ((item->insert_size == CLI_UNITY_LENGTH(insert)) &&
                                                   (memor.cmp(&(MemoriaCfg){.src = items->text + item->insert_at,
                                                                            .other = insert,
                                                                            .bytes = item->insert_size}) == 0))))
        {
            return 1;
        }
    }
    return 0;
}

// the labels of the items, `|` between them, are `required`
static void assert_labels(const char *required, const Completions *items)
{
    char text[256];
    VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
    for (unsigned int at = 0u; at < items->count; at += 1u)
    {
        mmgr_line_put(&line, (at > 0u) ? "|" : "");
        mmgr_line_put_n(&line, items->text + items->item[at].label_at, items->item[at].label_size);
    }
    CLI_TEST_ASSERT_TEXT(required, text, line.at);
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
    s_work = EMBED_NULL;
}

void test_a_file_is_checked_against_the_schema_it_names(void)
{
    static const char *const s_faults[9][2] = {{"schema-length", "shorter than the 2"},
                                               {"schema-pattern", "pattern"},
                                               {"schema-range", "12 is greater than the maximum of 10"},
                                               {"schema-enum", "`\"loud\"`"},
                                               {"schema-unique", "above it"},
                                               {"schema-deprecated", "\"old\" is deprecated"},
                                               {"schema-required", "`port`"},
                                               {"schema-property", "\"nmae\" is no property"},
                                               {"schema-type", EMBED_NULL}};
    const unsigned int found = file_findings();
    for (unsigned int at = 0u; at < 9u; at += 1u)
    {
        TEST_ASSERT_NOT_EQUAL_MESSAGE(JSON_NONE, cli_unity_finding(found, s_faults[at][0], s_faults[at][1]),
                                      s_faults[at][0]);
    }
}

void test_a_property_adjacent_a_known_one_is_offered_it(void)
{
    const unsigned int fix = first_fix(cli_unity_finding(file_findings(), "schema-property", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(
        "\"name\"",
        cli_unity_member_text(EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = s_json,
                                         .array = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                             .json_read = s_json, .object = fix, .name = "edits"),
                                         .index = 0u),
                              "text"));
}

void test_a_value_not_allowed_is_offered_the_nearest(void)
{
    const unsigned int fix = first_fix(cli_unity_finding(file_findings(), "schema-enum", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("Change to \"low\"", cli_unity_member_text(fix, "title"));
}

void test_nothing_else_is_found(void)
{
    const unsigned int found = file_findings();
    TEST_ASSERT_EQUAL_UINT(9u, s_json->node[found].count);
}

void test_a_key_the_schema_defines_completes(void)
{
    TEST_ASSERT_TRUE(offers(completed("{\n  \"$schema\": \"./schema.json\",\n  \"name\": \"x\",\n  "), "version",
                            "\"version\": \"$0\""));
}

void test_a_key_the_object_has_is_not_offered(void)
{
    TEST_ASSERT_FALSE(
        offers(completed("{\n  \"$schema\": \"./schema.json\",\n  \"name\": \"x\",\n  "), "name", EMBED_NULL));
}

void test_a_key_begun_in_its_quotes_completes_inside_them(void)
{
    TEST_ASSERT_TRUE(offers(completed("{\"$schema\": \"./schema.json\", \"ser"), "server", "server"));
}

void test_an_inner_objects_keys_complete(void)
{
    assert_labels("port|host", completed("{\"$schema\": \"./schema.json\", \"server\": {\"po"));
}

void test_a_value_completes_from_its_enum(void)
{
    assert_labels("low|medium|high", completed("{\"$schema\": \"./schema.json\", \"level\": \""));
}

void test_a_value_after_a_comment_completes_as_though_the_comment_were_not_there(void)
{
    assert_labels("low|medium|high", completed("{\"$schema\": \"./schema.json\", // \"server\": {\n\"level\": \""));
    assert_labels("low|medium|high", completed("{\"$schema\": \"./schema.json\", /* \"server\": { */ \"level\": \""));
}

void test_an_items_value_completes_from_the_schema_at_its_place(void)
{
    assert_labels("one|two", completed("{\"$schema\": \"./schema.json\", \"pairs\": [\""));
    assert_labels("rest", completed("{\"$schema\": \"./schema.json\", \"pairs\": [\"one\", \""));
}

void test_a_value_completes_from_the_pattern_its_key_matches(void)
{
    assert_labels("px", completed("{\"$schema\": \"./schema.json\", \"named\": {\"x_a\": \""));
}

void test_a_boolean_completes(void)
{
    assert_labels("true|false", completed("{\"$schema\": \"./schema.json\", \"old\": "));
}

void test_a_schema_completes_from_its_own_schema(void)
{
    TEST_ASSERT_TRUE(offers(completed("{\"$schema\": \"http://json-schema.org/draft-07/schema#\", \"type\": \""),
                            "object", EMBED_NULL));
}

void test_every_schemas_text_and_tokens_are_released(void)
{
    (void)file_findings();
    TEST_ASSERT_EQUAL_UINT64(0ULL, mmgr_owner_in_use(g_schema_owner));
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_owner_high_water(g_schema_owner));
}

void test_a_files_findings_and_indexed_lines_are_released(void)
{
    (void)file_findings();
    TEST_ASSERT_EQUAL_UINT64(0ULL, mmgr_owner_in_use(g_build_owner));
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_owner_high_water(g_build_owner));
}
