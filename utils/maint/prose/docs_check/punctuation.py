#!/usr/bin/env python3
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#
# The smart-punctuation family, which is wider than the em dash.
#
# The quote characters below are the substitutions of a word processor, a web paste or a
# helpful editor. Each has an ASCII form that means exactly the same thing. The em dash is
# structural, and em_dashes() errors on it. These report and never break, for two reasons. A quote
# inside a string literal or a test vector can change what a program means under an ASCII
# rewrite. A person decides each site.
#
# THE EN DASH IS NOT IN THIS TABLE. THE DESIGN OF THE CHECK RESTS ON THAT.
#
# A place for it beside the em dash, with advice of a hyphen, would be wrong. Each en dash of this
# corpus does semantic work: numeric ranges, and author pairs. Walsh-Hadamard tells a reader that
# Hadamard might be a hyphenated surname. Walsh–Hadamard tells them that it is two people. An ASCII
# rewrite of it destroys information.
#
# The corpus settles the wider question with it. The folder docs/ carries 74 U+2212 minus signs and a
# working set of arrows, inequalities and set operators. It is a mathematics corpus with mathematical
# characters by design, and "unicode punctuation is suspect" would be a rule from somewhere else. The
# ban on the em dash is there because it is a stylistic tell that carries no information. The en dash
# carries information. The check errors on one and ignores the other, and this follows that.
#
# AND THE SAME RULE REACHES THE CURLY QUOTE. MARK_SUBJECT exists for that reason alone.
#
# U+2019 is a stylistic substitution for an apostrophe in English prose. It is also a CHARACTER in
# several of the orthographies that this tree transcribes: the glottalization mark in Nuxalk and in
# Lyon's Okanagan. U+2018 and U+2019 are also the delimiters that linguistics puts around a gloss, as
# in yidád 'fish trap'. An ASCII rewrite of either destroys information exactly as one of an en dash
# does. A run whose subject is the mark gets the same exemption as the en dash gets outright.
#
# BOUNDED TO THE RUN AND TO THIS STAGE. A paragraph about an orthography may not carry a banned
# construction. Only a quote finding goes quiet, and only inside the run that names the job of the
# character. The exclusion ledger reports the cost. Thus a reader counts it, and does not trust this
# sentence.

import re

from .index import folded
from .quoting import NAMED_SPAN
from .scan import runs

# The character, its name, and what to write in its place. The em dash is absent because em_dashes()
# already errors on it, and a second report of one site is noise.
#
# U+2018 IS ABSENT BY RULE, AND NOT BY OMISSION. Nothing writes an opening single quote as an
# apostrophe. Thus one in a run says that the run uses PAIRED single quotes. That is the gloss
# convention of linguistics, as in yidád 'fish trap', and a convention and not a substitution. The
# check reads a closing one as a substitution only where no opening one comes before it. That is
# the apostrophe case: Lyon's, doesn't, the paper's.
SUSPECT = (
    ("’", "right single quote", "'"),
    ("“", "left double quote", '"'),
    ("”", "right double quote", '"'),
)

# The opening half of the pair. A run that holds one writes a gloss or a quotation. Thus the closing
# halves in it belong to that convention, and not to a word processor.
PAIRED = "‘"

# A closing single quote where English puts an apostrophe. That is before the tail of a contraction or a
# possessive (doesn't, Lyon's, they're), or after the s of a plural possessive (the papers'). Else
# the mark is only a character, at the head of a form or beside a consonant:
# ’qsápi, c’tQap@nwíxw, /k’/. An ASCII rewrite of those changes the transcription.
APOSTROPHE = re.compile(r"(?<=[A-Za-z])’(?=(?:s|t|re|ve|ll|d|m)\b)|(?<=[A-Za-z]s)’(?![A-Za-z])")

# A run whose subject is the mark, and not the sentence around it. Each arm names the JOB of the
# character, as BRITISH_SUBJECT names a word about writing and not a country. A bare language name
# would exempt each paragraph that happens to mention one.
MARK_SUBJECT = re.compile(
    r"\b(?:glottal\w*|orthograph\w*|gloss(?:e[sd]|ing)?|enclitic\w*|apostrophe\w*"
    r"|grapheme\w*|diacritic\w*|transliterat\w*|codepoint\w*|typeset\w*)\b"
    r"|U\+20(?:18|19|1C|1D)",
    re.IGNORECASE,
)

MARK_REASON = (
    "the subject of the passage is the mark, which is a character in these orthographies and the "
    "delimiter of a gloss, and ASCII-ising either destroys information"
)


def smart_quotes(lines, path=None, ledger=None):
    """Each smart quote in the prose, as (line, complaint) findings.

    The read takes the lines that prose_only returns. Thus a quote inside a legal block, a verbatim
    span or a quieted region is out of scope, as a banned token is. One
    finding per character per run, with the count, because a run with four of them is one edit and
    not four.
    """
    found = []
    for said, offsets in runs(lines):
        # A backticked span cites a form as the source writes it, quote marks and all, as it does
        # for a banned token. Blanked to its own length so the offsets still line up.
        text = NAMED_SPAN.sub(lambda span: " " * len(span.group(0)), said)
        held = [one for one in SUSPECT if one[0] in text]
        if PAIRED in text or not APOSTROPHE.search(text):
            held = [one for one in held if one[0] != "’"]
        if not held:
            continue
        if MARK_SUBJECT.search(folded(text)):
            if ledger is not None and path is not None:
                at = offsets[min(text.index(one[0]) for one in held)]
                ledger.note(
                    "mark as a character",
                    MARK_REASON,
                    "%s:%d" % (path.replace("\\", "/"), at),
                )
            continue
        for character, name, ascii_form in held:
            found.append(
                (
                    offsets[text.index(character)],
                    "%s (%d), write %s" % (name, text.count(character), ascii_form),
                )
            )
    return found
