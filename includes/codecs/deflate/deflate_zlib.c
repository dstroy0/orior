// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// deflate_zlib.c: a zlib stream written as zlib 1.3.1 writes it, byte for byte
//
// A file's Deflate data comes back byte for byte only where the writer makes the same choices as the one that wrote
// it. RFC 1951 leaves those choices open. This writer therefore follows the algorithm of zlib 1.3.1 (deflate.c and
// trees.c, by Jean-loup Gailly and Mark Adler, zlib license) step for step. It keeps the hash chains, the lazy match,
// the window's slides, the block's symbol buffer and the trees' order of ties as zlib keeps them. Position 0 of the
// window also marks an empty chain, as in zlib, and so no match ever starts there.
//
// The input is whole at the call, as libtiff gives zlib one chunk at a time. The output of zlib then does not depend
// on how its caller fed it, and this writer gives the same bytes. A level of 0 writes stored blocks whose sizes depend
// on the caller's output buffer. That level thus has no recipe here
#include "../../platform/platform.h"
#include "../zip/zip.h"
#include "deflate.h"
#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"

// zlib's sizes, as unsigned int: zlib does its window and match arithmetic in 32 bits
#define DEFLATE_ZLIB_MIN_MATCH 3u
#define DEFLATE_ZLIB_MAX_MATCH 258u
#define DEFLATE_ZLIB_MIN_LOOKAHEAD (DEFLATE_ZLIB_MAX_MATCH + DEFLATE_ZLIB_MIN_MATCH + 1u)
#define DEFLATE_ZLIB_TOO_FAR 4096u
#define DEFLATE_ZLIB_LITERALS 256u
#define DEFLATE_ZLIB_LENGTH_CODES 29u
#define DEFLATE_ZLIB_L_CODES (DEFLATE_ZLIB_LITERALS + 1u + DEFLATE_ZLIB_LENGTH_CODES)
#define DEFLATE_ZLIB_D_CODES 30u
#define DEFLATE_ZLIB_BL_CODES 19u
#define DEFLATE_ZLIB_HEAP_SIZE (2u * DEFLATE_ZLIB_L_CODES + 1u)
#define DEFLATE_ZLIB_MAX_BITS 15u
#define DEFLATE_ZLIB_MAX_BL_BITS 7u
#define DEFLATE_ZLIB_END_BLOCK 256u
#define DEFLATE_ZLIB_REP_3_6 16u
#define DEFLATE_ZLIB_REPZ_3_10 17u
#define DEFLATE_ZLIB_REPZ_11_138 18u
#define DEFLATE_ZLIB_STORED 0u
#define DEFLATE_ZLIB_STATIC 1u
#define DEFLATE_ZLIB_DYNAMIC 2u
#define DEFLATE_ZLIB_WIN_INIT DEFLATE_ZLIB_MAX_MATCH

// A node of a Huffman tree. zlib lays the frequency over the code and the parent over the length. Each pair here is
// apart, and zlib's order of reads and writes makes the two the same
typedef struct
{
    unsigned short freq;
    unsigned short code;
    unsigned short dad;
    unsigned short len;
} DeflateZlibNode;

// zlib's static_tree_desc: the static tree, the extra bits of each code and the code they start at, the codes, and
// the most bits of one
typedef struct
{
    const DeflateZlibNode *static_tree;
    const unsigned char *extra_bits;
    unsigned int extra_base;
    unsigned int elems;
    unsigned int max_length;
} DeflateZlibShape;

typedef struct
{
    DeflateZlibNode *tree;
    int max_code;
    const DeflateZlibShape *shape;
} DeflateZlibTree;

// One row of zlib's configuration_table
typedef struct
{
    unsigned short good_length;
    unsigned short max_lazy;
    unsigned short nice_length;
    unsigned short max_chain;
} DeflateZlibConfig;

static const DeflateZlibConfig deflate_zlib_configs[10] = {
    {0u, 0u, 0u, 0u},         {4u, 4u, 8u, 4u},        {4u, 5u, 16u, 8u},     {4u, 6u, 32u, 32u},
    {4u, 4u, 16u, 16u},       {8u, 16u, 32u, 32u},     {8u, 16u, 128u, 128u}, {8u, 32u, 128u, 256u},
    {32u, 128u, 258u, 1024u}, {32u, 258u, 258u, 4096u}};

static const unsigned char deflate_zlib_extra_lbits[DEFLATE_ZLIB_LENGTH_CODES] = {
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 3u, 3u, 3u, 3u, 4u, 4u, 4u, 4u, 5u, 5u, 5u, 5u, 0u};

static const unsigned char deflate_zlib_extra_dbits[DEFLATE_ZLIB_D_CODES] = {
    0u, 0u, 0u, 0u, 1u, 1u, 2u, 2u,  3u,  3u,  4u,  4u,  5u,  5u,  6u,
    6u, 7u, 7u, 8u, 8u, 9u, 9u, 10u, 10u, 11u, 11u, 12u, 12u, 13u, 13u};

static const unsigned char deflate_zlib_extra_blbits[DEFLATE_ZLIB_BL_CODES] = {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
                                                                               0u, 0u, 0u, 0u, 0u, 0u, 2u, 3u, 7u};

static const unsigned char deflate_zlib_bl_order[DEFLATE_ZLIB_BL_CODES] = {16u, 17u, 18u, 0u, 8u,  7u, 9u,  6u, 10u, 5u,
                                                                           11u, 4u,  12u, 3u, 13u, 2u, 14u, 1u, 15u};

