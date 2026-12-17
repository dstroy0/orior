// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// bus_enum_check.c: the classify probe and the width probe over memory the test owns, the enumeration region found in a
// run of types, and the classify walk driven over a span of addresses in probes the interface can lose.
//
//     bus_enum_check <classify_walk>, run inside a run whose records the walk passes its lines to
//
// The region finder is put runs of types a walk would have read. Given the classify_walk program the walk runs too,
// over low addresses nothing maps, where every address ends its probe and the region is none.
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../src/cu/transpiler/lstar/protocol/query/bus_enum_walk.h"

static unsigned int s_checks = 0u;
static unsigned int s_failed = 0u;

static void check_that(int passed, const char *what)
{
    s_checks += 1u;
    if (passed == 0)
    {
        s_failed += 1u;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  FAILED: ");
            mmgr_line_put(output_line, what);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
}

static int find(const unsigned int *types, unsigned long long count, unsigned long long *base,
                unsigned long long *stride, unsigned long long *records)
{
    *base = 0ULL;
    *stride = 0ULL;
    *records = 0ULL;
    return bus_enum_find(types, count, base, stride, records);
}

int program_main(int count_of_words, char **words)
{
    // the classify probe and the width probe over memory the test owns. It retains what the probe puts, is left as it
    // was found, and sized gives width 0, since memory gives back the ones it was put
    static volatile unsigned int owned[4] = {0x01020304u, 0u, 0xdeadbeefu, 0xffffffffu};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        const unsigned int was = owned[at];
        unsigned int read_back = 0u;
        const unsigned int type = host_address_probe((unsigned long long)(unsigned long long *)&owned[at], &read_back);
        check_that(type == HOST_RETAINS, "memory the test owns retains what the probe puts");
        const unsigned int width = host_width_probe((unsigned long long)(unsigned long long *)&owned[at]);
        check_that(width == 0u, "memory sized gives width 0, since it retains the ones it was put");
        check_that(owned[at] == was, "the probe leaves memory it read as it found it");
    }

    // a clean region: records at samples 2, 6, 10, every four samples apart
    const unsigned int clean[14] = {HOST_RETAINS, HOST_RETAINS, HOST_FIXED,   HOST_LIVE,    HOST_RETAINS,
                                    HOST_RETAINS, HOST_FIXED,   HOST_LIVE,    HOST_RETAINS, HOST_RETAINS,
                                    HOST_FIXED,   HOST_LIVE,    HOST_RETAINS, HOST_RETAINS};
    unsigned long long base = 0ULL;
    unsigned long long stride = 0ULL;
    unsigned long long records = 0ULL;
    check_that(find(clean, 14ULL, &base, &stride, &records) == 1, "a region of three records is found");
    check_that((base == 2ULL) && (stride == 4ULL) && (records == 3ULL),
               "the region begins at sample 2, strides by 4, and contains 3 records");

    // an empty position at sample 10: records at 2, 6, 14; the gaps 4 and 8 leave the stride at 4
    const unsigned int gapped[18] = {HOST_RETAINS, HOST_RETAINS, HOST_FIXED,   HOST_LIVE,    HOST_RETAINS,
                                     HOST_RETAINS, HOST_FIXED,   HOST_LIVE,    HOST_RETAINS, HOST_RETAINS,
                                     HOST_NOTHING, HOST_NOTHING, HOST_RETAINS, HOST_RETAINS, HOST_FIXED,
                                     HOST_LIVE,    HOST_RETAINS, HOST_RETAINS};
    check_that(find(gapped, 18ULL, &base, &stride, &records) == 1, "a region with an empty position is found");
    check_that((base == 2ULL) && (stride == 4ULL) && (records == 3ULL),
               "an empty position leaves the stride at 4 over its three present records");

    // flat memory is no region
    const unsigned int flat[6] = {HOST_RETAINS, HOST_RETAINS, HOST_RETAINS, HOST_RETAINS, HOST_RETAINS, HOST_RETAINS};
    check_that(find(flat, 6ULL, &base, &stride, &records) == 0, "flat memory is no enumeration region");

    // a FIXED with no LIVE next to it is no record
    const unsigned int lonely[6] = {HOST_RETAINS, HOST_FIXED, HOST_RETAINS, HOST_RETAINS, HOST_FIXED, HOST_RETAINS};
    check_that(find(lonely, 6ULL, &base, &stride, &records) == 0,
               "a fixed identifier with no sizing register beside it is no record");

    // one record alone is no region
    const unsigned int alone[4] = {HOST_RETAINS, HOST_FIXED, HOST_LIVE, HOST_RETAINS};
    check_that(find(alone, 4ULL, &base, &stride, &records) == 0, "one record alone is no region");

    // the records read out of a region: each FIXED identifier, and each LIVE sizing register's width from its mask
    const unsigned int list_values[14] = {0u,          0u, 0x0000aa01u, 0xfffff000u, 0u,          0u, 0x0000aa02u,
                                          0xffff0000u, 0u, 0u,          0x0000aa03u, 0xffffff00u, 0u, 0u};
    BusRecord out[4] = {{0}, {0}, {0}, {0}};
    const unsigned long long listed = bus_enum_list(clean, list_values, 14ULL, out, 4ULL);
    check_that(listed == 3ULL, "three records are read out of the region");
    check_that((out[0].sample == 2ULL) && (out[0].identifier == 0x0000aa01u) && (out[0].width == 12u),
               "the first record's identifier and its sizing register's width of 12 are read");
    check_that((out[1].identifier == 0x0000aa02u) && (out[1].width == 16u), "the second record names width 16");
    check_that((out[2].identifier == 0x0000aa03u) && (out[2].width == 8u), "the third record names width 8");

    // an empty position is passed over: records at 2, 6, 14 read out as three, the position at 10 left out
    const unsigned int gap_values[18] = {0u,          0u,          0x0000bb01u, 0xfffff000u, 0u, 0u,
                                         0x0000bb02u, 0xffff0000u, 0u,          0u,          0u, 0u,
                                         0u,          0u,          0x0000bb03u, 0xfff00000u, 0u, 0u};
    BusRecord gap_out[4] = {{0}, {0}, {0}, {0}};
    const unsigned long long gap_listed = bus_enum_list(gapped, gap_values, 18ULL, gap_out, 4ULL);
    check_that(gap_listed == 3ULL, "a region with an empty position reads out its three present records");
    check_that((gap_out[2].sample == 14ULL) && (gap_out[2].identifier == 0x0000bb03u) && (gap_out[2].width == 20u),
               "the third present record sits at sample 14 with width 20");

    // room for fewer records than the region contains caps what is read out
    BusRecord two_out[2] = {{0}, {0}};
    check_that(bus_enum_list(clean, list_values, 14ULL, two_out, 2ULL) == 2ULL, "room for two caps the read at two");

    // flat memory reads out no records
    BusRecord none_out[1] = {{0}};
    check_that(bus_enum_list(flat, flat, 6ULL, none_out, 1ULL) == 0ULL, "flat memory reads out no records");

    // the classify walk driven over low addresses nothing maps: each ends its probe and reads as nothing
    if (count_of_words == 2)
    {
        static unsigned int types[4] = {0u, 0u, 0u, 0u};
        QueryWalk walk = {0};
        walk.program = words[1];
        walk.from = 0ULL;
        walk.count = 4ULL;
        walk.stride = 0x1000ULL;
        walk.limit_microseconds = 2000000ULL;
        unsigned long long walk_base = 0ULL;
        unsigned long long walk_stride = 0ULL;
        unsigned long long walk_records = 0ULL;
        EngineError error = {0};
        const int region = bus_enum_walk(&walk, types, &walk_base, &walk_stride, &walk_records, &error);
        check_that(region == 0, "low addresses nothing maps are no enumeration region");
        int all_nothing = 1;
        for (unsigned int at = 0u; at < 4u; at += 1u)
        {
            all_nothing = (types[at] == HOST_NOTHING) ? all_nothing : 0;
        }
        check_that(all_nothing == 1, "each address a probe queried there ended it and reads as nothing");
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  bus enum: ");
        mmgr_line_decimal(output_line, s_checks, 1u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, s_failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (s_failed == 0u) ? 0 : 1;
}
