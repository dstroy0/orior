// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_sequence_test.c: the check of the sequence of an attachment in the properties, with no editor
#include "../../../../../includes/platform/platform.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_deform.h"
#include "../../../../../ui/r2d/skeleton/skeleton_sequence.h"
#include "../cli/cli_check.h"

#include "cellularum_laboro/cellularum_laboro.h"

void r2d_said(const R2dCfg *args)
{
    cli_check(0, args->text);
}

int r2d_refused(const R2dCfg *args)
{
    cli_check(0, args->text);
    return 1;
}

static const char s_text[] =
    "skeleton o\nfps 10\nimages art\nbone root\nslot root.body attachment walk\nskin default\n"
    "attachment root.body.walk region width 4 height 4 path walk count 4 setup 1 start 2\nend\n"
    "animation go\ntime 0\nroot.body.sequence(walk loop 0 0.1)\ntime 0.5\n"
    "root.body.sequence(walk hold 3 0)\nend\n";

// the read of a check: the place of the frame on show, and the change of the attachment, EMBED_NULL for none
typedef struct
{
    unsigned int place;
    unsigned int animation;
    const unsigned long long *changed;
    const double (*changes)[R2D_SKELETON_SEQUENCE_VALUES];
    R2dSkeletonSequenceRead read;
} SequenceUse;

static void sequence_used(const Reddo2dSkeleton *skeleton, void *context)
{
    static const unsigned long long s_clear[R2D_SKELETON_DEFORM_WORDS];
    SequenceUse *const use = (SequenceUse *)context;
    use->read = (R2dSkeletonSequenceRead){.row_line = skeleton->attachments[0].line, .keyer = REDDO2D_NONE};
    // a place of this check is a few frames
    EMBED_CALL(r2d_skeleton_sequence.read, R2dSkeletonSequenceCfg, .skeleton = skeleton, .animation = use->animation,
               .place = use->place, .frames = (float)use->place / (float)REDDO2D_DOPESHEET_PARTS,
               .changed_read = (use->changed != EMBED_NULL) ? use->changed : s_clear, .changes_read = use->changes,
               .read_out = &use->read);
}

// the read of the attachment at the frame `frame` of the animation `animation`
static R2dSkeletonSequenceRead read_at(unsigned int animation, unsigned int frame, const unsigned long long *changed,
                                       const double (*changes)[R2D_SKELETON_SEQUENCE_VALUES])
{
    SequenceUse use = {
        .place = frame * REDDO2D_DOPESHEET_PARTS, .animation = animation, .changed = changed, .changes = changes};
    cli_check(EMBED_CALL(r2d_skeleton_run.read, R2dSkeletonRunCfg, .text = s_text, .length = EMBED_SIZEOF(s_text) - 1u,
                         .use = sequence_used, .context = &use, .owner = g_view_owner),
              "the text of the check reads as a skeleton");
    return use.read;
}

// 1 where the row `row` of `read` has the text `said`
static int row_says(const R2dSkeletonSequenceRead *read, int animates, unsigned int row, const char *said)
{
    char text[R2D_SKELETON_FIELD_BYTES];
    EMBED_CALL(r2d_skeleton_sequence.text, R2dSkeletonSequenceCfg, .read = read, .animates = animates, .row = row,
               .text_out = text);
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .other = said, .cap = EMBED_SIZEOF(text)) != 0;
}

