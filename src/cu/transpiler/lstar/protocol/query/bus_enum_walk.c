// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// bus_enum_walk.c: the classify walk run over a span in probes the interface can lose, the types collected and the
// enumeration region read from them. An address that ends its probe answered nothing, and the walk goes on from the
// next address in a fresh probe.
#include "bus_enum_walk.h"
#include "../../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the types that classify_walk wrote, read into `answers`, the types, from `next` on. The return is how many it
// answered in order. A line out of order, past the addresses that it got, or not three numbers ends the read where it
// is
static unsigned long long bus_enum_walk_read(const QueryWalk *walk, const char *lines, unsigned long long next,
                                             unsigned long long given, void *answers)
{
    unsigned int *const types = (unsigned int *)answers;
    unsigned long long read = 0ULL;
    const char *at = lines;
    // The loop ends on its condition, and each early end clears its flag.
    int going = 1;
    while (going && (read < given))
    {
        const char *end = EMBED_NULL;
        const unsigned long long address =
            EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = at, .end = &end, .base = 16);
        if (end == at)
        {
            going = 0;
            continue;
        }
        at = end;
        const unsigned long type = EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = at, .end = &end, .base = 16);
        if (end == at)
        {
            going = 0;
            continue;
        }
        at = end;
        // the read-back word, read past
        EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = at, .end = &end, .base = 16);
        if (end == at)
        {
            going = 0;
            continue;
        }
        at = end;
        if (address != (walk->from + ((next + read) * walk->stride)))
        {
            going = 0;
            continue;
        }
        // a type is one of the few HostAddressType values, which an unsigned int represents
        types[next + read] = (unsigned int)type;
        read += 1ULL;
    }
    return read;
}

// the ending is the answer of the address that ended its probe, because nothing on the part drove it
static void bus_enum_walk_ended(const QueryWalk *walk, unsigned long long next, InterfaceFault fault, void *answers)
{
    (void)walk;
    (void)fault;
    ((unsigned int *)answers)[next] = HOST_NOTHING;
}

int bus_enum_walk(const QueryWalk *walk, unsigned int *types, unsigned long long *base, unsigned long long *stride_out,
                  unsigned long long *records, EngineError *error)
{
    const QueryInterfaceDriver driver = {0, bus_enum_walk_read, bus_enum_walk_ended, types};
    unsigned long long probes = 0ULL;
    if (query_interface_run(walk, &driver, &probes, error) == 0)
    {
        return -1;
    }
    return bus_enum_find(types, walk->count, base, stride_out, records);
}