// The writer's state, zlib's deflate_state less what a whole input never uses
typedef struct
{
    // the input not yet in the window
    const unsigned char *in;
    unsigned long long in_left;
    // the output, the stream it must match, and the bits not yet in a byte
    unsigned char *out;
    unsigned long long out_capacity;
    const unsigned char *against;
    unsigned long long against_bytes;
    unsigned long long written;
    unsigned int differs;
    unsigned int overflow;
    unsigned long long bit_buffer;
    unsigned int bit_count;
    // the window and its hash chains
    unsigned char *window;
    unsigned short *prev;
    unsigned short *head;
    unsigned int w_bits;
    unsigned int w_size;
    unsigned int w_mask;
    unsigned long long window_size;
    unsigned long long high_water;
    unsigned int hash_size;
    unsigned int hash_mask;
    unsigned int hash_shift;
    unsigned int ins_h;
    long long block_start;
    unsigned int match_length;
    unsigned int prev_match;
    unsigned int match_available;
    unsigned int strstart;
    unsigned int match_start;
    unsigned int lookahead;
    unsigned int prev_length;
    unsigned int insert;
    unsigned int max_chain_length;
    unsigned int max_lazy_match;
    unsigned int good_match;
    unsigned int nice_match;
    unsigned int level;
    unsigned int strategy;
    // the block's symbols, 3 bytes each: the distance, least byte first, then the literal or the length less 3
    unsigned char *sym_buf;
    unsigned int sym_next;
    unsigned int sym_end;
    // the trees
    DeflateZlibNode dyn_ltree[DEFLATE_ZLIB_HEAP_SIZE];
    DeflateZlibNode dyn_dtree[2u * DEFLATE_ZLIB_D_CODES + 1u];
    DeflateZlibNode bl_tree[2u * DEFLATE_ZLIB_BL_CODES + 1u];
    DeflateZlibTree l_desc;
    DeflateZlibTree d_desc;
    DeflateZlibTree bl_desc;
    DeflateZlibShape l_shape;
    DeflateZlibShape d_shape;
    DeflateZlibShape bl_shape;
    unsigned short bl_count[DEFLATE_ZLIB_MAX_BITS + 1u];
    int heap[2u * DEFLATE_ZLIB_L_CODES + 1u];
    int heap_len;
    int heap_max;
    unsigned char depth[2u * DEFLATE_ZLIB_L_CODES + 1u];
    unsigned long long opt_len;
    unsigned long long static_len;
    // zlib's tables, which tr_static_init builds
    DeflateZlibNode static_ltree[DEFLATE_ZLIB_L_CODES + 2u];
    DeflateZlibNode static_dtree[DEFLATE_ZLIB_D_CODES];
    unsigned char dist_code[512u];
    unsigned char length_code[DEFLATE_ZLIB_MAX_MATCH - DEFLATE_ZLIB_MIN_MATCH + 1u];
    unsigned int base_length[DEFLATE_ZLIB_LENGTH_CODES];
    unsigned int base_dist[DEFLATE_ZLIB_D_CODES];
} DeflateZlibState;

// A byte of the stream: into the output where there is one, and checked against the stream it must match
static void deflate_zlib_byte(DeflateZlibState *s, unsigned int value)
{
    const unsigned char byte = (unsigned char)(value & 0xFFu);
    if ((s->against != EMBED_NULL) && ((s->written >= s->against_bytes) || (s->against[s->written] != byte)))
    {
        s->differs = 1u;
    }
    if (s->out != EMBED_NULL)
    {
        if (s->written >= s->out_capacity)
        {
            s->overflow = 1u;
        }
        else
        {
            s->out[s->written] = byte;
        }
    }
    s->written += 1ULL;
}

// zlib's send_bits, least bit first. zlib keeps 16 bits and this keeps up to 7, and the bytes come out the same
static void deflate_zlib_bits(DeflateZlibState *s, unsigned int value, unsigned int length)
{
    s->bit_buffer |= (unsigned long long)value << s->bit_count;
    s->bit_count += length;
    while (s->bit_count >= 8u)
    {
        deflate_zlib_byte(s, (unsigned int)(s->bit_buffer & 0xFFULL));
        s->bit_buffer >>= 8u;
        s->bit_count -= 8u;
    }
}

// zlib's bi_windup: the bits to a byte boundary, zero bits after them
static void deflate_zlib_windup(DeflateZlibState *s)
{
    if (s->bit_count > 0u)
    {
        deflate_zlib_byte(s, (unsigned int)(s->bit_buffer & 0xFFULL));
    }
    s->bit_buffer = 0ULL;
    s->bit_count = 0u;
}

static unsigned int deflate_zlib_reverse(unsigned int code, unsigned int len)
{
    unsigned int res = 0u;
    unsigned int left = len;
    do
    {
        res |= code & 1u;
        code >>= 1u;
        res <<= 1u;
        left -= 1u;
    } while (left > 0u);
    return res >> 1u;
}

// zlib's gen_codes: the canonical codes of a tree from its lengths, bit-reversed for the stream
static void deflate_zlib_codes(DeflateZlibNode *tree, int max_code, const unsigned short *bl_count)
{
    unsigned short next_code[DEFLATE_ZLIB_MAX_BITS + 1u];
    unsigned int code = 0u;
    next_code[0] = 0u;
    for (unsigned int bits = 1u; bits <= DEFLATE_ZLIB_MAX_BITS; bits += 1u)
    {
        code = (code + bl_count[bits - 1u]) << 1u;
        next_code[bits] = (unsigned short)code;
    }
    for (int n = 0; n <= max_code; n += 1)
    {
        const unsigned int len = tree[n].len;
        if (len == 0u)
        {
            continue;
        }
        tree[n].code = (unsigned short)deflate_zlib_reverse(next_code[len], len);
        next_code[len] = (unsigned short)(next_code[len] + 1u);
    }
}

// zlib's tr_static_init: the length and distance codes of each value, and the static trees
static void deflate_zlib_tables(DeflateZlibState *s)
{
    unsigned int length = 0u;
    unsigned int code = 0u;
    for (code = 0u; code < (DEFLATE_ZLIB_LENGTH_CODES - 1u); code += 1u)
    {
        s->base_length[code] = length;
        for (unsigned int n = 0u; n < (1u << deflate_zlib_extra_lbits[code]); n += 1u)
        {
            s->length_code[length] = (unsigned char)code;
            length += 1u;
        }
    }
    // a match of 258 takes code 285, not 284 with 31 extra
    s->length_code[length - 1u] = (unsigned char)code;
    unsigned int dist = 0u;
    for (code = 0u; code < 16u; code += 1u)
    {
        s->base_dist[code] = dist;
        for (unsigned int n = 0u; n < (1u << deflate_zlib_extra_dbits[code]); n += 1u)
        {
            s->dist_code[dist] = (unsigned char)code;
            dist += 1u;
        }
    }
    // the distances past 256 index the table by their bits above the lowest 7
    dist >>= 7u;
    for (; code < DEFLATE_ZLIB_D_CODES; code += 1u)
    {
        s->base_dist[code] = dist << 7u;
        for (unsigned int n = 0u; n < (1u << (deflate_zlib_extra_dbits[code] - 7u)); n += 1u)
        {
            s->dist_code[256u + dist] = (unsigned char)code;
            dist += 1u;
        }
    }
    unsigned short bl_count[DEFLATE_ZLIB_MAX_BITS + 1u];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = bl_count, .bytes = EMBED_SIZEOF(bl_count), .val = 0);
    for (unsigned int n = 0u; n < (DEFLATE_ZLIB_L_CODES + 2u); n += 1u)
    {
        const unsigned int len = (n <= 143u) ? 8u : ((n <= 255u) ? 9u : ((n <= 279u) ? 7u : 8u));
        s->static_ltree[n].len = (unsigned short)len;
        bl_count[len] = (unsigned short)(bl_count[len] + 1u);
    }
    // codes 286 and 287 do not exist, but the canonical tree needs them, as zlib builds it
    deflate_zlib_codes(s->static_ltree, (int)(DEFLATE_ZLIB_L_CODES + 1u), bl_count);
    for (unsigned int n = 0u; n < DEFLATE_ZLIB_D_CODES; n += 1u)
    {
        s->static_dtree[n].len = 5u;
        s->static_dtree[n].code = (unsigned short)deflate_zlib_reverse(n, 5u);
    }
    s->l_shape = (DeflateZlibShape){s->static_ltree, deflate_zlib_extra_lbits, DEFLATE_ZLIB_LITERALS + 1u,
                                    DEFLATE_ZLIB_L_CODES, DEFLATE_ZLIB_MAX_BITS};
    s->d_shape =
        (DeflateZlibShape){s->static_dtree, deflate_zlib_extra_dbits, 0u, DEFLATE_ZLIB_D_CODES, DEFLATE_ZLIB_MAX_BITS};
    s->bl_shape =
        (DeflateZlibShape){EMBED_NULL, deflate_zlib_extra_blbits, 0u, DEFLATE_ZLIB_BL_CODES, DEFLATE_ZLIB_MAX_BL_BITS};
    s->l_desc = (DeflateZlibTree){s->dyn_ltree, 0, &s->l_shape};
    s->d_desc = (DeflateZlibTree){s->dyn_dtree, 0, &s->d_shape};
    s->bl_desc = (DeflateZlibTree){s->bl_tree, 0, &s->bl_shape};
}

