// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_entry.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/comms/entry.c
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/comms/comms.h"
#include "ui/cli/src/comms/entry.h"
#include "ui/cli/src/editor/document.h"
#include "ui/cli/src/editor/view.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static const char s_view_key[] = "entry_check";

// the key of a sender that the layer grants the channels under input/ alone, as it grants a font
static char s_sender[CLI_COMMS_KEY];
static int s_sender_made;

void setUp(void)
{
    cli_unity_begun();
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_entry.open, CliEntryCfg, .err_msg = &err_msg));
    static const char *const s_send[1] = {CLI_ENTRY_GRANT};
    if (!s_sender_made)
    {
        s_sender_made = EMBED_CALL(cli_comms_name.comms_register, CliCommsNameCfg, .name = "font/entry-check",
                                   .send_grant = s_send, .send_grants = 1u, .key_out = s_sender, .err_msg = &err_msg);
    }
    TEST_ASSERT_TRUE(s_sender_made);
}

void tearDown(void)
{
    cli_entry_close();
}

// `body` sent on `channel` as the sender: the count of the listeners that received it
static unsigned long long sent(const char *channel, const char *body)
{
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    unsigned long long delivered = 0ULL;
    (void)EMBED_CALL(cli_comms_channel_err_msg.send, CliCommsChannelErrMsgCfg, .key = s_sender, .channel = channel,
                     .body = body, .size = CLI_UNITY_LENGTH(body), .delivered = &delivered, .err_msg = &err_msg);
    return delivered;
}

void test_a_composition_sent_shows_as_the_text_in_composition(void)
{
    const unsigned long long serial = cli_entry_state()->serial;
    TEST_ASSERT_EQUAL_UINT64(1ULL, sent("input/compose", "{\"text\": \"ni\"}"));
    CLI_TEST_ASSERT_TEXT("ni", cli_entry_state()->compose, cli_entry_state()->length);
    TEST_ASSERT_EQUAL_UINT64(serial + 1ULL, cli_entry_state()->serial);
}

void test_a_candidate_list_selects_its_first_and_a_selection_moves_in_it(void)
{
    (void)sent("input/candidates", "{\"items\": [\"\xe4\xbd\xa0\", \"\xe5\xb0\xbc\", \"\xe6\x8b\x9f\"]}");
    TEST_ASSERT_EQUAL_UINT(3u, cli_entry_state()->candidates);
    TEST_ASSERT_EQUAL_UINT(0u, cli_entry_state()->selected);
    CLI_TEST_ASSERT_TEXT("\xe5\xb0\xbc", cli_entry_state()->candidate[1], cli_entry_state()->candidate_length[1]);
    (void)sent("input/select", "{\"selected\": 2}");
    TEST_ASSERT_EQUAL_UINT(2u, cli_entry_state()->selected);
    const unsigned long long refused = cli_entry_state()->refused;
    (void)sent("input/select", "{\"selected\": 3}");
    TEST_ASSERT_EQUAL_UINT64(refused + 1ULL, cli_entry_state()->refused);
    TEST_ASSERT_EQUAL_UINT(CLI_ENTRY_PAST_LIST, cli_entry_state()->reason);
    TEST_ASSERT_EQUAL_UINT_MESSAGE(2u, cli_entry_state()->selected, "a refusal changes nothing");
}

void test_a_body_that_is_no_object_or_passes_its_bound_is_refused_and_changes_nothing(void)
{
    (void)sent("input/compose", "{\"text\": \"ka\"}");
    (void)sent("input/compose", "not json");
    TEST_ASSERT_EQUAL_UINT(CLI_ENTRY_NOT_BODY, cli_entry_state()->reason);
    char longer[CLI_ENTRY_TEXT + 32u];
    VerbaLinea body = {longer, sizeof(longer), 0ULL};
    mmgr_line_put(&body, "{\"text\": \"");
    for (unsigned int at = 0u; at < CLI_ENTRY_TEXT; at += 1u)
    {
        mmgr_line_ch(&body, 'a');
    }
    mmgr_line_put(&body, "\"}");
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&body));
    (void)sent("input/compose", longer);
    TEST_ASSERT_EQUAL_UINT(CLI_ENTRY_LONG, cli_entry_state()->reason);
    CLI_TEST_ASSERT_TEXT("ka", cli_entry_state()->compose, cli_entry_state()->length);
}

