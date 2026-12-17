// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_command_line.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/command_line.c
//
// Its cases come from the first suite test_command_line.
//
// test_command_line.c: the help's lines wrapped preserving every word and the width, the help staying within its width
// and naming every command, a run exiting as its program does, a job named by its id, the tail of its id or its title,
// and the values a run's words set on a job
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/command_line/command_line_internal.h"
#include "ui/cli/src/command_line/commands.h"
#include "ui/cli/src/comms/comms.h"
#include "ui/cli/src/comms/interface.h"
#include "ui/cli/src/runs/runner.h"
#include "ui/cli/src/tests/test_runs.h"
#include "ui/cli/src/text/text.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the max lines and messages a case records
#define RECORDED_LINES 64u

// The lines a wrapping wrote
typedef struct
{
    char line[RECORDED_LINES][256];
    unsigned int count;
} WrappedLines;

static WrappedLines s_lines;

static CliJob s_jobs[8];

static CliParam s_params[8];

static CliStep s_steps[8];

static CliArg s_args[8];

static unsigned int s_lists[32];

static char s_text[8192];

static CliCatalog s_catalog;

static CliValues s_values;

static CliWords s_words;

static char s_error[1024];

static unsigned int s_values_job;

// a catalog of three jobs, two of one title
static void jobs_named(void)
{
    EMBED_CALL(cli_catalog_jobs_max.begin, CliCatalogJobsMaxCfg, .catalog = &s_catalog, .jobs = s_jobs, .jobs_max = 8u,
               .params = s_params, .params_max = 8u, .steps = s_steps, .steps_max = 8u, .request = s_args,
               .args_max = 8u, .lists = s_lists, .lists_max = 32u, .text_out = s_text, .text_max = 8192u);
    (void)EMBED_CALL(cli_catalog_id_group.job, CliCatalogIdGroupCfg, .catalog = &s_catalog,
                     .id = "build/src/build_engine.sh", .group = "test", .title = "src/build_engine.sh", .file = "",
                     .about = "", .opens = "");
    (void)EMBED_CALL(cli_catalog_id_group.job, CliCatalogIdGroupCfg, .catalog = &s_catalog, .id = "sim/wave",
                     .group = "test", .title = "wave", .file = "", .about = "", .opens = "");
    (void)EMBED_CALL(cli_catalog_id_group.job, CliCatalogIdGroupCfg, .catalog = &s_catalog,
                     .id = "view/a/build_wave_view.py", .group = "test", .title = "wave", .file = "", .about = "",
                     .opens = "");
}

// a job of three parameters: a choice, a many and free words
static void job_with_values(void)
{
    EMBED_CALL(cli_catalog_jobs_max.begin, CliCatalogJobsMaxCfg, .catalog = &s_catalog, .jobs = s_jobs, .jobs_max = 8u,
               .params = s_params, .params_max = 8u, .steps = s_steps, .steps_max = 8u, .request = s_args,
               .args_max = 8u, .lists = s_lists, .lists_max = 32u, .text_out = s_text, .text_max = 8192u);
    s_values_job = EMBED_CALL(cli_catalog_id_group.job, CliCatalogIdGroupCfg, .catalog = &s_catalog, .id = "run/x",
                              .group = "test", .title = "x", .file = "", .about = "", .opens = "");
    EMBED_CALL(cli_catalog_key_type.param, CliCatalogKeyTypeCfg, .catalog = &s_catalog, .key = "cfg", .type = "choice",
               .required = 0);
    EMBED_CALL(cli_catalog_choice_table.choice, CliCatalogChoiceCfg, .catalog = &s_catalog, .choice = "a.cfg");
    EMBED_CALL(cli_catalog_key_type.param, CliCatalogKeyTypeCfg, .catalog = &s_catalog, .key = "run", .type = "many",
               .required = 0);
    EMBED_CALL(cli_catalog_key_type.param, CliCatalogKeyTypeCfg, .catalog = &s_catalog, .key = "arguments",
               .type = "words", .required = 0);
}

// the words of a run read as values of the job
static int values_read(const char *const *words, unsigned int count)
{
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    return EMBED_CALL(cli_command_line_catalog_internal.job_values, CliCommandLineCatalogCtx, .catalog = &s_catalog,
                      .job = s_values_job, .words = words, .count = count, .values = &s_values, .err_msg = &err_msg);
}

