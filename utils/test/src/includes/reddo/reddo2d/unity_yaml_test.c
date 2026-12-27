// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// unity_yaml_test.c: the check of the read of the text files of Unity. A scene of two documents gives each document by
// its file ID, and each field by its keys. A `.meta` is one document. The scalars, the numbers and the file IDs read
// back from each form that Unity writes.
//
// A damaged text is a refusal at its line. The check cuts the scene at each length, and the bytes past the cut have no
// effect. It also sets each byte of the scene to each byte of the form. Each text file of the projects under
// build/unity_samples reads whole. A project that is not there has no check
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/unity_yaml.h"
#include "../../../ui/cli/cli_check.h"

// the bytes of a text of the check, and of a file of the samples, at most
#define CHECK_TEXT 4096u
#define CHECK_FILE (4u << 20u)

// the scene of the check
static const char s_scene[] = "%YAML 1.1\n"
                              "%TAG !u! tag:unity3d.com,2011:\n"
                              "--- !u!60 &-7\n"
                              "PolygonCollider2D:\n"
                              "  m_GameObject: {fileID: 5}\n"
                              "  m_Points:\n"
                              "    m_Paths:\n"
                              "    - - {x: 1, y: 2.5}\n"
                              "      - {x: -3, y: 0x3f800000(1)}\n"
                              "  m_Material: {fileID: 6200000, guid: aad135f58881d914b93376aa42b7114f,\n"
                              "    type: 2}\n"
                              "  orthographic size: 8\n"
                              "  m_Empty: \n"
                              "--- !u!1 &5 stripped\n"
                              "GameObject:\n"
                              "  m_Name: 'it''s'\n";

static UnityYaml s_yaml;
static void *s_cell;
static unsigned int s_line;
static char s_text[CHECK_TEXT];
static char s_file[CHECK_FILE];

// the bytes of a terminated text of the check
static unsigned int length_of(const char *text)
{
    // a text of the check is below CHECK_FILE bytes
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = CHECK_FILE);
}

// the cell of the last text given back
static void ended(void)
{
    if (s_cell != EMBED_NULL)
    {
        g_platform_guard->buf_release(s_cell, g_view_owner);
        s_cell = EMBED_NULL;
    }
}

// the `length` bytes at `text` read into the file of the check, whose cell lasts to the end
static unsigned int read_of(const char *text, unsigned int length)
{
    UnityYamlCounts counts = {0};
    s_line = 0u;
    unsigned int answer =
        EMBED_CALL(unity_yaml.counted, UnityYamlCfg, .text = text, .length = length, .counts_out = &counts);
    const unsigned long long bytes =
        (answer == REDDO2D_READ) ? EMBED_CALL(unity_yaml.bytes, UnityYamlCfg, .counts = &counts) : 0ULL;
    s_cell =
        (answer == REDDO2D_READ) ? g_platform_guard->temporary_buf_alloc((embed_word)bytes, g_view_owner) : EMBED_NULL;
    answer = ((answer == REDDO2D_READ) && (s_cell == EMBED_NULL)) ? REDDO2D_NO_CELL : answer;
    if (answer == REDDO2D_READ)
    {
        EMBED_CALL(unity_yaml.laid, UnityYamlCfg, .yaml = &s_yaml, .counts = &counts, .cell = s_cell);
        answer = EMBED_CALL(unity_yaml.read, UnityYamlCfg, .text = text, .length = length, .yaml = &s_yaml,
                            .owner = g_view_owner, .line_out = &s_line);
    }
    return answer;
}

// the child `key` of the node `node`, and the child at the place `at`
static unsigned int member(unsigned int node, const char *key)
{
    return EMBED_CALL(unity_yaml.member, UnityYamlCfg, .yaml_read = &s_yaml, .node = node, .key = key);
}

static unsigned int item(unsigned int node, unsigned int at)
{
    return EMBED_CALL(unity_yaml.item, UnityYamlCfg, .yaml_read = &s_yaml, .node = node, .at = at);
}

