# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
"""letters.py: the Latin letters and the digits, each a skeleton of strokes in font units with y up and the baseline
at 0. The heights and the advances are those of Computer Modern at an em of 1000. A form gives the ends of the stems:
serifs, the hooks of italic, none for sans, or a second thin line for double struck."""

from pen import Nib

X = 430
CAP = 683
ASC = 694
DESC = -194
DIGIT = 644
# the overshoot of a round letter past a flat height, and the reach of a serif to each side of a stem
OVER = 11
SERIF = 62
# the gap between the two lines of a double struck stroke
DOUBLE = 90
# The weights of Computer Modern Roman at an em of 1000: a straight stem, the thickest part of a curve, a serif's
# slab, and a hairline. UNIT is its unit of width, and each side of a letter keeps half a unit clear of ink
STEM = 69
CURVE = 83
SLAB = 31
HAIR = 25
UNIT = 56


class Form:
    """How the stems of a skeleton end: `serif`, `hook` for italic, `none` for sans and monospace, and `double`
    for double struck. `nib` draws the straight strokes. A serif form draws its curves with `curved`, which is as
    much heavier as CURVE is to STEM, and its serifs with `slab`."""

    def __init__(self, kind, nib):
        self.kind = kind
        self.nib = nib
        self.hair = Nib(nib.thin, nib.thin, "flat")
        roman = kind in ("serif", "hook") and nib.thick != nib.thin
        self.curved = Nib(nib.thick * CURVE / STEM, nib.thin, nib.ends) if roman else nib
        self.slab = Nib(nib.thin * SLAB / HAIR, nib.thin * SLAB / HAIR, "flat") if roman else self.hair


class Letter:
    """One skeleton drawn in a form on a drawing."""

    def __init__(self, drawing, form):
        self.d = drawing
        self.form = form
        self.stemmed = False
        # the lines, the curves and the bowls of the skeleton, which a double struck letter with no stem doubles
        self.strokes = []

    def finish(self):
        """The second line of a double struck letter that has no stem: each of its strokes again as a hairline, to
        the right of the first."""
        if self.form.kind != "double" or self.stemmed:
            return
        shift = DOUBLE
        for kind, points in self.strokes:
            moved = [value + (shift if at % 2 == 0 else 0.0) for at, value in enumerate(points)]
            if kind == "bowl":
                self.d.ellipse(moved[0], points[1], points[2], points[3], self.form.hair)
            elif kind == "line":
                self.d.line(*moved, self.form.hair)
            else:
                self.d.curve(*moved, self.form.hair)

    def stem(self, x, y0, y1, top="both", bottom="both"):
        """A stem from y0 up to y1 at x. `top` and `bottom` name the sides of each end that take a serif."""
        self.stemmed = True
        nib = self.form.nib.flat() if self.form.kind in ("serif", "double") else self.form.nib
        self.d.line(x, y0, x, y1, nib)
        if self.form.kind == "double":
            self.d.line(x + DOUBLE, y0, x + DOUBLE, y1, self.form.hair)
        for y, sides in ((y0, bottom), (y1, top)):
            self.ends(x, y, sides, y == y1)

    def ends(self, x, y, sides, top):
        if not sides:
            return
        if self.form.kind == "serif":
            left = x - SERIF if sides in ("both", "left") else x
            right = x + SERIF if sides in ("both", "right") else x
            self.d.line(left, y, right, y, self.form.slab)
        elif self.form.kind == "hook" and not top and sides in ("both", "right"):
            self.d.curve(x, y + 60, x, y + 10, x + 30, y - 4, x + 90, y + 40, self.form.nib)
        elif self.form.kind == "hook" and top and sides in ("both", "left"):
            self.d.curve(x - 70, y - 60, x - 40, y - 10, x - 10, y, x, y - 20, self.form.nib)

    def line(self, x0, y0, x1, y1):
        self.strokes.append(("line", (x0, y0, x1, y1)))
        self.d.line(x0, y0, x1, y1, self.form.nib)

    def hair(self, x0, y0, x1, y1):
        self.d.line(x0, y0, x1, y1, self.form.hair)

    def curve(self, *points):
        self.strokes.append(("curve", points))
        self.d.curve(*points, self.form.curved)

    def path(self, segments):
        self.d.path(segments, self.form.nib)

    def bowl(self, cx, cy, rx, ry):
        self.strokes.append(("bowl", (cx, cy, rx, ry)))
        self.d.ellipse(cx, cy, rx, ry, self.form.curved)

    def dot(self, x, y):
        self.d.dot(x, y, 0.62 * self.form.nib.thick)


