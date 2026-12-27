// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_duplicate_test.c: the check of Duplicate of a skin. Each case gives the options, and the run of the text that
// they must give. The check puts the run into the text, and the new text must read with the new skin at its line. A
// drop of a skin on another one follows, with the same options
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/edit.h"
#include "../../../ui/cli/cli_check.h"
#include "edit_tree_pieces_check.h"

// the cell of the tables of the check, at the alignment of a double, and the bytes of a text
#define CHECK_CELL_DOUBLES (1u << 16u)
#define CHECK_TEXT 4096u
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;

// A skin with a bone, a mesh and a path. The animation has two deform keys of the mesh and one of the path. The line 25
// is the line of the animation
static const char s_text[] = "skeleton t\n"
                             "bone root\n"
                             "bone root.hat skin true\n"
                             "slot root.body attachment body\n"
                             "slot root.line attachment line\n"
                             "skin default\n"
                             "attachment root.body.body region width 4 height 4\n"
                             "end\n"
                             "skin red bones root.hat\n"
                             "; the body\n"
                             "attachment root.body.body mesh color ff0000ff rotation 5 scaleX 2 wireframe true hull 3\n"
                             "uvs 0 0 1 0 0 1\n"
                             "triangles 0 1 2\n"
                             "vertices 0 0 4 0 0 4\n"
                             "end\n"
                             "attachment root.line.line path\n"
                             "vertices -1 0 0 0 1 0\n"
                             "vertices 9 0 10 0 11 0\n"
                             "end\n"
                             "attachment root.line.dot region\n"
                             "rect 0 0 4 4\n"
                             "end\n"
                             "end\n"
                             "event step\n"
                             "animation bend\n"
                             "time 0\n"
                             "root.body.deform(body skin red offset 2) curve stepped\n"
                             "vertices 2\n"
                             "; the rest\n"
                             "vertices 3\n"
                             "root.line.deform(line skin red)\n"
                             "vertices 1\n"
                             "time 1\n"
                             "root.body.deform(body skin red)\n"
                             "end\n";

// the new skin with no options, a copy of each line of the source
static const char s_whole[] =
    "skin red2 bones root.hat\n"
    "; the body\n"
    "attachment root.body.body mesh color ff0000ff rotation 5 scaleX 2 wireframe true hull 3\n"
    "uvs 0 0 1 0 0 1\n"
    "triangles 0 1 2\n"
    "vertices 0 0 4 0 0 4\n"
    "end\n"
    "attachment root.line.line path\n"
    "vertices -1 0 0 0 1 0\n"
    "vertices 9 0 10 0 11 0\n"
    "end\n"
    "attachment root.line.dot region\n"
    "rect 0 0 4 4\n"
    "end\n"
    "end\n";

// Linked meshes and Inherit deform with Duplicate keys. The key of the path alone takes a copy
static const char s_inherits[] = "skin red2 bones root.hat\n"
                                 "; the body\n"
                                 "attachment root.body.body linkedmesh parent body skin red color ff0000ff\n"
                                 "attachment root.line.line path\n"
                                 "vertices -1 0 0 0 1 0\n"
                                 "vertices 9 0 10 0 11 0\n"
                                 "end\n"
                                 "attachment root.line.dot region\n"
                                 "rect 0 0 4 4\n"
                                 "end\n"
                                 "end\n"
                                 "event step\n"
                                 "animation bend\n"
                                 "time 0\n"
                                 "root.body.deform(body skin red offset 2) curve stepped\n"
                                 "vertices 2\n"
                                 "; the rest\n"
                                 "vertices 3\n"
                                 "root.line.deform(line skin red)\n"
                                 "vertices 1\n"
                                 "root.line.deform(line skin red2)\n"
                                 "vertices 1\n";

