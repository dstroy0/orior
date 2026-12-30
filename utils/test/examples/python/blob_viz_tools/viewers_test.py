# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
"""The chart and the orrery of the blob viewers on small inputs. Each expected value comes from the input by hand.

    viewers_test.py FOLDER      the folder that the pages and the tables of the test go to
"""

import contextlib
import io
import itertools
import os
import sys
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = HERE
for _ in range(5):
    ROOT = os.path.dirname(ROOT)
sys.path[:0] = [os.path.dirname(HERE), os.path.join(ROOT, "examples", "00_blob_viz_tools")]

import build_chart_view as chart  # noqa: E402
import build_orrery_view as orrery  # noqa: E402
import build_pool_view as pool  # noqa: E402
from tally import Tally, main_ran  # noqa: E402

TALLY = Tally()

TABLE = ("name,Step,heat,cold,kind\n"
         "p,3,30,0.3,b\n"
         "q,1,10,0.1,a\n"
         "r,bad,99,0.9,a\n"
         "s,2,,0.2,a\n")


def chart_cases(folder):
    table = os.path.join(folder, "table.csv")
    empty = os.path.join(folder, "empty.csv")
    page = os.path.join(folder, "chart.html")
    for path, text in ((table, TABLE), (empty, "a,b\n")):
        with open(path, "w", encoding="utf-8", newline="\n") as handle:
            handle.write(text)
    base = [table, "--out", page]

    TALLY.checked("chart: no words print the help", main_ran(chart, [])[0], 2)
    refused = (
        ("no file", [os.path.join(folder, "none.csv")], "no such file: %s\n" % os.path.join(folder, "none.csv")),
        ("no rows", [empty], "%s has no rows\n" % empty),
        ("no x", base + ["--x", "nope"], "no x column: name one with --x, from name, Step, heat, cold, kind\n"),
        ("no split", base + ["--split", "nope"], "no column named nope\n"),
        ("no x that parses", base + ["--x", "name"], "every row was dropped: check --x names a numeric column\n"),
        ("no such type", base + ["--type", "pie"], "--type must be line, scatter, step, bar or area\n"),
    )
    for what, words, error in refused:
        TALLY.checked("chart: %s" % what, main_ran(chart, words), (1, "", error))

    code, out, _ = main_ran(chart, base)
    TALLY.checked("chart: exit", code, 0)
    TALLY.checked("chart: report", out.splitlines()[1:], ["  x        Step", "  series   heat, cold", "  points   5",
                                                          "  dropped  1 row(s) whose Step did not parse"])
    TALLY.true("chart: page", os.path.getsize(page) > 1000)

    rows = chart.rows_read(table)
    header = list(rows[0])
    TALLY.checked("chart: columns", chart.columns([], header, rows), ("Step", None, ["heat", "cold"]))
    TALLY.checked("chart: x with no known name", chart.x_default(["name", "cold"], rows), "cold")
    TALLY.checked("chart: x of no column", chart.x_default(["name", "kind"], rows), None)
    TALLY.checked("chart: words of an option", chart.many(["--y", "a", "b", "--x", "c"], "--y"), ["a", "b"])
    series, dropped = chart.series_read(rows, "Step", None, ["heat", "cold"])
    TALLY.checked("chart: points in order of x", series,
                  [{"name": "heat", "xs": [1.0, 3.0], "ys": [10.0, 30.0]},
                   {"name": "cold", "xs": [1.0, 2.0, 3.0], "ys": [0.1, 0.2, 0.3]}])
    TALLY.checked("chart: dropped", dropped, 1)
    series, _ = chart.series_read(rows, "Step", "kind", ["cold"])
    TALLY.checked("chart: split on one column", [(one["name"], one["ys"]) for one in series],
                  [("a", [0.1, 0.2]), ("b", [0.3])])
    series, _ = chart.series_read(rows, "Step", "kind", ["heat", "cold"])
    TALLY.checked("chart: split on two columns", [one["name"] for one in series], ["a cold", "a heat", "b cold", "b heat"])


def found_at(period, radius):
    return {"period": period, "radius": radius, "nearest": 0, "off_by": 0.0}


