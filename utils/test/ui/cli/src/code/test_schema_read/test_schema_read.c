// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_schema_read.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/code/schema_read.c
//
// Its cases come from the first suite test_schema.
//
// test_schema.c: JSON schemas. The reader gives the positions and faults of JSON. The check compares a file with the
// schema that it names, and a schema with its own schema. A schema that the store does not hold offers its fetch. Keys
// and values complete from the schema
#include "ui/cli/src/code/schema_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static const char s_faulty_text[] = "{\n  \"a\": [1, 2,],\n  \"b\": tru,\n  // a comment\n  \"a\": {}\n}";

static CliSchemaRead s_read;

static char s_dir[PATH_MAX_LEN];

// the work that the internal calls of each test read and write in
static CliSchemaWork *s_work;

// whether an error of the read contains `part`
static int error_contains(const char *part)
{
    for (unsigned int at = 0u; at < s_read.errors; at += 1u)
    {
        if (cellul.find(&(CatenaFinitaCfg){.src = EMBED_CALL(cli_schema_read_at_internal.text, CliSchemaReadAtCtx,
                                                             .work = s_work, .read = &s_read,
                                                             .at = s_read.error[at].message_at),
                                           .cap = POOL_BYTES,
                                           .other = part,
                                           .other_cap = POOL_BYTES}) != EMBED_NULL)
        {
            return 1;
        }
    }
    return 0;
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

void test_json_reads_with_its_faults(void)
{
    EMBED_CALL(cli_schema_read_text_internal.read, CliSchemaReadTextCtx, .work = s_work, .text = s_faulty_text,
               .size = EMBED_SIZEOF(s_faulty_text) - 1u, .read_out = &s_read);
    TEST_ASSERT_EQUAL_UINT(3u, s_read.errors);
    TEST_ASSERT_TRUE(error_contains("Trailing comma"));
    TEST_ASSERT_TRUE(error_contains("`tru` is not a valid value"));
    TEST_ASSERT_TRUE(error_contains("Duplicate key \"a\""));
    g_platform_guard->buf_release(s_read.node, g_schema_owner);
    s_read.node = EMBED_NULL;
    s_read.member = EMBED_NULL;
    s_read.pool = EMBED_NULL;
    s_read.nodes_max = 0u;
    s_read.members_max = 0u;
    s_read.pool_max = 0u;
}

void test_json_reads_with_its_positions(void)
{
    EMBED_CALL(cli_schema_read_text_internal.read, CliSchemaReadTextCtx, .work = s_work, .text = s_faulty_text,
               .size = EMBED_SIZEOF(s_faulty_text) - 1u, .read_out = &s_read);
    TEST_ASSERT_NOT_EQUAL(CLI_SCHEMA_NONE, s_read.root);
    const CliSchemaNode *const root = &s_read.node[s_read.root];
    TEST_ASSERT_EQUAL_INT(CLI_SCHEMA_OBJECT, root->type);
    TEST_ASSERT_EQUAL_UINT(3u, root->count);
    TEST_ASSERT_EQUAL_UINT64(4ULL, s_read.member[root->first].from);
    g_platform_guard->buf_release(s_read.node, g_schema_owner);
    s_read.node = EMBED_NULL;
    s_read.member = EMBED_NULL;
    s_read.pool = EMBED_NULL;
    s_read.nodes_max = 0u;
    s_read.members_max = 0u;
    s_read.pool_max = 0u;
}

void test_a_file_of_many_values_reads_complete_with_its_lists_in_one_cell(void)
{
    static char s_many[1u << 15u];
    VerbaLinea many = {s_many, EMBED_SIZEOF(s_many), 0ULL};
    mmgr_line_ch(&many, '[');
    for (unsigned int item = 0u; item < 3000u; item += 1u)
    {
        mmgr_line_put(&many, (item == 0u) ? "{\"k\": 1}" : ",{\"k\": 1}");
    }
    mmgr_line_ch(&many, ']');
    EMBED_CALL(cli_schema_read_text_internal.read, CliSchemaReadTextCtx, .work = s_work, .text = s_many,
               .size = many.at, .read_out = &s_read);
    TEST_ASSERT_EQUAL_UINT(0u, s_read.errors);
    TEST_ASSERT_FALSE(s_read.full);
    TEST_ASSERT_EQUAL_UINT(6001u, s_read.nodes);
    TEST_ASSERT_EQUAL_UINT(3000u, s_read.members);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT(s_read.nodes, s_read.nodes_max);
    g_platform_guard->buf_release(s_read.node, g_schema_owner);
    s_read.node = EMBED_NULL;
    s_read.member = EMBED_NULL;
    s_read.pool = EMBED_NULL;
    s_read.nodes_max = 0u;
    s_read.members_max = 0u;
    s_read.pool_max = 0u;
}
