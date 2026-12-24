// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_sequence.c: the sequence of the selected region, mesh or linked mesh, as the properties of Spine give
// it. Setup mode has the check Sequence, the field of the range of the numbers, and Frame. The check finds the numbered
// images in the art. The path then has no number, and it takes the number of the frame on show back as the check goes
// off.
//
// Animate mode has the key button next to the range, the seven modes, FPS and Frame. The values are those of the key
// at or before the frame on show. Frame is the place in the sequence there, and a new key goes on from it. A change
// waits for its key as a change of a constraint does. Auto Key keys it at once, and K keys it with the others.
//
// The rows are rows of the properties of a constraint (skeleton_editor_constraint.c), which gives them to the view
#include "skeleton_editor_internal.h"

#include "../../../includes/arith/arith.h"
#include "../../../includes/command_line/command_line_base_calls.h"
#include "../../../includes/editor/document.h"
#include "../../../includes/editor/view.h"
#include "../../../includes/platform/platform.h"
#include "../../../includes/reddo/reddo2d/art.h"
#include "../../../includes/reddo/reddo2d/statement.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the marks of what the last read of the selected attachment saw
#define SEQUENCE_MARKS 7u
// the words of the bits of the attachments
#define SEQUENCE_BITS ((REDDO2D_ATTACHMENTS + 63u) / 64u)
// the values of a key
#define SEQUENCE_VALUES (REDDO2D_SEQUENCE_DELAY + 1u)
// the bounds of FPS, and the decimals of a number on show
#define SEQUENCE_FPS_LEAST 0.01
#define SEQUENCE_FPS_MOST 1000.0
#define SEQUENCE_PLACES 10000.0
// the bytes that a new sequence adds to the text of its change at most
#define SEQUENCE_ADDS 1024u
#define SEQUENCE_DIGITS "0123456789"

// The rows: the check, and the range beside it. In animate mode the modes that go on come next, those that go in
// reverse, FPS, and Frame beside it. In setup mode Frame comes after the range
#define SEQUENCE_CHECK 0u
#define SEQUENCE_RANGE 1u
#define SEQUENCE_MODES 2u
#define SEQUENCE_REVERSES 3u
#define SEQUENCE_FPS 4u
#define SEQUENCE_FRAME 5u
#define SEQUENCE_ROWS 6u
_Static_assert(SEQUENCE_ROWS <= R2D_SKELETON_CONSTRAINT_ROWS,
               "skeleton_editor_sequence.c: the rows fit the record on show");

// the modes of each of the two rows, as Spine names them
static const char *const s_sequence_modes[2][R2D_SKELETON_CONSTRAINT_CHOICES] = {
    {"Hold", "Once", "Loop", "Pingpong"}, {"Once reverse", "Loop reverse", "Pingpong reverse", NULL}};
_Static_assert((REDDO2D_SEQUENCE_HOLD == 0u) && (REDDO2D_SEQUENCE_PINGPONG == 3u) &&
                   (REDDO2D_SEQUENCE_ONCE_REVERSE == R2D_SKELETON_CONSTRAINT_CHOICES) &&
                   (REDDO2D_SEQUENCE_PINGPONG_REVERSE == 6u),
               "skeleton_editor_sequence.c: the modes go by the places of their words");

// The read of the selected attachment: whether it can take a sequence, its line and its path, and its sequence. Then
// comes the attachment that its keys name, REDDO2D_NONE where it takes none. A linked mesh with Timelines takes the
// keys of its parent. Last come the values of a key at the frame on show, whether that frame has a key, and the FPS of
// the skeleton
typedef struct
{
    unsigned int row_line;
    int found;
    char path[REDDO2D_CHAIN_BYTES];
    Reddo2dSequence sequence;
    unsigned int keyer;
    double amounts[SEQUENCE_VALUES];
    int keyed;
    double fps;
} SequenceRead;

// The values of each attachment with a change, and a bit for each. A second bit is for those that the next put of keys
// keys. The count of the reads that a change asks for follows, then the marks and the read. Last come the rows on show
// with their texts
typedef struct
{
    double change[REDDO2D_ATTACHMENTS][SEQUENCE_VALUES];
    unsigned long long changed[SEQUENCE_BITS];
    unsigned long long keying[SEQUENCE_BITS];
    unsigned long long serial;
    unsigned long long marks[SEQUENCE_MARKS];
    SequenceRead read;
    unsigned int rows[SEQUENCE_ROWS];
    char texts[SEQUENCE_ROWS][R2D_SKELETON_FIELD_BYTES];
    unsigned int row_count;
} SkeletonSequence;