def orrery_cases(folder):
    page = os.path.join(folder, "orrery.html")
    small = ["--out", page, "--frames", "128", "--degrees", "16", "--bodies", "3"]
    TALLY.checked("orrery: help", main_ran(orrery, ["-h"])[0], 2)
    TALLY.checked("orrery: mode", main_ran(orrery, ["--mode", "x"]), (2, "", "--mode takes glow or shadow\n"))
    TALLY.checked("orrery: bodies", main_ran(orrery, ["--bodies", "13"]), (2, "", "--bodies sits between 1 and 12\n"))

    code, out, _ = main_ran(orrery, small)
    lines = out.splitlines()
    TALLY.checked("orrery: exit", code, 0)
    TALLY.checked("orrery: page named", os.path.abspath(lines[0]), os.path.abspath(page))
    TALLY.checked("orrery: span", lines[1], "  3 bodies, 128 steps over 8.00 turns of the slowest")
    TALLY.checked("orrery: radii", len(lines[2].split(",")), 3)
    TALLY.checked("orrery: patches", [line.split()[1] for line in lines[3:9]], ["+x", "-x", "+y", "-y", "+z", "-z"])
    TALLY.true("orrery: page", os.path.getsize(page) > 1000)

    # One period on all three axes, with the two poles of x as one axis, and one period on one axis alone
    watched = [{"name": "+x", "found": [found_at(1.0, 1.0), found_at(3.0, 2.0)]},
               {"name": "-x", "found": [found_at(1.02, 1.01)]},
               {"name": "+y", "found": [found_at(1.05, 1.02)]},
               {"name": "+z", "found": [found_at(0.95, 0.99)]}]
    merged = orrery.together_found(watched)
    TALLY.checked("orrery: merged", [(one["period"], one["agree"], one["patches"], one["axes"]) for one in merged],
                  [(1.0, 3, ["+x", "-x", "+y", "+z"], ["x", "y", "z"]), (3.0, 1, ["+x"], ["x"])])
    out = io.StringIO()
    with contextlib.redirect_stdout(out):
        orrery.found_reported([{"radius": 1.03}, {"radius": 5.0}], merged)
    TALLY.checked("orrery: found", out.getvalue().splitlines(),
                  ["  seen on 3 of 3 axes: 1.000", "  seen on 1 of 3 axes: 2.000?",
                   "  of 2 bodies built, 1 recovered on all three axes, with 0 that match nothing"])


# The CRC-32 of the text of the pages of every input of pool_cases, one after the other
POOL_PAGES = 1704167178


def pool_cases():
    device = {"name": "card", "temperature.gpu": "40", "power.draw": "9 W", "utilization.gpu": "3 %", "clocks.sm": "1",
              "fan.speed": "0", "memory.used": "1", "memory.total": "2"}
    total = {"hashes": 5.0e15, "seconds": 7200.0, "accepted": 9, "submitted": 10, "rejected": 1, "runs": 2}
    chain = {"height": 9, "count": 3, "difficulty": 1.2e14, "zeros": 78, "expected": 5e23, "target": 1 << 178,
             "network": 9e20}
    devices = (None, device, dict(device, **{"utilization.gpu": "90 %"}), dict(device, **{"utilization.gpu": "N/A"}))
    totals = (None, total, dict(total, accepted=0), dict(total, seconds=0.0), dict(total, submitted=0))
    pools = (None, {"difficulty": 1000.0, "workers": 4, "worker": "w"},
             {"difficulty": 129348.0, "workers": None, "worker": "w"}, {"difficulty": None, "workers": None, "worker": None})
    lives = (None, {"live": True, "age": 3.0}, {"live": False, "age": None}, {"live": False, "age": 9000.0, "why": "a<b"})
    crc = 0
    for each in itertools.product(devices, totals, ([], [1.0, 2.0, 5.0]), (None, chain), pools, lives):
        crc = zlib.crc32(pool.render(*each).encode("utf-8"), crc)
    TALLY.checked("pool: every page", crc, POOL_PAGES)
    page = pool.render(None, None, [], None)
    TALLY.checked("pool: absent cells", page.count(">absent<"), 5)
    TALLY.true("pool: no banner", ("NOT MINING" not in page) and (">MINING" not in page))
    TALLY.true("pool: the warning of a card at rest", "Utilization is under five percent" in pool.render(device, None, [], None))
    page = pool.render(device, total, [], chain, pools[1], lives[3])
    TALLY.true("pool: the word of the miner is escaped", "a&lt;b" in page)
    TALLY.true("pool: shares", "4.50 / hour" in page)
    TALLY.true("pool: an easier target", "were won under an easier target" in page)
    page = pool.render(None, dict(total, hashes=0.0), [], chain)
    TALLY.true("pool: shares with no hashes", "share win rate" in page)


def main():
    folder = sys.argv[1]
    os.makedirs(folder, exist_ok=True)
    chart_cases(folder)
    orrery_cases(folder)
    pool_cases()
    print("  viewers test: %d checks, %d failed" % (TALLY.checks, TALLY.failures))
    return 1 if TALLY.failures else 0


if __name__ == "__main__":
    raise SystemExit(main())
