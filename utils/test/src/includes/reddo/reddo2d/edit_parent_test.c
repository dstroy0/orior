// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_parent_test.c: the check of Set Parent of an attachment. Each case gives the attachment, its new `slot`, skin
// and name, and the whole text that the move must give. The new text must read, with the attachment at the line of the
// call
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/edit.h"
#include "../../../ui/cli/cli_check.h"
#include "edit_tree_pieces_check.h"

// the cell of the tables of the check, at the alignment of a double, and the bytes of a text
#define CHECK_CELL_DOUBLES (1u << 16u)
#define CHECK_TEXT 4096u
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;

// The skin default has a mesh, a region with no body and a region of shapes. The skin girl has a mesh for the
// placeholder hair with a key of its own, and a linked mesh of the mesh of default
static const char s_text[] = "skeleton t\n"
                             "bone root\n"
                             "slot root.head attachment head color ffffffff\n"
                             "placeholder root.head.hair\n"
                             "slot root.hand\n"
                             "skin default\n"
                             "; the head\n"
                             "attachment root.head.head mesh color ff0000ff\n"
                             "uvs 0 0 1 0 0 1\n"
                             "triangles 0 1 2\n"
                             "vertices 0 0 4 0 0 4\n"
                             "end\n"
                             "attachment root.head.plain region width 4 height 4\n"
                             "attachment root.head.dot region\n"
                             "rect 0 0 4 4\n"
                             "end\n"
                             "end\n"
                             "skin girl\n"
                             "attachment root.head.hair mesh path girl/hair\n"
                             "uvs 0 0 1 0 0 1\n"
                             "triangles 0 1 2\n"
                             "vertices 0 0 4 0 0 4\n"
                             "end\n"
                             "attachment root.head.link linkedmesh parent head\n"
                             "end\n"
                             "skin boy\n"
                             "end\n"
                             "animation bend\n"
                             "time 0\n"
                             "root.head.attachment(head)\n"
                             "root.head.deform(head offset 2) curve stepped\n"
                             "vertices 2\n"
                             "root.head.deform(hair skin girl)\n"
                             "; the rest\n"
                             "vertices 1\n"
                             "time 1\n"
                             "root.head.attachment()\n"
                             "end\n";

// The mesh head on the placeholder hair of girl. The mesh there goes with its key, and what names the head follows it
static const char s_hair[] = "skeleton t\n"
                             "bone root\n"
                             "slot root.head attachment hair color ffffffff\n"
                             "placeholder root.head.hair\n"
                             "slot root.hand\n"
                             "skin default\n"
                             "; the head\n"
                             "attachment root.head.plain region width 4 height 4\n"
                             "attachment root.head.dot region\n"
                             "rect 0 0 4 4\n"
                             "end\n"
                             "end\n"
                             "skin girl\n"
                             "attachment root.head.link linkedmesh parent hair skin girl\n"
                             "attachment root.head.hair mesh color ff0000ff path head\n"
                             "uvs 0 0 1 0 0 1\n"
                             "triangles 0 1 2\n"
                             "vertices 0 0 4 0 0 4\n"
                             "end\n"
                             "end\n"
                             "skin boy\n"
                             "end\n"
                             "animation bend\n"
                             "time 0\n"
                             "root.head.attachment(hair)\n"
                             "root.head.deform(hair skin girl offset 2) curve stepped\n"
                             "vertices 2\n"
                             "time 1\n"
                             "root.head.attachment()\n"
                             "end\n";

// the start and the end of the text that no move of the region changes, up to the skin default and from its last `end`
#define CHECK_FRONT                                                                                                    \
    "skeleton t\n"                                                                                                     \
    "bone root\n"                                                                                                      \
    "slot root.head attachment head color ffffffff\n"                                                                  \
    "placeholder root.head.hair\n"                                                                                     \
    "slot root.hand\n"                                                                                                 \
    "skin default\n"                                                                                                   \
    "; the head\n"                                                                                                     \
    "attachment root.head.head mesh color ff0000ff\n"                                                                  \
    "uvs 0 0 1 0 0 1\n"                                                                                                \
    "triangles 0 1 2\n"                                                                                                \
    "vertices 0 0 4 0 0 4\n"                                                                                           \
    "end\n"