static SkeletonSequence s_sequence;

// the bit of the attachment `at` in `bits`
static int sequence_bit(const unsigned long long *bits, unsigned int at)
{
    return (at < REDDO2D_ATTACHMENTS) && (((bits[at / 64u] >> (at % 64u)) & 1ULL) != 0ULL);
}

int skeleton_editor_sequence_held(void)
{
    unsigned long long any = 0ULL;
    for (unsigned int word = 0u; word < SEQUENCE_BITS; word += 1u)
    {
        any |= s_sequence.changed[word];
    }
    return any != 0ULL;
}

void skeleton_editor_sequence_cleared(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_sequence.changed, .val = 0, .bytes = sizeof(s_sequence.changed));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_sequence.keying, .val = 0, .bytes = sizeof(s_sequence.keying));
    s_sequence.serial += 1ULL;
}

void skeleton_editor_sequence_keying(void)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_sequence.keying, .src = s_sequence.changed,
               .bytes = sizeof(s_sequence.keying));
}

void skeleton_editor_sequence_keyed(int written)
{
    for (unsigned int word = 0u; word < SEQUENCE_BITS; word += 1u)
    {
        s_sequence.changed[word] &= ~(written ? s_sequence.keying[word] : 0ULL);
        s_sequence.keying[word] = 0ULL;
    }
    s_sequence.serial += 1ULL;
}

// The count of the images of `attachment`, 0 for an attachment with no sequence
static unsigned int sequence_images(const Reddo2dAttachment *attachment)
{
    const int given = (attachment->given & (1u << REDDO2D_ATTACHMENT_SEQUENCE_COUNT)) != 0u;
    // the read holds the count from 1 to REDDO2D_SEQUENCE_IMAGES
    return given ? (unsigned int)attachment->value[REDDO2D_ATTACHMENT_SEQUENCE_COUNT] : 0u;
}

// The attachment that the sequence keys of the attachment `at` name. It is the parent of a linked mesh with Timelines,
// else the attachment itself
static unsigned int sequence_keyer(const Reddo2dSkeleton *skeleton, unsigned int at)
{
    const Reddo2dAttachment *const attachment = &skeleton->attachments[at];
    const int linked =
        (attachment->type == REDDO2D_ATTACHMENT_LINKEDMESH) && (attachment->value[REDDO2D_ATTACHMENT_TIMELINES] != 0.0);
    return linked ? attachment->parent : at;
}

void skeleton_editor_sequence_posed(Reddo2dPose *pose)
{
    const Reddo2dSkeleton *const skeleton = pose->skeleton;
    for (unsigned int slot = 0u; slot < skeleton->count.slots; slot += 1u)
    {
        const unsigned int at = pose->slots[slot].attachment;
        const unsigned int images =
            (at < skeleton->count.attachments) ? sequence_images(&skeleton->attachments[at]) : 0u;
        const unsigned int keyer = (images != 0u) ? sequence_keyer(skeleton, at) : REDDO2D_NONE;
        if (sequence_bit(s_sequence.changed, keyer))
        {
            pose->slots[slot].sequence =
                EMBED_CALL(reddo2d_sequence.image, Reddo2dSequenceCfg, .amounts_read = s_sequence.change[keyer],
                           .passed = 0.0, .images = images);
        }
    }
}

int skeleton_editor_sequence_put(const Reddo2dSkeleton *skeleton, unsigned int animation, SkeletonKeysTake *take,
                                 unsigned int *any)
{
    int kept = 1;
    for (unsigned int at = 0u; kept && (at < skeleton->count.attachments); at += 1u)
    {
        if (!sequence_bit(s_sequence.keying, at))
        {
            continue;
        }
        *any = 1u;
        kept = EMBED_CALL(reddo2d_dopesheet_sequence.keyed, Reddo2dDopesheetCfg, .skeleton_read = skeleton,
                          .animation = animation, .attachment = at, .amounts_read = s_sequence.change[at],
                          .frame = g_skeleton_editor.at, .entries = take->entries, .entries_count = take->count,
                          .entries_room = R2D_SKELETON_EDITOR_SHEET_KEYS, .entries_count_out = &take->count,
                          .text_out = take->text, .length = take->length, .text_room = SKELETON_KEYS_BODY,
                          .length_out = &take->length);
    }
    return kept;
}

