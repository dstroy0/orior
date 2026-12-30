#!/usr/bin/env python3
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Catalog: VIZ-x-003
#
"""Turns a table into a flat chart: lines, time series, scatter, steps or bars.

The other viewers here build a solid that you turn. This one is the ordinary two-axis chart. It is
for the readings that are honestly one dimensional. Examples are a quantity against time, one
column against another, and a run of measurements to look along and not into.

matplotlib draws these too, and draws them well. But it does not give one file that opens anywhere
with no interpreter and no install, and stays interactive once it is open. In this page, hover to
read a point, drag across to zoom, toggle a series, and switch the y axis to log. Thus this exists
beside matplotlib, and not in place of it.

Examples:

docs-check: quoting
    python examples/00_blob_viz_tools/build_chart_view.py readings.csv
    python examples/00_blob_viz_tools/build_chart_view.py readings.csv --x time --y temperature pressure
    python examples/00_blob_viz_tools/build_chart_view.py points.csv --type scatter
docs-check: end quoting

Options:

  --x NAME       the column along the bottom. The default is the first column named one of time,
                 t, x, date, step, round, index. Else it is the first column that parses as numbers.
  --y NAME...    the columns to draw. Default: every other numeric column.

  --split NAME   a column whose distinct values split the rows into separate series. Long-format
                 data usually arrives in that shape.
  --type TYPE    line, scatter, step, bar or area. Default line.
  --title TEXT   heading for the page. Default: the file's name.
  --out FILE     where to write. Default: <name>_chart.html beside the table.

Writes a self-contained page: no server, no fetch at run time, nothing to install.
"""

import csv
import io
import itertools
import os
import sys
import generate_template

HERE = os.path.dirname(os.path.abspath(__file__))
TEMPLATE = os.path.join(HERE, "chart_view_template.html")

X_NAMES = ["time", "t", "x", "date", "step", "round", "index", "n"]


KINDS = ("line", "scatter", "step", "bar", "area")


class Fault(ValueError):
    """What stops the chart, in the words that the reader gets."""


def numeric(text):
    try:
        return float(text)
    except (TypeError, ValueError):
        return None


def one(argv, name):
    """The word after the option `name`, or None where the command line does not hold it."""
    return argv[argv.index(name) + 1] if name in argv else None


def many(argv, name):
    """The words after the option `name`, up to the next option."""
    if name not in argv:
        return []
    return list(itertools.takewhile(lambda each: not each.startswith("-"), argv[argv.index(name) + 1:]))


def rows_read(source):
    if not os.path.exists(source):
        raise Fault("no such file: %s" % source)
    with io.open(source, encoding="utf-8", newline="") as handle:
        rows = list(csv.DictReader(handle))
    if not rows:
        raise Fault("%s has no rows" % source)
    return rows


def x_default(header, rows):
    """The first column with a name of X_NAMES, else the first one that parses as numbers, else None."""
    for name in X_NAMES:
        match = [each for each in header if each.lower() == name]
        if match:
            return match[0]
    for name in header:
        if all(numeric(row.get(name)) is not None for row in rows[:64]):
            return name
    return None


def columns(argv, header, rows):
    """The column of x, the column that splits the rows or None, and the columns to draw."""
    x_at = one(argv, "--x")
    if x_at is None:
        x_at = x_default(header, rows)
    if x_at is None or x_at not in header:
        raise Fault("no x column: name one with --x, from %s" % ", ".join(header))
    split_at = one(argv, "--split")
    if split_at is not None and split_at not in header:
        raise Fault("no column named %s" % split_at)
    y_names = many(argv, "--y") or [name for name in header
                                    if name not in (x_at, split_at)
                                    and any(numeric(row.get(name)) is not None for row in rows[:64])]
    if not y_names:
        raise Fault("nothing numeric to draw. Name columns with --y")
    return x_at, split_at, y_names


def label_of(row, name, split_at, y_names):
    """The name of the series that the column `name` of `row` goes to."""
    if not split_at:
        return name
    key = row.get(split_at, "")
    return key if len(y_names) == 1 else (key + " " + name)


def series_read(rows, x_at, split_at, y_names):
    """The series with a point or more, each in order of x, and the count of the rows that gave none.

    This drops a row whose x does not parse, and never draws it at zero. An unparsed label on the
    bottom axis would put a point where it does not belong. That is worse than its omission.
    """
    dropped = 0
    groups = {}
    for row in rows:
        x = numeric(row.get(x_at))
        if x is None:
            dropped += 1
            continue
        for name in y_names:
            y = numeric(row.get(name))
            if y is not None:
                groups.setdefault(label_of(row, name, split_at, y_names), []).append((x, y))
    order = sorted(groups) if split_at else [name for name in y_names if name in groups]
    # This puts the points in order of x. A line in file order sweeps back across the chart wherever
    # the rows are not already sorted. That reads as a diagonal through the data, which the data does
    # not hold. Scatter would not care, but one file draws the same series both ways.
    series = []
    for label in order:
        together = sorted(groups[label])
        series.append({"name": label, "xs": [pair[0] for pair in together], "ys": [pair[1] for pair in together]})
    if not series:
        raise Fault("every row was dropped: check --x names a numeric column")
    return series, dropped


def page_made(argv, source, x_at, series):
    kind = one(argv, "--type") or "line"
    if kind not in KINDS:
        raise Fault("--type must be line, scatter, step, bar or area")
    payload = {
        "title": one(argv, "--title") or os.path.basename(source),
        "xLabel": x_at,
        "type": kind,
        "blurb": ("%s, %d series against %s. Hover to read the nearest point, drag across to zoom "
                  "to a range of %s, double click to go back. Series can be turned off one at a "
                  "time, and the y axis can be read on a log scale."
                  % (os.path.basename(source), len(series), x_at, x_at)),
        "series": series,
    }
    try:
        return generate_template.assemble(TEMPLATE, payload)
    except generate_template.Refused as why:
        raise Fault("%s: %s" % (os.path.basename(TEMPLATE), why)) from why


def reported(target, x_at, series, dropped):
    print("wrote %s (%.1f KB)" % (target, os.path.getsize(target) / 1024.0))
    print("  x        %s" % x_at)
    print("  series   %s" % ", ".join(each["name"] for each in series[:8])
          + ("" if len(series) <= 8 else " and %d more" % (len(series) - 8)))
    print("  points   %d" % sum(len(each["xs"]) for each in series))
    if dropped:
        print("  dropped  %d row(s) whose %s did not parse" % (dropped, x_at))


def main():
    argv = sys.argv[1:]
    if not argv or argv[0].startswith("-"):
        sys.stderr.write(__doc__)
        return 2
    source = argv[0]
    try:
        rows = rows_read(source)
        header = [name for name in rows[0].keys() if name is not None]
        x_at, split_at, y_names = columns(argv, header, rows)
        series, dropped = series_read(rows, x_at, split_at, y_names)
        page = page_made(argv, source, x_at, series)
    except Fault as why:
        sys.stderr.write("%s\n" % why)
        return 1

    target = one(argv, "--out")
    if target is None:
        target = os.path.join(os.path.dirname(os.path.abspath(source)),
                              os.path.splitext(os.path.basename(source))[0] + "_chart.html")
    with io.open(target, "w", encoding="utf-8", newline="\n") as handle:
        handle.write(page)
    reported(target, x_at, series, dropped)
    return 0


if __name__ == "__main__":
    sys.exit(main())
