// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_attachment_test.c: the check of a new attachment on a bone and on a `slot`. Each case gives the whole text that
// the change must give. The new text must read, with an empty `boundingbox` at the line of the call
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/edit.h"
#include "../../../ui/cli/cli_check.h"

// the cell of the tables of the check, at the alignment of a double, and the bytes of a text
#define CHECK_CELL_DOUBLES (1u << 16u)
#define CHECK_TEXT 2048u
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;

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

// the byte of the line `line` of `text` from 1, or its `length` for 0
static unsigned int line_byte(const char *text, unsigned int length, unsigned int line)
{
    unsigned int at = 0u;
    for (unsigned int passed = 1u; (line != 0u) && (passed < line) && (at < length); passed += 1u)
    {
        const char *const next = EMBED_CALL(memor.chr, MemoriaCfg, .src = text + at, .val = '\n', .bytes = length - at);
        // the line end lies inside the text of the check
        at = (next != EMBED_NULL) ? (unsigned int)(next - text) + 1u : length;
    }
    return (line != 0u) ? at : length;
}

// the type of the new attachment
static unsigned int s_type = REDDO2D_ATTACHMENT_BOUNDINGBOX;

// 1 where the new attachment of the bone `bone`, or of the `slot` `slot`, turns `text` into `expected`
static int boxed(const char *text, unsigned int slot, unsigned int bone, const char *expected)
{
    // a text of the check is under CHECK_TEXT
    const unsigned int length = (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = CHECK_TEXT);
    char change[CHECK_TEXT];
    char whole[CHECK_TEXT];
    unsigned int places[2] = {0u, 0u};
    unsigned int line = 0u;
    VerbaLinea out = mmgr_line_over(change, EMBED_SIZEOF(change));
    if (!text_read(text, length) ||
        !EMBED_CALL(reddo2d_edit.attachment_made, Reddo2dEditCfg, .skeleton_read = &s_skeleton, .options = s_type,
                    .text = text, .length = length, .slot = slot, .bone = bone, .out = &out, .places_out = places,
                    .lines_out = &line))
    {
        return 0;
    }
    const unsigned int from = line_byte(text, length, places[0]);
    const unsigned int to = line_byte(text, length, places[1]);
    VerbaLinea made = mmgr_line_over(whole, EMBED_SIZEOF(whole));
    (void)mmgr_line_put_n(&made, text, from);
    (void)mmgr_line_put_n(&made, change, out.at);
    (void)mmgr_line_put_n(&made, text + to, (embed_word)length - to);
    const embed_word bytes = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = expected, .cap = CHECK_TEXT);
    const int same =
        (made.at == bytes) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = whole, .other = expected, .bytes = bytes) == 0);
    // the new text is under CHECK_TEXT
    if (!same || !text_read(whole, (unsigned int)made.at))
    {
        return 0;
    }
    int found = 0;
    for (unsigned int at = 0u; at < s_skeleton.count.attachments; at += 1u)
    {
        const Reddo2dAttachment *const one = &s_skeleton.attachments[at];
        found = found || ((one->line == line) && (one->type == s_type) && (one->vertices == 0u));
    }
    return found;
}