// the node of the fields of the document `file_id`
static unsigned int fields(embed_i64 file_id)
{
    const unsigned int at = EMBED_CALL(unity_yaml.document, UnityYamlCfg, .yaml_read = &s_yaml, .file_id = file_id);
    return (at != REDDO2D_NONE) ? s_yaml.documents[at].node : REDDO2D_NONE;
}

// whether the scalar `node` is the number `number`
static int number_is(unsigned int node, double number)
{
    double value = 0.0;
    return (EMBED_CALL(unity_yaml.number, UnityYamlCfg, .yaml_read = &s_yaml, .node = node, .number_out = &value) ==
            REDDO2D_READ) &&
           (value == number);
}

// the text of the scalar `node` read into the text of the check
static unsigned int text_of(unsigned int node)
{
    return EMBED_CALL(unity_yaml.text, UnityYamlCfg, .yaml_read = &s_yaml, .node = node, .out = s_text,
                      .room = EMBED_SIZEOF(s_text));
}

// whether the scalar `node` is the terminated `text`
static int text_is(unsigned int node, const char *text)
{
    return (text_of(node) == REDDO2D_READ) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_text, .other = text, .cap = CHECK_TEXT);
}

// whether the field `key` of the one map of the terminated `text` is the terminated `value`
static int field_is(const char *text, const char *key, const char *value)
{
    const int same = (read_of(text, length_of(text)) == REDDO2D_READ) && text_is(member(fields(0), key), value);
    ended();
    return same;
}

// the answer of the scalar of the text `v: <word>` as a number, its value into `value`
static unsigned int number_of(const char *word, double *value)
{
    char text[128];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&line, "v: ");
    mmgr_line_put(&line, word);
    (void)mmgr_line_finish(&line);
    (void)read_of(text, length_of(text));
    const unsigned int answer = EMBED_CALL(unity_yaml.number, UnityYamlCfg, .yaml_read = &s_yaml,
                                           .node = member(fields(0), "v"), .number_out = value);
    ended();
    return answer;
}

// the answer of the scalar of the text `v: <word>` as a whole number, its value into `value`
static unsigned int whole_of(const char *word, embed_i64 *value)
{
    char text[128];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&line, "v: ");
    mmgr_line_put(&line, word);
    (void)mmgr_line_finish(&line);
    (void)read_of(text, length_of(text));
    const unsigned int answer = EMBED_CALL(unity_yaml.whole, UnityYamlCfg, .yaml_read = &s_yaml,
                                           .node = member(fields(0), "v"), .whole_out = value);
    ended();
    return answer;
}

