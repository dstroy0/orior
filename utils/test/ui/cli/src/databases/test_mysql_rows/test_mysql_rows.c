// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_mysql_rows.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/databases/mysql_rows.c
#include "includes/text/json_tree/json_tree.h"
#include "includes/text/messages/messages.h"
#include "includes/text/text.h"
#include "ui/cli/src/databases/mysql_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// The packets that the test's server sends, each a span of s_wire, and the next to send
static unsigned char s_wire[1u << 20u];
static unsigned long long s_wire_used;
static unsigned long long s_from[4096];
static unsigned long long s_size[4096];
static unsigned int s_packets;
static unsigned int s_next;
// the writes the socket takes before it refuses one, ~0u for all; the bytes and writes that it took
static unsigned int s_writes_left;
static unsigned long long s_written;
static unsigned int s_writes;
// whether the test's connect for KILL QUERY reaches the server, and the closes of a connection
static int s_reached;
static unsigned int s_closes;
// the second connection that KILL QUERY takes
static CliMysql s_other;

// the next packet of the test's server, a failure past its last
static int packet_given(const CliMysqlFailureCtx *args)
{
    if (s_next >= s_packets)
    {
        cli_db_failure_set(&(CliDbWireCfg){.failure = args->failure, .message = "the server closed", .broken = 1});
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = args->mysql->packet, .src = s_wire + s_from[s_next], .bytes = s_size[s_next]});
    args->mysql->size = s_size[s_next];
    s_next += 1u;
    return 1;
}

static int send_given(const CliMysqlFailureCtx *args)
{
    (void)args;
    return 1;
}

static int socket_write_given(const BytesSizeCtx *args)
{
    if (s_writes_left == 0u)
    {
        return 0;
    }
    s_writes_left -= (s_writes_left != ~0u) ? 1u : 0u;
    s_written += args->size;
    s_writes += 1u;
    return 1;
}

static CliMysql *connect_given(const CliMysqlHostCfg *args)
{
    if (!s_reached)
    {
        cli_db_failure_set(&(CliDbWireCfg){.failure = args->failure, .message = "no route"});
        return EMBED_NULL;
    }
    return &s_other;
}

static void close_given(const CliMysqlFailureSqlCfg *args)
{
    (void)args;
    s_closes += 1u;
}

static const CliMysqlFailureNsTable s_test_failure_internal = {
    .packet = packet_given, .send = send_given, .failure_get = cli_mysql_failure_get};
static const BytesSizeNs s_test_bytes = {.socket_write = socket_write_given};
static const CliMysqlHostNs s_test_host = {.connect = connect_given};
static const CliMysqlFailureSqlNs s_test_failure_sql = {
    .close = close_given, .start = cli_mysql_start, .finish = cli_mysql_finish, .all = cli_mysql_all};

// the source compiled here, with the test's server, socket, connect and close
#define cli_mysql_failure_internal s_test_failure_internal
#define bytes_size_internal s_test_bytes
#define cli_mysql_host s_test_host
#define cli_mysql_failure_sql s_test_failure_sql
#include "ui/cli/src/databases/mysql_rows.c"
#undef cli_mysql_failure_internal
#undef bytes_size_internal
#undef cli_mysql_host
#undef cli_mysql_failure_sql

// the connection of the cases, its failure, and the rows that a case reads
static CliMysql s_mysql;
static CliDbFailure s_failure;
static char s_rows[4096];
static VerbaLinea s_row_line = {s_rows, EMBED_SIZEOF(s_rows), 0ULL};
// the rows a case takes before it stops, ~0u for all
static unsigned int s_rows_left;

// The packet that the case builds, and the bytes it holds
static unsigned char s_built[1u << 16u];
static unsigned long long s_built_size;

// a byte after the packet that the case builds
static void put_byte(unsigned int byte)
{
    // Explicit cast takes the low byte of the value, which the wire carries
    s_built[s_built_size] = (unsigned char)byte;
    s_built_size += 1ULL;
}

// a length-encoded number after the packet
static void put_lenenc(unsigned long long value)
{
    if (value < 251ULL)
    {
        put_byte((unsigned int)value);
        return;
    }
    put_byte(0xfcu);
    put_byte((unsigned int)(value & 0xffu));
    put_byte((unsigned int)((value >> 8u) & 0xffu));
}

// a length-encoded string after the packet
static void put_text(const char *text)
{
    const unsigned long long length = CLI_UNITY_LENGTH(text);
    put_lenenc(length);
    memor.cpy(&(MemoriaCfg){.dst = s_built + s_built_size, .src = text, .bytes = length});
    s_built_size += length;
}

