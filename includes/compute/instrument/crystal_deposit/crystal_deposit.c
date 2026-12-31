// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// crystal_deposit.c: the loop of the atom sites, the parameters of the cell, and the points at one scale
#include "crystal_deposit.h"
#include "crystal_text.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"

// the zeros after the text, which a compare of whole words can read
#define DEPOSIT_TAIL 8ULL
#define DEPOSIT_NO_COLUMN 0xFFFFFFFFu
// A right angle in degrees. An angle is right to a hundredth of a degree, which has two places
#define DEPOSIT_RIGHT_ANGLE 90LL
#define DEPOSIT_ANGLE_PLACES 2u
// the most places at which a right angle fits the 63 bits of a decimal. An angle with more places is below 10 degrees
#define DEPOSIT_ANGLE_PLACES_MOST 17u
// the columns of a site: the three fractions, the element, the occupancy and the flag
#define DEPOSIT_COLUMNS 6u
#define DEPOSIT_ELEMENT 3u
#define DEPOSIT_OCCUPANCY 4u
#define DEPOSIT_FLAG 5u

static const char *const s_columns[DEPOSIT_COLUMNS] = {
    "_atom_site_fract_x",     "_atom_site_fract_y",   "_atom_site_fract_z",
    "_atom_site_type_symbol", "_atom_site_occupancy", "_atom_site_calc_flag",
};

static const char *const s_parameters[CRYSTAL_PARAMETERS] = {
    "_cell_length_a", "_cell_length_b", "_cell_length_c", "_cell_angle_alpha", "_cell_angle_beta", "_cell_angle_gamma",
};

// a point with the number that it came with
typedef struct
{
    long long along[EXACT_PERIOD_AXES];
    unsigned int point;
} DepositPlaced;

// Where the loop of the sites is: the count of its columns, and the place of each of s_columns among them
typedef struct
{
    unsigned int columns[DEPOSIT_COLUMNS];
    unsigned int count;
} DepositHeader;

static int deposit_name_order(const void *left, const void *right)
{
    return (int)EMBED_CALL(memor.cmp, MemoriaCfg, .src = left, .other = right, .bytes = CRYSTAL_ELEMENT);
}

// The place of a name in the first `count` of the sorted elements, or `count` where it is not there
static unsigned int deposit_element(const CrystalDeposit *deposit, const char name[CRYSTAL_ELEMENT])
{
    unsigned int low = 0u;
    unsigned int high = deposit->element_count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int order = deposit_name_order(name, deposit->elements[middle]);
        if (order == 0)
        {
            return middle;
        }
        high = (order < 0) ? middle : high;
        low = (order < 0) ? low : (middle + 1u);
    }
    return deposit->element_count;
}

// `name` with the text of an element and zeros after it, or X where there is none. 1, or 0 past the room
static int deposit_name(const CrystalText *element, char name[CRYSTAL_ELEMENT])
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = name, .bytes = CRYSTAL_ELEMENT, .val = 0u);
    if (element->text == EMBED_NULL)
    {
        name[0] = 'X';
        return 1;
    }
    if (element->length >= CRYSTAL_ELEMENT)
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = name, .src = element->text, .bytes = element->length);
    return 1;
}

// the names of the columns from the line at `at` on. The walk ends on the first line that is no name
static DepositHeader deposit_header(const CrystalDeposit *deposit, unsigned long long *at)
{
    DepositHeader header = {.count = 0u};
    for (unsigned int column = 0u; column < DEPOSIT_COLUMNS; column += 1u)
    {
        header.columns[column] = DEPOSIT_NO_COLUMN;
    }
    unsigned long long next = *at;
    CrystalText line;
    while (crystal_line(deposit->text, deposit->size, &next, &line) && crystal_starts(&line, "_"))
    {
        for (unsigned int column = 0u; column < DEPOSIT_COLUMNS; column += 1u)
        {
            if ((header.columns[column] == DEPOSIT_NO_COLUMN) && crystal_same(&line, s_columns[column]))
            {
                header.columns[column] = header.count;
            }
        }
        header.count += 1u;
        *at = next;
    }
    return header;
}

// The parts of a line that s_columns name. 1, or 0 where the line has fewer parts than the header
static int deposit_parts(const CrystalText *line, const DepositHeader *header, CrystalText parts[DEPOSIT_COLUMNS])
{
    unsigned int part = 0u;
    unsigned int at = 0u;
    CrystalText word;
    for (unsigned int column = 0u; column < DEPOSIT_COLUMNS; column += 1u)
    {
        parts[column] = (CrystalText){0};
    }
    while (crystal_word(line, &at, &word))
    {
        for (unsigned int column = 0u; column < DEPOSIT_COLUMNS; column += 1u)
        {
            parts[column] = (header->columns[column] == part) ? word : parts[column];
        }
        part += 1u;
    }
    return part >= header->count;
}