static void scene_checked(void)
{
    cli_check(read_of(s_scene, length_of(s_scene)) == REDDO2D_READ, "a scene of Unity reads");
    cli_check((s_yaml.documents_count == 2u) && (s_yaml.documents[0].file_id == -7) &&
                  (s_yaml.documents[1].file_id == 5) && (s_yaml.documents[0].class_id == 60u) &&
                  (s_yaml.documents[1].class_id == 1u) && (s_yaml.documents[0].stripped == 0u) &&
                  (s_yaml.documents[1].stripped == 1u) && (s_yaml.documents[0].line == 3u) &&
                  (s_yaml.documents[1].line == 14u),
              "the documents are in the order of their file IDs, each with its class and its line");
    const unsigned int collider = fields(-7);
    cli_check((collider != REDDO2D_NONE) && (s_yaml.nodes[collider].key_length == 17u) &&
                  (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_scene + s_yaml.nodes[collider].key_at,
                              .other = "PolygonCollider2D", .bytes = 17u) == 0),
              "the key of the fields of a document is the name of its class");
    const unsigned int paths = member(member(collider, "m_Points"), "m_Paths");
    const unsigned int path = item(paths, 0u);
    cli_check((paths != REDDO2D_NONE) && (s_yaml.nodes[paths].type == UNITY_YAML_LIST) &&
                  (s_yaml.nodes[paths].count == 1u) && (path != REDDO2D_NONE) &&
                  (s_yaml.nodes[path].type == UNITY_YAML_LIST) && (s_yaml.nodes[path].count == 2u),
              "a list at the indent of its key holds a list");
    cli_check(number_is(member(item(path, 0u), "x"), 1.0) && number_is(member(item(path, 0u), "y"), 2.5) &&
                  number_is(member(item(path, 1u), "x"), -3.0) && number_is(member(item(path, 1u), "y"), 1.0),
              "the points of the path have their numbers, the hex digits of a float among them");
    const unsigned int type = member(member(collider, "m_Material"), "type");
    cli_check(number_is(type, 2.0) && (s_yaml.nodes[type].line == 11u) &&
                  text_is(member(member(collider, "m_Material"), "guid"), "aad135f58881d914b93376aa42b7114f"),
              "a flow map goes on to the next line, and its field has that line");
    const unsigned int empty = member(collider, "m_Empty");
    cli_check(number_is(member(collider, "orthographic size"), 8.0) && (empty != REDDO2D_NONE) &&
                  (s_yaml.nodes[empty].type == UNITY_YAML_SCALAR) && (s_yaml.nodes[empty].length == 0u) &&
                  text_is(empty, ""),
              "a key can hold a blank, and a key with no value is a scalar of no bytes");
    cli_check(text_is(member(fields(5), "m_Name"), "it's"), "two quotes in a quoted scalar are one");
    cli_check((fields(6) == REDDO2D_NONE) && (member(collider, "m_Point") == REDDO2D_NONE) &&
                  (member(collider, "m_PointsX") == REDDO2D_NONE) && (member(REDDO2D_NONE, "x") == REDDO2D_NONE) &&
                  (member(empty, "x") == REDDO2D_NONE) && (item(path, 2u) == REDDO2D_NONE) &&
                  (text_of(collider) == REDDO2D_NAME_UNKNOWN) && (text_of(REDDO2D_NONE) == REDDO2D_NAME_UNKNOWN),
              "a file ID, a key and an item that are not there give no node");
    char small[4];
    cli_check((EMBED_CALL(unity_yaml.text, UnityYamlCfg, .yaml_read = &s_yaml, .node = member(fields(5), "m_Name"),
                          .out = small, .room = EMBED_SIZEOF(small)) == REDDO2D_TEXT_LONG),
              "a scalar past the room of its text is a refusal");
    ended();
}

static void meta_checked(void)
{
    static const char s_meta[] = "fileFormatVersion: 2\r\n"
                                 "guid: eff080ca3ace8a04d895f3147e146c55\r\n"
                                 "TextureImporter:\r\n"
                                 "  internalIDToNameTable:\r\n"
                                 "  - first:\r\n"
                                 "      213: 21300000\r\n"
                                 "    second: Ball_0\r\n"
                                 "  -\r\n"
                                 "  - \r\n"
                                 "  - Ball\r\n"
                                 "  externalObjects: {}\r\n"
                                 "  sprites: []\r\n"
                                 "  tags:\r\n"
                                 "    - 1\r\n"
                                 "    -   2: 3\r\n"
                                 "        4: 5\r\n"
                                 "    - [6, [7, 8], {a: 9}, ]\r\n"
                                 "  userData: ";
    cli_check((read_of(s_meta, length_of(s_meta)) == REDDO2D_READ) && (s_yaml.documents_count == 1u) &&
                  (s_yaml.documents[0].class_id == 0u) && (s_yaml.documents[0].file_id == 0),
              "a `.meta` is one document of the class 0 and the file ID 0");
    const unsigned int importer = member(fields(0), "TextureImporter");
    const unsigned int table = member(importer, "internalIDToNameTable");
    cli_check(text_is(member(fields(0), "guid"), "eff080ca3ace8a04d895f3147e146c55") &&
                  (s_yaml.nodes[table].count == 4u) &&
                  number_is(member(member(item(table, 0u), "first"), "213"), 21300000.0) &&
                  text_is(member(item(table, 0u), "second"), "Ball_0"),
              "an item of a list is a map with a map in it");
    cli_check(text_is(item(table, 1u), "") && text_is(item(table, 2u), "") && text_is(item(table, 3u), "Ball"),
              "an item with no value is a scalar of no bytes");
    cli_check((s_yaml.nodes[member(importer, "externalObjects")].type == UNITY_YAML_MAP) &&
                  (s_yaml.nodes[member(importer, "externalObjects")].count == 0u) &&
                  (s_yaml.nodes[member(importer, "sprites")].type == UNITY_YAML_LIST) &&
                  (s_yaml.nodes[member(importer, "sprites")].count == 0u),
              "two brackets with no bytes between them are an empty map and an empty list");
    const unsigned int tags = member(importer, "tags");
    cli_check((s_yaml.nodes[tags].count == 3u) && number_is(item(tags, 0u), 1.0) &&
                  number_is(member(item(tags, 1u), "2"), 3.0) && number_is(member(item(tags, 1u), "4"), 5.0) &&
                  (s_yaml.nodes[item(tags, 2u)].count == 3u) && number_is(item(item(item(tags, 2u), 1u), 1u), 8.0) &&
                  number_is(member(item(item(tags, 2u), 2u), "a"), 9.0) && text_is(member(importer, "userData"), ""),
              "a list past the indent of its key, and flow lists in a flow list");
    ended();
    static const char s_json[] = "{\n"
                                 "    \"m_SettingKeys\": [\n"
                                 "        \"VR Device, Disabled\",\n"
                                 "        \"User\"\n"
                                 "    ],\n"
                                 "    \"m_Settings\":{\"a\" :1,\"b\":\"c:d\"}\n"
                                 "}";
    cli_check((read_of(s_json, length_of(s_json)) == REDDO2D_READ) &&
                  text_is(item(member(fields(0), "m_SettingKeys"), 0u), "VR Device, Disabled") &&
                  text_is(item(member(fields(0), "m_SettingKeys"), 1u), "User") &&
                  number_is(member(member(fields(0), "m_Settings"), "a"), 1.0) &&
                  text_is(member(member(fields(0), "m_Settings"), "b"), "c:d"),
              "a settings file of JSON is one document");
    ended();
    cli_check((read_of("", 0u) == REDDO2D_READ) && (s_yaml.documents_count == 0u), "a text of no bytes has none");
    ended();
}