def _capital_a(c):
    c.line(375, CAP + 6, 70, 0)
    c.line(375, CAP + 6, 680, 0)
    c.hair(190, 230, 560, 230)
    c.ends(70, 0, "both", False)
    c.ends(680, 0, "both", False)


def _capital_b(c):
    c.stem(110, 0, CAP, "left", "left")
    c.hair(110, CAP, 420, CAP)
    c.hair(110, 360, 450, 360)
    c.hair(110, 0, 450, 0)
    c.curve(420, CAP, 560, CAP, 600, 610, 600, 520)
    c.curve(600, 520, 600, 420, 540, 360, 440, 360)
    c.curve(450, 360, 580, 360, 640, 290, 640, 185)
    c.curve(640, 185, 640, 70, 560, 0, 450, 0)


def _capital_c(c):
    c.curve(650, 560, 610, 650, 520, CAP + OVER, 400, CAP + OVER)
    c.curve(400, CAP + OVER, 200, CAP + OVER, 70, 530, 70, 341)
    c.curve(70, 341, 70, 150, 200, -OVER, 400, -OVER)
    c.curve(400, -OVER, 530, -OVER, 620, 60, 660, 160)
    c.stem(650, 470, CAP, None, None)


def _capital_d(c):
    c.stem(110, 0, CAP, "left", "left")
    c.hair(110, CAP, 360, CAP)
    c.hair(110, 0, 360, 0)
    c.curve(360, CAP, 580, CAP, 690, 520, 690, 341)
    c.curve(690, 341, 690, 160, 580, 0, 360, 0)


def _capital_e(c):
    c.stem(110, 0, CAP, "left", "left")
    c.hair(110, CAP, 610, CAP)
    c.hair(110, 360, 480, 360)
    c.hair(110, 0, 630, 0)
    c.stem(610, CAP - 160, CAP, None, None)
    c.stem(630, 0, 180, None, None)
    c.stem(480, 280, 440, None, None)


def _capital_f(c):
    c.stem(110, 0, CAP, "left", "both")
    c.hair(110, CAP, 600, CAP)
    c.hair(110, 345, 470, 345)
    c.stem(600, CAP - 160, CAP, None, None)
    c.stem(470, 265, 425, None, None)


def _capital_g(c):
    c.curve(680, 560, 640, 650, 550, CAP + OVER, 420, CAP + OVER)
    c.curve(420, CAP + OVER, 210, CAP + OVER, 70, 530, 70, 341)
    c.curve(70, 341, 70, 150, 210, -OVER, 420, -OVER)
    c.curve(420, -OVER, 560, -OVER, 660, 40, 680, 80)
    c.stem(680, 0, 300, "both", None)
    c.hair(540, 300, 760, 300)
    c.stem(680, 470, CAP, None, None)


def _capital_h(c):
    c.stem(110, 0, CAP)
    c.stem(640, 0, CAP)
    c.hair(110, 370, 640, 370)


def _capital_i(c):
    c.stem(180, 0, CAP)


def _capital_j(c):
    c.stem(380, 140, CAP, "both", None)
    c.curve(380, 140, 380, 30, 320, -OVER, 240, -OVER)
    c.curve(240, -OVER, 140, -OVER, 80, 40, 80, 110)


def _capital_k(c):
    c.stem(110, 0, CAP)
    c.line(110, 250, 640, CAP)
    c.line(300, 400, 680, 0)
    c.ends(640, CAP, "both", True)
    c.ends(680, 0, "both", False)


