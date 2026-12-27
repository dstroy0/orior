// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pdf_fax.c: the filter CCITTFaxDecode, whose data ITU-T T.4 and T.6 give. A row is runs of white and of black in turn.
// Codes give the lengths of the runs, or the places where the row differs from the row before it. The filter keeps each
// row as the places where its color changes
#include "pdf_internal.h"

#include "../../base/arith/arith.h"

// the most columns and rows
#define FAX_SIDE 65535LL
// the codes of one color, the longest code, and the bits of the mark that ends a row
#define FAX_CODES 104u
#define FAX_LONGEST 13u
#define FAX_MARK 12u

// What a code of two rows says. A run goes on under the next one of the row before, or two lengths come. Else the
// change is beside one of the row before
#define FAX_PASS 0u
#define FAX_LENGTHS 1u
#define FAX_BESIDE 2u

// The codes of the runs in the order of their numbers for a search by halves. The number of a code is its bits after a
// first 1, thus codes of two lengths never share one. The second number is the length of the run
static const unsigned short s_white[FAX_CODES][2] = {
    {0x17u, 2u},      {0x18u, 3u},      {0x1bu, 4u},      {0x1cu, 5u},      {0x1eu, 6u},      {0x1fu, 7u},
    {0x27u, 10u},     {0x28u, 11u},     {0x32u, 128u},    {0x33u, 8u},      {0x34u, 9u},      {0x3bu, 64u},
    {0x43u, 13u},     {0x47u, 1u},      {0x48u, 12u},     {0x57u, 192u},    {0x58u, 1664u},   {0x6au, 16u},
    {0x6bu, 17u},     {0x74u, 14u},     {0x75u, 15u},     {0x83u, 22u},     {0x84u, 23u},     {0x88u, 20u},
    {0x8cu, 19u},     {0x93u, 26u},     {0x97u, 21u},     {0x98u, 28u},     {0xa4u, 27u},     {0xa7u, 18u},
    {0xa8u, 24u},     {0xabu, 25u},     {0xb7u, 256u},    {0x102u, 29u},    {0x103u, 30u},    {0x104u, 45u},
    {0x105u, 46u},    {0x10au, 47u},    {0x10bu, 48u},    {0x112u, 33u},    {0x113u, 34u},    {0x114u, 35u},
    {0x115u, 36u},    {0x116u, 37u},    {0x117u, 38u},    {0x11au, 31u},    {0x11bu, 32u},    {0x124u, 53u},
    {0x125u, 54u},    {0x128u, 39u},    {0x129u, 40u},    {0x12au, 41u},    {0x12bu, 42u},    {0x12cu, 43u},
    {0x12du, 44u},    {0x132u, 61u},    {0x133u, 62u},    {0x134u, 63u},    {0x135u, 0u},     {0x136u, 320u},
    {0x137u, 384u},   {0x14au, 59u},    {0x14bu, 60u},    {0x152u, 49u},    {0x153u, 50u},    {0x154u, 51u},
    {0x155u, 52u},    {0x158u, 55u},    {0x159u, 56u},    {0x15au, 57u},    {0x15bu, 58u},    {0x164u, 448u},
    {0x165u, 512u},   {0x167u, 640u},   {0x168u, 576u},   {0x298u, 1472u},  {0x299u, 1536u},  {0x29au, 1600u},
    {0x29bu, 1728u},  {0x2ccu, 704u},   {0x2cdu, 768u},   {0x2d2u, 832u},   {0x2d3u, 896u},   {0x2d4u, 960u},
    {0x2d5u, 1024u},  {0x2d6u, 1088u},  {0x2d7u, 1152u},  {0x2d8u, 1216u},  {0x2d9u, 1280u},  {0x2dau, 1344u},
    {0x2dbu, 1408u},  {0x808u, 1792u},  {0x80cu, 1856u},  {0x80du, 1920u},  {0x1012u, 1984u}, {0x1013u, 2048u},
    {0x1014u, 2112u}, {0x1015u, 2176u}, {0x1016u, 2240u}, {0x1017u, 2304u}, {0x101cu, 2368u}, {0x101du, 2432u},
    {0x101eu, 2496u}, {0x101fu, 2560u}};