static void scalars_checked(void)
{
    cli_check(field_is("a: Linear Burn\n  and more\n\n  end\nb: 1\n", "a", "Linear Burn and more\nend"),
              "a plain scalar goes on over the lines of a greater indent");
    cli_check(field_is("a: 'All collide.\n\n'\nb: 1\n", "a", "All collide.\n") &&
                  field_is("a:\n- b: 1\nc: 'Intersect  \n\n    (AND)'\n", "c", "Intersect\n(AND)"),
              "an empty line of a scalar in quotes is a line end");
    cli_check(field_is("a: \"Linear\\nFriction = 50\\t\"\n", "a", "Linear\nFriction = 50\t") &&
                  field_is("a: \"q\\\"\\\\ \\x41\\u00e9\\U0001F600\\uD83D\\uDE00\"\n", "a",
                           "q\"\\ A\xc3\xa9\xf0\x9f\x98\x80\xf0\x9f\x98\x80"),
              "the escapes of a scalar in double quotes go back to their bytes");
    cli_check(field_is("a: \"one \\\n    two\n    three\"\n", "a", "one two three"),
              "an escape before a line end joins two lines");
    cli_check(field_is("m_MeshMetrics[0]: 1\n'm_MeshMetrics[1]': two\n", "m_MeshMetrics[1]", "two") &&
                  field_is("m_MeshMetrics[0]: 1\n'm_MeshMetrics[1]': two\n", "m_MeshMetrics[0]", "1"),
              "a key can hold a bracket, and it can stand in quotes");
    cli_check(field_is("a: http://b:c:d\ne: x: y\n", "a", "http://b:c:d") &&
                  field_is("a: http://b:c:d\ne: x: y\n", "e", "x: y"),
              "a key ends at the first colon with a blank after it");
    cli_check(field_is("a: ' x: { '\n", "a", " x: { ") && field_is("a:\n  \"b: c\"\n", "a", "b: c") &&
                  field_is("a:\n  b c\n", "a", "b c"),
              "a value can stand on the line after its key");
    double value = 0.0;
    static const char s_flow[] = "a: {b: one\n    two, c: , d: 'x}\n\n  y', e:\n  3}\n";
    cli_check(read_of(s_flow, length_of(s_flow)) == REDDO2D_READ, "a flow map with scalars of two lines reads");
    const unsigned int flow = member(fields(0), "a");
    cli_check((s_yaml.nodes[flow].count == 4u) && text_is(member(flow, "b"), "one two") &&
                  text_is(member(flow, "c"), "") && text_is(member(flow, "d"), "x}\ny") &&
                  (EMBED_CALL(unity_yaml.number, UnityYamlCfg, .yaml_read = &s_yaml, .node = member(flow, "e"),
                              .number_out = &value) == REDDO2D_READ) &&
                  (value == 3.0),
              "each scalar of a flow map ends at its comma, its bracket or its quote");
    ended();
    cli_check((read_of("a: \"\\q\"\nb: \"\\uD83D\"\nc: \"\\0\"\nd: \"\\x4\"\n", 37u) == REDDO2D_READ) &&
                  (text_of(member(fields(0), "a")) == REDDO2D_MARKUP) &&
                  (text_of(member(fields(0), "b")) == REDDO2D_MARKUP) &&
                  (text_of(member(fields(0), "c")) == REDDO2D_NOT_TEXT) &&
                  (text_of(member(fields(0), "d")) == REDDO2D_MARKUP),
              "an escape that YAML does not have is a refusal of its scalar");
    ended();
}

