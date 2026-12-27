// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// vorbis_setup.c: the setup of a Vorbis stream (vorbis_internal.h). The first pass reads the parts at fixed bounds and
// counts the bytes of the tables. The second pass makes the tables of the codebooks in a cell of that count, from the
// lengths and the numbers of the same packet
#include "memoria_operor/memoria_operor.h"
#include "vorbis_internal.h"

// 1 where the packet starts with the byte `kind` and the word of the format
static int vorbis_packet_is(const unsigned char *packet, unsigned int bytes, unsigned int kind)
{
    return (bytes >= 7u) && (packet[0] == kind) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = packet + 1u, .other = "vorbis", .bytes = 6u) == 0);
}

unsigned int vorbis_begun(const unsigned char *packet, unsigned int bytes, VorbisSetup *setup)
{
    if (!vorbis_packet_is(packet, bytes, 1u) || (bytes < 30u))
    {
        return OGG_NOT;
    }
    VorbisBits bits = {.text = packet, .at = 56ULL, .end = (unsigned long long)bytes * 8ULL};
    const unsigned int version = vorbis_taken(&bits, 32u);
    setup->channels = vorbis_taken(&bits, 8u);
    setup->rate = vorbis_taken(&bits, 32u);
    // the three bit rates say nothing that the read needs
    bits.at += 96ULL;
    const unsigned int small = vorbis_taken(&bits, 4u);
    const unsigned int large = vorbis_taken(&bits, 4u);
    const int whole = (version == 0u) && (setup->channels != 0u) && (setup->channels <= OGG_CHANNELS) &&
                      (setup->rate != 0u) && (small >= 6u) && (small <= large) && (large <= 13u);
    setup->block[0] = 1u << (whole ? small : 6u);
    setup->block[1] = 1u << (whole ? large : 6u);
    return whole ? OGG_READ : OGG_NOT;
}

// the number of 32 bits of the format as a float: 21 bits of size, 10 bits of exponent and a sign
static float vorbis_float(unsigned int value)
{
    // the size has 21 bits, which a float holds
    float size = (float)(value & 0x1fffffu);
    // the exponent is from -788 to 235, and the size goes to 0 or past a float at the ends
    int exponent = (int)((value >> 21u) & 0x3ffu) - 788;
    for (; (exponent > 0) && (size < 1.0e30f); exponent -= 1)
    {
        size *= 2.0f;
    }
    for (; (exponent < 0) && (size > 0.0f); exponent += 1)
    {
        size *= 0.5f;
    }
    return ((value >> 31u) != 0u) ? -size : size;
}

// the most numbers whose power `dimensions` is not past `entries`
static unsigned int vorbis_numbers(unsigned int entries, unsigned int dimensions)
{
    if (dimensions == 1u)
    {
        return entries;
    }
    unsigned int numbers = 0u;
    for (int fits = 1; fits;)
    {
        // each number is under 2^13 here, and the product stops once it passes 2^24
        unsigned long long power = 1ULL;
        for (unsigned int factor = 0u; (factor < dimensions) && (power <= entries); factor += 1u)
        {
            power *= (unsigned long long)numbers + 1ULL;
        }
        fits = power <= entries;
        numbers += fits ? 1u : 0u;
    }
    return numbers;
}

// The length of the code of each entry of `book` in turn, from the packet. `run` is the count of the entries that take
// the length `length`, where the lengths go up in order
typedef struct
{
    VorbisBits bits;
    unsigned int length;
    unsigned int run;
} VorbisLengths;

// the walk of the lengths of `book` begun at its place in the packet
static VorbisLengths vorbis_lengths_begun(const VorbisBits *bits, const VorbisBook *book)
{
    VorbisLengths lengths = {.bits = *bits};
    lengths.bits.at = book->lengths_at;
    lengths.length = (book->ordered != 0u) ? vorbis_taken(&lengths.bits, 5u) : 0u;
    return lengths;
}

