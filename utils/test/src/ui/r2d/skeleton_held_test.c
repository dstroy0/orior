// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_held_test.c: the check of the keys that a press of the Dopesheet holds. An edit writes the lines that change
// into the view, and the cursor stays on its line. The skeleton that r2d keeps then stands for the text with no read of
// it, and it equals a fresh read. A key that comes onto another key takes its place, and the drag gives that key back.
//
// A text that changes under the hold takes no edit. A drag that copies puts new keys in and leaves the keys that it
// copies. An animation of 60,000 keys takes an edit of one key, and a copy of each key of a frame
#include "../../../../../ui/r2d/skeleton/skeleton_held.h"
#include "../../../../../ui/r2d/skeleton/skeleton_text.h"
#include "skeleton_editor_check.h"

#include "memoria_operor/memoria_operor.h"

static const char s_hero[] = "skeleton hero\nfps 10\nbone a\nbone b\nanimation walk\n"
                             "time 0\na.rotate(deg 1)\nb.rotate(deg 2)\n"
                             "time 0.5\na.rotate(deg 3)\n"
                             "time 1 curve stepped\nb.rotate(deg 4)\n"
                             "time 2\na.rotate(deg 5)\nend\n";
static const char s_moved[] = "skeleton hero\nfps 10\nbone a\nbone b\nanimation walk\n"
                              "time 0\nb.rotate(deg 2)\n"
                              "time 0.3\na.rotate(deg 1)\n"
                              "time 0.5\na.rotate(deg 3)\n"
                              "time 1 curve stepped\nb.rotate(deg 4)\n"
                              "time 2\na.rotate(deg 5)\nend\n";
static const char s_covered[] = "skeleton hero\nfps 10\nbone a\nbone b\nanimation walk\n"
                                "time 0\nb.rotate(deg 2)\n"
                                "time 0.5\na.rotate(deg 1)\n"
                                "time 1 curve stepped\nb.rotate(deg 4)\n"
                                "time 2\na.rotate(deg 5)\nend\n";
static const char s_deleted[] = "skeleton hero\nfps 10\nbone a\nbone b\nanimation walk\n"
                                "time 0\nb.rotate(deg 2)\n"
                                "time 0.5\na.rotate(deg 3)\n"
                                "time 1 curve stepped\nb.rotate(deg 4)\n"
                                "time 2\na.rotate(deg 5)\nend\n";

static const char s_copied[] = "skeleton hero\nfps 10\nbone a\nbone b\nanimation walk\n"
                               "time 0\na.rotate(deg 1)\nb.rotate(deg 2)\n"
                               "time 0.3\na.rotate(deg 1)\nb.rotate(deg 2)\n"
                               "time 0.5\na.rotate(deg 3)\n"
                               "time 1 curve stepped\nb.rotate(deg 4)\n"
                               "time 2\na.rotate(deg 5)\nend\n";

// The keys of the large animation: a key of each bone at each frame. Its text is below the size that a view opens in
// pages
#define CHECK_BONES 100u
#define CHECK_FRAMES 600u
#define CHECK_LARGE (1u << 20u)
static char s_large[CHECK_LARGE];

// what a use of the skeleton saw: whether its keys and its animation are those of a fresh read of the text
typedef struct
{
    const Reddo2dSkeleton *kept;
    int same;
} CheckSame;

static void fresh_used(const Reddo2dSkeleton *skeleton, void *context)
{
    CheckSame *const same = (CheckSame *)context;
    const Reddo2dSkeleton *const kept = same->kept;
    same->same = (kept->count.keys == skeleton->count.keys) &&
                 (EMBED_CALL(memor.cmp, MemoriaCfg, .src = kept->keys, .other = skeleton->keys,
                             .bytes = (embed_word)kept->count.keys * EMBED_SIZEOF(Reddo2dKey)) == 0) &&
                 (EMBED_CALL(memor.cmp, MemoriaCfg, .src = kept->animations, .other = skeleton->animations,
                             .bytes = (embed_word)kept->count.animations * EMBED_SIZEOF(Reddo2dAnimation)) == 0);
}

static void kept_used(const EachTextLengthCfg *args)
{
    (void)EMBED_CALL(r2d_skeleton_run.read, R2dSkeletonRunCfg, .text = args->text, .length = args->length,
                     .use = fresh_used, .context = args->context, .owner = g_skeleton_owner);
}