def _capital_l(c):
    c.stem(110, 0, CAP, "both", "left")
    c.hair(110, 0, 580, 0)
    c.stem(580, 0, 190, None, None)


def _capital_m(c):
    c.stem(110, 0, CAP, "left", "both")
    c.line(110, CAP, 458, 0)
    c.line(458, 0, 806, CAP)
    c.stem(806, 0, CAP, "right", "both")


def _capital_n(c):
    c.stem(110, 0, CAP, "left", "both")
    c.line(110, CAP, 640, 0)
    c.stem(640, 0, CAP, "both", None)


def _capital_o(c):
    c.bowl(389, 341, 315, 341 + OVER)


def _capital_p(c):
    c.stem(110, 0, CAP, "left", "both")
    c.hair(110, CAP, 400, CAP)
    c.hair(110, 320, 400, 320)
    c.curve(400, CAP, 560, CAP, 620, 600, 620, 500)
    c.curve(620, 500, 620, 400, 560, 320, 400, 320)


def _capital_q(c):
    c.bowl(389, 341, 315, 341 + OVER)
    c.curve(330, 40, 420, -60, 560, -120, 700, -150)


def _capital_r(c):
    c.stem(110, 0, CAP, "left", "both")
    c.hair(110, CAP, 400, CAP)
    c.hair(110, 340, 400, 340)
    c.curve(400, CAP, 560, CAP, 620, 600, 620, 510)
    c.curve(620, 510, 620, 420, 560, 340, 400, 340)
    c.curve(400, 340, 560, 330, 570, 200, 590, 80)
    c.curve(590, 80, 600, 10, 650, -10, 720, 30)


def _capital_s(c):
    c.curve(480, 600, 440, 660, 380, CAP + OVER, 280, CAP + OVER)
    c.curve(280, CAP + OVER, 160, CAP + OVER, 80, 620, 80, 520)
    c.curve(80, 520, 80, 400, 200, 370, 290, 345)
    c.curve(290, 345, 400, 315, 490, 270, 490, 170)
    c.curve(490, 170, 490, 60, 400, -OVER, 280, -OVER)
    c.curve(280, -OVER, 170, -OVER, 90, 60, 70, 140)
    c.stem(480, 520, CAP, None, None)
    c.stem(70, 0, 170, None, None)


def _capital_t(c):
    c.stem(361, 0, CAP, None, "both")
    c.hair(60, CAP, 662, CAP)
    c.stem(60, CAP - 180, CAP, None, None)
    c.stem(662, CAP - 180, CAP, None, None)


def _capital_u(c):
    c.stem(110, 220, CAP, "both", None)
    c.curve(110, 220, 110, 70, 220, -OVER, 375, -OVER)
    c.curve(375, -OVER, 530, -OVER, 640, 70, 640, 220)
    c.stem(640, 220, CAP, "both", None)


def _capital_v(c):
    c.line(70, CAP, 375, -OVER)
    c.line(375, -OVER, 680, CAP)
    c.ends(70, CAP, "both", True)
    c.ends(680, CAP, "both", True)


def _capital_w(c):
    c.line(60, CAP, 260, -OVER)
    c.line(260, -OVER, 514, CAP)
    c.line(514, CAP, 768, -OVER)
    c.line(768, -OVER, 968, CAP)
    c.ends(60, CAP, "both", True)
    c.ends(968, CAP, "both", True)


def _capital_x(c):
    c.line(80, CAP, 670, 0)
    c.line(670, CAP, 80, 0)
    for x, y, top in ((80, CAP, True), (670, CAP, True), (80, 0, False), (670, 0, False)):
        c.ends(x, y, "both", top)


def _capital_y(c):
    c.line(70, CAP, 375, 330)
    c.line(680, CAP, 375, 330)
    c.stem(375, 0, 330, None, "both")
    c.ends(70, CAP, "both", True)
    c.ends(680, CAP, "both", True)