// the packet that the case built sent by the test's server, and a new one begun
static void sent(void)
{
    memor.cpy(&(MemoriaCfg){.dst = s_wire + s_wire_used, .src = s_built, .bytes = s_built_size});
    s_from[s_packets] = s_wire_used;
    s_size[s_packets] = s_built_size;
    s_wire_used += s_built_size;
    s_packets += 1u;
    s_built_size = 0ULL;
}

// an OK packet of `affected` and `inserted` rows, the status, the warnings and the text `info`
static void ok_sent(unsigned long long affected, unsigned long long inserted, unsigned int status,
                    unsigned int warnings, const char *info)
{
    put_byte(0x00u);
    put_lenenc(affected);
    put_lenenc(inserted);
    put_byte(status & 0xffu);
    put_byte(status >> 8u);
    put_byte(warnings & 0xffu);
    put_byte(warnings >> 8u);
    memor.cpy(&(MemoriaCfg){.dst = s_built + s_built_size, .src = info, .bytes = CLI_UNITY_LENGTH(info)});
    s_built_size += CLI_UNITY_LENGTH(info);
    sent();
}

// an EOF packet of the warnings and the status
static void eof_sent(unsigned int warnings, unsigned int status)
{
    put_byte(0xfeu);
    put_byte(warnings & 0xffu);
    put_byte(warnings >> 8u);
    put_byte(status & 0xffu);
    put_byte(status >> 8u);
    sent();
}

// an error packet of the server's code 1064 and the message `message`
static void error_sent(const char *message)
{
    put_byte(0xffu);
    put_byte(0x28u);
    put_byte(0x04u);
    memor.cpy(&(MemoriaCfg){.dst = s_built + s_built_size, .src = "#42000", .bytes = 6u});
    s_built_size += 6ULL;
    memor.cpy(&(MemoriaCfg){.dst = s_built + s_built_size, .src = message, .bytes = CLI_UNITY_LENGTH(message)});
    s_built_size += CLI_UNITY_LENGTH(message);
    sent();
}

// the head of a result of `count` columns, then each column's definition: its name, its character set and its type
static void columns_sent(unsigned int count, const char *const *names, const unsigned int *charsets,
                         const unsigned int *types)
{
    put_lenenc(count);
    sent();
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        put_text("def");
        put_text("db");
        put_text("t");
        put_text("t");
        put_text(names[at]);
        put_text(names[at]);
        put_byte(0x0cu);
        put_byte(charsets[at] & 0xffu);
        put_byte(charsets[at] >> 8u);
        put_byte(0u);
        put_byte(1u);
        put_byte(0u);
        put_byte(0u);
        put_byte(types[at]);
        put_byte(0u);
        put_byte(0u);
        put_byte(0u);
        put_byte(0u);
        put_byte(0u);
        sent();
    }
}

// each row as its values joined by `,`, EMBED_NULL as \N, after a `|`
static int row_kept(const CliDbRowCfg *args)
{
    mmgr_line_ch(&s_row_line, '|');
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        mmgr_line_put(&s_row_line, (at > 0u) ? "," : "");
        if (args->values[at].null)
        {
            mmgr_line_put(&s_row_line, "\\N");
        }
        else
        {
            mmgr_line_put_n(&s_row_line, args->values[at].text, args->values[at].size);
        }
    }
    (void)mmgr_line_finish(&s_row_line);
    if (s_rows_left == 0u)
    {
        return 0;
    }
    s_rows_left -= (s_rows_left != ~0u) ? 1u : 0u;
    return 1;
}

// the statement `sql` started
static int started(const char *sql)
{
    return cli_mysql_start(&(CliMysqlFailureSqlCfg){
        .failure = &s_failure, .mysql_out = &s_mysql, .sql = sql, .size = CLI_UNITY_LENGTH(sql)});
}

// `count` rows read, whether they reached the end into `done`, the tag into `tag`
static int rows_read(unsigned long long count, int *done, char *tag)
{
    return cli_mysql_rows(&(CliMysqlFailureCfg){.failure = &s_failure,
                                                .mysql_out = &s_mysql,
                                                .count = count,
                                                .each_row = row_kept,
                                                .context = EMBED_NULL,
                                                .done = done,
                                                .tag = tag});
}