// 1 where the skeleton that r2d keeps stands for the text of the view `key` now, and equals a fresh read of it
static int kept_stands(const char *key)
{
    CheckSame same = {.kept = skeleton_text_kept(key), .same = 0};
    if (same.kept != EMBED_NULL)
    {
        (void)EMBED_CALL(r2d_text.whole, R2dTextCfg, .key = key, .each = kept_used, .context = &same);
    }
    return same.same;
}

// a hold on the keys at the `count` lines at `lines` of the view `key`, for copies of them where `copies` is 1: their
// count
static unsigned int keys_held(const char *key, const unsigned int *lines, unsigned int count, int copies)
{
    double fps = 0.0;
    double least = 0.0;
    return EMBED_CALL(r2d_skeleton_held.taken, R2dSkeletonHeldCfg, .key = key, .animation = "walk", .lines_read = lines,
                      .copies = copies, .lines_count = count, .fps_out = &fps, .least_out = &least);
}

// The keys of the hold changed by `write` with a shift of `shift` seconds. The answer is the line of the first of them.
// It is 0 where no edit was, and REDDO2D_NONE where the edit deletes them
static unsigned int keys_edited(unsigned int write, double shift)
{
    static unsigned int lines[CHECK_BONES];
    lines[0] = 0u;
    unsigned int count = 0u;
    const int written = EMBED_CALL(r2d_skeleton_held.edited, R2dSkeletonHeldCfg, .write = write, .shift = shift,
                                   .factor = 1.0, .lines_out = lines, .lines_count_out = &count);
    return !written ? 0u : ((count != 0u) ? lines[0] : REDDO2D_NONE);
}

// the keys of a hold as a caller changes them, with their lines
static Reddo2dDopesheetEntry s_entries[CHECK_FRAMES + 1u];
static char s_lines_text[1u << 16u];

// A hold on the timeline of the key at the line `line` of the view `key`. The count of its keys goes into `count_out`,
// and the bytes of their lines into `length_out`. The answer is the place of that key among them, REDDO2D_NONE for none
static unsigned int timeline_held(const char *key, unsigned int line, unsigned int *count_out, unsigned int *length_out)
{
    double fps = 0.0;
    double least = 0.0;
    const unsigned int held =
        EMBED_CALL(r2d_skeleton_held.taken, R2dSkeletonHeldCfg, .key = key, .animation = "walk", .timelines = 1,
                   .lines_read = &line, .lines_count = 1u, .fps_out = &fps, .least_out = &least);
    *count_out = EMBED_CALL(r2d_skeleton_held.keys, R2dSkeletonHeldCfg, .entries_out = s_entries,
                            .entries_room = CHECK_FRAMES + 1u, .lines_text_out = s_lines_text,
                            .text_room = EMBED_SIZEOF(s_lines_text), .length_out = length_out);
    unsigned int place = REDDO2D_NONE;
    for (unsigned int at = 0u; (held == 1u) && (at < *count_out); at += 1u)
    {
        place = (s_entries[at].selected != 0u) ? at : place;
    }
    return place;
}

// The key `entry` of the `count` keys of the hold given the value `number`, then the selected keys moved `shift`
// seconds: 1 where the text took them. The key then has its record of the press again, for the next change
static int entry_replaced(unsigned int entry, unsigned int count, unsigned int length, double number, double shift)
{
    unsigned int end = length;
    const Reddo2dDopesheetEntry press = s_entries[entry];
    const int written =
        EMBED_CALL(reddo2d_dopesheet.valued, Reddo2dDopesheetCfg, .entries = s_entries, .entries_count = count,
                   .entry = entry, .value = 0u, .number = number, .text_out = s_lines_text, .length = length,
                   .text_room = EMBED_SIZEOF(s_lines_text), .length_out = &end) &&
        EMBED_CALL(r2d_skeleton_held.replaced, R2dSkeletonHeldCfg, .entries = s_entries, .entries_count = count,
                   .lines_text = s_lines_text, .write = REDDO2D_DOPESHEET_MOVED, .shift = shift, .factor = 1.0);
    const unsigned int line = s_entries[entry].line;
    s_entries[entry] = press;
    s_entries[entry].line = line;
    return written;
}

static unsigned long long cursor_line(const char *key)
{
    Position cursor = {0ULL, 0ULL};
    (void)EMBED_CALL(r2d_text.cursor, R2dTextCfg, .key = key, .cursor = &cursor);
    return cursor.line;
}