static const unsigned short s_black[FAX_CODES][2] = {
    {0x6u, 3u},       {0x7u, 2u},       {0xau, 1u},       {0xbu, 4u},       {0x12u, 6u},      {0x13u, 5u},
    {0x23u, 7u},      {0x44u, 9u},      {0x45u, 8u},      {0x84u, 10u},     {0x85u, 11u},     {0x87u, 12u},
    {0x104u, 13u},    {0x107u, 14u},    {0x218u, 15u},    {0x408u, 18u},    {0x40fu, 64u},    {0x417u, 16u},
    {0x418u, 17u},    {0x437u, 0u},     {0x808u, 1792u},  {0x80cu, 1856u},  {0x80du, 1920u},  {0x817u, 24u},
    {0x818u, 25u},    {0x828u, 23u},    {0x837u, 22u},    {0x867u, 19u},    {0x868u, 20u},    {0x86cu, 21u},
    {0x1012u, 1984u}, {0x1013u, 2048u}, {0x1014u, 2112u}, {0x1015u, 2176u}, {0x1016u, 2240u}, {0x1017u, 2304u},
    {0x101cu, 2368u}, {0x101du, 2432u}, {0x101eu, 2496u}, {0x101fu, 2560u}, {0x1024u, 52u},   {0x1027u, 55u},
    {0x1028u, 56u},   {0x102bu, 59u},   {0x102cu, 60u},   {0x1033u, 320u},  {0x1034u, 384u},  {0x1035u, 448u},
    {0x1037u, 53u},   {0x1038u, 54u},   {0x1052u, 50u},   {0x1053u, 51u},   {0x1054u, 44u},   {0x1055u, 45u},
    {0x1056u, 46u},   {0x1057u, 47u},   {0x1058u, 57u},   {0x1059u, 58u},   {0x105au, 61u},   {0x105bu, 256u},
    {0x1064u, 48u},   {0x1065u, 49u},   {0x1066u, 62u},   {0x1067u, 63u},   {0x1068u, 30u},   {0x1069u, 31u},
    {0x106au, 32u},   {0x106bu, 33u},   {0x106cu, 40u},   {0x106du, 41u},   {0x10c8u, 128u},  {0x10c9u, 192u},
    {0x10cau, 26u},   {0x10cbu, 27u},   {0x10ccu, 28u},   {0x10cdu, 29u},   {0x10d2u, 34u},   {0x10d3u, 35u},
    {0x10d4u, 36u},   {0x10d5u, 37u},   {0x10d6u, 38u},   {0x10d7u, 39u},   {0x10dau, 42u},   {0x10dbu, 43u},
    {0x204au, 640u},  {0x204bu, 704u},  {0x204cu, 768u},  {0x204du, 832u},  {0x2052u, 1280u}, {0x2053u, 1344u},
    {0x2054u, 1408u}, {0x2055u, 1472u}, {0x205au, 1536u}, {0x205bu, 1600u}, {0x2064u, 1664u}, {0x2065u, 1728u},
    {0x206cu, 512u},  {0x206du, 576u},  {0x2072u, 896u},  {0x2073u, 960u},  {0x2074u, 1024u}, {0x2075u, 1088u},
    {0x2076u, 1152u}, {0x2077u, 1216u}};

// The read of the data: its bits and the place now. Then the count of columns, and the changes of the row before and of
// this row. `count` counts those of this row, and after the last one of a row each place is the count of columns
typedef struct
{
    const unsigned char *bytes;
    unsigned long long bits;
    unsigned long long at;
    unsigned int columns;
    unsigned int *before;
    unsigned int *now;
    unsigned int count;
} FaxRead;

// the next `count` bits as a number, at most 24 of them, with zeros past the end
static unsigned int fax_ahead(const FaxRead *read, unsigned int count)
{
    unsigned int value = 0u;
    for (unsigned int bit = 0u; bit < count; bit += 1u)
    {
        const unsigned long long at = read->at + bit;
        // the mask keeps one bit
        const unsigned int one =
            (at < read->bits) ? (read->bytes[at >> 3u] >> (7u - (unsigned int)(at & 7ULL))) & 1u : 0u;
        value = (value << 1u) | one;
    }
    return value;
}

// The length of the next run of white, or of black where `dark` is 1, into `length`. A run past 63 has codes for its
// sixty-fours first. 1, or 0 where the bits are no code
static int run_read(FaxRead *read, int dark, unsigned int *length)
{
    const unsigned short (*const codes)[2] = dark ? s_black : s_white;
    unsigned int whole = 0u;
    for (;;)
    {
        const unsigned int ahead = fax_ahead(read, FAX_LONGEST);
        unsigned int run = 0u;
        unsigned int found = 0u;
        for (unsigned int bits = 2u; (found == 0u) && (bits <= FAX_LONGEST); bits += 1u)
        {
            const unsigned int number = (1u << bits) | (ahead >> (FAX_LONGEST - bits));
            unsigned int low = 0u;
            unsigned int high = FAX_CODES;
            while (low < high)
            {
                const unsigned int middle = low + ((high - low) / 2u);
                if (codes[middle][0] < number)
                {
                    low = middle + 1u;
                }
                else
                {
                    high = middle;
                }
            }
            if ((low < FAX_CODES) && (codes[low][0] == number))
            {
                found = bits;
                run = codes[low][1];
            }
        }
        whole += run;
        if ((found == 0u) || (whole > read->columns))
        {
            return 0;
        }
        read->at += found;
        if (run < 64u)
        {
            *length = whole;
            return 1;
        }
    }
}