void setUp(void)
{
    cli_unity_begun();
    memor.set(&(MemoriaCfg){.dst = &s_mysql, .val = 0, .bytes = EMBED_SIZEOF(s_mysql)});
    memor.set(&(MemoriaCfg){.dst = &s_other, .val = 0, .bytes = EMBED_SIZEOF(s_other)});
    memor.set(&(MemoriaCfg){.dst = &s_failure, .val = 0, .bytes = EMBED_SIZEOF(s_failure)});
    s_wire_used = 0ULL;
    s_packets = 0u;
    s_next = 0u;
    s_built_size = 0ULL;
    s_writes_left = ~0u;
    s_written = 0ULL;
    s_writes = 0u;
    s_reached = 1;
    s_closes = 0u;
    s_row_line.at = 0ULL;
    s_rows[0] = '\0';
    s_rows_left = ~0u;
}

void tearDown(void)
{
}

void test_a_statement_that_changed_rows_is_tagged_with_its_counts_status_and_warnings(void)
{
    ok_sent(3ULL, 0ULL, CLI_MYSQL_IN_TRANSACTION, 2u, "  Rows matched: 3  \n");
    TEST_ASSERT_TRUE(started("UPDATE t SET a = 1"));
    TEST_ASSERT_FALSE(s_mysql.head.rows);
    CLI_TEST_ASSERT_CONTAINS("3", s_mysql.head.tag);
    CLI_TEST_ASSERT_CONTAINS(": Rows matched: 3", s_mysql.head.tag);
    TEST_ASSERT_TRUE(cli_mysql_in_transaction(&(CliMysqlCancelCfg){.mysql = &s_mysql}));
    TEST_ASSERT_EQUAL_UINT(2u, cli_mysql_warnings(&(CliMysqlCancelCfg){.mysql = &s_mysql}));
    TEST_ASSERT_EQUAL_UINT64(5ULL + 18ULL, s_written);
}

void test_a_statement_that_inserted_names_its_insert_id(void)
{
    ok_sent(1ULL, 300ULL, 0u, 0u, "");
    TEST_ASSERT_TRUE(started("INSERT INTO t VALUES (1)"));
    CLI_TEST_ASSERT_CONTAINS("300", s_mysql.head.tag);
    ok_sent(2ULL, 7ULL, 0u, 0u, "   ");
    TEST_ASSERT_TRUE(started("INSERT INTO t VALUES (1), (2)"));
    CLI_TEST_ASSERT_CONTAINS("7", s_mysql.head.tag);
    TEST_ASSERT_FALSE(cli_mysql_in_transaction(&(CliMysqlCancelCfg){.mysql = &s_mysql}));
}

void test_an_ok_packet_cut_short_reads_what_it_holds(void)
{
    put_byte(0x00u);
    sent();
    TEST_ASSERT_TRUE(started("DO 1"));
    put_byte(0x00u);
    put_byte(0x01u);
    put_byte(0x00u);
    put_byte(0x01u);
    put_byte(0x00u);
    put_byte(0x02u);
    sent();
    TEST_ASSERT_TRUE(started("DO 1"));
    TEST_ASSERT_EQUAL_UINT(2u, cli_mysql_warnings(&(CliMysqlCancelCfg){.mysql = &s_mysql}));
    put_byte(0x00u);
    put_byte(0xfbu);
    put_byte(0xfbu);
    sent();
    TEST_ASSERT_TRUE(started("DO 1"));
}

void test_a_statement_the_server_refuses_gives_its_failure(void)
{
    error_sent("You have an error in your SQL syntax");
    TEST_ASSERT_FALSE(started("SELEC 1"));
    CLI_TEST_ASSERT_CONTAINS("syntax", s_failure.message);
}

void test_a_server_that_asks_for_a_local_file_gets_none(void)
{
    put_byte(0xfbu);
    put_text("/etc/passwd");
    sent();
    ok_sent(0ULL, 0ULL, 0u, 0u, "");
    TEST_ASSERT_FALSE(started("LOAD DATA LOCAL INFILE 'x' INTO TABLE t"));
    TEST_ASSERT_EQUAL_STRING(command_line_message("mysql-rows.impero-sends-no-file"), s_failure.message);
}

void test_a_statement_whose_answer_does_not_come_fails(void)
{
    TEST_ASSERT_FALSE(started("SELECT 1"));
    TEST_ASSERT_TRUE(s_failure.broken);
}

void test_a_statement_that_cannot_be_written_breaks_the_connection(void)
{
    s_writes_left = 1u;
    TEST_ASSERT_FALSE(started("SELECT 1"));
    TEST_ASSERT_TRUE(s_failure.broken);
}

void test_a_statement_whose_head_cannot_be_written_sends_none_of_its_text(void)
{
    s_writes_left = 0u;
    TEST_ASSERT_FALSE(started("SELECT 1"));
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_written);
    TEST_ASSERT_TRUE(s_failure.broken);
}