// Each site of the deposit. With no `rows` the call counts them, and at most `room` of their names go into `names`.
// With `rows` it fills them. The answer is the count, or -1 where a name passes its room
static long long deposit_walked(const CrystalDeposit *deposit, CrystalRow *rows, char (*names)[CRYSTAL_ELEMENT])
{
    unsigned long long at = 0ULL;
    long long count = 0LL;
    CrystalText line;
    while (crystal_line(deposit->text, deposit->size, &at, &line))
    {
        if (!crystal_same(&line, "loop_"))
        {
            continue;
        }
        const DepositHeader header = deposit_header(deposit, &at);
        if ((header.columns[0] == DEPOSIT_NO_COLUMN) || (header.columns[1] == DEPOSIT_NO_COLUMN) ||
            (header.columns[2] == DEPOSIT_NO_COLUMN))
        {
            continue;
        }
        unsigned long long next = at;
        while (crystal_line(deposit->text, deposit->size, &next, &line) && (line.length != 0u) &&
               !crystal_starts(&line, "_") && !crystal_starts(&line, "#") && !crystal_starts(&line, "loop_") &&
               !crystal_starts(&line, "data_"))
        {
            CrystalText parts[DEPOSIT_COLUMNS];
            char name[CRYSTAL_ELEMENT];
            const int whole = deposit_parts(&line, &header, parts);
            const int placed =
                (parts[DEPOSIT_FLAG].text == EMBED_NULL) || !crystal_same_folded(&parts[DEPOSIT_FLAG], "dum");
            at = next;
            if (!whole || !placed)
            {
                continue;
            }
            if (!deposit_name(&parts[DEPOSIT_ELEMENT], name))
            {
                return -1LL;
            }
            if (names != EMBED_NULL)
            {
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = names[count], .src = name, .bytes = CRYSTAL_ELEMENT);
            }
            if (rows != EMBED_NULL)
            {
                rows[count] = (CrystalRow){.along = {parts[0], parts[1], parts[2]},
                                           .occupancy = parts[DEPOSIT_OCCUPANCY],
                                           .element = deposit_element(deposit, name)};
            }
            count += 1LL;
        }
    }
    return count;
}

// the different names of the sites in their order. 1, or 0 where the pool or the table has no room
static int deposit_elements(CrystalDeposit *deposit, unsigned long long count)
{
    // the names go back at the end of this call: the temporary tier
    char (*const names)[CRYSTAL_ELEMENT] = (char (*)[CRYSTAL_ELEMENT])platform_cell_taken(
        2ULL * count * CRYSTAL_ELEMENT, deposit->place, PLATFORM_TIER_TEMPORARY);
    int ok = names != EMBED_NULL;
    if (ok)
    {
        (void)deposit_walked(deposit, EMBED_NULL, names);
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = names, .bytes = CRYSTAL_ELEMENT, .scratch = names[count],
                         .count = (embed_word)count, .order = deposit_name_order);
        for (unsigned long long at = 0ULL; (at < count) && ok; at += 1ULL)
        {
            if ((at == 0ULL) || (deposit_name_order(names[at - 1ULL], names[at]) != 0))
            {
                ok = deposit->element_count < CRYSTAL_ELEMENTS;
                if (ok)
                {
                    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = deposit->elements[deposit->element_count],
                               .src = names[at], .bytes = CRYSTAL_ELEMENT);
                    deposit->element_count += 1u;
                }
            }
        }
    }
    platform_cell_released(names, deposit->place);
    return ok;
}