def _capital_z(c):
    c.hair(90, CAP, 540, CAP)
    c.line(540, CAP, 70, 0)
    c.hair(70, 0, 540, 0)
    c.stem(90, CAP - 170, CAP, None, None)
    c.stem(540, 0, 190, None, None)


def _small_a(c):
    c.curve(90, 360, 120, 410, 180, X + OVER, 250, X + OVER)
    c.curve(250, X + OVER, 360, X + OVER, 410, 370, 410, 280)
    c.stem(410, 0, 280, None, "right")
    c.curve(410, 250, 210, 240, 60, 200, 60, 110)
    c.curve(60, 110, 60, 30, 130, -OVER, 210, -OVER)
    c.curve(210, -OVER, 320, -OVER, 400, 60, 410, 130)


def _small_b(c):
    c.stem(90, 0, ASC, "left", None)
    c.bowl(305, X / 2, 215, X / 2 + OVER)


def _small_c(c):
    c.curve(400, 330, 370, 400, 310, X + OVER, 240, X + OVER)
    c.curve(240, X + OVER, 120, X + OVER, 45, 330, 45, 215)
    c.curve(45, 215, 45, 90, 130, -OVER, 250, -OVER)
    c.curve(250, -OVER, 330, -OVER, 380, 40, 405, 110)


def _small_d(c):
    c.bowl(251, X / 2, 215, X / 2 + OVER)
    c.stem(466, 0, ASC, "left", "right")


def _small_e(c):
    c.hair(50, 240, 400, 240)
    c.curve(400, 240, 400, 360, 330, X + OVER, 225, X + OVER)
    c.curve(225, X + OVER, 120, X + OVER, 45, 330, 45, 215)
    c.curve(45, 215, 45, 90, 130, -OVER, 250, -OVER)
    c.curve(250, -OVER, 330, -OVER, 380, 40, 405, 110)


def _small_f(c):
    c.stem(130, 0, 560, None, "both")
    c.curve(130, 560, 130, 660, 200, ASC + OVER, 280, ASC + OVER)
    c.curve(280, ASC + OVER, 330, ASC + OVER, 350, 670, 340, 640)
    c.hair(40, X, 280, X)


def _small_g(c):
    c.bowl(220, 290, 150, 150)
    c.curve(330, 395, 360, 430, 400, X + 10, 440, X - 10)
    c.curve(120, 160, 60, 120, 80, 60, 180, 50)
    c.curve(180, 50, 420, 50, 470, 10, 470, -80)
    c.curve(470, -80, 470, -170, 360, -205, 250, -205)
    c.curve(250, -205, 140, -205, 40, -170, 40, -100)
    c.curve(40, -100, 40, -40, 100, -10, 180, 0)


def _small_h(c):
    c.stem(90, 0, ASC, "left", "both")
    c.curve(90, 310, 130, 400, 200, X + OVER, 290, X + OVER)
    c.curve(290, X + OVER, 400, X + OVER, 460, 360, 460, 270)
    c.stem(460, 0, 270, None, "both")


def _small_i(c):
    c.stem(130, 0, X, "left", "both")
    c.dot(130, 620)


def _small_j(c):
    c.stem(190, -80, X, "left", None)
    c.curve(190, -80, 190, -160, 130, -205, 60, -205)
    c.curve(60, -205, 10, -205, -30, -180, -30, -150)
    c.dot(190, 620)


def _small_k(c):
    c.stem(90, 0, ASC, "left", "both")
    c.line(90, 140, 430, X)
    c.line(220, 250, 470, 0)
    c.ends(430, X, "both", True)
    c.ends(470, 0, "both", False)


def _small_l(c):
    c.stem(130, 0, ASC, "left", "both")