void test_a_statement_of_16_mib_goes_in_two_packets_and_an_empty_one(void)
{
    static char s_sql[0xfffffeu + 1u];
    memor.set(&(MemoriaCfg){.dst = s_sql, .val = ' ', .bytes = EMBED_SIZEOF(s_sql) - 1u});
    s_sql[EMBED_SIZEOF(s_sql) - 1u] = '\0';
    ok_sent(0ULL, 0ULL, 0u, 0u, "");
    TEST_ASSERT_TRUE(started(s_sql));
    TEST_ASSERT_EQUAL_UINT(3u, s_writes);
    TEST_ASSERT_EQUAL_UINT64(5ULL + 0xfffffeULL + 4ULL, s_written);
}

void test_a_result_names_and_types_its_columns(void)
{
    static const char *const s_names[8] = {"id", "name", "photo", "hash", "flags", "shape", "odd", "price"};
    static const unsigned int s_charsets[8] = {63u, 33u, 63u, 63u, 63u, 63u, 33u, 63u};
    static const unsigned int s_types[8] = {3u, 253u, 252u, 254u, 16u, 255u, 200u, 246u};
    columns_sent(8u, s_names, s_charsets, s_types);
    eof_sent(1u, 0u);
    TEST_ASSERT_TRUE(started("SELECT * FROM t"));
    TEST_ASSERT_TRUE(s_mysql.head.rows);
    TEST_ASSERT_EQUAL_UINT(8u, s_mysql.head.column_count);
    TEST_ASSERT_EQUAL_STRING("id", s_mysql.head.columns[0].name);
    TEST_ASSERT_EQUAL_STRING("int", s_mysql.head.columns[0].type);
    TEST_ASSERT_TRUE(s_mysql.head.columns[0].numeric);
    TEST_ASSERT_EQUAL_STRING("varchar", s_mysql.head.columns[1].type);
    TEST_ASSERT_FALSE(s_mysql.head.columns[1].numeric);
    TEST_ASSERT_EQUAL_STRING("blob", s_mysql.head.columns[2].type);
    TEST_ASSERT_EQUAL_STRING("binary", s_mysql.head.columns[3].type);
    TEST_ASSERT_EQUAL_STRING("bit", s_mysql.head.columns[4].type);
    TEST_ASSERT_EQUAL_STRING("geometry", s_mysql.head.columns[5].type);
    TEST_ASSERT_EQUAL_STRING("type 200", s_mysql.head.columns[6].type);
    TEST_ASSERT_TRUE(s_mysql.head.columns[7].numeric);
    TEST_ASSERT_EQUAL_UINT(1u, cli_mysql_warnings(&(CliMysqlCancelCfg){.mysql = &s_mysql}));
}

void test_each_numeric_type_reads_as_numeric(void)
{
    static const char *const s_names[9] = {"a", "b", "c", "d", "e", "f", "g", "h", "i"};
    static const unsigned int s_charsets[9] = {63u, 63u, 63u, 63u, 63u, 63u, 63u, 63u, 63u};
    static const unsigned int s_types[9] = {0u, 1u, 2u, 4u, 5u, 8u, 9u, 13u, 7u};
    columns_sent(9u, s_names, s_charsets, s_types);
    eof_sent(0u, 0u);
    TEST_ASSERT_TRUE(started("SELECT 1"));
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        TEST_ASSERT_TRUE(s_mysql.head.columns[at].numeric);
    }
    TEST_ASSERT_FALSE(s_mysql.head.columns[8].numeric);
}

void test_a_column_definition_cut_short_reads_as_a_varchar_with_no_name(void)
{
    put_lenenc(1u);
    sent();
    put_text("def");
    sent();
    eof_sent(0u, 0u);
    TEST_ASSERT_TRUE(started("SELECT 1"));
    TEST_ASSERT_EQUAL_STRING("", s_mysql.head.columns[0].name);
    TEST_ASSERT_EQUAL_STRING("varchar", s_mysql.head.columns[0].type);
}

void test_a_result_whose_columns_do_not_all_come_fails(void)
{
    put_lenenc(2u);
    sent();
    TEST_ASSERT_FALSE(started("SELECT a, b FROM t"));
    s_next = 0u;
    s_packets = 0u;
    s_wire_used = 0ULL;
    static const char *const s_names[1] = {"a"};
    static const unsigned int s_charsets[1] = {33u};
    static const unsigned int s_types[1] = {253u};
    columns_sent(1u, s_names, s_charsets, s_types);
    s_mysql.read_state = 0;
    TEST_ASSERT_FALSE(started("SELECT a FROM t"));
}

