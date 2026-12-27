// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_ipp.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/print/ipp.c
//
// Its cases come from the first suite test_ipp.
//
// test_ipp.c: IPP: a message reads back as written, an address gives its host, port and path, and a CUPS server lists
// its printers, accepts a job and cancels one. The server tests run where ORIOR_CUPS names a server as host:port
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"
#include "includes/text/text.h"
#include "ui/cli/src/print/ipp.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static CliIppMessage s_message;

static CliIppMessage s_back;

static char s_bytes[1u << 16u];

static unsigned long long s_size;

static char s_error[512];

static VerbaLinea s_err_msg;

static int s_message_allocated;

// a message of two groups written and encoded with a document after it into s_bytes
static void message_encoded(void)
{
    EMBED_CALL(cli_ipp_message_code.begin, CliIppMessageCodeCfg, .message = &s_message, .code = 0x0002u,
               .request_id = 7u);
    s_message_allocated = 1;
    EMBED_CALL(cli_ipp_message_tag.group, CliIppMessageTagCfg, .message = &s_message, .tag = CLI_IPP_OPERATION);
    EMBED_CALL(cli_ipp_table.attribute, CliIppCfg, .message = &s_message, .name = "attributes-charset");
    EMBED_CALL(cli_ipp_message_tag.text, CliIppMessageTagCfg, .message = &s_message, .tag = CLI_IPP_CHARSET,
               .text = "utf-8");
    EMBED_CALL(cli_ipp_table.attribute, CliIppCfg, .message = &s_message, .name = "attributes-natural-language");
    EMBED_CALL(cli_ipp_message_tag.text, CliIppMessageTagCfg, .message = &s_message, .tag = CLI_IPP_LANGUAGE,
               .text = "en");
    EMBED_CALL(cli_ipp_table.attribute, CliIppCfg, .message = &s_message, .name = "printer-uri");
    EMBED_CALL(cli_ipp_message_tag.text, CliIppMessageTagCfg, .message = &s_message, .tag = CLI_IPP_URI,
               .text = "ipp://printer.local:631/ipp/print");
    EMBED_CALL(cli_ipp_table.attribute, CliIppCfg, .message = &s_message, .name = "job-name");
    EMBED_CALL(cli_ipp_message_tag.text, CliIppMessageTagCfg, .message = &s_message, .tag = CLI_IPP_NAME,
               .text = "main.py");
    EMBED_CALL(cli_ipp_message_tag.group, CliIppMessageTagCfg, .message = &s_message, .tag = CLI_IPP_JOB);
    EMBED_CALL(cli_ipp_table.attribute, CliIppCfg, .message = &s_message, .name = "copies");
    EMBED_CALL(cli_ipp_message_type.number, CliIppMessageTypeCfg, .message = &s_message, .type = CLI_IPP_INTEGER,
               .value = 2);
    EMBED_CALL(cli_ipp_table.attribute, CliIppCfg, .message = &s_message, .name = "page-ranges");
    EMBED_CALL(cli_ipp_message_low.range, CliIppMessageLowCfg, .message = &s_message, .low = 1, .high = 3);
    EMBED_CALL(cli_ipp_message_low.range, CliIppMessageLowCfg, .message = &s_message, .low = 5, .high = 5);
    EMBED_CALL(cli_ipp_table.attribute, CliIppCfg, .message = &s_message, .name = "orientation-requested");
    EMBED_CALL(cli_ipp_message_type.number, CliIppMessageTypeCfg, .message = &s_message, .type = CLI_IPP_ENUM,
               .value = 4);
    VerbaLinea bytes = {s_bytes, EMBED_SIZEOF(s_bytes), 0ULL};
    EMBED_CALL(cli_ipp_message_out_verba_linea.encode, CliIppMessageOutVerbaLineaCfg, .message_read = &s_message,
               .out_verba_linea_pointer = &bytes);
    mmgr_line_put(&bytes, "%PDF-1.4");
    s_size = bytes.at;
}

// the encoded message decoded into s_back
static void message_decoded(void)
{
    message_encoded();
    TEST_ASSERT_TRUE(EMBED_CALL(cli_ipp_message.decode, CliIppMessageCfg, .bytes = (const unsigned char *)s_bytes,
                                .size = s_size, .message = &s_back, .err_msg = &s_err_msg));
}

void setUp(void)
{
    cli_unity_begun();
    s_err_msg = (VerbaLinea){s_error, EMBED_SIZEOF(s_error), 0ULL};
    s_message_allocated = 0;
}

void tearDown(void)
{
    if (s_message_allocated)
    {
        g_platform_guard->buf_release(s_message.group, g_ipp_owner);
        *(&s_message) = (CliIppMessage){0u, 0u, EMBED_NULL, 0u, 0u, EMBED_NULL, 0u,   0u, EMBED_NULL,
                                        0u, 0u, EMBED_NULL, 0u, 0u, EMBED_NULL, 0ULL, 0};
        g_platform_guard->buf_release(s_back.group, g_ipp_owner);
        *(&s_back) = (CliIppMessage){0u, 0u, EMBED_NULL, 0u, 0u, EMBED_NULL, 0u,   0u, EMBED_NULL,
                                     0u, 0u, EMBED_NULL, 0u, 0u, EMBED_NULL, 0ULL, 0};
    }
}

void test_a_message_begins_with_its_version_code_and_id(void)
{
    static const unsigned char s_head[8] = {2u, 0u, 0u, 2u, 0u, 0u, 0u, 7u};
    message_encoded();
    TEST_ASSERT_GREATER_THAN_UINT64(8ULL, s_size);
    TEST_ASSERT_EQUAL_MEMORY(s_head, s_bytes, 8u);
}

