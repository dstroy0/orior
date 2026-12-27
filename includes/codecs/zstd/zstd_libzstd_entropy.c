// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// zstd_libzstd_entropy.c: the literals and the sequences of a block coded as libzstd 1.5.6 codes them, byte for byte
//
// RFC 8878 fixes how a decoder reads a Huffman table and a table of a code's states, and leaves the writer free to
// choose them. A block comes back byte for byte only where the writer makes the same choices as the one that wrote it.
// This file therefore follows libzstd 1.5.6 step for step: huf_compress.c, fse_compress.c, hist.c,
// zstd_compress_literals.c and zstd_compress_sequences.c (Meta Platforms, BSD license). It keeps the unstable quicksort
// of the Huffman nodes and the limit on the bits of a code. It also keeps the normalized counts and the choice of each
// table. The order of the bits within each stream is the order libzstd writes them in, and where libzstd flushes them
// changes no bit.
//
// libzstd checks the room left at each step. A writer whose room is ZSTD_compressBound of its input never runs short,
// and so the room changes none of its choices. This file writes as that writer does
#include "memoria_operor/memoria_operor.h"
#include "zstd_internal.h"

// The sizes of libzstd: the largest symbol of a literal, and the least and the default bits of a table of states. Then
// the most bits of the table of a code in the description of the Huffman weights, and the Huffman nodes with their
// first parent
#define ZSTD_LIBZSTD_SYMBOL_MAX 255u
#define ZSTD_LIBZSTD_FSE_LOG_MIN 5u
#define ZSTD_LIBZSTD_FSE_LOG_DEFAULT 11u
#define ZSTD_LIBZSTD_WEIGHTS_LOG 6u
#define ZSTD_LIBZSTD_HUFFMAN_LOG_MAX 12u
#define ZSTD_LIBZSTD_NODES 512u
#define ZSTD_LIBZSTD_START_NODE 256
// the buckets of HUF_sort: one for each count below the cutoff, then one for each power of 2 above it
#define ZSTD_LIBZSTD_RANKS 192u
#define ZSTD_LIBZSTD_LOG_BUCKETS 158u
// the bits of each table of the sequences, then the largest code of each, and the largest offset code the predefined
// distribution holds
#define ZSTD_LIBZSTD_LL_LOG 9u
#define ZSTD_LIBZSTD_OF_LOG 8u
#define ZSTD_LIBZSTD_ML_LOG 9u
#define ZSTD_LIBZSTD_LL_MAX 35u
#define ZSTD_LIBZSTD_OF_MAX 31u
#define ZSTD_LIBZSTD_ML_MAX 52u
#define ZSTD_LIBZSTD_OF_DEFAULT_MAX 28u
// the bits of the predefined distributions of the literal lengths, the match lengths and the offsets
#define ZSTD_LIBZSTD_LL_DEFAULT_LOG 6u
#define ZSTD_LIBZSTD_ML_DEFAULT_LOG 6u
#define ZSTD_LIBZSTD_OF_DEFAULT_LOG 5u
// the modes of a table in the header of the sequences
#define ZSTD_LIBZSTD_SET_BASIC 0u
#define ZSTD_LIBZSTD_SET_RLE 1u
#define ZSTD_LIBZSTD_SET_COMPRESSED 2u
#define ZSTD_LIBZSTD_SET_REPEAT 3u
// HUF_compress_internal's answer where it fails, which the caller reads as literals left raw
#define ZSTD_LIBZSTD_HUF_FAILED (~0ULL)

// a node of libzstd's Huffman tree (nodeElt)
typedef struct
{
    unsigned int count;
    unsigned short parent;
    unsigned char byte;
    unsigned char bits;
} ZstdLibzstdNode;

// a bucket of HUF_sort (rankPos)
typedef struct
{
    unsigned short base;
    unsigned short curr;
} ZstdLibzstdRank;

// the state of one code in a stream of states (FSE_CState_t)
typedef struct
{
    unsigned long long value;
    const ZstdLibzstdFse *table;
} ZstdLibzstdState;

static const unsigned int zstd_libzstd_rest_to_beat[8] = {0u,      473195u, 504333u, 520860u,
                                                          550000u, 700000u, 750000u, 830000u};

// ZSTD_highbit32: the place of the highest set bit
static unsigned int zstd_libzstd_high(unsigned int value)
{
    return zstd_high_bit((unsigned long long)value);
}

// HIST_count_simple: each byte's count, the largest byte that occurs into `max_symbol`, and the largest count
static unsigned int zstd_libzstd_histogram(unsigned int *count, unsigned int *max_symbol, const unsigned char *bytes,
                                           unsigned long long length)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = count, .bytes = (*max_symbol + 1u) * EMBED_SIZEOF(unsigned int), .val = 0);
    if (length == 0ULL)
    {
        *max_symbol = 0u;
        return 0u;
    }
    for (unsigned long long at = 0ULL; at < length; at += 1ULL)
    {
        count[bytes[at]] += 1u;
    }
    while (count[*max_symbol] == 0u)
    {
        *max_symbol -= 1u;
    }
    unsigned int largest = 0u;
    for (unsigned int symbol = 0u; symbol <= *max_symbol; symbol += 1u)
    {
        largest = (count[symbol] > largest) ? count[symbol] : largest;
    }
    return largest;
}

// FSE_minTableLog
static unsigned int zstd_libzstd_fse_log_min(unsigned long long total, unsigned int max_symbol)
{
    const unsigned int from_total = zstd_libzstd_high((unsigned int)total) + 1u;
    const unsigned int from_symbols = zstd_libzstd_high(max_symbol) + 2u;
    return (from_total < from_symbols) ? from_total : from_symbols;
}

// FSE_optimalTableLog_internal. The function of libzstd takes `minus` from the bits of the total in 32-bit arithmetic.
// A total of fewer bits than `minus` wraps to a large value that never lowers the answer
static unsigned int zstd_libzstd_fse_log(unsigned int log_max, unsigned long long total, unsigned int max_symbol,
                                         unsigned int minus)
{
    const unsigned int from_total = zstd_libzstd_high((unsigned int)(total - 1ULL)) - minus;
    unsigned int log = (log_max == 0u) ? ZSTD_LIBZSTD_FSE_LOG_DEFAULT : log_max;
    const unsigned int least = zstd_libzstd_fse_log_min(total, max_symbol);
    log = (from_total < log) ? from_total : log;
    log = (least > log) ? least : log;
    log = (log < ZSTD_LIBZSTD_FSE_LOG_MIN) ? ZSTD_LIBZSTD_FSE_LOG_MIN : log;
    return (log > ZSTD_LIBZSTD_FSE_LOG_MAX) ? ZSTD_LIBZSTD_FSE_LOG_MAX : log;
}

