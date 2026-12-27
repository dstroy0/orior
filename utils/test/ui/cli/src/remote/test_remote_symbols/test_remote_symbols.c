// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_remote_symbols.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/remote/remote_symbols.c
#include "includes/base/job_ring/job_ring.h"
#include "includes/develop/servers/servers_internal.h"
#include "ui/cli/src/remote/remote_internal.h"
#include "ui/cli/src/remote/remote_mode.h"
#include "ui/cli/src/remote/remote_programs.h"
#include "ui/cli/src/remote/remote_symbols.h"
#include "ui/cli/src/remote/remote_views.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// What the test's link answers a message sent, whether the far end answers it at once, and whether its answer reaches
// the near end. Also the state of the link and the clock
static unsigned int s_sent;
static int s_far_answers;
static int s_answer_passes;
static unsigned int s_state;
static unsigned long long s_now;
// the calls a case puts in the place of a send and of a wait with no time, EMBED_NULL for none
static void (*s_on_sent)(const unsigned char *bytes, unsigned long long size);
static void (*s_on_wait)(void);
// the last answer that the far end queued, its bytes, and the wakes of the asks
static unsigned char s_far[1u << 18u];
static unsigned long long s_far_size;
static unsigned int s_woken;
// What the far tree's reads answer: whether its first read still runs, and whether it finds a signature. Also the
// walks of the tree, and the query, max, state, line, column and text that the far reads got
static int s_reading;
static int s_signature_found;
static unsigned int s_walks;
static char s_far_query[64];
static unsigned int s_far_max;
static char s_far_state[64];
static unsigned int s_far_line;
static unsigned int s_far_col;
static char s_far_text[64];
// The temporary cells of the remote owner that the test's guard grants before it refuses one, ~0u for all. Also
// whether it refuses a movable cell of the owner
static unsigned int s_grants;
static int s_movable_refused;

static unsigned int mode_sent_given(unsigned int channel, const unsigned char *bytes, unsigned long long size,
                                    VerbaLinea *err_msg)
{
    (void)channel;
    (void)err_msg;
    if (s_on_sent != EMBED_NULL)
    {
        s_on_sent(bytes, size);
    }
    else if (s_far_answers && (s_sent == CLI_REMOTE_QUEUED))
    {
        cli_remote_symbols_far_taken(EMBED_NULL, bytes, size);
    }
    return s_sent;
}

static unsigned int mode_state_given(void)
{
    return s_state;
}

static unsigned long long clock_given(void)
{
    return s_now;
}

static void far_queued_given(CliRemoteLink *link, unsigned int channel, const unsigned char *bytes,
                             unsigned long long size)
{
    (void)link;
    (void)channel;
    s_far_size = size;
    memor.cpy(
        &(MemoriaCfg){.dst = s_far, .src = bytes, .bytes = (size < EMBED_SIZEOF(s_far)) ? size : EMBED_SIZEOF(s_far)});
    if (s_answer_passes)
    {
        cli_remote_symbols_taken(bytes, size);
    }
}

static const char *host_tree_given(void)
{
    return "/far/tree";
}

static void wake_all_given(const WakeCtx *args)
{
    (void)args;
    s_woken += 1u;
}

static unsigned int wake_read_given(const WakeCtx *args)
{
    (void)args;
    return 0u;
}

static void wake_wait_seen_given(const WakeCtx *args)
{
    (void)args;
    if (s_on_wait != EMBED_NULL)
    {
        s_on_wait();
    }
}

static int wake_wait_for_given(const WakeCtx *args)
{
    (void)args;
    return 0;
}

// a wait with a time runs it out
static int wake_wait_seen_for_given(const WakeCtx *args)
{
    s_now += args->milliseconds_u64;
    return 0;
}

// a far job run on this thread at once, as a thread of the servers runs it
static int later_given(const ServersRunCtx *args)
{
    args->run(&(ServersJobCfg){.job = args->job, .size = args->size});
    return 1;
}

static void walk_given(const SymbolsRootCfg *args)
{
    (void)args;
    s_walks += 1u;
}