static void numbers_checked(void)
{
    double value = 0.0;
    cli_check(
        (number_of("0.5", &value) == REDDO2D_READ) && (value == 0.5) && (number_of("-9.81", &value) == REDDO2D_READ) &&
            (value == -9.81) && (number_of("1e-05", &value) == REDDO2D_READ) && (value > 0.99e-5) &&
            (value < 1.01e-5) && (number_of("3.4028235e+38", &value) == REDDO2D_READ) && (value > 3.4e38) &&
            (number_of("-340282350000000000000000000000000000000.000000", &value) == REDDO2D_READ) && (value < -3.4e38),
        "a decimal reads, with an exponent too");
    cli_check((number_of("0x3F800000", &value) == REDDO2D_READ) && (value == 1.0) &&
                  (number_of("0xc0600000(-3.5)", &value) == REDDO2D_READ) && (value == -3.5) &&
                  (number_of("0x4004000000000000(2.5)", &value) == REDDO2D_READ) && (value == 2.5),
              "the hex digits of a float and of a double read, and the decimal after them has no effect");
    static const char *const s_words[] = {
        "Infinity", "-Infinity", "NaN", "0x7f800000(Infinity)", "0x3f80", "0x",   "", "-", "1.5x", "0x3f800000(1",
        "1 2",      "e5",        "a",   "0x3f8000zz",           ".",      "1e999"};
    const unsigned int count = (unsigned int)(EMBED_SIZEOF(s_words) / EMBED_SIZEOF(s_words[0]));
    unsigned int refused = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        refused += (number_of(s_words[at], &value) == REDDO2D_NUMBER) ? 1u : 0u;
    }
    cli_check(refused == count, "a word that is no finite number is a refusal");
    embed_i64 whole = 0;
    cli_check((whole_of("9223372036854775807", &whole) == REDDO2D_READ) && (whole == 0x7fffffffffffffffLL) &&
                  (whole_of("-9223372036854775808", &whole) == REDDO2D_READ) &&
                  (whole == (-0x7fffffffffffffffLL - 1LL)) &&
                  (whole_of("-0000000000000000000000012", &whole) == REDDO2D_READ) && (whole == -12) &&
                  (whole_of("0", &whole) == REDDO2D_READ) && (whole == 0) &&
                  (whole_of("3756855275", &whole) == REDDO2D_READ) && (whole == 3756855275LL),
              "a whole number of 64 bits with a sign reads");
    static const char *const s_wholes[] = {"9223372036854775808",
                                           "-9223372036854775809",
                                           "18446744073709551615",
                                           "99999999999999999999",
                                           "1.5",
                                           "-",
                                           "",
                                           "1a",
                                           "+1"};
    const unsigned int wholes = (unsigned int)(EMBED_SIZEOF(s_wholes) / EMBED_SIZEOF(s_wholes[0]));
    refused = 0u;
    for (unsigned int at = 0u; at < wholes; at += 1u)
    {
        refused += (whole_of(s_wholes[at], &whole) == REDDO2D_NUMBER) ? 1u : 0u;
    }
    cli_check(refused == wholes, "a word that is no whole number of 64 bits is a refusal");
}

