# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#
# pen_trace: glyphs for a font from the print of a page. The capture cuts the em box of each glyph from a PDF or an
# image. The fit brings the pieces of a seed onto the printed centerlines and takes their widths. The trace gives
# each piece the outline of its printed ink in lines and cubics. The check holds the outlines against the print.
# The merge puts the glyphs into a font, in its base or as forms of a layer.
#
# The tracks step makes a seed from the tracks of the strokes of each glyph and the printed centerline.
#
# The pen step holds each glyph to its print as the pen draws it, with no outline. It moves the points of each piece
# and changes its widths and its tip. With --seeds, it also fits each glyph from its seed, and the better fit stays.
#
# The share step makes each glyph of a set of drafts use one component for each part, so that the font holds a part
# once. The placed step fits a font whose glyphs use their parts: the place of each use, then the pieces of each
# component against the prints of its users at once, then the pieces of each glyph's own.
#
# The audit finds orders that do not fit their glyphs, spurs, pieces against the way of the brush, and pieces off
# their print. The medians step holds the base order to a file of stroke medians. The gaps step finds joins of pieces
# that do not meet. The cut, the sweeps, the trim, the swap, the replace and the edit repair a font in place. The view draws glyphs with their pieces and strokes numbered
# for a review. Its grid gives the points of the frame of each glyph for an edit.
#
# The steps are `capture`, `seed`, `tracks`, `fit`, `trace`, `check`, `run`, `pen`, `share`, `placed`, `merge`,
# `audit`, `medians`, `gaps`, `cut`, `sweeps`, `trim`, `swap`, `replace`, `edit` and `view`. The call is
# `python -I utils/font/pen_trace <step> ...`, and `--help` after a step gives its arguments.
#
# Each line of the file of an edit is `piece <glyph> <number> <kind> <points>`, `add <glyph> <kind> <points> w <a>
# <b>`, `drop <glyph> <number>` or `order <glyph> <strokes>`.
#
# The run does the capture, the fit, the trace and the check in the folder <work>: the crops in <work>/crops, then
# <work>/fitted.pen, <work>/traced.pen and <work>/check.png. Each step that works in parallel takes --procs
# processes.
import argparse
import os
import sys

import audit
import capture
import check
import fit
import font_file
import medians
import outline
import pen_fit
import pen_share
import repair
import tracks
import view