// FSE_normalizeM2, the second way to normalize where the first leaves too much to one symbol. 0, or -1 where a
// symbol's share rounds to nothing
static int zstd_libzstd_normalized_again(short *norm, unsigned int log, const unsigned int *count,
                                         unsigned long long total, unsigned int max_symbol, short low_count)
{
    const short unassigned = -2;
    unsigned int distributed = 0u;
    const unsigned int low_threshold = (unsigned int)(total >> log);
    unsigned int low_one = (unsigned int)((total * 3ULL) >> (log + 1u));
    for (unsigned int s = 0u; s <= max_symbol; s += 1u)
    {
        if (count[s] == 0u)
        {
            norm[s] = 0;
        }
        else if (count[s] <= low_threshold)
        {
            norm[s] = low_count;
            distributed += 1u;
            total -= count[s];
        }
        else if (count[s] <= low_one)
        {
            norm[s] = 1;
            distributed += 1u;
            total -= count[s];
        }
        else
        {
            norm[s] = unassigned;
        }
    }
    unsigned int to_distribute = (1u << log) - distributed;
    if (to_distribute == 0u)
    {
        return 0;
    }
    if ((total / to_distribute) > low_one)
    {
        low_one = (unsigned int)((total * 3ULL) / (to_distribute * 2ULL));
        for (unsigned int s = 0u; s <= max_symbol; s += 1u)
        {
            if ((norm[s] == unassigned) && (count[s] <= low_one))
            {
                norm[s] = 1;
                distributed += 1u;
                total -= count[s];
            }
        }
        to_distribute = (1u << log) - distributed;
    }
    if (distributed == (max_symbol + 1u))
    {
        // every symbol low: the rest goes to the first most frequent
        unsigned int max_value = 0u;
        unsigned int max_count = 0u;
        for (unsigned int s = 0u; s <= max_symbol; s += 1u)
        {
            if (count[s] > max_count)
            {
                max_value = s;
                max_count = count[s];
            }
        }
        norm[max_value] = (short)(norm[max_value] + (short)to_distribute);
        return 0;
    }
    if (total == 0ULL)
    {
        for (unsigned int s = 0u; to_distribute > 0u; s = (s + 1u) % (max_symbol + 1u))
        {
            if (norm[s] > 0)
            {
                to_distribute -= 1u;
                norm[s] = (short)(norm[s] + 1);
            }
        }
        return 0;
    }
    const unsigned long long step_log = 62ULL - log;
    const unsigned long long mid = (1ULL << (step_log - 1ULL)) - 1ULL;
    const unsigned long long r_step = (((1ULL << step_log) * to_distribute) + mid) / (unsigned int)total;
    unsigned long long running = mid;
    for (unsigned int s = 0u; s <= max_symbol; s += 1u)
    {
        if (norm[s] == unassigned)
        {
            const unsigned long long end = running + (count[s] * r_step);
            const unsigned int start_share = (unsigned int)(running >> step_log);
            const unsigned int end_share = (unsigned int)(end >> step_log);
            const unsigned int weight = end_share - start_share;
            if (weight < 1u)
            {
                return -1;
            }
            norm[s] = (short)weight;
            running = end;
        }
    }
    return 0;
}

// FSE_normalizeCount: the counts scaled to 2 to the power `log`. A total of 0 has no scale, and the call refuses it.
// 0, or -1 where libzstd gives an error
static int zstd_libzstd_normalized(short *norm, unsigned int log, const unsigned int *count, unsigned long long total,
                                   unsigned int max_symbol, unsigned int low_probability)
{
    if ((total == 0ULL) || (log < ZSTD_LIBZSTD_FSE_LOG_MIN) || (log > ZSTD_LIBZSTD_FSE_LOG_MAX) ||
        (log < zstd_libzstd_fse_log_min(total, max_symbol)))
    {
        return -1;
    }
    const short low_count = (low_probability != 0u) ? (short)-1 : (short)1;
    const unsigned long long scale = 62ULL - log;
    const unsigned long long step = (1ULL << 62u) / (unsigned int)total;
    const unsigned long long v_step = 1ULL << (scale - 20ULL);
    int still = 1 << log;
    unsigned int largest = 0u;
    short largest_share = 0;
    const unsigned int low_threshold = (unsigned int)(total >> log);
    for (unsigned int s = 0u; s <= max_symbol; s += 1u)
    {
        if (count[s] == total)
        {
            return 0;
        }
        if (count[s] == 0u)
        {
            norm[s] = 0;
            continue;
        }
        if (count[s] <= low_threshold)
        {
            norm[s] = low_count;
            still -= 1;
            continue;
        }
        short share = (short)((count[s] * step) >> scale);
        if (share < 8)
        {
            const unsigned long long rest = v_step * zstd_libzstd_rest_to_beat[share];
            share = (short)(share + ((((count[s] * step) - ((unsigned long long)share << scale)) > rest) ? 1 : 0));
        }
        if (share > largest_share)
        {
            largest_share = share;
            largest = s;
        }
        norm[s] = share;
        still -= share;
    }
    if (-still >= (norm[largest] >> 1))
    {
        return zstd_libzstd_normalized_again(norm, log, count, total, max_symbol, low_count);
    }
    norm[largest] = (short)(norm[largest] + still);
    return 0;
}

// FSE_writeNCount: the normalized counts as RFC 8878 describes them, into `out`. Its bytes, or 0 where the counts do
// not sum to the table
static unsigned long long zstd_libzstd_counts_written(unsigned char *out, const short *norm, unsigned int max_symbol,
                                                      unsigned int log)
{
    unsigned long long at = 0ULL;
    const int table_size = 1 << log;
    unsigned int stream = (log - ZSTD_LIBZSTD_FSE_LOG_MIN);
    int bit_count = 4;
    int remaining = table_size + 1;
    int threshold = table_size;
    int bits = (int)log + 1;
    unsigned int symbol = 0u;
    const unsigned int alphabet = max_symbol + 1u;
    int previous_zero = 0;
    while ((symbol < alphabet) && (remaining > 1))
    {
        if (previous_zero)
        {
            unsigned int start = symbol;
            while ((symbol < alphabet) && (norm[symbol] == 0))
            {
                symbol += 1u;
            }
            if (symbol == alphabet)
            {
                break;
            }
            while (symbol >= (start + 24u))
            {
                start += 24u;
                stream += 0xFFFFu << bit_count;
                out[at] = (unsigned char)stream;
                out[at + 1ULL] = (unsigned char)(stream >> 8u);
                at += 2ULL;
                stream >>= 16u;
            }
            while (symbol >= (start + 3u))
            {
                start += 3u;
                stream += 3u << bit_count;
                bit_count += 2;
            }
            stream += (symbol - start) << bit_count;
            bit_count += 2;
            if (bit_count > 16)
            {
                out[at] = (unsigned char)stream;
                out[at + 1ULL] = (unsigned char)(stream >> 8u);
                at += 2ULL;
                stream >>= 16u;
                bit_count -= 16;
            }
        }
        int count = norm[symbol];
        symbol += 1u;
        const int max = ((2 * threshold) - 1) - remaining;
        remaining -= (count < 0) ? -count : count;
        count += 1;
        if (count >= threshold)
        {
            count += max;
        }
        stream += (unsigned int)count << bit_count;
        bit_count += bits;
        bit_count -= (count < max) ? 1 : 0;
        previous_zero = (count == 1);
        if (remaining < 1)
        {
            return 0ULL;
        }
        while (remaining < threshold)
        {
            bits -= 1;
            threshold >>= 1;
        }
        if (bit_count > 16)
        {
            out[at] = (unsigned char)stream;
            out[at + 1ULL] = (unsigned char)(stream >> 8u);
            at += 2ULL;
            stream >>= 16u;
            bit_count -= 16;
        }
    }
    if (remaining != 1)
    {
        return 0ULL;
    }
    out[at] = (unsigned char)stream;
    out[at + 1ULL] = (unsigned char)(stream >> 8u);
    at += (unsigned long long)((bit_count + 7) / 8);
    return at;
}

// FSE_buildCTable_wksp. The symbols spread over the cells as RFC 8878 spreads them for the decoder
static void zstd_libzstd_fse_built(ZstdLibzstdFse *table, const short *norm, unsigned int max_symbol, unsigned int log)
{
    const unsigned int size = 1u << log;
    const unsigned int mask = size - 1u;
    const unsigned int step = (size >> 1u) + (size >> 3u) + 3u;
    unsigned short cumulative[ZSTD_LIBZSTD_FSE_SYMBOLS + 1u];
    unsigned char symbols[ZSTD_FSE_CELLS];
    unsigned int high = size - 1u;
    table->table_log = log;
    table->max_symbol = max_symbol;
    cumulative[0] = 0u;
    for (unsigned int u = 1u; u <= (max_symbol + 1u); u += 1u)
    {
        if (norm[u - 1u] == -1)
        {
            cumulative[u] = (unsigned short)(cumulative[u - 1u] + 1u);
            symbols[high] = (unsigned char)(u - 1u);
            high -= 1u;
        }
        else
        {
            cumulative[u] = (unsigned short)(cumulative[u - 1u] + (unsigned short)norm[u - 1u]);
        }
    }
    cumulative[max_symbol + 1u] = (unsigned short)(size + 1u);
    unsigned int position = 0u;
    for (unsigned int symbol = 0u; symbol <= max_symbol; symbol += 1u)
    {
        for (int seen = 0; seen < norm[symbol]; seen += 1)
        {
            symbols[position] = (unsigned char)symbol;
            position = (position + step) & mask;
            while (position > high)
            {
                position = (position + step) & mask;
            }
        }
    }
    for (unsigned int u = 0u; u < size; u += 1u)
    {
        const unsigned char symbol = symbols[u];
        table->states[cumulative[symbol]] = (unsigned short)(size + u);
        cumulative[symbol] = (unsigned short)(cumulative[symbol] + 1u);
    }
    unsigned int total = 0u;
    for (unsigned int s = 0u; s <= max_symbol; s += 1u)
    {
        if (norm[s] == 0)
        {
            table->delta_bits[s] = ((log + 1u) << 16u) - (1u << log);
            table->delta_state[s] = 0;
        }
        else if ((norm[s] == -1) || (norm[s] == 1))
        {
            table->delta_bits[s] = (log << 16u) - (1u << log);
            table->delta_state[s] = (int)total - 1;
            total += 1u;
        }
        else
        {
            const unsigned int bits_out = log - zstd_libzstd_high((unsigned int)norm[s] - 1u);
            const unsigned int least_state = (unsigned int)norm[s] << bits_out;
            table->delta_bits[s] = (bits_out << 16u) - least_state;
            table->delta_state[s] = (int)total - norm[s];
            total += (unsigned int)norm[s];
        }
    }
}