// A damaged text, the answer of its read, and the line of it
typedef struct
{
    const char *text;
    unsigned int answer;
    unsigned int line;
} CheckDamage;

static const CheckDamage s_damages[] = {
    {"a:\n  b: 1\n c: 2\n", REDDO2D_MARKUP, 3u},
    {"a: 1\n  b: 2\n", REDDO2D_MARKUP, 2u},
    {"a: 1\n- b\n", REDDO2D_MARKUP, 2u},
    {"a:\n- 1\n- 2\n  - 3: 4\n", REDDO2D_MARKUP, 4u},
    {"a: 1\nb\n", REDDO2D_MARKUP, 2u},
    {"plain\n", REDDO2D_MARKUP, 1u},
    {"- a\n- b\n", REDDO2D_MARKUP, 1u},
    {"a: {b: 1,\n  c: 2\n  d: 3\n", REDDO2D_MARKUP, 1u},
    {"a: 0\nb: {c: 1\n", REDDO2D_MARKUP, 2u},
    {"a: {b: 1]\n", REDDO2D_MARKUP, 1u},
    {"a: {b: 1}}\n", REDDO2D_MARKUP, 1u},
    {"a: {b}\n", REDDO2D_MARKUP, 1u},
    {"a: {, b: 1}\n", REDDO2D_MARKUP, 1u},
    {"a: [1,, 2]\n", REDDO2D_MARKUP, 1u},
    {"a: 0\nb: 'one\nc: 2\n", REDDO2D_MARKUP, 2u},
    {"a: \"one\\\"\n", REDDO2D_MARKUP, 1u},
    {"a: 'one' two\n", REDDO2D_MARKUP, 1u},
    {"a: |\n  one\n", REDDO2D_MARKUP, 1u},
    {"a: 1\n<<<<<<< HEAD: x\nb: 1\n", REDDO2D_MARKUP, 2u},
    {"a: 1\n=======\nb: 1\n", REDDO2D_MARKUP, 2u},
    {"a: {b: 1,\n>>>>>>> main\n  c: 2}\n", REDDO2D_MARKUP, 2u},
    {"--- !u!1 &5\nA:\n  b: 1\nC:\n  d: 1\n", REDDO2D_MARKUP, 4u},
    {"--- !u!1 &5 other\nA:\n", REDDO2D_MARKUP, 1u},
    {"--- !u!1 &9223372036854775808\nA:\n", REDDO2D_NUMBER, 1u},
    {"--- !u!-1 &5\nA:\n", REDDO2D_NUMBER, 1u},
    {"--- !u!4294967296 &5\nA:\n", REDDO2D_NUMBER, 1u},
    {"--- !u!1 &\nA:\n", REDDO2D_NUMBER, 1u},
};

static void damage_checked(void)
{
    const unsigned int count = (unsigned int)(EMBED_SIZEOF(s_damages) / EMBED_SIZEOF(s_damages[0]));
    unsigned int refused = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const CheckDamage *const damage = &s_damages[at];
        const int same = (read_of(damage->text, length_of(damage->text)) == damage->answer) &&
                         (s_line == damage->line) && (s_yaml.documents_count == 0u) && (s_yaml.nodes_count == 0u);
        refused += same ? 1u : 0u;
        if (!same)
        {
            cli_check(0, damage->text);
        }
        ended();
    }
    cli_check(refused == count, "each damaged text is a refusal at its line, and it leaves no node");
    cli_check(read_of("a: 1\0b: 2\n", 10u) == REDDO2D_NOT_TEXT, "a text with a 0 byte is a refusal");
    ended();
}