static void drag_checked(void)
{
    file_written("skel/held.skeleton", s_hero);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/held.skeleton", key_text);
    const unsigned int first = 7u;
    // the cursor is on the stepped key at 1 second
    text_cursor_put(key, (Position){11ULL, 2ULL});
    cli_check(keys_held(key, &first, 1u, 0) == 1u, "a press holds the key of its line");
    cli_check((keys_edited(REDDO2D_DOPESHEET_MOVED, 0.3) == 9u) && view_holds(key, s_moved),
              "a move puts the key under a time of its own");
    cli_check(kept_stands(key), "the skeleton stands for the new text with no read of it");
    cli_check(cursor_line(key) == 12ULL, "the cursor stays on its key");
    cli_check((keys_edited(REDDO2D_DOPESHEET_MOVED, 0.5) == 9u) && view_holds(key, s_covered) && kept_stands(key),
              "a key that comes onto another key of its timeline takes its place");
    cli_check((keys_edited(REDDO2D_DOPESHEET_MOVED, 0.3) == 9u) && view_holds(key, s_moved) && kept_stands(key),
              "the other key comes back as the drag goes on");
    cli_check((keys_edited(REDDO2D_DOPESHEET_MOVED, 0.0) == 7u) && view_holds(key, s_hero) && kept_stands(key),
              "a drag back to the press leaves the text as it was");
    cli_check(keys_edited(REDDO2D_DOPESHEET_MOVED, 0.5) == 9u, "the drag goes on after that");
    text_undone(key);
    cli_check(view_holds(key, s_hero), "one undo takes back the whole drag");
    cli_check((keys_edited(REDDO2D_DOPESHEET_MOVED, 0.3) == 0u) && view_holds(key, s_hero),
              "a text that changed under the hold takes no edit");
    cli_check((keys_held(key, &first, 1u, 0) == 1u) && (keys_edited(REDDO2D_DOPESHEET_DELETED, 0.0) == REDDO2D_NONE) &&
                  view_holds(key, s_deleted) && kept_stands(key),
              "a delete takes the lines of the key out");
    r2d_skeleton_held.released();
    cli_check(keys_edited(REDDO2D_DOPESHEET_MOVED, 0.3) == 0u, "a hold that is let go takes no edit");
    const unsigned int none = 1u;
    cli_check(keys_held(key, &none, 1u, 0) == 0u, "a line with no key holds nothing");
    view_ended(key);
}

static void copy_checked(void)
{
    file_written("skel/copied.skeleton", s_hero);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/copied.skeleton", key_text);
    const unsigned int first[2] = {7u, 8u};
    cli_check(keys_held(key, first, 2u, 1) == 2u, "a press for a copy holds the keys of its lines");
    cli_check((keys_edited(REDDO2D_DOPESHEET_COPIED, 0.0) == 7u) && view_holds(key, s_hero),
              "a copy that stays on its keys changes nothing");
    cli_check((keys_edited(REDDO2D_DOPESHEET_COPIED, 0.3) == 10u) && view_holds(key, s_copied) && kept_stands(key),
              "a copy puts new keys in at their time, and the keys that it copies stay");
    cli_check((keys_edited(REDDO2D_DOPESHEET_COPIED, 0.5) == 10u) && !view_holds(key, "a.rotate(deg 3)") &&
                  kept_stands(key),
              "a copy that comes onto another key of its timeline takes its place");
    cli_check((keys_edited(REDDO2D_DOPESHEET_COPIED, 0.3) == 10u) && view_holds(key, s_copied) && kept_stands(key),
              "the other key comes back as the copy goes on");
    text_undone(key);
    cli_check(view_holds(key, s_hero), "one undo takes the copies out");
    r2d_skeleton_held.released();
    view_ended(key);
}