void test_a_result_with_no_eof_after_its_columns_reads_its_rows(void)
{
    static const char *const s_names[1] = {"a"};
    static const unsigned int s_charsets[1] = {33u};
    static const unsigned int s_types[1] = {253u};
    columns_sent(1u, s_names, s_charsets, s_types);
    put_text("x");
    sent();
    put_text("y");
    sent();
    eof_sent(0u, 0u);
    int done = 0;
    char tag[CLI_DB_TAG];
    TEST_ASSERT_TRUE(started("SELECT a FROM t"));
    TEST_ASSERT_TRUE(rows_read(10ULL, &done, tag));
    TEST_ASSERT_TRUE(done);
    TEST_ASSERT_EQUAL_STRING("|y", s_rows);
}

void test_an_empty_first_packet_reads_as_rows_of_no_column(void)
{
    sent();
    eof_sent(0u, 0u);
    TEST_ASSERT_TRUE(started("SELECT"));
    TEST_ASSERT_TRUE(s_mysql.head.rows);
    TEST_ASSERT_EQUAL_UINT(0u, s_mysql.head.column_count);
}

void test_rows_are_read_with_null_text_and_binary_values(void)
{
    static const char *const s_names[6] = {"n", "t", "b", "v", "bits", "cut"};
    static const unsigned int s_charsets[6] = {33u, 33u, 63u, 63u, 63u, 33u};
    static const unsigned int s_types[6] = {253u, 253u, 252u, 253u, 16u, 253u};
    columns_sent(6u, s_names, s_charsets, s_types);
    eof_sent(0u, 0u);
    put_byte(0xfbu);
    put_text("hi");
    put_lenenc(2u);
    put_byte(0xffu);
    put_byte(0x01u);
    put_text("ok");
    put_lenenc(1u);
    put_byte(0x05u);
    put_byte(0xfcu);
    sent();
    eof_sent(0u, 0u);
    int done = 0;
    char tag[CLI_DB_TAG];
    TEST_ASSERT_TRUE(started("SELECT * FROM t"));
    TEST_ASSERT_TRUE(rows_read(10ULL, &done, tag));
    TEST_ASSERT_TRUE(done);
    TEST_ASSERT_EQUAL_STRING("|\\N,hi,0xFF01,ok,0x05,", s_rows);
    CLI_TEST_ASSERT_CONTAINS("1", tag);
}

void test_a_long_binary_value_shows_its_first_256_bytes_and_its_length(void)
{
    static const char *const s_names[1] = {"b"};
    static const unsigned int s_charsets[1] = {63u};
    static const unsigned int s_types[1] = {252u};
    columns_sent(1u, s_names, s_charsets, s_types);
    eof_sent(0u, 0u);
    put_lenenc(300u);
    for (unsigned int at = 0u; at < 300u; at += 1u)
    {
        put_byte(0xffu);
    }
    sent();
    eof_sent(0u, 0u);
    int done = 0;
    char tag[CLI_DB_TAG];
    TEST_ASSERT_TRUE(started("SELECT b FROM t"));
    TEST_ASSERT_TRUE(rows_read(10ULL, &done, tag));
    CLI_TEST_ASSERT_CONTAINS("FF\xE2\x80\xA6 (300 bytes)", s_rows);
}

void test_rows_read_up_to_the_count_or_until_the_reader_stops(void)
{
    static const char *const s_names[1] = {"a"};
    static const unsigned int s_charsets[1] = {33u};
    static const unsigned int s_types[1] = {253u};
    columns_sent(1u, s_names, s_charsets, s_types);
    eof_sent(0u, 0u);
    put_text("1");
    sent();
    put_text("2");
    sent();
    put_text("3");
    sent();
    eof_sent(0u, 0u);
    int done = 0;
    char tag[CLI_DB_TAG];
    TEST_ASSERT_TRUE(started("SELECT a FROM t"));
    TEST_ASSERT_TRUE(rows_read(1ULL, &done, tag));
    TEST_ASSERT_FALSE(done);
    s_rows_left = 0u;
    TEST_ASSERT_TRUE(rows_read(10ULL, &done, tag));
    TEST_ASSERT_FALSE(done);
    s_rows_left = ~0u;
    TEST_ASSERT_TRUE(rows_read(10ULL, &done, tag));
    TEST_ASSERT_TRUE(done);
    TEST_ASSERT_EQUAL_STRING("|1|2|3", s_rows);
    TEST_ASSERT_TRUE(rows_read(10ULL, &done, tag));
    TEST_ASSERT_TRUE(done);
}