CrystalAnswer crystal_deposit_read(const char *path, unsigned int place, CrystalDeposit *deposit)
{
    unsigned long long size = 0ULL;
    *deposit = (CrystalDeposit){.place = place};
    if (!platform_file_size(path, &size) || (size == 0ULL))
    {
        return CRYSTAL_ABSENT;
    }
    // The caller keeps the text and the rows past this call: the persistent tier
    deposit->text = (char *)platform_cell_cleared(size + DEPOSIT_TAIL, 1ULL, place, PLATFORM_TIER_PERSISTENT);
    if (deposit->text == EMBED_NULL)
    {
        return CRYSTAL_NO_ROOM;
    }
    deposit->size = platform_file_sized_read(path, deposit->text, size);
    if (deposit->size != size)
    {
        crystal_deposit_released(deposit);
        return CRYSTAL_ABSENT;
    }
    const long long count = deposit_walked(deposit, EMBED_NULL, EMBED_NULL);
    int ok = (count >= 0LL) && (count <= 0xFFFFFFFFLL);
    if (ok && (count != 0LL))
    {
        ok = deposit_elements(deposit, (unsigned long long)count);
        deposit->rows = ok ? (CrystalRow *)platform_cell_taken((unsigned long long)count * EMBED_SIZEOF(CrystalRow),
                                                               place, PLATFORM_TIER_PERSISTENT)
                           : EMBED_NULL;
        ok = deposit->rows != EMBED_NULL;
        // Explicit cast to the width of a count, which the test above holds the value to
        deposit->row_count = ok ? (unsigned int)deposit_walked(deposit, deposit->rows, EMBED_NULL) : 0u;
    }
    if (!ok)
    {
        crystal_deposit_released(deposit);
        return CRYSTAL_NO_ROOM;
    }
    return CRYSTAL_READ;
}

void crystal_deposit_released(CrystalDeposit *deposit)
{
    platform_cell_released(deposit->rows, deposit->place);
    platform_cell_released(deposit->text, deposit->place);
    *deposit = (CrystalDeposit){.place = deposit->place};
}

static CrystalAnswer deposit_number(const CrystalText *text, ExactDecimal *value)
{
    const ExactDecimalAnswer answer = exact_decimal_read(text->text, text->length, value);
    return (answer == EXACT_DECIMAL_READ) ? CRYSTAL_READ
                                          : ((answer == EXACT_DECIMAL_WIDE) ? CRYSTAL_WIDE : CRYSTAL_ABSENT);
}

CrystalAnswer crystal_cell(const CrystalDeposit *deposit, ExactDecimal parameters[CRYSTAL_PARAMETERS])
{
    CrystalAnswer answer = CRYSTAL_READ;
    for (unsigned int at = 0u; (at < CRYSTAL_PARAMETERS) && (answer == CRYSTAL_READ); at += 1u)
    {
        CrystalText word;
        answer = crystal_word_after(deposit->text, deposit->size, s_parameters[at], &word)
                     ? deposit_number(&word, &parameters[at])
                     : CRYSTAL_ABSENT;
    }
    return answer;
}

// 1 where the angle is from 89.99 to 90.01 degrees, both among them. Every number here is whole
static int deposit_right(const ExactDecimal *angle)
{
    const unsigned int places = (angle->places > DEPOSIT_ANGLE_PLACES) ? angle->places : DEPOSIT_ANGLE_PLACES;
    long long units = 0LL;
    if ((places > DEPOSIT_ANGLE_PLACES_MOST) || !exact_decimal_at(angle, places, &units))
    {
        return 0;
    }
    const long long right = DEPOSIT_RIGHT_ANGLE * exact_decimal_ten(places);
    const long long slack = exact_decimal_ten(places - DEPOSIT_ANGLE_PLACES);
    return (units >= (right - slack)) && (units <= (right + slack));
}

int crystal_right_angled(const ExactDecimal parameters[CRYSTAL_PARAMETERS])
{
    int right = 1;
    for (unsigned int at = EXACT_PERIOD_AXES; at < CRYSTAL_PARAMETERS; at += 1u)
    {
        right = right && deposit_right(&parameters[at]);
    }
    return right;
}

CrystalGate crystal_gate(const CrystalDeposit *deposit)
{
    ExactDecimal parameters[CRYSTAL_PARAMETERS] = {{0}};
    int angles = 1;
    int edges = 1;
    for (unsigned int at = 0u; at < CRYSTAL_PARAMETERS; at += 1u)
    {
        CrystalText word;
        if (!crystal_word_after(deposit->text, deposit->size, s_parameters[at], &word))
        {
            return CRYSTAL_GATE_NO_CELL;
        }
        const int read = deposit_number(&word, &parameters[at]) == CRYSTAL_READ;
        angles = angles && (read || (at < EXACT_PERIOD_AXES));
        edges = edges && ((read && (parameters[at].units > 0LL)) || (at >= EXACT_PERIOD_AXES));
    }
    if (!angles || !crystal_right_angled(parameters))
    {
        return CRYSTAL_GATE_NOT_RIGHT;
    }
    if (deposit->row_count == 0u)
    {
        return CRYSTAL_GATE_NO_SITES;
    }
    return edges ? CRYSTAL_GATE_PASSED : CRYSTAL_GATE_NOT_DECIMAL;
}

