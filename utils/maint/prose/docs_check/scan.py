#!/usr/bin/env python3
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#
# Where the ban table meets a file, and the form of a hit in the report.
#

import re

from .context import CONTEXT_REASON, context_exempt
from .grammar import CONFIRM, GRAMMAR_CORPUS, GRAMMAR_RATE
from .human_rate import HUMAN_RATE, stage_of
from .index import PASSAGE, _COMPILED, candidates, present
from .quoting import EM_DASH, NAMED_IN_MARKDOWN, NAMED_SPAN, QUOTED
from .tier import AUTHORITY, COMMENT_ONLY, tier_of



# What opens a comment or goes on with a wrapped one. The join of lines comes after its strip. Thus a
# phrase broken across two comment lines reads as prose, with no marker in the middle.
MARKER = re.compile(r"^\s*(#+|//+|\*+/?|/\*+)\s?")


def runs(lines):
    """Consecutive non-blank prose lines joined into one string, with a map back to line numbers.

    Yields (text, offsets) where offsets[i] is the source line number of character i. A banned
    phrase that wraps across a line break is invisible to a per-line scan. One escaped that way
    into a ledger heading: `is the` ended a line, and `whole of the mechanism` opened the next. A
    join of the run finds it, and the offset map still reports the line that a reader has to open.
    """
    held = []
    where = []
    for at, line in enumerate(lines):
        text = MARKER.sub("", line).strip()
        if not text:
            if held:
                yield "".join(held), where
                held = []
                where = []
            continue
        if held:
            held.append(" ")
            where.append(at + 1)
        held.append(text)
        where.extend([at + 1] * len(text))
    if held:
        yield "".join(held), where


def banned_hits(lines, quotations=False, comments=False, path=None, ledger=None):
    """Each banned token in one file, as (line number, pattern, matched text).

    The call yields one site once. It scans a run whole, and two patterns that overlap would
    otherwise report the same words twice. The text "which is exactly what" matches both
    which-is-what and is-exactly-what, and a repair of the sentence closes both at once.

    The call banned_tokens turns these into the findings that a reader sees. The script
    submission_check counts them per pattern against the rate of a human writer. Both read the same
    hits, and thus a count and a finding cannot disagree about what fired.

    The flag quotations exempts a long quoted passage and the markdown citation spans, and .md sets it.

    The flag comments turns on the COMMENT_ONLY patterns: the ones that a standard scopes to a comment
    in the sentence that bans them. The call main() sets it for the extensions whose prose lives in
    comments. It is off by default. A caller that does not know the scope gets the documentation
    reading, the one that both standards share. The script submission_check.py is that caller.

    The run-level context exemption sits here, beside QUOTED, because it answers the same question as
    QUOTED about another subject. A run whose subject is a writing convention has to be able to
    write the word of its subject. It knows the tier, and QUOTED does not. It cannot be a span list,
    and it is the single call site in this file that knows both the run and the tier.
    """
    seen = set()
    held = list(runs(lines))
    needing = present("\n".join(text for text, _ in held))
    for text, offsets in held:
        exempt = context_exempt(text)
        quoted = [span.span() for name in QUOTED for span in name.finditer(text)]
        # A token in backticks is a name in a comment as much as in a page. This one has no bound to
        # markdown, as the emphasis and quote spans have.
        quoted.extend(span.span() for span in NAMED_SPAN.finditer(text))
        if quotations:
            quoted.extend(span.span() for span in PASSAGE.finditer(text))
            quoted.extend(
                span.span()
                for name in NAMED_IN_MARKDOWN
                for span in name.finditer(text)
            )
        for pattern in candidates(text, needing):
            if (not comments) and (pattern in COMMENT_ONLY):
                continue
            tier = tier_of(pattern) if exempt else None
            for hit in _COMPILED[pattern].finditer(text):
                start, stop = hit.span()
                if any(
                    (start >= opens) and (stop <= closes) for opens, closes in quoted
                ):
                    continue
                if (pattern in CONFIRM) and not CONFIRM[pattern](hit):
                    continue
                at = offsets[start] if start < len(offsets) else offsets[-1]
                token = hit.group(0)
                if tier in exempt:
                    if ledger is not None:
                        ledger.note(
                            "the subject is the convention",
                            CONTEXT_REASON,
                            "%s:%d %r" % ((path or "?").replace("\\", "/"), at, token),
                        )
                    continue
                # One phrase, one report. The scan takes a run as a whole. A duplicate here would be
                # the same site, seen through two patterns that overlap.
                key = (at, start, token.lower())
                if key in seen:
                    continue
                seen.add(key)
                yield (at, pattern, token)


