// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// psd_layers.c: the tags of the names of a PSD file, and the images and bones that they ask for. The records of the
// file go from the lowest one up, and thus the upper record of a group comes after all inside it. A pass from the last
// record to the first one reads each group before its layers.
//
// A value that a layer takes from the groups round it comes from a walk up through its groups
#include "psd_layers.h"

#include "../../formats/psd/psd.h"
#include "../../platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the bit of a tag
#define PSD_BIT(tag_) (1u << (tag_))
#define PSD_BLANKS " \t"
#define PSD_NUMBERS "+-.0123456789"
// the characters that no name of a skeleton holds, and those that no path of a disk holds
#define PSD_NAME_SPECIAL "\"\t\r\n"
#define PSD_PATH_SPECIAL PSD_NAME_SPECIAL "<>:|?*\\"

_Static_assert(REDDO2D_PSD_TAGS <= 32u, "psd_layers.c: a word must have a bit for each tag");

// the words of the tags, at their places
static const char *const s_tags[REDDO2D_PSD_TAGS] = {
    "bone",  "slot",  "skin",  "scale", "rotate", "pad",  "folder", "overlay", "trim",  "ignore", "!bones", "!slots",
    "!name", "!path", "!bone", "!slot", "mesh",   "path", "origin", "merge",   "bones", "slots",  "name"};

// a tag in a name: its place in the table, its value, and the bytes from its bracket to the byte after its end
typedef struct
{
    unsigned int tag;
    Reddo2dPsdSpan value;
    unsigned int from;
    unsigned int end;
} PsdTag;

static unsigned int psd_length(const char *text, embed_word room)
{
    // a name is under PSD_READ_NAME bytes
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = room);
}

// the `length` bytes at `text` from `from` on without the blanks at their two ends
static Reddo2dPsdSpan psd_trimmed(const char *text, unsigned int from, unsigned int length)
{
    // the blanks are inside the text, and fit an unsigned int
    const unsigned int blank =
        (unsigned int)EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text + from, .cap = length, .other = PSD_BLANKS);
    const unsigned int left = length - blank;
    const unsigned int after = (unsigned int)EMBED_CALL(cellul.span_last, CatenaFinitaCfg, .src = text + from + blank,
                                                        .cap = left, .other = PSD_BLANKS);
    return (Reddo2dPsdSpan){from + blank, left - after};
}

// The place in the table of the tag with the word of `span` in `name`, REDDO2D_PSD_TAGS for another word
static unsigned int psd_tag_found(const char *name, Reddo2dPsdSpan span)
{
    char word[REDDO2D_CHAIN_BYTES] = {0};
    if (span.length >= EMBED_SIZEOF(word))
    {
        return REDDO2D_PSD_TAGS;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = word, .src = name + span.from, .bytes = span.length);
    unsigned int at = 0u;
    while ((at < REDDO2D_PSD_TAGS) && !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word, .other = s_tags[at],
                                                  .cap = EMBED_SIZEOF(word), .ci = 1))
    {
        at += 1u;
    }
    return at;
}

// The next tag of the `length` bytes at `name` from `at` on. A tag of REDDO2D_PSD_TAGS is the end of the name
static PsdTag psd_tag_next(const char *name, unsigned int length, unsigned int at)
{
    PsdTag found = {.tag = REDDO2D_PSD_TAGS, .from = length, .end = length};
    unsigned int from = at;
    while ((from < length) && (found.tag == REDDO2D_PSD_TAGS))
    {
        // each count is inside the name, and fits an unsigned int
        const unsigned int open = from + (unsigned int)EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = name + from,
                                                                  .cap = length - from, .other = "[");
        const unsigned int close = open + (unsigned int)EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = name + open,
                                                                   .cap = length - open, .other = "]");
        if (close >= length)
        {
            break;
        }
        const unsigned int inside = (close - open) - 1u;
        const unsigned int word = (unsigned int)EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = name + open + 1u,
                                                           .cap = inside, .other = ":");
        const unsigned int colon = (word < inside) ? 1u : 0u;
        found.tag = psd_tag_found(name, psd_trimmed(name, open + 1u, word));
        found.value = psd_trimmed(name, open + 1u + word + colon, inside - word - colon);
        found.from = open;
        found.end = close + 1u;
        from = open + 1u;
    }
    if (found.tag == REDDO2D_PSD_TAGS)
    {
        found.from = length;
        found.end = length;
    }
    return found;
}