// a mesh in the skin red, and its body
#define CHECK_MESHED "skeleton t\nbone root\nslot root.arm attachment m\nskin default\nend\nskin red\n"
#define CHECK_BODY "uvs 0 0 1 0 1 1\ntriangles 0 1 2\nvertices 0 0 4 0 4 4\nend\n"

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    static const char s_text[] = "skeleton t\nbone root\nbone root.arm\nslot root.hit attachment old color ff0000ff\n"
                                 "skin default\nattachment root.hit.old point\nend\n";
    cli_check(boxed(s_text, 0u, REDDO2D_NONE,
                    "skeleton t\nbone root\nbone root.arm\nslot root.hit attachment boundingbox color ff0000ff\n"
                    "skin default\nattachment root.hit.boundingbox boundingbox\nattachment root.hit.old point\nend\n"),
              "a slot shows its new box from the skin default");
    cli_check(boxed(s_text, REDDO2D_NONE, 1u,
                    "skeleton t\nbone root\nbone root.arm\nslot root.hit attachment old color ff0000ff\n"
                    "slot root.arm.boundingbox attachment boundingbox\n"
                    "skin default\nattachment root.arm.boundingbox.boundingbox boundingbox\n"
                    "attachment root.hit.old point\nend\n"),
              "a bone takes a new slot, the last in the draw order");
    cli_check(boxed("skeleton t\nbone root", REDDO2D_NONE, 0u,
                    "skeleton t\nbone root\nslot root.boundingbox attachment boundingbox\n"
                    "skin default\nattachment root.boundingbox.boundingbox boundingbox\nend\n"),
              "a file with no skin takes the skin default, after an open last line too");
    cli_check(boxed("skeleton t\nbone root\nskin girl\nend\nslot root.boundingbox", 0u, REDDO2D_NONE,
                    "skeleton t\nbone root\nskin default\nattachment root.boundingbox.boundingbox boundingbox\nend\n"
                    "skin girl\nend\nslot root.boundingbox attachment boundingbox\n"),
              "a skin before the slot takes the skin default before it");
    cli_check(boxed("skeleton t\nbone root\nslot root.boundingbox\nskin default\n"
                    "attachment root.boundingbox.boundingbox point\nend\n",
                    REDDO2D_NONE, 0u,
                    "skeleton t\nbone root\nslot root.boundingbox\nslot root.boundingbox2 attachment boundingbox\n"
                    "skin default\nattachment root.boundingbox2.boundingbox boundingbox\n"
                    "attachment root.boundingbox.boundingbox point\nend\n"),
              "a taken name takes a number");
    cli_check(!boxed(s_text, 9u, REDDO2D_NONE, s_text) && !boxed(s_text, REDDO2D_NONE, 9u, s_text),
              "a slot or a bone past its table is a refusal");
    static const unsigned int s_types[3] = {REDDO2D_ATTACHMENT_CLIPPING, REDDO2D_ATTACHMENT_PATH,
                                            REDDO2D_ATTACHMENT_POINT};
    static const char *const s_made[3] = {
        "skeleton t\nbone root\nslot root.clipping attachment clipping\nskin default\n"
        "attachment root.clipping.clipping clipping\nend\n",
        "skeleton t\nbone root\nslot root.path attachment path\nskin default\nattachment root.path.path path\nend\n",
        "skeleton t\nbone root\nslot root.point attachment point\nskin default\nattachment root.point.point point\n"
        "end\n"};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        s_type = s_types[at];
        cli_check(boxed("skeleton t\nbone root\n", REDDO2D_NONE, 0u, s_made[at]),
                  "New makes an empty clip, an empty path and a point");
    }
    s_type = REDDO2D_ATTACHMENT_LINKEDMESH;
    cli_check(boxed(CHECK_MESHED "attachment root.arm.m mesh path face width 8 height 4\n" CHECK_BODY "end\n", 0u,
                    REDDO2D_NONE,
                    "skeleton t\nbone root\nslot root.arm attachment m2\nskin default\nend\nskin red\n"
                    "attachment root.arm.m mesh path face width 8 height 4\n" CHECK_BODY
                    "attachment root.arm.m2 linkedmesh parent m skin red path face width 8 height 4\nend\n"),
              "New Linked Mesh goes after the mesh in its skin, with its image");
    cli_check(boxed("skeleton t\nbone root\nslot root.arm attachment \"left hand\"\nskin default\n"
                    "attachment \"root.arm.left hand\" mesh path face\n" CHECK_BODY "end\n",
                    0u, REDDO2D_NONE,
                    "skeleton t\nbone root\nslot root.arm attachment \"left hand2\"\nskin default\n"
                    "attachment \"root.arm.left hand\" mesh path face\n" CHECK_BODY
                    "attachment \"root.arm.left hand2\" linkedmesh parent \"left hand\" path face\nend\n"),
              "a new linked mesh keeps the quotes of a name with a blank");
    s_type = REDDO2D_ATTACHMENT_MESH;
    cli_check(!boxed(s_text, 0u, REDDO2D_NONE, s_text), "New makes no mesh");
    return cli_on_check();
}
