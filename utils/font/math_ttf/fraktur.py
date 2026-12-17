# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
"""fraktur.py: the fraktur letters, each a skeleton of broken strokes in font units with y up and the baseline at 0. A
stroke of a small letter is a minim: a diagonal entry at the top, a straight stem, and a diagonal foot. A bowl is two
broken halves that meet at a point. A capital is a swash at its left and broken strokes. A Letter of letters.py
draws them with a form of `none`."""

from letters import ASC, CAP, DESC, X

# the width and the height of the diagonal at the top and the foot of a minim
CUT = 45


def _poly(c, *points):
    """A stroke through `points`, given as x, y pairs one after the other."""
    pairs = [(points[at], points[at + 1]) for at in range(0, len(points), 2)]
    c.path([(pairs[at], pairs[at + 1]) for at in range(len(pairs) - 1)])


def _minim(c, x, top=X, bottom=0, entry=True, foot=True):
    head = (x - CUT, top - CUT) if entry else (x, top)
    tail = (x + CUT, bottom) if foot else (x, bottom)
    _poly(c, head[0], head[1], x, top, x, bottom + (CUT if foot else 0), tail[0], tail[1])


def _bowl(c, left, right, top=X, bottom=0):
    """A broken bowl: a left half and a right half that meet at a point at the top and at the bottom."""
    mid = 0.5 * (left + right)
    _poly(c, mid, top, left, top - 2 * CUT, left, bottom + 2 * CUT, mid, bottom)
    _poly(c, mid, top, right, top - 2 * CUT, right, bottom + 2 * CUT, mid, bottom)


def _swash(c, x, top=CAP):
    """The swash at the left of a capital: a curl that falls to a stem."""
    c.curve(x - 60, top - 120, x - 80, top - 20, x + 40, top + 10, x + 80, top - 40)
    _poly(c, x + 80, top - 40, x + 40, top - 150, x + 40, 80, x - 20, 0)


def _A(c):
    _swash(c, 80)
    _poly(c, 120, 560, 330, CAP, 560, 600, 560, 60, 620, 0)
    _poly(c, 120, 300, 560, 300)


def _B(c):
    _swash(c, 80)
    _poly(c, 120, 600, 320, CAP, 460, 620, 460, 440, 380, 380)
    _poly(c, 380, 380, 520, 330, 540, 120, 420, 0, 120, 0)


def _C(c):
    _poly(c, 520, 600, 420, CAP, 200, 600, 100, 420, 100, 200, 220, 0, 420, 0, 540, 90)
    _poly(c, 200, 600, 200, 100)


def _D(c):
    _swash(c, 80)
    _poly(c, 120, 600, 380, CAP, 580, 560, 620, 300, 560, 100, 400, 0, 120, 0)


def _E(c):
    _poly(c, 520, 620, 400, CAP, 200, 620, 140, 460, 140, 200, 240, 0, 440, 0, 540, 90)
    _poly(c, 200, 620, 200, 80)
    _poly(c, 200, 360, 420, 360)


def _F(c):
    _poly(c, 100, 560, 260, CAP, 460, 620, 600, CAP)
    _poly(c, 300, 650, 300, 100, 220, -80, 120, -60)
    _poly(c, 200, 360, 460, 360)


def _G(c):
    _poly(c, 540, 600, 420, CAP, 200, 600, 100, 420, 100, 200, 220, 0, 440, 0, 560, 100, 560, 320, 420, 380)
    _poly(c, 200, 600, 200, 100)


def _H(c):
    _swash(c, 80)
    _poly(c, 120, 380, 280, 440, 480, 400, 520, 300, 520, 0, 400, -120, 280, -140)


def _I(c):
    _poly(c, 80, 560, 220, CAP, 380, 600, 500, CAP)
    _poly(c, 300, 620, 300, 100, 200, 0, 80, 40)


def _J(c):
    _poly(c, 80, 560, 220, CAP, 380, 600, 500, CAP)
    _poly(c, 300, 620, 300, 0, 200, -160, 80, -120)