// Linked meshes with no Inherit deform, Duplicate keys and Rename attachments. Each key takes a copy. The region of
// shapes has no image, and so it takes no new one
static const char s_owns[] =
    "skin red2 bones root.hat\n"
    "; the body\n"
    "attachment root.body.body linkedmesh parent body skin red timelines false color ff0000ff path red2/body\n"
    "attachment root.line.line path\n"
    "vertices -1 0 0 0 1 0\n"
    "vertices 9 0 10 0 11 0\n"
    "end\n"
    "attachment root.line.dot region\n"
    "rect 0 0 4 4\n"
    "end\n"
    "end\n"
    "event step\n"
    "animation bend\n"
    "time 0\n"
    "root.body.deform(body skin red offset 2) curve stepped\n"
    "vertices 2\n"
    "; the rest\n"
    "vertices 3\n"
    "root.body.deform(body skin red2 offset 2) curve stepped\n"
    "vertices 2\n"
    "vertices 3\n"
    "root.line.deform(line skin red)\n"
    "vertices 1\n"
    "root.line.deform(line skin red2)\n"
    "vertices 1\n"
    "time 1\n"
    "root.body.deform(body skin red)\n"
    "root.body.deform(body skin red2)\n";

// An animation before a skin with blanks in its name and a number at its end. The text has no line break at its end
static const char s_open[] = "skeleton t\n"
                             "bone root\n"
                             "slot root.line attachment line\n"
                             "animation bend\n"
                             "time 0\n"
                             "root.line.deform(line skin \"goblin girl 2\")\n"
                             "vertices 1\n"
                             "end\n"
                             "skin \"goblin girl 2\"\n"
                             "attachment root.line.line path\n"
                             "vertices -1 0 0 0 1 0 9 0 10 0 11 0\n"
                             "end\n"
                             "end";
static const char s_open_made[] = "root.line.deform(line skin \"goblin girl 3\")\n"
                                  "vertices 1\n"
                                  "end\n"
                                  "skin \"goblin girl 2\"\n"
                                  "attachment root.line.line path\n"
                                  "vertices -1 0 0 0 1 0 9 0 10 0 11 0\n"
                                  "end\n"
                                  "end\n"
                                  "skin \"goblin girl 3\"\n"
                                  "attachment root.line.line path\n"
                                  "vertices -1 0 0 0 1 0 9 0 10 0 11 0\n"
                                  "end\n"
                                  "end\n";

// a skin with a sequence and its key, then the lines that a duplicate puts
static const char s_played[] = "skeleton t\n"
                               "bone root\n"
                               "slot root.line attachment walk\n"
                               "skin red\n"
                               "attachment root.line.walk region path walk_ count 3\n"
                               "end\n"
                               "animation go\n"
                               "time 0\n"
                               "root.line.sequence(walk skin red pingpong 2 0.25)\n"
                               "end\n";
static const char s_played_made[] = "skin red2\n"
                                    "attachment root.line.walk region path walk_ count 3\n"
                                    "end\n"
                                    "animation go\n"
                                    "time 0\n"
                                    "root.line.sequence(walk skin red pingpong 2 0.25)\n"
                                    "root.line.sequence(walk skin red2 pingpong 2 0.25)\n";

// Two skins and the deform keys of one of them. The skin blue has a line of its own, and stands after the skin red
#define CHECK_RED                                                                                                      \
    "skin red bones root.hat\n"                                                                                        \
    "attachment root.body.body mesh hull 3\n"                                                                          \
    "uvs 0 0 1 0 0 1\n"                                                                                                \
    "triangles 0 1 2\n"                                                                                                \
    "vertices 0 0 4 0 0 4\n"                                                                                           \
    "end\n"                                                                                                            \
    "attachment root.line.dot region width 4 height 4\n"                                                               \
    "; the line\n"                                                                                                     \
    "attachment root.line.line path\n"                                                                                 \
    "vertices -1 0 0 0 1 0 9 0 10 0 11 0\n"                                                                            \
    "end\n"                                                                                                            \
    "end\n"
#define CHECK_BLUE                                                                                                     \
    "skin blue\n"                                                                                                      \
    "attachment root.line.line path\n"                                                                                 \
    "vertices 0 0 0 0 1 0 9 0 10 0 11 0\n"                                                                             \
    "end\n"
#define CHECK_HEAD                                                                                                     \
    "skeleton t\n"                                                                                                     \
    "bone root\n"                                                                                                      \
    "bone root.hat skin true\n"                                                                                        \
    "slot root.body attachment body\n"                                                                                 \
    "slot root.line attachment line\n"