void test_a_message_reads_its_code_id_and_counts_back(void)
{
    message_decoded();
    TEST_ASSERT_EQUAL_UINT(s_message.code, s_back.code);
    TEST_ASSERT_EQUAL_UINT(s_message.request_id, s_back.request_id);
    TEST_ASSERT_EQUAL_UINT(s_message.groups, s_back.groups);
    TEST_ASSERT_EQUAL_UINT(s_message.attributes, s_back.attributes);
    TEST_ASSERT_EQUAL_UINT(s_message.values, s_back.values);
}

void test_a_message_reads_its_groups_back(void)
{
    message_decoded();
    for (unsigned int at = 0u; at < s_message.groups; at += 1u)
    {
        TEST_ASSERT_EQUAL_UINT(s_message.group[at].tag, s_back.group[at].tag);
        TEST_ASSERT_EQUAL_UINT(s_message.group[at].count, s_back.group[at].count);
    }
}

void test_a_message_reads_its_attributes_back(void)
{
    message_decoded();
    for (unsigned int at = 0u; at < s_message.attributes; at += 1u)
    {
        const CliIppAttribute *const one = &s_message.attribute[at];
        const CliIppAttribute *const other = &s_back.attribute[at];
        TEST_ASSERT_EQUAL_UINT64(one->name_length, other->name_length);
        TEST_ASSERT_EQUAL_UINT(one->count, other->count);
        TEST_ASSERT_EQUAL_MEMORY(s_message.bytes + one->name, s_back.bytes + other->name, one->name_length);
    }
}

void test_a_message_reads_its_values_back(void)
{
    message_decoded();
    for (unsigned int at = 0u; at < s_message.values; at += 1u)
    {
        const CliIppValue *const one = &s_message.value[at];
        const CliIppValue *const other = &s_back.value[at];
        TEST_ASSERT_EQUAL_INT(one->type, other->type);
        TEST_ASSERT_EQUAL_UINT(one->tag, other->tag);
        TEST_ASSERT_EQUAL_INT(one->low, other->low);
        TEST_ASSERT_EQUAL_INT(one->high, other->high);
        TEST_ASSERT_EQUAL_UINT64(one->length, other->length);
        if (one->length > 0ULL)
        {
            TEST_ASSERT_EQUAL_MEMORY(s_message.bytes + one->bytes, s_back.bytes + other->bytes, one->length);
        }
    }
}

void test_a_messages_document_follows_it(void)
{
    message_decoded();
    CLI_TEST_ASSERT_TEXT("%PDF-1.4", s_back.data, s_back.data_length);
}

void test_a_messages_memory_is_released_once_it_is_done(void)
{
    message_decoded();
    const unsigned long long in_use = mmgr_owner_in_use(g_ipp_owner);
    g_platform_guard->buf_release(s_message.group, g_ipp_owner);
    *(&s_message) = (CliIppMessage){0u, 0u, EMBED_NULL, 0u, 0u, EMBED_NULL, 0u,   0u, EMBED_NULL,
                                    0u, 0u, EMBED_NULL, 0u, 0u, EMBED_NULL, 0ULL, 0};
    g_platform_guard->buf_release(s_back.group, g_ipp_owner);
    *(&s_back) = (CliIppMessage){0u, 0u, EMBED_NULL, 0u, 0u, EMBED_NULL, 0u,   0u, EMBED_NULL,
                                 0u, 0u, EMBED_NULL, 0u, 0u, EMBED_NULL, 0ULL, 0};
    s_message_allocated = 0;
    TEST_ASSERT_NOT_EQUAL(0ULL, in_use);
    TEST_ASSERT_EQUAL_UINT64(0ULL, mmgr_owner_in_use(g_ipp_owner));
}

void test_a_group_is_found_by_its_tag_a_number_is_read_first_and_a_truth_is_put(void)
{
    message_decoded();
    const CliIppGroup *const job =
        EMBED_CALL(cli_ipp_tag.group_get, CliIppTagCfg, .message_read = &s_back, .tag = CLI_IPP_JOB, .after = 0u);
    TEST_ASSERT_NOT_NULL(job);
    // the job group is the last: none of its tag comes after it
    const unsigned int job_at = (unsigned int)(job - s_back.group);
    TEST_ASSERT_NULL(EMBED_CALL(cli_ipp_tag.group_get, CliIppTagCfg, .message_read = &s_back, .tag = CLI_IPP_JOB,
                                .after = job_at + 1u));
    TEST_ASSERT_NULL(
        EMBED_CALL(cli_ipp_tag.group_get, CliIppTagCfg, .message_read = &s_back, .tag = 0x04u, .after = 0u));
    int copies = 0;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_ipp_name.first_number, CliIppNameCfg, .message_read = &s_back, .group = job,
                                .name = "copies", .number = &copies));
    TEST_ASSERT_EQUAL_INT(2, copies);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_ipp_name.first_number, CliIppNameCfg, .message_read = &s_back, .group = job,
                                 .name = "none", .number = &copies));
    const unsigned int attributes = s_message.attributes;
    const unsigned int values = s_message.values;
    EMBED_CALL(cli_ipp_table.attribute, CliIppCfg, .message = &s_message, .name = "ipp-attribute-fidelity");
    EMBED_CALL(cli_ipp_message_type.truth, CliIppMessageTypeCfg, .message = &s_message, .type = CLI_IPP_BOOLEAN,
               .value = 1);
    TEST_ASSERT_EQUAL_UINT(attributes + 1u, s_message.attributes);
    TEST_ASSERT_EQUAL_UINT(values + 1u, s_message.values);
    TEST_ASSERT_FALSE(s_message.full);
}
