# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
"""greek.py: the Greek letters, each a skeleton as in letters.py. A capital that has the shape of a Latin one takes the
Latin skeleton. The advances are those of Computer Modern at an em of 1000. The order of each list is the order of a
Greek run of the math alphabets of Unicode."""

import letters
from letters import ASC, CAP, DESC, OVER, X


def _gamma(c):
    c.stem(110, 0, CAP, "left", "both")
    c.hair(110, CAP, 560, CAP)
    c.stem(560, CAP - 170, CAP, None, None)


def _delta(c):
    c.line(416, CAP + 6, 70, 0)
    c.line(416, CAP + 6, 763, 0)
    c.hair(70, 0, 763, 0)


def _theta(c):
    c.bowl(389, 341, 315, 341 + OVER)
    c.hair(230, 341, 548, 341)
    c.stem(230, 290, 392, None, None)
    c.stem(548, 290, 392, None, None)


def _lambda(c):
    c.line(347, CAP + 6, 70, 0)
    c.line(347, CAP + 6, 624, 0)
    c.ends(70, 0, "both", False)
    c.ends(624, 0, "both", False)


def _xi(c):
    c.hair(80, CAP, 587, CAP)
    c.hair(170, 350, 497, 350)
    c.hair(70, 0, 597, 0)
    c.stem(80, CAP - 140, CAP, None, None)
    c.stem(587, CAP - 140, CAP, None, None)
    c.stem(170, 290, 410, None, None)
    c.stem(497, 290, 410, None, None)
    c.stem(70, 0, 140, None, None)
    c.stem(597, 0, 140, None, None)


def _pi(c):
    c.stem(110, 0, CAP, None, "both")
    c.stem(640, 0, CAP, None, "both")
    c.hair(50, CAP, 700, CAP)


def _sigma(c):
    c.hair(70, CAP, 630, CAP)
    c.line(80, CAP, 380, 341)
    c.line(380, 341, 70, 0)
    c.hair(70, 0, 650, 0)
    c.stem(630, CAP - 170, CAP, None, None)
    c.stem(650, 0, 190, None, None)


def _upsilon(c):
    c.stem(389, 0, 450, None, "both")
    c.curve(389, 450, 389, 600, 300, CAP, 200, CAP)
    c.curve(200, CAP, 120, CAP, 80, 640, 80, 590)
    c.curve(389, 450, 389, 600, 478, CAP, 578, CAP)
    c.curve(578, CAP, 658, CAP, 698, 640, 698, 590)


def _phi(c):
    c.stem(361, 0, CAP, "both", "both")
    c.bowl(361, 341, 280, 200)


def _psi(c):
    c.stem(389, 0, CAP, "both", "both")
    c.curve(90, 560, 90, 380, 200, 230, 389, 230)
    c.curve(389, 230, 578, 230, 688, 380, 688, 560)
    c.ends(90, 560, "both", True)
    c.ends(688, 560, "both", True)


def _omega(c):
    c.curve(220, 0, 220, 100, 70, 200, 70, 400)
    c.curve(70, 400, 70, 580, 200, CAP + OVER, 361, CAP + OVER)
    c.curve(361, CAP + OVER, 522, CAP + OVER, 652, 580, 652, 400)
    c.curve(652, 400, 652, 200, 502, 100, 502, 0)
    c.hair(60, 0, 220, 0)
    c.hair(502, 0, 662, 0)


def _nabla(c):
    c.line(416, -6, 70, CAP)
    c.line(416, -6, 763, CAP)
    c.hair(70, CAP, 763, CAP)


def _alpha(c):
    c.bowl(250, X / 2, 200, X / 2 + OVER)
    c.curve(450, X, 470, 250, 500, 60, 540, 20)
    c.curve(540, 20, 570, -10, 610, 0, 620, 40)