static unsigned int deflate_zlib_d_code(const DeflateZlibState *s, unsigned int dist)
{
    return (dist < 256u) ? s->dist_code[dist] : s->dist_code[256u + (dist >> 7u)];
}

// zlib's init_block
static void deflate_zlib_block_begun(DeflateZlibState *s)
{
    for (unsigned int n = 0u; n < DEFLATE_ZLIB_L_CODES; n += 1u)
    {
        s->dyn_ltree[n].freq = 0u;
    }
    for (unsigned int n = 0u; n < DEFLATE_ZLIB_D_CODES; n += 1u)
    {
        s->dyn_dtree[n].freq = 0u;
    }
    for (unsigned int n = 0u; n < DEFLATE_ZLIB_BL_CODES; n += 1u)
    {
        s->bl_tree[n].freq = 0u;
    }
    s->dyn_ltree[DEFLATE_ZLIB_END_BLOCK].freq = 1u;
    s->opt_len = 0ULL;
    s->static_len = 0ULL;
    s->sym_next = 0u;
}

// zlib's smaller: the tree depth breaks a tie of frequencies
static unsigned int deflate_zlib_smaller(const DeflateZlibState *s, const DeflateZlibNode *tree, int n, int m)
{
    return (tree[n].freq < tree[m].freq) || ((tree[n].freq == tree[m].freq) && (s->depth[n] <= s->depth[m]));
}

static void deflate_zlib_downheap(DeflateZlibState *s, const DeflateZlibNode *tree, int k)
{
    const int v = s->heap[k];
    int j = k << 1;
    while (j <= s->heap_len)
    {
        if ((j < s->heap_len) && deflate_zlib_smaller(s, tree, s->heap[j + 1], s->heap[j]))
        {
            j += 1;
        }
        if (deflate_zlib_smaller(s, tree, v, s->heap[j]))
        {
            break;
        }
        s->heap[k] = s->heap[j];
        k = j;
        j <<= 1;
    }
    s->heap[k] = v;
}

// zlib's gen_bitlen: the lengths from the tree, with zlib's repair where a length passes the most bits
static void deflate_zlib_bit_lengths(DeflateZlibState *s, const DeflateZlibTree *desc)
{
    DeflateZlibNode *const tree = desc->tree;
    const int max_code = desc->max_code;
    const DeflateZlibNode *const stree = desc->shape->static_tree;
    const unsigned char *const extra = desc->shape->extra_bits;
    const int base = (int)desc->shape->extra_base;
    const unsigned int max_length = desc->shape->max_length;
    int overflow = 0;
    for (unsigned int bits = 0u; bits <= DEFLATE_ZLIB_MAX_BITS; bits += 1u)
    {
        s->bl_count[bits] = 0u;
    }
    tree[s->heap[s->heap_max]].len = 0u;
    int h = s->heap_max + 1;
    for (; h < (int)DEFLATE_ZLIB_HEAP_SIZE; h += 1)
    {
        const int n = s->heap[h];
        unsigned int bits = (unsigned int)tree[tree[n].dad].len + 1u;
        if (bits > max_length)
        {
            bits = max_length;
            overflow += 1;
        }
        tree[n].len = (unsigned short)bits;
        if (n > max_code)
        {
            continue;
        }
        s->bl_count[bits] = (unsigned short)(s->bl_count[bits] + 1u);
        unsigned int xbits = 0u;
        if (n >= base)
        {
            xbits = extra[n - base];
        }
        const unsigned long long f = tree[n].freq;
        s->opt_len += f * (unsigned long long)(bits + xbits);
        if (stree != EMBED_NULL)
        {
            s->static_len += f * (unsigned long long)(stree[n].len + xbits);
        }
    }
    if (overflow == 0)
    {
        return;
    }
    do
    {
        unsigned int bits = max_length - 1u;
        while (s->bl_count[bits] == 0u)
        {
            bits -= 1u;
        }
        s->bl_count[bits] = (unsigned short)(s->bl_count[bits] - 1u);
        s->bl_count[bits + 1u] = (unsigned short)(s->bl_count[bits + 1u] + 2u);
        s->bl_count[max_length] = (unsigned short)(s->bl_count[max_length] - 1u);
        overflow -= 2;
    } while (overflow > 0);
    for (unsigned int bits = max_length; bits != 0u; bits -= 1u)
    {
        unsigned int n = s->bl_count[bits];
        while (n != 0u)
        {
            h -= 1;
            const int m = s->heap[h];
            if (m > max_code)
            {
                continue;
            }
            if ((unsigned int)tree[m].len != bits)
            {
                // zlib adds the difference in unsigned long, and a shorter length wraps it as zlib's does
                s->opt_len += ((unsigned long long)bits - (unsigned long long)tree[m].len) * tree[m].freq;
                tree[m].len = (unsigned short)bits;
            }
            n -= 1u;
        }
    }
}