static void read_checked(void)
{
    const R2dSkeletonSequenceRead setup = read_at(REDDO2D_NONE, 0u, EMBED_NULL, EMBED_NULL);
    unsigned int rows[R2D_SKELETON_SEQUENCE_ROWS];
    cli_check(
        setup.found && (setup.sequence.count == 4u) && (setup.sequence.start == 2u) &&
            (EMBED_CALL(r2d_skeleton_sequence.rows, R2dSkeletonSequenceCfg, .read = &setup, .rows_out = rows) == 3u) &&
            (rows[2] == R2D_SKELETON_SEQUENCE_FRAME) && row_says(&setup, 0, R2D_SKELETON_SEQUENCE_RANGE, "2-5") &&
            row_says(&setup, 0, R2D_SKELETON_SEQUENCE_FRAME, "1"),
        "setup mode shows the check, the range and the frame");
    const R2dSkeletonSequenceRead loops = read_at(0u, 2u, EMBED_NULL, EMBED_NULL);
    cli_check((loops.amounts[REDDO2D_SEQUENCE_INDEX] == 2.0) && !loops.keyed &&
                  (EMBED_CALL(r2d_skeleton_sequence.rows, R2dSkeletonSequenceCfg, .read = &loops, .animates = 1,
                              .rows_out = rows) == R2D_SKELETON_SEQUENCE_ROWS) &&
                  row_says(&loops, 1, R2D_SKELETON_SEQUENCE_FPS, "10") &&
                  row_says(&loops, 1, R2D_SKELETON_SEQUENCE_FRAME, "2"),
              "animate mode shows the key before the frame on show, played up to it");
    const R2dSkeletonSequenceRead holds = read_at(0u, 5u, EMBED_NULL, EMBED_NULL);
    cli_check(holds.keyed && (holds.amounts[REDDO2D_SEQUENCE_INDEX] == 3.0) &&
                  (EMBED_CALL(r2d_skeleton_sequence.fps, R2dSkeletonSequenceCfg, .read = &holds) == 10.0),
              "a key at the frame on show is that key, and no seconds give the FPS of the skeleton");
    static const double s_changes[REDDO2D_ATTACHMENTS][R2D_SKELETON_SEQUENCE_VALUES] = {{0.0, 1.0, 0.0}};
    static const unsigned long long s_changed[R2D_SKELETON_DEFORM_WORDS] = {1ULL};
    const R2dSkeletonSequenceRead changed = read_at(0u, 5u, s_changed, s_changes);
    cli_check(changed.amounts[REDDO2D_SEQUENCE_INDEX] == 1.0, "a change that no key holds shows over the key");
}

// the number `number` inside the bounds of the row `row` of a sequence of 4 images
static double ended(unsigned int row, double number)
{
    const R2dSkeletonSequenceRead read = {.sequence = {.count = 4u}};
    return EMBED_CALL(r2d_skeleton_sequence.ended, R2dSkeletonSequenceCfg, .read = &read, .row = row, .number = number);
}

// 1 where the range `text` of `length` bytes is another range than 2 to 5, with the sequence into `out`
static int ranged(const char *text, unsigned long long length, Reddo2dSequence *out)
{
    const R2dSkeletonSequenceRead read = {.sequence = {.count = 4u, .start = 2u, .setup = 3u}};
    return EMBED_CALL(r2d_skeleton_sequence.ranged, R2dSkeletonSequenceCfg, .read = &read, .text = text,
                      .length = length, .sequence_out = out);
}

