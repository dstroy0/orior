// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine_version_test.c: the check of the versions of a file of Spine and of the notes of its import. A version
// after 4.3, and a file with no version, read as 4.3 with a note. A number and a truth in quotes read as themselves.
// The bytes of a binary tell its version, and no JSON reads as a binary.
//
// A member that the import does not know gives one note for each name of a table, with its line. The head of a file
// before version 3.8 has no place, and the box of the setup pose closes it.
//
// A file that does not read keeps the folder of the images of its head, and a binary gives the byte of its refusal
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
// whether the head of the last file has its place and its size
static unsigned int s_placed;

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
                                           .notes_out = &notes, .late_out = &s_late, .boxed_out = &s_placed);
    text_kept(&notes, s_notes);
    text_kept(&text, s_text);
    return answer;
}

// The `length` bytes at `file` imported to a refusal. The answer is the byte of that refusal. The folder of the images
// of the head goes into `images`, REDDO2D_CHAIN_BYTES bytes
static unsigned int byte_refused(const void *file, unsigned int length, char *images)
{
    PlatformText text;
    unsigned int line = 0u;
    unsigned int byte = 1u;
    platform_text_begun(&text, CHECK_TEXT, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    // the text of the call holds each byte of the file
    const unsigned int answer = EMBED_CALL(
        reddo2d_spine.imported, Reddo2dSpineCfg, .text = (const char *)file, .length = length, .name = "refused",
        .text_out = &text, .owner = g_view_owner, .line_out = &line, .byte_out = &byte, .images_out = images);
    cli_check((answer != REDDO2D_READ) && (platform_text_size(&text) == 0ULL), "a damaged file refuses");
    platform_text_ended(&text);
    return byte;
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
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = part, .cap = CHECK_TEXT);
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
    VerbaLinea line = {json, EMBED_SIZEOF(json), 0ULL};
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
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_notes, .other = notes, .cap = EMBED_SIZEOF(s_notes));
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
    cli_check((bytes_imported(s_binary53, EMBED_SIZEOF(s_binary53), "late", &line) == REDDO2D_READ) && (s_late == 1u) &&
                  imported_has("skeleton late\nx 0\ny 0\n") &&
                  notes_are("0: the version is not one that the import knows, and it reads as 4.3: 5.3.01\n"),
              "a binary of a version after 4.3 reads as 4.3, with a note that names no line");
    cli_check((bytes_imported(s_binary53, 40u, "early", &line) != REDDO2D_READ) && (s_late == 1u) &&
                  (s_text[0] == '\0'),
              "a binary of a version after 4.3 that does not read is late too");
}

// A skeleton of the version `version_` with the constraint `physics_` and a key of its mix that gives no value
#define CHECK_MIX(version_, physics_)                                                                                  \
    "{\"skeleton\":{\"spine\":\"" version_ "\"},\"bones\":[{\"name\":\"root\"}]," physics_                             \
    ",\"animations\":{\"walk\":{\"physics\":{\"sway\":{\"mix\":[{\"time\":1}]}}}}}"

// a skeleton of the version `version_` whose animation gives the draw order as `draworder`
#define CHECK_ORDER(version_)                                                                                          \
    "{\"skeleton\":{\"spine\":\"" version_ "\"},\"bones\":[{\"name\":\"root\"}],"                                      \
    "\"slots\":[{\"name\":\"low\",\"bone\":\"root\"},{\"name\":\"high\",\"bone\":\"root\"}],"                          \
    "\"animations\":{\"walk\":{\"draworder\":[{\"time\":1,\"offsets\":[{\"slot\":\"low\",\"offset\":1}]}]}}}"

