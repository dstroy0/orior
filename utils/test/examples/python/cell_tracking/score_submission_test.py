# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
"""The score of a submission on one small truth, with each count worked by hand."""

import contextlib
import io
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = HERE
for _ in range(5):
    ROOT = os.path.dirname(ROOT)
sys.path[:0] = [os.path.dirname(HERE), os.path.join(ROOT, "examples", "cell_tracking", "maint")]

import score_submission as submission  # noqa: E402
import truth_io  # noqa: E402
from tally import Tally  # noqa: E402

TALLY = Tally()

# One cell that divides in frame 1, and one child of it that lives on in frame 2
TRUTH = truth_io.Truth({1: (0, 0, 0, 0), 2: (1, 0, 0, 0), 3: (1, 0, 40, 0), 4: (2, 0, 0, 0)},
                       [(1, 2), (1, 3), (2, 4)])


def body(leaf, y, forward, **more):
    return dict({"leaf": leaf, "place": (0, y, 0), "voxels": 10, "forward": forward}, **more)


def frames_of(first_children, second_forward):
    """The frames of a submission that finds each true node, and one body in frame 2 that no true node is near."""
    return {0: [body(10, 0, 20, children=first_children)], 1: [body(20, 0, second_forward), body(21, 40, -1)],
            2: [body(30, 0, -1), body(31, 200, -1)]}


def scored(frames, estimate):
    submission.estimated_nodes = lambda name: estimate
    out = io.StringIO()
    with contextlib.redirect_stdout(out):
        answer = submission.score({"a": frames}, "", submission.policy_all, names=["a", "absent"])
    return answer, out.getvalue().splitlines()


def main():
    truth_io.read = lambda path: TRUTH
    counted = (
        # name, the children of the first body, the forward of the second, the edges, the divisions, their jaccards
        ("perfect", [20, 21], 30, "TP 3, FP 0, FN 0", "TP 1, FP 0, FN 0", 1.0, 1.0),
        ("one child", [20], 30, "TP 2, FP 0, FN 1", "TP 0, FP 0, FN 1", 2.0 / 3.0, 0.0),
        ("wrong target", [20, 21], 31, "TP 2, FP 1, FN 1", "TP 1, FP 0, FN 0", 0.5, 1.0),
        ("no target", [20, 21], -1, "TP 2, FP 0, FN 1", "TP 1, FP 0, FN 0", 2.0 / 3.0, 1.0),
        ("absent child", [20, 99], 30, "TP 2, FP 0, FN 1", "TP 0, FP 0, FN 1", 2.0 / 3.0, 0.0),
    )
    for name, children, forward, edges, divisions, jaccard, divided in counted:
        answer, lines = scored(frames_of(children, forward), 5.0)
        TALLY.checked("%s: edges" % name, lines[1], "  edges: %s" % edges)
        TALLY.checked("%s: divisions" % name, lines[5], "  divisions: %s, jaccard %.6f" % (divisions, divided))
        TALLY.near("%s: score" % name, answer[0], jaccard + (0.1 * divided))
        TALLY.checked("%s: nodes" % name, answer[3:], (5, 5.0))

    # five nodes against four true: a quarter over, and the factor loses a tenth of it
    answer, lines = scored(frames_of([20, 21], 30), 4.0)
    TALLY.near("over: adjusted", answer[1], 0.975)
    TALLY.checked("over: line", lines[0], "  nodes: predicted 5 against 4 true, +25.0% over")
    answer, _ = scored({}, 0.0)
    TALLY.checked("nothing: score", answer, (0.0, 0.0, 0.0, 0, 0.0))
    # A division of ours that the truth lacks: both bodies meet true nodes, and their parent does not divide so
    answer, lines = scored({1: [body(20, 0, 30, children=[30, 31])], 2: [body(30, 0, -1), body(31, 1, -1)]}, 3.0)
    TALLY.checked("false division", lines[5], "  divisions: TP 0, FP 1, FN 1, jaccard 0.000000")
    print("  score submission test: %d checks, %d failed" % (TALLY.checks, TALLY.failures))
    return 1 if TALLY.failures else 0


if __name__ == "__main__":
    raise SystemExit(main())
