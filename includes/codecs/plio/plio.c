// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// plio.c: the PLIO line list written and read as cfitsio writes and reads it. The list counts its words from 1, as
// the SPP source did, and so does the code here
#include "plio.h"

#include "memoria_operor/memoria_operor.h"

#define PLIO_DATA_MAX 4095LL
#define PLIO_VALUE_MAX 16777215LL

typedef struct
{
    short *out;
    unsigned long long capacity;
    // the next word to write, counted from 1
    unsigned long long op;
    unsigned int overflow;
} PlioWriter;

static void plio_word(PlioWriter *writer, unsigned long long at, long long value)
{
    if ((at >= 1ULL) && (at <= writer->capacity))
    {
        writer->out[at - 1ULL] = (short)value;
    }
    else
    {
        writer->overflow = 1u;
    }
}

static void plio_put(PlioWriter *writer, long long value)
{
    plio_word(writer, writer->op, value);
    writer->op += 1ULL;
}

static long long plio_least(long long left, long long right)
{
    return (left < right) ? left : right;
}

// One run ended at pixel `ip`: `np` pixels of `pv` from `x1`, after `nz` zeros from `iz`. A change of value goes
// out first, whole where it is more than 4095 from the last one. Then the zeros, then the run, each in words of at
// most 4095. A lone pixel folds into the word before it
static void plio_run(PlioWriter *writer, long long pv, long long np, long long nz, long long *hi)
{
    if (pv > 0LL)
    {
        const long long dv = pv - *hi;
        if (dv != 0LL)
        {
            *hi = pv;
            if (((dv < 0LL) ? -dv : dv) > PLIO_DATA_MAX)
            {
                plio_put(writer, (pv & PLIO_DATA_MAX) + 4096LL);
                plio_put(writer, pv / 4096LL);
            }
            else
            {
                plio_put(writer, (dv < 0LL) ? (-dv + 12288LL) : (dv + 8192LL));
                if ((np == 1LL) && (nz == 0LL))
                {
                    plio_word(writer, writer->op - 1ULL, (long long)writer->out[writer->op - 2ULL] | 16384LL);
                    return;
                }
            }
        }
    }
    if (nz > 0LL)
    {
        long long left = nz;
        while (left > 0LL)
        {
            plio_put(writer, plio_least(PLIO_DATA_MAX, left));
            left -= PLIO_DATA_MAX;
        }
        if ((np == 1LL) && (pv > 0LL))
        {
            plio_word(writer, writer->op - 1ULL, (long long)writer->out[writer->op - 2ULL] + 20481LL);
            return;
        }
    }
    long long left = np;
    while (left > 0LL)
    {
        plio_put(writer, plio_least(PLIO_DATA_MAX, left) + 16384LL);
        left -= PLIO_DATA_MAX;
    }
}

long long plio_encode(const int *values, unsigned long long count, short *out, unsigned long long capacity)
{
    if ((values == EMBED_NULL) || (out == EMBED_NULL) || (count == 0ULL))
    {
        return -1LL;
    }
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        if ((values[at] < 0) || ((long long)values[at] > PLIO_VALUE_MAX))
        {
            return -1LL;
        }
    }
    PlioWriter writer = {out, capacity, 8ULL, 0u};
    plio_word(&writer, 3ULL, -100LL);
    plio_word(&writer, 2ULL, 7LL);
    plio_word(&writer, 1ULL, 0LL);
    plio_word(&writer, 6ULL, 0LL);
    plio_word(&writer, 7ULL, 0LL);
    // pixels count from xs = 1 to xe
    const long long xe = (long long)count;
    long long pv = (long long)values[0];
    long long nv = 0LL;
    long long x1 = 1LL;
    long long iz = 1LL;
    long long hi = 1LL;
    for (long long ip = 1LL; ip <= xe; ip += 1LL)
    {
        if (ip < xe)
        {
            nv = (long long)values[ip];
            if (nv == pv)
            {
                continue;
            }
            if (pv == 0LL)
            {
                pv = nv;
                x1 = ip + 1LL;
                continue;
            }
        }
        else if (pv == 0LL)
        {
            x1 = xe + 1LL;
        }
        plio_run(&writer, pv, ip - x1 + 1LL, x1 - iz, &hi);
        x1 = ip + 1LL;
        iz = x1;
        pv = nv;
    }
    const long long words = (long long)writer.op - 1LL;
    plio_word(&writer, 4ULL, words % 32768LL);
    plio_word(&writer, 5ULL, words / 32768LL);
    return (writer.overflow != 0u) ? -1LL : words;
}