// FSE_buildCTable_rle: a table of one symbol, whose states take no bits
static void zstd_libzstd_fse_single(ZstdLibzstdFse *table, unsigned int symbol)
{
    table->table_log = 0u;
    table->max_symbol = symbol;
    table->states[0] = 0u;
    table->states[1] = 0u;
    table->delta_bits[symbol] = 0u;
    table->delta_state[symbol] = 0;
}

// FSE_initCState2: the state that the first symbol written, the last one read, starts from, the least of that symbol
static void zstd_libzstd_state_begun(ZstdLibzstdState *state, const ZstdLibzstdFse *table, unsigned int symbol)
{
    state->table = table;
    const unsigned int bits_out = (table->delta_bits[symbol] + (1u << 15u)) >> 16u;
    const unsigned int value = (bits_out << 16u) - table->delta_bits[symbol];
    state->value = table->states[(int)(value >> bits_out) + table->delta_state[symbol]];
}

// FSE_encodeSymbol: the low bits of the state, then the state of `symbol`
static void zstd_libzstd_state_put(ZstdWriter *writer, ZstdLibzstdState *state, unsigned int symbol)
{
    const ZstdLibzstdFse *const table = state->table;
    const unsigned int bits_out = (unsigned int)((state->value + table->delta_bits[symbol]) >> 16u);
    zstd_bits_put(writer, state->value, bits_out);
    state->value = table->states[(long long)(state->value >> bits_out) + table->delta_state[symbol]];
}

// FSE_flushCState: the last state, in the table's bits
static void zstd_libzstd_state_ended(ZstdWriter *writer, const ZstdLibzstdState *state)
{
    zstd_bits_put(writer, state->value, state->table->table_log);
}

// BIT_closeCStream: the mark of the stream's end, then zero bits to the end of the byte
static void zstd_libzstd_stream_closed(ZstdWriter *writer)
{
    zstd_bits_put(writer, 1ULL, 1u);
    if (writer->count > 0u)
    {
        zstd_bits_put(writer, 0ULL, 8u - writer->count);
    }
}

// HUF_getIndex: the bucket of a count
static unsigned int zstd_libzstd_rank(unsigned int count)
{
    const unsigned int cutoff = ZSTD_LIBZSTD_LOG_BUCKETS + zstd_libzstd_high(ZSTD_LIBZSTD_LOG_BUCKETS);
    return (count < cutoff) ? count : (zstd_libzstd_high(count) + ZSTD_LIBZSTD_LOG_BUCKETS);
}

static void zstd_libzstd_nodes_swapped(ZstdLibzstdNode *a, ZstdLibzstdNode *b)
{
    const ZstdLibzstdNode held = *a;
    *a = *b;
    *b = held;
}

// HUF_insertionSort: by count, the greatest first, and stable
static void zstd_libzstd_inserted(ZstdLibzstdNode *nodes, int low, int high)
{
    ZstdLibzstdNode *const run = nodes + low;
    const int size = (high - low) + 1;
    for (int i = 1; i < size; i += 1)
    {
        const ZstdLibzstdNode key = run[i];
        int j = i - 1;
        while ((j >= 0) && (run[j].count < key.count))
        {
            run[j + 1] = run[j];
            j -= 1;
        }
        run[j + 1] = key;
    }
}

// HUF_quickSortPartition: the last node is the pivot. Equal counts change places here, and libzstd's tables follow
// that order
static int zstd_libzstd_partitioned(ZstdLibzstdNode *nodes, int low, int high)
{
    const unsigned int pivot = nodes[high].count;
    int i = low - 1;
    for (int j = low; j < high; j += 1)
    {
        if (nodes[j].count > pivot)
        {
            i += 1;
            zstd_libzstd_nodes_swapped(&nodes[i], &nodes[j]);
        }
    }
    zstd_libzstd_nodes_swapped(&nodes[i + 1], &nodes[high]);
    return i + 1;
}

// HUF_simpleQuickSort. It sorts the shorter side by a call and loops on the longer. A run of fewer than 9 nodes on
// entry goes to the insertion sort
static void zstd_libzstd_quick_sorted(ZstdLibzstdNode *nodes, int low, int high)
{
    if ((high - low) < 8)
    {
        zstd_libzstd_inserted(nodes, low, high);
        return;
    }
    while (low < high)
    {
        const int pivot = zstd_libzstd_partitioned(nodes, low, high);
        if ((pivot - low) < (high - pivot))
        {
            zstd_libzstd_quick_sorted(nodes, low, pivot - 1);
            low = pivot + 1;
        }
        else
        {
            zstd_libzstd_quick_sorted(nodes, pivot + 1, high);
            high = pivot - 1;
        }
    }
}

// HUF_sort: the symbols into buckets by count, the greatest first. Each bucket of one count keeps the symbols' order,
// and each bucket of a power of 2 goes through the quicksort
static void zstd_libzstd_sorted(ZstdLibzstdNode *nodes, const unsigned int *count, unsigned int max_symbol)
{
    ZstdLibzstdRank ranks[ZSTD_LIBZSTD_RANKS];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = ranks, .bytes = EMBED_SIZEOF(ranks), .val = 0);
    for (unsigned int n = 0u; n <= max_symbol; n += 1u)
    {
        ranks[zstd_libzstd_rank(count[n])].base += 1u;
    }
    for (unsigned int n = ZSTD_LIBZSTD_RANKS - 1u; n > 0u; n -= 1u)
    {
        ranks[n - 1u].base = (unsigned short)(ranks[n - 1u].base + ranks[n].base);
        ranks[n - 1u].curr = ranks[n - 1u].base;
    }
    for (unsigned int n = 0u; n <= max_symbol; n += 1u)
    {
        const unsigned int rank = zstd_libzstd_rank(count[n]) + 1u;
        const unsigned int place = ranks[rank].curr;
        ranks[rank].curr = (unsigned short)(ranks[rank].curr + 1u);
        nodes[place].count = count[n];
        nodes[place].byte = (unsigned char)n;
    }
    const unsigned int cutoff = ZSTD_LIBZSTD_LOG_BUCKETS + zstd_libzstd_high(ZSTD_LIBZSTD_LOG_BUCKETS);
    for (unsigned int n = cutoff; n < (ZSTD_LIBZSTD_RANKS - 1u); n += 1u)
    {
        const int size = (int)ranks[n].curr - (int)ranks[n].base;
        if (size > 1)
        {
            zstd_libzstd_quick_sorted(nodes + ranks[n].base, 0, size - 1);
        }
    }
}

