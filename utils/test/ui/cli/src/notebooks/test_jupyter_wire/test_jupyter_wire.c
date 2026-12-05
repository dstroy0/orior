// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_jupyter_wire.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/notebooks/jupyter_wire.c
//
// Its cases come from the first suite test_jupyter.
//
// test_jupyter.c: a message is signed and read back, a Python kernel runs cells and stops when interrupted, and a run
// prepared to debug is named by its file. The cases on a live kernel are ignored on a machine with no Python kernel
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/notebooks/jupyter_internal.h"
#include "ui/cli/src/text/digest.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static const char s_header[] = "{\"msg_id\":\"m1\",\"msg_type\":\"execute_request\"}";

static const char s_content[] = "{\"code\":\"1\"}";

static const char s_forged[] = "{\"code\":\"2\"}";

static CliKernel s_kernel;

static CliKernelReader s_reader;

static char s_signature[72];

static unsigned long long s_signature_size;

static CliZmtpFrame s_frames[7];

// a signed message of seven frames set up, its content the signed one
static void frames_signed(void)
{
    char signed_text[256];
    VerbaLinea signed_parts = {signed_text, sizeof(signed_text), 0ULL};
    mmgr_line_put(&signed_parts, s_header);
    mmgr_line_put(&signed_parts, "{}{}");
    mmgr_line_put(&signed_parts, s_content);
    VerbaLinea hex = {s_signature, sizeof(s_signature), 0ULL};
    EMBED_CALL(cli_digest_text.hmac_sha256_text, CliDigestTextCfg, .key = "secret", .key_size = 6ULL,
               .message = signed_text, .message_size = signed_parts.at, .text = &hex);
    s_signature_size = hex.at;
    memor.cpy(&(MemoriaCfg){.dst = s_kernel.key, .src = "secret", .bytes = 7ULL});
    s_reader.kernel = &s_kernel;
    s_reader.channel = "shell";
    s_frames[0] = (CliZmtpFrame){(const unsigned char *)"route", 5ULL};
    s_frames[1] = (CliZmtpFrame){(const unsigned char *)"<IDS|MSG>", 9ULL};
    s_frames[2] = (CliZmtpFrame){(const unsigned char *)s_signature, s_signature_size};
    s_frames[3] = (CliZmtpFrame){(const unsigned char *)s_header, sizeof(s_header) - 1u};
    s_frames[4] = (CliZmtpFrame){(const unsigned char *)"{}", 2ULL};
    s_frames[5] = (CliZmtpFrame){(const unsigned char *)"{}", 2ULL};
    s_frames[6] = (CliZmtpFrame){(const unsigned char *)s_content, sizeof(s_content) - 1u};
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_signed_message_reads_back_with_its_type(void)
{
    char out[512];
    char parent[CLI_KERNEL_ID];
    VerbaLinea message = {out, sizeof(out), 0ULL};
    frames_signed();
    TEST_ASSERT_TRUE(EMBED_CALL(cli_jupyter_out_internal.kernel_message_write, CliJupyterOutCtx, .reader = &s_reader,
                                .frames = s_frames, .count = 7u, .out = &message, .parent_out = parent));
    unsigned int root = CLI_JSON_NONE;
    (void)cli_unity_parsed(out, message.at, &root);
    TEST_ASSERT_EQUAL_STRING("execute_request", cli_unity_member_text(root, "msg_type"));
}

void test_a_signed_message_reads_back_with_its_content(void)
{
    char out[512];
    char parent[CLI_KERNEL_ID];
    VerbaLinea message = {out, sizeof(out), 0ULL};
    frames_signed();
    TEST_ASSERT_TRUE(EMBED_CALL(cli_jupyter_out_internal.kernel_message_write, CliJupyterOutCtx, .reader = &s_reader,
                                .frames = s_frames, .count = 7u, .out = &message, .parent_out = parent));
    unsigned int root = CLI_JSON_NONE;
    const CliJson *const json = cli_unity_parsed(out, message.at, &root);
    TEST_ASSERT_EQUAL_STRING("1",
                             cli_unity_member_text(EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                              .json_read = json, .object = root, .name = "content"),
                                                   "code"));
}

void test_a_forged_message_does_not_read_back(void)
{
    char out[512];
    char parent[CLI_KERNEL_ID];
    VerbaLinea message = {out, sizeof(out), 0ULL};
    frames_signed();
    s_frames[6].bytes = (const unsigned char *)s_forged;
    s_frames[6].size = sizeof(s_forged) - 1u;
    TEST_ASSERT_FALSE(EMBED_CALL(cli_jupyter_out_internal.kernel_message_write, CliJupyterOutCtx, .reader = &s_reader,
                                 .frames = s_frames, .count = 7u, .out = &message, .parent_out = parent));
}