// A read: the call, and the answer with the record that gives it
typedef struct
{
    const Reddo2dPsdLayersCfg *args;
    unsigned int answer;
    unsigned int record;
} PsdRead;

// the answer `answer` of the record `record` kept, where none is kept before it
static void psd_refused(PsdRead *read, unsigned int answer, unsigned int record)
{
    read->record = (read->answer == REDDO2D_READ) ? record : read->record;
    read->answer = (read->answer == REDDO2D_READ) ? answer : read->answer;
}

static int psd_has(const PsdRead *read, unsigned int record, unsigned int tag)
{
    return (read->args->records[record].tags & PSD_BIT(tag)) != 0u;
}

// 1 where the value of `tag` of the group `record` is a pattern, which has an asterisk
static int psd_patterned(const PsdRead *read, unsigned int record, unsigned int tag)
{
    const Reddo2dPsdSpan value = read->args->records[record].values[tag];
    const PsdReadLayer *const layer = &read->args->layers[record];
    return (layer->kind == PSD_READ_GROUP) && psd_has(read, record, tag) &&
           (EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = layer->name + value.from, .cap = value.length,
                       .other = "*") < value.length);
}

// The name of `record` without its tags into `out` of REDDO2D_CHAIN_BYTES bytes. A tag between two blanks takes one of
// them with it. A name can be empty here, as a pattern can fill it
static void psd_name_put(PsdRead *read, unsigned int record, char *out)
{
    const char *const name = read->args->layers[record].name;
    const unsigned int length = psd_length(name, PSD_READ_NAME);
    char joined[PSD_READ_NAME];
    unsigned int put = 0u;
    unsigned int at = 0u;
    while (at < length)
    {
        const PsdTag tag = psd_tag_next(name, length, at);
        const int blank = (put == 0u) || (joined[put - 1u] == ' ');
        // the blanks are inside the name, and fit an unsigned int
        at += blank ? (unsigned int)EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = name + at, .cap = tag.from - at,
                                               .other = PSD_BLANKS)
                    : 0u;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = joined + put, .src = name + at, .bytes = tag.from - at);
        put += tag.from - at;
        at = tag.end;
    }
    const Reddo2dPsdSpan whole = psd_trimmed(joined, 0u, put);
    const int fits = whole.length < REDDO2D_CHAIN_BYTES;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = joined + whole.from, .bytes = fits ? whole.length : 0u);
    out[fits ? whole.length : 0u] = '\0';
    if (!fits)
    {
        psd_refused(read, REDDO2D_TEXT_LONG, record);
    }
}

// The value of `tag` of `record` into `out`, or the name of the record where the tag has no value
static void psd_value_put(PsdRead *read, unsigned int record, unsigned int tag, char *out)
{
    const Reddo2dPsdSpan value = read->args->records[record].values[tag];
    if (value.length == 0u)
    {
        psd_name_put(read, record, out);
        return;
    }
    const int fits = value.length < REDDO2D_CHAIN_BYTES;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = read->args->layers[record].name + value.from,
               .bytes = fits ? value.length : 0u);
    out[fits ? value.length : 0u] = '\0';
    if (!fits)
    {
        psd_refused(read, REDDO2D_TEXT_LONG, record);
    }
}

// `text` of REDDO2D_CHAIN_BYTES bytes with the `before_length` bytes at `before` before it and those at `after` after
// it
static void psd_joined(PsdRead *read, unsigned int record, char *text, const char *before, unsigned int before_length,
                       const char *after, unsigned int after_length)
{
    char joined[REDDO2D_CHAIN_BYTES];
    VerbaLinea line = mmgr_line_over(joined, EMBED_SIZEOF(joined));
    (void)mmgr_line_put_n(&line, before, before_length);
    mmgr_line_put(&line, text);
    (void)mmgr_line_put_n(&line, after, after_length);
    if (mmgr_line_finish(&line) == 0u)
    {
        psd_refused(read, REDDO2D_TEXT_LONG, record);
        return;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = text, .src = joined, .bytes = EMBED_SIZEOF(joined));
}

