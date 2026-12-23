// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_event.c: the properties of the picked event, as Spine gives them: Integer, Float, String and Audio
// Path. An event with an audio path has Volume and Balance too. In setup mode a change goes into the statement of the
// event, and a value at its default has no key there.
//
// In animate mode a change is a change that no key holds, and Audio Path takes none. Auto Key keys it at once, and K
// keys it with the other changes. The key button of the event in the tree keys the values on show. These are the
// values of the key at the frame on show, or else those of the setup pose.
//
// A playback shows the name of each event that it meets for a moment, over the skeleton. An event with its visibility
// dot off shows no name. Nor does an event that the filters of the Dopesheet and of the Graph both leave out
#include "skeleton_editor_internal.h"

#include "../../../includes/arith/arith.h"
#include "../../../includes/editor/document.h"
#include "../../../includes/editor/view.h"
#include "../../../includes/platform/platform.h"
#include "../../../includes/reddo/reddo2d/statement.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the marks of what the last read of the picked event saw
#define EVENT_MARKS 6u
// the events that hold a change at one time at most
#define EVENT_CHANGES 64u
// the time that the name of an event shows, in milliseconds
#define EVENT_NAMED_MS 600ULL
// the greatest integer of an event, and the bytes of one number
#define EVENT_WHOLE 2147483647.0
#define EVENT_DIGITS "0123456789"

// The values of an event: its numbers at REDDO2D_EVENT_INT to REDDO2D_EVENT_BALANCE, and its string with a 0 at its
// end. `whole` is 0 for a string past the room, which no edit takes
typedef struct
{
    double amounts[REDDO2D_EVENT_VALUES];
    char string[R2D_SKELETON_FIELD_LONG];
    int whole;
} EventValues;

// a key of an event of the active animation: the event, the frame, and 1 where a playback shows its name
typedef struct
{
    unsigned int event;
    unsigned int frame;
    unsigned int named;
} EventKey;

// an event with a change: its place, its values, and 1 where the next put of keys keys it
typedef struct
{
    unsigned int event;
    unsigned int keying;
    EventValues values;
} EventChange;

// The read of an event: the event, its values at the frame on show, its audio path and its line. `found` is 1 after a
// read that found it
typedef struct
{
    unsigned int event;
    int found;
    EventValues values;
    char audio[R2D_SKELETON_FIELD_LONG];
    unsigned int line;
} EventRead;

// The keys, sorted by their event and their frame, with their count. Then come the changes with their count, and the
// count of the reads that a change asks for. The marks of the read of the picked event follow, then the read, and the
// texts of its fields. Last come the names on show, each with the time that it ends
typedef struct
{
    EventKey keys[R2D_SKELETON_EDITOR_SHEET_KEYS];
    unsigned int key_count;
    EventChange changes[EVENT_CHANGES];
    unsigned int change_count;
    unsigned long long serial;
    unsigned long long marks[EVENT_MARKS];
    EventRead read;
    char texts[REDDO2D_EVENT_VALUES][R2D_SKELETON_FIELD_BYTES];
    char names[R2D_SKELETON_EVENT_NAMES][REDDO2D_CHAIN_BYTES];
    unsigned long long ends[R2D_SKELETON_EVENT_NAMES];
} SkeletonEvent;

static SkeletonEvent s_event;

// the number of each field, REDDO2D_EVENT_VALUES for a text
static const unsigned int s_event_amounts[R2D_SKELETON_EVENT_FIELDS] = {
    [R2D_SKELETON_EVENT_INTEGER] = REDDO2D_EVENT_INT,   [R2D_SKELETON_EVENT_FLOAT] = REDDO2D_EVENT_FLOAT,
    [R2D_SKELETON_EVENT_STRING] = REDDO2D_EVENT_VALUES, [R2D_SKELETON_EVENT_AUDIO] = REDDO2D_EVENT_VALUES,
    [R2D_SKELETON_EVENT_VOLUME] = REDDO2D_EVENT_VOLUME, [R2D_SKELETON_EVENT_BALANCE] = REDDO2D_EVENT_BALANCE};
// the key of each field in the statement of an event
static const char *const s_event_words[R2D_SKELETON_EVENT_FIELDS] = {
    [R2D_SKELETON_EVENT_INTEGER] = "int",   [R2D_SKELETON_EVENT_FLOAT] = "float",
    [R2D_SKELETON_EVENT_STRING] = "string", [R2D_SKELETON_EVENT_AUDIO] = "audio",
    [R2D_SKELETON_EVENT_VOLUME] = "volume", [R2D_SKELETON_EVENT_BALANCE] = "balance"};