static void documents_checked(void)
{
    static const char s_twice[] = "--- !u!1 &5\nGameObject:\n  a: 1\n--- !u!4 &3\nTransform:\n"
                                  "--- !u!1 &5\nGameObject:\n  a: 2\n--- !u!29 &-9223372036854775808\n";
    cli_check((read_of(s_twice, length_of(s_twice)) == REDDO2D_READ) && (s_yaml.documents_count == 4u) &&
                  number_is(member(fields(5), "a"), 1.0) && (fields(3) != REDDO2D_NONE) &&
                  (s_yaml.nodes[fields(3)].type == UNITY_YAML_MAP) && (s_yaml.nodes[fields(3)].count == 0u) &&
                  (fields((-0x7fffffffffffffffLL - 1LL)) != REDDO2D_NONE) &&
                  (s_yaml.nodes[fields((-0x7fffffffffffffffLL - 1LL))].count == 0u),
              "the first of two documents with one file ID is the one that a find gives");
    ended();
}

// A list in a list and a flow in a flow, each 1000 deep, with a second value at the end
static void depth_checked(void)
{
    VerbaLinea line = mmgr_line_over(s_file, EMBED_SIZEOF(s_file));
    mmgr_line_put(&line, "a:\n");
    for (unsigned int at = 0u; at < 1000u; at += 1u)
    {
        mmgr_line_put(&line, "- ");
    }
    mmgr_line_put(&line, "1\nb: ");
    for (unsigned int at = 0u; at < 1000u; at += 1u)
    {
        mmgr_line_put(&line, ((at % 7u) == 0u) ? "[\n" : "[");
    }
    for (unsigned int at = 0u; at < 1000u; at += 1u)
    {
        mmgr_line_put(&line, "]");
    }
    mmgr_line_put(&line, "\nc: 3\n");
    const unsigned int length = (unsigned int)mmgr_line_finish(&line);
    cli_check(read_of(s_file, length) == REDDO2D_READ, "a list 1000 deep and a flow 1000 deep read");
    unsigned int one = member(fields(0), "a");
    unsigned int other = member(fields(0), "b");
    unsigned int deep = 0u;
    for (unsigned int at = 0u; at < 1000u; at += 1u)
    {
        one = item(one, 0u);
        other = (at < 999u) ? item(other, 0u) : other;
        deep += ((one != REDDO2D_NONE) && (other != REDDO2D_NONE)) ? 1u : 0u;
    }
    cli_check((deep == 1000u) && number_is(one, 1.0) && (s_yaml.nodes[other].count == 0u) &&
                  number_is(member(fields(0), "c"), 3.0),
              "each level is there, and the key after them too");
    ended();
}

// The numbers of the last read put into one: its answer, its line, and each node and each document of it
static unsigned int read_summed(const char *text, unsigned int length)
{
    unsigned int sum = read_of(text, length);
    sum = (sum * 31u) + s_line;
    if (s_cell != EMBED_NULL)
    {
        for (unsigned int at = 0u; at < s_yaml.nodes_count; at += 1u)
        {
            const UnityYamlNode *const node = &s_yaml.nodes[at];
            sum = (((((sum * 31u) + node->at) * 31u) + node->length) * 31u) + node->next + node->key_length;
        }
        sum = (sum * 31u) + s_yaml.documents_count;
    }
    ended();
    return sum;
}

static void cuts_checked(void)
{
    const embed_word before = mmgr_owner_in_use(g_view_owner);
    static const char *const s_after[] = {"}}}}}}}}",         "''''''''", "        ",
                                          "\n\n\n\n\n\n\n\n", ": : : : ", "\"\"\"\"\"\"\"\""};
    const unsigned int length = length_of(s_scene);
    unsigned int same = 0u;
    unsigned int kept = 0u;
    for (unsigned int cut = 0u; cut <= length; cut += 1u)
    {
        unsigned int first = 0u;
        for (unsigned int at = 0u; at < 6u; at += 1u)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_file, .src = s_scene, .bytes = cut);
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_file + cut, .src = s_after[at], .bytes = 9u);
            const unsigned int sum = read_summed(s_file, cut);
            first = (at == 0u) ? sum : first;
            same += (sum == first) ? 1u : 0u;
        }
        kept += (mmgr_owner_in_use(g_view_owner) == before) ? 1u : 0u;
    }
    cli_check((same == (6u * (length + 1u))) && (kept == (length + 1u)),
              "each cut of the scene is a read or a refusal, and no read passes the end");
}