// the list's word at `at`, counted from 1; 0 where it lies past the list
static unsigned int plio_at(const short *list, unsigned long long words, long long at, long long *value)
{
    if ((at < 1LL) || ((unsigned long long)at > words))
    {
        return 0u;
    }
    *value = (long long)list[at - 1LL];
    return 1u;
}

int plio_decode(const short *list, unsigned long long words, int *values, unsigned long long count)
{
    if ((list == EMBED_NULL) || (values == EMBED_NULL) || (words < 7ULL))
    {
        return 0;
    }
    // an old list keeps its length in word 3; a new one marks it below zero and keeps the length in words 4 and 5
    const long long length = (list[2] > 0) ? (long long)list[2] : (((long long)list[4] << 15u) + (long long)list[3]);
    const long long first = (list[2] > 0) ? 4LL : ((long long)list[1] + 1LL);
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        values[at] = 0;
    }
    if ((count == 0ULL) || (length <= 0LL))
    {
        return 1;
    }
    const long long xe = (long long)count;
    // the next pixel to write and the pixel the list stands at, each counted from 1
    long long op = 1LL;
    long long x1 = 1LL;
    long long pv = 1LL;
    unsigned int skip = 0u;
    for (long long ip = first; ip <= length; ip += 1LL)
    {
        if (skip != 0u)
        {
            skip = 0u;
            continue;
        }
        long long word = 0LL;
        if (!plio_at(list, words, ip, &word))
        {
            return 0;
        }
        const long long opcode = word / 4096LL;
        const long long data = word & PLIO_DATA_MAX;
        if ((opcode == 0LL) || (opcode == 4LL) || (opcode == 5LL))
        {
            // a run of `data` pixels: zeros, the value, or zeros ended by the value
            const long long x2 = x1 + data - 1LL;
            const long long i1 = (x1 > 1LL) ? x1 : 1LL;
            const long long i2 = (x2 < xe) ? x2 : xe;
            const long long np = i2 - i1 + 1LL;
            if (np > 0LL)
            {
                const long long top = op + np - 1LL;
                for (long long pixel = op; pixel <= top; pixel += 1LL)
                {
                    values[pixel - 1LL] = (opcode == 4LL) ? (int)pv : 0;
                }
                if ((opcode == 5LL) && (i2 == x2))
                {
                    values[top - 1LL] = (int)pv;
                }
                op = top + 1LL;
            }
            x1 = x2 + 1LL;
        }
        else if (opcode == 1LL)
        {
            long long high = 0LL;
            if (!plio_at(list, words, ip + 1LL, &high))
            {
                return 0;
            }
            pv = (high << 12u) + data;
            skip = 1u;
        }
        else if (opcode == 2LL)
        {
            pv += data;
        }
        else if (opcode == 3LL)
        {
            pv -= data;
        }
        else if ((opcode == 6LL) || (opcode == 7LL))
        {
            // a change of value and one pixel of it
            pv += (opcode == 6LL) ? data : -data;
            if ((x1 >= 1LL) && (x1 <= xe))
            {
                values[op - 1LL] = (int)pv;
                op += 1LL;
            }
            x1 += 1LL;
        }
        if (x1 > xe)
        {
            break;
        }
    }
    return 1;
}