// The values of the attachment `keyer` at the frame on show into the read. They are those of its last key up to there,
// with the index of the image there. With no such key they hold the image of the setup pose
static void sequence_amounts_read(const Reddo2dSkeleton *skeleton, SequenceRead *read)
{
    const unsigned int animation =
        skeleton_editor_inherit_animates() ? skeleton_editor_animation_found(skeleton) : REDDO2D_NONE;
    const unsigned int first = (animation != REDDO2D_NONE) ? skeleton->animations[animation].first_key : 0u;
    const unsigned int keys = (animation != REDDO2D_NONE) ? skeleton->animations[animation].keys : 0u;
    const Reddo2dAttachment *const attachment = &skeleton->attachments[read->keyer];
    const Reddo2dKey *last = NULL;
    for (unsigned int at = first; at < (first + keys); at += 1u)
    {
        const Reddo2dKey *const key = &skeleton->keys[at];
        // a time of an animation is a few minutes at most, and its frame is far inside an unsigned int
        const unsigned int frame = (unsigned int)((key->time * skeleton->fps) + 0.5);
        const int own = (key->timeline == REDDO2D_TIMELINE_SEQUENCE) &&
                        (key->target == REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_SLOT, attachment->slot)) &&
                        (key->skin == attachment->skin) &&
                        EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = key->name, .other = attachment->name,
                                   .cap = REDDO2D_CHAIN_BYTES);
        // the keys of one timeline go by their times
        last = (own && (frame <= g_skeleton_editor.at)) ? key : last;
        read->keyed = read->keyed || (own && (frame == g_skeleton_editor.at));
    }
    read->amounts[REDDO2D_SEQUENCE_MODE] = (double)REDDO2D_SEQUENCE_HOLD;
    read->amounts[REDDO2D_SEQUENCE_INDEX] = (double)read->sequence.setup;
    read->amounts[REDDO2D_SEQUENCE_DELAY] = 0.0;
    if (last != NULL)
    {
        const double passed = ((double)g_skeleton_editor.at / skeleton->fps) - last->time;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = read->amounts, .src = last->value, .bytes = sizeof(read->amounts));
        read->amounts[REDDO2D_SEQUENCE_INDEX] =
            (double)EMBED_CALL(reddo2d_sequence.index, Reddo2dSequenceCfg, .amounts_read = last->value,
                               .passed = (passed > 0.0) ? passed : 0.0, .images = read->sequence.count);
    }
    if (sequence_bit(s_sequence.changed, read->keyer))
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = read->amounts, .src = s_sequence.change[read->keyer],
                   .bytes = sizeof(read->amounts));
    }
}

// the place of the attachment whose statement is at the line `line` of `skeleton`, the count of them for none
static unsigned int sequence_attachment(const Reddo2dSkeleton *skeleton, unsigned int line)
{
    unsigned int at = 0u;
    while ((at < skeleton->count.attachments) && (skeleton->attachments[at].line != line))
    {
        at += 1u;
    }
    return at;
}

// the selected attachment of `skeleton` into the read `context`
static void sequence_read(const Reddo2dSkeleton *skeleton, void *context)
{
    SequenceRead *const read = (SequenceRead *)context;
    const unsigned int at = sequence_attachment(skeleton, read->row_line);
    if (at == skeleton->count.attachments)
    {
        return;
    }
    const Reddo2dAttachment *const attachment = &skeleton->attachments[at];
    const double *const value = attachment->value;
    // a region with shapes has no image
    read->found = (attachment->type == REDDO2D_ATTACHMENT_MESH) ||
                  (attachment->type == REDDO2D_ATTACHMENT_LINKEDMESH) ||
                  ((attachment->type == REDDO2D_ATTACHMENT_REGION) && (attachment->shapes == 0u));
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = read->path, .src = attachment->path, .cap = REDDO2D_CHAIN_BYTES);
    read->sequence.count = sequence_images(attachment);
    read->fps = skeleton->fps;
    if (!read->found || (read->sequence.count == 0u))
    {
        return;
    }
    // the read of the text holds each of them as a whole number of nine digits at most
    read->sequence.start = (unsigned int)value[REDDO2D_ATTACHMENT_SEQUENCE_START];
    read->sequence.digits = (unsigned int)value[REDDO2D_ATTACHMENT_SEQUENCE_DIGITS];
    read->sequence.setup = (unsigned int)value[REDDO2D_ATTACHMENT_SEQUENCE_SETUP];
    const unsigned int keyer = sequence_keyer(skeleton, at);
    if ((keyer < skeleton->count.attachments) && (sequence_images(&skeleton->attachments[keyer]) != 0u))
    {
        read->keyer = keyer;
        sequence_amounts_read(skeleton, read);
    }
}