def main():
    # The reports hold CJK text, which the code page of a console may not hold
    sys.stdout.reconfigure(encoding="utf-8")
    parser = argparse.ArgumentParser(prog="pen_trace")
    parser.add_argument("--procs", type=int, default=max(1, (os.cpu_count() or 2) - 2))
    steps = parser.add_subparsers(dest="step", required=True)
    one = steps.add_parser("capture")
    one.add_argument("spec")
    one.add_argument("crops")
    one.add_argument("--grids", action="store_true")
    one = steps.add_parser("seed")
    one.add_argument("font")
    one.add_argument("seed")
    one.add_argument("glyphs", nargs="+")
    one.add_argument("--suffix", default="")
    one = steps.add_parser("fit")
    one.add_argument("seed")
    one.add_argument("crops")
    one.add_argument("fitted")
    one.add_argument("--rounds", type=int, default=3)
    one.add_argument("--placed", action="store_true", help="the seed lies on its strokes: narrow stages only")
    one = steps.add_parser("trace")
    one.add_argument("fitted")
    one.add_argument("crops")
    one.add_argument("traced")
    one = steps.add_parser("check")
    one.add_argument("traced")
    one.add_argument("crops")
    one.add_argument("sheet")
    one = steps.add_parser("run")
    one.add_argument("spec")
    one.add_argument("seed")
    one.add_argument("work")
    one.add_argument("--rounds", type=int, default=3)
    one.add_argument("--placed", action="store_true", help="the seed lies on its strokes: narrow stages only")
    one.add_argument("--grids", action="store_true")
    one = steps.add_parser("pen")
    one.add_argument("font")
    one.add_argument("crops")
    one.add_argument("fitted")
    one.add_argument("glyphs", nargs="*", help="the glyphs to fit, or none for each glyph with a crop")
    one.add_argument("--seeds", help="a file of seeds, each fitted beside its glyph of the font")
    one = steps.add_parser("placed")
    one.add_argument("font")
    one.add_argument("crops")
    one.add_argument("fitted")
    one.add_argument("--rounds", type=int, default=2)
    one = steps.add_parser("share")
    one.add_argument("font")
    one.add_argument("shared")
    one.add_argument("drafts", nargs="+", help="the files of drafts, each with char, part, stroke, kou, ri and end")
    one = steps.add_parser("merge")
    one.add_argument("font")
    one.add_argument("traced")
    one.add_argument("--layer")
    one = steps.add_parser("audit")
    one.add_argument("font")
    one.add_argument("report")
    one.add_argument("--crops", help="the folder of crops, for the ink check")
    one.add_argument("--classes", help="a file of a hex character and its class sequence to a line")
    one = steps.add_parser("medians")
    one.add_argument("font")
    one.add_argument("medians")
    one.add_argument("report")
    one.add_argument("--sheet")
    one = steps.add_parser("cut")
    one.add_argument("font")
    one = steps.add_parser("sweeps")
    one.add_argument("font")
    one = steps.add_parser("gaps")
    one.add_argument("font")
    one = steps.add_parser("trim")
    one.add_argument("font")
    one.add_argument("crops")
    one = steps.add_parser("swap")
    one.add_argument("font")
    one.add_argument("jobs", nargs="+", help="a glyph and two stroke numbers, one or more times")
    one = steps.add_parser("replace")
    one.add_argument("target")
    one.add_argument("blocks")
    one = steps.add_parser("tracks")
    one.add_argument("tracks", help="a file of glyph blocks with one track line for each stroke")
    one.add_argument("crops")
    one.add_argument("seed")
    one = steps.add_parser("edit")
    one.add_argument("font")
    one.add_argument("edits", help="a file of piece, add, drop and order lines")
    one = steps.add_parser("view")
    one.add_argument("font")
    one.add_argument("sheet")
    one.add_argument("glyphs", nargs="+")
    one.add_argument("--crops", help="the folder of crops, for the print under each glyph")
    one.add_argument("--grid", action="store_true", help="a line each 100 units of the frame of the glyph")
    one.add_argument("--plain", action="store_true", help="each glyph in black ink as the font draws it")
    args = parser.parse_args()
    if args.step == "capture":
        print(len(capture.capture(args.spec, args.crops, args.procs, args.grids)), "areas")
    elif args.step == "seed":
        print(font_file.seed(args.font, args.seed, args.glyphs, args.suffix), "components")
    elif args.step == "fit":
        print(len(fit.fit(args.seed, args.crops, args.fitted, args.rounds, args.procs, args.placed)), "glyphs")
    elif args.step == "trace":
        print(outline.trace(args.fitted, args.crops, args.traced, args.procs), "glyphs traced")
    elif args.step == "check":
        print("\n".join(check.check(args.traced, args.crops, args.sheet, args.procs)))
    elif args.step == "run":
        crops = os.path.join(args.work, "crops")
        capture.capture(args.spec, crops, args.procs, args.grids)
        fit.fit(args.seed, crops, os.path.join(args.work, "fitted.pen"), args.rounds, args.procs, args.placed)
        outline.trace(os.path.join(args.work, "fitted.pen"), crops, os.path.join(args.work, "traced.pen"), args.procs)
        print("\n".join(check.check(os.path.join(args.work, "traced.pen"), crops, os.path.join(args.work, "check.png"),
                                    args.procs)))
    elif args.step == "pen":
        print("\n".join(pen_fit.pen_fit(args.font, args.crops, args.fitted, args.procs, set(args.glyphs) or None,
                                        args.seeds)))
    elif args.step == "placed":
        print("\n".join(pen_fit.shared_fit(args.font, args.crops, args.fitted, args.procs, args.rounds)))
    elif args.step == "share":
        counts = pen_share.share(args.font, args.drafts, args.shared)
        print(" ".join("%d %s" % (n, kind) for kind, n in counts.items()))
    elif args.step == "merge":
        counts = font_file.merge(args.font, args.traced, args.layer)
        print(" ".join("%d %s" % (n, kind) for kind, n in counts.items()))
    elif args.step == "audit":
        counts = audit.audit(args.font, args.report, args.crops, args.classes, args.procs)
        print(" ".join("%d %s" % (n, kind) for kind, n in sorted(counts.items())) or "no finding")
    elif args.step == "medians":
        counts = medians.medians(args.font, args.medians, args.report, args.sheet)
        print(" ".join("%d %s" % (n, kind) for kind, n in sorted(counts.items())) or "no finding")
    elif args.step == "cut":
        print(repair.cut(args.font), "spurs cut")
    elif args.step == "sweeps":
        print(repair.sweeps(args.font), "sweeps ended with a stop")
    elif args.step == "gaps":
        report = repair.gaps(args.font)
        print("\n".join(report + ["%d gaps" % len(report)]))
    elif args.step == "trim":
        report = repair.trim(args.font, args.crops, args.procs)
        print("\n".join(report + ["%d pieces" % len(report)]))
    elif args.step == "swap":
        words = args.jobs
        if len(words) % 3:
            raise SystemExit("swap takes a glyph and two stroke numbers, one or more times")
        jobs = [(words[at], int(words[at + 1]), int(words[at + 2])) for at in range(0, len(words), 3)]
        print("\n".join(repair.swap(args.font, jobs)))
    elif args.step == "replace":
        replaced, added, dropped, unfit = repair.replace(args.target, args.blocks)
        print("\n".join(["%d replaced %d added %d components dropped" % (replaced, added, dropped)] +
                        ["the order does not fit the glyph: " + line for line in unfit]))
    elif args.step == "tracks":
        print(tracks.seed(args.tracks, args.crops, args.seed, args.procs), "glyphs")
    elif args.step == "edit":
        edits = [raw.split() for raw in open(args.edits, encoding="utf-8") if raw.split()]
        print("\n".join(repair.edit(args.font, edits)))
    else:
        print(view.view(args.font, args.sheet, args.glyphs, args.crops, args.grid, args.plain), "glyphs")


if __name__ == "__main__":
    main()
