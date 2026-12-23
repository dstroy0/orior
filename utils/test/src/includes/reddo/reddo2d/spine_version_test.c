// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine_version_test.c: the check of the versions of a file of Spine and of the notes of its import. A version
// after 4.3, and a file with no version, read as 4.3 with a note. A number and a truth in quotes read as themselves.
// The bytes of a binary tell its version, and no JSON reads as a binary.
//
// A member that the import does not know gives one note for each name of a table, with its line
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/spine.h"
#include "../../../../../../includes/reddo/reddo2d/spine_binary_internal.h"
#include "../../../ui/cli/cli_check.h"

// the bytes of the text and of the notes of an import of the check at most
#define CHECK_TEXT 16384u
static char s_text[CHECK_TEXT];
static char s_notes[CHECK_TEXT];
// whether the version of the last file is after 4.3
static unsigned int s_late;

// The text `text` copied into `out` of CHECK_TEXT bytes, terminated, and then ended. A text past those bytes gives an
// empty one, and each check of it fails
static void text_kept(PlatformText *text, char *out)
{
    const unsigned long long size = platform_text_size(text);
    const unsigned long long kept = (size < CHECK_TEXT) ? size : 0ULL;
    const int whole = platform_text_read(text, 0ULL, out, kept);
    out[whole ? kept : 0ULL] = '\0';
    platform_text_ended(text);
}

// The `length` bytes at `file`, a JSON or a binary, imported as the skeleton `name` into s_text, with its notes into
// s_notes. The line of a refusal goes into `line`. The answer is the answer of the import
static unsigned int bytes_imported(const char *file, unsigned int length, const char *name, unsigned int *line)
{
    PlatformText text;
    PlatformText notes;
    platform_text_begun(&text, CHECK_TEXT, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    platform_text_begun(&notes, CHECK_TEXT, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    const unsigned int answer = EMBED_CALL(reddo2d_spine.imported, Reddo2dSpineCfg, .text = file, .length = length,
                                           .name = name, .text_out = &text, .owner = g_view_owner, .line_out = line,
                                           .notes_out = &notes, .late_out = &s_late);
    text_kept(&notes, s_notes);
    text_kept(&text, s_text);
    return answer;
}

// the terminated JSON `json` imported, as above
static unsigned int fixture_imported(const char *json, const char *name, unsigned int *line)
{
    // a JSON of the check is a few hundred bytes
    return bytes_imported(json, (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = json, .cap = CHECK_TEXT),
                          name, line);
}

// whether the text of the last import holds the terminated `part`
static int imported_has(const char *part)
{
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = part, .cap = CHECK_TEXT);
    return EMBED_CALL(cellul.has, CatenaFinitaCfg, .src = s_text, .cap = CHECK_TEXT, .other = part, .other_len = length)
               ? 1
               : 0;
}

// A skeleton of a version after 4.3, with a number and a truth in quotes. Its transform maps y and gives no mix
static const char s_spine50[] =
    "{\"skeleton\":{\"spine\":\"5.0.00-beta\"},\n"
    "\"bones\":[{\"name\":\"root\"},\n"
    "{\"name\":\"arm\",\"parent\":\"root\",\"x\":\"2.5\",\"visible\":false,\"skin\":\"true\"}],\n"
    "\"constraints\":[{\"type\":\"transform\",\"name\":\"rise\",\"bones\":[\"arm\"],\"source\":\"root\",\n"
    "\"properties\":{\"y\":{\"to\":{\"y\":{\"max\":100}}}}}]}";

// a number in quotes, and the answer of the import for it
typedef struct
{
    const char *json;
    unsigned int answer;
    const char *part;
} CheckQuoted;

static const CheckQuoted s_quoted[] = {
    {"{\"bones\":[{\"name\":\"root\",\"x\":\"-.5\"}]}", REDDO2D_READ, "bone root x -0.5\n"},
    {"{\"bones\":[{\"name\":\"root\",\"x\":\"25e-1\"}]}", REDDO2D_READ, "bone root x 2.5\n"},
    {"{\"bones\":[{\"name\":\"root\",\"x\":\" 1\"}]}", REDDO2D_NUMBER, ""},
    {"{\"bones\":[{\"name\":\"root\",\"x\":\"inf\"}]}", REDDO2D_NUMBER, ""},
    {"{\"bones\":[{\"name\":\"root\",\"x\":\"-inf\"}]}", REDDO2D_NUMBER, ""},
    {"{\"bones\":[{\"name\":\"root\",\"x\":\"1e999\"}]}", REDDO2D_NUMBER, ""},
    {"{\"bones\":[{\"name\":\"root\",\"x\":\"\"}]}", REDDO2D_NUMBER, ""},
    {"{\"bones\":[{\"name\":\"root\",\"x\":\"1x\"}]}", REDDO2D_NUMBER, ""},
    {"{\"bones\":[{\"name\":\"root\",\"skin\":\"yes\"}]}", REDDO2D_NUMBER, ""}};

// The place of the quote before the version in the JSON of quote_checked, and the bytes of the name before it. The byte
// `{` is the number of that place, as the first byte of a binary of version 3 gives the place of its version
#define CHECK_QUOTE 123u
#define CHECK_QUOTE_PAD (CHECK_QUOTE - 30u)
_Static_assert('{' == CHECK_QUOTE, "the byte that begins a JSON must be the place of its version in the check");

// A JSON whose version stands where a binary of version 3 has its own, with `blanks` before its first bracket
static void quote_checked(const char *blanks)
{
    char pad[CHECK_QUOTE_PAD + 1u];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = pad, .val = 'a', .bytes = CHECK_QUOTE_PAD);
    pad[CHECK_QUOTE_PAD] = '\0';
    char json[256];
    VerbaLinea line = {json, sizeof(json), 0ULL};
    mmgr_line_put(&line, blanks);
    mmgr_line_put(&line, "{\"pad\":\"");
    mmgr_line_put(&line, pad);
    mmgr_line_put(&line, "\",\"skeleton\":{\"spine\":\"3.8.99\"},\"bones\":[{\"name\":\"root\"}]}");
    (void)mmgr_line_finish(&line);
    unsigned int at = 0u;
    cli_check((fixture_imported(json, "quote", &at) == REDDO2D_READ) && imported_has("bone root\n"),
              "a JSON with its version at the place that its first bracket numbers is no binary");
}