// The next run of entries of one length, from the entry `entry` on, with the length in lengths->length. The answer is
// its count, or 0 for a run that the format does not give. A length of 0 is an entry with no code
static unsigned int vorbis_run_next(VorbisLengths *lengths, const VorbisBook *book, unsigned int entry)
{
    if (book->ordered == 0u)
    {
        const int coded = (book->sparse == 0u) || (vorbis_taken(&lengths->bits, 1u) != 0u);
        lengths->length = coded ? (vorbis_taken(&lengths->bits, 5u) + 1u) : 0u;
        return (lengths->bits.at <= lengths->bits.end) ? 1u : 0u;
    }
    // a length can have no entry, and thus the next lengths get their turn
    unsigned int run = 0u;
    while ((run == 0u) && (lengths->length < 32u) && (lengths->bits.at < lengths->bits.end))
    {
        run = vorbis_taken(&lengths->bits, vorbis_width(book->entries - entry));
        lengths->length += 1u;
    }
    const int inside = (run <= (book->entries - entry)) && (lengths->bits.at <= lengths->bits.end);
    return inside ? run : 0u;
}

// a codebook at `bits` into `book`, with no tables, and the bytes of its tables added to `tables`
static unsigned int vorbis_book_read(VorbisBits *bits, VorbisBook *book, unsigned long long *tables)
{
    const unsigned int mark = vorbis_taken(bits, 24u);
    book->dimensions = vorbis_taken(bits, 16u);
    book->entries = vorbis_taken(bits, 24u);
    book->ordered = vorbis_taken(bits, 1u);
    book->sparse = (book->ordered == 0u) ? vorbis_taken(bits, 1u) : 0u;
    book->lengths_at = bits->at;
    if ((mark != 0x564342u) || (book->dimensions == 0u) || (book->entries == 0u))
    {
        return OGG_NOT;
    }
    VorbisLengths lengths = vorbis_lengths_begun(bits, book);
    for (unsigned int entry = 0u; entry < book->entries;)
    {
        const unsigned int run = vorbis_run_next(&lengths, book, entry);
        if (run == 0u)
        {
            return OGG_NOT;
        }
        book->used += (lengths.length != 0u) ? run : 0u;
        entry += run;
    }
    bits->at = lengths.bits.at;
    book->lookup = vorbis_taken(bits, 4u);
    if (book->lookup > 2u)
    {
        return OGG_NOT;
    }
    unsigned long long vectors = 0ULL;
    if (book->lookup != 0u)
    {
        book->least = vorbis_float(vorbis_taken(bits, 32u));
        book->step = vorbis_float(vorbis_taken(bits, 32u));
        book->number_bits = vorbis_taken(bits, 4u) + 1u;
        book->sequence = vorbis_taken(bits, 1u);
        book->numbers_at = bits->at;
        // 24 bits by 16 bits fit in 64
        const unsigned long long all = (unsigned long long)book->entries * book->dimensions;
        const unsigned long long numbers = (book->lookup == 1u) ? vorbis_numbers(book->entries, book->dimensions) : all;
        bits->at += numbers * book->number_bits;
        if (bits->at > bits->end)
        {
            return OGG_NOT;
        }
        // the numbers lie inside the packet, as checked
        book->numbers = (unsigned int)numbers;
        vectors = (unsigned long long)book->used * book->dimensions;
    }
    // each table takes a multiple of 8 bytes
    *tables += ((unsigned long long)book->used * EMBED_SIZEOF(VorbisCode)) +
               (VORBIS_FAST * EMBED_SIZEOF(unsigned int)) + ((vectors + (vectors & 1ULL)) * EMBED_SIZEOF(float));
    return (bits->at <= bits->end) ? OGG_READ : OGG_NOT;
}

// a place of the curve of a floor, with its own number
typedef struct
{
    unsigned int place;
    unsigned int own;
} VorbisPlace;

static int vorbis_place_order(const void *left, const void *right)
{
    // a place has 16 bits
    return (int)((const VorbisPlace *)left)->place - (int)((const VorbisPlace *)right)->place;
}