// HUF_buildTree: the parents of the sorted nodes, and each node's bits from the root. `nodes` starts one place into
// its cell, where libzstd puts a node of the largest count as a barrier. The answer is the last symbol that occurs
static int zstd_libzstd_tree_built(ZstdLibzstdNode *nodes, unsigned int max_symbol)
{
    int non_null = (int)max_symbol;
    while (nodes[non_null].count == 0u)
    {
        non_null -= 1;
    }
    int low_s = non_null;
    int node = ZSTD_LIBZSTD_START_NODE;
    const int root = node + low_s - 1;
    int low_n = node;
    nodes[node].count = nodes[low_s].count + nodes[low_s - 1].count;
    nodes[low_s].parent = (unsigned short)node;
    nodes[low_s - 1].parent = (unsigned short)node;
    node += 1;
    low_s -= 2;
    for (int n = node; n <= root; n += 1)
    {
        nodes[n].count = 1u << 30u;
    }
    nodes[-1].count = 1u << 31u;
    while (node <= root)
    {
        int first = 0;
        if (nodes[low_s].count < nodes[low_n].count)
        {
            first = low_s;
            low_s -= 1;
        }
        else
        {
            first = low_n;
            low_n += 1;
        }
        int second = 0;
        if (nodes[low_s].count < nodes[low_n].count) // NOSONAR
        {
            second = low_s;
            low_s -= 1;
        }
        else
        {
            second = low_n;
            low_n += 1;
        }
        nodes[node].count = nodes[first].count + nodes[second].count;
        nodes[first].parent = (unsigned short)node;
        nodes[second].parent = (unsigned short)node;
        node += 1;
    }
    nodes[root].bits = 0u;
    for (int n = root - 1; n >= ZSTD_LIBZSTD_START_NODE; n -= 1)
    {
        nodes[n].bits = (unsigned char)(nodes[nodes[n].parent].bits + 1u);
    }
    for (int n = 0; n <= non_null; n += 1)
    {
        nodes[n].bits = (unsigned char)(nodes[nodes[n].parent].bits + 1u);
    }
    return non_null;
}

// HUF_setMaxHeight: every code of more than `target` bits drops to `target`. The rarest symbols of fewer bits then
// pay back the cost to the tree, in the order of libzstd
static unsigned int zstd_libzstd_height_set(ZstdLibzstdNode *nodes, unsigned int last_non_null, unsigned int target)
{
    const unsigned int largest = nodes[last_non_null].bits;
    if (largest <= target)
    {
        return largest;
    }
    int total_cost = 0;
    const unsigned int base_cost = 1u << (largest - target);
    int n = (int)last_non_null;
    while (nodes[n].bits > target)
    {
        total_cost += (int)(base_cost - (1u << (largest - nodes[n].bits)));
        nodes[n].bits = (unsigned char)target;
        n -= 1;
    }
    while (nodes[n].bits == target) // NOSONAR
    {
        n -= 1;
    }
    total_cost >>= (largest - target);
    const unsigned int no_symbol = 0xF0F0F0F0u;
    unsigned int rank_last[ZSTD_LIBZSTD_HUFFMAN_LOG_MAX + 2u];
    for (unsigned int at = 0u; at < (ZSTD_LIBZSTD_HUFFMAN_LOG_MAX + 2u); at += 1u)
    {
        rank_last[at] = no_symbol;
    }
    unsigned int current = target;
    for (int place = n; place >= 0; place -= 1)
    {
        if (nodes[place].bits >= current)
        {
            continue;
        }
        current = nodes[place].bits;
        rank_last[target - current] = (unsigned int)place;
    }
    while (total_cost > 0)
    {
        unsigned int decrease = zstd_libzstd_high((unsigned int)total_cost) + 1u;
        for (; decrease > 1u; decrease -= 1u)
        {
            const unsigned int high_place = rank_last[decrease];
            const unsigned int low_place = rank_last[decrease - 1u];
            if (high_place == no_symbol)
            {
                continue;
            }
            if ((low_place == no_symbol) || (nodes[high_place].count <= (2u * nodes[low_place].count)))
            {
                break;
            }
        }
        while ((decrease <= ZSTD_LIBZSTD_HUFFMAN_LOG_MAX) && (rank_last[decrease] == no_symbol))
        {
            decrease += 1u;
        }
        total_cost -= 1 << (decrease - 1u);
        nodes[rank_last[decrease]].bits = (unsigned char)(nodes[rank_last[decrease]].bits + 1u);
        if (rank_last[decrease - 1u] == no_symbol)
        {
            rank_last[decrease - 1u] = rank_last[decrease];
        }
        if (rank_last[decrease] == 0u)
        {
            rank_last[decrease] = no_symbol;
        }
        else
        {
            rank_last[decrease] -= 1u;
            if (nodes[rank_last[decrease]].bits != (target - decrease))
            {
                rank_last[decrease] = no_symbol;
            }
        }
    }
    while (total_cost < 0)
    {
        if (rank_last[1] == no_symbol)
        {
            while (nodes[n].bits == target)
            {
                n -= 1;
            }
            nodes[n + 1].bits = (unsigned char)(nodes[n + 1].bits - 1u);
            rank_last[1] = (unsigned int)(n + 1);
            total_cost += 1;
            continue;
        }
        nodes[rank_last[1] + 1u].bits = (unsigned char)(nodes[rank_last[1] + 1u].bits - 1u);
        rank_last[1] += 1u;
        total_cost += 1;
    }
    return target;
}

// HUF_buildCTable_wksp: the Huffman table of `count`, its codes in symbol order within each length. The answer is
// its most bits, or 0 where libzstd gives an error
static unsigned int zstd_libzstd_huffman_built(ZstdLibzstdHuffman *table, const unsigned int *count,
                                               unsigned int max_symbol, unsigned int bits_max)
{
    ZstdLibzstdNode cells[ZSTD_LIBZSTD_NODES];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = cells, .bytes = EMBED_SIZEOF(cells), .val = 0);
    ZstdLibzstdNode *const nodes = cells + 1;
    zstd_libzstd_sorted(nodes, count, max_symbol);
    const int non_null = zstd_libzstd_tree_built(nodes, max_symbol);
    const unsigned int most = zstd_libzstd_height_set(nodes, (unsigned int)non_null, bits_max);
    if (most > ZSTD_LIBZSTD_HUFFMAN_LOG_MAX)
    {
        return 0u;
    }
    unsigned short per_rank[ZSTD_LIBZSTD_HUFFMAN_LOG_MAX + 1u];
    unsigned short value_of_rank[ZSTD_LIBZSTD_HUFFMAN_LOG_MAX + 1u];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = per_rank, .bytes = EMBED_SIZEOF(per_rank), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = value_of_rank, .bytes = EMBED_SIZEOF(value_of_rank), .val = 0);
    for (int n = 0; n <= non_null; n += 1)
    {
        per_rank[nodes[n].bits] = (unsigned short)(per_rank[nodes[n].bits] + 1u);
    }
    unsigned short least = 0u;
    for (unsigned int n = most; n > 0u; n -= 1u)
    {
        value_of_rank[n] = least;
        least = (unsigned short)((least + per_rank[n]) >> 1u);
    }
    for (unsigned int n = 0u; n <= max_symbol; n += 1u)
    {
        table->bits[nodes[n].byte] = nodes[n].bits;
    }
    for (unsigned int n = 0u; n <= max_symbol; n += 1u)
    {
        table->value[n] = (table->bits[n] != 0u) ? value_of_rank[table->bits[n]] : 0u;
        value_of_rank[table->bits[n]] = (unsigned short)(value_of_rank[table->bits[n]] + 1u);
    }
    table->table_log = most;
    table->max_symbol = max_symbol;
    return most;
}

// HUF_estimateCompressedSize
static unsigned long long zstd_libzstd_huffman_cost(const ZstdLibzstdHuffman *table, const unsigned int *count,
                                                    unsigned int max_symbol)
{
    unsigned long long bits = 0ULL;
    for (unsigned int s = 0u; s <= max_symbol; s += 1u)
    {
        bits += (unsigned long long)table->bits[s] * count[s];
    }
    return bits >> 3u;
}

// HUF_validateCTable: the table holds a code for every symbol that occurs
static int zstd_libzstd_huffman_valid(const ZstdLibzstdHuffman *table, const unsigned int *count,
                                      unsigned int max_symbol)
{
    if (table->max_symbol < max_symbol)
    {
        return 0;
    }
    for (unsigned int s = 0u; s <= max_symbol; s += 1u)
    {
        if ((count[s] != 0u) && (table->bits[s] == 0u))
        {
            return 0;
        }
    }
    return 1;
}