// the least value, the greatest value, the default and a step of each number
static const double s_event_bounds[REDDO2D_EVENT_VALUES][4] = {
    [REDDO2D_EVENT_INT] = {-EVENT_WHOLE, EVENT_WHOLE, 0.0, 1.0},
    [REDDO2D_EVENT_FLOAT] = {-1.0e9, 1.0e9, 0.0, 1.0},
    [REDDO2D_EVENT_VOLUME] = {0.0, 1.0, 1.0, 0.1},
    [REDDO2D_EVENT_BALANCE] = {-1.0, 1.0, 0.0, 0.1}};

// the change of the event `event`, or NULL
static EventChange *event_change_found(unsigned int event)
{
    EventChange *found = NULL;
    for (unsigned int at = 0u; at < s_event.change_count; at += 1u)
    {
        found = (s_event.changes[at].event == event) ? &s_event.changes[at] : found;
    }
    return found;
}

int skeleton_editor_event_held(void)
{
    return s_event.change_count != 0u;
}

void skeleton_editor_event_cleared(void)
{
    s_event.change_count = 0u;
    s_event.serial += 1ULL;
}

void skeleton_editor_event_keying(void)
{
    for (unsigned int at = 0u; at < s_event.change_count; at += 1u)
    {
        s_event.changes[at].keying = 1u;
    }
}

void skeleton_editor_event_keyed(int written)
{
    unsigned int kept = 0u;
    for (unsigned int at = 0u; at < s_event.change_count; at += 1u)
    {
        const int stays = !written || (s_event.changes[at].keying == 0u);
        s_event.changes[at].keying = 0u;
        if (stays && (kept != at))
        {
            s_event.changes[kept] = s_event.changes[at];
        }
        kept += (unsigned int)stays;
    }
    s_event.change_count = kept;
    s_event.serial += 1ULL;
}

int skeleton_editor_event_put(const Reddo2dSkeleton *skeleton, unsigned int animation, SkeletonKeysTake *take,
                              unsigned int *any)
{
    int kept = 1;
    for (unsigned int at = 0u; kept && (at < s_event.change_count); at += 1u)
    {
        const EventChange *const change = &s_event.changes[at];
        if (change->keying == 0u)
        {
            continue;
        }
        *any = 1u;
        kept = EMBED_CALL(
            reddo2d_dopesheet.evented, Reddo2dDopesheetCfg, .skeleton_read = skeleton, .animation = animation,
            .event = change->event, .amounts_read = change->values.amounts, .string_read = change->values.string,
            // the string is shorter than R2D_SKELETON_FIELD_LONG, far inside an unsigned int
            .string_length = (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = change->values.string,
                                                      .cap = R2D_SKELETON_FIELD_LONG),
            .frame = g_skeleton_editor.at, .entries = take->entries, .entries_count = take->count,
            .entries_room = R2D_SKELETON_EDITOR_SHEET_KEYS, .entries_count_out = &take->count, .text_out = take->text,
            .length = take->length, .text_room = SKELETON_KEYS_BODY, .length_out = &take->length);
    }
    return kept;
}

// the order of two keys, by their event and then their frame
static int event_key_order(const void *left, const void *right)
{
    const EventKey *const one = (const EventKey *)left;
    const EventKey *const other = (const EventKey *)right;
    const unsigned long long mine = ((unsigned long long)one->event << 32u) | one->frame;
    const unsigned long long theirs = ((unsigned long long)other->event << 32u) | other->frame;
    return (mine < theirs) ? -1 : ((mine > theirs) ? 1 : 0);
}

// the frame of the time `time` of `skeleton`
static unsigned int event_frame(const Reddo2dSkeleton *skeleton, double time)
{
    // a time of an animation is a few minutes at most, and its frame is far inside an unsigned int
    return (unsigned int)((time * skeleton->fps) + 0.5);
}

