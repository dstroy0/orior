// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_field.c: the fields of the skeleton editor that take a typed text
#include "skeleton_field.h"

#include "skeleton_editor.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the bytes that a field of the bar takes, those of a frame that can stand between two frames, and those of a number
#define FIELD_DIGITS "0123456789"
#define FIELD_FRAMES "0123456789."
#define FIELD_NUMBERS "0123456789+-*/.,=() abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ"
// the bytes that no text of an event takes, as a quoted word of the grammar has no escape
#define FIELD_UNWORDED "\"\r\n\t"
// the bytes that no name of a thing takes, as a statement ends the name there
#define FIELD_UNNAMED "\"\t\r\n"
// the bytes of the name of a key at most
#define FIELD_KEY 16ULL

R2dSkeletonFieldOwner r2d_skeleton_field_owner(const R2dSkeletonFieldCfg *args)
{
    // the first field of each owner, in the order of the fields
    static const R2dSkeletonFieldOwner s_firsts[] = {
        {R2D_SKELETON_FIELD_OF_BAR, R2D_SKELETON_FIELD_FRAME},
        {R2D_SKELETON_FIELD_OF_VALUE, R2D_SKELETON_FIELD_VALUES},
        {R2D_SKELETON_FIELD_OF_LENGTH, R2D_SKELETON_FIELD_LENGTH},
        {R2D_SKELETON_FIELD_OF_COLOR, R2D_SKELETON_FIELD_COLOR},
        {R2D_SKELETON_FIELD_OF_SPLIT, R2D_SKELETON_FIELD_SPLIT},
        {R2D_SKELETON_FIELD_OF_RENAME, R2D_SKELETON_FIELD_RENAME},
        {R2D_SKELETON_FIELD_OF_SEARCH, R2D_SKELETON_FIELD_SEARCH},
        {R2D_SKELETON_FIELD_OF_REPLACE, R2D_SKELETON_FIELD_FIND},
        {R2D_SKELETON_FIELD_OF_TINT, R2D_SKELETON_FIELD_TINT},
        {R2D_SKELETON_FIELD_OF_EVENT, R2D_SKELETON_FIELD_EVENT},
        {R2D_SKELETON_FIELD_OF_CONSTRAINT, R2D_SKELETON_FIELD_CONSTRAINT},
        {R2D_SKELETON_FIELD_OF_GRID, R2D_SKELETON_FIELD_GRID},
        {R2D_SKELETON_FIELD_OF_EXPORT, R2D_SKELETON_FIELD_EXPORT},
        {R2D_SKELETON_FIELD_OF_SLIDER, R2D_SKELETON_FIELD_SLIDER},
    };
    R2dSkeletonFieldOwner found = s_firsts[0];
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_firsts) / EMBED_SIZEOF(s_firsts[0])); at += 1u)
    {
        found = (args->field >= s_firsts[at].at) ? s_firsts[at] : found;
    }
    return (R2dSkeletonFieldOwner){.owner = found.owner, .at = args->field - found.at};
}

int r2d_skeleton_field_worded(const R2dSkeletonFieldCfg *args)
{
    const R2dSkeletonFieldOwner own = r2d_skeleton_field_owner(args);
    const int texted = (own.at == R2D_SKELETON_EVENT_STRING) || (own.at == R2D_SKELETON_EVENT_AUDIO);
    return (own.owner == R2D_SKELETON_FIELD_OF_RENAME) || (own.owner == R2D_SKELETON_FIELD_OF_SEARCH) ||
           (own.owner == R2D_SKELETON_FIELD_OF_REPLACE) || (own.owner == R2D_SKELETON_FIELD_OF_EXPORT) ||
           ((own.owner == R2D_SKELETON_FIELD_OF_EVENT) && texted) ||
           ((own.owner == R2D_SKELETON_FIELD_OF_CONSTRAINT) && args->paths);
}

// 1 where the field takes the hex digits of a color
static int field_hexed(const R2dSkeletonFieldCfg *args)
{
    const R2dSkeletonFieldOwner own = r2d_skeleton_field_owner(args);
    return (own.owner == R2D_SKELETON_FIELD_OF_COLOR) ||
           ((own.owner == R2D_SKELETON_FIELD_OF_TINT) && (own.at == R2D_SKELETON_TINT_HEX));
}

int r2d_skeleton_field_steps(const R2dSkeletonFieldCfg *args)
{
    return (r2d_skeleton_field_owner(args).owner != R2D_SKELETON_FIELD_OF_BAR) && !field_hexed(args) &&
           !r2d_skeleton_field_worded(args);
}

unsigned int r2d_skeleton_field_put(const R2dSkeletonFieldCfg *args)
{
    const unsigned int owner = r2d_skeleton_field_owner(args).owner;
    const int worded = r2d_skeleton_field_worded(args);
    const int colored = field_hexed(args);
    // the number of bones of Split and a number of Slot Color have digits alone, as a frame has
    const int valued = (owner != R2D_SKELETON_FIELD_OF_BAR) && (owner != R2D_SKELETON_FIELD_OF_SPLIT) &&
                       (owner != R2D_SKELETON_FIELD_OF_TINT);
    const unsigned int numbers = valued ? (R2D_SKELETON_MATH_BYTES - 1u) : R2D_SKELETON_FIELD_DIGITS;
    const unsigned int room = worded ? (R2D_SKELETON_FIELD_LONG - 1u) : (colored ? args->digits : numbers);
    const char *const whole = (args->field == R2D_SKELETON_FIELD_FRAME) ? FIELD_FRAMES : FIELD_DIGITS;
    const char *const taken = colored ? R2D_SKELETON_COLOR_DIGITS : (valued ? FIELD_NUMBERS : whole);
    const char *const refused = (owner == R2D_SKELETON_FIELD_OF_RENAME) ? FIELD_UNNAMED : FIELD_UNWORDED;
    const unsigned long long fits =
        worded ? EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = args->text, .cap = args->length, .other = refused)
               : EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = args->text, .cap = args->length, .other = taken);
    // `kept` is a length of the text of this field, and so it is `room` at most
    if ((fits != args->length) || (args->length > (unsigned long long)(room - args->kept)))
    {
        return REDDO2D_NONE;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->text_out + args->kept, .src = args->text, .bytes = args->length);
    // the bytes are fewer than R2D_SKELETON_FIELD_LONG, far inside an unsigned int
    return args->kept + (unsigned int)args->length;
}

unsigned int r2d_skeleton_field_erased(const R2dSkeletonFieldCfg *args)
{
    unsigned int left = args->kept - (unsigned int)(args->kept != 0u);
    // a character of a text has 4 bytes at most, and each byte after its first begins with the bits 10
    for (unsigned int at = 0u; (at < 3u) && (left != 0u); at += 1u)
    {
        // a byte read with no sign
        left -= (unsigned int)(((unsigned char)args->text[left] & 0xC0u) == 0x80u);
    }
    return left;
}

R2dSkeletonFieldStep r2d_skeleton_field_stepped(const R2dSkeletonFieldCfg *args)
{
    static const char *const s_keys[4] = {"Up", "Down", "Shift+Up", "Shift+Down"};
    R2dSkeletonFieldStep step = {0.0f, 0};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->text, .other = s_keys[at], .cap = FIELD_KEY))
        {
            step = (R2dSkeletonFieldStep){.steps = ((at % 2u) == 0u) ? 1.0f : -1.0f, .fine = at >= 2u};
        }
    }
    return step;
}