// The patterns of `tag` in the groups round `record` put on `text`, the nearest group first. A record with the tag
// `stop` takes no pattern from the groups round it. A text that begins with a slash takes none. The answer is the count
// of the patterns
static unsigned int psd_patterns_put(PsdRead *read, unsigned int record, unsigned int tag, unsigned int stop,
                                     char *text)
{
    const Reddo2dPsdRecord *const records = read->args->records;
    unsigned int patterns = 0u;
    unsigned int at = record;
    while ((text[0] != '/') && !psd_has(read, at, stop) && (records[at].parent != REDDO2D_NONE))
    {
        at = records[at].parent;
        if (psd_patterned(read, at, tag))
        {
            const Reddo2dPsdSpan value = records[at].values[tag];
            const char *const pattern = read->args->layers[at].name + value.from;
            // the asterisk is inside the pattern, and its place fits an unsigned int
            const unsigned int star = (unsigned int)EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = pattern,
                                                               .cap = value.length, .other = "*");
            psd_joined(read, record, text, pattern, star, pattern + star + 1u, value.length - star - 1u);
            patterns += 1u;
        }
    }
    return patterns;
}

// The nearest record from `record` up that has a value of `tag`, and no pattern. REDDO2D_NONE where none has one
static unsigned int psd_nearest(const PsdRead *read, unsigned int record, unsigned int tag)
{
    unsigned int at = record;
    while ((at != REDDO2D_NONE) && (!psd_has(read, at, tag) || psd_patterned(read, at, tag)))
    {
        at = read->args->records[at].parent;
    }
    return at;
}

// 1 where `record` has the tag `tag` with no pattern, or where the group round it gives that tag to each record of its
// own by the tag `gives`. The tag `stop` of the record keeps that one away
static int psd_given(const PsdRead *read, unsigned int record, unsigned int tag, unsigned int gives, unsigned int stop)
{
    const unsigned int parent = read->args->records[record].parent;
    return (psd_has(read, record, tag) && !psd_patterned(read, record, tag)) ||
           ((parent != REDDO2D_NONE) && psd_has(read, parent, gives) && !psd_has(read, record, stop));
}

// `text` without its first slash and without the characters of `special`, as Spine leaves special characters out. An
// empty text is a refusal
static void psd_text_ended(PsdRead *read, unsigned int record, const char *special, char *text)
{
    const unsigned int length = psd_length(text, REDDO2D_CHAIN_BYTES);
    unsigned int at = (text[0] == '/') ? 1u : 0u;
    unsigned int put = 0u;
    while (at < length)
    {
        // each run is inside the text, and fits an unsigned int
        const unsigned int run = (unsigned int)EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text + at,
                                                          .cap = length - at, .other = special);
        // the two places of a run can meet, and the move goes one way
        EMBED_CALL(memor.move_down, MemoriaCfg, .dst = text + put, .src = text + at, .bytes = run);
        put += run;
        at += run + 1u;
    }
    text[put] = '\0';
    if (put == 0u)
    {
        psd_refused(read, REDDO2D_NAME_UNKNOWN, record);
    }
}

// The folders round `record` put before `text`, the nearest one first, up to a name that begins with a slash. A record
// with `skin` gives a folder where `skins` is 1, and its `folder` then gives none
static void psd_folders_put(PsdRead *read, unsigned int record, int skins, char *text)
{
    unsigned int at = record;
    while ((at != REDDO2D_NONE) && (text[0] != '/'))
    {
        const int skinned = psd_has(read, at, REDDO2D_PSD_SKIN);
        const int foldered = psd_has(read, at, REDDO2D_PSD_FOLDER) && !skinned;
        if (foldered || (skinned && skins))
        {
            char folder[REDDO2D_CHAIN_BYTES];
            psd_value_put(read, at, skinned ? REDDO2D_PSD_SKIN : REDDO2D_PSD_FOLDER, folder);
            if (folder[0] == '\0')
            {
                psd_refused(read, REDDO2D_NAME_UNKNOWN, at);
            }
            psd_joined(read, record, text, "/", 1u, "", 0u);
            psd_joined(read, record, text, folder, psd_length(folder, EMBED_SIZEOF(folder)), "", 0u);
        }
        at = read->args->records[at].parent;
    }
    psd_text_ended(read, record, skins ? PSD_PATH_SPECIAL : PSD_NAME_SPECIAL, text);
}