void skeleton_editor_event_keys(const Reddo2dSkeleton *skeleton, unsigned int animation)
{
    s_event.key_count = 0u;
    s_event.serial += 1ULL;
    const Reddo2dAnimation *const held = &skeleton->animations[animation];
    unsigned int count = 0u;
    for (unsigned int at = 0u; (at < held->keys) && (count < R2D_SKELETON_EDITOR_SHEET_KEYS); at += 1u)
    {
        const Reddo2dKey *const key = &skeleton->keys[held->first_key + at];
        if (key->timeline != REDDO2D_TIMELINE_EVENT)
        {
            continue;
        }
        const Reddo2dDopesheetRow row = {
            .kind = REDDO2D_DOPESHEET_TIMELINE, .target = key->target, .timeline = REDDO2D_TIMELINE_EVENT};
        const int named = skeleton_editor_filter_passed(skeleton, &row, 0u, R2D_SKELETON_EDITOR_DOPESHEET) ||
                          skeleton_editor_filter_passed(skeleton, &row, 0u, R2D_SKELETON_EDITOR_GRAPH);
        s_event.keys[count] =
            (EventKey){REDDO2D_SKELETON_INDEX(key->target), event_frame(skeleton, key->time), (unsigned int)named};
        count += 1u;
    }
    EventKey *const spare =
        (count > 1u) ? g_platform_guard->temporary_buf_alloc((size_t)count * sizeof(EventKey), g_skeleton_owner) : NULL;
    if (spare != NULL)
    {
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = s_event.keys, .bytes = sizeof(EventKey), .scratch = spare,
                         .count = count, .order = event_key_order);
        g_platform_guard->buf_release(spare, g_skeleton_owner);
    }
    s_event.key_count = ((count > 1u) && (spare == NULL)) ? 0u : count;
}

// 1 where the event `event` has a key at the frame `frame`, from a binary search
static int event_keyed_at(unsigned int event, unsigned int frame)
{
    const EventKey asked = {event, frame, 0u};
    unsigned int low = 0u;
    unsigned int high = s_event.key_count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) >> 1u);
        const int before = event_key_order(&s_event.keys[middle], &asked) < 0;
        low = before ? (middle + 1u) : low;
        high = before ? high : middle;
    }
    return (low < s_event.key_count) && (event_key_order(&s_event.keys[low], &asked) == 0);
}

void skeleton_editor_event_states(void)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const int animates = skeleton_editor_inherit_animates();
    for (unsigned int at = 0u; at < editor->rows; at += 1u)
    {
        if (editor->tree[at].kind != REDDO2D_TREE_EVENT)
        {
            continue;
        }
        const unsigned int event = editor->tree_places[at];
        const unsigned int keyed =
            event_keyed_at(event, editor->at) ? R2D_SKELETON_EDITOR_KEY_KEYED : R2D_SKELETON_EDITOR_KEY_NONE;
        const unsigned int held = (event_change_found(event) != NULL) ? R2D_SKELETON_EDITOR_KEY_CHANGED : keyed;
        editor->tree[at].key_state = animates ? held : R2D_SKELETON_EDITOR_KEY_OFF;
    }
}

// The `text[1]` bytes at the place `text[0]` of the file at `file` into `out` of R2D_SKELETON_FIELD_LONG bytes. 1, or 0
// for a text with no room
static int event_text_taken(const char *file, const unsigned int *text, char *out)
{
    const int fits = text[1] < R2D_SKELETON_FIELD_LONG;
    const size_t bytes = fits ? (size_t)text[1] : 0u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = file + text[0], .bytes = bytes);
    out[bytes] = '\0';
    return fits;
}

// the event of the read `context` in `skeleton`, with its values at the frame on show
static void event_read(const Reddo2dSkeleton *skeleton, void *context)
{
    EventRead *const read = (EventRead *)context;
    if (read->event >= skeleton->count.events)
    {
        return;
    }
    const Reddo2dEvent *const event = &skeleton->events[read->event];
    const unsigned int *string = &event->text[2u * REDDO2D_EVENT_STRING];
    const double *amounts = event->value;
    const unsigned int animation =
        skeleton_editor_inherit_animates() ? skeleton_editor_animation_found(skeleton) : REDDO2D_NONE;
    const unsigned int first = (animation != REDDO2D_NONE) ? skeleton->animations[animation].first_key : 0u;
    const unsigned int keys = (animation != REDDO2D_NONE) ? skeleton->animations[animation].keys : 0u;
    for (unsigned int at = first; at < (first + keys); at += 1u)
    {
        const Reddo2dKey *const key = &skeleton->keys[at];
        const int own = (key->timeline == REDDO2D_TIMELINE_EVENT) &&
                        (key->target == REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_EVENT, read->event)) &&
                        (event_frame(skeleton, key->time) == g_skeleton_editor.at);
        amounts = own ? key->value : amounts;
        // a key that gives no string takes that of the event
        string = (own && (key->text[0] != 0u)) ? key->text : string;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = read->values.amounts, .src = amounts,
               .bytes = sizeof(read->values.amounts));
    read->values.whole = event_text_taken(skeleton->text, string, read->values.string);
    const int audio = event_text_taken(skeleton->text, &event->text[2u * REDDO2D_EVENT_AUDIO], read->audio);
    read->values.whole = read->values.whole && audio;
    read->line = event->line;
    read->found = 1;
}