// zlib's build_tree
static void deflate_zlib_tree_built(DeflateZlibState *s, DeflateZlibTree *desc)
{
    DeflateZlibNode *const tree = desc->tree;
    const DeflateZlibNode *const stree = desc->shape->static_tree;
    const int elems = (int)desc->shape->elems;
    int max_code = -1;
    s->heap_len = 0;
    s->heap_max = (int)DEFLATE_ZLIB_HEAP_SIZE;
    for (int n = 0; n < elems; n += 1)
    {
        if (tree[n].freq != 0u)
        {
            s->heap_len += 1;
            s->heap[s->heap_len] = n;
            max_code = n;
            s->depth[n] = 0u;
        }
        else
        {
            tree[n].len = 0u;
        }
    }
    // the format needs two codes at the least, as zlib forces them
    while (s->heap_len < 2)
    {
        int node = 0;
        if (max_code < 2)
        {
            max_code += 1;
            node = max_code;
        }
        s->heap_len += 1;
        s->heap[s->heap_len] = node;
        tree[node].freq = 1u;
        s->depth[node] = 0u;
        s->opt_len -= 1ULL;
        if (stree != EMBED_NULL)
        {
            s->static_len -= stree[node].len;
        }
    }
    desc->max_code = max_code;
    for (int n = s->heap_len / 2; n >= 1; n -= 1)
    {
        deflate_zlib_downheap(s, tree, n);
    }
    int node = elems;
    do
    {
        const int n = s->heap[1];
        s->heap[1] = s->heap[s->heap_len];
        s->heap_len -= 1;
        deflate_zlib_downheap(s, tree, 1);
        const int m = s->heap[1];
        s->heap_max -= 1;
        s->heap[s->heap_max] = n;
        s->heap_max -= 1;
        s->heap[s->heap_max] = m;
        tree[node].freq = (unsigned short)(tree[n].freq + tree[m].freq);
        s->depth[node] = (unsigned char)(((s->depth[n] >= s->depth[m]) ? s->depth[n] : s->depth[m]) + 1u);
        tree[n].dad = (unsigned short)node;
        tree[m].dad = (unsigned short)node;
        s->heap[1] = node;
        node += 1;
        deflate_zlib_downheap(s, tree, 1);
    } while (s->heap_len >= 2);
    s->heap_max -= 1;
    s->heap[s->heap_max] = s->heap[1];
    deflate_zlib_bit_lengths(s, desc);
    deflate_zlib_codes(tree, max_code, s->bl_count);
}

// The run state of zlib's scan_tree and send_tree, set again after each run
static void deflate_zlib_run_bounds(unsigned int curlen, unsigned int nextlen, unsigned int *max_count,
                                    unsigned int *min_count)
{
    if (nextlen == 0u)
    {
        *max_count = 138u;
        *min_count = 3u;
    }
    else if (curlen == nextlen)
    {
        *max_count = 6u;
        *min_count = 3u;
    }
    else
    {
        *max_count = 7u;
        *min_count = 4u;
    }
}

// zlib's scan_tree: the frequencies of the code length codes that send the tree
static void deflate_zlib_tree_scanned(DeflateZlibState *s, DeflateZlibNode *tree, int max_code)
{
    int prevlen = -1;
    unsigned int nextlen = tree[0].len;
    unsigned int count = 0u;
    unsigned int max_count = 7u;
    unsigned int min_count = 4u;
    if (nextlen == 0u)
    {
        max_count = 138u;
        min_count = 3u;
    }
    // the guard after the last code ends its run, as zlib's does
    tree[max_code + 1].len = 0xFFFFu;
    for (int n = 0; n <= max_code; n += 1)
    {
        const unsigned int curlen = nextlen;
        nextlen = tree[n + 1].len;
        count += 1u;
        if ((count < max_count) && (curlen == nextlen))
        {
            continue;
        }
        if (count < min_count)
        {
            s->bl_tree[curlen].freq = (unsigned short)(s->bl_tree[curlen].freq + count);
        }
        else if (curlen != 0u)
        {
            if ((int)curlen != prevlen)
            {
                s->bl_tree[curlen].freq = (unsigned short)(s->bl_tree[curlen].freq + 1u);
            }
            s->bl_tree[DEFLATE_ZLIB_REP_3_6].freq = (unsigned short)(s->bl_tree[DEFLATE_ZLIB_REP_3_6].freq + 1u);
        }
        else if (count <= 10u)
        {
            s->bl_tree[DEFLATE_ZLIB_REPZ_3_10].freq = (unsigned short)(s->bl_tree[DEFLATE_ZLIB_REPZ_3_10].freq + 1u);
        }
        else
        {
            s->bl_tree[DEFLATE_ZLIB_REPZ_11_138].freq =
                (unsigned short)(s->bl_tree[DEFLATE_ZLIB_REPZ_11_138].freq + 1u);
        }
        count = 0u;
        prevlen = (int)curlen;
        deflate_zlib_run_bounds(curlen, nextlen, &max_count, &min_count);
    }
}

static void deflate_zlib_code_sent(DeflateZlibState *s, unsigned int c, const DeflateZlibNode *tree)
{
    deflate_zlib_bits(s, tree[c].code, tree[c].len);
}

// zlib's send_tree
static void deflate_zlib_tree_sent(DeflateZlibState *s, const DeflateZlibNode *tree, int max_code)
{
    int prevlen = -1;
    unsigned int nextlen = tree[0].len;
    unsigned int count = 0u;
    unsigned int max_count = 7u;
    unsigned int min_count = 4u;
    if (nextlen == 0u)
    {
        max_count = 138u;
        min_count = 3u;
    }
    for (int n = 0; n <= max_code; n += 1)
    {
        const unsigned int curlen = nextlen;
        nextlen = tree[n + 1].len;
        count += 1u;
        if ((count < max_count) && (curlen == nextlen))
        {
            continue;
        }
        if (count < min_count)
        {
            do
            {
                deflate_zlib_code_sent(s, curlen, s->bl_tree);
                count -= 1u;
            } while (count != 0u);
        }
        else if (curlen != 0u)
        {
            if ((int)curlen != prevlen)
            {
                deflate_zlib_code_sent(s, curlen, s->bl_tree);
                count -= 1u;
            }
            deflate_zlib_code_sent(s, DEFLATE_ZLIB_REP_3_6, s->bl_tree);
            deflate_zlib_bits(s, count - 3u, 2u);
        }
        else if (count <= 10u)
        {
            deflate_zlib_code_sent(s, DEFLATE_ZLIB_REPZ_3_10, s->bl_tree);
            deflate_zlib_bits(s, count - 3u, 3u);
        }
        else
        {
            deflate_zlib_code_sent(s, DEFLATE_ZLIB_REPZ_11_138, s->bl_tree);
            deflate_zlib_bits(s, count - 11u, 7u);
        }
        count = 0u;
        prevlen = (int)curlen;
        deflate_zlib_run_bounds(curlen, nextlen, &max_count, &min_count);
    }
}

// zlib's build_bl_tree: the index in bl_order of the last code length code to send
static int deflate_zlib_bl_built(DeflateZlibState *s)
{
    deflate_zlib_tree_scanned(s, s->dyn_ltree, s->l_desc.max_code);
    deflate_zlib_tree_scanned(s, s->dyn_dtree, s->d_desc.max_code);
    deflate_zlib_tree_built(s, &s->bl_desc);
    int max_blindex = (int)DEFLATE_ZLIB_BL_CODES - 1;
    for (; max_blindex >= 3; max_blindex -= 1)
    {
        if (s->bl_tree[deflate_zlib_bl_order[max_blindex]].len != 0u)
        {
            break;
        }
    }
    s->opt_len += (3ULL * ((unsigned long long)max_blindex + 1ULL)) + 5ULL + 5ULL + 4ULL;
    return max_blindex;
}