// The three fractions of a row. The first one that does not read gives the answer
static CrystalAnswer deposit_fractions(const CrystalRow *row, ExactDecimal fractions[EXACT_PERIOD_AXES])
{
    CrystalAnswer answer = CRYSTAL_READ;
    for (unsigned int axis = 0u; (axis < EXACT_PERIOD_AXES) && (answer == CRYSTAL_READ); axis += 1u)
    {
        answer = deposit_number(&row->along[axis], &fractions[axis]);
    }
    return answer;
}

CrystalAnswer crystal_sites(const CrystalDeposit *deposit, CrystalSites *sites)
{
    ExactDecimal fractions[EXACT_PERIOD_AXES];
    sites->count = 0u;
    sites->skipped = 0u;
    sites->scale = 0u;
    for (unsigned int row = 0u; row < deposit->row_count; row += 1u)
    {
        const CrystalAnswer answer = deposit_fractions(&deposit->rows[row], fractions);
        if (answer == CRYSTAL_WIDE)
        {
            return CRYSTAL_WIDE;
        }
        for (unsigned int axis = 0u; (axis < EXACT_PERIOD_AXES) && (answer == CRYSTAL_READ); axis += 1u)
        {
            sites->scale = (fractions[axis].places > sites->scale) ? fractions[axis].places : sites->scale;
        }
        sites->skipped += (answer == CRYSTAL_READ) ? 0u : 1u;
    }
    for (unsigned int row = 0u; row < deposit->row_count; row += 1u)
    {
        if (deposit_fractions(&deposit->rows[row], fractions) == CRYSTAL_READ)
        {
            ExactPoint *const point = &sites->points[sites->count];
            point->value = deposit->rows[row].element;
            for (unsigned int axis = 0u; axis < EXACT_PERIOD_AXES; axis += 1u)
            {
                if (!exact_decimal_at(&fractions[axis], sites->scale, &point->along[axis]))
                {
                    return CRYSTAL_WIDE;
                }
            }
            if (sites->row_of != EMBED_NULL)
            {
                sites->row_of[sites->count] = row;
            }
            sites->count += 1u;
        }
    }
    return CRYSTAL_READ;
}

// One coordinate in angstroms: a fraction with `tile` cells added, times the edge, at the scale of the points. 1, or 0
// past the width
static int deposit_along(const ExactDecimal *fraction, unsigned int tile, const ExactDecimal *edge, unsigned int scale,
                         long long *along)
{
    long long whole = 0LL;
    ExactDecimal product = {.places = fraction->places + edge->places};
    if (!exact_decimal_times(tile, exact_decimal_ten(fraction->places), &whole) ||
        !exact_decimal_times(fraction->units + whole, edge->units, &product.units))
    {
        return 0;
    }
    return exact_decimal_at(&product, scale, along);
}

// The scale of the points of a cell: the most places of a fraction and its edge together. The walk goes one coordinate
// at a time, and the scale up to the first one that does not read stays in `scale`
static CrystalAnswer deposit_scale(const CrystalDeposit *deposit, const ExactDecimal *edges, unsigned int *scale)
{
    *scale = 0u;
    for (unsigned int row = 0u; row < deposit->row_count; row += 1u)
    {
        for (unsigned int axis = 0u; axis < EXACT_PERIOD_AXES; axis += 1u)
        {
            ExactDecimal fraction;
            const CrystalAnswer answer = deposit_number(&deposit->rows[row].along[axis], &fraction);
            if (answer != CRYSTAL_READ)
            {
                return answer;
            }
            const unsigned int places = fraction.places + edges[axis].places;
            *scale = (places > *scale) ? places : *scale;
        }
    }
    return (*scale <= EXACT_DECIMAL_PLACES) ? CRYSTAL_READ : CRYSTAL_WIDE;
}