static void replace_checked(void)
{
    file_written("skel/replaced.skeleton", s_hero);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/replaced.skeleton", key_text);
    unsigned int count = 0u;
    unsigned int length = 0u;
    const unsigned int entry = timeline_held(key, 10u, &count, &length);
    cli_check((entry == 1u) && (count == 3u) && (s_entries[0].group == s_entries[2].group),
              "a hold on a timeline has each key of it, and the key of the press stands selected");
    cli_check(entry_replaced(entry, count, length, 7.0, 0.0) && view_holds(key, "time 0.5\na.rotate(deg 7)\n") &&
                  (s_entries[entry].line == 10u) && (s_entries[0].line == REDDO2D_NONE) && kept_stands(key),
              "a new value goes in at the line of its key, and the skeleton follows");
    cli_check(entry_replaced(entry, count, length, 8.0, 0.2) &&
                  view_holds(key, "b.rotate(deg 2)\ntime 0.7\na.rotate(deg 8)\ntime 1 curve") && kept_stands(key),
              "a move with a new value takes the key to its new time");
    const unsigned int first = (entry == 0u) ? 1u : 0u;
    s_entries[first].time = 1.5;
    cli_check(entry_replaced(entry, count, length, 3.0, 0.0) &&
                  view_holds(key, "time 1.5\na.rotate(deg 1)\ntime 2\n") && kept_stands(key),
              "a key that the caller changes goes along with the selected one");
    text_undone(key);
    cli_check(view_holds(key, s_hero), "one undo takes each of the changes back");
    r2d_skeleton_held.released();
    view_ended(key);
}

// The handles round the middle key of a curve of Spine, as its editor draws them for five values of that key. Each line
// has the value, and the handle out of the key before it. Its own two handles follow, and the handle into the key after
// it.
// The numbers are pixels of a picture, and thus each has an error of up to 2
#define FOLLOW_LINES 7u
#define FOLLOW_NEAR 2.5f
static const float s_followed[FOLLOW_LINES][5] = {
    {263.5f, 118.5f, 172.5f, 351.5f, 438.5f}, {303.0f, 136.5f, 247.5f, 357.5f, 410.5f},
    {359.0f, 161.5f, 352.5f, 364.5f, 370.5f}, {411.0f, 184.5f, 410.5f, 410.5f, 333.5f},
    {177.0f, 79.5f, 9.5f, 340.5f, 499.5f},    {129.0f, 57.5f, 0.0f, 255.5f, 533.7f},
    {-3.0f, -1.5f, -3.5f, -3.5f, 627.1f}};

// 1 where the handles of the curve in the skeleton of the view `key` are those of the line `line` of Spine. The last
// two lines have the handle into the last key past the edge of the picture, and it follows from its scale
static int follow_stands(const char *key, const float *line)
{
    const Reddo2dSkeleton *const skeleton = skeleton_text_kept(key);
    if ((skeleton == EMBED_NULL) || (skeleton->count.keys != 3u))
    {
        return 0;
    }
    const float handles[4] = {skeleton->keys[0].handles[0][1], skeleton->keys[0].handles[0][3],
                              skeleton->keys[1].handles[0][1], skeleton->keys[1].handles[0][3]};
    int same = 1;
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        same = same && (arith_abs_f32(handles[at] - line[at + 1u]) < FOLLOW_NEAR);
    }
    return same;
}

static void follow_checked(void)
{
    static const char s_curve[] = "skeleton hero\nfps 10\nbone a\nanimation walk\n"
                                  "time 0\na.translatex(px 0) curve bezier 0.168 92.5 0.353 66.5\n"
                                  "time 0.45\na.translatex(px 207) curve bezier 0.545 344.5 0.746 478.5\n"
                                  "time 0.901\na.translatex(px 366)\nend\n";
    file_written("skel/followed.skeleton", s_curve);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/followed.skeleton", key_text);
    unsigned int count = 0u;
    unsigned int length = 0u;
    const unsigned int entry = timeline_held(key, 8u, &count, &length);
    cli_check((entry == 1u) && (count == 3u), "the hold has the middle key of the curve");
    for (unsigned int line = 0u; line < FOLLOW_LINES; line += 1u)
    {
        cli_check(entry_replaced(entry, count, length, (double)s_followed[line][0], 0.0) &&
                      follow_stands(key, s_followed[line]) && kept_stands(key),
                  "the handles follow a new value of a key as in Spine");
    }
    cli_check(entry_replaced(entry, count, length, 207.0, 0.0) && view_holds(key, s_curve),
              "the value of the press gives the curve of the press back");
    r2d_skeleton_held.released();
    view_ended(key);
}

// whether the key `key` stands at the seconds at `context`
static int time_kept(const void *context, const Reddo2dSkeleton *skeleton, const Reddo2dKey *key)
{
    (void)skeleton;
    return key->time == *(const double *)context;
}

