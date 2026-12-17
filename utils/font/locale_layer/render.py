# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#
# The print of the forms. Each character of a font of the standard forms goes into an image of its own. The image
# has `em` pixels to the em, and the baseline is at the typo ascender of the font. The spec of the capture step of
# pen_trace gives the image of each character as a source and the whole image as its area.
import os

from fontTools.ttLib import TTFont
from PIL import Image, ImageDraw, ImageFont

import codes


def render(font_path, codes_path, out, em):
    # Write the image of each code and the spec to the folder `out`, and give the count of characters
    font = TTFont(font_path, lazy=True)
    # The typo ascender is the top of the em box. The hhea ascent of some fonts also holds the gap between lines.
    ascent = font["OS/2"].sTypoAscender / font["head"].unitsPerEm
    face = ImageFont.truetype(font_path, em)
    os.makedirs(out, exist_ok=True)
    spec = []
    for code in codes.codes_of(codes_path):
        image = Image.new("L", (em, em), 255)
        ImageDraw.Draw(image).text((0, ascent * em), chr(int(code, 16)), fill=0, font=face, anchor="ls")
        image.save(os.path.join(out, "print_%s.png" % code))
        spec.append("source s%s print_%s.png" % (code, code))
        spec.append("area uni%s s%s 0 0 %d %d" % (code, code, em, em))
    open(os.path.join(out, "spec.txt"), "w", encoding="utf-8", newline="\n").write("\n".join(spec) + "\n")
    return len(spec) // 2