def _beta(c):
    c.stem(100, DESC, 560, None, None)
    c.curve(100, 560, 100, 660, 170, ASC + OVER, 270, ASC + OVER)
    c.curve(270, ASC + OVER, 370, ASC + OVER, 430, 640, 430, 560)
    c.curve(430, 560, 430, 470, 360, 420, 260, 420)
    c.curve(260, 420, 400, 420, 480, 340, 480, 220)
    c.curve(480, 220, 480, 80, 380, -OVER, 270, -OVER)
    c.curve(270, -OVER, 190, -OVER, 130, 30, 100, 90)


def _gamma_small(c):
    c.curve(40, 330, 60, 400, 100, X + OVER, 150, X + OVER)
    c.curve(150, X + OVER, 230, X + OVER, 260, 300, 270, 0)
    c.line(480, X, 270, 0)
    c.curve(270, 0, 250, -100, 250, -180, 280, -194)


def _delta_small(c):
    c.bowl(220, 215, 175, 215 + OVER)
    c.curve(260, 425, 160, 480, 120, 540, 140, 600)
    c.curve(140, 600, 160, 680, 260, ASC + OVER, 340, ASC + OVER)
    c.curve(340, ASC + OVER, 390, ASC + OVER, 410, 670, 400, 640)


def _epsilon_small(c):
    c.curve(380, 380, 350, 420, 300, X + OVER, 240, X + OVER)
    c.curve(240, X + OVER, 140, X + OVER, 80, 370, 80, 320)
    c.curve(80, 320, 80, 260, 140, 225, 230, 225)
    c.curve(230, 225, 120, 225, 50, 180, 50, 110)
    c.curve(50, 110, 50, 30, 130, -OVER, 230, -OVER)
    c.curve(230, -OVER, 310, -OVER, 360, 20, 390, 70)


def _zeta(c):
    c.curve(130, ASC, 200, 650, 300, 640, 380, 660)
    c.curve(380, 660, 200, 520, 60, 380, 60, 220)
    c.curve(60, 220, 60, 80, 160, 30, 280, 20)
    c.curve(280, 20, 380, 10, 380, -100, 300, -194)


def _eta(c):
    c.stem(80, 0, X, "left", None)
    c.curve(80, 310, 120, 400, 190, X + OVER, 270, X + OVER)
    c.curve(270, X + OVER, 380, X + OVER, 440, 360, 440, 270)
    c.stem(440, DESC, 270, None, None)


def _theta_small(c):
    c.bowl(235, ASC / 2, 185, ASC / 2 + OVER)
    c.hair(60, ASC / 2, 410, ASC / 2)


def _iota(c):
    c.stem(150, 80, X, "left", None)
    c.curve(150, 80, 150, 10, 190, -OVER, 240, -OVER)
    c.curve(240, -OVER, 280, -OVER, 300, 10, 310, 40)


def _kappa(c):
    c.stem(90, 0, X, "left", "both")
    c.line(90, 160, 460, X)
    c.line(200, 250, 470, 0)


def _lambda_small(c):
    c.line(60, ASC, 250, ASC - 30)
    c.line(250, ASC - 30, 520, 0)
    c.line(320, 360, 60, 0)


def _mu(c):
    c.stem(90, DESC, X, "left", None)
    c.curve(90, 160, 90, 50, 160, -OVER, 250, -OVER)
    c.curve(250, -OVER, 360, -OVER, 440, 70, 460, 160)
    c.stem(460, 60, X, None, None)
    c.curve(460, 60, 460, 0, 510, -OVER, 560, 20)


def _nu(c):
    c.line(50, X, 250, -OVER)
    c.curve(250, -OVER, 380, 120, 440, 300, 440, 380)
    c.curve(440, 380, 440, 420, 420, X + OVER, 400, X + OVER)


def _xi_small(c):
    c.curve(330, ASC, 230, 660, 120, 620, 120, 540)
    c.curve(120, 540, 120, 460, 200, 420, 300, 420)
    c.curve(300, 420, 160, 420, 60, 340, 60, 220)
    c.curve(60, 220, 60, 80, 160, 30, 280, 20)
    c.curve(280, 20, 380, 10, 380, -100, 300, -194)