// Each byte of the scene set to each byte of the form. The count of the first pass has room for each of the texts
static void bytes_checked(void)
{
    static const char s_form[] = "-:{}[],'\"\\\n &x";
    const embed_word before = mmgr_owner_in_use(g_view_owner);
    const unsigned int length = length_of(s_scene);
    unsigned int roomed = 0u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_file, .src = s_scene, .bytes = length);
    for (unsigned int at = 0u; at < (14u * length); at += 1u)
    {
        s_file[at / 14u] = s_form[at % 14u];
        roomed += (read_of(s_file, length) != REDDO2D_TABLE_FULL) ? 1u : 0u;
        ended();
        s_file[at / 14u] = s_scene[at / 14u];
    }
    cli_check((roomed == (14u * length)) && (mmgr_owner_in_use(g_view_owner) == before),
              "the tables have room for the scene after damage to any byte");
}

// The count of the files of the samples that the walk read, and the count of those that did not read
static unsigned int s_files;
static unsigned int s_refused;
static unsigned int s_documents;
static char s_path[PATH_MAX_LEN];

// whether the name `name` ends in the terminated `end`
static int ends_in(const char *name, const char *end)
{
    const unsigned int length = length_of(name);
    const unsigned int tail = length_of(end);
    return (length >= tail) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = name + length - tail, .other = end, .bytes = tail) == 0);
}

// the file at the path of the walk read whole, with the text of each of its scalars
static void sample_checked(void)
{
    unsigned long long size = 0ULL;
    int read = platform_file_read(s_path, s_file, EMBED_SIZEOF(s_file), &size) &&
               (read_of(s_file, (unsigned int)size) == REDDO2D_READ);
    for (unsigned int at = 0u; read && (at < s_yaml.nodes_count); at += 1u)
    {
        // a scalar past the room of the text of the check has no other fault
        const unsigned int answer = (s_yaml.nodes[at].type == UNITY_YAML_SCALAR) ? text_of(at) : REDDO2D_READ;
        read = (answer == REDDO2D_READ) || (answer == REDDO2D_TEXT_LONG);
    }
    s_files += 1u;
    s_refused += read ? 0u : 1u;
    s_documents += read ? s_yaml.documents_count : 0u;
    if (!read)
    {
        cli_check(0, s_path);
    }
    ended();
}

// An entry of a folder of the samples. A folder lists in turn, and a text file of Unity reads
static void sample_entry(void *context, const char *name, int folder)
{
    static const char *const s_ends[] = {".unity", ".prefab",     ".asset", ".meta",
                                         ".anim",  ".controller", ".mat",   ".physicsMaterial2D"};
    const unsigned int length = length_of(s_path);
    VerbaLinea line = mmgr_line_over(s_path + length, EMBED_SIZEOF(s_path) - length);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, name);
    (void)mmgr_line_finish(&line);
    int text = 0;
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        text = text || ends_in(name, s_ends[at]);
    }
    if (folder)
    {
        (void)platform_folder_listed(s_path, sample_entry, context);
    }
    else if (text)
    {
        sample_checked();
    }
    s_path[length] = '\0';
}

static void samples_checked(void)
{
    VerbaLinea line = mmgr_line_over(s_path, EMBED_SIZEOF(s_path));
    mmgr_line_put(&line, "../unity_samples");
    (void)mmgr_line_finish(&line);
    if (platform_folder_listed(s_path, sample_entry, EMBED_NULL))
    {
        // The three projects have 2490 documents that begin with `---`, and 532 files with no such line. One more file
        // has no byte
        cli_check((s_files == 796u) && (s_refused == 0u) && (s_documents == 3022u),
                  "each text file of the projects of Unity reads whole");
    }
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    const embed_word before = mmgr_owner_in_use(g_view_owner);
    scene_checked();
    meta_checked();
    scalars_checked();
    numbers_checked();
    damage_checked();
    documents_checked();
    depth_checked();
    cuts_checked();
    bytes_checked();
    samples_checked();
    cli_check(mmgr_owner_in_use(g_view_owner) == before, "each cell of a read goes back");
    return cli_on_check();
}
