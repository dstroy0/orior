# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
"""The distances of the engine for a Python script. The C program sift_counts takes every measurement.

The first request builds the program and starts it, and the program ends with the script. A Body stands for the counts
of some texts. The program keeps those counts under a number. The top of sift_counts.c gives the form of a request.
"""
import atexit
import os
import struct
import subprocess
import sys

TOP = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))))
sys.path.insert(0, TOP)
from utils.tools import toolchain_where  # noqa: E402

BUILD = os.path.join(TOP, "utils", "maint", "analysis", "build_analysis.sh")
REQUEST = struct.Struct("<5I")
ANSWER = struct.Struct("<4IQ2d")
CELLS = 65536
BODIES = 2048

# the work of a request, by the numbers of sift_counts.c
(CLEARED, TEXTS, COUNTED, JOINED, FILE, MARKED, NUMBERS, DISTANCE, SURPRISE, SELF, CURVE, WRITING,
 SIDE, GLOSSES) = range(1, 15)

_program = []
_free = list(range(BODIES - 1, -1, -1))
_numbers = {}


def _started():
    """The program, which starts at the first request."""
    if not _program:
        bash = toolchain_where.where("bash")
        if bash is None:
            raise RuntimeError("no bash is there to build sift_counts")
        _program.append(subprocess.Popen([bash, BUILD, "sift_counts"], cwd=TOP, stdin=subprocess.PIPE,
                                         stdout=subprocess.PIPE))
        atexit.register(_ended)
    return _program[0]


def _ended():
    """The end of its input ends the program."""
    program = _program.pop()
    program.stdin.close()
    program.stdout.close()
    program.wait()


def _read(program):
    data = program.stdout.read(ANSWER.size)
    if len(data) != ANSWER.size:
        raise RuntimeError("sift_counts ended with no answer")
    return ANSWER.unpack(data)


def asked(work, body=0, other=0, number=0, data=b""):
    """One request and its answer: done, count, support, side, pairs, number and entropy."""
    program = _started()
    program.stdin.write(REQUEST.pack(work, body, other, number, len(data)) + data)
    program.stdin.flush()
    answer = _read(program)
    if not answer[0]:
        raise RuntimeError("sift_counts cannot do request %d" % work)
    return answer


def _packed(texts):
    """Texts as the program reads them: their count, their lengths, and their bytes."""
    held = [one.encode("utf-8") for one in texts]
    return struct.pack("<%dI" % (len(held) + 1), len(held), *[len(one) for one in held]) + b"".join(held)


class Body:
    """The counts of some texts in the program. The program gives them back when the last name of this goes."""

    def __init__(self):
        if not _free:
            raise RuntimeError("more than %d bodies at one time" % BODIES)
        self.at = _free.pop()
        self.total = 0

    def __del__(self):
        if _program and hasattr(self, "at"):
            asked(CLEARED, self.at)
            _free.append(self.at)

    def __bool__(self):
        return self.total != 0

    def add(self, work, data):
        """The pairs of a request into this body. The answer is the count of its lines."""
        answer = asked(work, self.at, data=data)
        self.total = answer[4]
        return answer[1]

    def joined(self, other, times):
        """A new body: these counts, and the counts of another body `times` times."""
        both = Body()
        asked(JOINED, both.at, self.at, 1)
        both.total = asked(JOINED, both.at, other.at, times)[4]
        return both


def squash(texts):
    """A body of texts as its counts, and how many pairs it has."""
    body = Body()
    body.add(TEXTS, _packed(texts))
    return body, body.total


def counted(counts):
    """The counts of any keys as a body, and their total. Each new key takes the next cell, in all bodies alike."""
    body = Body()
    data = []
    for key, seen in counts.items():
        cell = _numbers.setdefault(key, len(_numbers))
        if cell >= CELLS:
            raise RuntimeError("more than %d keys" % CELLS)
        data.append(struct.pack("<2I", cell, seen))
    body.add(COUNTED, b"".join(data))
    return body, body.total


def distance(first, second):
    """The total variation of two bodies, from 0 to 1."""
    return asked(DISTANCE, first.at, second.at)[5]


def self_distance(texts):
    """The first half of the texts against the second half. This is the resolution at their size."""
    return asked(SELF, data=_packed(texts))[5]


def support(body):
    """How many cells have a pair."""
    return asked(NUMBERS, body.at)[2]


def entropy(body):
    """The entropy of the shares in bits."""
    return asked(NUMBERS, body.at)[6]


def convergence(texts, steps=8):
    """The texts, the pairs, the self distance, the support and the entropy at each even part of a corpus."""
    count = asked(CURVE, number=steps, data=_packed(texts))[1]
    rows = [_read(_program[0]) for _ in range(count)]
    return [(row[1], row[4], row[5], row[2], row[6]) for row in rows]


def glosses_in(path):
    """How many glossed examples the text of a volume has. A line ===== page N ===== starts each page."""
    return asked(GLOSSES, data=path.encode("utf-8"))[1]


def reading(against, resolution, margin=2.0):
    """The nearest of [(distance, name), ...], its distance, and its gap to the next one.

    The last answer is True where the gap is more than `margin` times the resolution. No conclusion comes from a name
    without that gap.
    """
    ranked = sorted(against)
    if not ranked:
        return None, 1.0, 0.0, False
    if len(ranked) == 1:
        return ranked[0][1], ranked[0][0], 0.0, False
    gap = ranked[1][0] - ranked[0][0]
    return ranked[0][1], ranked[0][0], gap, gap > (margin * resolution)