def _pi_small(c):
    c.hair(40, X, 540, X)
    c.line(180, X, 140, 0)
    c.stem(400, 60, X, None, None)
    c.curve(400, 60, 400, 0, 440, -OVER, 490, 20)


def _rho(c):
    c.bowl(270, X / 2, 200, X / 2 + OVER)
    c.stem(70, DESC, X / 2, None, None)


def _final_sigma(c):
    c.curve(400, 380, 370, 420, 310, X + OVER, 250, X + OVER)
    c.curve(250, X + OVER, 130, X + OVER, 50, 330, 50, 215)
    c.curve(50, 215, 50, 110, 140, 60, 250, 40)
    c.curve(250, 40, 350, 20, 350, -100, 280, -194)


def _sigma_small(c):
    c.bowl(240, X / 2, 190, X / 2 + OVER)
    c.hair(240, X + OVER, 560, X + OVER)


def _tau(c):
    c.hair(40, X, 420, X)
    c.stem(220, 80, X, None, None)
    c.curve(220, 80, 220, 10, 260, -OVER, 310, -OVER)
    c.curve(310, -OVER, 350, -OVER, 370, 10, 380, 40)


def _upsilon_small(c):
    c.stem(80, 160, X, "left", None)
    c.curve(80, 160, 80, 50, 150, -OVER, 250, -OVER)
    c.curve(250, -OVER, 380, -OVER, 470, 120, 470, 300)
    c.curve(470, 300, 470, 380, 450, X + OVER, 420, X + OVER)


def _varphi(c):
    c.curve(200, X, 90, X - 40, 40, 330, 40, 230)
    c.curve(40, 230, 40, 80, 160, -OVER, 320, -OVER)
    c.curve(320, -OVER, 500, -OVER, 600, 120, 600, 250)
    c.curve(600, 250, 600, 380, 520, X + OVER, 440, X + OVER)
    c.curve(440, X + OVER, 360, X + OVER, 300, 360, 300, 230)
    c.line(300, 230, 280, DESC)


def _chi(c):
    c.line(60, X, 520, DESC)
    c.line(520, X, 60, DESC)


def _psi_small(c):
    c.stem(330, DESC, ASC, None, None)
    c.curve(60, X, 60, 150, 120, -OVER, 330, -OVER)
    c.curve(330, -OVER, 540, -OVER, 600, 150, 600, X)


def _omega_small(c):
    c.curve(150, X, 70, 380, 40, 300, 40, 200)
    c.curve(40, 200, 40, 70, 100, -OVER, 180, -OVER)
    c.curve(180, -OVER, 260, -OVER, 310, 60, 310, 180)
    c.curve(310, 60, 310, 0, 380, -OVER, 440, -OVER)
    c.curve(440, -OVER, 520, -OVER, 580, 70, 580, 200)
    c.curve(580, 200, 580, 300, 550, 380, 470, X)


def _partial(c):
    c.curve(110, 560, 150, 650, 230, ASC + OVER, 310, ASC + OVER)
    c.curve(310, ASC + OVER, 430, ASC + OVER, 490, 560, 490, 380)
    c.curve(490, 380, 490, 150, 380, -OVER, 250, -OVER)
    c.curve(250, -OVER, 130, -OVER, 60, 80, 60, 170)
    c.curve(60, 170, 60, 290, 160, 380, 280, 380)
    c.curve(280, 380, 380, 380, 460, 330, 490, 280)


def _lunate_epsilon(c):
    c.curve(380, 380, 350, 420, 300, X + OVER, 240, X + OVER)
    c.curve(240, X + OVER, 120, X + OVER, 50, 330, 50, 215)
    c.curve(50, 215, 50, 90, 130, -OVER, 250, -OVER)
    c.curve(250, -OVER, 330, -OVER, 380, 40, 400, 80)
    c.hair(60, 225, 330, 225)