// A hold on the keys at `time` seconds of the view `key`, with their count in `count_out`: 1, or 0
static int time_held(const char *key, double time, unsigned int *count_out, unsigned int *length_out)
{
    const int held = EMBED_CALL(r2d_skeleton_held.picked, R2dSkeletonHeldCfg, .key = key, .animation = "walk",
                                .kept = time_kept, .context = &time);
    *count_out = EMBED_CALL(r2d_skeleton_held.keys, R2dSkeletonHeldCfg, .entries_out = s_entries,
                            .entries_room = CHECK_FRAMES + 1u, .lines_text_out = s_lines_text,
                            .text_room = EMBED_SIZEOF(s_lines_text), .length_out = length_out);
    return held;
}

static void run_checked(void)
{
    file_written("skel/run.skeleton", s_hero);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/run.skeleton", key_text);
    // a hold reads the text into the skeleton that r2d keeps
    const unsigned int first = 7u;
    (void)keys_held(key, &first, 1u, 0);
    r2d_skeleton_held.released();
    static const char s_run[] = "bone a x 4\nbone b rotation 9\n";
    const R2dTextCfg run = {.key = key,
                            .text = s_run,
                            .length = EMBED_SIZEOF(s_run) - 1u,
                            .from = {2ULL, 0ULL},
                            .to = {4ULL, 0ULL},
                            .drag = R2D_TEXT_ALONE};
    cli_check(skeleton_text_replaced(&run) && view_holds(key, s_run) && kept_stands(key) &&
                  (skeleton_text_kept(key)->bones[1].value[REDDO2D_BONE_ROTATION] == 9.0),
              "a write of the lines of two bones changes their records, and no read comes");
    const R2dTextCfg line = {.key = key,
                             .text = "bone b x 2",
                             .length = 10ULL,
                             .from = {3ULL, 0ULL},
                             .to = {3ULL, 17ULL},
                             .drag = R2D_TEXT_ALONE};
    cli_check(skeleton_text_replaced(&line) && view_holds(key, "bone b x 2\nanimation") && kept_stands(key),
              "a write up to the end of a line does the same");
    // the bytes of a copy name the state of the skeleton, and a bake of the same bytes does no work
    SkeletonTextCopy copies[2];
    const int copied = skeleton_text_copied(key, &copies[0]) && skeleton_text_copied(key, &copies[1]);
    cli_check(copied && (copies[0].bytes == copies[1].bytes) &&
                  (copies[0].skeleton.bones != copies[1].skeleton.bones) &&
                  (copies[0].skeleton.bones[1].value[REDDO2D_BONE_X] == 2.0) &&
                  (EMBED_CALL(memor.cmp, MemoriaCfg, .src = copies[0].cell, .other = copies[1].cell,
                              .bytes = copies[0].bytes) == 0),
              "two copies of the skeleton have the same bytes");
    skeleton_text_copy_ended(&copies[0]);
    skeleton_text_copy_ended(&copies[1]);
    const R2dTextCfg named = {.key = key,
                              .text = "bone c\n",
                              .length = 7ULL,
                              .from = {4ULL, 0ULL},
                              .to = {4ULL, 0ULL},
                              .drag = R2D_TEXT_ALONE};
    cli_check(skeleton_text_replaced(&named) && view_holds(key, "bone c\nanimation") && kept_stands(key) &&
                  (skeleton_text_kept(key)->count.bones == 3u),
              "a write of a new bone puts its record in, and no read comes");
    const R2dTextCfg gone = {.key = key, .text = "", .from = {4ULL, 0ULL}, .to = {5ULL, 0ULL}, .drag = R2D_TEXT_ALONE};
    cli_check(skeleton_text_replaced(&gone) && view_holds(key, "bone b x 2\nanimation") && kept_stands(key) &&
                  (skeleton_text_kept(key)->count.bones == 2u),
              "a write that takes the line of a bone out takes its record out");
    const R2dTextCfg headed = {.key = key,
                               .text = "fps 12\n",
                               .length = 7ULL,
                               .from = {4ULL, 0ULL},
                               .to = {4ULL, 0ULL},
                               .drag = R2D_TEXT_ALONE};
    cli_check(skeleton_text_replaced(&headed) && view_holds(key, "fps 12\nanimation") &&
                  (skeleton_text_kept(key) == EMBED_NULL),
              "after a write of a line with no record of its own the next use reads the text");
    view_ended(key);
}