CrystalAnswer crystal_points(const CrystalDeposit *deposit, CrystalPoints *tiled)
{
    ExactDecimal parameters[CRYSTAL_PARAMETERS];
    CrystalAnswer answer = crystal_cell(deposit, parameters);
    tiled->count = 0u;
    tiled->scale = 0u;
    if (answer != CRYSTAL_READ)
    {
        return answer;
    }
    if (!crystal_right_angled(parameters) || (deposit->row_count == 0u) || (parameters[0].units <= 0LL) ||
        (parameters[1].units <= 0LL) || (parameters[2].units <= 0LL))
    {
        return CRYSTAL_ABSENT;
    }
    answer = deposit_scale(deposit, parameters, &tiled->scale);
    int ok = answer == CRYSTAL_READ;
    for (unsigned int axis = 0u; (axis < EXACT_PERIOD_AXES) && ok; axis += 1u)
    {
        ok = exact_decimal_at(&parameters[axis], tiled->scale, &tiled->edges[axis]);
    }
    const unsigned int cells = tiled->tiles * tiled->tiles * tiled->tiles;
    for (unsigned int cell = 0u; (cell < cells) && ok; cell += 1u)
    {
        const unsigned int tile[EXACT_PERIOD_AXES] = {cell / (tiled->tiles * tiled->tiles),
                                                      (cell / tiled->tiles) % tiled->tiles, cell % tiled->tiles};
        for (unsigned int row = 0u; (row < deposit->row_count) && ok; row += 1u)
        {
            ExactDecimal fractions[EXACT_PERIOD_AXES];
            ExactPoint *const point = &tiled->points[tiled->count];
            (void)deposit_fractions(&deposit->rows[row], fractions);
            point->value = deposit->rows[row].element;
            for (unsigned int axis = 0u; (axis < EXACT_PERIOD_AXES) && ok; axis += 1u)
            {
                ok = deposit_along(&fractions[axis], tile[axis], &parameters[axis], tiled->scale, &point->along[axis]);
            }
            tiled->count += ok ? 1u : 0u;
        }
    }
    return ok ? CRYSTAL_READ : ((answer != CRYSTAL_READ) ? answer : CRYSTAL_WIDE);
}

static int deposit_placed_order(const void *left, const void *right)
{
    const DepositPlaced *const one = (const DepositPlaced *)left;
    const DepositPlaced *const other = (const DepositPlaced *)right;
    for (unsigned int axis = 0u; axis < EXACT_PERIOD_AXES; axis += 1u)
    {
        if (one->along[axis] != other->along[axis])
        {
            return (one->along[axis] < other->along[axis]) ? -1 : 1;
        }
    }
    return (one->point < other->point) ? -1 : ((one->point > other->point) ? 1 : 0);
}

static int deposit_same_place(const DepositPlaced *one, const DepositPlaced *other)
{
    return (one->along[0] == other->along[0]) && (one->along[1] == other->along[1]) &&
           (one->along[2] == other->along[2]);
}

unsigned int crystal_places(const ExactPoint *points, unsigned int count, unsigned int place, unsigned int *order,
                            CrystalPlace *places)
{
    // Both cells go back at the end of the call: the temporary tier
    DepositPlaced *const placed = (DepositPlaced *)platform_cell_taken(2ULL * count * EMBED_SIZEOF(DepositPlaced),
                                                                       place, PLATFORM_TIER_TEMPORARY);
    // the place that starts with a point, by the number of that point
    CrystalPlace *const started =
        (CrystalPlace *)platform_cell_cleared(count, EMBED_SIZEOF(CrystalPlace), place, PLATFORM_TIER_TEMPORARY);
    unsigned int found = 0u;
    if ((placed != EMBED_NULL) && (started != EMBED_NULL))
    {
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            placed[at] =
                (DepositPlaced){.along = {points[at].along[0], points[at].along[1], points[at].along[2]}, .point = at};
        }
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = placed, .bytes = EMBED_SIZEOF(DepositPlaced),
                         .scratch = &placed[count], .count = count, .order = deposit_placed_order);
        unsigned int first = 0u;
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            first = ((at == 0u) || !deposit_same_place(&placed[at - 1u], &placed[at])) ? at : first;
            order[at] = placed[at].point;
            started[placed[first].point].first = first;
            started[placed[first].point].count += 1u;
        }
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            if (started[at].count != 0u)
            {
                places[found] = started[at];
                found += 1u;
            }
        }
    }
    platform_cell_released(started, place);
    platform_cell_released(placed, place);
    return found;
}

unsigned int crystal_place_values(const ExactPoint *points, const unsigned int *order, const CrystalPlace *at,
                                  unsigned int *values, unsigned int room)
{
    unsigned int found = 0u;
    unsigned int least = 0u;
    int more = 1;
    // each pass finds the lowest value that is at or above `least`
    while (more && (found < room))
    {
        more = 0;
        unsigned int lowest = 0u;
        for (unsigned int member = 0u; member < at->count; member += 1u)
        {
            const unsigned int value = points[order[at->first + member]].value;
            if ((value >= least) && (!more || (value < lowest)))
            {
                lowest = value;
                more = 1;
            }
        }
        if (more)
        {
            values[found] = lowest;
            found += 1u;
            least = lowest + 1u;
        }
    }
    return found;
}