// the defaults and the names that the ruleset of a version gives, where two versions differ
static void rulesets_checked(void)
{
    unsigned int line = 0u;
    cli_check((fixture_imported(CHECK_MIX("4.2.11", "\"physics\":[{\"name\":\"sway\",\"bone\":\"root\"}]"), "mix",
                                &line) == REDDO2D_READ) &&
                  imported_has("sway.mix(0)"),
              "a mix of physics with no value is 0 in version 4.2");
    cli_check((fixture_imported(
                   CHECK_MIX("4.3.01", "\"constraints\":[{\"type\":\"physics\",\"name\":\"sway\",\"bone\":\"root\"}]"),
                   "mix", &line) == REDDO2D_READ) &&
                  imported_has("sway.mix(1)"),
              "a mix of physics with no value is 1 in version 4.3");
    cli_check((fixture_imported(CHECK_ORDER("3.8.99"), "order", &line) == REDDO2D_READ) &&
                  imported_has("low.draworder(1)") && notes_are(""),
              "version 3.8 has a second name for the draw order");
    cli_check((fixture_imported(CHECK_ORDER("4.2.11"), "order", &line) == REDDO2D_READ) && !imported_has("draworder") &&
                  !notes_are(""),
              "version 4.2 does not have that name, and the import notes it");
}

// The versions that the import reads, those that it does not know, and the values that a JSON gives in quotes
static void versions_checked(void)
{
    unsigned int line = 0u;
    cli_check((fixture_imported(s_spine50, "late", &line) == REDDO2D_READ) &&
                  imported_has("bone root.arm x 2.5 skin true visible false\n"),
              "a version after 4.3 reads as 4.3, a number and a truth in quotes read, and a bone keeps visible");
    cli_check(imported_has("mixX 0 mixScaleX 0 "),
              "a transform that maps y and not x has the mix of x for y, which is 0, as the runtimes of Spine have it");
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
    for (unsigned int at = 0u; at < (unsigned int)(EMBED_SIZEOF(s_quoted) / EMBED_SIZEOF(s_quoted[0])); at += 1u)
    {
        cli_check((fixture_imported(s_quoted[at].json, "quoted", &line) == s_quoted[at].answer) &&
                      imported_has(s_quoted[at].part),
                  s_quoted[at].json);
    }
    quote_checked("");
    quote_checked("\n \t");
    static const unsigned char s_head[] = {0, 0, 0, 0, 0, 0, 0, 0, 7, '5', '.', '1', '2', '.', '3'};
    cli_check(spine_binary_version(s_head, EMBED_SIZEOF(s_head)) == 512u,
              "a binary with a minor version of two digits has a version");
    static const unsigned char s_short[] = {0, 0, 0, 0, 0, 0, 0, 0, 4, '5', '.', '1'};
    cli_check((spine_binary_version(s_short, EMBED_SIZEOF(s_short)) == 501u) &&
                  (spine_binary_version(s_short, EMBED_SIZEOF(s_short) - 1u) == 0u),
              "a version of three bytes reads, and a version past the end of the file does not");
}

// the bones, the `slot` and the region of a JSON of the head, whose version and size come before them
#define CHECK_BODY                                                                                                     \
    "\"bones\":[{\"name\":\"root\",\"x\":10}],\"slots\":[{\"name\":\"body\",\"bone\":\"root\",\"attachment\":\"art\"}" \
    "],"                                                                                                               \
    "\"skins\":{\"default\":{\"body\":{\"art\":{\"y\":50,\"rotation\":-90,\"width\":100,\"height\":40}}}}}"

// The JSON `json` imported and then closed by the box of its setup pose. 1 where both read and the text ends in `tail`
static int box_closed(const char *json, const char *tail)
{
    PlatformText text;
    unsigned int line = 0u;
    unsigned int placed = 1u;
    platform_text_begun(&text, CHECK_TEXT, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    const unsigned int length = (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = json, .cap = CHECK_TEXT);
    const unsigned int answer =
        EMBED_CALL(reddo2d_spine.imported, Reddo2dSpineCfg, .text = json, .length = length, .name = "boxed",
                   .text_out = &text, .owner = g_view_owner, .line_out = &line, .boxed_out = &placed);
    const unsigned int closed =
        EMBED_CALL(reddo2d_spine.boxed, Reddo2dSpineCfg, .text_out = &text, .owner = g_view_owner, .line_out = &line);
    text_kept(&text, s_text);
    const embed_word size = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_text, .cap = CHECK_TEXT);
    const embed_word bytes = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = tail, .cap = CHECK_TEXT);
    return (answer == REDDO2D_READ) && (closed == REDDO2D_READ) && (placed == 0u) && (size > bytes) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = &s_text[size - bytes], .other = tail, .cap = CHECK_TEXT);
}