// The order of the places of `floor`, and the nearest place below and above each one among those before it. The answer
// is 1, or 0 where two places are the same
static int vorbis_places_ordered(VorbisFloor *floor)
{
    VorbisPlace places[VORBIS_FLOOR_PLACES];
    VorbisPlace scratch[VORBIS_FLOOR_PLACES];
    for (unsigned int at = 0u; at < floor->count; at += 1u)
    {
        places[at] = (VorbisPlace){.place = floor->place[at], .own = at};
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = places, .bytes = EMBED_SIZEOF(VorbisPlace), .scratch = scratch,
                     .count = floor->count, .order = vorbis_place_order);
    int apart = 1;
    for (unsigned int at = 0u; at < floor->count; at += 1u)
    {
        // a floor has 65 places at most
        floor->order[at] = (unsigned char)places[at].own;
        apart = apart && ((at == 0u) || (places[at].place != places[at - 1u].place));
    }
    for (unsigned int at = 2u; at < floor->count; at += 1u)
    {
        // the first two places are the ends of the curve
        unsigned int below = 0u;
        unsigned int above = 1u;
        for (unsigned int other = 2u; other < at; other += 1u)
        {
            const unsigned int place = floor->place[other];
            below = ((place < floor->place[at]) && (place > floor->place[below])) ? other : below;
            above = ((place > floor->place[at]) && (place < floor->place[above])) ? other : above;
        }
        floor->below[at] = (unsigned char)below;
        floor->above[at] = (unsigned char)above;
    }
    return apart;
}

// a floor at `bits` into `floor`
static unsigned int vorbis_floor_read(VorbisBits *bits, const VorbisSetup *setup, VorbisFloor *floor)
{
    if (vorbis_taken(bits, 16u) != 1u)
    {
        return OGG_NOT;
    }
    floor->parts = vorbis_taken(bits, 5u);
    unsigned int classes = 0u;
    for (unsigned int part = 0u; part < floor->parts; part += 1u)
    {
        // each of these numbers has 8 bits at most
        floor->part_class[part] = (unsigned char)vorbis_taken(bits, 4u);
        classes = (floor->part_class[part] >= classes) ? (floor->part_class[part] + 1u) : classes;
    }
    int whole = 1;
    for (unsigned int own = 0u; own < classes; own += 1u)
    {
        floor->class_places[own] = (unsigned char)(vorbis_taken(bits, 3u) + 1u);
        floor->class_bits[own] = (unsigned char)vorbis_taken(bits, 2u);
        floor->class_book[own] = (unsigned char)((floor->class_bits[own] != 0u) ? vorbis_taken(bits, 8u) : 0u);
        whole = whole && (floor->class_book[own] < setup->books);
        for (unsigned int choice = 0u; choice < (1u << floor->class_bits[own]); choice += 1u)
        {
            // the number is one past the book, and 0 is none
            const unsigned int book = vorbis_taken(bits, 8u);
            floor->books[own][choice] = (unsigned short)((book != 0u) ? (book - 1u) : VORBIS_BOOK_NONE);
            whole = whole && (book <= setup->books);
        }
    }
    floor->multiplier = vorbis_taken(bits, 2u) + 1u;
    const unsigned int width = vorbis_taken(bits, 4u);
    floor->place[0] = 0u;
    // the width is 15 bits at most
    floor->place[1] = (unsigned short)(1u << width);
    floor->count = 2u;
    for (unsigned int part = 0u; part < floor->parts; part += 1u)
    {
        const unsigned int places = floor->class_places[floor->part_class[part]];
        whole = whole && ((floor->count + places) <= VORBIS_FLOOR_PLACES);
        for (unsigned int place = 0u; whole && (place < places); place += 1u)
        {
            floor->place[floor->count] = (unsigned short)vorbis_taken(bits, width);
            floor->count += 1u;
        }
    }
    whole = whole && (bits->at <= bits->end) && vorbis_places_ordered(floor);
    return whole ? OGG_READ : OGG_NOT;
}