def _small_m(c):
    c.stem(90, 0, X, "left", "both")
    c.curve(90, 310, 120, 400, 180, X + OVER, 260, X + OVER)
    c.curve(260, X + OVER, 370, X + OVER, 420, 360, 420, 270)
    c.stem(420, 0, 270, None, "both")
    c.curve(420, 310, 450, 400, 510, X + OVER, 590, X + OVER)
    c.curve(590, X + OVER, 700, X + OVER, 750, 360, 750, 270)
    c.stem(750, 0, 270, None, "both")


def _small_n(c):
    c.stem(90, 0, X, "left", "both")
    c.curve(90, 310, 130, 400, 200, X + OVER, 290, X + OVER)
    c.curve(290, X + OVER, 400, X + OVER, 460, 360, 460, 270)
    c.stem(460, 0, 270, None, "both")


def _small_o(c):
    c.bowl(250, X / 2, 205, X / 2 + OVER)


def _small_p(c):
    c.stem(90, DESC, X, "left", "both")
    c.bowl(305, X / 2, 215, X / 2 + OVER)


def _small_q(c):
    c.bowl(251, X / 2, 215, X / 2 + OVER)
    c.stem(466, DESC, X, None, "both")


def _small_r(c):
    c.stem(90, 0, X, "left", "both")
    c.curve(90, 300, 120, 390, 190, X + OVER, 270, X + OVER)
    c.curve(270, X + OVER, 320, X + OVER, 350, 410, 350, 380)
    c.dot(330, 370)


def _small_s(c):
    c.curve(330, 370, 300, 410, 250, X + OVER, 190, X + OVER)
    c.curve(190, X + OVER, 110, X + OVER, 50, 380, 50, 320)
    c.curve(50, 320, 50, 250, 120, 230, 190, 215)
    c.curve(190, 215, 280, 195, 345, 170, 345, 105)
    c.curve(345, 105, 345, 30, 280, -OVER, 195, -OVER)
    c.curve(195, -OVER, 110, -OVER, 60, 30, 45, 90)


def _small_t(c):
    c.stem(150, 100, 615, None, None)
    c.curve(150, 100, 150, 20, 200, -OVER, 260, -OVER)
    c.curve(260, -OVER, 320, -OVER, 350, 30, 355, 70)
    c.hair(40, X, 330, X)


def _small_u(c):
    c.stem(90, 160, X, "left", None)
    c.curve(90, 160, 90, 50, 160, -OVER, 250, -OVER)
    c.curve(250, -OVER, 360, -OVER, 440, 70, 460, 160)
    c.stem(460, 0, X, "left", "right")


def _small_v(c):
    c.line(40, X, 264, -OVER)
    c.line(264, -OVER, 488, X)
    c.ends(40, X, "both", True)
    c.ends(488, X, "both", True)


def _small_w(c):
    c.line(30, X, 200, -OVER)
    c.line(200, -OVER, 361, X)
    c.line(361, X, 522, -OVER)
    c.line(522, -OVER, 692, X)
    c.ends(30, X, "both", True)
    c.ends(692, X, "both", True)


def _small_x(c):
    c.line(50, X, 478, 0)
    c.line(478, X, 50, 0)
    for x, y, top in ((50, X, True), (478, X, True), (50, 0, False), (478, 0, False)):
        c.ends(x, y, "both", top)


def _small_y(c):
    c.line(40, X, 264, 0)
    c.line(488, X, 230, -110)
    c.curve(230, -110, 200, -180, 160, -205, 100, -205)
    c.curve(100, -205, 60, -205, 40, -180, 50, -150)
    c.ends(40, X, "both", True)
    c.ends(488, X, "both", True)


def _small_z(c):
    c.hair(70, X, 390, X)
    c.line(390, X, 50, 0)
    c.hair(50, 0, 390, 0)
    c.stem(70, X - 120, X, None, None)
    c.stem(390, 0, 130, None, None)


def _digit_0(c):
    c.bowl(250, 322, 195, 322 + OVER)


def _digit_1(c):
    c.stem(250, 0, DIGIT, None, "both")
    c.line(250, DIGIT, 130, 560)
    c.hair(130, 0, 370, 0)