// the values of `key`, joined by a bar, in a static text
static const char *values_joined(const char *key)
{
    static char s_joined[1024];
    VerbaLinea line = {s_joined, sizeof(s_joined), 0ULL};
    unsigned int count = 0u;
    const unsigned int *const items =
        EMBED_CALL(cli_catalog_key.values_get, CliCatalogKeyCfg, .values = &s_values, .key = key, .count = &count);
    for (unsigned int at = 0u; (items != NULL) && (at < count); at += 1u)
    {
        mmgr_line_put(&line, (at > 0u) ? "|" : "");
        mmgr_line_put(&line, EMBED_CALL(cli_catalog_text_values.values_at, CliCatalogTextValuesCfg, .values = &s_values,
                                        .text_u32 = items[at]));
    }
    (void)mmgr_line_finish(&line);
    return s_joined;
}

void setUp(void)
{
    cli_unity_begun();
    s_lines.count = 0u;
}

void tearDown(void)
{
}

// The places of the checks of a ring of places: four records, the ring's places, its turnstiles and its next ticket
#define TEST_PLACES 4u

static unsigned char s_place_records[TEST_PLACES][16];

static EmbedTicketRingSlot s_place_slots[TEST_PLACES];

static EmbedTurnstiles s_place_turnstiles;

static embed_atomic_u32 s_place_ticket;

// the ring of the places made empty, its next ticket 0
static EmbedTicketRing test_places_begun(void)
{
    memor.set(&(MemoriaCfg){.dst = s_place_slots, .val = 0, .bytes = sizeof(s_place_slots)});
    memor.set(&(MemoriaCfg){.dst = &s_place_turnstiles, .val = 0, .bytes = sizeof(s_place_turnstiles)});
    EMBED_ATOMIC_STORE(&s_place_ticket, 0u);
    return (EmbedTicketRing){.mask = TEST_PLACES - 1u, .slots = s_place_slots};
}

void test_a_name_ending_a_jobs_id_names_it(void)
{
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    jobs_named();
    const unsigned int job = EMBED_CALL(cli_command_line_catalog_among_internal.job_by_name,
                                        CliCommandLineCatalogAmongCtx, .catalog = &s_catalog, .among = NULL,
                                        .among_count = 0u, .name = "build_engine.sh", .err_msg = &err_msg);
    TEST_ASSERT_NOT_EQUAL(CLI_CATALOG_NONE, job);
    TEST_ASSERT_EQUAL_STRING("build/src/build_engine.sh",
                             EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg, .catalog_read = &s_catalog,
                                        .text_u32 = s_catalog.job[job].id));
}

void test_a_jobs_id_names_it(void)
{
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    jobs_named();
    const unsigned int job =
        EMBED_CALL(cli_command_line_catalog_among_internal.job_by_name, CliCommandLineCatalogAmongCtx,
                   .catalog = &s_catalog, .among = NULL, .among_count = 0u, .name = "sim/wave", .err_msg = &err_msg);
    TEST_ASSERT_NOT_EQUAL(CLI_CATALOG_NONE, job);
    TEST_ASSERT_EQUAL_STRING("sim/wave", EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg,
                                                    .catalog_read = &s_catalog, .text_u32 = s_catalog.job[job].id));
}

void test_a_title_of_two_jobs_is_refused(void)
{
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    jobs_named();
    const unsigned int job =
        EMBED_CALL(cli_command_line_catalog_among_internal.job_by_name, CliCommandLineCatalogAmongCtx,
                   .catalog = &s_catalog, .among = NULL, .among_count = 0u, .name = "wave", .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_EQUAL_UINT(CLI_CATALOG_NONE, job);
    CLI_TEST_ASSERT_CONTAINS("2 jobs", s_error);
}

void test_an_unknown_name_names_no_job(void)
{
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    jobs_named();
    TEST_ASSERT_EQUAL_UINT(CLI_CATALOG_NONE,
                           EMBED_CALL(cli_command_line_catalog_among_internal.job_by_name,
                                      CliCommandLineCatalogAmongCtx, .catalog = &s_catalog, .among = NULL,
                                      .among_count = 0u, .name = "none", .err_msg = &err_msg));
}

void test_a_value_not_sent_has_its_default(void)
{
    static const char *const s_sent[6] = {"run=one", "run=two", "--", "--steps", "a b", "echo \"hi\""};
    job_with_values();
    TEST_ASSERT_TRUE(values_read(s_sent, 6u));
    TEST_ASSERT_EQUAL_STRING("a.cfg", values_joined("cfg"));
}

void test_a_key_sent_twice_contains_both(void)
{
    static const char *const s_sent[6] = {"run=one", "run=two", "--", "--steps", "a b", "echo \"hi\""};
    job_with_values();
    TEST_ASSERT_TRUE(values_read(s_sent, 6u));
    TEST_ASSERT_EQUAL_STRING("one|two", values_joined("run"));
}

void test_the_words_after_a_double_dash_come_back_complete(void)
{
    static const char *const s_sent[6] = {"run=one", "run=two", "--", "--steps", "a b", "echo \"hi\""};
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    job_with_values();
    TEST_ASSERT_TRUE(values_read(s_sent, 6u));
    const char *const after =
        EMBED_CALL(cli_catalog_key.values_first, CliCatalogKeyCfg, .values = &s_values, .key = "arguments");
    TEST_ASSERT_NOT_NULL(after);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_runner_text.shell_words, CliRunnerTextCfg, .text = after, .words = &s_words,
                                .err_msg = &err_msg));
    TEST_ASSERT_EQUAL_UINT(3u, s_words.count);
    TEST_ASSERT_EQUAL_STRING("--steps", s_words.word_text[0]);
    TEST_ASSERT_EQUAL_STRING("a b", s_words.word_text[1]);
    TEST_ASSERT_EQUAL_STRING("echo \"hi\"", s_words.word_text[2]);
}