// FSE_compress_usingCTable: `bytes` coded by two states that take turns, from the last byte back, into `out`. Its
// bytes, or 0 where libzstd writes none
static unsigned long long zstd_libzstd_fse_coded(unsigned char *out, unsigned long long room,
                                                 const unsigned char *bytes, unsigned long long length,
                                                 const ZstdLibzstdFse *table)
{
    if (length <= 2ULL)
    {
        return 0ULL;
    }
    ZstdWriter writer = {out, room, 0ULL, 0ULL, 0u, 0};
    ZstdLibzstdState first;
    ZstdLibzstdState second;
    unsigned long long at = length;
    if ((length & 1ULL) != 0ULL)
    {
        zstd_libzstd_state_begun(&first, table, bytes[at - 1ULL]);
        zstd_libzstd_state_begun(&second, table, bytes[at - 2ULL]);
        zstd_libzstd_state_put(&writer, &first, bytes[at - 3ULL]);
        at -= 3ULL;
    }
    else
    {
        zstd_libzstd_state_begun(&second, table, bytes[at - 1ULL]);
        zstd_libzstd_state_begun(&first, table, bytes[at - 2ULL]);
        at -= 2ULL;
    }
    // libzstd counts the length less 2 from here, and an odd length has its third symbol out already
    if (((length - 2ULL) & 2ULL) != 0ULL)
    {
        zstd_libzstd_state_put(&writer, &second, bytes[at - 1ULL]);
        zstd_libzstd_state_put(&writer, &first, bytes[at - 2ULL]);
        at -= 2ULL;
    }
    while (at > 0ULL)
    {
        zstd_libzstd_state_put(&writer, &second, bytes[at - 1ULL]);
        zstd_libzstd_state_put(&writer, &first, bytes[at - 2ULL]);
        zstd_libzstd_state_put(&writer, &second, bytes[at - 3ULL]);
        zstd_libzstd_state_put(&writer, &first, bytes[at - 4ULL]);
        at -= 4ULL;
    }
    zstd_libzstd_state_ended(&writer, &second);
    zstd_libzstd_state_ended(&writer, &first);
    zstd_libzstd_stream_closed(&writer);
    return (writer.overflow != 0) ? 0ULL : writer.written;
}

// HUF_compressWeights: the weights coded by a table of states into `out`. Its bytes, 1 where one weight fills them,
// 0 where coding saves nothing, or ZSTD_LIBZSTD_HUF_FAILED
static unsigned long long zstd_libzstd_weights_coded(unsigned char *out, unsigned long long room,
                                                     const unsigned char *weights, unsigned long long length)
{
    if (length <= 1ULL)
    {
        return 0ULL;
    }
    unsigned int count[ZSTD_LIBZSTD_HUFFMAN_LOG_MAX + 1u];
    unsigned int max_symbol = ZSTD_LIBZSTD_HUFFMAN_LOG_MAX;
    const unsigned int most = zstd_libzstd_histogram(count, &max_symbol, weights, length);
    if (most == length)
    {
        return 1ULL;
    }
    if (most == 1u)
    {
        return 0ULL;
    }
    const unsigned int log = zstd_libzstd_fse_log(ZSTD_LIBZSTD_WEIGHTS_LOG, length, max_symbol, 2u);
    short norm[ZSTD_LIBZSTD_HUFFMAN_LOG_MAX + 1u] = {0};
    if (zstd_libzstd_normalized(norm, log, count, length, max_symbol, 0u) != 0)
    {
        return ZSTD_LIBZSTD_HUF_FAILED;
    }
    const unsigned long long head = zstd_libzstd_counts_written(out, norm, max_symbol, log);
    if (head == 0ULL)
    {
        return ZSTD_LIBZSTD_HUF_FAILED;
    }
    ZstdLibzstdFse table;
    zstd_libzstd_fse_built(&table, norm, max_symbol, log);
    const unsigned long long body = zstd_libzstd_fse_coded(out + head, room - head, weights, length, &table);
    return (body == 0ULL) ? 0ULL : (head + body);
}

// HUF_writeCTable_wksp: the description of `table` into `out`, its weights coded by a table of states where that is
// short enough, and 4 bits each where it is not. Its bytes, or ZSTD_LIBZSTD_HUF_FAILED
static unsigned long long zstd_libzstd_huffman_written(unsigned char *out, const ZstdLibzstdHuffman *table)
{
    unsigned char weight_of[ZSTD_LIBZSTD_HUFFMAN_LOG_MAX + 1u];
    unsigned char weights[ZSTD_HUFFMAN_WEIGHTS];
    const unsigned int max_symbol = table->max_symbol;
    weight_of[0] = 0u;
    for (unsigned int n = 1u; n < (table->table_log + 1u); n += 1u)
    {
        weight_of[n] = (unsigned char)(table->table_log + 1u - n);
    }
    for (unsigned int n = 0u; n < max_symbol; n += 1u)
    {
        weights[n] = weight_of[table->bits[n]];
    }
    // libzstd keeps coded weights only below 128 bytes. A room of 128 therefore changes no choice of libzstd
    const unsigned long long coded = zstd_libzstd_weights_coded(out + 1, 128ULL, weights, max_symbol);
    if (coded == ZSTD_LIBZSTD_HUF_FAILED)
    {
        return ZSTD_LIBZSTD_HUF_FAILED;
    }
    if ((coded > 1ULL) && (coded < (max_symbol / 2u)))
    {
        out[0] = (unsigned char)coded;
        return coded + 1ULL;
    }
    if (max_symbol > 128u)
    {
        return ZSTD_LIBZSTD_HUF_FAILED;
    }
    out[0] = (unsigned char)(128u + (max_symbol - 1u));
    weights[max_symbol] = 0u;
    for (unsigned int n = 0u; n < max_symbol; n += 2u)
    {
        out[(n / 2u) + 1u] = (unsigned char)((weights[n] << 4u) + weights[n + 1u]);
    }
    return ((max_symbol + 1u) / 2u) + 1ULL;
}

// one Huffman stream: the codes from the last byte back to the first, then the end mark. Its bytes, or 0 where it
// does not fit
static unsigned long long zstd_libzstd_huffman_stream(ZstdWriter *writer, const unsigned char *bytes,
                                                      unsigned long long length, const ZstdLibzstdHuffman *table)
{
    const unsigned long long start = writer->written;
    for (unsigned long long at = length; at > 0ULL; at -= 1ULL)
    {
        const unsigned char symbol = bytes[at - 1ULL];
        zstd_bits_put(writer, table->value[symbol], table->bits[symbol]);
    }
    zstd_libzstd_stream_closed(writer);
    return (writer->overflow != 0) ? 0ULL : (writer->written - start);
}

// HUF_compressCTable_internal: the bytes in one stream or in four behind a table of jumps, after a description of
// `described` bytes before them. Its bytes with the description, or 0 where that saves nothing
static unsigned long long zstd_libzstd_huffman_streams(ZstdWriter *writer, unsigned long long described,
                                                       const unsigned char *bytes, unsigned long long length,
                                                       unsigned int four, const ZstdLibzstdHuffman *table)
{
    const unsigned long long start = writer->written;
    unsigned long long size = 0ULL;
    if (four == 0u)
    {
        size = zstd_libzstd_huffman_stream(writer, bytes, length, table);
    }
    else if (length >= 12ULL)
    {
        const unsigned long long segment = (length + 3ULL) / 4ULL;
        writer->written += 6ULL;
        size = 6ULL;
        for (unsigned int stream = 0u; stream < 4u; stream += 1u)
        {
            const unsigned long long first = segment * stream;
            const unsigned long long count = (stream < 3u) ? segment : (length - first);
            const unsigned long long one = zstd_libzstd_huffman_stream(writer, bytes + first, count, table);
            if ((one == 0ULL) || (one > 65535ULL))
            {
                size = 0ULL;
                break;
            }
            if (stream < 3u)
            {
                writer->out[start + (2ULL * stream)] = (unsigned char)(one & 0xFFULL);
                writer->out[start + (2ULL * stream) + 1ULL] = (unsigned char)(one >> 8u);
            }
            size += one;
        }
    }
    writer->written = start + size;
    if ((size == 0ULL) || ((described + size) >= (length - 1ULL)))
    {
        return 0ULL;
    }
    return described + size;
}