def _vartheta(c):
    c.curve(60, 360, 60, 420, 120, 440, 170, 420)
    c.curve(170, 420, 220, 380, 220, 300, 200, 160)
    c.curve(200, 160, 190, 60, 240, -OVER, 320, -OVER)
    c.curve(320, -OVER, 460, -OVER, 540, 200, 540, 450)
    c.curve(540, 450, 540, 620, 480, ASC + OVER, 400, ASC + OVER)
    c.curve(400, ASC + OVER, 330, ASC + OVER, 300, 640, 300, 580)
    c.curve(300, 580, 300, 480, 460, 400, 600, 420)


def _varkappa(c):
    c.curve(40, 360, 80, X, 160, X, 220, 380)
    c.line(220, 380, 340, 60)
    c.curve(340, 60, 370, -10, 450, -10, 500, 40)
    c.line(500, X, 80, 0)


def _phi_small(c):
    c.stem(300, DESC, ASC, None, None)
    c.bowl(300, X / 2, 240, X / 2 + OVER)


def _varrho(c):
    c.bowl(270, X / 2 + 40, 190, X / 2 - 30)
    c.curve(80, 250, 70, 50, 110, -40, 250, -60)
    c.curve(250, -60, 400, -80, 400, -160, 330, -194)


def _varpi(c):
    c.hair(40, X, 790, X)
    c.curve(150, X, 80, 300, 70, 200, 70, 140)
    c.curve(70, 140, 70, 40, 130, -OVER, 210, -OVER)
    c.curve(210, -OVER, 300, -OVER, 380, 60, 410, 200)
    c.curve(410, 200, 440, 60, 520, -OVER, 610, -OVER)
    c.curve(610, -OVER, 690, -OVER, 750, 40, 750, 140)
    c.curve(750, 140, 750, 200, 740, 300, 670, X)


_L = {chr(ord("A") + at): letters.CAPITALS[at] for at in range(26)}

# the capitals of a Greek run: Alpha to Rho, the capital theta symbol, then Sigma to Omega
CAPITALS = [
    _L["A"], _L["B"], (625, _gamma), (833, _delta), _L["E"], _L["Z"], _L["H"], (778, _theta), _L["I"], _L["K"],
    (694, _lambda), _L["M"], _L["N"], (667, _xi), _L["O"], (750, _pi), _L["P"], (778, _theta), (722, _sigma),
    _L["T"], (778, _upsilon), (722, _phi), _L["X"], (778, _psi), (722, _omega),
]
NABLA = (833, _nabla)
# the small letters of a Greek run: alpha to omega with the final sigma before sigma
SMALLS = [
    (640, _alpha), (566, _beta), (518, _gamma_small), (444, _delta_small), (466, _epsilon_small), (438, _zeta),
    (497, _eta), (469, _theta_small), (354, _iota), (576, _kappa), (583, _lambda_small), (603, _mu), (494, _nu),
    (438, _xi_small), (500, letters.SMALLS[14][1]), (570, _pi_small), (517, _rho), (438, _final_sigma),
    (571, _sigma_small), (437, _tau), (540, _upsilon_small), (654, _varphi), (626, _chi), (651, _psi_small),
    (622, _omega_small),
]
# the letters after the small ones: the partial, then the symbols of epsilon, theta, kappa, phi, rho and pi
EXTRAS = [
    (556, _partial), (406, _lunate_epsilon), (591, _vartheta), (576, _varkappa), (596, _phi_small), (517, _varrho),
    (828, _varpi),
]
# the characters of the Greek block and beside it that the upright run takes, in the order of a run
UPRIGHT_CAPITALS = [0x391 + at for at in range(17)] + [0x3F4] + [0x3A3 + at for at in range(7)]
UPRIGHT_SMALLS = [0x3B1 + at for at in range(25)]
UPRIGHT_EXTRAS = [0x2202, 0x3F5, 0x3D1, 0x3F0, 0x3D5, 0x3F1, 0x3D6]