// whether the box of the setup pose of the JSON `json` is past its range, and the text of its import stays as it is
static int box_refused(const char *json)
{
    PlatformText text;
    unsigned int line = 0u;
    unsigned int placed = 1u;
    platform_text_begun(&text, CHECK_TEXT, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    const unsigned int length = (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = json, .cap = CHECK_TEXT);
    const unsigned int answer =
        EMBED_CALL(reddo2d_spine.imported, Reddo2dSpineCfg, .text = json, .length = length, .name = "wide",
                   .text_out = &text, .owner = g_view_owner, .line_out = &line, .boxed_out = &placed);
    const unsigned long long size = platform_text_size(&text);
    const unsigned int closed =
        EMBED_CALL(reddo2d_spine.boxed, Reddo2dSpineCfg, .text_out = &text, .owner = g_view_owner, .line_out = &line);
    const unsigned long long after = platform_text_size(&text);
    platform_text_ended(&text);
    return (answer == REDDO2D_READ) && (closed == REDDO2D_RANGE) && (after == size);
}

// A skeleton of version 3.7 with no place, whose bone has the keys `bone_` and whose region is `width_` across
#define CHECK_WIDE(bone_, width_)                                                                                      \
    "{\"skeleton\":{\"spine\":\"3.7.94\"},\"bones\":[{\"name\":\"root\"," bone_ "}],\"slots\":[{\"name\":\"body\","    \
    "\"bone\":\"root\",\"attachment\":\"art\"}],\"skins\":{\"default\":{\"body\":{\"art\":{\"width\":" width_          \
    ",\"height\":40}}}}}"

// The body of CHECK_BODY with the skins `skins_`, and the region of that body with the height `height_`
#define CHECK_SKINS(skins_)                                                                                            \
    "{\"skeleton\":{\"spine\":\"3.7.94\"},\"bones\":[{\"name\":\"root\",\"x\":10}],\"slots\":[{\"name\":\"body\","     \
    "\"bone\":\"root\",\"attachment\":\"art\"}],\"skins\":" skins_ "}"
#define CHECK_ART(height_) "\"body\":{\"art\":{\"y\":50,\"rotation\":-90,\"width\":100,\"height\":" height_ "}}"

// The place and the size of the head, by the version of the file and by the box of the setup pose
static void head_checked(void)
{
    static const char s_early[] = "{\"skeleton\":{\"spine\":\"3.7.94\",\"width\":4,\"height\":4}," CHECK_BODY;
    static const char s_flat[] = "{\"skeleton\":{\"spine\":\"3.7.94\",\"width\":0,\"height\":4}," CHECK_BODY;
    static const char s_empty[] = "{\"skeleton\":{\"spine\":\"3.7.94\"},\"bones\":[{\"name\":\"root\"}]}";
    unsigned int line = 0u;
    cli_check((fixture_imported(s_early, "early", &line) == REDDO2D_READ) && (s_placed == 0u) &&
                  imported_has("skeleton early\nsize 4 4\nbone "),
              "a head before version 3.8 with a size has no place in the text");
    cli_check((fixture_imported("{\"skeleton\":{\"spine\":\"3.8.99\",\"width\":4,\"height\":4},"
                                "\"bones\":[{\"name\":\"root\"}]}",
                                "late", &line) == REDDO2D_READ) &&
                  (s_placed == 1u) && imported_has("skeleton late\nx 0\ny -4\nsize 4 4\n"),
              "a head of version 3.8 with no place is at 0");
    cli_check((fixture_imported("{\"skeleton\":{\"spine\":\"3.7.94\",\"x\":1,\"width\":4,\"height\":4},"
                                "\"bones\":[{\"name\":\"root\"}]}",
                                "given", &line) == REDDO2D_READ) &&
                  (s_placed == 1u) && imported_has("skeleton given\nx 1\ny -4\nsize 4 4\n"),
              "a head before version 3.8 keeps a place that it gives");
    cli_check(box_closed(s_early, "x -10\ny -100\nsize 40 100\n"), "the box of the setup pose closes a head");
    cli_check(box_closed(s_flat, "x -10\ny -100\nsize 40 100\n"), "the box closes a head whose width is 0");
    cli_check(box_closed(s_empty, "bone root\nsize 1 1\n"), "a skeleton with no box gets a size of 1");
    cli_check(box_closed(CHECK_SKINS("{\"default\":{},\"bare\":{},\"red\":{" CHECK_ART("40") "},\"wide\":{" CHECK_ART(
                             "80") "}}"),
                         "x -10\ny -100\nsize 40 100\n"),
              "where the default skin has no art, the first skin with art gives the box");
    cli_check(box_closed(CHECK_SKINS("{\"default\":{" CHECK_ART("40") "},\"wide\":{" CHECK_ART("80") "}}"),
                         "x -10\ny -100\nsize 40 100\n"),
              "where the default skin has art, no other skin gives the box");
    cli_check(box_closed(CHECK_WIDE("\"scaleX\":0.00001", "100"), "end\nsize 1 1\n"),
              "a box with a side that the head rounds to 0 is no box");
    cli_check(box_refused(CHECK_WIDE("\"scaleX\":1e15", "1e15")) &&
                  box_refused(CHECK_WIDE("\"scaleX\":1e15", "1e15,\"scaleX\":1e15")),
              "a box past the numbers of a skeleton is a refusal, and the text stays");
    PlatformText text;
    platform_text_begun(&text, CHECK_TEXT, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    mmgr_line_put(&text.line, "skeleton broken\nbones\n");
    cli_check((EMBED_CALL(reddo2d_spine.boxed, Reddo2dSpineCfg, .text_out = &text, .owner = g_view_owner,
                          .line_out = &line) != REDDO2D_READ) &&
                  (line == 2u) && (platform_text_size(&text) == EMBED_SIZEOF("skeleton broken\nbones\n") - 1u),
              "a text that does not read as a skeleton refuses at its line and stays as it is");
    platform_text_ended(&text);
}

// The folder of the images and the byte of files that do not read
static void refusal_checked(void)
{
    static const char s_damaged[] = "{\"skeleton\":{\"spine\":\"4.2.11\",\"images\":\"./art/\"},"
                                    "\"bones\":[{\"name\":\"root\",\"x\":\"wide\"}]}";
    char images[REDDO2D_CHAIN_BYTES];
    cli_check((byte_refused(s_damaged, EMBED_SIZEOF(s_damaged) - 1u, images) == 0u) &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = images, .other = "./art/", .cap = EMBED_SIZEOF(images)),
              "a JSON that does not read keeps the folder of its images, and it names no byte");
    cli_check((byte_refused("{\"skeleton\":", 12u, images) == 0u) && (images[0] == '\0'),
              "a JSON with no head names no folder of images");
    // The head of version 4.1: the hash and the version, the place and the size, then the mark of the data of the
    // editor. Then come the frames of a second, the images and the audio, and then no texts. The name of the one bone
    // passes the end
    static const unsigned char s_binary[] = {0, 0, 0,   0,   0,   0,   0,   0,   4, '4', '.', '1', 0,   0,    0,    0,
                                             0, 0, 0,   0,   0,   0,   0,   0,   0, 0,   0,   0,   1,   0x41, 0xf0, 0,
                                             0, 7, '.', '/', 'a', 'r', 't', '/', 0, 0,   1,   9,   'r', 'o'};
    cli_check((byte_refused(s_binary, EMBED_SIZEOF(s_binary), images) == 44u) &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = images, .other = "./art/", .cap = EMBED_SIZEOF(images)),
              "a binary that does not read names its byte, and keeps the folder of its images");
    cli_check((byte_refused(s_binary, 20u, images) == 20u) && (images[0] == '\0'),
              "a binary that ends in its head names its end");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    versions_checked();
    rulesets_checked();
    notes_checked();
    head_checked();
    refusal_checked();
    return cli_on_check();
}