static void event_text_read(const EachTextLengthCfg *args)
{
    (void)skeleton_editor_read(
        &(SkeletonEditorRead){.text = args->text, .length = args->length, .use = event_read, .context = args->context});
}

// The event `event` read into `read`, with its change over the values of the text. 1 where the text has it
static int event_taken(unsigned int event, EventRead *read)
{
    *read = (EventRead){.event = event};
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = g_skeleton_editor.key, .each = event_text_read,
                     .context = read);
    const EventChange *const change = event_change_found(event);
    if (read->found && (change != NULL) && skeleton_editor_inherit_animates())
    {
        read->values = change->values;
    }
    return read->found;
}

// The picked event read again where a mark of the last read is new. A play shows a new frame each few milliseconds,
// and the values follow it as it stops
static void event_followed(void)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    DocumentMarks marks;
    const int placed = (editor->key[0] != '\0') && document_marks(editor->key, &marks);
    const unsigned long long seen[EVENT_MARKS] = {placed ? marks.serial : 0ULL, editor->mode,   editor->at,
                                                  editor->event_picked,         s_event.serial, editor->span.frames};
    if (editor->playing ||
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = seen, .other = s_event.marks, .bytes = sizeof(seen)) == 0))
    {
        return;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_event.marks, .src = seen, .bytes = sizeof(seen));
    s_event.read.found = 0;
    if (placed && (editor->event_picked != REDDO2D_NONE))
    {
        (void)event_taken(editor->event_picked, &s_event.read);
    }
    for (unsigned int at = 0u; at < REDDO2D_EVENT_VALUES; at += 1u)
    {
        VerbaLinea line = mmgr_line_over(s_event.texts[at], R2D_SKELETON_FIELD_BYTES);
        statement_value_put(&line, s_event.read.found ? s_event.read.values.amounts[at] : 0.0);
        (void)mmgr_line_finish(&line);
    }
}

// the text of the field `field` of the read
static const char *event_field_text(unsigned int field)
{
    const unsigned int amount = s_event_amounts[field];
    const char *const text = (field == R2D_SKELETON_EVENT_AUDIO) ? s_event.read.audio : s_event.read.values.string;
    return (amount < REDDO2D_EVENT_VALUES) ? s_event.texts[amount] : text;
}

void skeleton_editor_event_shown(R2dSkeletonEventShown *shown_out)
{
    event_followed();
    *shown_out = (R2dSkeletonEventShown){.offered = s_event.read.found && s_event.read.values.whole};
    shown_out->audible = s_event.read.audio[0] != '\0';
    // animate mode with no animation takes no change at all
    const int setup = g_skeleton_editor.mode == R2D_SKELETON_EDITOR_SETUP;
    shown_out->locked = !setup && !skeleton_editor_inherit_animates();
    shown_out->audio_locked = !setup;
    for (unsigned int field = 0u; field < R2D_SKELETON_EVENT_FIELDS; field += 1u)
    {
        shown_out->texts[field] = event_field_text(field);
    }
    for (unsigned int at = 0u; at < R2D_SKELETON_EVENT_NAMES; at += 1u)
    {
        shown_out->names[at] = s_event.names[at];
    }
}

const char *skeleton_editor_event_text(unsigned int field)
{
    R2dSkeletonEventShown shown;
    skeleton_editor_event_shown(&shown);
    const int locked = shown.locked || ((field == R2D_SKELETON_EVENT_AUDIO) && shown.audio_locked);
    return (shown.offered && !locked && (field < R2D_SKELETON_EVENT_FIELDS)) ? shown.texts[field] : NULL;
}