static void sequence_text_read(const EachTextLengthCfg *args)
{
    (void)skeleton_editor_read(&(SkeletonEditorRead){
        .text = args->text, .length = args->length, .use = sequence_read, .context = args->context});
}

// the number of the image `image` of `sequence` onto `line`, with its least digits
static void sequence_number_put(const Reddo2dSequence *sequence, unsigned int image, VerbaLinea *line)
{
    mmgr_line_decimal(line, (uint64_t)sequence->start + image, (sequence->digits == 0u) ? 1u : sequence->digits);
}

// the FPS of the key of the read. A key with no seconds takes the FPS of the skeleton
static double sequence_fps(const SequenceRead *read)
{
    const double delay = read->amounts[REDDO2D_SEQUENCE_DELAY];
    return (delay > 0.0) ? (1.0 / delay) : read->fps;
}

// the text of the row `row` of the read into `text`
static void sequence_row_text(const SequenceRead *read, unsigned int row, char *text)
{
    VerbaLinea line = mmgr_line_over(text, R2D_SKELETON_FIELD_BYTES);
    if (row == SEQUENCE_FPS)
    {
        // a count of frames in a second is far inside the range of a float
        skeleton_editor_number_put((float)sequence_fps(read), SEQUENCE_PLACES, text);
        return;
    }
    if (row == SEQUENCE_RANGE)
    {
        sequence_number_put(&read->sequence, 0u, &line);
        mmgr_line_ch(&line, '-');
        sequence_number_put(&read->sequence, read->sequence.count - 1u, &line);
    }
    if (row == SEQUENCE_FRAME)
    {
        const int animates = g_skeleton_editor.mode == R2D_SKELETON_EDITOR_ANIMATE;
        // an index is a whole number under twice REDDO2D_SEQUENCE_IMAGES
        const unsigned int index = (unsigned int)read->amounts[REDDO2D_SEQUENCE_INDEX];
        mmgr_line_decimal(&line, animates ? index : read->sequence.setup, 1u);
    }
    (void)mmgr_line_finish(&line);
}

// The selected attachment read again where a mark of the last read is new, as the properties of a constraint do
static void sequence_followed(void)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    DocumentMarks marks;
    const int held = skeleton_editor_attachment_held() && (editor->constraint_picked == REDDO2D_NONE);
    const unsigned int row_line = held ? editor->tree[editor->attachment_row].line : 0u;
    const int placed = (editor->key[0] != '\0') && document_marks(editor->key, &marks);
    const unsigned long long seen[SEQUENCE_MARKS] = {
        placed ? marks.serial : 0ULL, editor->mode, editor->at, row_line, s_sequence.serial, editor->skin,
        editor->span.frames};
    // a play shows a new frame each few milliseconds, and the properties follow it as it stops
    const int plays = editor->playing && (row_line == s_sequence.read.row_line);
    if (plays ||
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = seen, .other = s_sequence.marks, .bytes = sizeof(seen)) == 0))
    {
        return;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_sequence.marks, .src = seen, .bytes = sizeof(seen));
    SequenceRead *const read = &s_sequence.read;
    *read = (SequenceRead){.row_line = row_line, .keyer = REDDO2D_NONE};
    s_sequence.row_count = 0u;
    if (placed && (row_line != 0u))
    {
        (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = editor->key, .each = sequence_text_read,
                         .context = read);
    }
    const int setup = editor->mode == R2D_SKELETON_EDITOR_SETUP;
    for (unsigned int row = 0u; read->found && (row < SEQUENCE_ROWS); row += 1u)
    {
        const int played = (row == SEQUENCE_MODES) || (row == SEQUENCE_REVERSES) || (row == SEQUENCE_FPS);
        const int shows =
            (row == SEQUENCE_CHECK) || ((read->sequence.count != 0u) && !(setup && played) &&
                                        (setup || (row <= SEQUENCE_RANGE) || (read->keyer != REDDO2D_NONE)));
        if (shows)
        {
            s_sequence.rows[s_sequence.row_count] = row;
            sequence_row_text(read, row, s_sequence.texts[s_sequence.row_count]);
            s_sequence.row_count += 1u;
        }
    }
}

