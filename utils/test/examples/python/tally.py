# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
"""The count of the checks of a Python test, and a run of a script's main with its output taken."""

import contextlib
import io
import sys


class Tally(object):

    def __init__(self):
        self.checks = 0
        self.failures = 0

    def checked(self, what, got, want):
        self.checks += 1
        if got != want:
            self.failures += 1
            print("  FAILED: %s: %r, and was to be %r" % (what, got, want))

    def near(self, what, got, want):
        self.checked(what, abs(got - want) <= max(1e-6 * abs(want), 1e-12), True)

    def true(self, what, got):
        self.checked(what, bool(got), True)


def main_ran(module, words):
    """The exit code of `module.main` on the command line `words`, with its output and its errors as text."""
    out, err = io.StringIO(), io.StringIO()
    before = sys.argv
    sys.argv = [module.__file__] + words
    try:
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = module.main()
    finally:
        sys.argv = before
    return code, out.getvalue(), err.getvalue()