// a text copied whole into a buffer of 64 bytes
static void text_kept(char *out, const char *text, unsigned long long size)
{
    const unsigned long long kept = (size < 63ULL) ? size : 63ULL;
    memor.cpy(&(MemoriaCfg){.dst = out, .src = text, .bytes = kept});
    out[kept] = '\0';
}

static int declarations_given(const SymbolsQueryMaxCfg *args)
{
    text_kept(s_far_query, args->query, CLI_UNITY_LENGTH(args->query));
    s_far_max = args->max;
    args->each(&(EachFoundCfg){.context = args->context,
                               .name = "main",
                               .name_length = 4ULL,
                               .type = "function",
                               .path = "src/a.c",
                               .text = "int main(void)",
                               .text_length = 14ULL,
                               .line = 0x01020304u});
    args->each(&(EachFoundCfg){.context = args->context,
                               .name = "x",
                               .name_length = 1ULL,
                               .type = EMBED_NULL,
                               .path = EMBED_NULL,
                               .text = "",
                               .text_length = 0ULL,
                               .line = 7u});
    return s_reading;
}

static int names_given(const SymbolsPathEachCfg *args)
{
    args->each(&(EachTextLengthCfg){.context = args->context, .text = "alpha", .length = 5ULL});
    args->each(&(EachTextLengthCfg){.context = args->context, .text = "beta", .length = 4ULL});
    return 1;
}

static int signature_given(const SymbolsPathTextSizeOutCfg *args)
{
    text_kept(s_far_state, args->state, CLI_UNITY_LENGTH(args->state));
    text_kept(s_far_text, args->text, args->size);
    s_far_line = args->line;
    s_far_col = args->col;
    if (!s_signature_found)
    {
        return 0;
    }
    memor.set(&(MemoriaCfg){.dst = args->store, .val = 0, .bytes = EMBED_SIZEOF(*args->store)});
    memor.cpy(&(MemoriaCfg){.dst = args->store->label, .src = "f(int a)", .bytes = 9u});
    memor.cpy(&(MemoriaCfg){.dst = args->store->doc, .src = "does f", .bytes = 7u});
    args->store->panel.length = 8ULL;
    args->store->panel.parameters = 1u;
    return 1;
}

// the guard of the pool as the tree gives it, read before the test's guard takes its name
static const MinimumSecurityGuard *pool_guard(void)
{
    return g_platform_guard;
}

// The test's guard: the pool's, which refuses a temporary cell of the remote owner once s_grants runs out. It also
// refuses a movable one where the case asks
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *const s_test_guard = &s_guard;

static void *temporary_counted(embed_word size, const CellOwner *owner)
{
    if ((owner == g_remote_owner) && (s_grants != ~0u))
    {
        if (s_grants == 0u)
        {
            return EMBED_NULL;
        }
        s_grants -= 1u;
    }
    return pool_guard()->temporary_buf_alloc(size, owner);
}

static const CarcerMovableEntry *movable_counted(embed_word size, const CellOwner *owner)
{
    return ((owner == g_remote_owner) && s_movable_refused) ? EMBED_NULL : pool_guard()->movable_buf_alloc(size, owner);
}

// the table of texts as the tree gives it, read before the test's takes its name
static const CellularumLaboroNs *cellul_given(void)
{
    return &cellul;
}

// The test's table of texts: the tree's, whose measure of a text keeps the most bytes that it may read while a case
// asks
static CellularumLaboroNs s_test_cellul;
static int s_caps_kept;
static embed_word s_cap_max;

static embed_word len_kept(const CatenaFinitaCfg *args)
{
    if (s_caps_kept && (args->cap > s_cap_max))
    {
        s_cap_max = args->cap;
    }
    return cellul_given()->len(args);
}

static const WakeNs s_test_wake = {.wake_all = wake_all_given,
                                   .wake_read = wake_read_given,
                                   .wake_wait_seen = wake_wait_seen_given,
                                   .wake_wait_for = wake_wait_for_given,
                                   .wake_wait_seen_for = wake_wait_seen_for_given};