// 1 where the row `row` takes no change now. The check and the range belong to setup mode
static int sequence_locked(unsigned int row)
{
    const int setup = g_skeleton_editor.mode == R2D_SKELETON_EDITOR_SETUP;
    return !setup && ((row <= SEQUENCE_RANGE) || !skeleton_editor_inherit_animates());
}

int skeleton_editor_sequence_offered(void)
{
    sequence_followed();
    return s_sequence.row_count != 0u;
}

void skeleton_editor_sequence_shown(R2dSkeletonConstraintShown *shown_out)
{
    // the labels of the rows, and those that stand beside the row before them
    static const char *const s_labels[SEQUENCE_ROWS] = {"Sequence", "", "", "", "FPS", "Frame"};
    static const unsigned int s_types[SEQUENCE_ROWS] = {R2D_SKELETON_CONSTRAINT_CHECK,  R2D_SKELETON_CONSTRAINT_NUMBER,
                                                        R2D_SKELETON_CONSTRAINT_WORDS,  R2D_SKELETON_CONSTRAINT_WORDS,
                                                        R2D_SKELETON_CONSTRAINT_NUMBER, R2D_SKELETON_CONSTRAINT_NUMBER};
    const SequenceRead *const read = &s_sequence.read;
    const int animates = skeleton_editor_inherit_animates() && (read->keyer != REDDO2D_NONE);
    const unsigned int keyed = read->keyed ? R2D_SKELETON_EDITOR_KEY_KEYED : R2D_SKELETON_EDITOR_KEY_NONE;
    const unsigned int state = sequence_bit(s_sequence.changed, read->keyer) ? R2D_SKELETON_EDITOR_KEY_CHANGED : keyed;
    // the read holds the mode below 7
    const unsigned int mode = (unsigned int)read->amounts[REDDO2D_SEQUENCE_MODE];
    *shown_out = (R2dSkeletonConstraintShown){.rows = s_sequence.row_count};
    for (unsigned int at = 0u; at < s_sequence.row_count; at += 1u)
    {
        const unsigned int row = s_sequence.rows[at];
        const int worded = s_types[row] == R2D_SKELETON_CONSTRAINT_WORDS;
        const unsigned int first = (row == SEQUENCE_REVERSES) ? R2D_SKELETON_CONSTRAINT_CHOICES : 0u;
        // a mode of the other row lights no word
        const unsigned int word = (mode >= first) ? (mode - first) : R2D_SKELETON_CONSTRAINT_CHOICES;
        shown_out->row[at] = (R2dSkeletonConstraintRow){
            .label = s_labels[row],
            .type = s_types[row],
            .text = s_sequence.texts[at],
            .lit = worded ? word : (unsigned int)(read->sequence.count != 0u),
            .state = ((row == SEQUENCE_RANGE) && animates) ? state : R2D_SKELETON_EDITOR_KEY_OFF,
            .locked = sequence_locked(row),
            .beside =
                (row == SEQUENCE_RANGE) || ((row == SEQUENCE_FRAME) && (s_sequence.rows[at - 1u] == SEQUENCE_FPS)),
            .words = worded ? s_sequence_modes[(row == SEQUENCE_REVERSES) ? 1u : 0u] : NULL};
    }
}

const char *skeleton_editor_sequence_text(unsigned int at)
{
    const unsigned int row = (at < s_sequence.row_count) ? s_sequence.rows[at] : SEQUENCE_CHECK;
    const int numbered = (row == SEQUENCE_RANGE) || (row == SEQUENCE_FPS) || (row == SEQUENCE_FRAME);
    return (numbered && !sequence_locked(row)) ? s_sequence.texts[at] : NULL;
}

// A new sequence for the attachment at the line `line`: the run of the text that it changes, and the sequence. `path`
// is its new path, NULL where it keeps its path. `finds` is 1 where the art gives the sequence
typedef struct
{
    SkeletonEditorRun run;
    unsigned int line;
    Reddo2dSequence sequence;
    const char *path;
    int finds;
    char found[REDDO2D_CHAIN_BYTES];
} SequenceWrite;