#define CHECK_KEYS                                                                                                     \
    "animation bend\n"                                                                                                 \
    "time 0\n"                                                                                                         \
    "root.body.deform(body skin red offset 2)\n"                                                                       \
    "vertices 2\n"                                                                                                     \
    "root.line.deform(line skin red)\n"                                                                                \
    "vertices 1\n"                                                                                                     \
    "end\n"
static const char s_two[] = CHECK_HEAD CHECK_RED CHECK_BLUE "end\n" CHECK_KEYS;
static const char s_back[] = CHECK_HEAD CHECK_BLUE "end\n" CHECK_RED CHECK_KEYS;
// the attachments that the skin blue takes
static const char s_two_made[] = "attachment root.body.body mesh hull 3\n"
                                 "uvs 0 0 1 0 0 1\n"
                                 "triangles 0 1 2\n"
                                 "vertices 0 0 4 0 0 4\n"
                                 "end\n"
                                 "attachment root.line.dot region width 4 height 4\n";
static const char s_two_keyed[] = "attachment root.body.body mesh hull 3\n"
                                  "uvs 0 0 1 0 0 1\n"
                                  "triangles 0 1 2\n"
                                  "vertices 0 0 4 0 0 4\n"
                                  "end\n"
                                  "attachment root.line.dot region width 4 height 4\n"
                                  "end\n"
                                  "animation bend\n"
                                  "time 0\n"
                                  "root.body.deform(body skin red offset 2)\n"
                                  "vertices 2\n"
                                  "root.body.deform(body skin blue offset 2)\n"
                                  "vertices 2\n";
static const char s_two_linked[] =
    "attachment root.body.body linkedmesh parent body skin red timelines false path blue/body\n"
    "attachment root.line.dot region width 4 height 4 path blue/dot\n";

// the skin that takes a drop, REDDO2D_NONE for Duplicate, and the one attachment of the drop
static unsigned int s_into = REDDO2D_NONE;
static unsigned int s_alone = REDDO2D_NONE;

// the edit of the check on `args`: a drop on the skin `s_into`, or Duplicate
static int copy_made(const Reddo2dEditCfg *args)
{
    Reddo2dEditCfg own = *args;
    own.skin_to = s_into;
    own.attachment = s_alone;
    return (s_into != REDDO2D_NONE) ? reddo2d_edit_skin.merged(&own) : reddo2d_edit.skin_duplicated(&own);
}

// the `length` bytes of `text` read into the skeleton of the check: 1 where they read whole
static int text_read(const char *text, unsigned int length)
{
    Reddo2dSkeletonCounts counts;
    unsigned int line = 0u;
    if ((EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = text, .length = length,
                    .counts_out = &counts) != REDDO2D_READ) ||
        (EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts) > EMBED_SIZEOF(s_cell)))
    {
        return 0;
    }
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = s_cell, .skeleton = &s_skeleton);
    return EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = text, .length = length,
                      .skeleton = &s_skeleton, .owner = g_view_owner, .line_out = &line) == REDDO2D_READ;
}

// the byte of the start of the line `line` from 1 of the `length` bytes at `text`, the end of the text for 0
static embed_word line_byte(const char *text, embed_word length, unsigned int line)
{
    embed_word at = (line != 0u) ? 0u : length;
    for (unsigned int step = 1u; step < line; step += 1u)
    {
        const char *const end = EMBED_CALL(memor.chr, MemoriaCfg, .src = text + at, .val = '\n', .bytes = length - at);
        at = (end != EMBED_NULL) ? ((embed_word)(end - text) + 1u) : length;
    }
    return at;
}