// The number of `tag` from `record` up into `number`, which stays where no record gives one. A value that is no number
// is a refusal
static void psd_number_put(PsdRead *read, unsigned int record, unsigned int tag, float *number)
{
    const unsigned int at = psd_nearest(read, record, tag);
    if (at == REDDO2D_NONE)
    {
        return;
    }
    char text[REDDO2D_CHAIN_BYTES];
    psd_value_put(read, at, tag, text);
    const char *end = text;
    const unsigned int length = psd_length(text, EMBED_SIZEOF(text));
    const float value = EMBED_CALL(cellul.to_float, TransfiguroCfg, .src = text, .end = &end);
    const int whole =
        (EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text, .cap = length, .other = PSD_NUMBERS) == length) &&
        (end == (text + length)) && (length != 0u);
    if (whole)
    {
        *number = value;
    }
    else
    {
        psd_refused(read, REDDO2D_NUMBER, at);
    }
}

// the trim of the image of `record` from its tag, or from that of a group round it
static unsigned int psd_trim_read(PsdRead *read, unsigned int record)
{
    static const struct
    {
        const char *word;
        unsigned int trim;
    } s_trims[6] = {{"true", REDDO2D_PSD_TRIM_PIXELS},  {"ws", REDDO2D_PSD_TRIM_PIXELS},
                    {"false", REDDO2D_PSD_TRIM_CANVAS}, {"canvas", REDDO2D_PSD_TRIM_CANVAS},
                    {"mask", REDDO2D_PSD_TRIM_MASK},    {"", REDDO2D_PSD_TRIM_PIXELS}};
    const unsigned int at = psd_nearest(read, record, REDDO2D_PSD_TRIM);
    if (at == REDDO2D_NONE)
    {
        return REDDO2D_PSD_TRIM_IMPORT;
    }
    char word[REDDO2D_CHAIN_BYTES] = {0};
    if (read->args->records[at].values[REDDO2D_PSD_TRIM].length != 0u)
    {
        psd_value_put(read, at, REDDO2D_PSD_TRIM, word);
    }
    for (unsigned int each = 0u; each < 6u; each += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word, .other = s_trims[each].word, .cap = EMBED_SIZEOF(word),
                       .ci = 1))
        {
            return s_trims[each].trim;
        }
    }
    psd_refused(read, REDDO2D_UNKNOWN, at);
    return REDDO2D_PSD_TRIM_IMPORT;
}

// the tags of each record, and the group round it
static void psd_records_read(PsdRead *read)
{
    unsigned int group = REDDO2D_NONE;
    for (unsigned int left = read->args->count; left != 0u; left -= 1u)
    {
        const unsigned int at = left - 1u;
        const PsdReadLayer *const layer = &read->args->layers[at];
        Reddo2dPsdRecord *const record = &read->args->records[at];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = record, .val = 0, .bytes = EMBED_SIZEOF(*record));
        record->parent = group;
        record->base = REDDO2D_NONE;
        record->swallowed = REDDO2D_NONE;
        record->bone = REDDO2D_NONE;
        const unsigned int length = psd_length(layer->name, PSD_READ_NAME);
        for (PsdTag tag = psd_tag_next(layer->name, length, 0u); tag.tag != REDDO2D_PSD_TAGS;
             tag = psd_tag_next(layer->name, length, tag.end))
        {
            record->tags |= PSD_BIT(tag.tag);
            record->values[tag.tag] = tag.value;
        }
        group = (layer->kind == PSD_READ_GROUP) ? at : group;
        if ((layer->kind == PSD_READ_GROUP_END) && (group != REDDO2D_NONE))
        {
            group = read->args->records[group].parent;
        }
    }
}

// The record that clips each clipped one: the first record under it in its group that nothing clips. `ground` of a
// group is that record so far
static void psd_bases_read(PsdRead *read)
{
    Reddo2dPsdRecord *const records = read->args->records;
    unsigned int top = REDDO2D_NONE;
    for (unsigned int at = 0u; at < read->args->count; at += 1u)
    {
        records[at].ground = REDDO2D_NONE;
    }
    for (unsigned int at = 0u; at < read->args->count; at += 1u)
    {
        const PsdReadLayer *const layer = &read->args->layers[at];
        unsigned int *const ground = (records[at].parent == REDDO2D_NONE) ? &top : &records[records[at].parent].ground;
        if (layer->kind != PSD_READ_GROUP_END)
        {
            records[at].base = (layer->clipped != 0u) ? *ground : REDDO2D_NONE;
            *ground = (records[at].base == REDDO2D_NONE) ? at : *ground;
        }
    }
}