static void deflate_zlib_trees_sent(DeflateZlibState *s, unsigned int lcodes, unsigned int dcodes, unsigned int blcodes)
{
    deflate_zlib_bits(s, lcodes - 257u, 5u);
    deflate_zlib_bits(s, dcodes - 1u, 5u);
    deflate_zlib_bits(s, blcodes - 4u, 4u);
    for (unsigned int rank = 0u; rank < blcodes; rank += 1u)
    {
        deflate_zlib_bits(s, s->bl_tree[deflate_zlib_bl_order[rank]].len, 3u);
    }
    deflate_zlib_tree_sent(s, s->dyn_ltree, (int)lcodes - 1);
    deflate_zlib_tree_sent(s, s->dyn_dtree, (int)dcodes - 1);
}

static void deflate_zlib_stored_block(DeflateZlibState *s, const unsigned char *buf, unsigned long long stored_len,
                                      unsigned int last)
{
    deflate_zlib_bits(s, (DEFLATE_ZLIB_STORED << 1u) + last, 3u);
    deflate_zlib_windup(s);
    deflate_zlib_byte(s, (unsigned int)(stored_len & 0xFFULL));
    deflate_zlib_byte(s, (unsigned int)((stored_len >> 8u) & 0xFFULL));
    deflate_zlib_byte(s, (unsigned int)(~stored_len & 0xFFULL));
    deflate_zlib_byte(s, (unsigned int)((~stored_len >> 8u) & 0xFFULL));
    for (unsigned long long at = 0ULL; at < stored_len; at += 1ULL)
    {
        deflate_zlib_byte(s, buf[at]);
    }
}

// zlib's compress_block
static void deflate_zlib_symbols_sent(DeflateZlibState *s, const DeflateZlibNode *ltree, const DeflateZlibNode *dtree)
{
    unsigned int sx = 0u;
    while (sx < s->sym_next)
    {
        unsigned int dist =
            (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = s->sym_buf + sx, .width = MMGR_ENDIAN_16);
        unsigned int lc = s->sym_buf[sx + 2u];
        sx += 3u;
        if (dist == 0u)
        {
            deflate_zlib_code_sent(s, lc, ltree);
            continue;
        }
        unsigned int code = s->length_code[lc];
        deflate_zlib_code_sent(s, code + DEFLATE_ZLIB_LITERALS + 1u, ltree);
        unsigned int extra = deflate_zlib_extra_lbits[code];
        if (extra != 0u)
        {
            lc -= s->base_length[code];
            deflate_zlib_bits(s, lc, extra);
        }
        dist -= 1u;
        code = deflate_zlib_d_code(s, dist);
        deflate_zlib_code_sent(s, code, dtree);
        extra = deflate_zlib_extra_dbits[code];
        if (extra != 0u)
        {
            dist -= s->base_dist[code];
            deflate_zlib_bits(s, dist, extra);
        }
    }
    deflate_zlib_code_sent(s, DEFLATE_ZLIB_END_BLOCK, ltree);
}

// zlib's _tr_flush_block: the block as stored, static or dynamic, whichever zlib finds shortest. `buf` is EMBED_NULL
// where the window no longer holds the block's bytes
static void deflate_zlib_block_flushed(DeflateZlibState *s, const unsigned char *buf, unsigned long long stored_len,
                                       unsigned int last)
{
    deflate_zlib_tree_built(s, &s->l_desc);
    deflate_zlib_tree_built(s, &s->d_desc);
    const int max_blindex = deflate_zlib_bl_built(s);
    unsigned long long opt_lenb = (s->opt_len + 3ULL + 7ULL) >> 3u;
    const unsigned long long static_lenb = (s->static_len + 3ULL + 7ULL) >> 3u;
    if ((static_lenb <= opt_lenb) || (s->strategy == DEFLATE_ZLIB_FIXED))
    {
        opt_lenb = static_lenb;
    }
    if (((stored_len + 4ULL) <= opt_lenb) && (buf != EMBED_NULL))
    {
        deflate_zlib_stored_block(s, buf, stored_len, last);
    }
    else if (static_lenb == opt_lenb)
    {
        deflate_zlib_bits(s, (DEFLATE_ZLIB_STATIC << 1u) + last, 3u);
        deflate_zlib_symbols_sent(s, s->static_ltree, s->static_dtree);
    }
    else
    {
        deflate_zlib_bits(s, (DEFLATE_ZLIB_DYNAMIC << 1u) + last, 3u);
        deflate_zlib_trees_sent(s, (unsigned int)s->l_desc.max_code + 1u, (unsigned int)s->d_desc.max_code + 1u,
                                (unsigned int)max_blindex + 1u);
        deflate_zlib_symbols_sent(s, s->dyn_ltree, s->dyn_dtree);
    }
    deflate_zlib_block_begun(s);
    if (last != 0u)
    {
        deflate_zlib_windup(s);
    }
}

// zlib's FLUSH_BLOCK_ONLY. 1 to go on, 0 where the stream already differs or passes its room
static unsigned int deflate_zlib_flushed(DeflateZlibState *s, unsigned int last)
{
    const unsigned char *const buf = (s->block_start >= 0LL) ? &s->window[(unsigned int)s->block_start] : EMBED_NULL;
    deflate_zlib_block_flushed(s, buf, (unsigned long long)((long long)s->strstart - s->block_start), last);
    s->block_start = (long long)s->strstart;
    return (s->differs == 0u) && (s->overflow == 0u);
}

static unsigned int deflate_zlib_literal(DeflateZlibState *s, unsigned int c)
{
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = s->sym_buf + s->sym_next, .val = 0u,
                     .width = MMGR_ENDIAN_16);
    s->sym_buf[s->sym_next + 2u] = (unsigned char)c;
    s->sym_next += 3u;
    s->dyn_ltree[c].freq = (unsigned short)(s->dyn_ltree[c].freq + 1u);
    return s->sym_next == s->sym_end;
}

static unsigned int deflate_zlib_match(DeflateZlibState *s, unsigned int distance, unsigned int length)
{
    const unsigned char len = (unsigned char)length;
    unsigned short dist = (unsigned short)distance;
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = s->sym_buf + s->sym_next, .val = dist,
                     .width = MMGR_ENDIAN_16);
    s->sym_buf[s->sym_next + 2u] = len;
    s->sym_next += 3u;
    dist = (unsigned short)(dist - 1u);
    const unsigned int lcode = s->length_code[len] + DEFLATE_ZLIB_LITERALS + 1u;
    s->dyn_ltree[lcode].freq = (unsigned short)(s->dyn_ltree[lcode].freq + 1u);
    const unsigned int dcode = deflate_zlib_d_code(s, dist);
    s->dyn_dtree[dcode].freq = (unsigned short)(s->dyn_dtree[dcode].freq + 1u);
    return s->sym_next == s->sym_end;
}

static void deflate_zlib_hash_update(DeflateZlibState *s, unsigned int c)
{
    s->ins_h = ((s->ins_h << s->hash_shift) ^ c) & s->hash_mask;
}

