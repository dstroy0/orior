// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// verdicts.c: the verdicts. They are the gated encodings cleared, read line by line, added and loaded, and whether a
// verdict is ready and blocks. Also the admitted encodings and reaches cleared, read and stored, and a verdict's name.
#include "../../../../../../includes/parsers/line_read.h"
#include "../../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "cubin_safe_internal.h"
#include "memoria_operor/memoria_operor.h"

// one encoding of a list of the gate: its low word, and the bits kept of its high word
typedef struct
{
    unsigned long long low;
    unsigned long long high;
} CubinSafeEncoding;

// A list of the gate: its encodings, sorted (cubin_safe_encoding_order) with each one time, and their count. The list
// is one cell, taken once at the count of the lines that fill it, and `room` is its room
typedef struct
{
    CubinSafeEncoding *encoding;
    unsigned int count;
    unsigned int room;
} CubinSafeList;

static CubinSafeList s_gated = {NULL, 0u, 0u};
static int s_verdict_ready = 0;

// the encodings that a conference admitted past rule 3: the lessons of the admitted cause that the carrier loads
// (`orior_cubin_run --lessons`)
static CubinSafeList s_admitted = {NULL, 0u, 0u};

// the reaches that a conference admitted past rule 6, from the lessons of the reach cause in the same blob. Each is the
// highest register named in its low word, and the count of registers declared in its high word
static CubinSafeList s_reaches = {NULL, 0u, 0u};

static int cubin_safe_encoding_order(const void *left, const void *right)
{
    const CubinSafeEncoding *const one = (const CubinSafeEncoding *)left;
    const CubinSafeEncoding *const other = (const CubinSafeEncoding *)right;
    if (one->high != other->high)
    {
        return (one->high < other->high) ? -1 : 1;
    }
    return (one->low < other->low) ? -1 : ((one->low > other->low) ? 1 : 0);
}

// the cell of `list` let go, and the list empty
static void cubin_safe_list_clear(CubinSafeList *list)
{
    platform_cell_released(list->encoding, platform_place_g_program_owner);
    list->encoding = NULL;
    list->count = 0u;
    list->room = 0u;
}

// the lines of the `size` bytes at `bytes`: one for each newline, and one for a last line with no newline
static unsigned long long cubin_safe_lines_counted(const char *bytes, unsigned long long size)
{
    unsigned long long lines = 0ULL;
    unsigned long long at = 0ULL;
    while (at < size)
    {
        const char *const line_end = (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = bytes + at,
                                                              .bytes = (size_t)(size - at), .val = '\n');
        // Explicit cast reads the place past the newline as an offset into the bytes
        at = (line_end != NULL) ? ((unsigned long long)(line_end - bytes) + 1ULL) : size;
        lines += 1ULL;
    }
    return lines;
}

// `list` taken anew as one cell with room for `room` encodings, and empty. The return is 1, or 0 where the room passes
// what the count of a list holds or the system gives no memory
static int cubin_safe_list_taken(CubinSafeList *list, unsigned long long room)
{
    cubin_safe_list_clear(list);
    if (room == 0ULL)
    {
        return 1;
    }
    // Explicit cast holds the room to what the count of a list holds
    if ((unsigned long long)(unsigned int)room != room)
    {
        return 0;
    }
    list->encoding = (CubinSafeEncoding *)platform_cell_taken(room * sizeof(CubinSafeEncoding),
                                                              platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    // Explicit cast keeps the room that the check above holds to an unsigned int
    list->room = (list->encoding != NULL) ? (unsigned int)room : 0u;
    return list->encoding != NULL;
}

// Each line of the `size` bytes at `bytes` that reads as an encoding, put after the encodings of `list`. A gated line
// is `<low> <high>` where `cause` is NULL. A lesson line is `lesson <cause> * <low> <high>`, as `lesson admitted *` or
// `lesson reach *`. The call passes over every other line. The return is 1, or 0 where the lines pass the room of the
// list
static int cubin_safe_list_filled(CubinSafeList *list, const char *bytes, unsigned long long size, const char *cause)
{
    char line[CUBIN_SAFE_GATED_LINE];
    unsigned long long at = 0ULL;
    while (at < size)
    {
        // the next line, as much of it as a gated line contains
        const char *const line_end = (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = bytes + at,
                                                              .bytes = (size_t)(size - at), .val = '\n');
        const size_t length = (line_end != NULL) ? (size_t)(line_end - (bytes + at)) : (size_t)(size - at);
        const size_t copied = (length < (sizeof(line) - 1u)) ? length : (sizeof(line) - 1u);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = line, .src = bytes + at, .bytes = copied);
        line[copied] = '\0';
        at += (unsigned long long)length + 1ULL;
        unsigned long long low = 0ULL;
        unsigned long long high = 0ULL;
        const char *read = line;
        const int named = (cause == NULL) || (line_characters(&read, "lesson ") && line_characters(&read, cause) &&
                                              line_characters(&read, "* "));
        if (!named || !line_number(&read, 1, &low) || !line_number(&read, 1, &high))
        {
            continue;
        }
        if (list->count == list->room)
        {
            return 0;
        }
        list->encoding[list->count].low = low;
        list->encoding[list->count].high = high & CUBIN_SAFE_SCHED_MASK_HIGH;
        list->count += 1u;
    }
    return 1;
}