// The bone of `record` found in the set by its name, or made in it round the record. The answer is its place
static unsigned int psd_bone_made(PsdRead *read, unsigned int record, unsigned int parent)
{
    Reddo2dPsdSet *const set = read->args->set;
    char name[REDDO2D_CHAIN_BYTES];
    if (psd_has(read, record, REDDO2D_PSD_BONE))
    {
        psd_value_put(read, record, REDDO2D_PSD_BONE, name);
    }
    else
    {
        psd_name_put(read, record, name);
    }
    (void)psd_patterns_put(read, record, REDDO2D_PSD_BONE, REDDO2D_PSD_NO_BONE, name);
    psd_text_ended(read, record, PSD_NAME_SPECIAL, name);
    for (unsigned int at = 0u; at < set->bones_count; at += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = set->bones[at].name, .other = name,
                       .cap = EMBED_SIZEOF(name)))
        {
            return at;
        }
    }
    if (set->bones_count >= read->args->bones_most)
    {
        psd_refused(read, REDDO2D_TABLE_FULL, record);
        return parent;
    }
    Reddo2dPsdBone *const bone = &set->bones[set->bones_count];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = bone->name, .src = name, .bytes = EMBED_SIZEOF(name));
    bone->parent = parent;
    bone->first = REDDO2D_NONE;
    set->bones_count += 1u;
    return set->bones_count - 1u;
}

// What each record takes from the group round it: whether the import leaves it out, the record that draws it, and its
// bone. The bones come into the set, each after the bone round it
static void psd_groups_read(PsdRead *read)
{
    Reddo2dPsdRecord *const records = read->args->records;
    for (unsigned int left = read->args->count; left != 0u; left -= 1u)
    {
        const unsigned int at = left - 1u;
        const PsdReadLayer *const layer = &read->args->layers[at];
        const unsigned int parent = records[at].parent;
        const int inside = parent != REDDO2D_NONE;
        const int hides = (read->args->hidden != 0u) && (layer->shown == 0u);
        const int gone = hides || psd_has(read, at, REDDO2D_PSD_IGNORE) || (layer->kind == PSD_READ_GROUP_END);
        records[at].out = (gone || (inside && (records[parent].out != 0u))) ? 1u : 0u;
        // a group with `merge`, one that another record clips, and one with `overlay` draw all inside them
        const int swallows =
            inside && (psd_has(read, parent, REDDO2D_PSD_MERGE) || psd_has(read, parent, REDDO2D_PSD_OVERLAY) ||
                       (records[parent].base != REDDO2D_NONE));
        const unsigned int round = inside ? records[parent].swallowed : REDDO2D_NONE;
        records[at].swallowed = (round != REDDO2D_NONE) ? round : (swallows ? parent : REDDO2D_NONE);
        records[at].bone = inside ? records[parent].bone : REDDO2D_NONE;
        if ((records[at].out == 0u) && (records[at].swallowed == REDDO2D_NONE) &&
            psd_given(read, at, REDDO2D_PSD_BONE, REDDO2D_PSD_BONES, REDDO2D_PSD_NO_BONES))
        {
            records[at].bone = psd_bone_made(read, at, records[at].bone);
        }
    }
}