// HUF_compress_internal: the literals coded behind a new table, or behind the one before where that is no longer. The
// writer stands past the literals' header. The answer is the bytes written, 1 where one byte fills the literals, 0
// where coding saves too little, or ZSTD_LIBZSTD_HUF_FAILED
static unsigned long long zstd_libzstd_huffman_coded(ZstdWriter *writer, const unsigned char *bytes,
                                                     unsigned long long length, unsigned int four,
                                                     ZstdLibzstdHuffman *table, unsigned int *repeat,
                                                     unsigned int prefer_repeat, unsigned int suspect)
{
    if ((prefer_repeat != 0u) && (*repeat == ZSTD_LIBZSTD_REPEAT_VALID))
    {
        return zstd_libzstd_huffman_streams(writer, 0ULL, bytes, length, four, table);
    }
    unsigned int count[ZSTD_HUFFMAN_WEIGHTS];
    const unsigned long long sample = 4096ULL;
    if ((suspect != 0u) && (length >= (sample * 10ULL)))
    {
        unsigned int max_begin = ZSTD_LIBZSTD_SYMBOL_MAX;
        unsigned int max_end = ZSTD_LIBZSTD_SYMBOL_MAX;
        const unsigned long long largest =
            zstd_libzstd_histogram(count, &max_begin, bytes, sample) +
            (unsigned long long)zstd_libzstd_histogram(count, &max_end, bytes + length - sample, sample);
        if (largest <= (((2ULL * sample) >> 7u) + 4ULL))
        {
            return 0ULL;
        }
    }
    unsigned int max_symbol = ZSTD_LIBZSTD_SYMBOL_MAX;
    const unsigned int largest = zstd_libzstd_histogram(count, &max_symbol, bytes, length);
    if (largest == length)
    {
        writer->out[writer->written] = bytes[0];
        return 1ULL;
    }
    if (largest <= ((length >> 7u) + 4ULL))
    {
        return 0ULL;
    }
    if ((*repeat == ZSTD_LIBZSTD_REPEAT_CHECK) && !zstd_libzstd_huffman_valid(table, count, max_symbol))
    {
        *repeat = ZSTD_LIBZSTD_REPEAT_NONE;
    }
    if ((prefer_repeat != 0u) && (*repeat != ZSTD_LIBZSTD_REPEAT_NONE))
    {
        return zstd_libzstd_huffman_streams(writer, 0ULL, bytes, length, four, table);
    }
    const unsigned int log = zstd_libzstd_fse_log(ZSTD_LIBZSTD_HUFFMAN_LOG, length, max_symbol, 1u);
    // the new table's codes past its largest symbol stay 0, which libzstd's leaves as they fell
    ZstdLibzstdHuffman fresh;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &fresh, .bytes = EMBED_SIZEOF(fresh), .val = 0);
    const unsigned int most = zstd_libzstd_huffman_built(&fresh, count, max_symbol, log);
    if (most == 0u)
    {
        return ZSTD_LIBZSTD_HUF_FAILED;
    }
    unsigned char description[ZSTD_HUFFMAN_WEIGHTS];
    const unsigned long long described = zstd_libzstd_huffman_written(description, &fresh);
    if (described == ZSTD_LIBZSTD_HUF_FAILED)
    {
        return ZSTD_LIBZSTD_HUF_FAILED;
    }
    if (*repeat != ZSTD_LIBZSTD_REPEAT_NONE)
    {
        const unsigned long long old_cost = zstd_libzstd_huffman_cost(table, count, max_symbol);
        const unsigned long long new_cost = zstd_libzstd_huffman_cost(&fresh, count, max_symbol);
        if ((old_cost <= (described + new_cost)) || ((described + 12ULL) >= length))
        {
            return zstd_libzstd_huffman_streams(writer, 0ULL, bytes, length, four, table);
        }
    }
    if ((described + 12ULL) >= length)
    {
        return 0ULL;
    }
    if ((writer->written + described) > writer->capacity)
    {
        writer->overflow = 1;
        return 0ULL;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &writer->out[writer->written], .src = description, .bytes = described);
    writer->written += described;
    *repeat = ZSTD_LIBZSTD_REPEAT_NONE;
    *table = fresh;
    const unsigned long long size = zstd_libzstd_huffman_streams(writer, described, bytes, length, four, table);
    if (size == 0ULL)
    {
        writer->written -= described;
    }
    return size;
}

// ZSTD_noCompressLiterals and ZSTD_compressRleLiteralsBlock: the literals' header of 1 to 3 bytes for `count`
// literals of type `type`
static void zstd_libzstd_plain_head(ZstdWriter *writer, unsigned int type, unsigned long long count)
{
    const unsigned int head = 1u + ((count > 31ULL) ? 1u : 0u) + ((count > 4095ULL) ? 1u : 0u);
    if (head == 1u)
    {
        zstd_bytes_put(writer, type + (count << 3u), 1u);
    }
    else if (head == 2u)
    {
        zstd_bytes_put(writer, type + (1u << 2u) + (count << 4u), 2u);
    }
    else
    {
        zstd_bytes_put(writer, type + (3u << 2u) + (count << 4u), 3u);
    }
}

// the literals raw behind their header
static void zstd_libzstd_literals_raw(ZstdWriter *writer, const unsigned char *literals, unsigned long long count)
{
    zstd_libzstd_plain_head(writer, ZSTD_LIBZSTD_SET_BASIC, count);
    if ((writer->written + count) > writer->capacity)
    {
        writer->overflow = 1;
        return;
    }
    if (count != 0ULL)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &writer->out[writer->written], .src = literals, .bytes = count);
    }
    writer->written += count;
}

static int zstd_libzstd_all_same(const unsigned char *bytes, unsigned long long length)
{
    for (unsigned long long at = 1ULL; at < length; at += 1ULL)
    {
        if (bytes[at] != bytes[0])
        {
            return 0;
        }
    }
    return 1;
}

// ZSTD_minGain: the bytes a section or a block must save to go compressed
static unsigned long long zstd_libzstd_gain(unsigned long long size)
{
    return (size >> 6u) + 2ULL;
}