// The bytes of `path` before the digits at its end, and those digits into `digits`. The walk jumps from run to run
static unsigned int sequence_stem(const char *path, unsigned int *digits)
{
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = REDDO2D_CHAIN_BYTES);
    size_t at = 0u;
    size_t run = 0u;
    while (at < length)
    {
        at += run;
        at += EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = path + at, .cap = length - at,
                         .other = SEQUENCE_DIGITS);
        run = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = path + at, .cap = length - at, .other = SEQUENCE_DIGITS);
        if ((at + run) == length)
        {
            break;
        }
    }
    // a path is under REDDO2D_CHAIN_BYTES bytes
    *digits = (unsigned int)run;
    return (unsigned int)(length - run);
}

// The sequence that the art of `skeleton` has for the attachment `attachment` into the write. Its path takes a number
// as it is, or in place of the digits at its end. The image of those digits stays on show. 1, or 0 where the art has
// no such image
static int sequence_found(const Reddo2dSkeleton *skeleton, const Reddo2dAttachment *attachment, SequenceWrite *write)
{
    char folder[PATH_MAX_LEN];
    if (!EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = g_skeleton_editor.path, .out = folder))
    {
        folder[0] = '.';
        folder[1] = '\0';
    }
    unsigned int digits = 0u;
    const unsigned int stem = sequence_stem(attachment->path, &digits);
    if (EMBED_CALL(reddo2d_art.sequence, Reddo2dArtCfg, .folder = folder, .images = skeleton->images,
                   .name = attachment->path, .sequence_out = &write->sequence,
                   .owner = g_skeleton_owner) == REDDO2D_READ)
    {
        return 1;
    }
    if ((digits == 0u) || (digits > REDDO2D_SEQUENCE_DIGITS) || (stem == 0u))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = write->found, .src = attachment->path, .bytes = stem);
    write->found[stem] = '\0';
    write->path = write->found;
    if (EMBED_CALL(reddo2d_art.sequence, Reddo2dArtCfg, .folder = folder, .images = skeleton->images,
                   .name = write->found, .sequence_out = &write->sequence, .owner = g_skeleton_owner) != REDDO2D_READ)
    {
        return 0;
    }
    // the digits are nine at most, and they fit an unsigned int
    const unsigned int number = (unsigned int)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg,
                                                         .src = attachment->path + stem, .end = NULL, .base = 10u);
    const unsigned int place = number - write->sequence.start;
    write->sequence.setup = ((number >= write->sequence.start) && (place < write->sequence.count)) ? place : 0u;
    return 1;
}

// the change of the write in `skeleton` into a cell of the temporary tier
static void sequence_made(const Reddo2dSkeleton *skeleton, void *context)
{
    SequenceWrite *const write = (SequenceWrite *)context;
    const unsigned int at = sequence_attachment(skeleton, write->line);
    if ((at == skeleton->count.attachments) ||
        (write->finds && !sequence_found(skeleton, &skeleton->attachments[at], write)))
    {
        return;
    }
    // a text is under REDDO2D_FILE_BYTES, and so the bytes are far inside a size
    const size_t room = (size_t)write->run.length + SEQUENCE_ADDS;
    write->run.cell = g_platform_guard->temporary_buf_alloc(room, g_skeleton_owner);
    if (write->run.cell == NULL)
    {
        return;
    }
    VerbaLinea out = mmgr_line_over(write->run.cell, room);
    unsigned int places[2] = {0u, 0u};
    const int made = EMBED_CALL(reddo2d_edit_sequence.put, Reddo2dEditCfg, .skeleton_read = skeleton, .attachment = at,
                                .sequence_read = &write->sequence, .value_word = write->path, .text = write->run.text,
                                // a text under REDDO2D_FILE_BYTES fits an unsigned int
                                .length = (unsigned int)write->run.length, .out = &out, .places_out = places,
                                .owner = g_skeleton_owner);
    skeleton_editor_run_made(&write->run, places, out.at, made ? write->line : 0u);
}

static void sequence_write_read(const EachTextLengthCfg *args)
{
    SequenceWrite *const write = (SequenceWrite *)args->context;
    write->run.text = args->text;
    write->run.length = args->length;
    (void)skeleton_editor_read(
        &(SkeletonEditorRead){.text = args->text, .length = args->length, .use = sequence_made, .context = write});
}

// the write `write` put into the text of the selected attachment as one step of undo. 1 where the text changed
static int sequence_written(SequenceWrite *write)
{
    write->line = s_sequence.read.row_line;
    write->run.drag = VIEW_DRAG_NONE;
    return skeleton_editor_run_stayed(g_skeleton_editor.key, &write->run, sequence_write_read, write);
}