// a residue at `bits` into `residue`
static unsigned int vorbis_residue_read(VorbisBits *bits, const VorbisSetup *setup, VorbisResidue *residue)
{
    residue->form = vorbis_taken(bits, 16u);
    residue->begin = vorbis_taken(bits, 24u);
    residue->end = vorbis_taken(bits, 24u);
    residue->part = vorbis_taken(bits, 24u) + 1u;
    residue->classes = vorbis_taken(bits, 6u) + 1u;
    residue->class_book = vorbis_taken(bits, 8u);
    unsigned int passes[VORBIS_RESIDUE_CLASSES];
    for (unsigned int own = 0u; own < residue->classes; own += 1u)
    {
        const unsigned int low = vorbis_taken(bits, 3u);
        passes[own] = low | ((vorbis_taken(bits, 1u) != 0u) ? (vorbis_taken(bits, 5u) << 3u) : 0u);
    }
    int whole = (residue->form <= 2u) && (residue->begin <= residue->end) && (residue->class_book < setup->books);
    for (unsigned int own = 0u; own < residue->classes; own += 1u)
    {
        for (unsigned int pass = 0u; pass < VORBIS_PASSES; pass += 1u)
        {
            const int has = ((passes[own] >> pass) & 1u) != 0u;
            const unsigned int book = has ? vorbis_taken(bits, 8u) : VORBIS_BOOK_NONE;
            // a book has 8 bits, and no book has 16
            residue->books[own][pass] = (unsigned short)book;
            // a book of a pass gives vectors
            whole = whole && (!has || ((book < setup->books) && (setup->book[book].lookup != 0u)));
        }
    }
    return (whole && (bits->at <= bits->end)) ? OGG_READ : OGG_NOT;
}

// a mapping at `bits` into `mapping`
static unsigned int vorbis_mapping_read(VorbisBits *bits, const VorbisSetup *setup, VorbisMapping *mapping)
{
    int whole = vorbis_taken(bits, 16u) == 0u;
    mapping->submaps = (vorbis_taken(bits, 1u) != 0u) ? (vorbis_taken(bits, 4u) + 1u) : 1u;
    mapping->couples = (vorbis_taken(bits, 1u) != 0u) ? (vorbis_taken(bits, 8u) + 1u) : 0u;
    const unsigned int width = vorbis_width(setup->channels - 1u);
    for (unsigned int couple = 0u; couple < mapping->couples; couple += 1u)
    {
        // a channel has 3 bits
        mapping->magnitude[couple] = (unsigned char)vorbis_taken(bits, width);
        mapping->angle[couple] = (unsigned char)vorbis_taken(bits, width);
        whole = whole && (mapping->magnitude[couple] < setup->channels) && (mapping->angle[couple] < setup->channels) &&
                (mapping->magnitude[couple] != mapping->angle[couple]);
    }
    whole = whole && (vorbis_taken(bits, 2u) == 0u);
    for (unsigned int channel = 0u; (mapping->submaps > 1u) && (channel < setup->channels); channel += 1u)
    {
        mapping->submap[channel] = (unsigned char)vorbis_taken(bits, 4u);
        whole = whole && (mapping->submap[channel] < mapping->submaps);
    }
    for (unsigned int own = 0u; own < mapping->submaps; own += 1u)
    {
        // the number of a time part, which the format has no use for
        (void)vorbis_taken(bits, 8u);
        mapping->floors[own] = (unsigned char)vorbis_taken(bits, 8u);
        mapping->residues[own] = (unsigned char)vorbis_taken(bits, 8u);
        whole = whole && (mapping->floors[own] < setup->floors) && (mapping->residues[own] < setup->residues);
    }
    return (whole && (bits->at <= bits->end)) ? OGG_READ : OGG_NOT;
}