// ZSTD_compressLiterals: the literals' section, raw, one repeated byte, or coded by Huffman. `next` takes the table
// the section leaves
int zstd_libzstd_literals_put(ZstdWriter *writer, const unsigned char *literals, unsigned long long count,
                              const ZstdLibzstdEntropy *previous, ZstdLibzstdEntropy *next, unsigned int strategy,
                              unsigned int suspect)
{
    const unsigned long long head = 3ULL + ((count >= 1024ULL) ? 1ULL : 0ULL) + ((count >= 16384ULL) ? 1ULL : 0ULL);
    unsigned int single = (count < 256ULL) ? 1u : 0u;
    next->huffman = previous->huffman;
    next->huffman_repeat = previous->huffman_repeat;
    // ZSTD_minLiteralsToCompress: fewer literals than this are not worth a table
    const unsigned int shift = ((9u - strategy) < 3u) ? (9u - strategy) : 3u;
    const unsigned long long least = (previous->huffman_repeat == ZSTD_LIBZSTD_REPEAT_VALID) ? 6ULL : (8ULL << shift);
    if (count < least)
    {
        zstd_libzstd_literals_raw(writer, literals, count);
        return writer->overflow == 0;
    }
    unsigned int repeat = previous->huffman_repeat;
    const unsigned int prefer_repeat = ((strategy < ZSTD_LIBZSTD_LAZY) && (count <= 1024ULL)) ? 1u : 0u;
    if ((repeat == ZSTD_LIBZSTD_REPEAT_VALID) && (head == 3ULL))
    {
        single = 1u;
    }
    const unsigned long long start = writer->written;
    writer->written += head;
    if (writer->written > writer->capacity)
    {
        writer->overflow = 1;
        return 0;
    }
    const unsigned long long coded = zstd_libzstd_huffman_coded(writer, literals, count, (single != 0u) ? 0u : 1u,
                                                                &next->huffman, &repeat, prefer_repeat, suspect);
    const unsigned int type =
        (repeat != ZSTD_LIBZSTD_REPEAT_NONE) ? ZSTD_LIBZSTD_SET_REPEAT : ZSTD_LIBZSTD_SET_COMPRESSED;
    writer->written = start;
    if ((coded == 0ULL) || (coded == ZSTD_LIBZSTD_HUF_FAILED) || (coded >= (count - zstd_libzstd_gain(count))))
    {
        next->huffman = previous->huffman;
        zstd_libzstd_literals_raw(writer, literals, count);
        return writer->overflow == 0;
    }
    if ((coded == 1ULL) && ((count >= 8ULL) || zstd_libzstd_all_same(literals, count)))
    {
        next->huffman = previous->huffman;
        zstd_libzstd_plain_head(writer, ZSTD_LIBZSTD_SET_RLE, count);
        zstd_bytes_put(writer, literals[0], 1u);
        return writer->overflow == 0;
    }
    if (type == ZSTD_LIBZSTD_SET_COMPRESSED)
    {
        next->huffman_repeat = ZSTD_LIBZSTD_REPEAT_CHECK;
    }
    // the header: the type, the streams, then the counts of the literals and of their coded bytes
    if (head == 3ULL)
    {
        zstd_bytes_put(writer, type + ((single != 0u) ? 0ULL : (1ULL << 2u)) + (count << 4u) + (coded << 14u), 3u);
    }
    else if (head == 4ULL)
    {
        zstd_bytes_put(writer, type + (2ULL << 2u) + (count << 4u) + (coded << 18u), 4u);
    }
    else
    {
        zstd_bytes_put(writer, type + (3ULL << 2u) + (count << 4u) + (coded << 22u), 5u);
    }
    writer->written += coded;
    return writer->overflow == 0;
}

// ZSTD_LLcode
static unsigned int zstd_libzstd_literal_code(unsigned int length)
{
    static const unsigned char codes[64] = {
        0u,  1u,  2u,  3u,  4u,  5u,  6u,  7u,  8u,  9u,  10u, 11u, 12u, 13u, 14u, 15u, 16u, 16u, 17u, 17u, 18u, 18u,
        19u, 19u, 20u, 20u, 20u, 20u, 21u, 21u, 21u, 21u, 22u, 22u, 22u, 22u, 22u, 22u, 22u, 22u, 23u, 23u, 23u, 23u,
        23u, 23u, 23u, 23u, 24u, 24u, 24u, 24u, 24u, 24u, 24u, 24u, 24u, 24u, 24u, 24u, 24u, 24u, 24u, 24u};
    return (length > 63u) ? (zstd_libzstd_high(length) + 19u) : codes[length];
}

// ZSTD_MLcode
static unsigned int zstd_libzstd_match_code(unsigned int base)
{
    if (base > 127u)
    {
        return zstd_libzstd_high(base) + 36u;
    }
    if (base < 32u)
    {
        return base;
    }
    // codes 32 and up each take a range that doubles every two codes, from 32 to 127
    static const unsigned char codes[96] = {
        32u, 32u, 33u, 33u, 34u, 34u, 35u, 35u, 36u, 36u, 36u, 36u, 37u, 37u, 37u, 37u, 38u, 38u, 38u, 38u,
        38u, 38u, 38u, 38u, 39u, 39u, 39u, 39u, 39u, 39u, 39u, 39u, 40u, 40u, 40u, 40u, 40u, 40u, 40u, 40u,
        40u, 40u, 40u, 40u, 40u, 40u, 40u, 40u, 41u, 41u, 41u, 41u, 41u, 41u, 41u, 41u, 41u, 41u, 41u, 41u,
        41u, 41u, 41u, 41u, 42u, 42u, 42u, 42u, 42u, 42u, 42u, 42u, 42u, 42u, 42u, 42u, 42u, 42u, 42u, 42u,
        42u, 42u, 42u, 42u, 42u, 42u, 42u, 42u, 42u, 42u, 42u, 42u, 42u, 42u, 42u, 42u};
    return codes[base - 32u];
}

// HIST_countFast_wksp over a block's codes
static unsigned int zstd_libzstd_codes_counted(unsigned int *count, unsigned int *max_symbol,
                                               const unsigned char *codes, unsigned long long length)
{
    return zstd_libzstd_histogram(count, max_symbol, codes, length);
}

// ZSTD_selectEncodingType for the strategies below lazy, which choose by counts alone and never weigh costs
static unsigned int zstd_libzstd_table_chosen(unsigned int *repeat, unsigned long long most,
                                              unsigned long long sequences, unsigned int default_log,
                                              unsigned int default_allowed, unsigned int strategy)
{
    if (most == sequences)
    {
        *repeat = ZSTD_LIBZSTD_REPEAT_NONE;
        return ((default_allowed != 0u) && (sequences <= 2ULL)) ? ZSTD_LIBZSTD_SET_BASIC : ZSTD_LIBZSTD_SET_RLE;
    }
    if (default_allowed != 0u)
    {
        const unsigned long long dynamic_least = ((1ULL << default_log) * (10ULL - strategy)) >> 3u;
        if ((*repeat == ZSTD_LIBZSTD_REPEAT_VALID) && (sequences < 1000ULL))
        {
            return ZSTD_LIBZSTD_SET_REPEAT;
        }
        if ((sequences < dynamic_least) || (most < (sequences >> (default_log - 1u))))
        {
            *repeat = ZSTD_LIBZSTD_REPEAT_NONE;
            return ZSTD_LIBZSTD_SET_BASIC;
        }
    }
    *repeat = ZSTD_LIBZSTD_REPEAT_CHECK;
    return ZSTD_LIBZSTD_SET_COMPRESSED;
}

// The shape of one of the three tables of the sequences: its bits, its largest code, and its predefined distribution
typedef struct
{
    unsigned int log;
    unsigned int max;
    const long *default_norm;
    unsigned int default_log;
    unsigned int default_max;
} ZstdLibzstdCode;

// ZSTD_buildCTable: the table of one code built and its description written. The answer is the description's bytes,
// or -1 where libzstd gives an error
static long long zstd_libzstd_code_table(ZstdWriter *writer, ZstdLibzstdFse *table, unsigned int type,
                                         unsigned int *count, unsigned int max, const unsigned char *codes,
                                         unsigned long long sequences, const ZstdLibzstdCode *code,
                                         const ZstdLibzstdFse *previous)
{
    short norm[ZSTD_LIBZSTD_FSE_SYMBOLS] = {0};
    if (type == ZSTD_LIBZSTD_SET_RLE)
    {
        zstd_libzstd_fse_single(table, max);
        zstd_bytes_put(writer, codes[0], 1u);
        return 1LL;
    }
    if (type == ZSTD_LIBZSTD_SET_REPEAT)
    {
        *table = *previous;
        return 0LL;
    }
    if (type == ZSTD_LIBZSTD_SET_BASIC)
    {
        for (unsigned int s = 0u; s <= code->default_max; s += 1u)
        {
            norm[s] = (short)code->default_norm[s];
        }
        zstd_libzstd_fse_built(table, norm, code->default_max, code->default_log);
        return 0LL;
    }
    unsigned long long total = sequences;
    const unsigned int log = zstd_libzstd_fse_log(code->log, sequences, max, 2u);
    // libzstd counts the last code once less: the decoder takes its state from the stream's start
    if (count[codes[sequences - 1ULL]] > 1u)
    {
        count[codes[sequences - 1ULL]] -= 1u;
        total -= 1ULL;
    }
    if (zstd_libzstd_normalized(norm, log, count, total, max, (total >= 2048ULL) ? 1u : 0u) != 0)
    {
        return -1LL;
    }
    // a description of 53 codes at 10 bits each, and its flush
    unsigned char described[80];
    const unsigned long long size = zstd_libzstd_counts_written(described, norm, max, log);
    if (size == 0ULL)
    {
        return -1LL;
    }
    for (unsigned long long at = 0ULL; at < size; at += 1ULL)
    {
        zstd_bytes_put(writer, described[at], 1u);
    }
    zstd_libzstd_fse_built(table, norm, max, log);
    return (long long)size;
}