// zlib's INSERT_STRING: the string at `str` into its chain, and the chain's head before it
static unsigned int deflate_zlib_inserted(DeflateZlibState *s, unsigned int str)
{
    deflate_zlib_hash_update(s, s->window[str + (DEFLATE_ZLIB_MIN_MATCH - 1u)]);
    const unsigned int match_head = s->head[s->ins_h];
    s->prev[str & s->w_mask] = (unsigned short)match_head;
    s->head[s->ins_h] = (unsigned short)str;
    return match_head;
}

static void deflate_zlib_slid(DeflateZlibState *s)
{
    const unsigned int wsize = s->w_size;
    for (unsigned int n = 0u; n < s->hash_size; n += 1u)
    {
        const unsigned int m = s->head[n];
        s->head[n] = (unsigned short)((m >= wsize) ? (m - wsize) : 0u);
    }
    for (unsigned int n = 0u; n < wsize; n += 1u)
    {
        const unsigned int m = s->prev[n];
        s->prev[n] = (unsigned short)((m >= wsize) ? (m - wsize) : 0u);
    }
}

// zlib's fill_window
static void deflate_zlib_window_filled(DeflateZlibState *s)
{
    const unsigned int wsize = s->w_size;
    const unsigned int max_dist = wsize - DEFLATE_ZLIB_MIN_LOOKAHEAD;
    do
    {
        unsigned int more = (unsigned int)(s->window_size - (unsigned long long)s->lookahead - s->strstart);
        if (s->strstart >= (wsize + max_dist))
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s->window, .src = s->window + wsize, .bytes = wsize - more);
            s->match_start -= wsize;
            s->strstart -= wsize;
            s->block_start -= (long long)wsize;
            if (s->insert > s->strstart)
            {
                s->insert = s->strstart;
            }
            deflate_zlib_slid(s);
            more += wsize;
        }
        if (s->in_left == 0ULL)
        {
            break;
        }
        const unsigned int n = (s->in_left < more) ? (unsigned int)s->in_left : more;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s->window + s->strstart + s->lookahead, .src = s->in, .bytes = n);
        s->in += n;
        s->in_left -= n;
        s->lookahead += n;
        if ((s->lookahead + s->insert) >= DEFLATE_ZLIB_MIN_MATCH)
        {
            unsigned int str = s->strstart - s->insert;
            s->ins_h = s->window[str];
            deflate_zlib_hash_update(s, s->window[str + 1u]);
            while (s->insert != 0u)
            {
                deflate_zlib_hash_update(s, s->window[str + DEFLATE_ZLIB_MIN_MATCH - 1u]);
                s->prev[str & s->w_mask] = s->head[s->ins_h];
                s->head[s->ins_h] = (unsigned short)str;
                str += 1u;
                s->insert -= 1u;
                if ((s->lookahead + s->insert) < DEFLATE_ZLIB_MIN_MATCH)
                {
                    break;
                }
            }
        }
    } while ((s->lookahead < DEFLATE_ZLIB_MIN_LOOKAHEAD) && (s->in_left != 0ULL));
    // zlib zeroes the bytes past the data that a match may read, and keeps a mark of how far it has
    if (s->high_water < s->window_size)
    {
        const unsigned long long curr = (unsigned long long)s->strstart + s->lookahead;
        if (s->high_water < curr)
        {
            unsigned long long init = s->window_size - curr;
            init = (init > DEFLATE_ZLIB_WIN_INIT) ? DEFLATE_ZLIB_WIN_INIT : init;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = s->window + curr, .bytes = (embed_word)init, .val = 0);
            s->high_water = curr + init;
        }
        else if (s->high_water < (curr + DEFLATE_ZLIB_WIN_INIT))
        {
            unsigned long long init = curr + DEFLATE_ZLIB_WIN_INIT - s->high_water;
            init = (init > (s->window_size - s->high_water)) ? (s->window_size - s->high_water) : init;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = s->window + s->high_water, .bytes = (embed_word)init, .val = 0);
            s->high_water += init;
        }
    }
}

// zlib's longest_match, without UNALIGNED_OK
static unsigned int deflate_zlib_longest(DeflateZlibState *s, unsigned int cur_match)
{
    unsigned int chain_length = s->max_chain_length;
    const unsigned char *scan = s->window + s->strstart;
    int best_len = (int)s->prev_length;
    int nice_match = (int)s->nice_match;
    const unsigned int max_dist = s->w_size - DEFLATE_ZLIB_MIN_LOOKAHEAD;
    const unsigned int limit = (s->strstart > max_dist) ? (s->strstart - max_dist) : 0u;
    const unsigned char *const strend = s->window + s->strstart + DEFLATE_ZLIB_MAX_MATCH;
    unsigned char scan_end1 = scan[best_len - 1];
    unsigned char scan_end = scan[best_len];
    if (s->prev_length >= s->good_match)
    {
        chain_length >>= 2u;
    }
    if ((unsigned int)nice_match > s->lookahead)
    {
        nice_match = (int)s->lookahead;
    }
    do
    {
        const unsigned char *match = s->window + cur_match;
        if ((match[best_len] == scan_end) && (match[best_len - 1] == scan_end1) && (match[0] == scan[0]) &&
            (match[1] == scan[1]))
        {
            // zlib skips byte 2, which the hash makes equal, and walks from byte 3 on
            const unsigned char *walk = scan + 2;
            match += 2;
            do
            {
                walk += 1;
                match += 1;
            } while ((*walk == *match) && (walk < strend));
            // zlib compares 8 bytes a turn and checks the end once a turn. The walk then stops at most at strend
            const int len = (int)DEFLATE_ZLIB_MAX_MATCH - (int)(strend - ((walk > strend) ? strend : walk));
            if (len > best_len)
            {
                s->match_start = cur_match;
                best_len = len;
                if (len >= nice_match)
                {
                    break;
                }
                scan_end1 = scan[best_len - 1];
                scan_end = scan[best_len];
            }
        }
        // the next candidate on the chain, while it is near enough and the chain has turns left. As in zlib, a chain
        // length of 0 at the start wraps and does not stop the walk
        cur_match = s->prev[cur_match & s->w_mask];
        chain_length -= 1u;
    } while ((cur_match > limit) && (chain_length != 0u));
    return ((unsigned int)best_len <= s->lookahead) ? (unsigned int)best_len : s->lookahead;
}