unsigned int vorbis_setup_read(const unsigned char *packet, unsigned int bytes, VorbisSetup *setup)
{
    if (!vorbis_packet_is(packet, bytes, 5u))
    {
        return OGG_NOT;
    }
    VorbisBits bits = {.text = packet, .at = 56ULL, .end = (unsigned long long)bytes * 8ULL};
    unsigned int answer = OGG_READ;
    unsigned int most = 0u;
    setup->tables = 0ULL;
    setup->books = vorbis_taken(&bits, 8u) + 1u;
    for (unsigned int own = 0u; (answer == OGG_READ) && (own < setup->books); own += 1u)
    {
        setup->book[own] = (VorbisBook){0};
        answer = vorbis_book_read(&bits, &setup->book[own], &setup->tables);
        most = (setup->book[own].used > most) ? setup->book[own].used : most;
    }
    // the sort of the codes of a book has room after its tables
    setup->tables += (unsigned long long)most * EMBED_SIZEOF(VorbisCode);
    // the parts of the time domain are all 0
    const unsigned int times = vorbis_taken(&bits, 6u) + 1u;
    for (unsigned int own = 0u; own < times; own += 1u)
    {
        answer = (vorbis_taken(&bits, 16u) != 0u) ? OGG_NOT : answer;
    }
    setup->floors = (answer == OGG_READ) ? (vorbis_taken(&bits, 6u) + 1u) : 0u;
    for (unsigned int own = 0u; (answer == OGG_READ) && (own < setup->floors); own += 1u)
    {
        answer = vorbis_floor_read(&bits, setup, &setup->floor[own]);
    }
    setup->residues = (answer == OGG_READ) ? (vorbis_taken(&bits, 6u) + 1u) : 0u;
    for (unsigned int own = 0u; (answer == OGG_READ) && (own < setup->residues); own += 1u)
    {
        answer = vorbis_residue_read(&bits, setup, &setup->residue[own]);
    }
    setup->mappings = (answer == OGG_READ) ? (vorbis_taken(&bits, 6u) + 1u) : 0u;
    for (unsigned int own = 0u; (answer == OGG_READ) && (own < setup->mappings); own += 1u)
    {
        setup->mapping[own] = (VorbisMapping){0};
        answer = vorbis_mapping_read(&bits, setup, &setup->mapping[own]);
    }
    setup->modes = (answer == OGG_READ) ? (vorbis_taken(&bits, 6u) + 1u) : 0u;
    for (unsigned int own = 0u; own < setup->modes; own += 1u)
    {
        // one bit, then two forms that are 0, then a number of 8 bits
        setup->mode[own].is_long = (unsigned char)vorbis_taken(&bits, 1u);
        const unsigned int forms = vorbis_taken(&bits, 32u);
        setup->mode[own].mapping = (unsigned char)vorbis_taken(&bits, 8u);
        answer = ((forms != 0u) || (setup->mode[own].mapping >= setup->mappings)) ? OGG_NOT : answer;
    }
    const int framed = vorbis_taken(&bits, 1u) == 1u;
    return (framed && (bits.at <= bits.end)) ? answer : OGG_NOT;
}

// ---- the tables ----------------------------------------------------------------------------------------------------

static int vorbis_code_order(const void *left, const void *right)
{
    const unsigned int one = ((const VorbisCode *)left)->code;
    const unsigned int other = ((const VorbisCode *)right)->code;
    return (one > other) ? 1 : ((one < other) ? -1 : 0);
}