// ZSTD_encodeSequences: the stream of the sequences, from the last back to the first. The answer is its bytes
static unsigned long long zstd_libzstd_sequences_coded(ZstdWriter *writer, const ZstdLibzstdSequences *block,
                                                       const ZstdLibzstdEntropy *next)
{
    const unsigned long long start = writer->written;
    const unsigned long long last = block->count - 1ULL;
    ZstdLibzstdState match_state;
    ZstdLibzstdState offset_state;
    ZstdLibzstdState literal_state;
    zstd_libzstd_state_begun(&match_state, &next->match_lengths, block->match_codes[last]);
    zstd_libzstd_state_begun(&offset_state, &next->offsets, block->offset_codes[last]);
    zstd_libzstd_state_begun(&literal_state, &next->literal_lengths, block->literal_codes[last]);
    zstd_bits_put(writer, block->sequences[last].literal_length, zstd_literal_length_extra[block->literal_codes[last]]);
    zstd_bits_put(writer, block->sequences[last].match_base, zstd_match_length_extra[block->match_codes[last]]);
    zstd_bits_put(writer, block->sequences[last].off_base, block->offset_codes[last]);
    for (unsigned long long n = last; n > 0ULL; n -= 1ULL)
    {
        const ZstdLibzstdSequence *const one = &block->sequences[n - 1ULL];
        const unsigned int literal_code = block->literal_codes[n - 1ULL];
        const unsigned int offset_code = block->offset_codes[n - 1ULL];
        const unsigned int match_code = block->match_codes[n - 1ULL];
        zstd_libzstd_state_put(writer, &offset_state, offset_code);
        zstd_libzstd_state_put(writer, &match_state, match_code);
        zstd_libzstd_state_put(writer, &literal_state, literal_code);
        zstd_bits_put(writer, one->literal_length, zstd_literal_length_extra[literal_code]);
        zstd_bits_put(writer, one->match_base, zstd_match_length_extra[match_code]);
        zstd_bits_put(writer, one->off_base, offset_code);
    }
    zstd_libzstd_state_ended(writer, &match_state);
    zstd_libzstd_state_ended(writer, &offset_state);
    zstd_libzstd_state_ended(writer, &literal_state);
    zstd_libzstd_stream_closed(writer);
    return writer->written - start;
}

// One table of the sequences chosen, built and described, as ZSTD_buildSequencesStatistics takes each in turn. The
// answer is its mode, and `last_count` takes the description's bytes where it is one
static int zstd_libzstd_code_put(ZstdWriter *writer, const unsigned char *codes, unsigned long long sequences,
                                 const ZstdLibzstdCode *code, const ZstdLibzstdFse *previous,
                                 unsigned int previous_repeat, ZstdLibzstdFse *table, unsigned int *repeat,
                                 unsigned int strategy, unsigned int *mode, unsigned long long *last_count)
{
    unsigned int count[ZSTD_LIBZSTD_FSE_SYMBOLS];
    unsigned int max = code->max;
    const unsigned int most = zstd_libzstd_codes_counted(count, &max, codes, sequences);
    const unsigned int default_allowed = (max <= code->default_max) ? 1u : 0u;
    *repeat = previous_repeat;
    *mode = zstd_libzstd_table_chosen(repeat, most, sequences, code->default_log, default_allowed, strategy);
    const long long size = zstd_libzstd_code_table(writer, table, *mode, count, max, codes, sequences, code, previous);
    if (size < 0LL)
    {
        return 0;
    }
    if (*mode == ZSTD_LIBZSTD_SET_COMPRESSED)
    {
        *last_count = (unsigned long long)size;
    }
    return 1;
}

// ZSTD_entropyCompressSeqStore_internal past the literals: the count of the sequences, their tables and their stream.
// The answer is 1, 0 where the block must go raw instead, or -1 where libzstd gives an error
int zstd_libzstd_sequences_put(ZstdWriter *writer, const ZstdLibzstdSequences *block,
                               const ZstdLibzstdEntropy *previous, ZstdLibzstdEntropy *next, unsigned int strategy)
{
    const unsigned long long count = block->count;
    if (count < 128ULL)
    {
        zstd_bytes_put(writer, count, 1u);
    }
    else if (count < 0x7F00ULL)
    {
        zstd_bytes_put(writer, (count >> 8u) + 0x80ULL, 1u);
        zstd_bytes_put(writer, count & 0xFFULL, 1u);
    }
    else
    {
        zstd_bytes_put(writer, 0xFFULL, 1u);
        zstd_bytes_put(writer, count - 0x7F00ULL, 2u);
    }
    if (count == 0ULL)
    {
        next->literal_lengths = previous->literal_lengths;
        next->offsets = previous->offsets;
        next->match_lengths = previous->match_lengths;
        next->literal_lengths_repeat = previous->literal_lengths_repeat;
        next->offsets_repeat = previous->offsets_repeat;
        next->match_lengths_repeat = previous->match_lengths_repeat;
        return 1;
    }
    for (unsigned long long n = 0ULL; n < count; n += 1ULL)
    {
        block->literal_codes[n] = (unsigned char)zstd_libzstd_literal_code(block->sequences[n].literal_length);
        block->offset_codes[n] = (unsigned char)zstd_libzstd_high(block->sequences[n].off_base);
        block->match_codes[n] = (unsigned char)zstd_libzstd_match_code(block->sequences[n].match_base);
    }
    const unsigned long long head = writer->written;
    zstd_bytes_put(writer, 0ULL, 1u);
    const ZstdLibzstdCode literal_code = {ZSTD_LIBZSTD_LL_LOG, ZSTD_LIBZSTD_LL_MAX, zstd_literal_length_predefined,
                                          ZSTD_LIBZSTD_LL_DEFAULT_LOG, ZSTD_LIBZSTD_LL_MAX};
    const ZstdLibzstdCode offset_code = {ZSTD_LIBZSTD_OF_LOG, ZSTD_LIBZSTD_OF_MAX, zstd_offset_predefined,
                                         ZSTD_LIBZSTD_OF_DEFAULT_LOG, ZSTD_LIBZSTD_OF_DEFAULT_MAX};
    const ZstdLibzstdCode match_code = {ZSTD_LIBZSTD_ML_LOG, ZSTD_LIBZSTD_ML_MAX, zstd_match_length_predefined,
                                        ZSTD_LIBZSTD_ML_DEFAULT_LOG, ZSTD_LIBZSTD_ML_MAX};
    unsigned int modes[3] = {0u, 0u, 0u};
    unsigned long long last_count = 0ULL;
    const int built =
        zstd_libzstd_code_put(writer, block->literal_codes, count, &literal_code, &previous->literal_lengths,
                              previous->literal_lengths_repeat, &next->literal_lengths, &next->literal_lengths_repeat,
                              strategy, &modes[0], &last_count) &&
        zstd_libzstd_code_put(writer, block->offset_codes, count, &offset_code, &previous->offsets,
                              previous->offsets_repeat, &next->offsets, &next->offsets_repeat, strategy, &modes[1],
                              &last_count) &&
        zstd_libzstd_code_put(writer, block->match_codes, count, &match_code, &previous->match_lengths,
                              previous->match_lengths_repeat, &next->match_lengths, &next->match_lengths_repeat,
                              strategy, &modes[2], &last_count);
    if (!built)
    {
        return -1;
    }
    if (head < writer->capacity)
    {
        writer->out[head] = (unsigned char)((modes[0] << 6u) + (modes[1] << 4u) + (modes[2] << 2u));
    }
    const unsigned long long stream = zstd_libzstd_sequences_coded(writer, block, next);
    // libzstd 1.3.4 and earlier read a table's description of 3 bytes with a stream of 1 as corrupt, and so libzstd
    // writes such a block raw
    if ((last_count != 0ULL) && ((last_count + stream) < 4ULL))
    {
        return 0;
    }
    return 1;
}