void test_rows_that_end_in_a_failure_or_a_broken_connection_fail(void)
{
    static const char *const s_names[1] = {"a"};
    static const unsigned int s_charsets[1] = {33u};
    static const unsigned int s_types[1] = {253u};
    columns_sent(1u, s_names, s_charsets, s_types);
    eof_sent(0u, 0u);
    error_sent("Query execution was interrupted");
    int done = 0;
    char tag[CLI_DB_TAG];
    TEST_ASSERT_TRUE(started("SELECT a FROM t"));
    TEST_ASSERT_FALSE(rows_read(10ULL, &done, tag));
    CLI_TEST_ASSERT_CONTAINS("interrupted", s_failure.message);
    s_mysql.read_state = 1;
    TEST_ASSERT_FALSE(rows_read(10ULL, &done, tag));
}

void test_a_procedures_results_after_its_first_are_read_past(void)
{
    static const char *const s_names[1] = {"a"};
    static const unsigned int s_charsets[1] = {33u};
    static const unsigned int s_types[1] = {253u};
    columns_sent(1u, s_names, s_charsets, s_types);
    eof_sent(0u, 0u);
    put_text("1");
    sent();
    eof_sent(0u, CLI_MYSQL_MORE_RESULTS);
    columns_sent(1u, s_names, s_charsets, s_types);
    eof_sent(0u, 0u);
    put_text("2");
    sent();
    eof_sent(0u, CLI_MYSQL_MORE_RESULTS);
    ok_sent(0ULL, 0ULL, 0u, 0u, "");
    int done = 0;
    char tag[CLI_DB_TAG];
    TEST_ASSERT_TRUE(started("CALL p()"));
    TEST_ASSERT_TRUE(rows_read(10ULL, &done, tag));
    TEST_ASSERT_TRUE(done);
    TEST_ASSERT_EQUAL_STRING("|1", s_rows);
    TEST_ASSERT_EQUAL_UINT(s_packets, s_next);
}

void test_a_procedure_whose_later_result_fails_fails(void)
{
    ok_sent(0ULL, 0ULL, CLI_MYSQL_MORE_RESULTS, 0u, "");
    error_sent("Unknown column");
    TEST_ASSERT_FALSE(started("CALL p()"));
    s_next = 0u;
    s_packets = 0u;
    s_wire_used = 0ULL;
    static const char *const s_names[1] = {"a"};
    static const unsigned int s_charsets[1] = {33u};
    static const unsigned int s_types[1] = {253u};
    columns_sent(1u, s_names, s_charsets, s_types);
    eof_sent(0u, 0u);
    eof_sent(0u, CLI_MYSQL_MORE_RESULTS);
    error_sent("Unknown column");
    int done = 0;
    char tag[CLI_DB_TAG];
    TEST_ASSERT_TRUE(started("CALL p()"));
    TEST_ASSERT_FALSE(rows_read(10ULL, &done, tag));
}

void test_a_procedure_whose_later_rows_break_fails(void)
{
    static const char *const s_names[1] = {"a"};
    static const unsigned int s_charsets[1] = {33u};
    static const unsigned int s_types[1] = {253u};
    ok_sent(0ULL, 0ULL, CLI_MYSQL_MORE_RESULTS, 0u, "");
    columns_sent(1u, s_names, s_charsets, s_types);
    eof_sent(0u, 0u);
    TEST_ASSERT_FALSE(started("CALL p()"));
}

void test_a_statement_started_while_rows_remain_reads_them_past_first(void)
{
    static const char *const s_names[1] = {"a"};
    static const unsigned int s_charsets[1] = {33u};
    static const unsigned int s_types[1] = {253u};
    columns_sent(1u, s_names, s_charsets, s_types);
    eof_sent(0u, 0u);
    put_text("1");
    sent();
    eof_sent(0u, 0u);
    ok_sent(1ULL, 0ULL, 0u, 0u, "");
    TEST_ASSERT_TRUE(started("SELECT a FROM t"));
    TEST_ASSERT_TRUE(started("DELETE FROM t"));
    TEST_ASSERT_EQUAL_UINT(s_packets, s_next);
    columns_sent(1u, s_names, s_charsets, s_types);
    eof_sent(0u, 0u);
    TEST_ASSERT_TRUE(started("SELECT a FROM t"));
    TEST_ASSERT_FALSE(started("DELETE FROM t"));
}