// The codes of `book`, each the first free one of its length from the low end of the tree: 1, or 0 where the tree has
// no room. `free` holds the free code at each length, with 0 for none
static int vorbis_codes_made(const VorbisBits *bits, VorbisBook *book)
{
    unsigned int free[33] = {0u};
    unsigned int made = 0u;
    VorbisLengths lengths = vorbis_lengths_begun(bits, book);
    for (unsigned int entry = 0u; entry < book->entries;)
    {
        const unsigned int run = vorbis_run_next(&lengths, book, entry);
        const unsigned int length = lengths.length;
        for (unsigned int at = 0u; (length != 0u) && (at < run); at += 1u)
        {
            unsigned int from = (made != 0u) ? length : 0u;
            while ((from > 0u) && (free[from] == 0u))
            {
                from -= 1u;
            }
            if ((made != 0u) && (from == 0u))
            {
                return 0;
            }
            // the first code is 0, which leaves a free code at each length down to its own
            const unsigned int code = free[from];
            free[from] = 0u;
            for (unsigned int level = length; level > from; level -= 1u)
            {
                free[level] = code + (1u << (32u - level));
            }
            // an entry has 24 bits, and a length has 6
            book->codes[made] = (VorbisCode){.code = code, .entry = ((entry + at) << 8u) | length};
            made += 1u;
        }
        entry += run;
    }
    return 1;
}

// the look of the first bits: for each value of VORBIS_FAST_BITS bits, the code that starts it, or VORBIS_NONE
static void vorbis_fast_made(VorbisBook *book)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = book->fast, .val = 0xff,
               .bytes = VORBIS_FAST * EMBED_SIZEOF(unsigned int));
    for (unsigned int own = 0u; own < book->used; own += 1u)
    {
        const unsigned int length = book->codes[own].entry & 255u;
        const unsigned int first = vorbis_reversed(book->codes[own].code);
        for (unsigned int look = first; (length <= VORBIS_FAST_BITS) && (look < VORBIS_FAST); look += 1u << length)
        {
            book->fast[look] = own;
        }
    }
}

// the vector of each code of `book`, in the order of the codes
static void vorbis_vectors_made(const VorbisBits *bits, VorbisBook *book)
{
    for (unsigned int own = 0u; own < book->used; own += 1u)
    {
        const unsigned int entry = book->codes[own].entry >> 8u;
        float *const vector = book->vectors + ((embed_word)own * book->dimensions);
        unsigned int rest = entry;
        float last = 0.0f;
        for (unsigned int value = 0u; value < book->dimensions; value += 1u)
        {
            // the first form takes the entry apart into digits, and the second one has a number for each value
            const unsigned long long number = (book->lookup == 1u)
                                                  ? (rest % book->numbers)
                                                  : (((unsigned long long)entry * book->dimensions) + value);
            rest = (book->lookup == 1u) ? (rest / book->numbers) : rest;
            VorbisBits at = *bits;
            at.at = book->numbers_at + (number * book->number_bits);
            const float size = (float)vorbis_taken(&at, book->number_bits);
            vector[value] = (size * book->step) + book->least + last;
            last = (book->sequence != 0u) ? vector[value] : 0.0f;
        }
    }
}

unsigned int vorbis_tables_made(const unsigned char *packet, unsigned int bytes, VorbisSetup *setup, void *room)
{
    const VorbisBits bits = {.text = packet, .end = (unsigned long long)bytes * 8ULL};
    unsigned char *at = (unsigned char *)room;
    for (unsigned int own = 0u; own < setup->books; own += 1u)
    {
        VorbisBook *const book = &setup->book[own];
        book->codes = (VorbisCode *)at;
        at += book->used * EMBED_SIZEOF(VorbisCode);
        book->fast = (unsigned int *)at;
        at += VORBIS_FAST * EMBED_SIZEOF(unsigned int);
        book->vectors = (float *)at;
        const embed_word vectors = (book->lookup != 0u) ? ((embed_word)book->used * book->dimensions) : 0u;
        // the sort works in the room after the codes, which has no table yet
        if (!vorbis_codes_made(&bits, book))
        {
            return OGG_NOT;
        }
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = book->codes, .bytes = EMBED_SIZEOF(VorbisCode),
                         .scratch = book->vectors, .count = book->used, .order = vorbis_code_order);
        vorbis_fast_made(book);
        if (book->lookup != 0u)
        {
            vorbis_vectors_made(&bits, book);
        }
        at += (vectors + (vectors & 1u)) * EMBED_SIZEOF(float);
    }
    return OGG_READ;
}