// The change of this row at `place` kept. The cell of a row has room for one change for each column and four more
static int change_put(FaxRead *read, unsigned int place)
{
    if ((place > read->columns) || (read->count > read->columns))
    {
        return 0;
    }
    read->now[read->count] = place;
    read->count += 1u;
    return 1;
}

// a row that its lengths alone give. 1, or 0 where it does not read
static int row_of_lengths(FaxRead *read)
{
    unsigned int place = 0u;
    for (int dark = 0; place < read->columns; dark = !dark)
    {
        unsigned int length = 0u;
        if (!run_read(read, dark, &length) || !change_put(read, place + length))
        {
            return 0;
        }
        place += length;
    }
    return 1;
}

// The next code of two rows: what it says, and for a change beside another its distance into `apart`. The result is
// FAX_BESIDE + 1 for bits that are no such code
static unsigned int mode_read(FaxRead *read, int *apart)
{
    // each code as its number after a first 1, with its count of bits, what it says and its distance
    static const struct
    {
        unsigned int number;
        unsigned int bits;
        unsigned int mode;
        int apart;
    } s_modes[9] = {{0x3u, 1u, FAX_BESIDE, 0},   {0xbu, 3u, FAX_BESIDE, 1},  {0xau, 3u, FAX_BESIDE, -1},
                    {0x9u, 3u, FAX_LENGTHS, 0},  {0x11u, 4u, FAX_PASS, 0},   {0x43u, 6u, FAX_BESIDE, 2},
                    {0x42u, 6u, FAX_BESIDE, -2}, {0x83u, 7u, FAX_BESIDE, 3}, {0x82u, 7u, FAX_BESIDE, -3}};
    for (unsigned int one = 0u; one < 9u; one += 1u)
    {
        if (((1u << s_modes[one].bits) | fax_ahead(read, s_modes[one].bits)) == s_modes[one].number)
        {
            read->at += s_modes[one].bits;
            *apart = s_modes[one].apart;
            return s_modes[one].mode;
        }
    }
    return FAX_BESIDE + 1u;
}

// a row that its codes give against the row before it. 1, or 0 where it does not read
static int row_of_changes(FaxRead *read)
{
    unsigned int place = 0u;
    unsigned int near = 0u;
    int begun = 0;
    int dark = 0;
    while (place < read->columns)
    {
        // The next change of the row before past the place, to the color that this row does not have now. The changes
        // to black have the even places of their list. A change at the first column counts for the start of a row
        near = (near > 2u) ? near - 2u : 0u;
        near += ((near & 1u) != (unsigned int)dark) ? 1u : 0u;
        while ((read->before[near] < read->columns) &&
               (begun ? (read->before[near] <= place) : (read->before[near] < place)))
        {
            near += 2u;
        }
        int apart = 0;
        const unsigned int mode = mode_read(read, &apart);
        if (mode == FAX_PASS)
        {
            place = read->before[near + 1u];
        }
        else if (mode == FAX_LENGTHS)
        {
            unsigned int first = 0u;
            unsigned int second = 0u;
            if (!run_read(read, dark, &first) || !run_read(read, !dark, &second) || !change_put(read, place + first) ||
                !change_put(read, place + first + second))
            {
                return 0;
            }
            place += first + second;
        }
        else if (mode == FAX_BESIDE)
        {
            // a place is at most 65535, far inside an int
            const int changed = (int)read->before[near] + apart;
            if ((changed < (int)place) || !change_put(read, (unsigned int)changed))
            {
                return 0;
            }
            place = (unsigned int)changed;
            dark = !dark;
        }
        else
        {
            return 0;
        }
        begun = 1;
    }
    return 1;
}