// whether the notes of the last import are the terminated `notes`
static int notes_are(const char *notes)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_notes, .other = notes, .cap = sizeof(s_notes));
}

// a JSON of version 3.8 with members that the import knows
static const char s_known[] = "{\"skeleton\":{\"spine\":\"3.8.99\",\"hash\":\"h\",\"x\":1,\"width\":2},"
                              "\"bones\":[{\"name\":\"root\",\"length\":4}],\"events\":{\"step\":{\"int\":3}}}";

// A binary of version 5.3 in the shape of 4.3. It has the version and the reference scale of 100 alone
static const char s_binary53[64] = {0, 0, 0, 0, 0, 0, 0, 0, 7, '5', '.', '3', '.', '0', '1',  0,         0,
                                    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,   0,   0,   0,   0,   0x42, (char)0xc8};

// A JSON with members that the import does not know, in each of its tables. Two of them take turns over the bones, and
// one name is in two tables. The import knows the members of the editor of Spine and the unused `name` of an attachment
static const char s_strange[] = "{\"skeleton\":{\"spine\":\"4.2.11\",\"hash\":\"h\",\"tint\":1},\n"
                                "\"bones\":[{\"name\":\"root\",\"mood\":1},\n"
                                "{\"name\":\"a\",\"parent\":\"root\",\"glow\":1},\n"
                                "{\"name\":\"b\",\"parent\":\"root\",\"mood\":{\"x\":1},\"glow\":2}],\n"
                                "\"slots\":[{\"name\":\"s\",\"bone\":\"a\",\"mood\":[1,2]}],\n"
                                "\"ik\":[{\"name\":\"i\",\"bones\":[\"a\"],\"target\":\"b\",\"grip\":1}],\n"
                                "\"skins\":[{\"name\":\"default\",\"hue\":1,\"attachments\":{\"s\":{\n"
                                "\"r\":{\"name\":\"r\",\"path\":\"r\",\"type\":\"region\",\"uvs\":[]},\n"
                                "\"p\":{\"type\":\"point\",\"weighted\":true}}}}],\n"
                                "\"events\":{\"step\":{\"int\":3,\"loud\":1}},\n"
                                "\"animations\":{\"go\":{\"camera\":{},\"events\":[{\"name\":\"step\",\"echo\":1}]}},\n"
                                "\"extra\":null}";
static const char s_strange_notes[] = "1: a member that the import does not know: tint\n"
                                      "2: a member that the import does not know: mood\n"
                                      "3: a member that the import does not know: glow\n"
                                      "5: a member that the import does not know: mood\n"
                                      "6: a member that the import does not know: grip\n"
                                      "7: a member that the import does not know: hue\n"
                                      "8: a member that the import does not know: uvs\n"
                                      "9: a member that the import does not know: weighted\n"
                                      "10: a member that the import does not know: loud\n"
                                      "11: a member that the import does not know: camera\n"
                                      "11: a member that the import does not know: echo\n"
                                      "12: a member that the import does not know: extra\n";

