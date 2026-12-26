// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_clipboard_test.c: the check of the clipboard of the keys. A copy keeps the keys with their lines, and a
// paste puts them onto the nodes that the check names. The skeleton that r2d keeps then stands for the new text, and an
// undo takes the paste back
#include "../../../../../ui/r2d/skeleton/skeleton_clipboard.h"
#include "../../../../../ui/r2d/skeleton/skeleton_held.h"
#include "../../../../../ui/r2d/skeleton/skeleton_text.h"
#include "skeleton_editor_check.h"

static R2dSkeletonClipboard s_clip;
static const char *s_key;

// Four bones, and attachments with 6 and 8 numbers. The lines 24 to 32 of this text have its keys
static const char s_pairs[] = "skeleton o\nfps 10\nbone root\nbone root.a x 4\nbone root.b x 4\nbone root.c x 4\n"
                              "bone root.d x 4\nslot root.band attachment band\nslot root.belt attachment belt\n"
                              "skin default\nattachment root.band.band boundingbox\nvertices 0 0 4 0 0 4\nend\n"
                              "attachment root.belt.belt boundingbox\nvertices 0 0 4 0 0 4\nend\n"
                              "attachment root.belt.strap boundingbox\nvertices 0 0 4 0 4 4 0 4\nend\n"
                              "attachment root.belt.flat region width 4 height 4\nend\nanimation walk\ntime 0\n"
                              "root.a.rotate(deg 1)\nroot.b.rotate(deg 2)\nroot.belt.deform(strap offset 2)\n"
                              "vertices 1 1 1 1 1 1\nroot.belt.deform(belt offset 2)\nvertices 5 5\ntime 1\n"
                              "root.c.translate(px 1 2)\nroot.d.translatex(px 3)\nend\n";

// A copy of keys of the pairs and its paste. It has the sorted lines of the keys with their count. Then come the names
// of the nodes that take the keys, and the time
typedef struct
{
    unsigned int lines[2];
    unsigned int count;
    const char *onto[2];
    double seconds;
} PairsUse;

// the new keys of a paste of the clipboard onto the nodes of the use at `context`
static unsigned int pairs_filled(const void *context, const Reddo2dSkeleton *skeleton, unsigned int animation,
                                 PlatformArray *keys, PlatformText *text)
{
    const PairsUse *const use = (const PairsUse *)context;
    unsigned int nodes[2];
    unsigned int count = 0u;
    for (unsigned int at = 0u; (at < 2u) && (use->onto[at] != NULL); at += 1u)
    {
        unsigned int node =
            EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = skeleton, .name = use->onto[at]);
        for (unsigned int each = 0u; each < skeleton->count.attachments; each += 1u)
        {
            node = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = skeleton->attachments[each].name,
                              .other = use->onto[at], .cap = REDDO2D_CHAIN_BYTES)
                       ? REDDO2D_SKELETON_PLACE(REDDO2D_NODE_ATTACHMENT, each)
                       : node;
        }
        nodes[count] = node;
        count += 1u;
    }
    return EMBED_CALL(r2d_skeleton_clipboard.pasted, R2dSkeletonClipboardCfg, .clip = &s_clip, .skeleton = skeleton,
                      .at = animation, .nodes_read = nodes, .nodes_count = count, .keys_out = keys, .text_out = text,
                      .owner = g_skeleton_owner);
}

// The keys of the clipboard pasted as `use` gives it: the count of the new keys, and the line of the last of them in
// `line`. The count is REDDO2D_NONE where the text does not take them
static unsigned int pairs_pasted(const PairsUse *use, unsigned int *line)
{
    double fps = 0.0;
    unsigned int lines[4] = {0u};
    unsigned int count = 0u;
    const unsigned int made = EMBED_CALL(r2d_skeleton_held.given, R2dSkeletonHeldCfg, .key = s_key, .animation = "walk",
                                         .fps_out = &fps, .fill = pairs_filled, .context = use);
    const int written =
        (made != 0u) &&
        EMBED_CALL(r2d_skeleton_held.edited, R2dSkeletonHeldCfg, .write = REDDO2D_DOPESHEET_MOVED,
                   .shift = use->seconds - s_clip.first, .factor = 1.0, .lines_out = lines, .lines_count_out = &count);
    r2d_skeleton_held.released();
    *line = (count != 0u) ? lines[count - 1u] : 0u;
    return ((made == 0u) || (written && (fps == 10.0))) ? made : REDDO2D_NONE;
}

// 1 where the copy and the paste of `use` make `made` new keys, and the text then has `body`. An undo gives the text of
// the copy back
static int pairs(PairsUse use, unsigned int made, const char *body)
{
    const int copied =
        EMBED_CALL(r2d_skeleton_clipboard.copied, R2dSkeletonClipboardCfg, .clip = &s_clip, .key = s_key,
                   .animation = "walk", .lines_read = use.lines, .lines_count = use.count, .owner = g_skeleton_owner) &&
        (s_clip.count == use.count);
    unsigned int line = 0u;
    const unsigned int count = copied ? pairs_pasted(&use, &line) : REDDO2D_NONE;
    const int right =
        (count == made) && view_holds(s_key, body) && ((made == 0u) || (skeleton_text_kept(s_key) != NULL));
    if (count != 0u)
    {
        view_input(s_key, &(ViewInput){.type = EDITOR_VIEW_KEY, .name = "undo"});
    }
    return right && view_holds(s_key, s_pairs);
}