static const ServersRunNs s_test_run = {.later = later_given};
static SymbolsRootNs s_test_root;
static const SymbolsQueryMaxNs s_test_query = {.tree_declarations_each = declarations_given};
static const SymbolsPathEachNs s_test_names = {.names_each = names_given};
static const SymbolsPathTextSizeOutNs s_test_signature = {.signature_read = signature_given};

// the source compiled here, with the test's link, clock, wakes, servers, far tree and guard
#define cli_remote_mode_sent mode_sent_given
#define cli_remote_mode_state mode_state_given
#define clock_milliseconds clock_given
#define cli_remote_far_queued far_queued_given
#define cli_remote_host_tree host_tree_given
#define wake_internal s_test_wake
#define servers_run_internal s_test_run
#define symbols_root s_test_root
#define symbols_query_max s_test_query
#define symbols_path_each s_test_names
#define symbols_path_text_size_out s_test_signature
#define g_platform_guard s_test_guard
#define cellul s_test_cellul
#include "ui/cli/src/remote/remote_symbols.c"
#undef cellul
#undef cli_remote_mode_sent
#undef cli_remote_mode_state
#undef clock_milliseconds
#undef cli_remote_far_queued
#undef cli_remote_host_tree
#undef wake_internal
#undef servers_run_internal
#undef symbols_root
#undef symbols_query_max
#undef symbols_path_each
#undef symbols_path_text_size_out
#undef g_platform_guard

// the declarations and names that the near end got, each a line of its own
static char s_got_text[1024];
static VerbaLinea s_got = {s_got_text, EMBED_SIZEOF(s_got_text), 0ULL};
// the store of a signature that the near end got
static SignatureStore s_store;
// the ask that a case holds in SYMBOLS_ASK_FILLING as the mode's thread does, and its number
static SymbolsAsk *s_held;
static embed_u32 s_held_number;

static void found_got(const EachFoundCfg *args)
{
    mmgr_line_put_n(&s_got, args->name, args->name_length);
    mmgr_line_put(&s_got, " ");
    mmgr_line_put(&s_got, args->type);
    mmgr_line_put(&s_got, " ");
    mmgr_line_put(&s_got, args->path);
    mmgr_line_put(&s_got, " ");
    mmgr_line_put_n(&s_got, args->text, args->text_length);
    mmgr_line_put(&s_got, " ");
    mmgr_line_hex(&s_got, args->line, 1u);
    mmgr_line_put(&s_got, "\n");
    (void)mmgr_line_finish(&s_got);
}

static void name_got(const EachTextLengthCfg *args)
{
    mmgr_line_put_n(&s_got, args->text, args->length);
    mmgr_line_put(&s_got, "\n");
    (void)mmgr_line_finish(&s_got);
}

// the declarations that the far tree finds for `query`: whether its first read still runs
static int declarations_asked(const char *query)
{
    return cli_remote_symbols_declarations(
        &(SymbolsQueryMaxCfg){.query = query, .max = 10u, .each = found_got, .context = EMBED_NULL});
}

// the names of the far tree's file `path`: 1 where an answer came
static int names_asked(const char *path)
{
    return cli_remote_symbols_names(&(SymbolsPathEachCfg){.path = path, .each = name_got, .context = EMBED_NULL});
}

// the signature at line 3 and column 9 of the far tree's file `path`, its text "f(", read in `state`
static int signature_asked(const char *state, SignatureStore *store)
{
    return cli_remote_symbols_signature(&(SymbolsPathTextSizeOutCfg){
        .path = "src/a.c", .text = "f(", .size = 2ULL, .state = state, .line = 3u, .col = 9u, .store = store});
}

// a message of `kind` with the number `number` and `size` bytes of `field` handed to the far end
static void far_handed(unsigned int kind, unsigned int number, const char *field, unsigned long long size)
{
    unsigned char message[64];
    message[0] = (unsigned char)kind;
    remote_number_put(&message[1], number, 4u);
    memor.cpy(&(MemoriaCfg){.dst = message + SYMBOLS_HEAD, .src = field, .bytes = size});
    s_far_size = 0ULL;
    cli_remote_symbols_far_taken(EMBED_NULL, message, SYMBOLS_HEAD + size);
}