// The values `values` of the event `event` as a change, keyed where Auto Key is on or `keys` is 1. 1 where the text
// changed
static int event_changed(unsigned int event, const EventValues *values, int keys)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    EventChange *change = event_change_found(event);
    if ((change == NULL) && (s_event.change_count < EVENT_CHANGES))
    {
        change = &s_event.changes[s_event.change_count];
        s_event.change_count += 1u;
    }
    if (change == NULL)
    {
        return 0;
    }
    *change = (EventChange){event, 0u, *values};
    // a change of another frame went with that frame
    editor->change_at = editor->at;
    s_event.serial += 1ULL;
    if (keys || (editor->auto_key != 0))
    {
        change->keying = 1u;
        return skeleton_editor_visible_key(VIEW_DRAG_NONE);
    }
    skeleton_editor_frame_read();
    return 0;
}

// The field `field` of the picked event put: the number `number`, or the `length` bytes at `text`. 1 where the text of
// the view changed
static int event_put(unsigned int field, double number, const char *text, unsigned long long length)
{
    const EventRead *const read = &s_event.read;
    const unsigned int amount = s_event_amounts[field];
    const int numbered = amount < REDDO2D_EVENT_VALUES;
    double kept = number;
    if (numbered)
    {
        kept = (number < s_event_bounds[amount][0]) ? s_event_bounds[amount][0] : number;
        kept = (kept > s_event_bounds[amount][1]) ? s_event_bounds[amount][1] : kept;
        // a number past a bound can give the value on show, which changes nothing
        if (kept == read->values.amounts[amount])
        {
            return 0;
        }
    }
    if (g_skeleton_editor.mode == R2D_SKELETON_EDITOR_ANIMATE)
    {
        EventValues values = read->values;
        if (numbered)
        {
            values.amounts[amount] = kept;
        }
        else
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = values.string, .src = text, .bytes = (size_t)length);
            values.string[length] = '\0';
        }
        return event_changed(read->event, &values, 0);
    }
    // a value at its default and an empty text have no key in the statement
    char word[R2D_SKELETON_FIELD_LONG + 2u];
    VerbaLinea line = mmgr_line_over(word, sizeof(word));
    int none = !numbered && (length == 0ULL);
    if (numbered)
    {
        statement_value_put(&line, kept);
        none = kept == s_event_bounds[amount][2];
    }
    else
    {
        mmgr_line_ch(&line, '"');
        (void)mmgr_line_put_n(&line, text, (size_t)length);
        mmgr_line_ch(&line, '"');
    }
    (void)mmgr_line_finish(&line);
    return skeleton_editor_line_word_put(g_skeleton_editor.key, read->line, s_event_words[field], none ? NULL : word,
                                         VIEW_DRAG_NONE);
}

// The `length` digits at `text`, with a sign before them or none, as a whole number into `number`. 1, or 0 for another
// text. A float does not hold each integer, and thus this read takes no float
static int event_whole_read(const char *text, unsigned long long length, double *number)
{
    const unsigned long long sign = ((length != 0ULL) && ((text[0] == '-') || (text[0] == '+'))) ? 1ULL : 0ULL;
    const unsigned long long digits = length - sign;
    if ((digits == 0ULL) || (digits > 18ULL) ||
        (EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text + sign, .cap = digits, .other = EVENT_DIGITS) != digits))
    {
        return 0;
    }
    // 18 digits fit 64 bits, and the bounds of an integer come after the cast
    const double whole = (double)cellul.to_ulong(&(TransfiguroCfg){.src = text + sign});
    *number = (text[0] == '-') ? -whole : whole;
    return 1;
}

int skeleton_editor_event_typed(unsigned int field, const char *text, unsigned long long length)
{
    if (skeleton_editor_event_text(field) == NULL)
    {
        return 0;
    }
    const unsigned int amount = s_event_amounts[field];
    if (amount >= REDDO2D_EVENT_VALUES)
    {
        // a text that is the text on show changes nothing
        const int same = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = event_field_text(field), .other = text,
                                    .cap = R2D_SKELETON_FIELD_LONG);
        return !same && event_put(field, 0.0, text, length);
    }
    const double held = s_event.read.values.amounts[amount];
    double number = 0.0;
    if ((amount == REDDO2D_EVENT_INT) && event_whole_read(text, length, &number))
    {
        return (number != held) && event_put(field, number, NULL, 0ULL);
    }
    char act = '=';
    float operand = 0.0f;
    if (!skeleton_editor_number_read(text, length, &act, &operand))
    {
        return 0;
    }
    // a value of a field is far inside the range of a float
    number = (double)skeleton_editor_number_acted(act, (float)held, operand);
    number = (amount == REDDO2D_EVENT_INT) ? (double)arith_round_whole(number) : number;
    return (number != held) && event_put(field, number, NULL, 0ULL);
}

