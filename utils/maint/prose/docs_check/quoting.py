#!/usr/bin/env python3
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#
# Quoted spans, named spans and the regions a page asks this check to stay out of.
#

import re



EM_DASH = "—"

# Definitions that are the name of somebody, and never the prose of this project. The International
# Conference on Salish and Neighbouring Languages defines its own name that way, and thirteen
# extraction scripts cite it in their headers. A title rewritten in American form misquotes it. The check
# drops a hit inside one of these before the report.
QUOTED = (
    re.compile(r"neighbouring languages", re.IGNORECASE),
    # The same title, wrapped across two comment lines by half the extraction headers.
    re.compile(r"salish and neighbouring", re.IGNORECASE),
    # A bibliography entry, which tex_prose passes over as its src: key and then the entry's text. The
    # authors and the title are the cited work's own, in its own definitions. Anchored to the start
    # of the run, because an entry opens its paragraph and a citation inside running prose does not.
    re.compile(r"\A\s*src:[\w-]+\s.{0,800}"),
)

# A span that the text sets off as a citation of a form. A token inside one is a NAME. It is not a USE,
# for the reason that QUOTED gives for a proper name. The document points at the token, and does
# not reach for it.
#
# THIS IS THE STRONGEST PRECISION RULE HERE. To see it, run the checker over the two
# documents that authorize it. The large majority of its report on them sits inside one of these
# spans. Each of those is the standard as it writes out a token that it bans, to show a reader the
# token. A checker that reports a standard for the names of its own bans reports the wrong thing.
#
# THREE MARKERS, and the backtick span is the bulk of it. Both standards quote a banned shape too long for
# a token in an italic run. To show an aphoristic clause, code-comments:161 writes *That is the
# difference between a helper naming a step and a helper costing a call*. The quoted span is the
# same device with quotes. Its floor is one character against the sixteen of PASSAGE, because the
# named forms are short: *"Certainly!"* is ten characters and *"load-bearing"* is twelve. Both walk
# past PASSAGE.
#
# BOLD IS NOT A FOURTH MARKER, AND NOBODY MAY ADD IT. Here bold marks a heading far more often than a
# citation. Thus the arm would silence real TIER A findings inside heading labels:
# "**What survives from F1/F2:**", "**Why it is deferred rather than fixed:**". It is a net loss.
#
# The italic arm errors on a span with a table cell separator. Two unrelated asterisks in different
# cells pair across a row and swallow the text between them. A citation of a form does not straddle a
# cell boundary.
#
# WHAT THE ARM COSTS. On the two standards it removes findings in bulk, TIER A and TIER B both.
# Each one is the document as it writes out the token that it bans. On ordinary source it removes
# almost nothing, and the removals are correct: `realm` in a fenced `on_http_auth(..., realm, ...)`
# signature and in a `WWW-Authenticate: Basic realm="..."` header, an HTTP field name. THE ARM
# SILENCES NO TIER A FINDING OUTSIDE THE STANDARDS. A banned word in backticks anywhere goes quiet,
# the same trade as QUOTED and PASSAGE already make.
#
# The arm covers markdown, as PASSAGE does. The backtick span is the exception: it reads the same way
# in a comment, and a comment names a symbol there.
NAMED_SPAN = re.compile(r"`[^`\n]{1,300}`")
NAMED_IN_MARKDOWN = (
    # Italic, with no asterisk next to it, so that **bold** does not read as an italic span that opens
    # on its second asterisk. Also with no cell separator, for the reason above.
    re.compile(r"(?<!\*)\*[^*\n|]{1,300}\*(?!\*)"),
    # The short quoted form. PASSAGE stays for the long quotation, which is another thing. It exempts
    # the words of somebody else, and this exempts the document's own citation of a form.
    re.compile(r"[\"“][^\"“”\n]{1,600}[\"”]"),
)


# Turns the scan off between the two markers, for the other files that have to quote a banned phrase
# to explain it. Hyphens, as in is-what-makes, would satisfy the regex and cost the reader the phrase
# that they came to see. The markers are explicit, and a reader can see the exemption and its reason.
# A silent per-file exemption shows neither.
QUIET_OPEN = "docs-check: quoting"
QUIET_CLOSE = "docs-check: end quoting"


def quieted(lines):
    """The same lines with anything between the two markers blanked, line numbers preserved."""
    retained = []
    quiet = False
    for line in lines:
        if QUIET_OPEN in line:
            quiet = True
            retained.append("")
            continue
        if QUIET_CLOSE in line:
            quiet = False
            retained.append("")
            continue
        retained.append("" if quiet else line)
    return retained