// the names of the image `image` of its record
static void psd_image_named(PsdRead *read, Reddo2dPsdImage *image)
{
    const unsigned int record = image->record;
    char name[REDDO2D_CHAIN_BYTES];
    char plain[REDDO2D_CHAIN_BYTES];
    psd_name_put(read, record, plain);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = name, .src = plain, .bytes = EMBED_SIZEOF(name));
    (void)psd_patterns_put(read, record, REDDO2D_PSD_NAME, REDDO2D_PSD_NO_NAME, name);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = image->placeholder, .src = name, .bytes = EMBED_SIZEOF(name));
    psd_folders_put(read, record, 0, image->placeholder);
    // the path has its own value. Else it is the name, and a pattern of the path takes the name before its own patterns
    if (psd_has(read, record, REDDO2D_PSD_PATH) && !psd_patterned(read, record, REDDO2D_PSD_PATH))
    {
        psd_value_put(read, record, REDDO2D_PSD_PATH, plain);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = name, .src = plain, .bytes = EMBED_SIZEOF(name));
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = image->path, .src = plain, .bytes = EMBED_SIZEOF(plain));
    if (!psd_patterns_put(read, record, REDDO2D_PSD_PATH, REDDO2D_PSD_NO_PATH, image->path))
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = image->path, .src = name, .bytes = EMBED_SIZEOF(name));
    }
    psd_folders_put(read, record, 1, image->path);
    // the slot of the nearest record with one, and else the name
    psd_name_put(read, record, name);
    (void)psd_patterns_put(read, record, REDDO2D_PSD_NAME, REDDO2D_PSD_NO_NAME, name);
    unsigned int slotted = record;
    while ((slotted != REDDO2D_NONE) &&
           !psd_given(read, slotted, REDDO2D_PSD_SLOT, REDDO2D_PSD_SLOTS, REDDO2D_PSD_NO_SLOTS))
    {
        slotted = read->args->records[slotted].parent;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = image->slot, .src = name, .bytes = EMBED_SIZEOF(name));
    if ((slotted != REDDO2D_NONE) && psd_has(read, slotted, REDDO2D_PSD_SLOT))
    {
        psd_value_put(read, slotted, REDDO2D_PSD_SLOT, image->slot);
    }
    else if (slotted != REDDO2D_NONE)
    {
        psd_name_put(read, slotted, image->slot);
    }
    (void)psd_patterns_put(read, record, REDDO2D_PSD_SLOT, REDDO2D_PSD_NO_SLOT, image->slot);
    psd_text_ended(read, record, PSD_NAME_SPECIAL, image->slot);
    const unsigned int skin = psd_nearest(read, record, REDDO2D_PSD_SKIN);
    image->skin[0] = '\0';
    if (skin != REDDO2D_NONE)
    {
        psd_value_put(read, skin, REDDO2D_PSD_SKIN, image->skin);
        psd_text_ended(read, record, PSD_NAME_SPECIAL, image->skin);
    }
}

// the values of the image of the record `record` into `image`
static void psd_image_read(PsdRead *read, unsigned int record, Reddo2dPsdImage *image)
{
    const Reddo2dPsdRecord *const own = &read->args->records[record];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = image, .val = 0, .bytes = EMBED_SIZEOF(*image));
    image->record = record;
    image->bone = own->bone;
    image->scale = 1.0f;
    float pad = -1.0f;
    psd_number_put(read, record, REDDO2D_PSD_SCALE, &image->scale);
    psd_number_put(read, record, REDDO2D_PSD_ROTATE, &image->rotate);
    psd_number_put(read, record, REDDO2D_PSD_PAD, &pad);
    if (!(image->scale >= REDDO2D_PSD_SCALE_LEAST) || (image->scale > REDDO2D_PSD_SCALE_MOST) ||
        (pad > REDDO2D_PSD_PAD_MOST))
    {
        psd_refused(read, REDDO2D_NUMBER, record);
    }
    else
    {
        // a padding is REDDO2D_PSD_PAD_MOST at most, and one below 0 is that of the import
        image->pad = (pad < 0.0f) ? -1 : (int)pad;
    }
    image->trim = psd_trim_read(read, record);
    if (psd_has(read, record, REDDO2D_PSD_MESH))
    {
        const int linked = own->values[REDDO2D_PSD_MESH].length != 0u;
        image->attachment = linked ? REDDO2D_PSD_LINKED : REDDO2D_PSD_MESHED;
        if (linked)
        {
            psd_value_put(read, record, REDDO2D_PSD_MESH, image->mesh);
            psd_text_ended(read, record, PSD_NAME_SPECIAL, image->mesh);
        }
    }
    // the blend of the nearest record that has another one than Normal
    unsigned int blended = record;
    while ((blended != REDDO2D_NONE) && (read->args->layers[blended].blend == PSD_NORMAL))
    {
        blended = read->args->records[blended].parent;
    }
    image->blend = (blended != REDDO2D_NONE) ? read->args->layers[blended].blend : PSD_NORMAL;
    psd_image_named(read, image);
}

// 1 where the two images take one file, or one placeholder of one `slot` in one skin
static int psd_images_meet(const Reddo2dPsdImage *one, const Reddo2dPsdImage *other)
{
    const embed_word room = REDDO2D_CHAIN_BYTES;
    // a disk can take two names that differ in case alone as one
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one->path, .other = other->path, .cap = room, .ci = 1) ||
           (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one->placeholder, .other = other->placeholder, .cap = room) &&
            EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one->slot, .other = other->slot, .cap = room) &&
            EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one->skin, .other = other->skin, .cap = room));
}