void test_all_reads_a_statements_every_row(void)
{
    static const char *const s_names[1] = {"a"};
    static const unsigned int s_charsets[1] = {33u};
    static const unsigned int s_types[1] = {253u};
    columns_sent(1u, s_names, s_charsets, s_types);
    eof_sent(0u, 0u);
    put_text("1");
    sent();
    eof_sent(0u, 0u);
    ok_sent(0ULL, 0ULL, 0u, 0u, "");
    const CliMysqlFailureSqlCfg all = {
        .failure = &s_failure, .mysql_out = &s_mysql, .sql = "SELECT a FROM t", .size = 15ULL, .each_row = row_kept};
    TEST_ASSERT_TRUE(cli_mysql_all(&all));
    TEST_ASSERT_EQUAL_STRING("|1", s_rows);
    TEST_ASSERT_TRUE(cli_mysql_all(&all));
    TEST_ASSERT_FALSE(cli_mysql_all(&all));
    s_next = 0u;
    s_packets = 0u;
    s_wire_used = 0ULL;
    columns_sent(1u, s_names, s_charsets, s_types);
    eof_sent(0u, 0u);
    TEST_ASSERT_FALSE(cli_mysql_all(&all));
}

void test_the_connections_facts_read_as_they_are(void)
{
    CliMysqlCancel cancel;
    s_mysql.sealed = 1;
    s_mysql.cancel.id = 42u;
    memor.cpy(&(MemoriaCfg){.dst = s_mysql.version, .src = "8.4.0", .bytes = 6u});
    TEST_ASSERT_TRUE(cli_mysql_seal(&(CliMysqlCancelCfg){.mysql = &s_mysql}));
    TEST_ASSERT_EQUAL_STRING("8.4.0", cli_mysql_version(&(CliMysqlCancelCfg){.mysql = &s_mysql}));
    TEST_ASSERT_EQUAL_PTR(&s_mysql.head, cli_mysql_head(&(CliMysqlCancelCfg){.mysql = &s_mysql}));
    cli_mysql_canceller(&(CliMysqlCancelCfg){.mysql = &s_mysql, .cancel = &cancel});
    TEST_ASSERT_EQUAL_UINT(42u, cancel.id);
}

void test_a_kill_query_on_a_connection_of_its_own_stops_the_statement(void)
{
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const CliMysqlCancel cancel = {.host = "db", .port = 3306u, .user = "u", .password = "p", .id = 9u};
    ok_sent(0ULL, 0ULL, 0u, 0u, "");
    TEST_ASSERT_TRUE(cli_mysql_cancel_send(&(CliMysqlCfg){.cancel_read = &cancel, .err_msg = &err_msg}));
    TEST_ASSERT_EQUAL_UINT(1u, s_closes);
    TEST_ASSERT_EQUAL_UINT64(5ULL + 12ULL, s_written);
}

void test_a_kill_query_that_cannot_connect_or_is_refused_says_why(void)
{
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const CliMysqlCancel cancel = {.host = "db", .port = 3306u, .user = "u", .password = "p", .id = 9u};
    s_reached = 0;
    TEST_ASSERT_FALSE(cli_mysql_cancel_send(&(CliMysqlCfg){.cancel_read = &cancel, .err_msg = &err_msg}));
    (void)mmgr_line_finish(&err_msg);
    CLI_TEST_ASSERT_CONTAINS("no route", why);
    s_reached = 1;
    err_msg.at = 0ULL;
    error_sent("Unknown thread id: 9");
    TEST_ASSERT_FALSE(cli_mysql_cancel_send(&(CliMysqlCfg){.cancel_read = &cancel, .err_msg = &err_msg}));
    (void)mmgr_line_finish(&err_msg);
    CLI_TEST_ASSERT_CONTAINS("Unknown thread id", why);
    TEST_ASSERT_EQUAL_UINT(1u, s_closes);
}

void test_a_type_past_a_byte_has_no_name_and_old_varchar_is_text(void)
{
    int numeric = 1;
    TEST_ASSERT_EQUAL_STRING("", EMBED_CALL(rows_type_name, MysqlRowsCtx, .code = 300u, .numeric = &numeric));
    TEST_ASSERT_FALSE(numeric);
    static const char *const s_names[2] = {"v", "w"};
    static const unsigned int s_charsets[2] = {63u, 33u};
    static const unsigned int s_types[2] = {15u, 15u};
    columns_sent(2u, s_names, s_charsets, s_types);
    put_byte(0xfeu);
    sent();
    TEST_ASSERT_TRUE(started("SELECT v, w FROM t"));
    TEST_ASSERT_EQUAL_STRING("binary", s_mysql.head.columns[0].type);
    TEST_ASSERT_EQUAL_STRING("varchar", s_mysql.head.columns[1].type);
}