// The notes of the import: a version that it does not know, and one note for each unknown name of a table
static void notes_checked(void)
{
    unsigned int line = 0u;
    cli_check((fixture_imported(s_spine50, "late", &line) == REDDO2D_READ) && (s_late == 1u) &&
                  notes_are("1: the version is not one that the import knows, and it reads as 4.3: 5.0.00-beta\n"),
              "a version after 4.3 gives a note at its line, and the import marks it late");
    cli_check((fixture_imported("{\n\"bones\":[{\"name\":\"root\"}]}", "bare", &line) == REDDO2D_READ) &&
                  (s_late == 1u) && notes_are("1: the version is not one that the import knows, and it reads as 4.3\n"),
              "a file with no version gives the note with no word");
    cli_check((fixture_imported(s_known, "known", &line) == REDDO2D_READ) && (s_late == 0u) && notes_are(""),
              "a file of a known version with known members gives no note");
    cli_check((fixture_imported(s_strange, "strange", &line) == REDDO2D_READ) && notes_are(s_strange_notes),
              "each unknown name of a table gives one note, at the first record that has it, in the order of the file");
    cli_check((bytes_imported(s_binary53, sizeof(s_binary53), "late", &line) == REDDO2D_READ) && (s_late == 1u) &&
                  imported_has("skeleton late\nx 0\ny 0\n") &&
                  notes_are("0: the version is not one that the import knows, and it reads as 4.3: 5.3.01\n"),
              "a binary of a version after 4.3 reads as 4.3, with a note that names no line");
    cli_check((bytes_imported(s_binary53, 40u, "early", &line) != REDDO2D_READ) && (s_late == 1u) &&
                  (s_text[0] == '\0'),
              "a binary of a version after 4.3 that does not read is late too");
}

// The versions that the import reads, those that it does not know, and the values that a JSON gives in quotes
static void versions_checked(void)
{
    unsigned int line = 0u;
    cli_check((fixture_imported(s_spine50, "late", &line) == REDDO2D_READ) &&
                  imported_has("bone root.arm x 2.5 skin true visible false\n"),
              "a version after 4.3 reads as 4.3, a number and a truth in quotes read, and a bone keeps visible");
    cli_check(imported_has("mixX 0 mixY 1 "), "a transform that maps y and not x has a mix of y of 1");
    cli_check(fixture_imported("{\"skeleton\":{\"spine\":\"3.4.02\"},\"bones\":[{\"name\":\"root\"}]}", "before",
                               &line) == REDDO2D_UNKNOWN,
              "a version before 3.5 is not in the import");
    cli_check((fixture_imported("{\"bones\":[{\"name\":\"root\"},{\"name\":\"arm\",\"parent\":\"root\",\"length\":4}]}",
                                "bare", &line) == REDDO2D_READ) &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_text,
                             .other = "skeleton bare\nx 0\ny 0\nbone root\nbone root.arm length 4\n",
                             .cap = CHECK_TEXT),
              "a file with no head reads as 4.3, with each default of the head");
    cli_check((fixture_imported("{\"skeleton\":{\"spine\":\"late\"},\"bones\":[{\"name\":\"root\"}]}", "words",
                                &line) == REDDO2D_READ) &&
                  (fixture_imported("{\"skeleton\":{\"spine\":4.3},\"bones\":[{\"name\":\"root\"}]}", "number",
                                    &line) == REDDO2D_READ),
              "a version of a form that does not read is 4.3");
    cli_check((fixture_imported("{\"skeleton\":{\"spine\":\"4.2.11\"},\"bones\":[{\"name\":\"root\"},"
                                "{\"name\":\"arm\",\"parent\":\"root\"}],"
                                "\"transform\":[{\"name\":\"one\",\"bone\":\"arm\",\"target\":\"root\"}]}",
                                "bone", &line) == REDDO2D_READ) &&
                  imported_has("transform one order 0 bones root.arm target root\n"),
              "a transform takes the one bone of its member bone");
    // the table is a few rows, and so its count fits an unsigned int
    for (unsigned int at = 0u; at < (unsigned int)(sizeof(s_quoted) / sizeof(s_quoted[0])); at += 1u)
    {
        cli_check((fixture_imported(s_quoted[at].json, "quoted", &line) == s_quoted[at].answer) &&
                      imported_has(s_quoted[at].part),
                  s_quoted[at].json);
    }
    quote_checked("");
    quote_checked("\n \t");
    static const unsigned char s_head[] = {0, 0, 0, 0, 0, 0, 0, 0, 7, '5', '.', '1', '2', '.', '3'};
    cli_check(spine_binary_version(s_head, sizeof(s_head)) == 512u,
              "a binary with a minor version of two digits has a version");
    static const unsigned char s_short[] = {0, 0, 0, 0, 0, 0, 0, 0, 4, '5', '.', '1'};
    cli_check((spine_binary_version(s_short, sizeof(s_short)) == 501u) &&
                  (spine_binary_version(s_short, sizeof(s_short) - 1u) == 0u),
              "a version of three bytes reads, and a version past the end of the file does not");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    versions_checked();
    notes_checked();
    return cli_on_check();
}