// The writes at the end of a text whose last line has no line end: new lines after it, and the line itself again
static void open_checked(void)
{
    static const char s_open[] = "skeleton t\nbone a\nanimation walk\ntime 0\na.rotate(deg 1)\nend\nbone a.b x 1";
    file_written("skel/open.skeleton", s_open);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/open.skeleton", key_text);
    const unsigned int first = 5u;
    (void)keys_held(key, &first, 1u, 0);
    r2d_skeleton_held.released();
    const R2dTextCfg line = {.key = key,
                             .text = "bone a.b x 2\n",
                             .length = 13ULL,
                             .from = {6ULL, 0ULL},
                             .to = {6ULL, 12ULL},
                             .drag = R2D_TEXT_ALONE};
    const R2dTextCfg back = {.key = key,
                             .text = "bone a.b x 3",
                             .length = 12ULL,
                             .from = {6ULL, 0ULL},
                             .to = {7ULL, 0ULL},
                             .drag = R2D_TEXT_ALONE};
    cli_check(skeleton_text_replaced(&line) && view_holds(key, "bone a.b x 2\n") && kept_stands(key),
              "the last line comes in with a line end, and no read comes");
    cli_check(skeleton_text_replaced(&back) && view_holds(key, "end\nbone a.b x 3") && kept_stands(key),
              "the last line comes in with no line end, and no read comes");
    const R2dTextCfg after = {.key = key,
                              .text = "\nbone a.c x 4\n",
                              .length = 14ULL,
                              .from = {6ULL, 12ULL},
                              .to = {6ULL, 12ULL},
                              .drag = R2D_TEXT_ALONE};
    cli_check(skeleton_text_replaced(&after) && view_holds(key, "bone a.b x 3\nbone a.c x 4\n") && kept_stands(key) &&
                  (skeleton_text_kept(key)->count.bones == 3u),
              "a new bone comes after a last line with no line end, and no read comes");
    // the same bytes inside of a line are no new line after it
    const R2dTextCfg inside = {.key = key,
                               .text = "\nbone d",
                               .length = 7ULL,
                               .from = {6ULL, 8ULL},
                               .to = {6ULL, 8ULL},
                               .drag = R2D_TEXT_ALONE};
    cli_check(skeleton_text_replaced(&inside) && (skeleton_text_kept(key) == EMBED_NULL),
              "after a write inside of a line the next use reads the text");
    view_ended(key);
}

// The writes inside of a skin, as r2d makes them: a statement with the end of its line, and a whole block
static void skin_checked(void)
{
    static const char s_skinned[] = "skeleton t\nbone a\nslot a.s\nskin default\nattachment a.s.box boundingbox\n"
                                    "vertices 0 0 1 0 1 1\nend\nattachment a.s.art region\nend\nanimation walk\n"
                                    "time 0\na.rotate(deg 1)\nend\n";
    file_written("skel/skin.skeleton", s_skinned);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/skin.skeleton", key_text);
    const unsigned int first = 12u;
    (void)keys_held(key, &first, 1u, 0);
    r2d_skeleton_held.released();
    static const char s_head[] = "attachment a.s.art region x 3 y 4";
    const R2dTextCfg head = {.key = key,
                             .text = s_head,
                             .length = EMBED_SIZEOF(s_head) - 1u,
                             .from = {7ULL, 0ULL},
                             .to = {7ULL, 25ULL},
                             .drag = R2D_TEXT_ALONE};
    cli_check(skeleton_text_replaced(&head) && view_holds(key, s_head) && kept_stands(key),
              "a write of the statement of an attachment changes its record, and no read comes");
    static const char s_block[] = "attachment a.s.box boundingbox\nvertices 0 0 2 0 2 2 0 2\nend";
    const R2dTextCfg block = {.key = key,
                              .text = s_block,
                              .length = EMBED_SIZEOF(s_block) - 1u,
                              .from = {4ULL, 0ULL},
                              .to = {6ULL, 3ULL},
                              .drag = R2D_TEXT_ALONE};
    cli_check(skeleton_text_replaced(&block) && view_holds(key, s_block) && kept_stands(key) &&
                  (skeleton_text_kept(key)->count.attachments == 2u),
              "a write of the vertices of an attachment does the same");
    // the bone `a` takes the name `b` on five lines of the text
    static char s_named[] = "bone b\nslot b.s\nattachment b.s.box boundingbox\nattachment b.s.art region x 3 y 4\n"
                            "b.rotate(deg 1)\n";
    const Reddo2dSkeletonPiece named[5] = {
        {2u, 1u, 0u, 7u}, {3u, 1u, 7u, 9u}, {5u, 1u, 16u, 31u}, {8u, 1u, 47u, 34u}, {12u, 1u, 81u, 16u}};
    R2dSkeletonRun rename = {.cell = s_named, .owner = g_view_owner};
    PlatformArray *const pieces =
        EMBED_CALL(r2d_skeleton_run.pieced, R2dSkeletonRunCfg, .run = &rename, .way = REDDO2D_PIECES_RENAME);
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        (void)platform_array_appended(pieces, &named[at]);
    }
    cli_check(skeleton_text_pieces_put(key, &rename) && view_holds(key, "bone b\nslot b.s\nskin default\n") &&
                  view_holds(key, "time 0\nb.rotate(deg 1)\nend\n") && !view_holds(key, "a.s") && kept_stands(key),
              "the pieces of a rename change the skeleton as one edit, and no read comes");
    EMBED_CALL(r2d_skeleton_run.ended, R2dSkeletonRunCfg, .run = &rename);
    text_undone(key);
    cli_check(view_holds(key, "bone a\nslot a.s\n") && view_holds(key, "time 0\na.rotate(deg 1)\n"),
              "one undo takes each piece back");
    view_ended(key);
}

