# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#
# locale_layer: a layer of a region of the CJK font, from the stroke order pages of a site of the region. The site
# `moe` is the Ministry of Education of Taiwan, for the layer zh-TW. The site `edb` is the Education Bureau of Hong
# Kong, for the layer zh-HK.
#
# The codes step lists the ideographs of the base that the encoding of the site holds. The fetch step gets the page
# of each code. The match step holds the strokes of each page against the base pieces and gives each character a
# kind: `same`, `order`, `form` or `missing`. The pick step lists the codes of one kind.
#
# The forms come from a font of the standard forms. The render step makes its print and the spec for the capture
# step of pen_trace. The guides step gives a track in the base frame for each stroke of each form. The tracks step
# of pen_trace makes a seed from the guides, and its fit, trace, check and audit steps make the forms. The layer
# step puts the forms and the order lines into the font.
#
# The steps are `codes`, `fetch`, `match`, `pick`, `render`, `guides` and `layer`. The call is
# `python -I utils/font/locale_layer <step> ...`, and `--help` after a step gives its arguments. The tool uses the
# pen and font_file modules of pen_trace.
import argparse
import os
import sys

sys.path.insert(1, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "pen_trace"))

import codes  # noqa: E402
import edb  # noqa: E402
import guides  # noqa: E402
import layer  # noqa: E402
import match  # noqa: E402
import moe  # noqa: E402
import render  # noqa: E402

# the module, the tag of the layer and the source of each site
SITES = {
    "moe": (moe, "zh-TW", "常用國字標準字體筆順手冊"),
    "edb": (edb, "zh-HK", "香港小學學習字詞表"),
}


def main():
    # The reports hold CJK text, which the code page of a console may not hold
    sys.stdout.reconfigure(encoding="utf-8")
    parser = argparse.ArgumentParser(prog="locale_layer")
    steps = parser.add_subparsers(dest="step", required=True)
    one = steps.add_parser("codes")
    one.add_argument("site", choices=SITES)
    one.add_argument("font")
    one.add_argument("codes")
    one = steps.add_parser("fetch")
    one.add_argument("site", choices=SITES)
    one.add_argument("codes")
    one.add_argument("pages")
    one = steps.add_parser("match")
    one.add_argument("site", choices=SITES)
    one.add_argument("font")
    one.add_argument("codes")
    one.add_argument("pages")
    one.add_argument("match")
    one = steps.add_parser("pick")
    one.add_argument("match")
    one.add_argument("kind", choices=("same", "order", "form", "missing"))
    one.add_argument("codes")
    one = steps.add_parser("render")
    one.add_argument("print_font")
    one.add_argument("codes")
    one.add_argument("out")
    one.add_argument("--em", type=int, default=800)
    one = steps.add_parser("guides")
    one.add_argument("site", choices=SITES)
    one.add_argument("font")
    one.add_argument("codes")
    one.add_argument("pages")
    one.add_argument("guides")
    one = steps.add_parser("layer")
    one.add_argument("site", choices=SITES)
    one.add_argument("font")
    one.add_argument("match")
    one.add_argument("--forms", help="the traced forms, a pen file")
    one.add_argument("--tag", help="the tag of the layer, else the tag of the site")
    one.add_argument("--source", help="the source of the lines, else the source of the site")
    args = parser.parse_args()
    site, tag, source = SITES[args.site] if "site" in args else (None, None, None)
    if args.step == "codes":
        print(codes.codes(args.font, args.codes, site.ENCODING), "codes")
    elif args.step == "fetch":
        print(site.fetch(codes.codes_of(args.codes), args.pages), "pages")
    elif args.step == "match":
        print(match.match(args.font, site, args.codes, args.pages, args.match))
    elif args.step == "pick":
        found = [code for code, (kind, _) in match.kinds_of(args.match).items() if kind == args.kind]
        open(args.codes, "w", encoding="ascii", newline="\n").write("".join(code + "\n" for code in found))
        print(len(found), "codes")
    elif args.step == "render":
        print(render.render(args.print_font, args.codes, args.out, args.em), "characters")
    elif args.step == "guides":
        print(guides.guides(args.font, site, args.codes, args.pages, args.guides), "glyphs")
    elif args.step == "layer":
        print(layer.write(args.font, args.match, args.forms, args.tag or tag, args.source or source))


if __name__ == "__main__":
    main()