void test_a_key_the_job_does_not_accept_is_refused(void)
{
    static const char *const s_wrong[1] = {"nope=1"};
    job_with_values();
    TEST_ASSERT_FALSE(values_read(s_wrong, 1u));
}

void test_a_word_that_is_no_key_and_value_is_refused(void)
{
    static const char *const s_bare[1] = {"bare"};
    job_with_values();
    TEST_ASSERT_FALSE(values_read(s_bare, 1u));
}

// the catalog's cell taken once: a second take leaves the first, which the command line's catalog reads into
void test_the_catalogs_cell_is_taken_once_and_the_catalog_reads_into_it(void)
{
    cli_command_line_catalog_alloc();
    char root[CLI_PATH_MAX_LEN];
    cli_unity_folder("catalog_tree", root);
    CliCatalog *const catalog = EMBED_CALL(cli_command_line_word_internal.catalog, CliCommandLineWordCtx, .root = root);
    TEST_ASSERT_NOT_NULL(catalog);
    TEST_ASSERT_NOT_NULL(catalog->job);
    const void *const job = catalog->job;
    cli_command_line_catalog_alloc();
    TEST_ASSERT_EQUAL_PTR(job,
                          EMBED_CALL(cli_command_line_word_internal.catalog, CliCommandLineWordCtx, .root = root)->job);
}

// A place taken through many laps of the ring leaves the other places to turn. Each take lands on a free place, and
// never on the taken one
void test_a_place_held_through_laps_leaves_the_others_to_turn(void)
{
    EmbedTicketRing ring = test_places_begun();
    embed_word held_stamp = 0u;
    const unsigned int held = cli_ticket_place_taken(&ring, &s_place_turnstiles, &s_place_ticket,
                                                     &s_place_records[0][0], sizeof(s_place_records[0]), &held_stamp);
    TEST_ASSERT_LESS_THAN_UINT(TEST_PLACES, held);
    for (unsigned int round = 0u; round < (TEST_PLACES * 5u); round += 1u)
    {
        embed_word stamp = 0u;
        const unsigned int place = cli_ticket_place_taken(&ring, &s_place_turnstiles, &s_place_ticket,
                                                          &s_place_records[0][0], sizeof(s_place_records[0]), &stamp);
        TEST_ASSERT_LESS_THAN_UINT(TEST_PLACES, place);
        TEST_ASSERT_NOT_EQUAL_UINT(held, place);
        cli_ticket_place_given(&ring, &s_place_turnstiles, stamp);
    }
    cli_ticket_place_given(&ring, &s_place_turnstiles, held_stamp);
}

// Every place taken: the take refuses with the count of the places. A place given back is the next one taken
void test_a_take_with_every_place_held_is_refused_until_one_is_given(void)
{
    EmbedTicketRing ring = test_places_begun();
    embed_word stamps[TEST_PLACES] = {0u};
    unsigned int places[TEST_PLACES] = {0u};
    for (unsigned int at = 0u; at < TEST_PLACES; at += 1u)
    {
        places[at] = cli_ticket_place_taken(&ring, &s_place_turnstiles, &s_place_ticket, &s_place_records[0][0],
                                            sizeof(s_place_records[0]), &stamps[at]);
        TEST_ASSERT_LESS_THAN_UINT(TEST_PLACES, places[at]);
    }
    embed_word refused = 0u;
    TEST_ASSERT_EQUAL_UINT(TEST_PLACES,
                           cli_ticket_place_taken(&ring, &s_place_turnstiles, &s_place_ticket, &s_place_records[0][0],
                                                  sizeof(s_place_records[0]), &refused));
    cli_ticket_place_given(&ring, &s_place_turnstiles, stamps[2]);
    embed_word again = 0u;
    TEST_ASSERT_EQUAL_UINT(places[2],
                           cli_ticket_place_taken(&ring, &s_place_turnstiles, &s_place_ticket, &s_place_records[0][0],
                                                  sizeof(s_place_records[0]), &again));
}