def _digit_2(c):
    c.curve(70, 500, 90, 600, 170, DIGIT + OVER, 260, DIGIT + OVER)
    c.curve(260, DIGIT + OVER, 370, DIGIT + OVER, 430, 560, 430, 470)
    c.curve(430, 470, 430, 330, 260, 220, 70, 0)
    c.hair(70, 0, 430, 0)
    c.stem(430, 0, 110, None, None)


def _digit_3(c):
    c.curve(80, 540, 110, 610, 180, DIGIT + OVER, 250, DIGIT + OVER)
    c.curve(250, DIGIT + OVER, 350, DIGIT + OVER, 410, 580, 410, 500)
    c.curve(410, 500, 410, 420, 340, 360, 230, 360)
    c.curve(230, 360, 360, 360, 440, 290, 440, 190)
    c.curve(440, 190, 440, 70, 350, -OVER, 240, -OVER)
    c.curve(240, -OVER, 140, -OVER, 70, 40, 60, 110)


def _digit_4(c):
    c.stem(350, 0, DIGIT, None, "both")
    c.line(350, DIGIT, 40, 180)
    c.hair(40, 180, 460, 180)


def _digit_5(c):
    c.hair(110, DIGIT, 410, DIGIT)
    c.line(110, DIGIT, 100, 340)
    c.curve(100, 340, 150, 380, 200, 400, 250, 400)
    c.curve(250, 400, 370, 400, 440, 320, 440, 200)
    c.curve(440, 200, 440, 70, 360, -OVER, 240, -OVER)
    c.curve(240, -OVER, 140, -OVER, 70, 40, 60, 110)


def _digit_6(c):
    c.curve(410, 590, 380, 630, 330, DIGIT + OVER, 280, DIGIT + OVER)
    c.curve(280, DIGIT + OVER, 140, DIGIT + OVER, 60, 480, 60, 300)
    c.bowl(250, 200, 190, 200 + OVER)


def _digit_7(c):
    c.hair(60, DIGIT, 440, DIGIT)
    c.curve(440, DIGIT, 300, 440, 210, 240, 200, 0)
    c.stem(60, DIGIT - 130, DIGIT, None, None)


def _digit_8(c):
    c.bowl(250, 490, 160, 154 + OVER)
    c.bowl(250, 170, 190, 170 + OVER)


def _digit_9(c):
    c.bowl(250, 444, 190, 200 + OVER)
    c.curve(440, 444, 440, 164, 360, -OVER, 220, -OVER)
    c.curve(220, -OVER, 170, -OVER, 120, 10, 90, 50)


CAPITALS = [
    (750, _capital_a), (708, _capital_b), (722, _capital_c), (764, _capital_d), (681, _capital_e), (653, _capital_f),
    (785, _capital_g), (750, _capital_h), (361, _capital_i), (514, _capital_j), (778, _capital_k), (625, _capital_l),
    (917, _capital_m), (750, _capital_n), (778, _capital_o), (681, _capital_p), (778, _capital_q), (736, _capital_r),
    (556, _capital_s), (722, _capital_t), (750, _capital_u), (750, _capital_v), (1028, _capital_w), (750, _capital_x),
    (750, _capital_y), (611, _capital_z),
]
SMALLS = [
    (500, _small_a), (556, _small_b), (444, _small_c), (556, _small_d), (444, _small_e), (306, _small_f),
    (500, _small_g), (556, _small_h), (278, _small_i), (306, _small_j), (528, _small_k), (278, _small_l),
    (833, _small_m), (556, _small_n), (500, _small_o), (556, _small_p), (528, _small_q), (392, _small_r),
    (394, _small_s), (389, _small_t), (556, _small_u), (528, _small_v), (722, _small_w), (528, _small_x),
    (528, _small_y), (444, _small_z),
]
DIGITS = [
    (500, _digit_0), (500, _digit_1), (500, _digit_2), (500, _digit_3), (500, _digit_4), (500, _digit_5),
    (500, _digit_6), (500, _digit_7), (500, _digit_8), (500, _digit_9),
]