def _K(c):
    _swash(c, 80)
    _poly(c, 560, CAP, 380, 560, 140, 340)
    _poly(c, 260, 440, 480, 300, 540, 60, 600, 0)


def _L(c):
    _poly(c, 220, CAP, 160, 560, 160, 120, 60, 0, 220, 40, 420, 0, 560, 60)
    _poly(c, 220, CAP, 360, 640, 420, 560)


def _M(c):
    _swash(c, 80)
    _poly(c, 120, 600, 280, CAP, 400, 620, 400, 40, 460, 0)
    _poly(c, 400, 600, 560, CAP, 680, 620, 680, 60, 760, 0)


def _N(c):
    _swash(c, 80)
    _poly(c, 120, 600, 300, CAP, 440, 620, 440, 60, 520, 0, 600, 40, 600, CAP)


def _O(c):
    _poly(c, 360, CAP, 150, 580, 100, 340, 160, 100, 360, 0, 560, 100, 620, 340, 570, 580, 360, CAP)
    _poly(c, 220, 600, 220, 120)


def _P(c):
    _poly(c, 60, 520, 160, 600, 160, -194, 100, -194, 220, -194)
    _poly(c, 160, 600, 360, CAP, 560, 600, 580, 300, 420, 200, 160, 240)


def _Q(c):
    _O(c)
    _poly(c, 360, 0, 480, -100, 640, -60)


def _R(c):
    _swash(c, 80)
    _poly(c, 120, 600, 320, CAP, 520, 620, 520, 440, 380, 360, 200, 340)
    _poly(c, 380, 360, 520, 280, 540, 60, 620, 0)


def _S(c):
    _poly(c, 500, 620, 360, CAP, 180, 620, 160, 480, 400, 330, 460, 160, 340, 0, 160, 0, 60, 80)


def _T(c):
    _poly(c, 80, 560, 240, CAP, 460, 620, 600, CAP)
    _poly(c, 340, 640, 240, 520, 240, 120, 340, 0, 480, 40)


def _U(c):
    _swash(c, 80)
    _poly(c, 120, 600, 260, CAP, 420, 620, 420, 100, 300, 0, 120, 40)
    _poly(c, 520, CAP, 520, 60, 600, 0)


def _V(c):
    _swash(c, 80)
    _poly(c, 120, 600, 260, CAP, 420, 620, 460, 300, 400, 0, 240, 0)


def _W(c):
    _swash(c, 80)
    _poly(c, 120, 600, 260, CAP, 380, 620, 400, 0)
    _poly(c, 400, 0, 560, 140, 600, 620, 720, CAP, 760, 500, 680, 0)


def _X(c):
    _poly(c, 80, 600, 220, CAP, 360, 560, 400, 100, 520, 0, 620, 60)
    _poly(c, 600, CAP, 120, 0)


def _Y(c):
    _swash(c, 80)
    _poly(c, 120, 600, 260, CAP, 420, 620, 420, 0, 300, -150, 120, -120)


def _Z(c):
    _poly(c, 80, 600, 200, CAP, 460, 640, 520, CAP, 260, 360, 440, 300, 460, 60, 300, -120, 120, -100)


def _a(c):
    _bowl(c, 60, 300)
    _minim(c, 300, entry=False)


def _b(c):
    _minim(c, 80, ASC, 0, True, False)
    _bowl(c, 80, 340)


def _c(c):
    _poly(c, 300, X - CUT, 220, X, 80, X - 2 * CUT, 80, 2 * CUT, 220, 0, 320, 2 * CUT)


def _d(c):
    _bowl(c, 60, 320)
    _poly(c, 140, ASC, 320, 520, 320, 2 * CUT, 220, 0)


def _e(c):
    _poly(c, 80, 240, 300, 330, 220, X, 80, X - 2 * CUT, 80, 2 * CUT, 220, 0, 320, 2 * CUT)