int skeleton_editor_event_stepped(unsigned int field, float steps)
{
    if ((skeleton_editor_event_text(field) == NULL) || (s_event_amounts[field] >= REDDO2D_EVENT_VALUES))
    {
        return 0;
    }
    const unsigned int amount = s_event_amounts[field];
    const double held = s_event.read.values.amounts[amount];
    // a step of an integer is a whole one, also a fine step
    const double whole = (steps > 0.0f) ? 1.0 : -1.0;
    const double step = (amount == REDDO2D_EVENT_INT) ? whole : ((double)steps * s_event_bounds[amount][3]);
    return event_put(field, held + step, NULL, 0ULL);
}

int r2d_skeleton_event_keyed(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    if ((args->at >= editor->rows) || (editor->tree[args->at].kind != REDDO2D_TREE_EVENT) ||
        !skeleton_editor_inherit_animates())
    {
        return 0;
    }
    EventRead read;
    const int taken = event_taken(editor->tree_places[args->at], &read) && read.values.whole;
    return taken && event_changed(read.event, &read.values, 1);
}

unsigned int r2d_skeleton_event_made(const R2dSkeletonEditorCfg *args)
{
    const unsigned int line = skeleton_editor_event_written(args->key);
    if (line == 0u)
    {
        return 0u;
    }
    skeleton_editor_tree_read();
    const SkeletonEditor *const editor = &g_skeleton_editor;
    unsigned int row = editor->rows;
    for (unsigned int at = 0u; at < editor->rows; at += 1u)
    {
        row = ((editor->tree[at].kind == REDDO2D_TREE_EVENT) && (editor->tree[at].line == line)) ? at : row;
    }
    // the new event becomes the pick, and its properties show
    EMBED_CALL(r2d_skeleton_editor.tree_picked, R2dSkeletonEditorCfg, .at = row);
    return line;
}

void skeleton_editor_event_passed(unsigned long long now_ms)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    for (unsigned int at = 0u; at < editor->rows; at += 1u)
    {
        const R2dSkeletonTreeRow *const row = &editor->tree[at];
        const unsigned int event = editor->tree_places[at];
        if ((row->kind != REDDO2D_TREE_EVENT) || (row->viewport == R2D_SKELETON_TREE_DOT_OFF) ||
            !event_keyed_at(event, editor->at))
        {
            continue;
        }
        unsigned int named = 0u;
        for (unsigned int key = 0u; key < s_event.key_count; key += 1u)
        {
            named |= (s_event.keys[key].event == event) ? s_event.keys[key].named : 0u;
        }
        // the name takes its own place again, or the place of the name that ends first
        unsigned int place = 0u;
        for (unsigned int each = 0u; each < R2D_SKELETON_EVENT_NAMES; each += 1u)
        {
            place = (s_event.ends[each] < s_event.ends[place]) ? each : place;
        }
        for (unsigned int each = 0u; each < R2D_SKELETON_EVENT_NAMES; each += 1u)
        {
            const int same = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_event.names[each], .other = row->name,
                                        .cap = REDDO2D_CHAIN_BYTES);
            place = same ? each : place;
        }
        if (named != 0u)
        {
            EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_event.names[place], .src = row->name,
                       .cap = REDDO2D_CHAIN_BYTES);
            s_event.ends[place] = now_ms + EVENT_NAMED_MS;
        }
    }
}

int skeleton_editor_event_faded(unsigned long long now_ms)
{
    int faded = 0;
    for (unsigned int at = 0u; at < R2D_SKELETON_EVENT_NAMES; at += 1u)
    {
        const int ends = (s_event.ends[at] != 0ULL) && (now_ms >= s_event.ends[at]);
        s_event.names[at][0] = ends ? '\0' : s_event.names[at][0];
        s_event.ends[at] = ends ? 0ULL : s_event.ends[at];
        faded |= ends;
    }
    return faded;
}

unsigned long long skeleton_editor_event_deadline(void)
{
    unsigned long long soonest = 0ULL;
    for (unsigned int at = 0u; at < R2D_SKELETON_EVENT_NAMES; at += 1u)
    {
        const unsigned long long end = s_event.ends[at];
        soonest = ((end != 0ULL) && ((soonest == 0ULL) || (end < soonest))) ? end : soonest;
    }
    return soonest;
}