// the ask that a message sent names taken out of SYMBOLS_ASK_WAITING, as the mode's thread takes it to fill
static void held_on_sent(const unsigned char *bytes, unsigned long long size)
{
    (void)size;
    s_held_number = (embed_u32)remote_number_read(&bytes[1], 4u);
    for (unsigned int at = 0u; at < SYMBOLS_ASKS_MAX; at += 1u)
    {
        if (symbols_ask_moved(&s_symbols.asks[at], s_held_number, SYMBOLS_ASK_WAITING, SYMBOLS_ASK_FILLING))
        {
            s_held = &s_symbols.asks[at];
        }
    }
}

// the answer that a case crafts, after its head, and its bytes
static unsigned char s_crafted[SYMBOLS_HEAD + 1u + EMBED_SIZEOF(SignatureStore)];
static unsigned long long s_crafted_size;

// the crafted answer taken for the ask that a message sent names, as the far end would answer it
static void crafted_on_sent(const unsigned char *bytes, unsigned long long size)
{
    (void)size;
    s_crafted[0] = (unsigned char)SYMBOLS_ANSWER;
    memor.cpy(&(MemoriaCfg){.dst = &s_crafted[1], .src = &bytes[1], .bytes = 4u});
    cli_remote_symbols_taken(s_crafted, SYMBOLS_HEAD + s_crafted_size);
}

// `size` bytes of `bytes` made the answer that the next ask gets
static void crafted(const char *bytes, unsigned long long size)
{
    memor.cpy(&(MemoriaCfg){.dst = s_crafted + SYMBOLS_HEAD, .src = bytes, .bytes = size});
    s_crafted_size = size;
    s_on_sent = crafted_on_sent;
}

// the ask that the case keeps given back to its wait, and an answer of one 0 byte for it taken
static void held_answered(void)
{
    unsigned char answer[SYMBOLS_HEAD + 1u];
    answer[0] = (unsigned char)SYMBOLS_ANSWER;
    remote_number_put(&answer[1], s_held_number, 4u);
    answer[SYMBOLS_HEAD] = 0u;
    symbols_ask_set(s_held, s_held_number, SYMBOLS_ASK_WAITING);
    cli_remote_symbols_taken(answer, EMBED_SIZEOF(answer));
}

void setUp(void)
{
    cli_unity_begun();
    s_sent = CLI_REMOTE_QUEUED;
    s_far_answers = 1;
    s_answer_passes = 1;
    s_state = CLI_REMOTE_UP;
    s_now = 1000ULL;
    s_on_sent = EMBED_NULL;
    s_on_wait = EMBED_NULL;
    s_far_size = 0ULL;
    s_woken = 0u;
    s_reading = 1;
    s_signature_found = 1;
    s_walks = 0u;
    s_far_query[0] = '\0';
    s_far_state[0] = '\0';
    s_far_text[0] = '\0';
    s_grants = ~0u;
    s_movable_refused = 0;
    s_guard = *pool_guard();
    s_guard.temporary_buf_alloc = temporary_counted;
    s_guard.movable_buf_alloc = movable_counted;
    s_test_root = symbols_root;
    s_test_cellul = *cellul_given();
    s_test_cellul.len = len_kept;
    s_caps_kept = 0;
    s_cap_max = 0u;
    s_test_root.tree_walk = walk_given;
    s_got.at = 0ULL;
    s_got_text[0] = '\0';
    s_held = EMBED_NULL;
}

void tearDown(void)
{
    cli_unity_pool_emptied();
}

void test_the_far_trees_declarations_come_back_whole_with_whether_its_read_still_runs(void)
{
    TEST_ASSERT_EQUAL_INT(1, declarations_asked("ma"));
    TEST_ASSERT_EQUAL_STRING("main function src/a.c int main(void) 1020304\nx    7\n", s_got_text);
    TEST_ASSERT_EQUAL_STRING("ma", s_far_query);
    TEST_ASSERT_EQUAL_UINT(10u, s_far_max);
    TEST_ASSERT_EQUAL_UINT(1u, s_walks);
    s_reading = 0;
    s_got.at = 0ULL;
    TEST_ASSERT_EQUAL_INT(0, declarations_asked("ma"));
    CLI_TEST_ASSERT_CONTAINS("main function", s_got_text);
}