// The encodings of `list` sorted once, each kept one time. The return is 1, or 0 where the system gives no memory for
// the sort
static int cubin_safe_list_sorted(CubinSafeList *list)
{
    if (list->count < 2u)
    {
        return 1;
    }
    void *const spare = platform_cell_taken((unsigned long long)list->count * sizeof(CubinSafeEncoding),
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (spare == NULL)
    {
        return 0;
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = list->encoding, .bytes = sizeof(CubinSafeEncoding),
                     .scratch = spare, .count = list->count, .order = cubin_safe_encoding_order);
    platform_cell_released(spare, platform_place_g_program_owner);
    unsigned int kept = 1u;
    for (unsigned int at = 1u; at < list->count; at += 1u)
    {
        if (cubin_safe_encoding_order(&list->encoding[at], &list->encoding[kept - 1u]) != 0)
        {
            list->encoding[kept] = list->encoding[at];
            kept += 1u;
        }
    }
    list->count = kept;
    return 1;
}

// the place in the sorted `list` of its first encoding that does not sort before `key`, or its count where none
static unsigned int cubin_safe_list_first(const CubinSafeList *list, const CubinSafeEncoding *key)
{
    unsigned int first = 0u;
    unsigned int end = list->count;
    while (first < end)
    {
        const unsigned int middle = first + ((end - first) / 2u);
        if (cubin_safe_encoding_order(&list->encoding[middle], key) < 0)
        {
            first = middle + 1u;
        }
        else
        {
            end = middle;
        }
    }
    return first;
}

// 1 where the sorted `list` holds the instruction `low` and `high`, its scheduler's bits masked off
static int cubin_safe_list_holds(const CubinSafeList *list, unsigned long long low, unsigned long long high)
{
    const CubinSafeEncoding key = {low, high & CUBIN_SAFE_SCHED_MASK_HIGH};
    const unsigned int first = cubin_safe_list_first(list, &key);
    return (first < list->count) && (cubin_safe_encoding_order(&list->encoding[first], &key) == 0);
}

// the gated list let go, and the verdict put back to not ready. The airlock blocks every code from the part until a
// list loads whole
static void cubin_safe_verdict_clear(void)
{
    cubin_safe_list_clear(&s_gated);
    s_verdict_ready = 0;
}

int cubin_safe_verdict_read(const char *gated, unsigned long long gated_size, const char *faulted,
                            unsigned long long faulted_size)
{
    // The cell has room for each line of the two, and for the faults that the pass adds. A list that did not fit
    // contains nothing: the verdict stays unloaded and the airlock blocks every code from the part
    const unsigned long long room = cubin_safe_lines_counted(gated, gated_size) +
                                    cubin_safe_lines_counted(faulted, faulted_size) + CUBIN_SAFE_GATED_ADDED;
    if (!cubin_safe_list_taken(&s_gated, room) || !cubin_safe_list_filled(&s_gated, gated, gated_size, NULL) ||
        !cubin_safe_list_filled(&s_gated, faulted, faulted_size, NULL) || !cubin_safe_list_sorted(&s_gated))
    {
        cubin_safe_verdict_clear();
        return 0;
    }
    s_verdict_ready = 1;
    return 1;
}

int cubin_safe_verdict_added(const char *bytes, unsigned long long size)
{
    // lines past the room of the list leave none at all: the verdict unloaded and every code blocked from the part
    if (!cubin_safe_list_filled(&s_gated, bytes, size, NULL) || !cubin_safe_list_sorted(&s_gated))
    {
        cubin_safe_verdict_clear();
        return 0;
    }
    return 1;
}

int cubin_safe_verdict_load(const char *path)
{
    PlatformFile *const file = platform_file_open(path, "rb");
    if (file == NULL)
    {
        return 0;
    }
    // the file read whole, then read as the list a buffer contains
    char *bytes = NULL;
    size_t size = 0u;
    size_t room = 0u;
    int whole = 1;
    // The loop ends on its condition, and each early end clears its flag.
    int going = 1;
    while (going && whole)
    {
        if (size == room)
        {
            room = (room != 0u) ? (room * 2u) : 65536u;
            char *const larger = (char *)platform_cell_grown(bytes, size, room, platform_place_g_program_owner, 0);
            whole = (larger != NULL);
            bytes = (larger != NULL) ? larger : bytes;
            if (!whole)
            {
                going = 0;
                continue;
            }
        }
        const size_t read = platform_file_read_items(bytes + size, 1u, room - size, file);
        if (read == 0u)
        {
            going = 0;
            continue;
        }
        size += read;
    }
    whole = whole && (platform_file_failed(file) == 0);
    platform_file_close(file);
    const int loaded = whole && cubin_safe_verdict_read(bytes, (unsigned long long)size, NULL, 0ULL);
    platform_cell_released(bytes, platform_place_g_program_owner);
    if (!loaded)
    {
        cubin_safe_verdict_clear();
    }
    return loaded;
}

int cubin_safe_verdict_ready(void)
{
    return s_verdict_ready;
}

int cubin_safe_verdict_gated(unsigned long long low, unsigned long long high)
{
    return cubin_safe_list_holds(&s_gated, low, high);
}

int cubin_safe_admitted_read(const char *bytes, unsigned long long size)
{
    // A list that did not fit admits nothing. Then rule 3 blocks every unknown key, and rule 6 every register where the
    // part did not answer the reach
    const unsigned long long lines = cubin_safe_lines_counted(bytes, size);
    const int admitted = cubin_safe_list_taken(&s_admitted, lines) &&
                         cubin_safe_list_filled(&s_admitted, bytes, size, "admitted") &&
                         cubin_safe_list_sorted(&s_admitted);
    const int reaches = cubin_safe_list_taken(&s_reaches, lines) &&
                        cubin_safe_list_filled(&s_reaches, bytes, size, "reach") && cubin_safe_list_sorted(&s_reaches);
    if (!admitted || !reaches)
    {
        cubin_safe_list_clear(&s_admitted);
        cubin_safe_list_clear(&s_reaches);
        return 0;
    }
    return 1;
}

int cubin_safe_admitted(unsigned long long low, unsigned long long high)
{
    return cubin_safe_list_holds(&s_admitted, low, high);
}

int cubin_safe_reach_admitted(unsigned int registers, unsigned int value)
{
    // the first reach under `registers` whose highest register is not below `value`
    const CubinSafeEncoding key = {value, registers};
    const unsigned int first = cubin_safe_list_first(&s_reaches, &key);
    return (first < s_reaches.count) && (s_reaches.encoding[first].high == (unsigned long long)registers);
}

const char *cubin_safe_name(unsigned int verdict)
{
    static const char *const s_names[] = {
        "safe",
        "not a whole count of instructions",
        "an instruction no form matches, stalled short of the longest",
        "a wait short of all six barriers",
        "a control transfer or a wait",
        "an operation key unknown or containing a control transfer or a wait",
        "a second instruction no form matches",
        "no EXIT without a guard",
        "a barrier set by an operation whose result is back in a measured count",
        "a launch the driver timed out, or not back inside the bound",
        "a launch that faulted the part, its context left corrupt",
        "a register the kernel did not allot",
        "an encoding the vendor blocked from the part",
        "a read of the constant bank past the bank, or of a bank the container has none of",
        "an encoding its class's conditions name illegal, a register out of range or misaligned",
        "a late result with no write barrier, which its readers read before it is back"};
    return (verdict < (sizeof(s_names) / sizeof(s_names[0]))) ? s_names[verdict] : "unknown";
}