def _f(c):
    _poly(c, 340, 640, 240, ASC, 140, 640, 140, DESC + CUT, 80, DESC)
    _poly(c, 60, X, 280, X)


def _g(c):
    _bowl(c, 60, 300)
    _poly(c, 300, X, 300, -100, 180, DESC, 60, -150)


def _h(c):
    _minim(c, 80, ASC, 0, True, False)
    _poly(c, 80, 340, 220, X, 340, 340, 340, -60, 240, DESC)


def _i(c):
    _minim(c, 120)
    c.dot(110, 600)


def _j(c):
    _poly(c, 100 - CUT, X - CUT, 140, X, 140, -100, 40, DESC)
    c.dot(130, 600)


def _k(c):
    _minim(c, 80, ASC, 0, True, False)
    _poly(c, 80, 260, 260, X, 340, 340, 200, 240, 340, 60, 400, 0)


def _l(c):
    _minim(c, 120, ASC)


def _m(c):
    _minim(c, 80, X, 0, True, False)
    _poly(c, 80, 340, 210, X, 300, 380, 300, 0)
    _poly(c, 300, 340, 430, X, 520, 380, 520, CUT, 570, 0)


def _n(c):
    _minim(c, 80, X, 0, True, False)
    _poly(c, 80, 340, 220, X, 320, 380, 320, CUT, 370, 0)


def _o(c):
    _bowl(c, 60, 360)


def _p(c):
    _minim(c, 80, X, DESC, True, False)
    _bowl(c, 80, 360)


def _q(c):
    _bowl(c, 60, 320)
    _minim(c, 320, X, DESC, False, False)


def _r(c):
    _minim(c, 80, X, 0, True, False)
    _poly(c, 80, 340, 200, X, 300, 380)


def _s(c):
    _poly(c, 340, 640, 240, ASC, 140, 640, 140, 0)
    _poly(c, 140, 380, 260, 340, 140, 280)


def _t(c):
    _poly(c, 140, 600, 140, CUT, 200, 0, 280, 40)
    _poly(c, 60, X, 280, X)


def _u(c):
    _minim(c, 80, X, 0, True, False)
    _poly(c, 80, CUT, 180, 0, 300, 90)
    _minim(c, 300)


def _v(c):
    _minim(c, 80, X, 0, True, False)
    _poly(c, 80, CUT, 180, 0, 320, 140, 320, X - CUT, 260, X)


def _w(c):
    _minim(c, 80, X, 0, True, False)
    _poly(c, 80, CUT, 160, 0, 280, 90, 280, X - CUT)
    _poly(c, 280, CUT, 360, 0, 500, 140, 500, X - CUT, 440, X)


def _x(c):
    _poly(c, 40, X - CUT, 120, X, 280, 0, 360, CUT)
    _poly(c, 340, X, 60, 0)


def _y(c):
    _minim(c, 80, X, 0, True, False)
    _poly(c, 80, CUT, 180, 0, 300, 90)
    _poly(c, 300, X, 300, -100, 180, DESC, 60, -150)


def _z(c):
    _poly(c, 60, X - CUT, 160, X, 320, X - CUT, 180, 200, 300, 140, 320, 0, 220, -120, 80, -100)


CAPITALS = [
    (722, _A), (720, _B), (627, _C), (737, _D), (624, _E), (622, _F), (701, _G), (603, _H), (570, _I), (572, _J),
    (690, _K), (636, _L), (875, _M), (718, _N), (723, _O), (680, _P), (723, _Q), (719, _R), (614, _S), (642, _T),
    (673, _U), (604, _V), (873, _W), (692, _X), (566, _Y), (604, _Z),
]
SMALLS = [
    (400, _a), (412, _b), (378, _c), (397, _d), (399, _e), (306, _f), (380, _g), (395, _h), (248, _i), (232, _j),
    (403, _k), (244, _l), (632, _m), (442, _n), (437, _o), (430, _p), (405, _q), (344, _r), (381, _s), (322, _t),
    (437, _u), (418, _v), (621, _w), (439, _x), (414, _y), (365, _z),
]