// Duplicate of the skin `skin` of the `length` bytes at `text` with the options `options`. The new text must have `run`
// between the lines `from` and `to` of the text. The new text must read, with the new skin `name` at the line that the
// call gives
static int duplicated(const char *text, embed_word length, unsigned int skin, unsigned int options, const char *run,
                      unsigned int from, unsigned int to, const char *name)
{
    static char s_put[CHECK_TEXT];
    static char s_new[CHECK_TEXT];
    VerbaLinea out = mmgr_line_over(s_put, EMBED_SIZEOF(s_put));
    unsigned int places[2] = {REDDO2D_NONE, REDDO2D_NONE};
    char made[REDDO2D_CHAIN_BYTES];
    unsigned int line = 0u;
    // a text of the check is a few hundred bytes
    const unsigned int size = (unsigned int)length;
    if (!text_read(text, size) ||
        !EMBED_CALL(copy_made, Reddo2dEditCfg, .skeleton_read = &s_skeleton, .text = text, .length = size, .skin = skin,
                    .options = options, .out = &out, .places_out = places, .name_out = made, .lines_out = &line,
                    .owner = g_view_owner))
    {
        return 0;
    }
    VerbaLinea joined = mmgr_line_over(s_new, EMBED_SIZEOF(s_new));
    const embed_word after = line_byte(text, length, places[1]);
    (void)mmgr_line_put_n(&joined, text, line_byte(text, length, places[0]));
    (void)mmgr_line_put_n(&joined, s_put, out.at);
    (void)mmgr_line_put_n(&joined, text + after, length - after);
    (void)mmgr_line_finish(&joined);
    static char s_expected[CHECK_TEXT];
    VerbaLinea expected = mmgr_line_over(s_expected, EMBED_SIZEOF(s_expected));
    const embed_word rest = line_byte(text, length, to);
    (void)mmgr_line_put_n(&expected, text, line_byte(text, length, from));
    mmgr_line_put(&expected, run);
    (void)mmgr_line_put_n(&expected, text + rest, length - rest);
    (void)mmgr_line_finish(&expected);
    char named[REDDO2D_CHAIN_BYTES];
    pieces_carried_by(copy_made,
                      &(Reddo2dEditCfg){.skeleton_read = &s_skeleton,
                                        .text = text,
                                        .length = size,
                                        .skin = skin,
                                        .options = options,
                                        .name_out = named,
                                        .owner = g_view_owner},
                      s_new, REDDO2D_PIECES_COME);
    const int reads = text_read(s_new, (unsigned int)joined.at);
    const unsigned int found =
        EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = &s_skeleton, .name = name);
    return ((s_into != REDDO2D_NONE) ||
            EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = made, .other = name, .cap = EMBED_SIZEOF(made))) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_new, .other = s_expected, .cap = EMBED_SIZEOF(s_new)) &&
           reads && (found != REDDO2D_NONE) && (REDDO2D_SKELETON_KIND(found) == REDDO2D_SKELETON_SKIN) &&
           (s_skeleton.skins[REDDO2D_SKELETON_INDEX(found)].line == line);
}

// the place of the skin `name` of the text `text`
static unsigned int skin_of(const char *text, embed_word length, const char *name)
{
    // a text of the check is a few hundred bytes
    return text_read(text, (unsigned int)length)
               ? REDDO2D_SKELETON_INDEX(
                     EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = &s_skeleton, .name = name))
               : REDDO2D_NONE;
}

