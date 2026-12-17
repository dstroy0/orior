#!/usr/bin/env python3
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#
# The passages where the subject is the convention, and a normative keyword stays.
#

import re



# --------------------------------------------------------------------
# THE SUBJECT IS BRITISH, AND OTHER RUN-LEVEL CONTEXT
# --------------------------------------------------------------------
#
# The ban covers a British convention unless the subject IS British convention, and this is that
# clause. A passage about it has to be able to write the word of its subject. "British English writes
# colour" is a correct sentence. An alphabet-stage finding on it is the same error as a checker that
# reports a standard for the names of its own bans.
#
# THIS EXTENDS THE COMPILED CONTEXT EXEMPTION THAT QUOTED ALREADY IS. That tuple exists for exactly
# this question, one instance at a time. The International Conference on Salish and Neighbouring
# Languages defines its own name that way, and thirteen extraction headers cite it. Because this
# points at the same shape, it is two tuples of compiled patterns and not a new stage.
#
# BOUNDED TO THE ALPHABET TIER AND TO THE RUN, and that keeps it from a bypass. A paragraph that
# mentions Canada may not write `is what makes`. Only a convention finding goes quiet, and only
# inside the run that carries the subject.
#
# THE SUBJECT IS THE CONVENTION, WHICH IS NO COUNTRY, and the pattern says so. A bare \bbritish\b
# would exempt "British Telecom's optimisation", where the subject is a company and the convention
# is a live finding. Each arm names a word about writing: `english`, `convention`, `usage`,
# `variant`, `orthography`.
#
# THIS ARM SILENCES ZERO FINDINGS across each tree here, because nothing in them writes about the
# convention. The rule is the objective's own clause, written down before a document needs it. The
# suite utils/maint/prose/test_docs_check_exclusions.py derives that zero again from the trees on
# disk. Thus a reader checks it, and does not trust this sentence.
BRITISH_SUBJECT = (
    re.compile(
        r"\b(?:british|american|canadian|commonwealth|oxford)\s+"
        r"(?:english|definition|convention|conventions|usage|variant|variants"
        r"|orthograph\w*|dictionar\w*)",
        re.IGNORECASE,
    ),
    re.compile(r"\ben[-_]GB\b"),
)

# A standard named by number. The terms around it are the own field names of that standard. Each is a
# published field as its document defines it, quoted in a Doxygen brief with its default.
# A rewrite of a field name makes a comment cite something that is not in the document that it names.
#
# THIS IS A REWRITE ERROR AND NOT A SCAN EXEMPTION. As a scan exemption, it silences the register
# gate in any tree that cites a standard in the majority of its comments. That is its own
# target tree. With a bound to the alphabet tier, it silences ordinary prose in a
# paragraph that cites a standard, and reaches no field name. A published field name is
# rarely a locale form in the first place, and thus the exemption buys nothing.
#
# A rule that silences correct findings and buys nothing is a net loss. Precision over recall means
# exactly that when it costs something. Thus it moved to fix_error, where it errors on a rewrite of a
# line that quotes a named standard, and costs nothing at all.
NAMED_STANDARD = re.compile(
    r"\b(?:RFC|STD|BCP|IEEE|ISO|IEC|ANSI|FIPS|NIST(?:\s+SP)?)\s*\d", re.IGNORECASE
)

# A normative keyword as RFC 2119 defines it, in capitals. Case matters, and the pattern compiles
# without IGNORECASE by design. The text "this may be null" is prose, and "the sender MAY retransmit" is a
# requirement whose words are not for this tree to edit.
#
# NOT A SCAN EXEMPTION. Nothing in BANNED matches a capitalized normative keyword. An exemption of a
# run that carries one buys nothing, and costs all else in the run. It is a rewrite error and
# only that: the tool never rewrites a line that carries one. A reflow of a requirement can
# turn it into another requirement than the agreed one.
RFC_2119 = re.compile(
    r"\b(?:MUST NOT|MUST|SHALL NOT|SHALL|SHOULD NOT|SHOULD|NOT RECOMMENDED|RECOMMENDED"
    r"|REQUIRED|MAY|OPTIONAL)\b"
)


CONTEXT_REASON = (
    "the subject of the passage is a writing convention, and a passage about one has "
    "to be able to write the word it is about"
)


def context_exempt(text):
    """Tiers that go quiet in one run because of the subject of the run.

    Returns a frozenset of tier names. It is empty for each run in each tree under measurement today, by
    intent. An exemption that fires often is a rule that its author wrote too wide.
    """
    if any(one.search(text) for one in BRITISH_SUBJECT):
        return frozenset(("alphabet",))
    return frozenset()