static void numbers_checked(void)
{
    cli_check((ended(R2D_SKELETON_SEQUENCE_FRAME, 9.0) == 3.0) && (ended(R2D_SKELETON_SEQUENCE_FRAME, -1.0) == 0.0) &&
                  (ended(R2D_SKELETON_SEQUENCE_FRAME, 1.6) == 2.0) && (ended(R2D_SKELETON_SEQUENCE_FPS, 0.0) == 0.01) &&
                  (ended(R2D_SKELETON_SEQUENCE_FPS, 1.5) == 1.5) &&
                  (ended(R2D_SKELETON_SEQUENCE_FPS, 5000.0) == 1000.0),
              "a frame stays a whole one inside the range, and FPS stays inside its bounds");
    Reddo2dSequence out = {0};
    cli_check(ranged("01-03", 5ULL, &out) && (out.start == 1u) && (out.count == 3u) && (out.digits == 2u) &&
                  (out.setup == 2u),
              "a range with a 0 before it gives the least digits, and keeps its setup frame inside it");
    cli_check(ranged("7", 1ULL, &out) && (out.start == 7u) && (out.count == 1u), "one number is a range of one image");
    cli_check(!ranged("2-5", 3ULL, &out) && !ranged("5-2", 3ULL, &out) && !ranged("2-", 2ULL, &out),
              "the same range, a range that goes back and an open range give no change");
    const R2dSkeletonSequenceRead read = {
        .path = "walk", .sequence = {.count = 4u, .start = 2u, .digits = 3u, .setup = 1u}, .fps = 20.0};
    char path[REDDO2D_CHAIN_BYTES];
    cli_check(EMBED_CALL(r2d_skeleton_sequence.path, R2dSkeletonSequenceCfg, .read = &read, .text_out = path) &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = path, .other = "walk003", .cap = EMBED_SIZEOF(path)),
              "the path takes the number of the setup frame");
    double amounts[R2D_SKELETON_SEQUENCE_VALUES];
    EMBED_CALL(r2d_skeleton_sequence.amounts, R2dSkeletonSequenceCfg, .read = &read, .row = REDDO2D_SEQUENCE_MODE,
               .number = (double)REDDO2D_SEQUENCE_PINGPONG, .amounts_out = amounts);
    cli_check((amounts[REDDO2D_SEQUENCE_MODE] == (double)REDDO2D_SEQUENCE_PINGPONG) &&
                  (amounts[REDDO2D_SEQUENCE_DELAY] == 0.05),
              "a mode that plays takes the seconds of the FPS on show");
}

static void rows_checked(void)
{
    const unsigned long long changed[R2D_SKELETON_DEFORM_WORDS] = {0ULL};
    const char texts[R2D_SKELETON_SEQUENCE_ROWS][R2D_SKELETON_FIELD_BYTES] = {"", "1-4"};
    R2dSkeletonSequenceRead read = {.found = 1, .sequence = {.count = 4u}, .keyer = 0u, .keyed = 1};
    read.amounts[REDDO2D_SEQUENCE_MODE] = (double)REDDO2D_SEQUENCE_ONCE_REVERSE;
    unsigned int rows[R2D_SKELETON_SEQUENCE_ROWS];
    R2dSkeletonConstraintShown shown;
    R2dSkeletonSequenceCfg call = {.read = &read,
                                   .animates = 1,
                                   .keys = 1,
                                   .rows_out = rows,
                                   .rows_read = rows,
                                   .texts_read = texts,
                                   .changed_read = changed,
                                   .shown_out = &shown};
    call.count = r2d_skeleton_sequence.rows(&call);
    r2d_skeleton_sequence.shown(&call);
    cli_check((shown.rows == R2D_SKELETON_SEQUENCE_ROWS) && (shown.row[0].lit == 1u) && (shown.row[0].locked == 1) &&
                  (shown.row[1].state == R2D_SKELETON_EDITOR_KEY_KEYED) && (shown.row[1].beside == 1),
              "animate mode locks the check, and the range has the key button");
    cli_check((shown.row[2].lit == R2D_SKELETON_CONSTRAINT_CHOICES) && (shown.row[3].lit == 0u) &&
                  (shown.row[4].beside == 0) && (shown.row[5].beside == 1) && (shown.row[5].locked == 0),
              "a mode lights its word in its own row alone, and Frame stands beside FPS");
    cli_check((EMBED_CALL(r2d_skeleton_sequence.moded, R2dSkeletonSequenceCfg, .row = R2D_SKELETON_SEQUENCE_REVERSES,
                          .word = 1u) == REDDO2D_SEQUENCE_LOOP_REVERSE) &&
                  (EMBED_CALL(r2d_skeleton_sequence.moded, R2dSkeletonSequenceCfg,
                              .row = R2D_SKELETON_SEQUENCE_REVERSES, .word = 3u) == REDDO2D_NONE) &&
                  (EMBED_CALL(r2d_skeleton_sequence.moded, R2dSkeletonSequenceCfg, .row = R2D_SKELETON_SEQUENCE_FPS) ==
                   REDDO2D_NONE),
              "a word gives its mode, and a place with no word gives none");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(1u << 26u);
    read_checked();
    numbers_checked();
    rows_checked();
    return cli_on_check();
}