// the images of the file into the set, and the first image of each bone from the top of the file down
static void psd_images_read(PsdRead *read)
{
    Reddo2dPsdSet *const set = read->args->set;
    const Reddo2dPsdRecord *const records = read->args->records;
    for (unsigned int at = 0u; (at < read->args->count) && (read->answer == REDDO2D_READ); at += 1u)
    {
        const int drawn = (read->args->layers[at].kind == PSD_READ_LAYER) || psd_has(read, at, REDDO2D_PSD_MERGE);
        const int whole = (records[at].out == 0u) && (records[at].swallowed == REDDO2D_NONE) &&
                          (records[at].base == REDDO2D_NONE) && !psd_has(read, at, REDDO2D_PSD_OVERLAY);
        if (!drawn || !whole)
        {
            continue;
        }
        if (psd_has(read, at, REDDO2D_PSD_ORIGIN))
        {
            set->origin = at;
            continue;
        }
        if (set->images_count >= read->args->images_most)
        {
            psd_refused(read, REDDO2D_TABLE_FULL, at);
            return;
        }
        Reddo2dPsdImage *const image = &set->images[set->images_count];
        psd_image_read(read, at, image);
        for (unsigned int other = 0u; other < set->images_count; other += 1u)
        {
            if (psd_images_meet(image, &set->images[other]))
            {
                psd_refused(read, REDDO2D_TWICE, at);
            }
        }
        set->images_count += 1u;
    }
    for (unsigned int left = set->images_count; left != 0u; left -= 1u)
    {
        unsigned int bone = set->images[left - 1u].bone;
        while (bone != REDDO2D_NONE)
        {
            Reddo2dPsdBone *const own = &set->bones[bone];
            own->first = (own->first == REDDO2D_NONE) ? (left - 1u) : own->first;
            bone = own->parent;
        }
    }
}

unsigned int reddo2d_psd_layers_read(const Reddo2dPsdLayersCfg *args)
{
    PsdRead read = {.args = args, .answer = REDDO2D_READ, .record = REDDO2D_NONE};
    args->set->images_count = 0u;
    args->set->bones_count = 0u;
    args->set->origin = REDDO2D_NONE;
    psd_records_read(&read);
    psd_bases_read(&read);
    psd_groups_read(&read);
    psd_images_read(&read);
    *args->record_out = read.record;
    return read.answer;
}

int reddo2d_psd_layers_inside(const Reddo2dPsdLayersCfg *args)
{
    unsigned int at = args->record;
    while ((at != REDDO2D_NONE) && (at != args->within))
    {
        at = args->records_read[at].parent;
    }
    return at != REDDO2D_NONE;
}

// the parts between slashes that the names `one` and `other` share from their ends, 0 where their last parts differ
static unsigned int psd_parts_shared(const char *one, const char *other)
{
    unsigned int lengths[2] = {psd_length(one, REDDO2D_CHAIN_BYTES), psd_length(other, REDDO2D_CHAIN_BYTES)};
    unsigned int shared = 0u;
    int alike = 1;
    while (alike)
    {
        // each part is inside its name, and fits an unsigned int
        const unsigned int part = (unsigned int)EMBED_CALL(cellul.span_not_last, CatenaFinitaCfg, .src = one,
                                                           .cap = lengths[0], .other = "/");
        const unsigned int own = (unsigned int)EMBED_CALL(cellul.span_not_last, CatenaFinitaCfg, .src = other,
                                                          .cap = lengths[1], .other = "/");
        alike = (part == own) && (part != 0u) &&
                (EMBED_CALL(memor.cmp, MemoriaCfg, .src = one + lengths[0] - part, .other = other + lengths[1] - own,
                            .bytes = part) == 0);
        shared += alike ? 1u : 0u;
        alike = alike && (lengths[0] > part) && (lengths[1] > own);
        lengths[0] -= alike ? (part + 1u) : 0u;
        lengths[1] -= alike ? (own + 1u) : 0u;
    }
    return shared;
}

unsigned int reddo2d_psd_layers_mesh(const Reddo2dPsdLayersCfg *args)
{
    const Reddo2dPsdSet *const set = args->set_read;
    unsigned int found = REDDO2D_NONE;
    unsigned int most = 0u;
    for (unsigned int at = 0u; at < set->images_count; at += 1u)
    {
        const unsigned int shared = (set->images[at].attachment == REDDO2D_PSD_MESHED)
                                        ? psd_parts_shared(set->images[args->record].mesh, set->images[at].placeholder)
                                        : 0u;
        found = (shared > most) ? at : found;
        most = (shared > most) ? shared : most;
    }
    return found;
}