# The only human corpus this file has a rate against, named wherever a rate prints.
#
# It is the 154 research papers under build/papers, cut down to English by english_gate: 759,815
# words. They are Salishan linguistics, in Canadian and British convention throughout, with
# orthography, interlinear glosses, IPA and tables of forms. The header of english_gate names
# ban_evidence.py, which generates HUMAN_RATE, as one of three measurements that this corpus
# corrupted. The header above HUMAN_RATE records that correction.
#
# WHAT THIS REPLACES, AND IT WAS WRONG TWICE OVER. The unmeasured branch printed "unused in 1.1M
# human words". 1,108,054 is the UNGATED token count. The HUMAN_RATE header calls it the wrong
# denominator, low by about 40 percent, and the measured branch beside it already divided by 759,815.
#
# Two branches, two denominators, one corpus, within eleven lines of each other. And "human words"
# describes a general English sample, which 154 linguistics papers are not. The sentence read as a
# claim about English, and was a claim about these papers.
#
# THE UNMEASURED BRANCH IS THE LARGE MAJORITY OF THE OUTPUT OF THIS TOOL, because the majority of the
# banned patterns have no measured rate. A wrong description there is not an edge case in the
# report. It is almost all of it, and thus the words on that branch matter more than anywhere.
#
# Absence from these papers is weak evidence, and the words now name the papers. A reader can weigh
# it. A phrase can be absent because the domain is. Cut this again against an English corpus, or keep
# the name of the corpus in the text. Never print a rate or an absence without its corpus.
CORPUS = "the 759,815-word reference papers"


def measured(pattern):
    """The human rate of a pattern per 100k words, with the corpus of that count.

    A grammar pattern carries its own rate and its own corpus. A print of it against CORPUS would
    name a text that never had that count.
    """
    if pattern in GRAMMAR_RATE:
        return GRAMMAR_RATE[pattern], GRAMMAR_CORPUS
    return HUMAN_RATE.get(pattern, 0.0), CORPUS


def banned_tokens(
    lines, quotations=False, comments=False, path=None, ledger=None, regions=None
):
    """The findings that a reader sees, one per hit, with the tier and its source.

    A TIER A line names the section that bans the construction, and a reader can go and read the
    sentence. A TIER B line carries a frequency where a measurement exists, and names the corpus of
    that measurement. Neither fails a build.

    A finding inside a generated region keeps its place in the count, and names the generator. The
    note above generated_regions says why the report attributes it and does not hide it. In the one
    tree under measurement, a hide of it would delete the only genuine structural finding there.
    """
    found = []
    for at, pattern, token in banned_hits(lines, quotations, comments, path, ledger):
        rate, corpus = measured(pattern)
        shape = stage_of(pattern)
        tier = tier_of(pattern)
        said = " ".join(token.split())
        if tier == "A":
            note = "tier A %s %r, banned at %s" % (shape, said, AUTHORITY[pattern])
        elif tier == "alphabet":
            note = "definition %r, American convention is the house rule" % said
        elif rate:
            note = "tier B %s %r, %.1f per 100k in %s" % (shape, said, rate, corpus)
        else:
            note = "tier B %s %r, not seen in %s" % (shape, said, corpus)
        found.append((at, attributed(note, at, regions)))
    return sorted(found)


def attributed(note, at, regions):
    """The same finding with its generator named, where it sits inside a generated region."""
    if regions and (at in regions):
        return "%s [generated by %s: fix the generator, then rerun it]" % (
            note,
            regions[at],
        )
    return note


def em_dashes(lines):
    return [(at + 1, "em dash") for at, line in enumerate(lines) if EM_DASH in line]