// the drops of the skin red on the skin blue, before it and after it in the text
static void merges_checked(void)
{
    const embed_word length = EMBED_SIZEOF(s_two) - 1u;
    unsigned int red = skin_of(s_two, length, "red");
    s_into = skin_of(s_two, length, "blue");
    cli_check(duplicated(s_two, length, red, 0u, s_two_made, 22u, 22u, "blue"),
              "a drop on a skin gives it each attachment that it does not have, at its end");
    cli_check(duplicated(s_two, length, red, REDDO2D_DUPLICATE_KEYS, s_two_keyed, 22u, 27u, "blue"),
              "Duplicate keys copies the keys of the attachments that go, and of no other one");
    cli_check(duplicated(s_two, length, red, REDDO2D_DUPLICATE_LINKED | REDDO2D_DUPLICATE_RENAME, s_two_linked, 22u,
                         22u, "blue"),
              "a drop takes Linked meshes and Rename attachments");
    // the last case read the new text, and the places of the skin red stay
    (void)text_read(s_two, (unsigned int)length);
    for (unsigned int at = 0u; at < s_skeleton.count.attachments; at += 1u)
    {
        s_alone = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_skeleton.attachments[at].name, .other = "dot",
                             .cap = REDDO2D_CHAIN_BYTES)
                      ? at
                      : s_alone;
    }
    cli_check(
        duplicated(s_two, length, red, 0u, "attachment root.line.dot region width 4 height 4\n", 22u, 22u, "blue"),
        "a drop of one attachment takes that one alone");
    s_alone = REDDO2D_NONE;
    red = skin_of(s_back, EMBED_SIZEOF(s_back) - 1u, "red");
    s_into = skin_of(s_back, EMBED_SIZEOF(s_back) - 1u, "blue");
    cli_check(duplicated(s_back, EMBED_SIZEOF(s_back) - 1u, red, 0u, s_two_made, 10u, 10u, "blue"),
              "the skin that takes the drop can stand before the other one");
    char put[CHECK_TEXT];
    VerbaLinea out = mmgr_line_over(put, EMBED_SIZEOF(put));
    unsigned int places[2] = {0u, 0u};
    unsigned int line = 0u;
    cli_check(text_read(s_two, (unsigned int)length) &&
                  !EMBED_CALL(reddo2d_edit_skin.merged, Reddo2dEditCfg, .skeleton_read = &s_skeleton, .text = s_two,
                              .length = (unsigned int)length, .skin = red, .skin_to = red, .attachment = REDDO2D_NONE,
                              .out = &out, .places_out = places, .lines_out = &line, .owner = g_view_owner),
              "a skin takes no drop of its own");
    s_into = REDDO2D_NONE;
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    const embed_word length = EMBED_SIZEOF(s_text) - 1u;
    cli_check(duplicated(s_text, length, 1u, 0u, s_whole, 24u, 24u, "red2"),
              "a duplicate has each line of the skin, after the last skin, with the first free number from 2");
    cli_check(duplicated(s_text, length, 1u, REDDO2D_DUPLICATE_INHERIT, s_whole, 24u, 24u, "red2"),
              "Inherit deform changes nothing with no Linked meshes");
    cli_check(duplicated(s_text, length, 1u,
                         REDDO2D_DUPLICATE_LINKED | REDDO2D_DUPLICATE_INHERIT | REDDO2D_DUPLICATE_KEYS, s_inherits, 24u,
                         33u, "red2"),
              "a linked mesh that inherits takes no copy of the keys, and a path takes one");
    cli_check(duplicated(s_text, length, 1u,
                         REDDO2D_DUPLICATE_LINKED | REDDO2D_DUPLICATE_KEYS | REDDO2D_DUPLICATE_RENAME, s_owns, 24u, 35u,
                         "red2"),
              "a linked mesh with its own keys takes a copy of each, and each image is in the folder of the skin");
    cli_check(
        duplicated(s_open, EMBED_SIZEOF(s_open) - 1u, 0u, REDDO2D_DUPLICATE_KEYS, s_open_made, 8u, 0u, "goblin girl 3"),
        "a name with blanks stands in quotes, and a number at its end gives way to the next");
    cli_check(
        duplicated(s_played, EMBED_SIZEOF(s_played) - 1u, 0u, REDDO2D_DUPLICATE_KEYS, s_played_made, 7u, 10u, "red2"),
        "a duplicate takes a copy of the keys of a sequence");
    char put[16];
    VerbaLinea out = mmgr_line_over(put, EMBED_SIZEOF(put));
    unsigned int places[2] = {0u, 0u};
    char made[REDDO2D_CHAIN_BYTES];
    unsigned int line = 0u;
    cli_check(text_read(s_text, (unsigned int)length) &&
                  !EMBED_CALL(reddo2d_edit.skin_duplicated, Reddo2dEditCfg, .skeleton_read = &s_skeleton,
                              .text = s_text, .length = (unsigned int)length, .skin = 1u, .out = &out,
                              .places_out = places, .name_out = made, .lines_out = &line, .owner = g_view_owner),
              "a full line refuses the duplicate");
    merges_checked();
    cli_check((s_pieces_put != 0u) && (s_pieces_left == 0u), "no copy needs a read of the whole text");
    return cli_on_check();
}