void test_the_names_of_a_far_file_come_back_in_order(void)
{
    TEST_ASSERT_EQUAL_INT(1, names_asked("src/a.c"));
    TEST_ASSERT_EQUAL_STRING("alpha\nbeta\n", s_got_text);
    TEST_ASSERT_EQUAL_UINT(1u, s_walks);
}

void test_a_far_signature_comes_back_into_the_store_with_its_panel_pointing_into_it(void)
{
    TEST_ASSERT_EQUAL_INT(1, signature_asked(EMBED_NULL, &s_store));
    TEST_ASSERT_EQUAL_STRING("root", s_far_state);
    TEST_ASSERT_EQUAL_STRING("f(", s_far_text);
    TEST_ASSERT_EQUAL_UINT(3u, s_far_line);
    TEST_ASSERT_EQUAL_UINT(9u, s_far_col);
    TEST_ASSERT_EQUAL_STRING("f(int a)", s_store.label);
    TEST_ASSERT_EQUAL_PTR(s_store.label, s_store.panel.label);
    TEST_ASSERT_EQUAL_PTR(s_store.doc, s_store.panel.doc);
    TEST_ASSERT_EQUAL_PTR(s_store.parameter, s_store.panel.parameter);
    TEST_ASSERT_EQUAL_PTR(s_store.differs, s_store.panel.differs);
    TEST_ASSERT_EQUAL_INT(1, signature_asked("inner", &s_store));
    TEST_ASSERT_EQUAL_STRING("inner", s_far_state);
}

void test_a_far_signature_not_found_or_with_no_store_gives_nothing(void)
{
    TEST_ASSERT_EQUAL_INT(0, signature_asked(EMBED_NULL, EMBED_NULL));
    s_signature_found = 0;
    TEST_ASSERT_EQUAL_INT(0, signature_asked(EMBED_NULL, &s_store));
    s_grants = 0u;
    TEST_ASSERT_EQUAL_INT(0, signature_asked(EMBED_NULL, &s_store));
}

void test_an_ask_the_link_refuses_or_that_no_answer_meets_gives_nothing(void)
{
    s_sent = CLI_REMOTE_BUSY;
    TEST_ASSERT_EQUAL_INT(0, declarations_asked("ma"));
    TEST_ASSERT_EQUAL_INT(0, names_asked("src/a.c"));
    s_sent = CLI_REMOTE_QUEUED;
    s_far_answers = 0;
    TEST_ASSERT_EQUAL_INT(0, names_asked("src/a.c"));
    TEST_ASSERT_TRUE(s_now >= 1000ULL + CLI_REMOTE_SYMBOLS_WAIT_MS);
    s_state = CLI_REMOTE_JOINING;
    TEST_ASSERT_EQUAL_INT(0, names_asked("src/a.c"));
    s_state = CLI_REMOTE_HELD;
    TEST_ASSERT_EQUAL_INT(0, names_asked("src/a.c"));
    TEST_ASSERT_EQUAL_STRING("", s_got_text);
}

void test_an_ask_that_the_modes_thread_fills_as_the_link_goes_down_waits_for_its_answer(void)
{
    s_on_sent = held_on_sent;
    s_on_wait = held_answered;
    s_state = CLI_REMOTE_HELD;
    TEST_ASSERT_EQUAL_INT(0, declarations_asked("ma"));
    TEST_ASSERT_NOT_NULL(s_held);
    TEST_ASSERT_EQUAL_UINT(SYMBOLS_ASK_FREE, s_held->state);
}

void test_an_ask_with_no_free_place_or_no_cell_gives_nothing(void)
{
    for (unsigned int at = 0u; at < SYMBOLS_ASKS_MAX; at += 1u)
    {
        s_symbols.asks[at].state = SYMBOLS_ASK_TAKEN;
    }
    TEST_ASSERT_EQUAL_INT(0, names_asked("src/a.c"));
    for (unsigned int at = 0u; at < SYMBOLS_ASKS_MAX; at += 1u)
    {
        s_symbols.asks[at].state = SYMBOLS_ASK_FREE;
    }
    s_grants = 0u;
    TEST_ASSERT_EQUAL_INT(0, names_asked("src/a.c"));
    s_grants = 3u;
    TEST_ASSERT_EQUAL_INT(0, names_asked("src/a.c"));
    TEST_ASSERT_EQUAL_STRING("", s_got_text);
}