// The bones, slots and attachments that a paste of keys goes onto
static void pairs_checked(void)
{
    static const char s_strap[] = "root.belt.deform(strap offset 2)\nvertices 1 1 1 1 1 1\n"
                                  "root.belt.deform(belt offset 2)\nvertices 5 5\n";
    cli_check(pairs((PairsUse){.lines = {24u, 25u}, .count = 2u, .onto = {"root.c", "root.d"}, .seconds = 0.5}, 2u,
                    "time 0.5\nroot.c.rotate(deg 1)\nroot.d.rotate(deg 2)\ntime 1\n"),
              "keys of two bones go onto two other bones in their order");
    cli_check(pairs((PairsUse){.lines = {24u, 25u}, .count = 2u, .onto = {"root.b"}, .seconds = 0.5}, 2u,
                    "time 0.5\nroot.a.rotate(deg 1)\nroot.b.rotate(deg 2)\ntime 1\n"),
              "keys of two bones stay on their bones where the selected bone is one of them");
    cli_check(pairs((PairsUse){.lines = {24u, 25u}, .count = 2u, .seconds = 0.5}, 2u,
                    "time 0.5\nroot.a.rotate(deg 1)\nroot.b.rotate(deg 2)\ntime 1\n"),
              "keys stay on their bones with no bone selected");
    cli_check(pairs((PairsUse){.lines = {24u, 25u}, .count = 2u, .onto = {"root.c"}, .seconds = 0.5}, 1u,
                    "time 0.5\nroot.c.rotate(deg 1)\ntime 1\n"),
              "one other bone takes the keys of the first bone");
    cli_check(pairs((PairsUse){.lines = {24u}, .count = 1u, .onto = {"root.c", "root.d"}, .seconds = 0.5}, 2u,
                    "time 0.5\nroot.c.rotate(deg 1)\nroot.d.rotate(deg 1)\ntime 1\n"),
              "a key of one bone goes onto each selected bone");
    cli_check(pairs((PairsUse){.lines = {28u}, .count = 1u, .onto = {"band"}, .seconds = 0.5}, 1u,
                    "time 0.5\nroot.band.deform(band offset 2)\nvertices 5 5\ntime 1\n"),
              "a deform key goes onto the attachment of another `slot`");
    cli_check(pairs((PairsUse){.lines = {28u}, .count = 1u, .onto = {"strap"}, .seconds = 0.0}, 1u,
                    "root.belt.deform(belt offset 2)\nvertices 5 5\nroot.belt.deform(strap offset 2)\nvertices 5 5\n"),
              "a deform key takes the place of the key of its new attachment, and the one that it came from stays");
    cli_check(pairs((PairsUse){.lines = {28u}, .count = 1u, .seconds = 0.0}, 1u, s_strap),
              "a deform key takes no key of another attachment of its `slot` away");
    cli_check(pairs((PairsUse){.lines = {26u}, .count = 1u, .onto = {"band"}, .seconds = 0.5}, 0u, s_strap) &&
                  pairs((PairsUse){.lines = {28u}, .count = 1u, .onto = {"flat"}, .seconds = 0.5}, 0u, s_strap),
              "an attachment with too few vertices takes no deform key");
    cli_check(pairs((PairsUse){.lines = {31u}, .count = 1u, .onto = {"root.d"}, .seconds = 0.5}, 0u, s_strap) &&
                  pairs((PairsUse){.lines = {31u}, .count = 1u, .onto = {"root.a"}, .seconds = 0.5}, 1u,
                        "time 0.5\nroot.a.translate(px 1 2)\n"),
              "a bone with X and Y apart takes no key that has them as one");
}

// a copy that finds no key, and a paste of a clipboard that has none
static void empty_checked(void)
{
    const PairsUse use = {.seconds = 0.5};
    unsigned int line = 0u;
    cli_check(pairs_pasted(&use, &line) == 0u, "a paste of an empty clipboard puts nothing in");
    const unsigned int key = 24u;
    const unsigned int none = 2u;
    (void)EMBED_CALL(r2d_skeleton_clipboard.copied, R2dSkeletonClipboardCfg, .clip = &s_clip, .key = s_key,
                     .animation = "walk", .lines_read = &key, .lines_count = 1u, .owner = g_skeleton_owner);
    cli_check(!EMBED_CALL(r2d_skeleton_clipboard.copied, R2dSkeletonClipboardCfg, .clip = &s_clip, .key = s_key,
                          .animation = "walk", .lines_read = &none, .lines_count = 1u, .owner = g_skeleton_owner) &&
                  (s_clip.count == 1u) && (pairs_pasted(&use, &line) == 1u) && (line == 31u) &&
                  view_holds(s_key, "time 0.5\nroot.a.rotate(deg 1)\ntime 1\n"),
              "a copy of no key leaves the clipboard");
    view_input(s_key, &(ViewInput){.type = EDITOR_VIEW_KEY, .name = "undo"});
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    static CheckRoom room;
    if (!room_begun(&room, "skeleton_clipboard_tree"))
    {
        return cli_on_check();
    }
    file_written("skel/pairs.skeleton", s_pairs);
    char key_text[NAME_MAX_LEN];
    s_key = view_opened("skel/pairs.skeleton", key_text);
    empty_checked();
    pairs_checked();
    view_ended(s_key);
    return room_ended(&room);
}