void test_a_cancel_lets_the_composition_and_the_list_go(void)
{
    (void)sent("input/compose", "{\"text\": \"ka\"}");
    (void)sent("input/candidates", "{\"items\": [\"\xe3\x81\x8b\"]}");
    (void)sent("input/cancel", "{}");
    TEST_ASSERT_EQUAL_UINT64(0ULL, cli_entry_state()->length);
    TEST_ASSERT_EQUAL_UINT(0u, cli_entry_state()->candidates);
}

// the lines that the document gives asserted to read as the text that the context holds
static void text_matches(const CliEachTextLengthCfg *args)
{
    CLI_TEST_ASSERT_TEXT((const char *)args->context, args->text, args->length);
}

void test_a_commit_types_its_text_into_the_view_on_display(void)
{
    CliShape shape;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_document_text.store, CliDocumentTextCfg, .key = s_view_key, .text = "",
                                .size = 0ULL, .shape = &shape));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_view_table.open, CliViewCfg, .key = s_view_key, .path = "check/entry.txt"));
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const CliViewInput size = {.type = CLI_VIEW_SIZE, .rows = 20u, .columns = 80u};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_view_input_table.input, CliViewInputCfg, .key = s_view_key, .input = &size,
                                .err_msg = &err_msg));
    for (unsigned int at = 0u; at < cli_view_count(); at += 1u)
    {
        char named[CLI_NAME_MAX_LEN];
        if (cli_view_key(&(CliViewAtCfg){.at = at, .key_out = named}) &&
            cellul.eq(&(CatenaFinitaCfg){.src = named, .other = s_view_key, .cap = CLI_NAME_MAX_LEN}))
        {
            cli_view_show(&(CliViewAtCfg){.at = at});
        }
    }
    (void)sent("input/compose", "{\"text\": \"ni\"}");
    (void)sent("input/commit", "{\"text\": \"\xe4\xbd\xa0\"}");
    TEST_ASSERT_EQUAL_UINT(CLI_ENTRY_TAKEN, cli_entry_state()->reason);
    TEST_ASSERT_EQUAL_UINT64(1ULL, cli_entry_state()->commits);
    TEST_ASSERT_EQUAL_UINT64_MESSAGE(0ULL, cli_entry_state()->length, "a commit lets the composition go");
    TEST_ASSERT_TRUE(EMBED_CALL(cli_document_key.text_each, CliDocumentKeyCfg, .key = s_view_key,
                                .each = text_matches, .context = (void *)"\xe4\xbd\xa0"));
    EMBED_CALL(cli_view_table.close, CliViewCfg, .key = s_view_key);
    EMBED_CALL(cli_document.release, CliDocumentCfg, .key = s_view_key);
}

void test_a_part_whose_key_does_not_name_input_sends_nothing_there(void)
{
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    char key[CLI_COMMS_KEY];
    static const char *const s_other[1] = {"lsp/*"};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_comms_name.comms_register, CliCommsNameCfg, .name = "entry-check-other",
                                .send_grant = s_other, .send_grants = 1u, .key_out = key, .err_msg = &err_msg));
    unsigned long long delivered = 0ULL;
    TEST_ASSERT_FALSE(EMBED_CALL(cli_comms_channel_err_msg.send, CliCommsChannelErrMsgCfg, .key = key,
                                 .channel = "input/compose", .body = "{\"text\": \"x\"}", .size = 13ULL,
                                 .delivered = &delivered, .err_msg = &err_msg));
    TEST_ASSERT_EQUAL_UINT64(0ULL, cli_entry_state()->length);
    EMBED_CALL(cli_comms_process.leave, CliCommsProcessCfg, .key = key);
}