void test_eof_packets_cut_short_read_what_they_hold(void)
{
    static const char *const s_names[1] = {"a"};
    static const unsigned int s_charsets[1] = {33u};
    static const unsigned int s_types[1] = {253u};
    columns_sent(1u, s_names, s_charsets, s_types);
    put_byte(0xfeu);
    put_byte(0x03u);
    put_byte(0x00u);
    sent();
    TEST_ASSERT_TRUE(started("SELECT a FROM t"));
    TEST_ASSERT_EQUAL_UINT(3u, cli_mysql_warnings(&(CliMysqlCancelCfg){.mysql = &s_mysql}));
    put_byte(0xfeu);
    put_byte(0x01u);
    put_byte(0x00u);
    put_byte(0x01u);
    sent();
    int done = 0;
    char tag[CLI_DB_TAG];
    TEST_ASSERT_TRUE(rows_read(10ULL, &done, tag));
    TEST_ASSERT_TRUE(cli_mysql_in_transaction(&(CliMysqlCancelCfg){.mysql = &s_mysql}));
}

void test_an_empty_packet_after_the_columns_is_no_eof(void)
{
    static const char *const s_names[1] = {"a"};
    static const unsigned int s_charsets[1] = {33u};
    static const unsigned int s_types[1] = {253u};
    columns_sent(1u, s_names, s_charsets, s_types);
    sent();
    TEST_ASSERT_TRUE(started("SELECT a FROM t"));
    TEST_ASSERT_EQUAL_UINT(1u, s_mysql.head.column_count);
}

void test_columns_past_the_max_are_read_past(void)
{
    put_lenenc(CLI_DB_COLUMNS + 1u);
    sent();
    for (unsigned int at = 0u; at <= CLI_DB_COLUMNS; at += 1u)
    {
        put_text("c");
        sent();
    }
    eof_sent(0u, 0u);
    TEST_ASSERT_TRUE(started("SELECT * FROM wide"));
    TEST_ASSERT_EQUAL_UINT(CLI_DB_COLUMNS, s_mysql.head.column_count);
    TEST_ASSERT_EQUAL_UINT(s_packets, s_next);
}

void test_a_statement_past_16_mib_goes_on_in_a_second_packet(void)
{
    static char s_sql[0xffffffu + 11u];
    memor.set(&(MemoriaCfg){.dst = s_sql, .val = ' ', .bytes = EMBED_SIZEOF(s_sql) - 1u});
    s_sql[EMBED_SIZEOF(s_sql) - 1u] = '\0';
    ok_sent(0ULL, 0ULL, 0u, 0u, "");
    TEST_ASSERT_TRUE(started(s_sql));
    TEST_ASSERT_EQUAL_UINT(4u, s_writes);
    TEST_ASSERT_EQUAL_UINT64(5ULL + 4ULL + EMBED_SIZEOF(s_sql) - 1ULL, s_written);
}

void test_a_hex_value_past_the_connections_capacity_is_none(void)
{
    static const unsigned char s_bytes[4] = {1u, 2u, 3u, 4u};
    unsigned long long used = CLI_MYSQL_HEX - 4ULL;
    unsigned long long length = 0ULL;
    TEST_ASSERT_NULL(EMBED_CALL(rows_hex, MysqlRowsCtx, .mysql = &s_mysql, .used = &used, .bytes = s_bytes,
                                .size = 4ULL, .length = &length));
    TEST_ASSERT_EQUAL_UINT64(CLI_MYSQL_HEX - 4ULL, used);
}

void test_rows_cut_short_empty_or_of_numbers_in_the_binary_set_read_as_they_are(void)
{
    static const char *const s_names[2] = {"n", "s"};
    static const unsigned int s_charsets[2] = {63u, 33u};
    static const unsigned int s_types[2] = {3u, 253u};
    columns_sent(2u, s_names, s_charsets, s_types);
    eof_sent(0u, 0u);
    put_text("12");
    sent();
    sent();
    put_byte(0xfeu);
    put_byte(0x01u);
    for (unsigned int at = 0u; at < 7u; at += 1u)
    {
        put_byte(0u);
    }
    put_byte('x');
    put_text("y");
    sent();
    eof_sent(0u, 0u);
    int done = 0;
    char tag[CLI_DB_TAG];
    TEST_ASSERT_TRUE(started("SELECT n, s FROM t"));
    TEST_ASSERT_TRUE(rows_read(10ULL, &done, tag));
    TEST_ASSERT_TRUE(done);
    TEST_ASSERT_EQUAL_STRING("|12,|,|x,y", s_rows);
}

void test_a_literal_is_quoted_with_its_quotes_and_backslashes_doubled(void)
{
    char out[64];
    VerbaLinea line = {out, EMBED_SIZEOF(out), 0ULL};
    cli_mysql_literal(&(CliMysqlTextCfg){.text = "it's a\\b", .out = &line});
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_STRING("'it''s a\\\\b'", out);
}