// the mark that ends a row passed, with the zeros before it. 1 where there was one
static int mark_passed(FaxRead *read)
{
    unsigned long long at = read->at;
    while ((at < read->bits) && ((read->bytes[at >> 3u] & (0x80u >> (unsigned int)(at & 7ULL))) == 0u))
    {
        // a byte of zeros passes whole
        at += (((at & 7ULL) == 0ULL) && (read->bytes[at >> 3u] == 0u)) ? 8ULL : 1ULL;
    }
    if ((at >= read->bits) || ((at - read->at) < (FAX_MARK - 1u)))
    {
        return 0;
    }
    read->at = at + 1ULL;
    return 1;
}

// the bits of `row` from `from` to before `to` turned
static void bits_turned(unsigned char *row, unsigned int from, unsigned int to)
{
    unsigned int at = from;
    while (at < to)
    {
        if (((at & 7u) == 0u) && ((to - at) >= 8u))
        {
            // each byte between the two ends turns whole, and it has one color before
            memor.set(&(MemoriaCfg){.dst = row + (at >> 3u), .val = row[at >> 3u] ^ 0xffu, .bytes = (to - at) >> 3u});
            at += (to - at) & ~7u;
            continue;
        }
        row[at >> 3u] ^= (unsigned char)(0x80u >> (at & 7u));
        at += 1u;
    }
}

const unsigned char *pdf_fax(PdfDocument *document, PdfValue options, const unsigned char *bytes,
                             unsigned long long size, unsigned long long *out_size)
{
    const long long form = pdf_whole(pdf_key(document, options, "K"), 0LL);
    const long long columns = pdf_whole(pdf_key(document, options, "Columns"), 1728LL);
    const long long rows = pdf_whole(pdf_key(document, options, "Rows"), 0LL);
    const int aligned = pdf_worded(pdf_key(document, options, "EncodedByteAlign"), "true");
    const int turned = pdf_worded(pdf_key(document, options, "BlackIs1"), "true");
    if ((columns < 1LL) || (columns > FAX_SIDE) || (rows < 0LL) || (rows > FAX_SIDE))
    {
        return EMBED_NULL;
    }
    // the bounds keep the count inside an unsigned int
    FaxRead read = {.bytes = bytes, .bits = size * 8ULL, .columns = (unsigned int)columns};
    const unsigned long long room = (unsigned long long)columns + 4ULL;
    const unsigned long long stride = ((unsigned long long)columns + 7ULL) / 8ULL;
    const unsigned long long most = (rows != 0LL) ? (unsigned long long)rows : (unsigned long long)FAX_SIDE;
    unsigned int *const changes = pdf_taken(document, 2ULL * room * EMBED_SIZEOF(unsigned int));
    unsigned char *out = EMBED_NULL;
    unsigned long long made = 0ULL;
    // the first pass counts the rows, and the second one puts them into a cell of that count
    for (unsigned int pass = 0u; (changes != EMBED_NULL) && (pass < 2u); pass += 1u)
    {
        if (pass == 1u)
        {
            out = pdf_taken(document, made * stride);
            if (out == EMBED_NULL)
            {
                return EMBED_NULL;
            }
            memor.set(&(MemoriaCfg){.dst = out, .val = turned ? 0 : 0xff, .bytes = made * stride});
        }
        const unsigned long long wanted = (pass == 0u) ? most : made;
        read.at = 0ULL;
        read.before = changes;
        read.now = changes + room;
        // the row before the first one is white
        for (unsigned long long one = 0ULL; one < room; one += 1ULL)
        {
            read.before[one] = read.columns;
        }
        unsigned long long row = 0ULL;
        while ((row < wanted) && (read.at < read.bits))
        {
            const int marked = (form >= 0LL) && mark_passed(&read);
            read.at = (aligned && !marked) ? ((read.at + 7ULL) & ~7ULL) : read.at;
            // in the mixed form, a bit says whether the lengths alone give the row
            const int alone = (form == 0LL) || ((form > 0LL) && (fax_ahead(&read, 1u) == 1u));
            read.at += (form > 0LL) ? 1ULL : 0ULL;
            read.count = 0u;
            if (!(alone ? row_of_lengths(&read) : row_of_changes(&read)))
            {
                break;
            }
            for (unsigned long long one = read.count; one < room; one += 1ULL)
            {
                read.now[one] = read.columns;
            }
            for (unsigned int one = 0u; (out != EMBED_NULL) && (one < read.count); one += 2u)
            {
                bits_turned(out + (row * stride), read.now[one], read.now[one + 1u]);
            }
            unsigned int *const last = read.before;
            read.before = read.now;
            read.now = last;
            row += 1ULL;
        }
        made = row;
    }
    *out_size = (out != EMBED_NULL) ? made * stride : 0ULL;
    return out;
}