void test_an_answer_whose_last_text_has_no_end_stops_before_it(void)
{
    crafted("alpha\0be", 8ULL);
    TEST_ASSERT_EQUAL_INT(1, names_asked("src/a.c"));
    TEST_ASSERT_EQUAL_STRING("alpha\n", s_got_text);
}

void test_a_declaration_cut_after_any_of_its_fields_ends_the_answer(void)
{
    static const char s_whole[] = "\0\7\0\0\0n\0t\0p\0x\0";
    static const unsigned long long s_cuts[4] = {7ULL, 9ULL, 11ULL, 13ULL};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        static char s_answer[32];
        memor.cpy(&(MemoriaCfg){.dst = s_answer, .src = s_whole, .bytes = EMBED_SIZEOF(s_whole)});
        s_answer[s_cuts[at] - 1ULL] = 'z';
        crafted(s_answer, s_cuts[at]);
        TEST_ASSERT_EQUAL_INT(0, declarations_asked("ma"));
    }
    TEST_ASSERT_EQUAL_STRING("", s_got_text);
    crafted(s_whole, EMBED_SIZEOF(s_whole) - 1u);
    TEST_ASSERT_EQUAL_INT(0, declarations_asked("ma"));
    TEST_ASSERT_EQUAL_STRING("n t p x 7\n", s_got_text);
}

void test_a_signature_answer_of_its_size_that_says_none_or_that_the_link_refuses_gives_nothing(void)
{
    static char s_none[1u + EMBED_SIZEOF(SignatureStore)];
    crafted(s_none, EMBED_SIZEOF(s_none));
    TEST_ASSERT_EQUAL_INT(0, signature_asked(EMBED_NULL, &s_store));
    s_on_sent = EMBED_NULL;
    s_sent = CLI_REMOTE_BUSY;
    TEST_ASSERT_EQUAL_INT(0, signature_asked(EMBED_NULL, &s_store));
}

void test_the_numbers_of_the_asks_skip_0(void)
{
    s_symbols.last.value = 0xFFFFFFFFu;
    TEST_ASSERT_EQUAL_INT(1, names_asked("src/a.c"));
    TEST_ASSERT_EQUAL_UINT(1u, (unsigned int)remote_number_read(&s_far[1], 4u));
}

void test_an_answer_whose_cell_the_pool_refuses_comes_back_empty(void)
{
    s_movable_refused = 1;
    TEST_ASSERT_EQUAL_INT(0, declarations_asked("ma"));
    TEST_ASSERT_EQUAL_STRING("", s_got_text);
}

void test_a_message_that_is_no_answer_of_a_waiting_ask_is_passed_over(void)
{
    static const unsigned char s_short[2] = {SYMBOLS_ANSWER, 0u};
    static const unsigned char s_ask[SYMBOLS_HEAD] = {SYMBOLS_NAMES, 1u, 0u, 0u, 0u};
    static const unsigned char s_none[SYMBOLS_HEAD] = {SYMBOLS_ANSWER, 0u, 0u, 0u, 0u};
    static const unsigned char s_other[SYMBOLS_HEAD] = {SYMBOLS_ANSWER, 9u, 0u, 0u, 0u};
    cli_remote_symbols_taken(s_short, EMBED_SIZEOF(s_short));
    cli_remote_symbols_taken(s_ask, EMBED_SIZEOF(s_ask));
    cli_remote_symbols_taken(s_none, EMBED_SIZEOF(s_none));
    cli_remote_symbols_taken(s_other, EMBED_SIZEOF(s_other));
    TEST_ASSERT_EQUAL_UINT(0u, s_woken);
}