// The check Sequence turned. On, the art gives the range. Off, the path takes the number of the setup frame back, and
// the keys of the sequence go. 1 where the text changed
static int sequence_turned(void)
{
    const SequenceRead *const read = &s_sequence.read;
    if (read->sequence.count == 0u)
    {
        SequenceWrite found = {.finds = 1};
        return sequence_written(&found);
    }
    char path[REDDO2D_CHAIN_BYTES];
    VerbaLinea line = mmgr_line_over(path, sizeof(path));
    mmgr_line_put(&line, read->path);
    sequence_number_put(&read->sequence, read->sequence.setup, &line);
    SequenceWrite none = {.path = path};
    return (mmgr_line_finish(&line) != 0u) && sequence_written(&none);
}

// the `length` digits at `text` as a number into `number`. 1, or 0 for a text with no digits or with too many
static int sequence_number_read(const char *text, unsigned long long length, unsigned int *number)
{
    if ((length == 0ULL) || (length > REDDO2D_SEQUENCE_DIGITS) ||
        (EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text, .cap = length, .other = SEQUENCE_DIGITS) != length))
    {
        return 0;
    }
    char digits[REDDO2D_SEQUENCE_DIGITS + 1u] = {0};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = digits, .src = text, .bytes = (size_t)length);
    // nine digits fit an unsigned int
    *number = (unsigned int)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = digits, .end = NULL, .base = 10u);
    return *number <= REDDO2D_SEQUENCE_START;
}

// The range at `text`, two numbers with a `-` between them, given to the sequence. One number alone is a range of one
// image. A first number with a 0 before it gives the least digits. 1 where the text changed
static int sequence_ranged(const char *text, unsigned long long length)
{
    const Reddo2dSequence held = s_sequence.read.sequence;
    const unsigned long long dash =
        EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text, .cap = length, .other = "-");
    const int alone = dash == length;
    unsigned int first = 0u;
    unsigned int last = 0u;
    if (!sequence_number_read(text, dash, &first) ||
        !sequence_number_read(alone ? text : (text + dash + 1ULL), alone ? length : (length - dash - 1ULL), &last) ||
        (last < first) || ((last - first) >= REDDO2D_SEQUENCE_IMAGES))
    {
        return 0;
    }
    const unsigned int count = last - first + 1u;
    // the first number has nine digits at most
    const unsigned int digits = ((dash > 1ULL) && (text[0] == '0')) ? (unsigned int)dash : 0u;
    SequenceWrite write = {.sequence = {.count = count,
                                        .start = first,
                                        .digits = digits,
                                        .setup = (held.setup < count) ? held.setup : (count - 1u)}};
    const int same = (count == held.count) && (first == held.start) && (digits == held.digits);
    return !same && sequence_written(&write);
}

// The value `value` for the value `amount` of a key of the selected attachment, as a change of the frame on show. It
// takes a key where Auto Key is on or `keys` is 1. A mode that plays takes the seconds of the FPS on show. 1 where the
// text changed
static int sequence_changed(unsigned int amount, double value, int keys)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    SequenceRead *const read = &s_sequence.read;
    if (!skeleton_editor_inherit_animates() || (read->keyer >= REDDO2D_ATTACHMENTS))
    {
        return 0;
    }
    double amounts[SEQUENCE_VALUES];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = amounts, .src = read->amounts, .bytes = sizeof(amounts));
    amounts[amount] = value;
    const int plays = amounts[REDDO2D_SEQUENCE_MODE] != (double)REDDO2D_SEQUENCE_HOLD;
    amounts[REDDO2D_SEQUENCE_DELAY] =
        (plays && (amounts[REDDO2D_SEQUENCE_DELAY] <= 0.0)) ? (1.0 / read->fps) : amounts[REDDO2D_SEQUENCE_DELAY];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_sequence.change[read->keyer], .src = amounts, .bytes = sizeof(amounts));
    const unsigned long long bit = 1ULL << (read->keyer % 64u);
    // a change of another frame went with that frame
    editor->change_at = editor->at;
    s_sequence.changed[read->keyer / 64u] |= bit;
    s_sequence.serial += 1ULL;
    if (keys || (editor->auto_key != 0))
    {
        s_sequence.keying[read->keyer / 64u] |= bit;
        return skeleton_editor_visible_key(VIEW_DRAG_NONE);
    }
    skeleton_editor_frame_read();
    return 0;
}