static void picked_checked(void)
{
    file_written("skel/picked.skeleton", s_hero);
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/picked.skeleton", key_text);
    unsigned int count = 0u;
    unsigned int length = 0u;
    cli_check(time_held(key, 0.7, &count, &length) && (count == 0u), "a hold on a time with no key is a hold too");
    // a new key at a time of its own
    static const char s_new[] = "b.rotate(deg 6)\n";
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_lines_text, .src = s_new, .bytes = EMBED_SIZEOF(s_new) - 1u);
    s_entries[0] = (Reddo2dDopesheetEntry){.time = 0.7,
                                           .bezier = {0.0f, 0.0f, 1.0f, 1.0f},
                                           // the statement is a few bytes
                                           .bytes = (unsigned int)(EMBED_SIZEOF(s_new) - 1u),
                                           .lines = 1u,
                                           .timeline = REDDO2D_TIMELINE_ROTATE,
                                           .curves = 1u,
                                           .values = {6.0f},
                                           .span = 1.0};
    const R2dSkeletonHeldCfg put = {.entries = s_entries,
                                    .entries_count = 1u,
                                    .lines_text = s_lines_text,
                                    .write = REDDO2D_DOPESHEET_MOVED,
                                    .factor = 1.0};
    unsigned int selected[3] = {7u, 10u, 12u};
    cli_check(r2d_skeleton_held.replaced(&put) && view_holds(key, "time 0.7\nb.rotate(deg 6)\ntime 1 curve") &&
                  kept_stands(key),
              "a new key goes in at a time with no key");
    cli_check(
        (EMBED_CALL(r2d_skeleton_held.followed, R2dSkeletonHeldCfg, .lines_out = selected, .lines_count = 3u) == 3u) &&
            (selected[0] == 7u) && (selected[1] == 10u) && (selected[2] == 14u),
        "the lines of the other keys follow the edit");
    text_undone(key);
    // two keys in place of one, then none
    cli_check(time_held(key, 0.5, &count, &length) && (count == 1u), "a hold on a time has the key there");
    s_entries[1] = s_entries[0];
    s_entries[1].from = length;
    s_entries[1].bytes = (unsigned int)(EMBED_SIZEOF(s_new) - 1u);
    s_entries[1].values[0] = 6.0f;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_lines_text + length, .src = s_new, .bytes = EMBED_SIZEOF(s_new) - 1u);
    R2dSkeletonHeldCfg both = put;
    both.entries_count = 2u;
    selected[1] = 10u;
    selected[2] = 12u;
    cli_check(r2d_skeleton_held.replaced(&both) &&
                  view_holds(key, "time 0.5\na.rotate(deg 3)\nb.rotate(deg 6)\ntime 1 curve") && kept_stands(key),
              "two keys can take the place of one");
    cli_check(
        (EMBED_CALL(r2d_skeleton_held.followed, R2dSkeletonHeldCfg, .lines_out = selected, .lines_count = 3u) == 2u) &&
            (selected[0] == 7u) && (selected[1] == 13u),
        "the line of a key of the hold leaves the list");
    both.entries_count = 0u;
    cli_check(r2d_skeleton_held.replaced(&both) && view_holds(key, "b.rotate(deg 2)\ntime 1 curve") && kept_stands(key),
              "a key that the caller has no more goes out");
    text_undone(key);
    cli_check(view_holds(key, s_hero), "one undo gives the key back");
    r2d_skeleton_held.released();
    view_ended(key);
}

