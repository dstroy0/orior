// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine_binary_internal.h: the read of the binary export of Spine, the file `.skel`. The read writes the JSON that
// Spine exports for the same skeleton, and the import then reads that JSON (spine.c). Thus one import holds each rule
// of the format, and the binary has no second one.
//
// One source holds the reads of the values, the writes of the JSON and the head (spine_binary.c). Another reads the
// bones, the `slot` records, the constraints and the events (spine_binary_record.c). The skins and the animations have
// one source each (spine_binary_skin.c, spine_binary_animation.c).
//
// A value of the binary has no name and no mark, and its place alone tells what it is. Thus each read takes the values
// in the order of the version of the file
#ifndef REDDO2D_SPINE_BINARY_INTERNAL_H
#define REDDO2D_SPINE_BINARY_INTERNAL_H
#include "spine_internal.h"

// The lists of the names of a file, in the order of these numbers. A record of the file names another by its place in
// one of them. SPINE_LIST_STRINGS is the table of texts of version 3.8 and later. SPINE_LIST_KINDS holds the kind of
// each constraint of version 4.3, and SPINE_LIST_AUDIO the audio of each event. SPINE_LIST_DRIVEN holds the name of the
// animation of each slider, which the file gives after the animations
#define SPINE_LIST_STRINGS 0u
#define SPINE_LIST_BONES 1u
#define SPINE_LIST_SLOTS 2u
#define SPINE_LIST_IK 3u
#define SPINE_LIST_TRANSFORM 4u
#define SPINE_LIST_PATH 5u
#define SPINE_LIST_PHYSICS 6u
#define SPINE_LIST_CONSTRAINTS 7u
#define SPINE_LIST_KINDS 8u
#define SPINE_LIST_SKINS 9u
#define SPINE_LIST_EVENTS 10u
#define SPINE_LIST_AUDIO 11u
#define SPINE_LIST_SLIDER 12u
#define SPINE_LIST_ANIMATIONS 13u
#define SPINE_LIST_DRIVEN 14u
#define SPINE_LISTS 15u

// the place of the text `default`, the name that the file does not hold of its first skin
#define SPINE_PLACE_DEFAULT REDDO2D_NONE

// The read of a binary. It holds the bytes of the file with their count, the place of the next byte, and the version of
// Spine. Then come the line of the JSON, and whether the next member of the JSON is the first of its bracket. `extra`
// is whether the file holds the data of the editor of Spine.
//
// `places` is one cell that holds the lists, each from its place in `starts` with its count in `counts`. An element is
// the place of a text in the file. `used` is the count of the elements of every list. `images` is the place of the text
// `images` of the head, 0 where it has none. `answer` is REDDO2D_READ up to the first refusal, and after a refusal each
// read gives 0. `refused_at` is the place of the next byte at that refusal.
//
// `sliders` is the count of the sliders so far. `driven` is the place in `places` of the list SPINE_LIST_DRIVEN of the
// pass before, REDDO2D_NONE in the first pass
typedef struct
{
    const unsigned char *bytes;
    unsigned int length;
    unsigned int at;
    unsigned int version;
    VerbaLinea *out;
    embed_bool first;
    embed_bool extra;
    unsigned int *places;
    unsigned int starts[SPINE_LISTS];
    unsigned int counts[SPINE_LISTS];
    unsigned int used;
    unsigned int images;
    unsigned int sliders;
    unsigned int driven;
    unsigned int answer;
    unsigned int refused_at;
} SpineBinary;

// The first refusal `answer` of the read kept, where `refused` holds
void spine_binary_refused(SpineBinary *binary, embed_bool refused, unsigned int answer);
// The next byte, truth, float and int of 4 bytes. The int has its highest byte first, and so has the float. A read past
// the end of the file is REDDO2D_UNREAD, and a float that is not finite is REDDO2D_RANGE
unsigned int spine_binary_byte(SpineBinary *binary);
embed_bool spine_binary_truth(SpineBinary *binary);
double spine_binary_float(SpineBinary *binary);
unsigned int spine_binary_word(SpineBinary *binary);
// The next int of 1 to 5 bytes, 7 bits in each, the lowest first
unsigned int spine_binary_count(SpineBinary *binary);
// The next int of 1 to 5 bytes with its sign in its lowest bit
embed_i32 spine_binary_signed(SpineBinary *binary);
// The place of the next text, after its bytes
unsigned int spine_binary_text(SpineBinary *binary);
// The place of the next text that a file can give through its table of texts, 0 where it gives none. Up to version 3.7
// the text itself is there
unsigned int spine_binary_reference(SpineBinary *binary);
// Whether the text at `place` is there with a byte at least
embed_bool spine_binary_held(const SpineBinary *binary, unsigned int place);

// `count` elements put after the last element of the list `list`, each 0. The list begins where it has none. A list
// takes all its elements before another list takes more
void spine_binary_grown(SpineBinary *binary, unsigned int list, unsigned int count);
// The element `index` of the list `list` made `place`
void spine_binary_listed(SpineBinary *binary, unsigned int list, unsigned int index, unsigned int place);
// The element `index` of the list `list`. An index past the list is REDDO2D_RANGE
unsigned int spine_binary_found(SpineBinary *binary, unsigned int list, unsigned int index);

// The writes of the JSON. `name` is the name of the member, or EMBED_NULL for an element of an array.
//
// The bracket `bracket` opened, and closed
void spine_binary_opened(SpineBinary *binary, const char *name, char bracket);
void spine_binary_closed(SpineBinary *binary, char bracket);
// The bracket `bracket` opened as the member of the name at `place` in the file
void spine_binary_opened_at(SpineBinary *binary, unsigned int place, char bracket);
void spine_binary_number_put(SpineBinary *binary, const char *name, double value);
void spine_binary_truth_put(SpineBinary *binary, const char *name, embed_bool value);
void spine_binary_word_put(SpineBinary *binary, const char *name, const char *word);
// The word at `code` of the `count` words of `words`. A code past the words is REDDO2D_UNKNOWN
void spine_binary_code_put(SpineBinary *binary, const char *name, const char *const *words, unsigned int count,
                           unsigned int code);
// The text at `place` in the file
void spine_binary_text_put(SpineBinary *binary, const char *name, unsigned int place);
// The color `value` as `digits` digits of hex, where it is not `fallback`
void spine_binary_color_put(SpineBinary *binary, const char *name, unsigned int value, unsigned int digits,
                            unsigned int fallback);
// The next float put, where it is not `fallback`
void spine_binary_float_put(SpineBinary *binary, const char *name, double fallback);
// The next `count` floats put as an array
void spine_binary_floats_put(SpineBinary *binary, const char *name, unsigned int count);
// The truth `value` put where it is not `fallback`
void spine_binary_mark_put(SpineBinary *binary, const char *name, embed_bool value, embed_bool fallback);

// The version of the binary `bytes` as SPINE_VERSION gives it, 0 where the file is not a binary of Spine
unsigned int spine_binary_version(const unsigned char *bytes, unsigned int length);
// The binary of the call `args` written onto `json` as JSON. The answer is REDDO2D_READ, or a refusal of
// reddo2d_spine_imported
unsigned int spine_binary_written(const Reddo2dSpineCfg *args, PlatformText *json);

// The parts of the file in their order, each written as its members of the JSON
void spine_binary_records_put(SpineBinary *binary);
void spine_binary_skins_put(SpineBinary *binary);
void spine_binary_events_put(SpineBinary *binary);
void spine_binary_animations_put(SpineBinary *binary);

#endif