// The number `number` for FPS or for Frame, the row `row`, inside its bounds. 1 where the text changed
static int sequence_number_given(unsigned int row, double number)
{
    const SequenceRead *const read = &s_sequence.read;
    if (row == SEQUENCE_FPS)
    {
        const double over = (number < SEQUENCE_FPS_LEAST) ? SEQUENCE_FPS_LEAST : number;
        const double fps = (over > SEQUENCE_FPS_MOST) ? SEQUENCE_FPS_MOST : over;
        return (fps != sequence_fps(read)) && sequence_changed(REDDO2D_SEQUENCE_DELAY, 1.0 / fps, 0);
    }
    const double last = (double)(read->sequence.count - 1u);
    const double least = (number > 0.0) ? number : 0.0;
    // the bounds keep the frame a whole number under REDDO2D_SEQUENCE_IMAGES
    const unsigned int frame = (unsigned int)arith_round_whole((least < last) ? least : last);
    if (g_skeleton_editor.mode == R2D_SKELETON_EDITOR_ANIMATE)
    {
        return ((double)frame != read->amounts[REDDO2D_SEQUENCE_INDEX]) &&
               sequence_changed(REDDO2D_SEQUENCE_INDEX, (double)frame, 0);
    }
    SequenceWrite write = {.sequence = read->sequence};
    write.sequence.setup = frame;
    return (frame != read->sequence.setup) && sequence_written(&write);
}

// the number of the row `row` on show, FPS or Frame
static double sequence_number_held(unsigned int row)
{
    const SequenceRead *const read = &s_sequence.read;
    const int animates = g_skeleton_editor.mode == R2D_SKELETON_EDITOR_ANIMATE;
    const double frame = animates ? read->amounts[REDDO2D_SEQUENCE_INDEX] : (double)read->sequence.setup;
    return (row == SEQUENCE_FPS) ? sequence_fps(read) : frame;
}

int skeleton_editor_sequence_typed(unsigned int at, const char *text, unsigned long long length)
{
    if (skeleton_editor_sequence_text(at) == NULL)
    {
        return 0;
    }
    const unsigned int row = s_sequence.rows[at];
    char act = '=';
    float operand = 0.0f;
    if (row == SEQUENCE_RANGE)
    {
        return sequence_ranged(text, length);
    }
    // a number of a row is far inside the range of a float
    return skeleton_editor_number_read(text, length, &act, &operand) &&
           sequence_number_given(row,
                                 (double)skeleton_editor_number_acted(act, (float)sequence_number_held(row), operand));
}

int skeleton_editor_sequence_stepped(unsigned int at, float steps)
{
    if ((skeleton_editor_sequence_text(at) == NULL) || (s_sequence.rows[at] == SEQUENCE_RANGE))
    {
        return 0;
    }
    const unsigned int row = s_sequence.rows[at];
    // a step of a frame is a whole one, also a fine step
    const double whole = (steps > 0.0f) ? 1.0 : -1.0;
    return sequence_number_given(row, sequence_number_held(row) + ((row == SEQUENCE_FPS) ? (double)steps : whole));
}

int skeleton_editor_sequence_pressed(unsigned int at, unsigned int word)
{
    const unsigned int row = (at < s_sequence.row_count) ? s_sequence.rows[at] : SEQUENCE_RANGE;
    if (sequence_locked(row))
    {
        return 0;
    }
    if (row == SEQUENCE_CHECK)
    {
        return sequence_turned();
    }
    const int modes = (row == SEQUENCE_MODES) || (row == SEQUENCE_REVERSES);
    const unsigned int first = (row == SEQUENCE_REVERSES) ? R2D_SKELETON_CONSTRAINT_CHOICES : 0u;
    const double mode = (double)(first + word);
    return modes && (word < R2D_SKELETON_CONSTRAINT_CHOICES) &&
           (s_sequence_modes[(row == SEQUENCE_REVERSES) ? 1u : 0u][word] != NULL) &&
           (mode != s_sequence.read.amounts[REDDO2D_SEQUENCE_MODE]) && sequence_changed(REDDO2D_SEQUENCE_MODE, mode, 0);
}

int skeleton_editor_sequence_key(unsigned int at)
{
    const SequenceRead *const read = &s_sequence.read;
    return (at < s_sequence.row_count) && (s_sequence.rows[at] == SEQUENCE_RANGE) &&
           sequence_changed(REDDO2D_SEQUENCE_MODE, read->amounts[REDDO2D_SEQUENCE_MODE], 1);
}