#define CHECK_GIRL                                                                                                     \
    "skin girl\n"                                                                                                      \
    "attachment root.head.hair mesh path girl/hair\n"                                                                  \
    "uvs 0 0 1 0 0 1\n"                                                                                                \
    "triangles 0 1 2\n"                                                                                                \
    "vertices 0 0 4 0 0 4\n"                                                                                           \
    "end\n"                                                                                                            \
    "attachment root.head.link linkedmesh parent head\n"                                                               \
    "end\n"
#define CHECK_KEYS                                                                                                     \
    "animation bend\n"                                                                                                 \
    "time 0\n"                                                                                                         \
    "root.head.attachment(head)\n"                                                                                     \
    "root.head.deform(head offset 2) curve stepped\n"                                                                  \
    "vertices 2\n"                                                                                                     \
    "root.head.deform(hair skin girl)\n"                                                                               \
    "; the rest\n"                                                                                                     \
    "vertices 1\n"                                                                                                     \
    "time 1\n"                                                                                                         \
    "root.head.attachment()\n"                                                                                         \
    "end\n"

// the region plain on the empty placeholder hair of boy, which keeps its image in `path`
static const char s_plain[] = CHECK_FRONT "attachment root.head.dot region\n"
                                          "rect 0 0 4 4\n"
                                          "end\n"
                                          "end\n" CHECK_GIRL "skin boy\n"
                                          "attachment root.head.hair region width 4 height 4 path plain\n"
                                          "end\n" CHECK_KEYS;
// the region of shapes in another `slot`, with its body and no `path`
static const char s_dot[] = CHECK_FRONT "attachment root.head.plain region width 4 height 4\n"
                                        "end\n" CHECK_GIRL "skin boy\n"
                                        "attachment root.hand.glove region\n"
                                        "rect 0 0 4 4\n"
                                        "end\n"
                                        "end\n" CHECK_KEYS;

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

// the attachment `name` of the skin `skin` and the `slot` `slot` of the skeleton of the check
static unsigned int attachment_found(unsigned int skin, unsigned int slot, const char *name)
{
    return EMBED_CALL(reddo2d_skeleton.attachment, Reddo2dSkeletonCfg, .skeleton_read = &s_skeleton, .name = name,
                      .skin = skin, .slot = slot);
}