static void large_checked(void)
{
    VerbaLinea out = mmgr_line_over(s_large, EMBED_SIZEOF(s_large));
    mmgr_line_put(&out, "skeleton large\nfps 10\n");
    for (unsigned int bone = 0u; bone < CHECK_BONES; bone += 1u)
    {
        mmgr_line_put(&out, "bone b");
        mmgr_line_general(&out, (double)bone, 6u, 0u, EMBED_FALSE);
        mmgr_line_ch(&out, '\n');
    }
    mmgr_line_put(&out, "animation walk\n");
    for (unsigned int frame = 0u; frame < CHECK_FRAMES; frame += 1u)
    {
        mmgr_line_put(&out, "time ");
        mmgr_line_general(&out, (double)frame / 10.0, 7u, 0u, EMBED_FALSE);
        mmgr_line_ch(&out, '\n');
        for (unsigned int bone = 0u; bone < CHECK_BONES; bone += 1u)
        {
            mmgr_line_put(&out, "b");
            mmgr_line_general(&out, (double)bone, 6u, 0u, EMBED_FALSE);
            mmgr_line_put(&out, ".rotate(1)\n");
        }
    }
    mmgr_line_put(&out, "end\n");
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "skel/large.skeleton", .joined = path);
    cli_check(mmgr_line_ok(&out) && EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx,
                                               .path = path, .bytes = s_large, .size = out.at),
              "the text of 60,000 keys goes into its file");
    char key_text[NAME_MAX_LEN];
    const char *const key = view_opened("skel/large.skeleton", key_text);
    // the key of the bone 3 at the frame 300
    const unsigned int line = 2u + CHECK_BONES + 1u + (300u * (CHECK_BONES + 1u)) + 2u + 3u;
    cli_check(keys_held(key, &line, 1u, 0) == 1u, "a press holds one key of 60,000");
    int moved = 1;
    for (unsigned int move = 1u; move <= 20u; move += 1u)
    {
        const unsigned int now = keys_edited(REDDO2D_DOPESHEET_MOVED, ((double)move / 10.0) + 0.05);
        moved = moved && (now != 0u) && (now != REDDO2D_NONE);
    }
    cli_check(moved && kept_stands(key), "a drag moves one key of 60,000 between the frames, and the skeleton follows");
    static unsigned int s_lines[CHECK_BONES];
    for (unsigned int bone = 0u; bone < CHECK_BONES; bone += 1u)
    {
        s_lines[bone] = (2u + CHECK_BONES) + 3u + bone;
    }
    int copied = keys_held(key, s_lines, CHECK_BONES, 1) == CHECK_BONES;
    for (unsigned int move = 1u; move <= 10u; move += 1u)
    {
        const unsigned int now = keys_edited(REDDO2D_DOPESHEET_COPIED, ((double)move / 10.0) + 0.05);
        copied = copied && (now != 0u) && (now != REDDO2D_NONE);
    }
    cli_check(copied && kept_stands(key), "a drag copies the 100 keys of a frame, and the skeleton follows");
    // the copies go out, and then the first drag
    text_undone(key);
    text_undone(key);
    unsigned int count = 0u;
    unsigned int length = 0u;
    const unsigned int entry = timeline_held(key, line, &count, &length);
    int replaced = (entry == 300u) && (count == CHECK_FRAMES);
    for (unsigned int move = 1u; move <= 20u; move += 1u)
    {
        replaced = replaced && entry_replaced(entry, count, length, (double)move, 0.0);
    }
    cli_check(replaced && kept_stands(key), "a drag gives one key of 60,000 new values, and the skeleton follows");
    r2d_skeleton_held.released();
    view_ended(key);
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    static CheckRoom room;
    if (!room_begun(&room, "skeleton_held_tree"))
    {
        return cli_on_check();
    }
    drag_checked();
    copy_checked();
    replace_checked();
    follow_checked();
    picked_checked();
    run_checked();
    open_checked();
    skin_checked();
    large_checked();
    return room_ended(&room);
}