// zlib's deflate_fast, for levels 1 to 3
static unsigned int deflate_zlib_fast(DeflateZlibState *s)
{
    const unsigned int max_dist = s->w_size - DEFLATE_ZLIB_MIN_LOOKAHEAD;
    for (;;)
    {
        if (s->lookahead < DEFLATE_ZLIB_MIN_LOOKAHEAD)
        {
            deflate_zlib_window_filled(s);
            if (s->lookahead == 0u)
            {
                break;
            }
        }
        unsigned int hash_head = 0u;
        if (s->lookahead >= DEFLATE_ZLIB_MIN_MATCH)
        {
            hash_head = deflate_zlib_inserted(s, s->strstart);
        }
        if ((hash_head != 0u) && ((s->strstart - hash_head) <= max_dist))
        {
            s->match_length = deflate_zlib_longest(s, hash_head);
        }
        unsigned int bflush = 0u;
        if (s->match_length >= DEFLATE_ZLIB_MIN_MATCH)
        {
            bflush = deflate_zlib_match(s, s->strstart - s->match_start, s->match_length - DEFLATE_ZLIB_MIN_MATCH);
            s->lookahead -= s->match_length;
            // levels 1 to 3 put a short match's strings in the chains and skip a long one's
            if ((s->match_length <= s->max_lazy_match) && (s->lookahead >= DEFLATE_ZLIB_MIN_MATCH))
            {
                s->match_length -= 1u;
                do
                {
                    s->strstart += 1u;
                    (void)deflate_zlib_inserted(s, s->strstart);
                    s->match_length -= 1u;
                } while (s->match_length != 0u);
                s->strstart += 1u;
            }
            else
            {
                s->strstart += s->match_length;
                s->match_length = 0u;
                s->ins_h = s->window[s->strstart];
                deflate_zlib_hash_update(s, s->window[s->strstart + 1u]);
            }
        }
        else
        {
            bflush = deflate_zlib_literal(s, s->window[s->strstart]);
            s->lookahead -= 1u;
            s->strstart += 1u;
        }
        if ((bflush != 0u) && !deflate_zlib_flushed(s, 0u))
        {
            return 0u;
        }
    }
    s->insert = (s->strstart < (DEFLATE_ZLIB_MIN_MATCH - 1u)) ? s->strstart : (DEFLATE_ZLIB_MIN_MATCH - 1u);
    return deflate_zlib_flushed(s, 1u);
}

// zlib's deflate_slow, for levels 4 to 9: it takes a match only where the next position has none longer
static unsigned int deflate_zlib_slow(DeflateZlibState *s)
{
    const unsigned int max_dist = s->w_size - DEFLATE_ZLIB_MIN_LOOKAHEAD;
    for (;;)
    {
        if (s->lookahead < DEFLATE_ZLIB_MIN_LOOKAHEAD)
        {
            deflate_zlib_window_filled(s);
            if (s->lookahead == 0u)
            {
                break;
            }
        }
        unsigned int hash_head = 0u;
        if (s->lookahead >= DEFLATE_ZLIB_MIN_MATCH)
        {
            hash_head = deflate_zlib_inserted(s, s->strstart);
        }
        s->prev_length = s->match_length;
        s->prev_match = s->match_start;
        s->match_length = DEFLATE_ZLIB_MIN_MATCH - 1u;
        if ((hash_head != 0u) && (s->prev_length < s->max_lazy_match) && ((s->strstart - hash_head) <= max_dist))
        {
            s->match_length = deflate_zlib_longest(s, hash_head);
            // a short match under FILTERED, and a match of 3 too far back, count as none
            if ((s->match_length <= 5u) &&
                ((s->strategy == DEFLATE_ZLIB_FILTERED) || ((s->match_length == DEFLATE_ZLIB_MIN_MATCH) &&
                                                            ((s->strstart - s->match_start) > DEFLATE_ZLIB_TOO_FAR))))
            {
                s->match_length = DEFLATE_ZLIB_MIN_MATCH - 1u;
            }
        }
        if ((s->prev_length >= DEFLATE_ZLIB_MIN_MATCH) && (s->match_length <= s->prev_length))
        {
            const unsigned int max_insert = s->strstart + s->lookahead - DEFLATE_ZLIB_MIN_MATCH;
            const unsigned int bflush =
                deflate_zlib_match(s, s->strstart - 1u - s->prev_match, s->prev_length - DEFLATE_ZLIB_MIN_MATCH);
            s->lookahead -= s->prev_length - 1u;
            s->prev_length -= 2u;
            do
            {
                s->strstart += 1u;
                if (s->strstart <= max_insert)
                {
                    (void)deflate_zlib_inserted(s, s->strstart);
                }
                s->prev_length -= 1u;
            } while (s->prev_length != 0u);
            s->match_available = 0u;
            s->match_length = DEFLATE_ZLIB_MIN_MATCH - 1u;
            s->strstart += 1u;
            if ((bflush != 0u) && !deflate_zlib_flushed(s, 0u))
            {
                return 0u;
            }
        }
        else if (s->match_available != 0u)
        {
            const unsigned int bflush = deflate_zlib_literal(s, s->window[s->strstart - 1u]);
            if ((bflush != 0u) && !deflate_zlib_flushed(s, 0u))
            {
                return 0u;
            }
            s->strstart += 1u;
            s->lookahead -= 1u;
        }
        else
        {
            s->match_available = 1u;
            s->strstart += 1u;
            s->lookahead -= 1u;
        }
    }
    if (s->match_available != 0u)
    {
        (void)deflate_zlib_literal(s, s->window[s->strstart - 1u]);
        s->match_available = 0u;
    }
    s->insert = (s->strstart < (DEFLATE_ZLIB_MIN_MATCH - 1u)) ? s->strstart : (DEFLATE_ZLIB_MIN_MATCH - 1u);
    return deflate_zlib_flushed(s, 1u);
}

// zlib's deflate_rle: runs of one byte as matches at distance 1
static unsigned int deflate_zlib_rle(DeflateZlibState *s)
{
    for (;;)
    {
        if (s->lookahead <= DEFLATE_ZLIB_MAX_MATCH)
        {
            deflate_zlib_window_filled(s);
            if (s->lookahead == 0u)
            {
                break;
            }
        }
        s->match_length = 0u;
        if ((s->lookahead >= DEFLATE_ZLIB_MIN_MATCH) && (s->strstart > 0u))
        {
            const unsigned char *scan = s->window + s->strstart - 1u;
            const unsigned int prev = *scan;
            if ((prev == scan[1]) && (prev == scan[2]) && (prev == scan[3]))
            {
                const unsigned char *const strend = s->window + s->strstart + DEFLATE_ZLIB_MAX_MATCH;
                scan += 3;
                do
                {
                    scan += 1;
                } while ((prev == *scan) && (scan < strend));
                // zlib checks the end once in 8 bytes, and so its walk stops at strend at the most
                const unsigned char *const stop = (scan > strend) ? strend : scan;
                s->match_length = DEFLATE_ZLIB_MAX_MATCH - (unsigned int)(strend - stop);
                if (s->match_length > s->lookahead)
                {
                    s->match_length = s->lookahead;
                }
            }
        }
        unsigned int bflush = 0u;
        if (s->match_length >= DEFLATE_ZLIB_MIN_MATCH)
        {
            bflush = deflate_zlib_match(s, 1u, s->match_length - DEFLATE_ZLIB_MIN_MATCH);
            s->lookahead -= s->match_length;
            s->strstart += s->match_length;
            s->match_length = 0u;
        }
        else
        {
            bflush = deflate_zlib_literal(s, s->window[s->strstart]);
            s->lookahead -= 1u;
            s->strstart += 1u;
        }
        if ((bflush != 0u) && !deflate_zlib_flushed(s, 0u))
        {
            return 0u;
        }
    }
    s->insert = 0u;
    return deflate_zlib_flushed(s, 1u);
}