// Set Parent of the attachment `from` of the skin `owner` and the first `slot`, onto the name `to` of the skin `skin`
// and the `slot` `slot`. 1 where the text changes to `whole`, and `whole` reads with the attachment at its line
static int parented_in(const char *text, embed_word length, unsigned int options, unsigned int owner, const char *from,
                       unsigned int skin, unsigned int slot, const char *to, const char *whole)
{
    static char s_put[CHECK_TEXT];
    static char s_new[CHECK_TEXT];
    VerbaLinea out = mmgr_line_over(s_put, EMBED_SIZEOF(s_put));
    unsigned int places[2] = {REDDO2D_NONE, REDDO2D_NONE};
    unsigned int line = 0u;
    // a text of the check is a few hundred bytes
    const unsigned int size = (unsigned int)length;
    if (!text_read(text, size) ||
        !EMBED_CALL(reddo2d_edit.attachment_parented, Reddo2dEditCfg, .skeleton_read = &s_skeleton, .text = text,
                    .length = size, .attachment = attachment_found(owner, 0u, from), .skin = skin, .slot = slot,
                    .value_word = to, .options = options, .out = &out, .places_out = places, .lines_out = &line,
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
    const unsigned int source = attachment_found(owner, 0u, from);
    const int goes = s_skeleton.skins[skin].end_line > s_skeleton.attachments[source].line;
    pieces_carried_by(reddo2d_edit.attachment_parented,
                      &(Reddo2dEditCfg){.skeleton_read = &s_skeleton,
                                        .text = text,
                                        .length = size,
                                        .attachment = source,
                                        .skin = skin,
                                        .slot = slot,
                                        .value_word = to,
                                        .options = options,
                                        .owner = g_view_owner},
                      s_new, goes ? REDDO2D_PIECES_GO : REDDO2D_PIECES_COME);
    const int same =
        EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_new, .other = whole, .cap = EMBED_SIZEOF(s_new)) != EMBED_FALSE;
    const int reads = text_read(s_new, (unsigned int)joined.at);
    const unsigned int found = reads ? attachment_found(skin, slot, to) : REDDO2D_NONE;
    return same && (found != REDDO2D_NONE) && (s_skeleton.attachments[found].line == line);
}

// 1 where Set Parent of `parented_in` refuses
static int refused_in(const char *text, embed_word length, unsigned int owner, const char *from, unsigned int skin,
                      unsigned int slot, const char *to)
{
    static char s_put[CHECK_TEXT];
    VerbaLinea out = mmgr_line_over(s_put, EMBED_SIZEOF(s_put));
    unsigned int places[2] = {REDDO2D_NONE, REDDO2D_NONE};
    unsigned int line = 0u;
    // a text of the check is a few hundred bytes
    const unsigned int size = (unsigned int)length;
    return text_read(text, size) &&
           !EMBED_CALL(reddo2d_edit.attachment_parented, Reddo2dEditCfg, .skeleton_read = &s_skeleton, .text = text,
                       .length = size, .attachment = attachment_found(owner, 0u, from), .skin = skin, .slot = slot,
                       .value_word = to, .out = &out, .places_out = places, .lines_out = &line, .owner = g_view_owner);
}

// the refusal of `refused_in` in the text of the check
static int refused(unsigned int owner, const char *from, unsigned int skin, unsigned int slot, const char *to)
{
    return refused_in(s_text, EMBED_SIZEOF(s_text) - 1u, owner, from, skin, slot, to);
}

// the move of `parented_in` in the text of the check, with no options
static int parented(unsigned int owner, const char *from, unsigned int skin, unsigned int slot, const char *to,
                    const char *whole)
{
    return parented_in(s_text, EMBED_SIZEOF(s_text) - 1u, 0u, owner, from, skin, slot, to, whole);
}

// A region with a transform for the placeholder of girl, and a region of `default` with a transform of its own
static const char s_place[] = "skeleton t\n"
                              "bone root\n"
                              "slot root.head\n"
                              "skin default\n"
                              "attachment root.head.cap region x 1 path \"red cap\" rotation 5 width 4 height 4\n"
                              "end\n"
                              "skin girl\n"
                              "attachment root.head.hat region width 8 scaleX 2 y -3 height 8 path crown\n"
                              "end\n";
// the region with the transform of the region that goes, and then with its own
static const char s_taken[] = "skeleton t\n"
                              "bone root\n"
                              "slot root.head\n"
                              "skin default\n"
                              "end\n"
                              "skin girl\n"
                              "attachment root.head.hat region path \"red cap\" width 4 height 4 scaleX 2 y -3\n"
                              "end\n";
static const char s_own[] = "skeleton t\n"
                            "bone root\n"
                            "slot root.head\n"
                            "skin default\n"
                            "end\n"
                            "skin girl\n"
                            "attachment root.head.hat region x 1 path \"red cap\" rotation 5 width 4 height 4\n"
                            "end\n";

// A mesh and its linked mesh in another skin, each with a deform key and a sequence key. Then comes the text after a
// move of the mesh to the slot root.b, and after a move of the linked mesh. In the last two texts that slot has the
// name of the linked mesh, and takes the mesh
static const char s_family[] =
    "skeleton t\n"
    "bone root\n"
    "slot root.a attachment m\n"
    "slot root.b\n"
    "skin default\n"
    "attachment root.a.m mesh path face width 8 height 4 count 2\n"
    "uvs 0 0 1 0 1 1\n"
    "triangles 0 1 2\n"
    "vertices 0 0 4 0 4 4\n"
    "end\n"
    "end\n"
    "skin red\n"
    "attachment root.a.n linkedmesh parent m timelines false path face width 8 height 4 count 2\n"
    "end\n"
    "animation w\n"
    "time 0\n"
    "root.a.deform(m skin default)\n"
    "vertices 1 2\n"
    "root.a.sequence(m skin default hold 1 0)\n"
    "root.a.deform(n skin red)\n"
    "vertices 3 4\n"
    "root.a.sequence(n skin red loop 0 0.1)\n"
    "end\n";
static const char s_family_moved[] =
    "skeleton t\n"
    "bone root\n"
    "slot root.a attachment m\n"
    "slot root.b\n"
    "skin default\n"
    "attachment root.b.face mesh path face width 8 height 4 count 2\n"
    "uvs 0 0 1 0 1 1\n"
    "triangles 0 1 2\n"
    "vertices 0 0 4 0 4 4\n"
    "end\n"
    "end\n"
    "skin red\n"
    "attachment root.a.n linkedmesh parent face timelines false path face width 8 height 4 count 2 "
    "skin default slot root.b\n"
    "end\n"
    "animation w\n"
    "time 0\n"
    "root.b.deform(face skin default)\n"
    "vertices 1 2\n"
    "root.b.sequence(face skin default hold 1 0)\n"
    "root.a.deform(n skin red)\n"
    "vertices 3 4\n"
    "root.a.sequence(n skin red loop 0 0.1)\n"
    "end\n";
static const char s_family_linked[] =
    "skeleton t\n"
    "bone root\n"
    "slot root.a attachment m\n"
    "slot root.b\n"
    "skin default\n"
    "attachment root.a.m mesh path face width 8 height 4 count 2\n"
    "uvs 0 0 1 0 1 1\n"
    "triangles 0 1 2\n"
    "vertices 0 0 4 0 4 4\n"
    "end\n"
    "end\n"
    "skin red\n"
    "attachment root.b.n linkedmesh parent m timelines false path face width 8 height 4 count 2 slot root.a\n"
    "end\n"
    "animation w\n"
    "time 0\n"
    "root.a.deform(m skin default)\n"
    "vertices 1 2\n"
    "root.a.sequence(m skin default hold 1 0)\n"
    "root.b.deform(n skin red)\n"
    "vertices 3 4\n"
    "root.b.sequence(n skin red loop 0 0.1)\n"
    "end\n";
static const char s_full[] = "skeleton t\n"
                             "bone root\n"
                             "slot root.a attachment m\n"
                             "slot root.b\n"
                             "skin default\n"
                             "attachment root.a.m mesh path face width 8 height 4\n"
                             "uvs 0 0 1 0 1 1\n"
                             "triangles 0 1 2\n"
                             "vertices 0 0 4 0 4 4\n"
                             "end\n"
                             "end\n"
                             "skin red\n"
                             "attachment root.a.n linkedmesh parent m path face\n"
                             "attachment root.b.n point\n"
                             "end\n";
static const char s_full_moved[] = "skeleton t\n"
                                   "bone root\n"
                                   "slot root.a attachment m\n"
                                   "slot root.b\n"
                                   "skin default\n"
                                   "attachment root.b.face mesh path face width 8 height 4\n"
                                   "uvs 0 0 1 0 1 1\n"
                                   "triangles 0 1 2\n"
                                   "vertices 0 0 4 0 4 4\n"
                                   "end\n"
                                   "end\n"
                                   "skin red\n"
                                   "attachment root.a.n linkedmesh parent face path face skin default slot root.b\n"
                                   "attachment root.b.n point\n"
                                   "end\n";

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check(parented(0u, "head", 1u, 0u, "hair", s_hair),
              "a mesh takes the place of the mesh of the skin, and its keys, its linked mesh and its slot follow it");
    cli_check(parented(0u, "plain", 2u, 0u, "hair", s_plain),
              "a region with no body goes on an empty placeholder and keeps its image");
    cli_check(parented(0u, "dot", 2u, 1u, "glove", s_dot),
              "a region of shapes goes to another slot with its body and no `path`");
    cli_check(
        parented_in(s_place, EMBED_SIZEOF(s_place) - 1u, REDDO2D_PARENT_TRANSFORM, 0u, "cap", 1u, 0u, "hat", s_taken),
        "a region takes the transform of the region that goes, and keeps its other keys");
    cli_check(parented_in(s_place, EMBED_SIZEOF(s_place) - 1u, 0u, 0u, "cap", 1u, 0u, "hat", s_own),
              "with no option a region keeps its own transform");
    cli_check(refused(1u, "hair", 1u, 0u, "hair"), "an attachment at its new place is a refusal");
    cli_check(refused(0u, "plain", 0u, 0u, "head"), "the parent of a linked mesh does not go for another");
    cli_check(refused(0u, "none", 1u, 0u, "hair"), "a place past the attachments is a refusal");
    cli_check(parented_in(s_full, EMBED_SIZEOF(s_full) - 1u, 0u, 0u, "m", 0u, 1u, "face", s_full_moved),
              "a mesh goes to a slot that has the name of its linked mesh");
    cli_check(parented_in(s_family, EMBED_SIZEOF(s_family) - 1u, 0u, 0u, "m", 0u, 1u, "face", s_family_moved),
              "a linked mesh stays where its mesh goes to another slot, and names that slot");
    cli_check(parented_in(s_family, EMBED_SIZEOF(s_family) - 1u, 0u, 1u, "n", 1u, 1u, "n", s_family_linked),
              "a linked mesh goes to another slot alone, and names the slot of its mesh");
    cli_check((s_pieces_put != 0u) && (s_pieces_left == 0u), "no move needs a read of the whole text");
    return cli_on_check();
}