void test_the_end_of_the_mode_frees_each_answer_no_caller_took_and_wakes_the_asks(void)
{
    s_symbols.asks[3].cell = g_platform_guard->movable_buf_alloc(8u, g_remote_owner);
    s_symbols.asks[3].size = 8ULL;
    symbols_ask_set(&s_symbols.asks[3], 77u, SYMBOLS_ASK_CAME);
    symbols_ask_set(&s_symbols.asks[4], 78u, SYMBOLS_ASK_WAITING);
    cli_remote_symbols_ended();
    TEST_ASSERT_EQUAL_UINT(SYMBOLS_ASK_FREE, s_symbols.asks[3].state);
    TEST_ASSERT_NULL(s_symbols.asks[3].cell);
    TEST_ASSERT_EQUAL_UINT(SYMBOLS_ASK_WAITING, s_symbols.asks[4].state);
    TEST_ASSERT_EQUAL_UINT(1u, s_woken);
    symbols_ask_set(&s_symbols.asks[4], 0u, SYMBOLS_ASK_FREE);
}

void test_a_far_ask_too_short_or_of_no_kind_gets_an_answer_of_its_head(void)
{
    far_handed(SYMBOLS_DECLARATIONS, 5u, "\0\0", 2ULL);
    TEST_ASSERT_EQUAL_UINT64(SYMBOLS_HEAD, s_far_size);
    TEST_ASSERT_EQUAL_UINT(5u, (unsigned int)remote_number_read(&s_far[1], 4u));
    far_handed(SYMBOLS_SIGNATURE, 6u, "\0\0\0\0\0\0\0\0", 8ULL);
    TEST_ASSERT_EQUAL_UINT64(SYMBOLS_HEAD, s_far_size);
    far_handed(9u, 7u, "", 0ULL);
    TEST_ASSERT_EQUAL_UINT64(SYMBOLS_HEAD, s_far_size);
    TEST_ASSERT_EQUAL_UINT(0u, s_walks);
}

void test_a_far_signature_whose_fields_run_past_the_ask_is_not_found(void)
{
    far_handed(SYMBOLS_SIGNATURE, 8u, "\3\0\0\0\11\0\0\0p\0", 10ULL);
    TEST_ASSERT_EQUAL_UINT64(SYMBOLS_HEAD + 1ULL, s_far_size);
    TEST_ASSERT_EQUAL_UINT8(0u, s_far[SYMBOLS_HEAD]);
    s_caps_kept = 1;
    far_handed(SYMBOLS_SIGNATURE, 8u, "\3\0\0\0\11\0\0\0p", 9ULL);
    s_caps_kept = 0;
    TEST_ASSERT_EQUAL_UINT64(SYMBOLS_HEAD + 1ULL, s_far_size);
    TEST_ASSERT_EQUAL_UINT8(0u, s_far[SYMBOLS_HEAD]);
    // no measure of a field reads past the 9 bytes of the fields and the 0 after them
    TEST_ASSERT_TRUE(s_cap_max <= 10u);
}

void test_a_far_ask_whose_cells_the_pool_refuses_gets_no_answer(void)
{
    far_handed(SYMBOLS_NAMES, 5u, "a", 1ULL);
    TEST_ASSERT_NOT_EQUAL(0ULL, s_far_size);
    far_handed(SYMBOLS_NAMES, 5u, "", 0ULL);
    s_grants = 0u;
    far_handed(SYMBOLS_NAMES, 5u, "a\0", 2ULL);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_far_size);
    s_grants = 1u;
    far_handed(SYMBOLS_NAMES, 5u, "a\0", 2ULL);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_far_size);
    s_grants = 2u;
    far_handed(SYMBOLS_SIGNATURE, 5u, "\3\0\0\0\11\0\0\0p\0\0f(", 13ULL);
    TEST_ASSERT_EQUAL_UINT64(SYMBOLS_HEAD + 1ULL, s_far_size);
    s_far_size = 0ULL;
    cli_remote_symbols_far_taken(EMBED_NULL, (const unsigned char *)"\2", 1ULL);
    symbols_far_job(&(ServersJobCfg){.job = EMBED_NULL, .size = 1ULL});
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_far_size);
}