// zlib's deflate_huff: literals alone
static unsigned int deflate_zlib_huff(DeflateZlibState *s)
{
    for (;;)
    {
        if (s->lookahead == 0u)
        {
            deflate_zlib_window_filled(s);
            if (s->lookahead == 0u)
            {
                break;
            }
        }
        s->match_length = 0u;
        const unsigned int bflush = deflate_zlib_literal(s, s->window[s->strstart]);
        s->lookahead -= 1u;
        s->strstart += 1u;
        if ((bflush != 0u) && !deflate_zlib_flushed(s, 0u))
        {
            return 0u;
        }
    }
    s->insert = 0u;
    return deflate_zlib_flushed(s, 1u);
}

static void deflate_zlib_released(DeflateZlibState *s)
{
    if (s == EMBED_NULL)
    {
        return;
    }
    platform_cell_released(s->window, platform_place_g_program_owner);
    platform_cell_released(s->prev, platform_place_g_program_owner);
    platform_cell_released(s->head, platform_place_g_program_owner);
    platform_cell_released(s->sym_buf, platform_place_g_program_owner);
    platform_cell_released(s, platform_place_g_program_owner);
}

// The state for `recipe`, as zlib's deflateInit2 and deflateReset set it, or EMBED_NULL
static DeflateZlibState *deflate_zlib_begun(const DeflateZlibRecipe *recipe)
{
    // the state and its tables end with the encode that begins them: cells of the temporary tier
    DeflateZlibState *const s = (DeflateZlibState *)platform_cell_cleared(
        1u, EMBED_SIZEOF(DeflateZlibState), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (s == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    // zlib writes a window of 8 bits as one of 9
    s->w_bits = (recipe->window_bits == 8u) ? 9u : recipe->window_bits;
    s->w_size = 1u << s->w_bits;
    s->w_mask = s->w_size - 1u;
    const unsigned int hash_bits = recipe->memory_level + 7u;
    s->hash_size = 1u << hash_bits;
    s->hash_mask = s->hash_size - 1u;
    s->hash_shift = (hash_bits + DEFLATE_ZLIB_MIN_MATCH - 1u) / DEFLATE_ZLIB_MIN_MATCH;
    s->window_size = 2ULL * s->w_size;
    const unsigned int lit_bufsize = 1u << (recipe->memory_level + 6u);
    s->sym_end = (lit_bufsize - 1u) * 3u;
    s->window = (unsigned char *)platform_cell_cleared((embed_word)s->window_size, 1u, platform_place_g_program_owner,
                                                       PLATFORM_TIER_TEMPORARY);
    s->prev = (unsigned short *)platform_cell_cleared(s->w_size, EMBED_SIZEOF(unsigned short),
                                                      platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    s->head = (unsigned short *)platform_cell_cleared(s->hash_size, EMBED_SIZEOF(unsigned short),
                                                      platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    s->sym_buf = (unsigned char *)platform_cell_taken((embed_word)lit_bufsize * 3u, platform_place_g_program_owner,
                                                      PLATFORM_TIER_TEMPORARY);
    if ((s->window == EMBED_NULL) || (s->prev == EMBED_NULL) || (s->head == EMBED_NULL) || (s->sym_buf == EMBED_NULL))
    {
        deflate_zlib_released(s);
        return EMBED_NULL;
    }
    s->level = recipe->level;
    s->strategy = recipe->strategy;
    const DeflateZlibConfig *const config = &deflate_zlib_configs[recipe->level];
    s->max_lazy_match = config->max_lazy;
    s->good_match = config->good_length;
    s->nice_match = config->nice_length;
    s->max_chain_length = config->max_chain;
    s->match_length = DEFLATE_ZLIB_MIN_MATCH - 1u;
    s->prev_length = DEFLATE_ZLIB_MIN_MATCH - 1u;
    deflate_zlib_tables(s);
    deflate_zlib_block_begun(s);
    return s;
}

long long deflate_zlib_encode(const DeflateZlibRequest *request)
{
    const DeflateZlibRecipe *const recipe = (request != EMBED_NULL) ? &request->recipe : EMBED_NULL;
    if ((recipe == EMBED_NULL) || ((request->in == EMBED_NULL) && (request->in_bytes != 0ULL)) ||
        ((request->out == EMBED_NULL) && (request->against == EMBED_NULL)) || (recipe->level < 1u) ||
        (recipe->level > 9u) || (recipe->memory_level < 1u) || (recipe->memory_level > 9u) ||
        (recipe->window_bits < 8u) || (recipe->window_bits > 15u) || (recipe->strategy > DEFLATE_ZLIB_FIXED))
    {
        return ENGINE_BYTES_ERROR;
    }
    DeflateZlibState *const s = deflate_zlib_begun(recipe);
    if (s == EMBED_NULL)
    {
        return ENGINE_BYTES_ERROR;
    }
    s->in = request->in;
    s->in_left = request->in_bytes;
    s->out = request->out;
    s->out_capacity = request->out_capacity;
    s->against = request->against;
    s->against_bytes = request->against_bytes;
    // the zlib header: the method and window, then the level's flags, with a check that makes it a multiple of 31
    unsigned int header = (8u + ((s->w_bits - 8u) << 4u)) << 8u;
    const unsigned int flags = ((s->strategy >= DEFLATE_ZLIB_HUFFMAN_ONLY) || (s->level < 2u))
                                   ? 0u
                                   : ((s->level < 6u) ? 1u : ((s->level == 6u) ? 2u : 3u));
    header |= flags << 6u;
    header += 31u - (header % 31u);
    deflate_zlib_byte(s, header >> 8u);
    deflate_zlib_byte(s, header & 0xFFu);
    unsigned int whole = 0u;
    if (s->strategy == DEFLATE_ZLIB_HUFFMAN_ONLY)
    {
        whole = deflate_zlib_huff(s);
    }
    else if (s->strategy == DEFLATE_ZLIB_RLE)
    {
        whole = deflate_zlib_rle(s);
    }
    else
    {
        whole = (s->level <= 3u) ? deflate_zlib_fast(s) : deflate_zlib_slow(s);
    }
    if (whole != 0u)
    {
        const unsigned long long adler = zip_adler32(request->in, request->in_bytes);
        for (unsigned int shift = 24u;; shift -= 8u)
        {
            deflate_zlib_byte(s, (unsigned int)((adler >> shift) & 0xFFULL));
            if (shift == 0u)
            {
                break;
            }
        }
    }
    const unsigned int differs = (s->differs != 0u) || ((s->against != EMBED_NULL) && (whole == 0u));
    const unsigned int overflow = s->overflow;
    const unsigned long long written = s->written;
    deflate_zlib_released(s);
    if (differs != 0u)
    {
        return DEFLATE_ZLIB_DIFFERS;
    }
    return (overflow != 0u) ? ENGINE_BYTES_ERROR : (long long)written;
}
