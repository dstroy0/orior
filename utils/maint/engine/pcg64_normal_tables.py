# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
"""Writes the tables of the normal draws of includes/compute/instrument/pcg64, by the method of Marsaglia and Tsang
(2000) with 256 layers.

    python -I utils/maint/engine/pcg64_normal_tables.py [--out PATH]

Every layer under the normal curve has one area, and the last one has the tail in it. The edges come from the last one
up to the top of the curve, at 50 digits. A bisection finds the edge of the last layer that closes the layers there.
Each value of a table rounds one time.

A layer has three values. `scale` takes a whole number of 52 bits to a place in the layer. `inside` is the number below
which each place is under the curve. `height` is the curve at the edge.

The script stops before it writes anything where the layers do not close."""

import decimal
import os
import sys

TOP = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
OUT = os.path.join(TOP, "includes", "compute", "instrument", "pcg64", "pcg64_normal_tables.h")
LAYERS = 256
decimal.getcontext().prec = 50
WHOLE = decimal.Decimal(2) ** 52
# the last edge is between these two
EDGES = (decimal.Decimal("3.6"), decimal.Decimal("3.7"))
CLOSED = decimal.Decimal("1e-40")


def height(edge):
    """The normal curve at an edge, with 1 at its top."""
    return (-(edge * edge) / 2).exp()


def tail(edge):
    """The area under the curve past an edge, by the continued fraction of Laplace."""
    part = decimal.Decimal(0)
    for step in range(400, 0, -1):
        part = step / (edge + part)
    return height(edge) / (edge + part)


def edges_from(last):
    """The edges from the last one up, the area of a layer, and how far the top of the first one is from 1. That is
    above 0 where the layers reach the top too soon."""
    area = (last * height(last)) + tail(last)
    edges = [last]
    while len(edges) < LAYERS - 1:
        top = (area / edges[-1]) + height(edges[-1])
        if top >= 1:
            return edges, area, top - 1
        edges.append((-2 * top.ln()).sqrt())
    return edges, area, (area / edges[-1]) + height(edges[-1]) - 1


def layers():
    """(scale, inside, height) of each layer, the first one with the tail in it, and the last edge."""
    low, high = EDGES
    while high - low > CLOSED:
        middle = (low + high) / 2
        # a last edge further out makes each layer thinner
        if edges_from(middle)[2] > 0:
            low = middle
        else:
            high = middle
    edges, area, apart = edges_from(low)
    if len(edges) != LAYERS - 1 or abs(apart) > decimal.Decimal("1e-30"):
        sys.exit("stopped: %d layers do not close at the top, by %.3e" % (len(edges), apart))
    last = edges[0]
    rows = [(area / height(last) / WHOLE, last * height(last) / area * WHOLE, decimal.Decimal(1))]
    for at in range(1, LAYERS):
        edge = edges[LAYERS - 1 - at]
        above = edges[LAYERS - at] if at > 1 else decimal.Decimal(0)
        rows.append((edge / WHOLE, above / edge * WHOLE, height(edge)))
    return rows, last


def main():
    out = OUT
    if len(sys.argv) == 3 and sys.argv[1] == "--out":
        out = sys.argv[2]
    elif len(sys.argv) != 1:
        sys.exit("stopped: no such arguments: %s" % " ".join(sys.argv[1:]))
    rows, last = layers()
    lines = [
        "// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>",
        "// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational",
        "// pcg64_normal_tables.h: the layers under the normal curve, by the method of Marsaglia and Tsang (2000).",
        "// utils/maint/engine/pcg64_normal_tables.py writes this file. Do not edit it by hand",
        "#ifndef PCG64_NORMAL_TABLES_H",
        "#define PCG64_NORMAL_TABLES_H",
        '#include "embed_types.h"',
        "",
        "// The edge of the last layer. A whole number of 52 bits below `inside` is under the curve, and `scale` takes",
        "// it to its place. `height` is the curve at the edge of the layer",
        "#define PCG64_NORMAL_EDGE %r" % float(last),
        "typedef struct",
        "{",
        "    double scale;",
        "    embed_u64 inside;",
        "    double height;",
        "} Pcg64NormalLayer;",
        "",
        "#define PCG64_NORMAL_LAYERS %du" % LAYERS,
        "static const Pcg64NormalLayer s_pcg64_normal_layers[PCG64_NORMAL_LAYERS] = {",
    ]
    lines += ["    {%s, 0x%013XULL, %s}," % (float(scale).hex(), int(inside), float(top).hex())
              for scale, inside, top in rows]
    lines += ["};", "", "#endif", ""]
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with open(out, "w", encoding="utf-8", newline="\n") as handle:
        handle.write("\n".join(lines))
    print("  %d layers in %s" % (len(rows), out))
    return 0


if __name__ == "__main__":
    sys.exit(main())
