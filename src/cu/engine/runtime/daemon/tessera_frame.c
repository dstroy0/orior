// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "memoria_operor/memoria_operor.h"
#include "tessera.h"

#define TESSERA_AT_MAGIC 0u
#define TESSERA_AT_VERSION 4u
#define TESSERA_AT_TYPE 8u
#define TESSERA_AT_OVERRIDE 12u
#define TESSERA_AT_DEVICE 16u
#define TESSERA_AT_SIGNUM 32u
#define TESSERA_AT_DECLARED 64u
#define TESSERA_AT_RUNNING 72u
#define TESSERA_AT_SWEEP 80u
#define TESSERA_AT_BLANK 88u
#define TESSERA_AT_BYTES 96u
#define TESSERA_AT_MEASURED 104u
#define TESSERA_AT_IDENTITY 112u
#define TESSERA_AT_LUID 120u

_Static_assert(TESSERA_AT_SIGNUM + ENGINE_SIGNUM_BYTES == TESSERA_AT_DECLARED,
               "tessera: the signum ends where the declared bytes begin");
_Static_assert(TESSERA_AT_LUID + 8u == TESSERA_FRAME_BYTES, "tessera: the luid ends the frame");

static void tessera_put_word(unsigned char *bytes, unsigned int at, unsigned int value)
{
    for (unsigned int byte = 0u; byte < 4u; byte += 1u)
    {
        // one byte of the word, taken from the bottom
        bytes[at + byte] = (unsigned char)((value >> (8u * byte)) & 0xFFu);
    }
}

static void tessera_put_long(unsigned char *bytes, unsigned int at, unsigned long long value)
{
    for (unsigned int byte = 0u; byte < 8u; byte += 1u)
    {
        // one byte of the long, taken from the bottom
        bytes[at + byte] = (unsigned char)((value >> (8u * byte)) & 0xFFULL);
    }
}

static unsigned int tessera_get_word(const unsigned char *bytes, unsigned int at)
{
    unsigned int value = 0u;
    for (unsigned int byte = 0u; byte < 4u; byte += 1u)
    {
        value |= (unsigned int)bytes[at + byte] << (8u * byte);
    }
    return value;
}

static unsigned long long tessera_get_long(const unsigned char *bytes, unsigned int at)
{
    unsigned long long value = 0ULL;
    for (unsigned int byte = 0u; byte < 8u; byte += 1u)
    {
        value |= (unsigned long long)bytes[at + byte] << (8u * byte);
    }
    return value;
}

static int tessera_type_known(unsigned int type)
{
    return ((type >= TESSERA_REQUEST_SUBMIT) && (type <= TESSERA_REQUEST_MEASURED)) ||
           ((type >= TESSERA_NOTICE_ADMITTED) && (type <= TESSERA_NOTICE_REFUSED));
}

int tessera_frame_pack(const TesseraFrame *frame, unsigned char bytes[TESSERA_FRAME_BYTES])
{
    if ((frame->magic != TESSERA_MAGIC) || (frame->version != TESSERA_VERSION) || !tessera_type_known(frame->type) ||
        (frame->override_budget > 1u) || (frame->blank != 0ULL))
    {
        return 0;
    }
    tessera_put_word(bytes, TESSERA_AT_MAGIC, frame->magic);
    tessera_put_word(bytes, TESSERA_AT_VERSION, frame->version);
    tessera_put_word(bytes, TESSERA_AT_TYPE, frame->type);
    tessera_put_word(bytes, TESSERA_AT_OVERRIDE, frame->override_budget);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = bytes + TESSERA_AT_DEVICE, .src = frame->device,
               .bytes = TESSERA_DEVICE_BYTES);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = bytes + TESSERA_AT_SIGNUM, .src = frame->signum.bytes,
               .bytes = ENGINE_SIGNUM_BYTES);
    tessera_put_long(bytes, TESSERA_AT_DECLARED, frame->declared);
    tessera_put_long(bytes, TESSERA_AT_RUNNING, frame->grace_microseconds);
    tessera_put_long(bytes, TESSERA_AT_SWEEP, frame->sweep_microseconds);
    tessera_put_long(bytes, TESSERA_AT_BLANK, 0ULL);
    tessera_put_long(bytes, TESSERA_AT_BYTES, frame->bytes);
    tessera_put_long(bytes, TESSERA_AT_MEASURED, frame->measured);
    tessera_put_long(bytes, TESSERA_AT_IDENTITY, frame->identity);
    tessera_put_long(bytes, TESSERA_AT_LUID, frame->luid);
    return 1;
}

int tessera_frame_unpack(const unsigned char bytes[TESSERA_FRAME_BYTES], TesseraFrame *frame)
{
    TesseraFrame read;
    read.magic = tessera_get_word(bytes, TESSERA_AT_MAGIC);
    read.version = tessera_get_word(bytes, TESSERA_AT_VERSION);
    read.type = tessera_get_word(bytes, TESSERA_AT_TYPE);
    read.override_budget = tessera_get_word(bytes, TESSERA_AT_OVERRIDE);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = read.device, .src = bytes + TESSERA_AT_DEVICE,
               .bytes = TESSERA_DEVICE_BYTES);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = read.signum.bytes, .src = bytes + TESSERA_AT_SIGNUM,
               .bytes = ENGINE_SIGNUM_BYTES);
    read.declared = tessera_get_long(bytes, TESSERA_AT_DECLARED);
    read.grace_microseconds = tessera_get_long(bytes, TESSERA_AT_RUNNING);
    read.sweep_microseconds = tessera_get_long(bytes, TESSERA_AT_SWEEP);
    read.blank = tessera_get_long(bytes, TESSERA_AT_BLANK);
    read.bytes = tessera_get_long(bytes, TESSERA_AT_BYTES);
    read.measured = tessera_get_long(bytes, TESSERA_AT_MEASURED);
    read.identity = tessera_get_long(bytes, TESSERA_AT_IDENTITY);
    read.luid = tessera_get_long(bytes, TESSERA_AT_LUID);
    if ((read.magic != TESSERA_MAGIC) || (read.version != TESSERA_VERSION) || !tessera_type_known(read.type) ||
        (read.override_budget > 1u) || (read.blank != 0ULL))
    {
        return 0;
    }
    *frame = read;
    return 1;
}
